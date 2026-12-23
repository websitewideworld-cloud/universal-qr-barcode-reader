#include "hanxin_decoder.hpp"

#include "../common/adaptive_threshold.hpp"
#include "../common/bit_reader.hpp"
#include "../common/gf_rs.hpp"
#include "hanxin_tables.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode::twod {
namespace {

using hanxin::kHxModuleK;
using hanxin::kHxModuleM;
using hanxin::kHxModuleR;
using hanxin::kHxTableD1;
using hanxin::kHxTotalCodewords;

// 0x00 = data module, 0x10 = reserved white, 0x11 = reserved black
void place_finder_tl(std::vector<uint8_t> &grid, int size) {
    static constexpr uint8_t kF[7] = {0x7F, 0x40, 0x5F, 0x50, 0x57, 0x57, 0x57};
    for (int y = 0; y < 7; ++y) {
        for (int x = 0; x < 7; ++x) {
            grid[static_cast<size_t>(y * size + x)] = (kF[y] & (0x40 >> x)) ? 0x11u : 0x10u;
        }
    }
}

void place_finder_tr_bl(std::vector<uint8_t> &grid, int size, int ox, int oy) {
    static constexpr uint8_t kF[7] = {0x7F, 0x01, 0x7D, 0x05, 0x75, 0x75, 0x75};
    for (int y = 0; y < 7; ++y) {
        for (int x = 0; x < 7; ++x) {
            grid[static_cast<size_t>((oy + y) * size + (ox + x))] =
                (kF[y] & (0x40 >> x)) ? 0x11u : 0x10u;
        }
    }
}

void place_finder_br(std::vector<uint8_t> &grid, int size) {
    static constexpr uint8_t kF[7] = {0x75, 0x75, 0x75, 0x05, 0x7D, 0x01, 0x7F};
    const int o = size - 7;
    for (int y = 0; y < 7; ++y) {
        for (int x = 0; x < 7; ++x) {
            grid[static_cast<size_t>((o + y) * size + (o + x))] =
                (kF[y] & (0x40 >> x)) ? 0x11u : 0x10u;
        }
    }
}

void safe_plot(std::vector<uint8_t> &grid, int size, int x, int y, uint8_t val) {
    if (x >= 0 && x < size && y >= 0 && y < size && grid[static_cast<size_t>(y * size + x)] == 0) {
        grid[static_cast<size_t>(y * size + x)] = val;
    }
}

void plot_alignment(std::vector<uint8_t> &grid, int size, int x, int y, int w, int h) {
    safe_plot(grid, size, x, y, 0x11);
    safe_plot(grid, size, x - 1, y + 1, 0x10);
    for (int i = 1; i <= w; ++i) {
        safe_plot(grid, size, x - i, y, 0x11);
        safe_plot(grid, size, x - i - 1, y + 1, 0x10);
    }
    for (int i = 1; i < h; ++i) {
        safe_plot(grid, size, x, y + i, 0x11);
        safe_plot(grid, size, x - 1, y + i + 1, 0x10);
    }
}

void plot_assistant(std::vector<uint8_t> &grid, int size, int x, int y) {
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            safe_plot(grid, size, x + dx, y + dy, (dx == 0 && dy == 0) ? 0x11u : 0x10u);
        }
    }
}

std::vector<uint8_t> build_function_mask(int size, int version) {
    std::vector<uint8_t> grid(static_cast<size_t>(size * size), 0);
    place_finder_tl(grid, size);
    place_finder_tr_bl(grid, size, 0, size - 7);
    place_finder_tr_bl(grid, size, size - 7, 0);
    place_finder_br(grid, size);

    for (int i = 0; i < 8; ++i) {
        grid[static_cast<size_t>(7 * size + i)] = 0x10;
        grid[static_cast<size_t>(i * size + 7)] = 0x10;
        grid[static_cast<size_t>(7 * size + (size - i - 1))] = 0x10;
        grid[static_cast<size_t>((size - i - 1) * size + 7)] = 0x10;
        grid[static_cast<size_t>(i * size + (size - 8))] = 0x10;
        grid[static_cast<size_t>((size - 8) * size + i)] = 0x10;
        grid[static_cast<size_t>((size - 8) * size + (size - i - 1))] = 0x10;
        grid[static_cast<size_t>((size - i - 1) * size + (size - 8))] = 0x10;
    }

    for (int i = 0; i < 9; ++i) {
        grid[static_cast<size_t>(8 * size + i)] = 0x10;
        grid[static_cast<size_t>(i * size + 8)] = 0x10;
        grid[static_cast<size_t>(8 * size + (size - i - 1))] = 0x10;
        grid[static_cast<size_t>((size - i - 1) * size + 8)] = 0x10;
        grid[static_cast<size_t>(i * size + (size - 9))] = 0x10;
        grid[static_cast<size_t>((size - 9) * size + i)] = 0x10;
        grid[static_cast<size_t>((size - 9) * size + (size - i - 1))] = 0x10;
        grid[static_cast<size_t>((size - i - 1) * size + (size - 9))] = 0x10;
    }

    if (version > 3) {
        const int k = kHxModuleK[version - 1];
        const int r = kHxModuleR[version - 1];
        const int m = kHxModuleM[version - 1];

        int y = 0, mod_y = 0;
        do {
            const int mh = (mod_y < m) ? k : (r - 1);
            if ((mod_y & 1) == 0) {
                if ((m & 1) == 1) {
                    plot_assistant(grid, size, 0, y);
                }
            } else {
                if ((m & 1) == 0) {
                    plot_assistant(grid, size, 0, y);
                }
                plot_assistant(grid, size, size - 1, y);
            }
            ++mod_y;
            y += mh;
        } while (y < size);

        int x = size - 1, mod_x = 0;
        do {
            const int mw = (mod_x < m) ? k : (r - 1);
            if ((mod_x & 1) == 0) {
                if ((m & 1) == 1) {
                    plot_assistant(grid, size, x, size - 1);
                }
            } else {
                if ((m & 1) == 0) {
                    plot_assistant(grid, size, x, size - 1);
                }
                plot_assistant(grid, size, x, 0);
            }
            ++mod_x;
            x -= mw;
        } while (x >= 0);

        int col_sw = 1;
        y = 0;
        mod_y = 0;
        do {
            const int mh = (mod_y < m) ? k : (r - 1);
            int row_sw = col_sw;
            col_sw ^= 1;
            x = size - 1;
            mod_x = 0;
            do {
                const int mw = (mod_x < m) ? k : (r - 1);
                if (row_sw) {
                    if (!(y == 0 && x == size - 1)) {
                        plot_alignment(grid, size, x, y, mw, mh);
                    }
                    row_sw = 0;
                } else {
                    row_sw = 1;
                }
                ++mod_x;
                x -= mw;
            } while (x >= 0);
            ++mod_y;
            y += mh;
        } while (y < size);
    }
    return grid;
}

bool mask_bit_set(int mask, int x, int y) {
    const int j = x + 1;
    const int i = y + 1;
    switch (mask) {
    case 0:
        return false;
    case 1:
        return ((i + j) & 1) == 0;
    case 2:
        return (((i + j) % 3 + j % 3) & 1) == 0;
    case 3:
        return ((i % j + j % i + i % 3 + j % 3) & 1) == 0;
    default:
        return false;
    }
}

bool decode_function_info(const BitMatrix &modules, int copy_idx, int &out_version,
                          int &out_ecc_level, int &out_mask) {
    const int size = modules.width();
    uint8_t fi[34] = {};
    for (int i = 0; i < 9; ++i) {
        if (copy_idx == 0) {
            fi[i] = modules.get(i, 8) ? 1u : 0u;
            fi[i + 8] = modules.get(8, 8 - i) ? 1u : 0u;
            fi[i + 17] = modules.get(size - 1 - 8, i) ? 1u : 0u;
            if (i + 25 < 34) {
                fi[i + 25] = modules.get(size - 1 - 8 + i, 8) ? 1u : 0u;
            }
        } else {
            fi[i] = modules.get(size - i - 1, size - 8 - 1) ? 1u : 0u;
            fi[i + 8] = modules.get(size - 8 - 1, size - 8 - 1 + i) ? 1u : 0u;
            fi[i + 17] = modules.get(8, size - 1 - i) ? 1u : 0u;
            if (i + 25 < 34) {
                fi[i + 25] = modules.get(8 - i, size - 1 - 8) ? 1u : 0u;
            }
        }
    }

    // 7 nibbles = 3 data + 4 ECC in GF(2^4), poly 0x13, fcr = 1
    std::vector<int> cw(7, 0);
    for (int i = 0; i < 7; ++i) {
        int v = 0;
        for (int j = 0; j < 4; ++j) {
            v = (v << 1) | fi[i * 4 + j];
        }
        cw[static_cast<size_t>(i)] = v;
    }

    if (!rs_decode_gf2m(GfField::aztec_16(), cw, 4)) {
        return false;
    }

    const int bits12 = (cw[0] << 8) | (cw[1] << 4) | cw[2];
    const int ver_plus_20 = (bits12 >> 4) & 0xFF;
    const int version = ver_plus_20 - 20;
    const int ecc_level = ((bits12 >> 2) & 0x03) + 1;
    const int mask = bits12 & 0x03;

    if (version < 1 || version > 84 || (21 + version * 2) != size || ecc_level < 1 ||
        ecc_level > 4 || mask < 0 || mask > 3) {
        return false;
    }
    out_version = version;
    out_ecc_level = ecc_level;
    out_mask = mask;
    return true;
}

int text1_to_ascii(int v) {
    if (v >= 0 && v <= 9) {
        return '0' + v;
    }
    if (v >= 10 && v <= 35) {
        return 'A' + (v - 10);
    }
    if (v >= 36 && v <= 61) {
        return 'a' + (v - 36);
    }
    return -1;
}

int text2_to_ascii(int v) {
    if (v >= 0 && v <= 27) {
        return v;
    }
    if (v >= 28 && v <= 43) {
        return ' ' + (v - 28);
    }
    if (v >= 44 && v <= 50) {
        return ':' + (v - 44);
    }
    if (v >= 51 && v <= 56) {
        return '[' + (v - 51);
    }
    if (v >= 57 && v <= 61) {
        return '{' + (v - 57);
    }
    return -1;
}

bool decode_hanxin_bitstream(const std::vector<uint8_t> &data_bytes,
                             std::vector<uint8_t> &out_payload, std::string &out_text) {
    BitReader br(data_bytes.data(), data_bytes.size());
    out_payload.clear();
    out_text.clear();

    auto read_int = [&](int n) -> int {
        uint32_t v = 0;
        return br.read_bits(n, v) ? static_cast<int>(v) : -1;
    };

    while (br.available() >= 4u) {
        const int mode = read_int(4);
        if (mode <= 0) {
            break; // End / padding
        }
        if (mode == 1) {
            // Numeric mode (10-bit triples, terminators 1021/1022/1023)
            std::vector<int> vals;
            int last_len = 3;
            while (br.available() >= 10u) {
                const int v = read_int(10);
                if (v < 0) {
                    return false;
                }
                if (v == 1021) {
                    last_len = 1;
                    break;
                }
                if (v == 1022) {
                    last_len = 2;
                    break;
                }
                if (v == 1023) {
                    last_len = 3;
                    break;
                }
                if (v >= 1000) {
                    return false;
                }
                vals.push_back(v);
            }
            for (size_t i = 0; i < vals.size(); ++i) {
                const int v = vals[i];
                const int cnt = (i + 1 == vals.size()) ? last_len : 3;
                if (cnt == 1) {
                    out_payload.push_back(static_cast<uint8_t>('0' + (v % 10)));
                } else if (cnt == 2) {
                    out_payload.push_back(static_cast<uint8_t>('0' + ((v / 10) % 10)));
                    out_payload.push_back(static_cast<uint8_t>('0' + (v % 10)));
                } else {
                    out_payload.push_back(static_cast<uint8_t>('0' + ((v / 100) % 10)));
                    out_payload.push_back(static_cast<uint8_t>('0' + ((v / 10) % 10)));
                    out_payload.push_back(static_cast<uint8_t>('0' + (v % 10)));
                }
            }
        } else if (mode == 2) {
            // Text mode (6-bit submodes 1 & 2, 62 = switch, 63 = term)
            int submode = 1;
            while (br.available() >= 6u) {
                const int v = read_int(6);
                if (v < 0) {
                    return false;
                }
                if (v == 63) {
                    break;
                }
                if (v == 62) {
                    submode = (submode == 1) ? 2 : 1;
                    continue;
                }
                const int ch = (submode == 1) ? text1_to_ascii(v) : text2_to_ascii(v);
                if (ch < 0) {
                    return false;
                }
                out_payload.push_back(static_cast<uint8_t>(ch));
            }
        } else if (mode == 3) {
            // Binary mode (13-bit byte count + raw bytes)
            if (br.available() < 13u) {
                return false;
            }
            const int cnt = read_int(13);
            if (cnt <= 0 || br.available() < static_cast<size_t>(cnt) * 8u) {
                return false;
            }
            for (int i = 0; i < cnt; ++i) {
                out_payload.push_back(static_cast<uint8_t>(read_int(8)));
            }
        } else if (mode == 4 || mode == 5) {
            // Common Chinese Region 1 (4) / Region 2 (5) -> raw GB18030 2-byte pairs
            int cur = mode;
            bool done = false;
            while (!done && br.available() >= 12u) {
                const int g = read_int(12);
                if (g < 0) {
                    return false;
                }
                if (g == 4095) {
                    done = true;
                } else if (g == 4094) {
                    cur = (cur == 4) ? 5 : 4;
                } else if (cur == 4) {
                    uint8_t b1 = 0, b2 = 0;
                    if (g < 0xEB0) {
                        b1 = static_cast<uint8_t>(0xB0 + g / 0x5E);
                        b2 = static_cast<uint8_t>(0xA1 + g % 0x5E);
                    } else if (g < 0xFCA) {
                        const int t = g - 0xEB0;
                        b1 = static_cast<uint8_t>(0xA1 + t / 0x5E);
                        b2 = static_cast<uint8_t>(0xA1 + t % 0x5E);
                    } else {
                        b1 = 0xA8;
                        b2 = static_cast<uint8_t>(0xA1 + (g - 0xFCA));
                    }
                    out_payload.push_back(b1);
                    out_payload.push_back(b2);
                } else {
                    const uint8_t b1 = static_cast<uint8_t>(0xD8 + g / 0x5E);
                    const uint8_t b2 = static_cast<uint8_t>(0xA1 + g % 0x5E);
                    out_payload.push_back(b1);
                    out_payload.push_back(b2);
                }
            }
        } else if (mode == 6) {
            // Double-byte GB18030
            while (br.available() >= 15u) {
                const int g = read_int(15);
                if (g < 0) {
                    return false;
                }
                if (g == 32767) {
                    break;
                }
                const int b1 = 0x81 + (g / 0xBE);
                const int rem = g % 0xBE;
                const int b2 = (rem <= 0x3E) ? (0x40 + rem) : (0x41 + rem);
                out_payload.push_back(static_cast<uint8_t>(b1));
                out_payload.push_back(static_cast<uint8_t>(b2));
            }
        } else if (mode == 7) {
            // Four-byte GB18030 (21-bit value, no terminator)
            if (br.available() < 21u) {
                return false;
            }
            int g = read_int(21);
            if (g < 0) {
                return false;
            }
            const int b1 = 0x81 + (g / 0x3138);
            g %= 0x3138;
            const int b2 = 0x30 + (g / 0x04EC);
            g %= 0x04EC;
            const int b3 = 0x81 + (g / 0x0A);
            const int b4 = 0x30 + (g % 0x0A);
            out_payload.push_back(static_cast<uint8_t>(b1));
            out_payload.push_back(static_cast<uint8_t>(b2));
            out_payload.push_back(static_cast<uint8_t>(b3));
            out_payload.push_back(static_cast<uint8_t>(b4));
        } else if (mode == 8) {
            // ECI assignment — skip header cleanly
            if (br.available() < 8u) {
                return false;
            }
            const int b0 = read_int(8);
            if ((b0 & 0x80) == 0) {
                // 8-bit ECI consumed
            } else if ((b0 & 0xC0) == 0x80) {
                if (br.available() < 8u) {
                    return false;
                }
                (void)read_int(8);
            } else if ((b0 & 0xE0) == 0xC0) {
                if (br.available() < 16u) {
                    return false;
                }
                (void)read_int(16);
            }
        } else {
            return false;
        }
    }

    if (out_payload.empty()) {
        return false;
    }
    out_text.assign(reinterpret_cast<const char *>(out_payload.data()), out_payload.size());
    return true;
}

bool match_tl_finder_at(const BitMatrix &bits, int x, int y, int step) {
    static constexpr uint8_t kF[7] = {0x7F, 0x40, 0x5F, 0x50, 0x57, 0x57, 0x57};
    int hits = 0;
    for (int fy = 0; fy < 7; ++fy) {
        const int py = y + fy * step + step / 2;
        if (py < 0 || py >= bits.height()) {
            return false;
        }
        for (int fx = 0; fx < 7; ++fx) {
            const int px = x + fx * step + step / 2;
            if (px < 0 || px >= bits.width()) {
                return false;
            }
            const bool exp_dark = (kF[fy] & (0x40 >> fx)) != 0;
            if (bits.get(px, py) == exp_dark) {
                ++hits;
            }
        }
    }
    return hits >= 46; // Allow slight edge aliasing out of 49 finder modules
}

void add_unique_hx(std::vector<DecodedSymbol> &out, DecodedSymbol sym) {
    for (const auto &e : out) {
        if (e.format == sym.format && e.text == sym.text && e.payload == sym.payload) {
            return;
        }
    }
    out.push_back(std::move(sym));
}

} // namespace

bool decode_hanxin_module_matrix(const BitMatrix &modules, DecodedSymbol &out_symbol) {
    const int size = modules.width();
    if (size != modules.height() || size < 23 || size > 189 || ((size - 21) & 1) != 0) {
        return false;
    }

    int version = 0, ecc_level = 0, mask = 0;
    if (!decode_function_info(modules, 0, version, ecc_level, mask) &&
        !decode_function_info(modules, 1, version, ecc_level, mask)) {
        return false;
    }

    const int total_cw = kHxTotalCodewords[version - 1];
    const auto fn_grid = build_function_mask(size, version);

    std::vector<uint8_t> picket(static_cast<size_t>(total_cw), 0);
    int bit_idx = 0;
    const int max_bits = total_cw * 8;
    for (int y = 0; y < size && bit_idx < max_bits; ++y) {
        for (int x = 0; x < size && bit_idx < max_bits; ++x) {
            if (fn_grid[static_cast<size_t>(y * size + x)] == 0) {
                const bool raw = modules.get(x, y);
                const bool bit = mask_bit_set(mask, x, y) ? !raw : raw;
                if (bit) {
                    picket[static_cast<size_t>(bit_idx >> 3)] |=
                        static_cast<uint8_t>(0x80u >> (bit_idx & 7));
                }
                ++bit_idx;
            }
        }
    }
    if (bit_idx < max_bits) {
        return false;
    }

    // Undo 13-stripe picket-fence interleaving
    std::vector<uint8_t> fullstream(static_cast<size_t>(total_cw), 0);
    int in_pos = 0;
    for (int start = 0; start < 13; ++start) {
        for (int i = start; i < total_cw; i += 13) {
            fullstream[static_cast<size_t>(i)] = picket[static_cast<size_t>(in_pos++)];
        }
    }

    // GF(2^8), poly 0x163, fcr = 1 Reed-Solomon block decoding
    static const GfField kGf256Hx(0x163, 256, 1);
    const int d1_pos = (version - 1) * 36 + (ecc_level - 1) * 9;
    std::vector<uint8_t> data_bytes;
    data_bytes.reserve(static_cast<size_t>(total_cw));

    int fs_pos = 0;
    for (int b = 0; b < 3; ++b) {
        const int batch_size = kHxTableD1[d1_pos + 3 * b];
        const int data_len = kHxTableD1[d1_pos + 3 * b + 1];
        const int ecc_len = kHxTableD1[d1_pos + 3 * b + 2];
        for (int blk = 0; blk < batch_size; ++blk) {
            if (fs_pos + data_len + ecc_len > total_cw) {
                return false;
            }
            std::vector<int> block(static_cast<size_t>(data_len + ecc_len), 0);
            for (int j = 0; j < data_len + ecc_len; ++j) {
                block[static_cast<size_t>(j)] = fullstream[static_cast<size_t>(fs_pos++)];
            }
            if (!rs_decode_gf2m(kGf256Hx, block, ecc_len)) {
                return false;
            }
            for (int j = 0; j < data_len; ++j) {
                data_bytes.push_back(static_cast<uint8_t>(block[static_cast<size_t>(j)]));
            }
        }
    }

    std::vector<uint8_t> payload;
    std::string text;
    if (!decode_hanxin_bitstream(data_bytes, payload, text)) {
        return false;
    }

    out_symbol.format = BARCODE_FORMAT_HAN_XIN;
    out_symbol.payload = std::move(payload);
    out_symbol.text = std::move(text);
    out_symbol.decoder_id = "hanxin_native";
    return true;
}

void decode_hanxin_from_matrix(const BitMatrix &bits, int32_t base_orientation,
                               std::vector<DecodedSymbol> &out_symbols) {
    const int w = bits.width();
    const int h = bits.height();
    if (w < 23 || h < 23) {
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
        // Find matching module size (23..189 odd) using top-left finder signature
        for (int mod_sz = 23; mod_sz <= 189; mod_sz += 2) {
            const float step_f = span / static_cast<float>(mod_sz);
            if (step_f < 1.0f) {
                break;
            }
            const int step_i = std::max(1, static_cast<int>(std::lround(step_f)));
            if (!match_tl_finder_at(bm, x0, y0, step_i)) {
                continue;
            }
            BitMatrix grid(mod_sz, mod_sz);
            for (int r = 0; r < mod_sz; ++r) {
                const int py = y0 + static_cast<int>((static_cast<float>(r) + 0.5f) * step_f);
                for (int c = 0; c < mod_sz; ++c) {
                    const int px = x0 + static_cast<int>((static_cast<float>(c) + 0.5f) * step_f);
                    if (bm.get(px, py)) {
                        grid.set(c, r, true);
                    }
                }
            }
            DecodedSymbol sym;
            if (decode_hanxin_module_matrix(grid, sym)) {
                sym.orientation_degrees = orient;
                sym.bounding_box = barcode_rect_t{x0, y0, span_w, span_h};
                add_unique_hx(out_symbols, std::move(sym));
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

bool decode_hanxin_image(const GrayImageView &view, std::vector<DecodedSymbol> &out_symbols) {
    const size_t before = out_symbols.size();
    {
        BitMatrix b = binarize_otsu(view, false);
        decode_hanxin_from_matrix(b, 0, out_symbols);
    }
    if (out_symbols.size() == before) {
        BitMatrix b = binarize_adaptive(view, false);
        decode_hanxin_from_matrix(b, 0, out_symbols);
    }
    if (out_symbols.size() == before) {
        BitMatrix b = binarize_otsu(view, true);
        decode_hanxin_from_matrix(b, 0, out_symbols);
    }
    return out_symbols.size() > before;
}

} // namespace barcode::twod
