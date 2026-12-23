#include "codeone_decoder.hpp"

#include "../common/adaptive_threshold.hpp"
#include "../common/gf_rs.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode::twod {
namespace {

struct CodeOneSpec {
    int version; // 1..8 (A..H)
    int width;
    int height;
    int data_cw;
    int ecc_cw;
    int blocks;
    int data_blk;
    int ecc_blk;
    int grid_w;
    int grid_h;
    int finder_row;
    int finder_rows;
    int finder_full;
};

constexpr CodeOneSpec kSpecs[8] = {
    {1, 18, 16, 10, 10, 1, 10, 10, 4, 5, 6, 3, 1},          // A
    {2, 22, 22, 19, 16, 1, 19, 16, 5, 7, 8, 4, 1},          // B
    {3, 32, 28, 44, 26, 1, 44, 26, 7, 10, 11, 4, 2},        // C
    {4, 42, 40, 91, 44, 1, 91, 44, 9, 15, 16, 5, 1},        // D
    {5, 54, 52, 182, 70, 1, 182, 70, 12, 21, 22, 5, 2},     // E
    {6, 76, 70, 370, 140, 2, 185, 70, 17, 30, 31, 5, 3},    // F
    {7, 98, 104, 732, 280, 4, 183, 70, 22, 46, 47, 6, 2},   // G
    {8, 134, 148, 1480, 560, 8, 185, 70, 30, 68, 69, 6, 3}, // H
};

// Inverse of c1_block_copy: reads a region from `modules` into `datagrid`.
void read_block(const BitMatrix &modules, std::vector<uint8_t> &datagrid, int dg_w, int start_row,
                int start_col, int height, int width, int row_off, int col_off) {
    for (int i = 0; i < height; ++i) {
        for (int j = 0; j < width; ++j) {
            datagrid[static_cast<size_t>((start_row + i) * dg_w + (start_col + j))] =
                modules.get(start_col + j + col_off, start_row + i + row_off) ? 1u : 0u;
        }
    }
}

bool check_central_finder(const BitMatrix &modules, const CodeOneSpec &sp) {
    int ok = 0;
    int total = 0;
    for (int i = 0; i < sp.finder_rows; ++i) {
        const int r = sp.finder_row + i * 2;
        const bool full = (i < sp.finder_full);
        const int c0 = full ? 0 : 1;
        const int c1 = full ? sp.width : (sp.width - 1);
        for (int c = c0; c < c1; ++c) {
            ++total;
            if (modules.get(c, r)) {
                ++ok;
            }
        }
        // Check white separator row between solid bars
        if (i + 1 < sp.finder_rows) {
            const int sr = r + 1;
            for (int c = 2; c < sp.width - 2; ++c) {
                ++total;
                if (!modules.get(c, sr)) {
                    ++ok;
                }
            }
        }
    }
    return total > 0 && ok * 10 >= total * 9;
}

void extract_datagrid(const BitMatrix &modules, const CodeOneSpec &sp,
                      std::vector<uint8_t> &datagrid, int &dg_w, int &dg_h) {
    dg_w = sp.grid_w * 4;
    dg_h = sp.grid_h * 2;
    datagrid.assign(static_cast<size_t>(dg_w * dg_h), 0);

    switch (sp.version) {
    case 1: // A
        read_block(modules, datagrid, dg_w, 0, 0, 5, 4, 0, 0);
        read_block(modules, datagrid, dg_w, 0, 4, 5, 12, 0, 2);
        read_block(modules, datagrid, dg_w, 5, 0, 5, 12, 6, 0);
        read_block(modules, datagrid, dg_w, 5, 12, 5, 4, 6, 2);
        break;
    case 2: // B
        read_block(modules, datagrid, dg_w, 0, 0, 7, 4, 0, 0);
        read_block(modules, datagrid, dg_w, 0, 4, 7, 16, 0, 2);
        read_block(modules, datagrid, dg_w, 7, 0, 7, 16, 8, 0);
        read_block(modules, datagrid, dg_w, 7, 16, 7, 4, 8, 2);
        break;
    case 3: // C
        read_block(modules, datagrid, dg_w, 0, 0, 10, 4, 0, 0);
        read_block(modules, datagrid, dg_w, 0, 4, 10, 20, 0, 2);
        read_block(modules, datagrid, dg_w, 0, 24, 10, 4, 0, 4);
        read_block(modules, datagrid, dg_w, 10, 0, 10, 4, 8, 0);
        read_block(modules, datagrid, dg_w, 10, 4, 10, 20, 8, 2);
        read_block(modules, datagrid, dg_w, 10, 24, 10, 4, 8, 4);
        break;
    case 4: // D
        read_block(modules, datagrid, dg_w, 0, 0, 15, 4, 0, 0);
        read_block(modules, datagrid, dg_w, 0, 4, 15, 14, 0, 2);
        read_block(modules, datagrid, dg_w, 0, 18, 15, 14, 0, 4);
        read_block(modules, datagrid, dg_w, 0, 32, 15, 4, 0, 6);
        read_block(modules, datagrid, dg_w, 15, 0, 15, 4, 10, 0);
        read_block(modules, datagrid, dg_w, 15, 4, 15, 14, 10, 2);
        read_block(modules, datagrid, dg_w, 15, 18, 15, 14, 10, 4);
        read_block(modules, datagrid, dg_w, 15, 32, 15, 4, 10, 6);
        break;
    case 5: // E
        read_block(modules, datagrid, dg_w, 0, 0, 21, 4, 0, 0);
        read_block(modules, datagrid, dg_w, 0, 4, 21, 20, 0, 2);
        read_block(modules, datagrid, dg_w, 0, 24, 21, 20, 0, 4);
        read_block(modules, datagrid, dg_w, 0, 44, 21, 4, 0, 6);
        read_block(modules, datagrid, dg_w, 21, 0, 21, 4, 10, 0);
        read_block(modules, datagrid, dg_w, 21, 4, 21, 20, 10, 2);
        read_block(modules, datagrid, dg_w, 21, 24, 21, 20, 10, 4);
        read_block(modules, datagrid, dg_w, 21, 44, 21, 4, 10, 6);
        break;
    case 6: // F
        read_block(modules, datagrid, dg_w, 0, 0, 30, 4, 0, 0);
        read_block(modules, datagrid, dg_w, 0, 64, 30, 4, 0, 8);
        read_block(modules, datagrid, dg_w, 30, 0, 30, 4, 10, 0);
        read_block(modules, datagrid, dg_w, 30, 64, 30, 4, 10, 8);
        for (int i = 4, j = 2; i <= 44; i += 20, j += 2) {
            read_block(modules, datagrid, dg_w, 0, i, 30, 20, 0, j);
            read_block(modules, datagrid, dg_w, 30, i, 30, 20, 10, j);
        }
        break;
    case 7: // G
        read_block(modules, datagrid, dg_w, 0, 0, 46, 6, 0, 0);
        read_block(modules, datagrid, dg_w, 0, 82, 46, 6, 0, 10);
        read_block(modules, datagrid, dg_w, 46, 0, 46, 6, 12, 0);
        read_block(modules, datagrid, dg_w, 46, 82, 46, 6, 12, 10);
        for (int i = 6, j = 2; i <= 63; i += 19, j += 2) {
            read_block(modules, datagrid, dg_w, 0, i, 46, 19, 0, j);
            read_block(modules, datagrid, dg_w, 46, i, 46, 19, 12, j);
        }
        break;
    case 8: // H
        read_block(modules, datagrid, dg_w, 0, 0, 68, 6, 0, 0);
        read_block(modules, datagrid, dg_w, 0, 114, 68, 6, 0, 14);
        read_block(modules, datagrid, dg_w, 68, 0, 68, 6, 12, 0);
        read_block(modules, datagrid, dg_w, 68, 114, 68, 6, 12, 14);
        for (int i = 6, j = 2; i <= 96; i += 18, j += 2) {
            read_block(modules, datagrid, dg_w, 0, i, 68, 18, 0, j);
            read_block(modules, datagrid, dg_w, 68, i, 68, 18, 12, j);
        }
        break;
    default:
        break;
    }
}

void decode_c40_text_triplet(int c1, int c2, bool is_text, int &shift, std::vector<uint8_t> &out) {
    static constexpr char kBasicSet[40] = {
        0,   0,   0,   ' ', '0', '1', '2', '3', '4', '5', '6', '7', '8', '9',
        'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M', 'N',
        'O', 'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X', 'Y', 'Z',
    };
    static constexpr char kTextSet[40] = {
        0,   0,   0,   ' ', '0', '1', '2', '3', '4', '5', '6', '7', '8', '9',
        'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l', 'm', 'n',
        'o', 'p', 'q', 'r', 's', 't', 'u', 'v', 'w', 'x', 'y', 'z',
    };
    static constexpr char kShift2Set[27] = {
        '!', '"', '#', '$', '%', '&', '\'', '(', ')', '*',  '+', ',', '-', '.',
        '/', ':', ';', '<', '=', '>', '?',  '@', '[', '\\', ']', '^', '_',
    };
    const int full = c1 * 256 + c2 - 1;
    if (full < 0) {
        return;
    }
    const int v[3] = {full / 1600, (full / 40) % 40, full % 40};
    for (int i = 0; i < 3; ++i) {
        const int x = v[i];
        if (shift == 0) {
            if (x < 3) {
                shift = x + 1;
            } else {
                out.push_back(static_cast<uint8_t>(is_text ? kTextSet[x] : kBasicSet[x]));
            }
        } else if (shift == 1) {
            out.push_back(static_cast<uint8_t>(x));
            shift = 0;
        } else if (shift == 2) {
            if (x < 27) {
                out.push_back(static_cast<uint8_t>(kShift2Set[x]));
            }
            shift = 0;
        } else { // shift == 3
            if (is_text) {
                if (x == 0) {
                    out.push_back('`');
                } else if (x >= 1 && x <= 26) {
                    out.push_back(static_cast<uint8_t>('A' + (x - 1)));
                } else {
                    out.push_back(static_cast<uint8_t>('{' + (x - 27)));
                }
            } else {
                out.push_back(static_cast<uint8_t>('`' + x));
            }
            shift = 0;
        }
    }
}

bool decode_codeone_codewords(const std::vector<uint8_t> &data, std::vector<uint8_t> &out_payload,
                              std::string &out_text) {
    out_payload.clear();
    out_text.clear();
    enum class Mode { ASCII, C40, TEXT, EDI, BYTE };
    Mode mode = Mode::ASCII;
    int shift = 0;
    size_t i = 0;
    const size_t n = data.size();

    while (i < n) {
        const int cw = data[i++];
        if (mode == Mode::ASCII) {
            if (cw == 129) {
                break; // Pad
            }
            if (cw >= 1 && cw <= 128) {
                out_payload.push_back(static_cast<uint8_t>(cw - 1));
            } else if (cw >= 130 && cw <= 229) {
                const int dd = cw - 130;
                out_payload.push_back(static_cast<uint8_t>('0' + dd / 10));
                out_payload.push_back(static_cast<uint8_t>('0' + dd % 10));
            } else if (cw == 230) {
                mode = Mode::C40;
                shift = 0;
            } else if (cw == 231) {
                // Byte mode
                if (i >= n) {
                    break;
                }
                int cnt = data[i++];
                if (cnt == 0) {
                    // Extended count
                    if (i >= n) {
                        break;
                    }
                    cnt = 250 + data[i++];
                }
                for (int k = 0; k < cnt && i < n; ++k) {
                    out_payload.push_back(data[i++]);
                }
            } else if (cw == 232) {
                if (!out_payload.empty()) {
                    out_payload.push_back(0x1D);
                }
            } else if (cw == 235) {
                if (i < n) {
                    out_payload.push_back(static_cast<uint8_t>(data[i++] + 128));
                }
            } else if (cw == 238) {
                mode = Mode::EDI;
            } else if (cw == 239) {
                mode = Mode::TEXT;
                shift = 0;
            } else if (cw == 240) {
                // FNC1 / reserved
                if (!out_payload.empty()) {
                    out_payload.push_back(0x1D);
                }
            } else if (cw == 241) {
                // Code One Decimal mode: `cw` (241 = 11110001) begins the bitstream;
                // skip the leading 4-bit marker (1111), then read 10-bit (triple + 1) values.
                // Unlatch = 6 ones (63); optional trailing 4-bit (digit + 1).
                if (i >= n) {
                    break;
                }
                std::vector<uint8_t> dec_bytes(data.begin() + static_cast<ptrdiff_t>(i - 1),
                                               data.end());
                size_t bp = 4; // Skip top nibble (1111) of the 241 latch codeword
                const size_t total_bits = dec_bytes.size() * 8u;
                auto get_bits = [&](int k) -> int {
                    if (bp + static_cast<size_t>(k) > total_bits) {
                        return -1;
                    }
                    int val = 0;
                    for (int b = 0; b < k; ++b) {
                        const uint8_t byte = dec_bytes[bp >> 3];
                        val = (val << 1) | ((byte >> (7 - (bp & 7u))) & 1u);
                        ++bp;
                    }
                    return val;
                };
                while (bp + 10u <= total_bits) {
                    const int v = get_bits(10);
                    if (v < 0) {
                        break;
                    }
                    if ((v >> 4) == 63) {
                        // Top 6 bits are unlatch (111111); bottom 4 bits may hold last digit + 1
                        const int last = v & 0x0F;
                        if (last >= 1 && last <= 10) {
                            out_payload.push_back(static_cast<uint8_t>('0' + (last - 1)));
                        }
                        break;
                    }
                    if (v >= 1 && v <= 1000) {
                        const int t = v - 1;
                        out_payload.push_back(static_cast<uint8_t>('0' + (t / 100)));
                        out_payload.push_back(static_cast<uint8_t>('0' + ((t / 10) % 10)));
                        out_payload.push_back(static_cast<uint8_t>('0' + (t % 10)));
                    } else {
                        break;
                    }
                }
                const size_t consumed_bytes = (bp + 7u) / 8u;
                if (consumed_bytes > 1u) {
                    i = std::min(n, i + (consumed_bytes - 1u));
                }
            }
        } else if (mode == Mode::C40 || mode == Mode::TEXT) {
            if (cw == 255) {
                mode = Mode::ASCII;
                shift = 0;
                continue;
            }
            if (i >= n) {
                break;
            }
            const int cw2 = data[i++];
            decode_c40_text_triplet(cw, cw2, mode == Mode::TEXT, shift, out_payload);
        } else if (mode == Mode::EDI) {
            if (cw == 255) {
                mode = Mode::ASCII;
                continue;
            }
            if (i + 1 >= n) {
                break;
            }
            const int v = (cw << 16) | (data[i] << 8) | data[i + 1];
            i += 2;
            const int c[4] = {(v / 64000) & 0x3F, (v / 1600) % 40, (v / 40) % 40, v % 40};
            for (int k = 0; k < 4; ++k) {
                if (c[k] == 31) {
                    mode = Mode::ASCII;
                    break;
                }
                if (c[k] == 0)
                    out_payload.push_back('\r');
                else if (c[k] == 1)
                    out_payload.push_back('^');
                else if (c[k] == 2)
                    out_payload.push_back(0x1C);
                else if (c[k] == 3)
                    out_payload.push_back(0x1D);
                else if (c[k] == 4)
                    out_payload.push_back(0x1E);
                else if (c[k] == 5)
                    out_payload.push_back(' ');
                else if (c[k] >= 6 && c[k] <= 15)
                    out_payload.push_back(static_cast<uint8_t>('0' + (c[k] - 6)));
                else if (c[k] >= 16 && c[k] <= 39)
                    out_payload.push_back(static_cast<uint8_t>('A' + (c[k] - 16)));
            }
        } else {
            break;
        }
    }

    if (out_payload.empty()) {
        return false;
    }
    out_text.assign(reinterpret_cast<const char *>(out_payload.data()), out_payload.size());
    return true;
}

void add_unique_c1(std::vector<DecodedSymbol> &out, DecodedSymbol sym) {
    for (const auto &e : out) {
        if (e.format == sym.format && e.text == sym.text && e.payload == sym.payload) {
            return;
        }
    }
    out.push_back(std::move(sym));
}

} // namespace

bool decode_codeone_module_matrix(const BitMatrix &modules, DecodedSymbol &out_symbol) {
    const int w = modules.width();
    const int h = modules.height();
    const CodeOneSpec *spec = nullptr;
    for (const auto &sp : kSpecs) {
        if (sp.width == w && sp.height == h) {
            spec = &sp;
            break;
        }
    }
    if (!spec || !check_central_finder(modules, *spec)) {
        return false;
    }

    std::vector<uint8_t> datagrid;
    int dg_w = 0, dg_h = 0;
    extract_datagrid(modules, *spec, datagrid, dg_w, dg_h);

    const int total_cw = spec->data_cw + spec->ecc_cw;
    if (spec->grid_w * spec->grid_h < total_cw) {
        return false;
    }
    std::vector<uint8_t> cws(static_cast<size_t>(total_cw), 0);
    int idx = 0;
    for (int row = 0; row < spec->grid_h && idx < total_cw; ++row) {
        for (int col = 0; col < spec->grid_w && idx < total_cw; ++col) {
            const int r0 = row * 2;
            const int c0 = col * 4;
            uint8_t v = 0;
            for (int k = 0; k < 4; ++k) {
                if (datagrid[static_cast<size_t>(r0 * dg_w + c0 + k)]) {
                    v |= static_cast<uint8_t>(0x80u >> k);
                }
                if (datagrid[static_cast<size_t>((r0 + 1) * dg_w + c0 + k)]) {
                    v |= static_cast<uint8_t>(0x08u >> k);
                }
            }
            cws[static_cast<size_t>(idx++)] = v;
        }
    }

    // GF(2^8), poly 0x12D, fcr = 0
    static const GfField kGf256C1(0x12D, 256, 0);
    std::vector<uint8_t> data(static_cast<size_t>(spec->data_cw), 0);
    for (int i = 0; i < spec->blocks; ++i) {
        std::vector<int> blk(static_cast<size_t>(spec->data_blk + spec->ecc_blk), 0);
        for (int j = 0; j < spec->data_blk; ++j) {
            blk[static_cast<size_t>(j)] = cws[static_cast<size_t>(j * spec->blocks + i)];
        }
        for (int j = 0; j < spec->ecc_blk; ++j) {
            blk[static_cast<size_t>(spec->data_blk + j)] =
                cws[static_cast<size_t>(spec->data_cw + j * spec->blocks + i)];
        }
        if (!rs_decode_gf2m(kGf256C1, blk, spec->ecc_blk)) {
            return false;
        }
        for (int j = 0; j < spec->data_blk; ++j) {
            data[static_cast<size_t>(j * spec->blocks + i)] =
                static_cast<uint8_t>(blk[static_cast<size_t>(j)]);
        }
    }

    std::vector<uint8_t> payload;
    std::string text;
    if (!decode_codeone_codewords(data, payload, text)) {
        return false;
    }

    out_symbol.format = BARCODE_FORMAT_CODE_ONE;
    out_symbol.payload = std::move(payload);
    out_symbol.text = std::move(text);
    out_symbol.decoder_id = "codeone_native";
    return true;
}

void decode_codeone_from_matrix(const BitMatrix &bits, int32_t base_orientation,
                                std::vector<DecodedSymbol> &out_symbols) {
    const int w = bits.width();
    const int h = bits.height();
    if (w < 18 || h < 16) {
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
        const float aspect = static_cast<float>(span_w) / static_cast<float>(span_h);
        for (const auto &sp : kSpecs) {
            const float sp_aspect = static_cast<float>(sp.width) / static_cast<float>(sp.height);
            if (std::fabs(aspect - sp_aspect) > 0.12f) {
                continue;
            }
            const float step_x = static_cast<float>(span_w) / static_cast<float>(sp.width);
            const float step_y = static_cast<float>(span_h) / static_cast<float>(sp.height);
            if (step_x < 1.0f || step_y < 1.0f) {
                continue;
            }
            BitMatrix grid(sp.width, sp.height);
            for (int r = 0; r < sp.height; ++r) {
                const int py = y0 + static_cast<int>((static_cast<float>(r) + 0.5f) * step_y);
                for (int c = 0; c < sp.width; ++c) {
                    const int px = x0 + static_cast<int>((static_cast<float>(c) + 0.5f) * step_x);
                    if (bm.get(px, py)) {
                        grid.set(c, r, true);
                    }
                }
            }
            DecodedSymbol sym;
            if (decode_codeone_module_matrix(grid, sym)) {
                sym.orientation_degrees = orient;
                sym.bounding_box = barcode_rect_t{x0, y0, span_w, span_h};
                add_unique_c1(out_symbols, std::move(sym));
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

bool decode_codeone_image(const GrayImageView &view, std::vector<DecodedSymbol> &out_symbols) {
    const size_t before = out_symbols.size();
    {
        BitMatrix b = binarize_otsu(view, false);
        decode_codeone_from_matrix(b, 0, out_symbols);
    }
    if (out_symbols.size() == before) {
        BitMatrix b = binarize_adaptive(view, false);
        decode_codeone_from_matrix(b, 0, out_symbols);
    }
    if (out_symbols.size() == before) {
        BitMatrix b = binarize_otsu(view, true);
        decode_codeone_from_matrix(b, 0, out_symbols);
    }
    return out_symbols.size() > before;
}

} // namespace barcode::twod
