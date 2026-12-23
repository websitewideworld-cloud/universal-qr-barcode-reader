#include "qr_model1_decoder.hpp"

#include "../common/bit_reader.hpp"
#include "../common/gf_rs.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode::twod {
namespace {

// ISO/IEC 18004:2000 M.2 Table M.1: total codewords for Model 1 Versions 1-14.
constexpr int kModel1TotalCw[14] = {
    26, 46, 72, 100, 134, 170, 212, 256, 306, 358, 416, 476, 542, 610,
};

struct M1EcSpec {
    uint8_t ec_per_block;
    uint8_t num_blocks;
    uint8_t data_per_block;
};

// Indexed by [version - 1][ec_idx] where ec_idx: 0=L, 1=M, 2=Q, 3=H (ISO/IEC 18004:2000 Table M.2).
constexpr M1EcSpec kModel1Ec[14][4] = {
    {{7, 1, 19}, {10, 1, 16}, {13, 1, 13}, {17, 1, 9}},     // V1
    {{10, 1, 36}, {16, 1, 30}, {22, 1, 24}, {30, 1, 16}},   // V2
    {{15, 1, 57}, {28, 1, 44}, {36, 1, 36}, {48, 1, 24}},   // V3
    {{20, 1, 80}, {40, 1, 60}, {50, 1, 50}, {66, 1, 34}},   // V4
    {{26, 1, 108}, {52, 1, 82}, {66, 1, 68}, {44, 2, 23}},  // V5
    {{34, 1, 136}, {32, 2, 53}, {42, 2, 43}, {56, 2, 29}},  // V6
    {{42, 1, 170}, {40, 2, 66}, {52, 2, 54}, {46, 3, 24}},  // V7
    {{24, 2, 104}, {48, 2, 80}, {64, 2, 64}, {56, 3, 29}},  // V8
    {{30, 2, 123}, {60, 2, 93}, {50, 3, 52}, {68, 3, 34}},  // V9
    {{34, 2, 145}, {68, 2, 111}, {58, 3, 61}, {58, 4, 31}}, // V10
    {{40, 2, 168}, {40, 4, 64}, {52, 4, 52}, {54, 5, 29}},  // V11
    {{46, 2, 192}, {46, 4, 73}, {58, 4, 61}, {62, 5, 33}},  // V12
    {{36, 3, 144}, {52, 4, 83}, {66, 4, 69}, {58, 6, 32}},  // V13
    {{40, 3, 163}, {60, 4, 92}, {60, 5, 62}, {66, 6, 35}},  // V14
};

constexpr uint16_t kFormatMaskModel2 = 0x5412;
constexpr uint16_t kFormatMaskModel1 = 0x2825;

constexpr uint16_t kFormatDecodeTable[32] = {
    0x5412, 0x5125, 0x5E7C, 0x5B4B, 0x45F9, 0x40CE, 0x4F97, 0x4AA0, 0x77C4, 0x72F3, 0x7DAA,
    0x789D, 0x662F, 0x6318, 0x6C41, 0x6976, 0x1689, 0x13BE, 0x1CE7, 0x19D0, 0x0762, 0x0255,
    0x0D0C, 0x083B, 0x355F, 0x3068, 0x3F31, 0x3A06, 0x24B4, 0x2183, 0x2EDA, 0x2BED,
};

constexpr char kAlphaTable[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ $%*+-./:";

int popcount16(uint16_t x) {
    int c = 0;
    while (x) {
        c += (x & 1u);
        x >>= 1;
    }
    return c;
}

bool decode_format_info_m1(const BitMatrix &modules, int &out_ec_idx, int &out_mask) {
    const int dim = modules.width();
    uint16_t f1 = 0;
    for (int x : {0, 1, 2, 3, 4, 5, 7, 8}) {
        f1 = static_cast<uint16_t>((f1 << 1) | (modules.get(x, 8) ? 1u : 0u));
    }
    for (int y : {7, 5, 4, 3, 2, 1, 0}) {
        f1 = static_cast<uint16_t>((f1 << 1) | (modules.get(8, y) ? 1u : 0u));
    }

    uint16_t f2 = 0;
    for (int y = dim - 1; y >= dim - 7; --y) {
        f2 = static_cast<uint16_t>((f2 << 1) | (modules.get(8, y) ? 1u : 0u));
    }
    for (int x = dim - 8; x < dim; ++x) {
        f2 = static_cast<uint16_t>((f2 << 1) | (modules.get(x, 8) ? 1u : 0u));
    }

    int best_dist = 4;
    int best_val = -1;
    for (int i = 0; i < 32; ++i) {
        // Model 1 uses XOR mask 0x2825 instead of Model 2's 0x5412 (ISO/IEC 18004:2000 Annex M).
        const uint16_t m1_pattern =
            static_cast<uint16_t>((kFormatDecodeTable[i] ^ kFormatMaskModel2) ^ kFormatMaskModel1);
        const int d1 = popcount16(static_cast<uint16_t>(f1 ^ m1_pattern));
        if (d1 < best_dist) {
            best_dist = d1;
            best_val = i;
        }
        const int d2 = popcount16(static_cast<uint16_t>(f2 ^ m1_pattern));
        if (d2 < best_dist) {
            best_dist = d2;
            best_val = i;
        }
    }
    if (best_val < 0) {
        return false;
    }
    // Format bits: 01=L(0), 00=M(1), 11=Q(2), 10=H(3)
    static constexpr int kEcMap[4] = {1, 0, 3, 2};
    out_ec_idx = kEcMap[(best_val >> 3) & 3];
    out_mask = best_val & 7;
    return true;
}

bool data_mask_bit(int mask, int x, int y) {
    // Standard ISO/IEC 18004 mask formulas (note: row = y, col = x)
    switch (mask) {
    case 0:
        return ((y + x) & 1) == 0;
    case 1:
        return (y & 1) == 0;
    case 2:
        return (x % 3) == 0;
    case 3:
        return ((y + x) % 3) == 0;
    case 4:
        return (((y / 2) + (x / 3)) & 1) == 0;
    case 5:
        return (((y * x) % 2) + ((y * x) % 3)) == 0;
    case 6:
        return ((((y * x) % 2) + ((y * x) % 3)) & 1) == 0;
    case 7:
        return ((((y + x) % 2) + ((y * x) % 3)) & 1) == 0;
    default:
        return false;
    }
}

std::vector<uint8_t> read_model1_codewords(const BitMatrix &modules, int version, int mask) {
    const int dim = modules.width();
    const int total_cw = kModel1TotalCw[version - 1];
    std::vector<uint8_t> result;
    result.reserve(static_cast<size_t>(total_cw));

    const int columns = dim / 4 + 1 + 2;
    for (int j = 0; j < columns; ++j) {
        if (j <= 1) {
            // Vertical 2x4 tiles on right side
            const int rows = (dim - 8) / 4;
            for (int i = 0; i < rows; ++i) {
                if (j == 0 && (i % 2 == 0) && i > 0 && i < rows - 1) {
                    continue;
                }
                const int x = (dim - 1) - (j * 2);
                const int y = (dim - 1) - (i * 4);
                uint8_t byte = 0;
                for (int b = 0; b < 8; ++b) {
                    const int px = x - (b % 2);
                    const int py = y - (b / 2);
                    const bool bit = modules.get(px, py) != data_mask_bit(mask, px, py);
                    byte = static_cast<uint8_t>((byte << 1) | (bit ? 1u : 0u));
                }
                result.push_back(byte);
            }
        } else if (columns - j <= 4) {
            // Vertical 2x4 tiles on left side
            const int rows = (dim - 16) / 4;
            for (int i = 0; i < rows; ++i) {
                const int x = (columns - j - 1) * 2 + 1 + (columns - j == 4 ? 1 : 0);
                const int y = (dim - 1) - 8 - (i * 4);
                uint8_t byte = 0;
                for (int b = 0; b < 8; ++b) {
                    const int px = x - (b % 2);
                    const int py = y - (b / 2);
                    const bool bit = modules.get(px, py) != data_mask_bit(mask, px, py);
                    byte = static_cast<uint8_t>((byte << 1) | (bit ? 1u : 0u));
                }
                result.push_back(byte);
            }
        } else {
            // Horizontal 4x2 tiles
            const int rows = dim / 2;
            for (int i = 0; i < rows; ++i) {
                if (j == 2 && i >= rows - 4) {
                    continue;
                }
                if (i == 0 && (j % 2 == 1) && (j + 1 != columns - 4)) {
                    continue;
                }
                const int x = (dim - 1) - 4 - (j - 2) * 4;
                const int y = (dim - 1) - (i * 2) - (i >= rows - 3 ? 1 : 0);
                uint8_t byte = 0;
                for (int b = 0; b < 8; ++b) {
                    const int px = x - (b % 4);
                    const int py = y - (b / 4);
                    const bool bit = modules.get(px, py) != data_mask_bit(mask, px, py);
                    byte = static_cast<uint8_t>((byte << 1) | (bit ? 1u : 0u));
                }
                result.push_back(byte);
            }
        }
    }

    if (result.empty()) {
        return {};
    }
    result[0] &= 0x0Fu; // Ignore corner nibble (ISO/IEC 18004:2000 Annex M)
    if (static_cast<int>(result.size()) != total_cw) {
        return {};
    }
    return result;
}

bool decode_model1_bitstream(const std::vector<uint8_t> &data, int version,
                             std::vector<uint8_t> &out_payload, std::string &out_text) {
    BitReader br(data.data(), data.size());
    out_payload.clear();
    out_text.clear();

    auto read_u = [&](int k, uint32_t &v) { return br.read_bits(k, v); };
    // Model 1 leads the data stream with 4 zero bits (corner nibble of codeword 0).
    uint32_t lead = 0;
    if (!read_u(4, lead)) {
        return false;
    }
    const int ver_tier = (version <= 9) ? 0 : 1;
    static constexpr int kNumCci[2] = {10, 12};
    static constexpr int kAlpCci[2] = {9, 11};
    static constexpr int kBytCci[2] = {8, 16};
    static constexpr int kKnjCci[2] = {8, 10};

    while (br.available() >= 4u) {
        uint32_t mode = 0;
        if (!read_u(4, mode) || mode == 0u) {
            break;
        }
        if (mode == 1u) {
            uint32_t cnt = 0;
            if (!read_u(kNumCci[ver_tier], cnt)) {
                return false;
            }
            while (cnt >= 3u) {
                uint32_t v = 0;
                if (!read_u(10, v) || v >= 1000u) {
                    return false;
                }
                out_payload.push_back(static_cast<uint8_t>('0' + (v / 100u)));
                out_payload.push_back(static_cast<uint8_t>('0' + ((v / 10u) % 10u)));
                out_payload.push_back(static_cast<uint8_t>('0' + (v % 10u)));
                cnt -= 3u;
            }
            if (cnt == 2u) {
                uint32_t v = 0;
                if (!read_u(7, v) || v >= 100u) {
                    return false;
                }
                out_payload.push_back(static_cast<uint8_t>('0' + (v / 10u)));
                out_payload.push_back(static_cast<uint8_t>('0' + (v % 10u)));
            } else if (cnt == 1u) {
                uint32_t v = 0;
                if (!read_u(4, v) || v >= 10u) {
                    return false;
                }
                out_payload.push_back(static_cast<uint8_t>('0' + v));
            }
        } else if (mode == 2u) {
            uint32_t cnt = 0;
            if (!read_u(kAlpCci[ver_tier], cnt)) {
                return false;
            }
            while (cnt >= 2u) {
                uint32_t v = 0;
                if (!read_u(11, v) || v >= 45u * 45u) {
                    return false;
                }
                out_payload.push_back(static_cast<uint8_t>(kAlphaTable[v / 45u]));
                out_payload.push_back(static_cast<uint8_t>(kAlphaTable[v % 45u]));
                cnt -= 2u;
            }
            if (cnt == 1u) {
                uint32_t v = 0;
                if (!read_u(6, v) || v >= 45u) {
                    return false;
                }
                out_payload.push_back(static_cast<uint8_t>(kAlphaTable[v]));
            }
        } else if (mode == 4u) {
            uint32_t cnt = 0;
            if (!read_u(kBytCci[ver_tier], cnt)) {
                return false;
            }
            for (uint32_t i = 0; i < cnt; ++i) {
                uint32_t b = 0;
                if (!read_u(8, b)) {
                    return false;
                }
                out_payload.push_back(static_cast<uint8_t>(b));
            }
        } else if (mode == 8u) {
            uint32_t cnt = 0;
            if (!read_u(kKnjCci[ver_tier], cnt)) {
                return false;
            }
            for (uint32_t i = 0; i < cnt; ++i) {
                uint32_t v = 0;
                if (!read_u(13, v)) {
                    return false;
                }
                const uint32_t assembled = ((v / 0x0C0u) << 8) | (v % 0x0C0u);
                const uint32_t sjis = assembled + (assembled < 0x01F00u ? 0x08140u : 0x0C140u);
                out_payload.push_back(static_cast<uint8_t>((sjis >> 8) & 0xFFu));
                out_payload.push_back(static_cast<uint8_t>(sjis & 0xFFu));
            }
        } else if (mode == 7u) {
            // QR Code Model 1 does not support ECI (ISO/IEC 18004:2000 Annex M).
            return false;
        } else if (mode == 5u || mode == 9u) {
            // FNC1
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

bool match_qr_finder_at(const BitMatrix &bm, int ox, int oy, float step) {
    int ok = 0;
    for (int fy = 0; fy < 7; ++fy) {
        const int py = oy + static_cast<int>((static_cast<float>(fy) + 0.5f) * step);
        for (int fx = 0; fx < 7; ++fx) {
            const int px = ox + static_cast<int>((static_cast<float>(fx) + 0.5f) * step);
            const bool outer = (fx == 0 || fx == 6 || fy == 0 || fy == 6);
            const bool inner = (fx >= 2 && fx <= 4 && fy >= 2 && fy <= 4);
            const bool exp_dark = outer || inner;
            if (bm.get(px, py) == exp_dark) {
                ++ok;
            }
        }
    }
    return ok >= 46;
}

void add_unique_m1(std::vector<DecodedSymbol> &out, DecodedSymbol sym) {
    for (const auto &e : out) {
        if (e.format == sym.format && e.text == sym.text && e.payload == sym.payload) {
            return;
        }
    }
    out.push_back(std::move(sym));
}

} // namespace

bool decode_qr_model1_module_matrix(const BitMatrix &modules, DecodedSymbol &out_symbol) {
    const int dim = modules.width();
    if (dim != modules.height() || dim < 21 || dim > 73 || ((dim - 17) % 4) != 0) {
        return false;
    }
    const int version = (dim - 17) / 4;
    if (version < 1 || version > 14) {
        return false;
    }

    int ec_idx = 0, mask = 0;
    if (!decode_format_info_m1(modules, ec_idx, mask)) {
        return false;
    }

    const auto raw = read_model1_codewords(modules, version, mask);
    if (raw.empty()) {
        return false;
    }

    const auto &ec = kModel1Ec[version - 1][ec_idx];
    const int total_cw = kModel1TotalCw[version - 1];
    const int num_blocks = ec.num_blocks;
    const int short_data = ec.data_per_block;
    const int e_per = ec.ec_per_block;
    const int extra = total_cw - num_blocks * (short_data + e_per);
    if (extra < 0 || extra > num_blocks) {
        return false;
    }
    const int long_start = num_blocks - extra;

    // ISO/IEC 18004:2000 Annex M: Model 1 data blocks and EC blocks are concatenated back-to-back.
    std::vector<uint8_t> data;
    std::vector<std::vector<int>> blocks(static_cast<size_t>(num_blocks));
    for (int b = 0; b < num_blocks; ++b) {
        const int d_len = short_data + (b >= long_start ? 1 : 0);
        blocks[static_cast<size_t>(b)].resize(static_cast<size_t>(d_len + e_per));
    }
    int pos = 0;
    for (int b = 0; b < num_blocks; ++b) {
        for (int i = 0; i < short_data; ++i) {
            if (pos >= static_cast<int>(raw.size())) {
                return false;
            }
            blocks[static_cast<size_t>(b)][static_cast<size_t>(i)] =
                raw[static_cast<size_t>(pos++)];
        }
    }
    for (int b = long_start; b < num_blocks; ++b) {
        if (pos >= static_cast<int>(raw.size())) {
            return false;
        }
        blocks[static_cast<size_t>(b)][static_cast<size_t>(short_data)] =
            raw[static_cast<size_t>(pos++)];
    }
    for (int b = 0; b < num_blocks; ++b) {
        const int d_len = short_data + (b >= long_start ? 1 : 0);
        for (int i = 0; i < e_per; ++i) {
            if (pos >= static_cast<int>(raw.size())) {
                return false;
            }
            blocks[static_cast<size_t>(b)][static_cast<size_t>(d_len + i)] =
                raw[static_cast<size_t>(pos++)];
        }
    }

    const GfField &gf = GfField::qr_256();
    for (int b = 0; b < num_blocks; ++b) {
        if (!rs_decode_gf2m(gf, blocks[static_cast<size_t>(b)], e_per)) {
            return false;
        }
        const int d_len = short_data + (b >= long_start ? 1 : 0);
        for (int i = 0; i < d_len; ++i) {
            data.push_back(
                static_cast<uint8_t>(blocks[static_cast<size_t>(b)][static_cast<size_t>(i)]));
        }
    }

    std::vector<uint8_t> payload;
    std::string text;
    if (!decode_model1_bitstream(data, version, payload, text)) {
        return false;
    }

    out_symbol.format = BARCODE_FORMAT_QR_CODE_MODEL_1;
    out_symbol.payload = std::move(payload);
    out_symbol.text = std::move(text);
    out_symbol.decoder_id = "qr_model1_native";
    return true;
}

void decode_qr_model1_from_matrix(const BitMatrix &bits, int32_t base_orientation,
                                  std::vector<DecodedSymbol> &out_symbols) {
    const int w = bits.width();
    const int h = bits.height();
    if (w < 21 || h < 21) {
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
        for (int version = 1; version <= 14; ++version) {
            const int dim = 17 + 4 * version;
            const float step = span / static_cast<float>(dim);
            if (step < 1.0f) {
                break;
            }
            if (!match_qr_finder_at(bm, x0, y0, step) ||
                !match_qr_finder_at(bm, x1 - static_cast<int>(std::lround(7.0f * step)) + 1, y0,
                                    step) ||
                !match_qr_finder_at(bm, x0, y1 - static_cast<int>(std::lround(7.0f * step)) + 1,
                                    step)) {
                continue;
            }
            BitMatrix grid(dim, dim);
            for (int r = 0; r < dim; ++r) {
                const int py = y0 + static_cast<int>((static_cast<float>(r) + 0.5f) * step);
                for (int c = 0; c < dim; ++c) {
                    const int px = x0 + static_cast<int>((static_cast<float>(c) + 0.5f) * step);
                    if (bm.get(px, py)) {
                        grid.set(c, r, true);
                    }
                }
            }
            DecodedSymbol sym;
            if (decode_qr_model1_module_matrix(grid, sym)) {
                sym.orientation_degrees = orient;
                sym.bounding_box = barcode_rect_t{x0, y0, span_w, span_h};
                add_unique_m1(out_symbols, std::move(sym));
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

} // namespace barcode::twod
