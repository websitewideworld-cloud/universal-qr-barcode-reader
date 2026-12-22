#include "codablock_f_decoder.hpp"

#include "../../detection/scanline.hpp"
#include "../../image/gray_image.hpp"
#include "code128_common.hpp"

#include <algorithm>
#include <cstdint>
#include <map>
#include <string>
#include <tuple>
#include <vector>

namespace barcode {
namespace {

enum CbfSet { CBF_A = 0, CBF_B = 1, CBF_C = 2 };

int decode_sum_ascii(int code, CbfSet cset) {
    if (cset == CBF_C) {
        return (code >= 0 && code <= 85) ? code : -1;
    }
    // AIM ISS-X-24 Table D.2 / F.1 mapping for Code A and Code B
    if (code >= 64 && code <= 95) {
        return code - 64; // 0..31
    }
    if (code >= 0 && code <= 15) {
        return code + 32; // 32..47
    }
    if (code >= 26 && code <= 63) {
        return code + 22; // 48..85
    }
    return -1;
}

struct CbfRow {
    int32_t y;
    int32_t orientation_deg;
    size_t columns;
    int row_index;
    int declared_rows; // >= 2 for row 0, -1 for rows 1..43
    CbfSet init_set;
    std::vector<int> codes;
};

bool try_parse_cbf_row(const std::vector<int> &codes, int32_t y, int32_t orientation_deg,
                       CbfRow &out_row) {
    // Codablock F minimum: Start(103), Set(98/99/100), F1, >=4 data/checks, Mod103 => >= 8 words
    if (codes.size() < 8 || codes[0] != 103) {
        return false;
    }
    CbfSet init_set;
    if (codes[1] == 98) {
        init_set = CBF_A;
    } else if (codes[1] == 100) {
        init_set = CBF_B;
    } else if (codes[1] == 99) {
        init_set = CBF_C;
    } else {
        return false;
    }

    int f1 = decode_sum_ascii(codes[2], init_set);
    if (f1 < 0) {
        return false;
    }

    out_row.y = y;
    out_row.orientation_deg = orientation_deg;
    out_row.columns = codes.size();
    out_row.init_set = init_set;
    out_row.codes = codes;
    if (f1 <= 42) {
        out_row.row_index = 0;
        out_row.declared_rows = f1 + 2;
    } else {
        out_row.row_index = f1 - 42;
        out_row.declared_rows = -1;
    }
    return true;
}

bool reconstruct_and_verify(const std::vector<const CbfRow *> &ordered_rows,
                            std::string &out_text) {
    const size_t total_rows = ordered_rows.size();
    std::vector<uint8_t> bytes;
    CbfSet final_set = CBF_B;

    for (size_t r = 0; r < total_rows; ++r) {
        const CbfRow *row = ordered_rows[r];
        const size_t cols = row->codes.size();
        // Exclude trailing Mod-103 checksum (and K1, K2 on final row)
        const size_t data_end = (r + 1 == total_rows) ? (cols - 3) : (cols - 1);
        if (data_end < 3) {
            return false;
        }

        CbfSet cur_set = row->init_set;
        bool shift_next = false;
        bool fnc4_next = false;

        for (size_t i = 3; i < data_end; ++i) {
            int c = row->codes[i];
            if (cur_set == CBF_C) {
                if (c < 100) {
                    bytes.push_back(static_cast<uint8_t>('0' + (c / 10)));
                    bytes.push_back(static_cast<uint8_t>('0' + (c % 10)));
                } else if (c == 100) {
                    cur_set = CBF_B;
                } else if (c == 101) {
                    cur_set = CBF_A;
                }
            } else {
                CbfSet active_set = cur_set;
                if (shift_next) {
                    active_set = (cur_set == CBF_A) ? CBF_B : CBF_A;
                    shift_next = false;
                }
                if (c < 96) {
                    uint8_t ch = 0;
                    if (active_set == CBF_A) {
                        ch = static_cast<uint8_t>(c < 64 ? (32 + c) : (c - 64));
                    } else {
                        ch = static_cast<uint8_t>(32 + c);
                    }
                    if (fnc4_next) {
                        ch = static_cast<uint8_t>(ch | 0x80u);
                        fnc4_next = false;
                    }
                    bytes.push_back(ch);
                } else if (c == 98) {
                    shift_next = true;
                } else if (c == 99) {
                    cur_set = CBF_C;
                } else if (c == 100) {
                    if (cur_set == CBF_B) {
                        fnc4_next = true;
                    } else {
                        cur_set = CBF_B;
                    }
                } else if (c == 101) {
                    if (cur_set == CBF_A) {
                        fnc4_next = true;
                    } else {
                        cur_set = CBF_A;
                    }
                }
            }
        }
        if (r + 1 == total_rows) {
            final_set = cur_set;
        }
    }

    if (bytes.empty()) {
        return false;
    }

    // Verify Annex F K1 and K2 mod-86 data check characters on final row
    const CbfRow *last_row = ordered_rows.back();
    const size_t cols = last_row->codes.size();
    int k1 = decode_sum_ascii(last_row->codes[cols - 3], final_set);
    int k2 = decode_sum_ascii(last_row->codes[cols - 2], final_set);
    if (k1 < 0 || k2 < 0) {
        return false;
    }

    int sum1 = 0;
    int sum2 = 0;
    for (size_t i = 0; i < bytes.size(); ++i) {
        sum1 = (sum1 + static_cast<int>(i + 1) * bytes[i]) % 86;
        sum2 = (sum2 + static_cast<int>(i) * bytes[i]) % 86;
    }
    if (k1 != sum1 || k2 != sum2) {
        return false;
    }

    out_text.assign(bytes.begin(), bytes.end());
    return true;
}

} // namespace

bool CodablockFDecoder::decode_image(const GrayImageView &view, DecodedSymbol &out_symbol) const {
    if (!view.is_valid() || view.height < 16) {
        return false;
    }

    // Group candidate rows by (orientation, column_count)
    using StackKey = std::tuple<int32_t, size_t>;
    std::map<StackKey, std::map<int, CbfRow>> stacks;
    std::vector<int32_t> runs;
    std::vector<int32_t> rev_runs;
    std::vector<int> codes;

    const int32_t step = std::max<int32_t>(1, view.height / 128);
    for (ScanlineMode mode : {ScanlineMode::GlobalMidpoint, ScanlineMode::LocalAdaptive}) {
        stacks.clear();
        for (int32_t y = 0; y < view.height; y += step) {
            bool starts_with_bar = false;
            extract_run_lengths_mode(view.row(y), view.width, mode, false, runs, starts_with_bar);
            if (runs.size() < 48) {
                continue;
            }

            if (decode_code128_raw_codes_dir(runs, starts_with_bar, codes)) {
                CbfRow row;
                if (try_parse_cbf_row(codes, y, 0, row)) {
                    auto &row_map = stacks[StackKey(0, row.columns)];
                    row_map.try_emplace(row.row_index, std::move(row));
                }
            } else {
                rev_runs.assign(runs.rbegin(), runs.rend());
                bool rev_bar = (runs.size() % 2 == 0) ? !starts_with_bar : starts_with_bar;
                if (decode_code128_raw_codes_dir(rev_runs, rev_bar, codes)) {
                    CbfRow row;
                    if (try_parse_cbf_row(codes, y, 180, row)) {
                        auto &row_map = stacks[StackKey(180, row.columns)];
                        row_map.try_emplace(row.row_index, std::move(row));
                    }
                }
            }
        }

        for (const auto &entry : stacks) {
            const auto &row_map = entry.second;
            auto it0 = row_map.find(0);
            if (it0 == row_map.end()) {
                continue;
            }
            const int expected_rows = it0->second.declared_rows;
            if (expected_rows < 2 || expected_rows > 44 ||
                row_map.size() != static_cast<size_t>(expected_rows)) {
                continue;
            }

            std::vector<const CbfRow *> ordered;
            ordered.reserve(static_cast<size_t>(expected_rows));
            bool complete = true;
            for (int r = 0; r < expected_rows; ++r) {
                auto it = row_map.find(r);
                if (it == row_map.end()) {
                    complete = false;
                    break;
                }
                ordered.push_back(&it->second);
            }
            if (!complete) {
                continue;
            }

            std::string text;
            if (reconstruct_and_verify(ordered, text)) {
                out_symbol.format = BARCODE_FORMAT_CODABLOCK_F;
                out_symbol.text = std::move(text);
                out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
                out_symbol.orientation_degrees = std::get<0>(entry.first);
                out_symbol.bounding_box = barcode_rect_t{0, 0, view.width, view.height};
                out_symbol.decoder_id = "native_codablock_f";
                return true;
            }
        }
    }

    return false;
}

} // namespace barcode
