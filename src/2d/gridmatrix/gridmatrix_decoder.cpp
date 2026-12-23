#include "gridmatrix_decoder.hpp"

#include "../common/adaptive_threshold.hpp"
#include "../common/bit_reader.hpp"
#include "../common/gf_rs.hpp"
#include "gridmatrix_tables.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode::twod {
namespace {

using gridmatrix::kGmB1;
using gridmatrix::kGmB2;
using gridmatrix::kGmDataCws;
using gridmatrix::kGmE1B3E2;
using gridmatrix::kGmN1;

constexpr char kGmNumNonDigits[] = " +-.,";

int gm_macromodule_index(int mpd, int x, int y) {
    const int d1 = std::min(x, mpd - y - 1);
    const int d2 = std::min(y, mpd - x - 1);
    const int r = std::min(d1, d2);
    const int m = (((mpd - 1) >> 1) - r) * 2 + 1;
    const int b = m * m - 1;
    int idx = 0;
    if (x == r) {
        idx = b - y + r;
    } else if (y == r) {
        idx = b - (m - 1) * 4 + (x - r);
    } else if (x == mpd - r - 1) {
        idx = b - (m - 1) * 3 + (y - r);
    } else {
        idx = b - (m - 1) - (x - r);
    }
    return idx << 1;
}

uint16_t gm_read_macromodule(const BitMatrix &modules, int x, int y) {
    const int ox = x * 6 + 1;
    const int oy = y * 6 + 1;
    uint16_t cw = 0;
    if (modules.get(ox + 2, oy)) {
        cw |= 0x2000u;
    }
    if (modules.get(ox + 3, oy)) {
        cw |= 0x1000u;
    }
    for (int r = 1; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            if (modules.get(ox + c, oy + r)) {
                cw |= static_cast<uint16_t>(1u << (15 - r * 4 - c));
            }
        }
    }
    return cw;
}

bool gm_decode_shift_char(BitReader &br, std::vector<uint8_t> &out) {
    // AIMD014 shift table: 6-bit value for punctuation/ASCII symbols
    uint32_t v = 0;
    if (!br.read_bits(6, v)) {
        return false;
    }
    // Map Table 10 shift codes (0..63) to ASCII
    static constexpr int8_t kShiftMap[64] = {
        0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C,
        0x0D, 0x0E, 0x0F, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19,
        0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F, ' ',  '!',  '"',  '#',  '$',  '%',  '&',
        '\'', '(',  ')',  '*',  '+',  ',',  '-',  '.',  '/',  ':',  ';',  '<',  '=',
        '>',  '?',  '@',  '[',  '\\', ']',  '^',  '_',  '`',  '{',  '|',  '}',
    };
    if (v < 64u) {
        out.push_back(static_cast<uint8_t>(kShiftMap[v]));
        return true;
    }
    return false;
}

bool decode_gridmatrix_bitstream(const std::vector<uint8_t> &data_cws,
                                 std::vector<uint8_t> &out_payload, std::string &out_text) {
    // Unpack 7-bit codewords into contiguous MSB-first bytes for BitReader
    std::vector<uint8_t> bytes((data_cws.size() * 7u + 7u) / 8u, 0);
    size_t bp = 0;
    for (uint8_t cw : data_cws) {
        for (int b = 6; b >= 0; --b) {
            if ((cw >> b) & 1u) {
                bytes[bp >> 3] |= static_cast<uint8_t>(0x80u >> (bp & 7u));
            }
            ++bp;
        }
    }

    BitReader br(bytes.data(), bytes.size());
    out_payload.clear();
    out_text.clear();

    enum class Mode { NONE = 0, CHN = 1, NUM = 2, LWR = 3, UPR = 4, MXD = 5, BYT = 7 };
    Mode mode = Mode::NONE;
    int num_pad = 0;
    std::vector<uint8_t> num_digits;

    auto flush_num = [&]() {
        if (!num_digits.empty()) {
            const size_t keep = (num_pad > 0 && num_pad < static_cast<int>(num_digits.size()))
                                    ? (num_digits.size() - static_cast<size_t>(num_pad))
                                    : num_digits.size();
            for (size_t i = 0; i < keep; ++i) {
                out_payload.push_back(num_digits[i]);
            }
            num_digits.clear();
            num_pad = 0;
        }
    };

    auto read_u = [&](int n, uint32_t &v) { return br.read_bits(n, v); };

    while (br.available() >= 4u) {
        if (mode == Mode::NONE) {
            uint32_t tag = 0;
            if (!read_u(4, tag) || tag == 0) {
                break;
            }
            if (tag == 1) {
                mode = Mode::CHN;
            } else if (tag == 2) {
                mode = Mode::NUM;
                uint32_t p = 0;
                if (!read_u(2, p)) {
                    return false;
                }
                num_pad = static_cast<int>(p);
            } else if (tag == 3) {
                mode = Mode::LWR;
            } else if (tag == 4) {
                mode = Mode::UPR;
            } else if (tag == 5) {
                mode = Mode::MXD;
            } else if (tag == 7) {
                mode = Mode::BYT;
            } else if (tag == 12) {
                uint32_t eci_hi = 0;
                if (!read_u(11, eci_hi)) {
                    return false;
                }
            } else {
                break;
            }
        } else if (mode == Mode::CHN) {
            uint32_t g = 0;
            if (!read_u(13, g) || g == 8160u) {
                break;
            }
            if (g == 8161u) {
                mode = Mode::NUM;
                uint32_t p = 0;
                if (!read_u(2, p)) {
                    return false;
                }
                num_pad = static_cast<int>(p);
            } else if (g == 8162u) {
                mode = Mode::LWR;
            } else if (g == 8163u) {
                mode = Mode::UPR;
            } else if (g == 8164u) {
                mode = Mode::MXD;
            } else if (g == 8165u) {
                mode = Mode::BYT;
            } else if (g == 7776u) {
                out_payload.push_back('\r');
                out_payload.push_back('\n');
            } else if (g >= 7777u && g <= 8032u) {
                out_payload.push_back(static_cast<uint8_t>(g - 7777u));
            } else if (g >= 8033u && g <= 8132u) {
                const int dd = static_cast<int>(g - 8033u);
                out_payload.push_back(static_cast<uint8_t>('0' + dd / 10));
                out_payload.push_back(static_cast<uint8_t>('0' + dd % 10));
            } else if (g < 7776u) {
                const int row = static_cast<int>(g) / 0x60;
                const int col = static_cast<int>(g) % 0x60;
                const uint8_t c1 =
                    static_cast<uint8_t>((row < 9) ? (0xA1 + row) : (0xB0 + row - 9));
                const uint8_t c2 = static_cast<uint8_t>(0xA0 + col);
                out_payload.push_back(c1);
                out_payload.push_back(c2);
            } else {
                break;
            }
        } else if (mode == Mode::NUM) {
            uint32_t g = 0;
            if (!read_u(10, g)) {
                break;
            }
            if (g == 1018u) {
                flush_num();
                break;
            }
            if (g >= 1019u && g <= 1023u) {
                flush_num();
                if (g == 1019u) {
                    mode = Mode::CHN;
                } else if (g == 1020u) {
                    mode = Mode::LWR;
                } else if (g == 1021u) {
                    mode = Mode::UPR;
                } else if (g == 1022u) {
                    mode = Mode::MXD;
                } else {
                    mode = Mode::BYT;
                }
            } else if (g >= 1000u && g <= 1017u) {
                // Pending nondigit punctuation inserted at position (g - 1000) % 3 in next triple
                const int idx = static_cast<int>(g - 1000u) / 3;
                const int pos = static_cast<int>(g - 1000u) % 3;
                uint32_t triple = 0;
                if (!read_u(10, triple) || triple >= 1000u) {
                    return false;
                }
                const char ch = (idx == 5) ? '\r' : kGmNumNonDigits[idx];
                const char d[3] = {static_cast<char>('0' + (triple / 100)),
                                   static_cast<char>('0' + ((triple / 10) % 10)),
                                   static_cast<char>('0' + (triple % 10))};
                for (int i = 0; i < 3; ++i) {
                    if (i == pos) {
                        num_digits.push_back(static_cast<uint8_t>(ch));
                        if (idx == 5) {
                            num_digits.push_back('\n');
                        }
                    }
                    num_digits.push_back(static_cast<uint8_t>(d[i]));
                }
            } else if (g < 1000u) {
                num_digits.push_back(static_cast<uint8_t>('0' + (g / 100)));
                num_digits.push_back(static_cast<uint8_t>('0' + ((g / 10) % 10)));
                num_digits.push_back(static_cast<uint8_t>('0' + (g % 10)));
            } else {
                break;
            }
        } else if (mode == Mode::UPR || mode == Mode::LWR) {
            const bool is_upr = (mode == Mode::UPR);
            uint32_t v = 0;
            if (!read_u(5, v)) {
                break;
            }
            if (v < 26u) {
                out_payload.push_back(static_cast<uint8_t>((is_upr ? 'A' : 'a') + v));
            } else if (v == 26u) {
                out_payload.push_back(' ');
            } else if (v == 27u) {
                break; // EOD
            } else if (v == 28u) {
                mode = Mode::CHN;
            } else if (v == 29u) {
                mode = Mode::NUM;
                uint32_t p = 0;
                if (!read_u(2, p)) {
                    return false;
                }
                num_pad = static_cast<int>(p);
            } else if (v == 30u) {
                mode = is_upr ? Mode::LWR : Mode::UPR;
            } else { // 31 -> 2-bit extension (total 7 bits)
                uint32_t ext = 0;
                if (!read_u(2, ext)) {
                    return false;
                }
                if (ext == 0u) { // 124
                    mode = Mode::MXD;
                } else if (ext == 1u) { // 125 shift
                    if (!gm_decode_shift_char(br, out_payload)) {
                        return false;
                    }
                } else if (ext == 2u) { // 126 byte
                    mode = Mode::BYT;
                }
            }
        } else if (mode == Mode::MXD) {
            uint32_t v = 0;
            if (!read_u(6, v)) {
                break;
            }
            if (v < 10u) {
                out_payload.push_back(static_cast<uint8_t>('0' + v));
            } else if (v < 36u) {
                out_payload.push_back(static_cast<uint8_t>('A' + (v - 10u)));
            } else if (v < 62u) {
                out_payload.push_back(static_cast<uint8_t>('a' + (v - 36u)));
            } else if (v == 62u) {
                out_payload.push_back(' ');
            } else { // 63 -> 4-bit extension (total 10 bits: 1008..1023)
                uint32_t ext = 0;
                if (!read_u(4, ext)) {
                    return false;
                }
                const uint32_t code = (63u << 4) | ext;
                if (code == 1008u) {
                    break;
                }
                if (code == 1009u) {
                    mode = Mode::CHN;
                } else if (code == 1010u) {
                    mode = Mode::NUM;
                    uint32_t p = 0;
                    if (!read_u(2, p)) {
                        return false;
                    }
                    num_pad = static_cast<int>(p);
                } else if (code == 1011u) {
                    mode = Mode::LWR;
                } else if (code == 1012u) {
                    mode = Mode::UPR;
                } else if (code == 1014u) {
                    if (!gm_decode_shift_char(br, out_payload)) {
                        return false;
                    }
                } else if (code == 1015u) {
                    mode = Mode::BYT;
                }
            }
        } else if (mode == Mode::BYT) {
            uint32_t cnt = 0;
            if (!read_u(9, cnt) || cnt == 0u || br.available() < cnt * 8u) {
                break;
            }
            for (uint32_t i = 0; i < cnt; ++i) {
                uint32_t b = 0;
                if (!read_u(8, b)) {
                    return false;
                }
                out_payload.push_back(static_cast<uint8_t>(b));
            }
            mode = Mode::NONE;
        }
    }

    flush_num();
    if (out_payload.empty()) {
        return false;
    }
    out_text.assign(reinterpret_cast<const char *>(out_payload.data()), out_payload.size());
    return true;
}

void add_unique_gm(std::vector<DecodedSymbol> &out, DecodedSymbol sym) {
    for (const auto &e : out) {
        if (e.format == sym.format && e.text == sym.text && e.payload == sym.payload) {
            return;
        }
    }
    out.push_back(std::move(sym));
}

bool check_gm_checkerboard(const BitMatrix &bm, int mpd) {
    int ok = 0;
    int total = 0;
    for (int x = 0; x < mpd; ++x) {
        const bool expect_dark = !(x & 1);
        const int px = x * 6;
        for (int i = 0; i < 6; ++i) {
            ++total;
            if (bm.get(px + i, 0) == expect_dark) {
                ++ok;
            }
        }
    }
    return ok * 10 >= total * 9;
}

} // namespace

bool decode_gridmatrix_module_matrix(const BitMatrix &modules, DecodedSymbol &out_symbol) {
    const int size = modules.width();
    if (size != modules.height() || size < 18 || size > 162 || (size - 6) % 12 != 0) {
        return false;
    }
    const int layers = (size - 6) / 12;
    if (layers < 1 || layers > 13) {
        return false;
    }
    const int mpd = 1 + 2 * layers;
    if (!check_gm_checkerboard(modules, mpd)) {
        return false;
    }

    // Read outer ring layer ID to determine ecc_level (1..5)
    int ecc_candidates[5] = {};
    int total_cws = mpd * mpd * 2;
    std::vector<uint8_t> cws(static_cast<size_t>(total_cws), 0);
    for (int y = 0; y < mpd; ++y) {
        for (int x = 0; x < mpd; ++x) {
            const int idx = gm_macromodule_index(mpd, x, y);
            const uint16_t raw = gm_read_macromodule(modules, x, y);
            cws[static_cast<size_t>(idx)] = static_cast<uint8_t>(raw & 0x7Fu);
            cws[static_cast<size_t>(idx + 1)] = static_cast<uint8_t>((raw >> 7) & 0x7Fu);
            if (x == 0 || y == 0 || x == mpd - 1 || y == mpd - 1) {
                const int id = (modules.get(x * 6 + 1, y * 6 + 1) ? 2 : 0) |
                               (modules.get(x * 6 + 2, y * 6 + 1) ? 1 : 0);
                // Invert layer_id mapping for outer layer (i = layers)
                for (int ec = (layers == 1 ? 2 : 1); ec <= 5; ++ec) {
                    const int exp_id = (ec == 1) ? (3 - (layers & 3)) : ((layers + 5 - ec) & 3);
                    if (id == exp_id) {
                        ++ecc_candidates[ec - 1];
                    }
                }
            }
        }
    }

    // Try candidate ECC levels ordered by vote count
    std::vector<int> ec_order;
    for (int ec = (layers == 1 ? 2 : 1); ec <= 5; ++ec) {
        ec_order.push_back(ec);
    }
    std::sort(ec_order.begin(), ec_order.end(),
              [&](int a, int b) { return ecc_candidates[a - 1] > ecc_candidates[b - 1]; });

    static const GfField kGf128(0x89, 128, 1);
    const int n1 = kGmN1[layers - 1];
    const int b1 = kGmB1[layers - 1];
    const int n2 = n1 - 1;
    const int b2 = kGmB2[layers - 1];
    const int num_blocks = b1 + b2;

    for (int ecc_level : ec_order) {
        const int base = (layers - 1) * 15 + (ecc_level - 1) * 3;
        const int e1 = kGmE1B3E2[base];
        const int b3 = kGmE1B3E2[base + 1];
        const int e2 = kGmE1B3E2[base + 2];
        const int tot_data = kGmDataCws[(layers - 1) * 5 + (ecc_level - 1)];
        if (tot_data <= 0) {
            continue;
        }

        std::vector<uint8_t> data;
        data.reserve(static_cast<size_t>(tot_data));
        bool ok = true;
        for (int i = 0; i < num_blocks; ++i) {
            const int blk_sz = (i < b1) ? n1 : n2;
            const int ec_sz = (i < b3) ? e1 : e2;
            const int d_sz = blk_sz - ec_sz;
            if (d_sz <= 0 || ec_sz <= 0) {
                ok = false;
                break;
            }
            std::vector<int> blk(static_cast<size_t>(blk_sz), 0);
            for (int j = 0; j < blk_sz; ++j) {
                blk[static_cast<size_t>(j)] = cws[static_cast<size_t>(num_blocks * j + i)];
            }
            if (!rs_decode_gf2m(kGf128, blk, ec_sz)) {
                ok = false;
                break;
            }
            for (int j = 0; j < d_sz; ++j) {
                data.push_back(static_cast<uint8_t>(blk[static_cast<size_t>(j)]));
            }
        }
        if (!ok) {
            continue;
        }
        std::vector<uint8_t> payload;
        std::string text;
        if (decode_gridmatrix_bitstream(data, payload, text)) {
            out_symbol.format = BARCODE_FORMAT_GRID_MATRIX;
            out_symbol.payload = std::move(payload);
            out_symbol.text = std::move(text);
            out_symbol.decoder_id = "gridmatrix_native";
            return true;
        }
    }
    return false;
}

void decode_gridmatrix_from_matrix(const BitMatrix &bits, int32_t base_orientation,
                                   std::vector<DecodedSymbol> &out_symbols) {
    const int w = bits.width();
    const int h = bits.height();
    if (w < 18 || h < 18) {
        return;
    }

    auto try_oriented = [&](const BitMatrix &bm, int32_t orient) -> bool {
        const int bw = bm.width();
        const int bh = bm.height();
        int x0 = bw, y0 = bh, x1 = -1, y1 = -1;
        for (int y = 0; y < bh; ++y) {
            for (int x = 0; x < bw; ++x) {
                if (bm.get(x, y)) {
                    x0 = std::min(x0, x);
                    x1 = std::max(x1, x);
                    y0 = std::min(y0, y);
                    y1 = std::max(y1, y);
                }
            }
        }
        if (x1 <= x0 || y1 <= y0) {
            return false;
        }
        const int span_w = x1 - x0 + 1;
        const int span_h = y1 - y0 + 1;
        if (std::abs(span_w - span_h) > std::max(4, span_w / 10)) {
            return false;
        }
        const float span = 0.5f * static_cast<float>(span_w + span_h);
        for (int layers = 1; layers <= 13; ++layers) {
            const int mod_sz = 6 + 12 * layers;
            const float step = span / static_cast<float>(mod_sz);
            if (step < 1.0f) {
                break;
            }
            BitMatrix grid(mod_sz, mod_sz);
            for (int r = 0; r < mod_sz; ++r) {
                const int py = y0 + static_cast<int>((static_cast<float>(r) + 0.5f) * step);
                for (int c = 0; c < mod_sz; ++c) {
                    const int px = x0 + static_cast<int>((static_cast<float>(c) + 0.5f) * step);
                    if (bm.get(px, py)) {
                        grid.set(c, r, true);
                    }
                }
            }
            DecodedSymbol sym;
            if (decode_gridmatrix_module_matrix(grid, sym)) {
                sym.orientation_degrees = orient;
                sym.bounding_box = barcode_rect_t{x0, y0, span_w, span_h};
                add_unique_gm(out_symbols, std::move(sym));
                return true;
            }
        }
        return false;
    };

    if (try_oriented(bits, base_orientation)) {
        return;
    }
    BitMatrix r = bits;
    for (int deg : {90, 180, 270}) {
        r = r.rotate_90_cw();
        if (try_oriented(r, (base_orientation + deg) % 360)) {
            return;
        }
    }
}

bool decode_gridmatrix_image(const GrayImageView &view, std::vector<DecodedSymbol> &out_symbols) {
    const size_t before = out_symbols.size();
    {
        BitMatrix b = binarize_otsu(view, false);
        decode_gridmatrix_from_matrix(b, 0, out_symbols);
    }
    if (out_symbols.size() == before) {
        BitMatrix b = binarize_adaptive(view, false);
        decode_gridmatrix_from_matrix(b, 0, out_symbols);
    }
    if (out_symbols.size() == before) {
        BitMatrix b = binarize_otsu(view, true);
        decode_gridmatrix_from_matrix(b, 0, out_symbols);
    }
    return out_symbols.size() > before;
}

} // namespace barcode::twod
