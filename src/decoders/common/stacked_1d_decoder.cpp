#include "stacked_1d_decoder.hpp"

#include "../../detection/scanline.hpp"
#include "../../image/gray_image.hpp"
#include "code128_common.hpp"
#include "code49_tables.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <tuple>
#include <vector>

namespace barcode {
namespace {

// BS EN 12323:2005 Table 3 & 4 Start/Stop patterns (sum = 7 modules)
constexpr uint8_t kC16KStartStop[8][4] = {{3, 2, 1, 1}, {2, 2, 2, 1}, {2, 1, 2, 2}, {1, 4, 1, 1},
                                          {1, 1, 3, 2}, {1, 2, 3, 1}, {1, 1, 1, 4}, {3, 1, 1, 2}};

int match_c16k_guard(const int32_t *runs, bool reversed) {
    int32_t total = 0;
    for (int i = 0; i < 4; ++i) {
        if (runs[i] <= 0) {
            return -1;
        }
        total += runs[i];
    }
    if (total < 4) {
        return -1;
    }

    int best = -1;
    int32_t best_err = 1000000;
    const int32_t max_err = total * 22 / 100;
    for (int idx = 0; idx < 8; ++idx) {
        int32_t err = 0;
        bool elem_ok = true;
        for (int i = 0; i < 4; ++i) {
            const uint8_t pat = kC16KStartStop[idx][reversed ? (3 - i) : i];
            const int32_t diff = std::abs(runs[i] * 7 - static_cast<int32_t>(pat) * total);
            if (diff * 10 > total * 6) {
                elem_ok = false;
                break;
            }
            err += diff;
        }
        if (elem_ok && err < best_err && err <= max_err * 7) {
            best_err = err;
            best = idx;
        }
    }
    return best;
}

int c16k_row_from_guards(int start_idx, int stop_idx) {
    if (start_idx < 0 || stop_idx < 0) {
        return -1;
    }
    if (start_idx == stop_idx) {
        return start_idx; // Rows 0..7
    }
    if (((start_idx + 4) & 7) == stop_idx) {
        return start_idx + 8; // Rows 8..15
    }
    return -1;
}

struct C16KRow {
    int row_index;
    std::array<int, 5> values;
};

bool try_decode_c16k_row(const std::vector<int32_t> &runs, bool starts_with_bar, bool reversed,
                         C16KRow &out_row) {
    const size_t first_bar = starts_with_bar ? 0 : 1;
    // Row has 39 runs: forward = Start(4) + 1(1) + 5*6 + Stop(4);
    // reversed = rev(Stop)(4) + 5*rev(C128)(30) + 1(1) + rev(Start)(4).
    if (runs.size() < first_bar + 39) {
        return false;
    }

    for (size_t s = first_bar; s + 39 <= runs.size(); s += 2) {
        int32_t total70 = 0;
        for (size_t k = 0; k < 39; ++k) {
            total70 += runs[s + k];
        }
        if (total70 < 39) {
            continue;
        }

        int left_guard = match_c16k_guard(&runs[s], reversed);
        int right_guard = match_c16k_guard(&runs[s + 35], reversed);
        int sep_run = reversed ? runs[s + 34] : runs[s + 4];
        if (left_guard < 0 || right_guard < 0) {
            continue;
        }
        if (sep_run * 70 < total70 * 4 / 10 || sep_run * 70 > total70 * 2) {
            continue;
        }

        int row_idx = reversed ? c16k_row_from_guards(right_guard, left_guard)
                               : c16k_row_from_guards(left_guard, right_guard);
        if (row_idx < 0 || row_idx > 15) {
            continue;
        }

        std::array<int, 5> vals{};
        bool ok = true;
        for (int c = 0; c < 5; ++c) {
            const size_t char_off = reversed ? (s + 4 + static_cast<size_t>(4 - c) * 6)
                                             : (s + 5 + static_cast<size_t>(c) * 6);
            int code = match_code128_pattern(&runs[char_off], 107, reversed);
            if (code < 0) {
                ok = false;
                break;
            }
            vals[static_cast<size_t>(c)] = code;
        }
        if (!ok) {
            continue;
        }

        out_row.row_index = row_idx;
        out_row.values = vals;
        return true;
    }
    return false;
}

bool decode_c16k_codewords(const std::vector<int> &all_values, std::string &out_text) {
    const int n = static_cast<int>(all_values.size());
    if (n < 10 || (n % 5) != 0) {
        return false;
    }
    const int total_rows = n / 5;
    const int m0 = all_values[0];
    const int declared_rows = (m0 / 7) + 2;
    const int mode = m0 % 7;
    if (declared_rows != total_rows || total_rows < 2 || total_rows > 16) {
        return false;
    }

    // BS EN 12323 Section 4.3.6 Modulo-107 double checksums
    const int data_end = n - 2;
    int sum1 = 0;
    int sum2 = 0;
    for (int i = 0; i < data_end; ++i) {
        sum1 += (i + 2) * all_values[static_cast<size_t>(i)];
        sum2 += (i + 1) * all_values[static_cast<size_t>(i)];
    }
    const int c1 = sum1 % 107;
    const int c2 = (sum2 + c1 * (data_end + 1)) % 107;
    if (all_values[static_cast<size_t>(data_end)] != c1 ||
        all_values[static_cast<size_t>(data_end + 1)] != c2) {
        return false;
    }

    // Strip trailing pad characters (103)
    int end_idx = data_end;
    while (end_idx > 1 && all_values[static_cast<size_t>(end_idx - 1)] == 103) {
        --end_idx;
    }

    int cur_set = 1; // 0=A, 1=B, 2=C
    int b_before_c = 0;
    if (mode == 0) {
        cur_set = 0;
    } else if (mode == 1 || mode == 3) {
        cur_set = 1;
    } else if (mode == 2 || mode == 4) {
        cur_set = 2;
    } else if (mode == 5) {
        cur_set = 1;
        b_before_c = 1;
    } else if (mode == 6) {
        cur_set = 1;
        b_before_c = 2;
    }

    int shift_remaining = 0;
    bool fnc4_next = false;
    std::string text;

    for (int i = 1; i < end_idx; ++i) {
        int c = all_values[static_cast<size_t>(i)];
        int active_set = cur_set;
        if (shift_remaining > 0) {
            active_set = (cur_set == 0) ? 1 : (cur_set == 1 ? 0 : 1);
            --shift_remaining;
        }

        if (active_set == 2) {
            if (c < 100) {
                text.push_back(static_cast<char>('0' + (c / 10)));
                text.push_back(static_cast<char>('0' + (c % 10)));
            } else if (c == 98) {
                shift_remaining = 1;
            } else if (c == 104) {
                shift_remaining = 2;
            } else if (c == 106) {
                shift_remaining = 3;
            } else if (c == 100) {
                cur_set = 1;
            } else if (c == 101) {
                cur_set = 0;
            } else if (c == 96 || c == 97 || c == 102) {
                // FNC3 / FNC2 / FNC1
            }
        } else {
            if (c < 96) {
                uint8_t ch =
                    static_cast<uint8_t>(active_set == 0 ? (c < 64 ? 32 + c : c - 64) : (32 + c));
                if (fnc4_next) {
                    ch = static_cast<uint8_t>(ch | 0x80u);
                    fnc4_next = false;
                }
                text.push_back(static_cast<char>(ch));
                if (b_before_c > 0 && --b_before_c == 0) {
                    cur_set = 2;
                }
            } else if (c == 98) {
                shift_remaining = 1;
            } else if (c == 104) {
                shift_remaining = 2;
            } else if (c == 106) {
                shift_remaining = 3;
            } else if (c == 99) {
                cur_set = 2;
            } else if (c == 100) {
                if (cur_set == 1) {
                    fnc4_next = true;
                } else {
                    cur_set = 1;
                }
            } else if (c == 101) {
                if (cur_set == 0) {
                    fnc4_next = true;
                } else {
                    cur_set = 0;
                }
            }
        }
    }

    if (text.empty()) {
        return false;
    }
    out_text = std::move(text);
    return true;
}

bool decode_code16k_image(const GrayImageView &view, DecodedSymbol &out_symbol) {
    if (!view.is_valid() || view.height < 12) {
        return false;
    }

    std::map<int, C16KRow> rows_fwd;
    std::map<int, C16KRow> rows_rev;
    std::vector<int32_t> runs;
    std::vector<int32_t> rev_runs;
    const int32_t step = std::max<int32_t>(1, view.height / 128);

    for (ScanlineMode mode : {ScanlineMode::GlobalMidpoint, ScanlineMode::LocalAdaptive}) {
        rows_fwd.clear();
        rows_rev.clear();
        for (int32_t y = 0; y < view.height; y += step) {
            bool starts_with_bar = false;
            extract_run_lengths_mode(view.row(y), view.width, mode, false, runs, starts_with_bar);
            if (runs.size() < 39) {
                continue;
            }
            C16KRow row{};
            if (try_decode_c16k_row(runs, starts_with_bar, false, row)) {
                rows_fwd.try_emplace(row.row_index, row);
            } else {
                rev_runs.assign(runs.rbegin(), runs.rend());
                bool rev_bar = (runs.size() % 2 == 0) ? !starts_with_bar : starts_with_bar;
                if (try_decode_c16k_row(rev_runs, rev_bar, true, row)) {
                    rows_rev.try_emplace(row.row_index, row);
                }
            }
        }

        for (const auto &attempt :
             std::array<std::pair<const std::map<int, C16KRow> *, int32_t>, 2>{
                 {{&rows_fwd, 0}, {&rows_rev, 180}}}) {
            const auto &rmap = *attempt.first;
            const int total_rows = static_cast<int>(rmap.size());
            if (total_rows < 2 || total_rows > 16) {
                continue;
            }
            std::vector<int> values;
            values.reserve(static_cast<size_t>(total_rows) * 5);
            bool complete = true;
            for (int r = 0; r < total_rows; ++r) {
                auto it = rmap.find(r);
                if (it == rmap.end()) {
                    complete = false;
                    break;
                }
                for (int v : it->second.values) {
                    values.push_back(v);
                }
            }
            if (!complete) {
                continue;
            }
            std::string text;
            if (decode_c16k_codewords(values, text)) {
                out_symbol.format = BARCODE_FORMAT_CODE_16K;
                out_symbol.text = std::move(text);
                out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
                out_symbol.orientation_degrees = attempt.second;
                out_symbol.bounding_box = barcode_rect_t{0, 0, view.width, view.height};
                out_symbol.decoder_id = "native_code16k";
                return true;
            }
        }
    }
    return false;
}

// ============================================================================
// Code 49 (ANSI/AIM BC6-2000) native decoder
// ============================================================================

constexpr char kCode49Inset[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ-. $/+%!&*";
constexpr uint8_t kCode49Shift1Ascii[43] = {
    39, 27, 28, 29, 30, 31, 33, 34, 35, 38, 1,  2,  3,  4,  5,  6,  7, 8,  9,  10, 11, 12,
    13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 40, 41, 0, 42, 44, 58, 0};
constexpr uint8_t kCode49Shift2Ascii[43] = {94,  59,  60,  61,  62,  63,  64,  91,  92,  93,  97,
                                            98,  99,  100, 101, 102, 103, 104, 105, 106, 107, 108,
                                            109, 110, 111, 112, 113, 114, 115, 116, 117, 118, 119,
                                            120, 121, 122, 95,  96,  127, 123, 124, 125, 126};

bool lookup_code49_word(const int32_t *runs, bool reversed, uint16_t &out_val, char &out_parity) {
    int32_t total = 0;
    int widths[8]{};
    for (int i = 0; i < 8; ++i) {
        int32_t r = runs[reversed ? (7 - i) : i];
        if (r <= 0) {
            return false;
        }
        widths[i] = r;
        total += r;
    }
    if (total < 16) {
        // Still allow scale=1 if each run >= 1, wait minimal valid sum is 8 (though widths sum 16)
        if (total < 8) {
            return false;
        }
    }

    // Largest-remainder quantization to 16 modules (bits sum to 16, each run in [1..6])
    int mods[8]{};
    double frac[8]{};
    int sum_mods = 0;
    for (int i = 0; i < 8; ++i) {
        double exact = (static_cast<double>(widths[i]) * 16.0) / static_cast<double>(total);
        int q = static_cast<int>(std::floor(exact + 1e-9));
        if (q < 1) {
            q = 1;
        }
        mods[i] = q;
        frac[i] = exact - q;
        sum_mods += q;
    }
    while (sum_mods < 16) {
        int best_i = 0;
        for (int i = 1; i < 8; ++i) {
            if (frac[i] > frac[best_i]) {
                best_i = i;
            }
        }
        ++mods[best_i];
        frac[best_i] = -1.0;
        ++sum_mods;
    }
    while (sum_mods > 16) {
        int best_i = -1;
        for (int i = 0; i < 8; ++i) {
            if (mods[i] > 1 && (best_i < 0 || frac[i] < frac[best_i])) {
                best_i = i;
            }
        }
        if (best_i < 0) {
            return false;
        }
        --mods[best_i];
        frac[best_i] = 2.0;
        --sum_mods;
    }

    uint16_t mask = 0;
    for (int i = 0; i < 8; ++i) {
        const uint16_t bit = ((i % 2) == 0) ? 1u : 0u;
        for (int k = 0; k < mods[i]; ++k) {
            mask = static_cast<uint16_t>((mask << 1) | bit);
        }
    }

    const uint32_t key = static_cast<uint32_t>(mask) << 16;
    auto it = std::lower_bound(kCode49PatternLookup.begin(), kCode49PatternLookup.end(), key);
    if (it == kCode49PatternLookup.end() || ((*it >> 16) != mask)) {
        return false;
    }
    out_parity = ((*it >> 15) & 1u) ? 'E' : 'O';
    out_val = static_cast<uint16_t>(*it & 0x7FFFu);
    return out_val < 2401;
}

struct Code49Row {
    int32_t y;
    std::array<uint8_t, 8> c;
    std::array<char, 4> parity;
    int table_row; // 0..7 matching kCode49RowParity, -1 if mismatch
    bool all_even;
};

bool try_parse_code49_row(const std::vector<int32_t> &runs, bool starts_with_bar, bool reversed,
                          int32_t y, Code49Row &out_row) {
    const size_t first_bar = starts_with_bar ? 0 : 1;
    // 35 runs: fwd = Start(1,1) + 4*8 + Stop(4); rev = rev(Stop)(4) + 4*8 + rev(Start)(1,1)
    if (runs.size() < first_bar + 35) {
        return false;
    }

    for (size_t s = first_bar; s + 35 <= runs.size(); s += 2) {
        int32_t total70 = 0;
        for (size_t k = 0; k < 35; ++k) {
            total70 += runs[s + k];
        }
        if (total70 < 35) {
            continue;
        }
        int32_t start0 = reversed ? runs[s + 34] : runs[s];
        int32_t start1 = reversed ? runs[s + 33] : runs[s + 1];
        int32_t stop_r = reversed ? runs[s] : runs[s + 34];

        // Start = "10", Stop = "1111"
        if (start0 * 70 < total70 * 4 / 10 || start0 * 70 > total70 * 18 / 10 ||
            start1 * 70 < total70 * 4 / 10 || start1 * 70 > total70 * 18 / 10 ||
            stop_r * 70 < total70 * 28 / 10 || stop_r * 70 > total70 * 52 / 10) {
            continue;
        }

        Code49Row row{};
        row.y = y;
        row.all_even = true;
        bool ok = true;
        for (int j = 0; j < 4; ++j) {
            const size_t off = reversed ? (s + 1 + static_cast<size_t>(3 - j) * 8)
                                        : (s + 2 + static_cast<size_t>(j) * 8);
            uint16_t w = 0;
            char par = '?';
            if (!lookup_code49_word(&runs[off], reversed, w, par)) {
                ok = false;
                break;
            }
            row.c[static_cast<size_t>(j * 2)] = static_cast<uint8_t>(w / 49);
            row.c[static_cast<size_t>(j * 2 + 1)] = static_cast<uint8_t>(w % 49);
            row.parity[static_cast<size_t>(j)] = par;
            if (par != 'E') {
                row.all_even = false;
            }
        }
        if (!ok) {
            continue;
        }

        // Verify per-row Mod-49 check character c[7]
        int row_sum = 0;
        for (int k = 0; k < 7; ++k) {
            row_sum += row.c[static_cast<size_t>(k)];
        }
        if ((row_sum % 49) != row.c[7]) {
            continue;
        }

        row.table_row = -1;
        for (int tr = 0; tr < 8; ++tr) {
            if (row.parity[0] == kCode49RowParity[tr][0] &&
                row.parity[1] == kCode49RowParity[tr][1] &&
                row.parity[2] == kCode49RowParity[tr][2] &&
                row.parity[3] == kCode49RowParity[tr][3]) {
                row.table_row = tr;
                break;
            }
        }
        if (row.table_row < 0) {
            continue;
        }

        out_row = row;
        return true;
    }
    return false;
}

bool decode_code49_grid(const std::vector<const Code49Row *> &grid, std::string &out_text) {
    const int rows = static_cast<int>(grid.size());
    if (rows < 2 || rows > 8 || !grid.back()->all_even) {
        return false;
    }
    for (int r = 0; r < rows - 1; ++r) {
        if (grid[static_cast<size_t>(r)]->table_row != r) {
            return false;
        }
    }

    const auto &last_c = grid.back()->c;
    const int rm = last_c[6];
    const int declared_rows = (rm / 7) + 2;
    const int mode = rm % 7;
    if (declared_rows != rows) {
        return false;
    }

    // Verify global X, Y, Z symbol check characters (ANSI/AIM BC6-2000 Section 2.4)
    int posn_val = 0;
    int x_count = rm * 20;
    int y_count = rm * 16;
    int z_count = rm * 38;
    for (int i = 0; i < rows - 1; ++i) {
        const auto &rc = grid[static_cast<size_t>(i)]->c;
        for (int j = 0; j < 4; ++j) {
            int lv = static_cast<int>(rc[static_cast<size_t>(2 * j)]) * 49 +
                     static_cast<int>(rc[static_cast<size_t>(2 * j + 1)]);
            x_count += kCode49XWeight[posn_val] * lv;
            y_count += kCode49YWeight[posn_val] * lv;
            z_count += kCode49ZWeight[posn_val] * lv;
            ++posn_val;
        }
    }
    if (rows > 6) {
        const int z_val = static_cast<int>(last_c[0]) * 49 + static_cast<int>(last_c[1]);
        if ((z_count % 2401) != z_val) {
            return false;
        }
    }
    {
        const int lv0 = static_cast<int>(last_c[0]) * 49 + static_cast<int>(last_c[1]);
        x_count += kCode49XWeight[posn_val] * lv0;
        y_count += kCode49YWeight[posn_val] * lv0;
        ++posn_val;
    }
    {
        const int y_val = static_cast<int>(last_c[2]) * 49 + static_cast<int>(last_c[3]);
        if ((y_count % 2401) != y_val) {
            return false;
        }
        x_count += kCode49XWeight[posn_val] * y_val;
    }
    {
        const int x_val = static_cast<int>(last_c[4]) * 49 + static_cast<int>(last_c[5]);
        if ((x_count % 2401) != x_val) {
            return false;
        }
    }

    // Collect data codewords from rows 0..rows-2 (7 codewords per row)
    std::vector<uint8_t> codewords;
    if (mode == 2) {
        codewords.push_back(48); // Starting Numeric Shift
    } else if (mode == 4) {
        codewords.push_back(43); // Starting Shift 1
    } else if (mode == 5) {
        codewords.push_back(44); // Starting Shift 2
    } else if (mode != 0) {
        return false;
    }

    std::vector<uint8_t> raw_cws;
    raw_cws.reserve(static_cast<size_t>(rows - 1) * 7);
    for (int r = 0; r < rows - 1; ++r) {
        const auto &rc = grid[static_cast<size_t>(r)]->c;
        for (int j = 0; j < 7; ++j) {
            raw_cws.push_back(rc[static_cast<size_t>(j)]);
        }
    }
    // Strip trailing Pad characters (48) at the end of the symbol
    size_t raw_end = raw_cws.size();
    while (raw_end > 0 && raw_cws[raw_end - 1] == 48) {
        --raw_end;
    }
    codewords.insert(codewords.end(), raw_cws.begin(),
                     raw_cws.begin() + static_cast<ptrdiff_t>(raw_end));

    // Decode intermediate string ('!', '&', '*' + C49_INSET) -> ASCII
    std::string text;
    size_t i = 0;
    int pending_shift = 0; // 1 = '!', 2 = '&'

    auto emit_inset_cw = [&](uint8_t cw) -> bool {
        if (cw >= 46) {
            return false;
        }
        if (cw == 43) {
            pending_shift = 1;
            return true;
        }
        if (cw == 44) {
            pending_shift = 2;
            return true;
        }
        if (cw == 45) {
            pending_shift = 0; // FNC1
            return true;
        }
        if (pending_shift == 1) {
            text.push_back(static_cast<char>(kCode49Shift1Ascii[cw]));
            pending_shift = 0;
        } else if (pending_shift == 2) {
            text.push_back(static_cast<char>(kCode49Shift2Ascii[cw]));
            pending_shift = 0;
        } else {
            text.push_back(kCode49Inset[cw]);
        }
        return true;
    };

    while (i < codewords.size()) {
        uint8_t cw = codewords[i];
        if (cw == 48) {
            // Numeric Encodation Segment: collect until next 48 or end
            ++i;
            size_t seg_start = i;
            while (i < codewords.size() && codewords[i] != 48) {
                ++i;
            }
            size_t pos = seg_start;
            while (pos < i) {
                const size_t rem = i - pos;
                if (rem == 1) {
                    if (codewords[pos] > 9) {
                        return false;
                    }
                    text.push_back(static_cast<char>('0' + codewords[pos]));
                    ++pos;
                } else if (rem == 2) {
                    int val = static_cast<int>(codewords[pos]) * 48 +
                              static_cast<int>(codewords[pos + 1]);
                    if (val > 999) {
                        return false;
                    }
                    char buf[4];
                    buf[0] = static_cast<char>('0' + (val / 100));
                    buf[1] = static_cast<char>('0' + ((val / 10) % 10));
                    buf[2] = static_cast<char>('0' + (val % 10));
                    text.append(buf, 3);
                    pos += 2;
                } else {
                    int val = static_cast<int>(codewords[pos]) * 48 * 48 +
                              static_cast<int>(codewords[pos + 1]) * 48 +
                              static_cast<int>(codewords[pos + 2]);
                    if (val >= 100000) {
                        int d4 = val - 100000;
                        if (d4 > 9999) {
                            return false;
                        }
                        char buf[4] = {static_cast<char>('0' + (d4 / 1000)),
                                       static_cast<char>('0' + ((d4 / 100) % 10)),
                                       static_cast<char>('0' + ((d4 / 10) % 10)),
                                       static_cast<char>('0' + (d4 % 10))};
                        text.append(buf, 4);
                    } else {
                        char buf[5] = {static_cast<char>('0' + (val / 10000)),
                                       static_cast<char>('0' + ((val / 1000) % 10)),
                                       static_cast<char>('0' + ((val / 100) % 10)),
                                       static_cast<char>('0' + ((val / 10) % 10)),
                                       static_cast<char>('0' + (val % 10))};
                        text.append(buf, 5);
                    }
                    pos += 3;
                }
            }
            if (i < codewords.size() && codewords[i] == 48) {
                ++i; // Consume exiting 48
            }
        } else {
            if (!emit_inset_cw(cw)) {
                return false;
            }
            ++i;
        }
    }

    if (text.empty()) {
        return false;
    }
    out_text = std::move(text);
    return true;
}

bool decode_code49_image(const GrayImageView &view, DecodedSymbol &out_symbol) {
    if (!view.is_valid() || view.height < 12) {
        return false;
    }

    std::vector<Code49Row> fwd_rows;
    std::vector<Code49Row> rev_rows;
    std::vector<int32_t> runs;
    std::vector<int32_t> rev_runs;

    const int32_t step = std::max<int32_t>(1, view.height / 128);
    for (int32_t y = 0; y < view.height; y += step) {
        bool starts_with_bar = false;
        extract_run_lengths_mode(view.row(y), view.width, ScanlineMode::LocalAdaptive, false, runs,
                                 starts_with_bar);
        if (runs.size() < 35) {
            continue;
        }
        Code49Row row{};
        if (try_parse_code49_row(runs, starts_with_bar, false, y, row)) {
            if (fwd_rows.empty() || fwd_rows.back().c != row.c ||
                fwd_rows.back().parity != row.parity) {
                fwd_rows.push_back(row);
            }
        } else {
            rev_runs.assign(runs.rbegin(), runs.rend());
            bool rev_bar = (runs.size() % 2 == 0) ? !starts_with_bar : starts_with_bar;
            if (try_parse_code49_row(rev_runs, rev_bar, true, y, row)) {
                if (rev_rows.empty() || rev_rows.back().c != row.c ||
                    rev_rows.back().parity != row.parity) {
                    rev_rows.push_back(row);
                }
            }
        }
    }

    for (const auto &attempt : std::array<std::pair<std::vector<Code49Row>, int32_t>, 2>{
             {{fwd_rows, 0}, {rev_rows, 180}}}) {
        const auto &rows_vec = attempt.first;
        const int32_t orient = attempt.second;
        if (rows_vec.size() < 2) {
            continue;
        }

        // Order rows vertically from top to bottom of the symbol (reverse y if 180-deg rotated)
        std::map<int, const Code49Row *> non_last;
        const Code49Row *last_row = nullptr;
        for (const auto &r : rows_vec) {
            if (r.all_even && r.c[6] < 56) {
                int declared = (r.c[6] / 7) + 2;
                if (declared >= 2 && declared <= 8 &&
                    (orient == 0 ? (last_row == nullptr || r.y >= last_row->y)
                                 : (last_row == nullptr || r.y <= last_row->y))) {
                    last_row = &r;
                }
            }
            if (r.table_row >= 0 && r.table_row < 7) {
                non_last.try_emplace(r.table_row, &r);
            }
        }
        if (!last_row) {
            continue;
        }
        const int declared = (last_row->c[6] / 7) + 2;
        if (declared < 2 || declared > 8) {
            continue;
        }
        std::vector<const Code49Row *> grid;
        grid.reserve(static_cast<size_t>(declared));
        bool complete = true;
        for (int r = 0; r < declared - 1; ++r) {
            auto it = non_last.find(r);
            if (it == non_last.end()) {
                complete = false;
                break;
            }
            grid.push_back(it->second);
        }
        if (!complete) {
            continue;
        }
        grid.push_back(last_row);

        std::string text;
        if (decode_code49_grid(grid, text)) {
            out_symbol.format = BARCODE_FORMAT_CODE_49;
            out_symbol.text = std::move(text);
            out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
            out_symbol.orientation_degrees = orient;
            out_symbol.bounding_box = barcode_rect_t{0, 0, view.width, view.height};
            out_symbol.decoder_id = "native_code49";
            return true;
        }
    }
    return false;
}

} // namespace

bool Stacked1DDecoder::decode_image(const GrayImageView &view, DecodedSymbol &out_symbol) const {
    if (target_format_ == BARCODE_FORMAT_CODE_16K) {
        return decode_code16k_image(view, out_symbol);
    }
    if (target_format_ == BARCODE_FORMAT_CODE_49) {
        return decode_code49_image(view, out_symbol);
    }
    return false;
}

} // namespace barcode
