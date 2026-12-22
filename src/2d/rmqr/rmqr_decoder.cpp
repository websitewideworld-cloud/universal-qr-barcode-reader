#include "rmqr_decoder.hpp"

#include "../common/adaptive_threshold.hpp"
#include "../common/bit_reader.hpp"
#include "../common/gf_rs.hpp"
#include "../common/perspective_transform.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode::twod {
namespace {

constexpr char kRmqrAlnum[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ $%*+-./:";

struct RmqrEcSpec {
    uint8_t ec_cw;
    uint8_t b1_count;
    uint8_t b1_data;
    uint8_t b2_count;
    uint8_t b2_data;
};

struct RmqrVersion {
    uint8_t version; // 1..32
    uint8_t height;
    uint8_t width;
    uint8_t num_align;
    uint8_t align[4];
    RmqrEcSpec ec_m;
    RmqrEcSpec ec_h;
    // ISO/IEC 23941 Table 3 character count indicator bit widths (num, alpha, byte, kanji)
    uint8_t cci_num;
    uint8_t cci_alpha;
    uint8_t cci_byte;
    uint8_t cci_kanji;
};

// ISO/IEC 23941:2022 Table 1, Table 3, Table 8, Annex D Table D.1
constexpr RmqrVersion kRmqrVersions[32] = {
    {1, 7, 43, 1, {21}, {7, 1, 6, 0, 0}, {10, 1, 3, 0, 0}, 4, 3, 3, 2},
    {2, 7, 59, 2, {19, 39}, {9, 1, 12, 0, 0}, {14, 1, 7, 0, 0}, 5, 5, 4, 3},
    {3, 7, 77, 2, {25, 51}, {12, 1, 20, 0, 0}, {22, 1, 10, 0, 0}, 6, 5, 5, 4},
    {4, 7, 99, 3, {23, 49, 75}, {16, 1, 28, 0, 0}, {30, 1, 14, 0, 0}, 7, 6, 5, 5},
    {5, 7, 139, 4, {27, 55, 83, 111}, {24, 1, 44, 0, 0}, {22, 2, 12, 0, 0}, 7, 6, 6, 5},
    {6, 9, 43, 1, {21}, {9, 1, 12, 0, 0}, {14, 1, 7, 0, 0}, 5, 5, 4, 3},
    {7, 9, 59, 2, {19, 39}, {12, 1, 21, 0, 0}, {22, 1, 11, 0, 0}, 6, 5, 5, 4},
    {8, 9, 77, 2, {25, 51}, {18, 1, 31, 0, 0}, {16, 1, 8, 1, 9}, 7, 6, 5, 5},
    {9, 9, 99, 3, {23, 49, 75}, {24, 1, 42, 0, 0}, {22, 2, 11, 0, 0}, 7, 6, 6, 5},
    {10, 9, 139, 4, {27, 55, 83, 111}, {18, 1, 31, 1, 32}, {22, 3, 11, 0, 0}, 8, 7, 6, 6},
    {11, 11, 27, 0, {}, {8, 1, 7, 0, 0}, {10, 1, 5, 0, 0}, 4, 4, 3, 2},
    {12, 11, 43, 1, {21}, {12, 1, 19, 0, 0}, {20, 1, 11, 0, 0}, 6, 5, 5, 4},
    {13, 11, 59, 2, {19, 39}, {16, 1, 31, 0, 0}, {16, 1, 7, 1, 8}, 7, 6, 5, 5},
    {14, 11, 77, 2, {25, 51}, {24, 1, 43, 0, 0}, {22, 1, 11, 1, 12}, 7, 6, 6, 5},
    {15, 11, 99, 3, {23, 49, 75}, {16, 1, 28, 1, 29}, {30, 1, 14, 1, 15}, 8, 7, 6, 6},
    {16, 11, 139, 4, {27, 55, 83, 111}, {24, 2, 42, 0, 0}, {30, 3, 14, 0, 0}, 8, 7, 7, 6},
    {17, 13, 27, 0, {}, {9, 1, 12, 0, 0}, {14, 1, 7, 0, 0}, 5, 5, 4, 3},
    {18, 13, 43, 1, {21}, {14, 1, 27, 0, 0}, {28, 1, 13, 0, 0}, 6, 6, 5, 5},
    {19, 13, 59, 2, {19, 39}, {22, 1, 38, 0, 0}, {20, 2, 10, 0, 0}, 7, 6, 6, 5},
    {20, 13, 77, 2, {25, 51}, {16, 1, 26, 1, 27}, {28, 1, 14, 1, 15}, 7, 7, 6, 6},
    {21, 13, 99, 3, {23, 49, 75}, {20, 1, 36, 1, 37}, {26, 1, 11, 2, 12}, 8, 7, 7, 6},
    {22, 13, 139, 4, {27, 55, 83, 111}, {20, 2, 35, 1, 36}, {28, 2, 13, 2, 14}, 8, 8, 7, 7},
    {23, 15, 43, 1, {21}, {18, 1, 33, 0, 0}, {18, 1, 7, 1, 8}, 7, 6, 6, 5},
    {24, 15, 59, 2, {19, 39}, {26, 1, 48, 0, 0}, {24, 2, 13, 0, 0}, 7, 7, 6, 5},
    {25, 15, 77, 2, {25, 51}, {18, 1, 33, 1, 34}, {24, 2, 10, 1, 11}, 8, 7, 7, 6},
    {26, 15, 99, 3, {23, 49, 75}, {24, 2, 44, 0, 0}, {22, 4, 12, 0, 0}, 8, 7, 7, 6},
    {27, 15, 139, 4, {27, 55, 83, 111}, {24, 2, 42, 1, 43}, {26, 1, 13, 4, 14}, 9, 8, 7, 7},
    {28, 17, 43, 1, {21}, {22, 1, 39, 0, 0}, {20, 1, 10, 1, 11}, 7, 6, 6, 5},
    {29, 17, 59, 2, {19, 39}, {16, 2, 28, 0, 0}, {30, 2, 14, 0, 0}, 8, 7, 6, 6},
    {30, 17, 77, 2, {25, 51}, {22, 2, 39, 0, 0}, {28, 1, 12, 2, 13}, 8, 7, 7, 6},
    {31, 17, 99, 3, {23, 49, 75}, {20, 2, 33, 1, 34}, {26, 4, 14, 0, 0}, 8, 8, 7, 6},
    {32, 17, 139, 4, {27, 55, 83, 111}, {20, 4, 38, 0, 0}, {26, 2, 12, 4, 13}, 9, 8, 8, 7},
};

// ISO/IEC 23941:2022 Annex C, Table C.1 masked format info sequences.
constexpr uint32_t kRmqrFmtMain[64] = {
    0x1FAB2, 0x1E597, 0x1DBDD, 0x1C4F8, 0x1B86C, 0x1A749, 0x19903, 0x18626, 0x17F0E, 0x1602B,
    0x15E61, 0x14144, 0x13DD0, 0x122F5, 0x11CBF, 0x1039A, 0x0F1CA, 0x0EEEF, 0x0D0A5, 0x0CF80,
    0x0B314, 0x0AC31, 0x0927B, 0x08D5E, 0x07476, 0x06B53, 0x05519, 0x04A3C, 0x036A8, 0x0298D,
    0x017C7, 0x008E2, 0x3F367, 0x3EC42, 0x3D208, 0x3CD2D, 0x3B1B9, 0x3AE9C, 0x390D6, 0x38FF3,
    0x376DB, 0x369FE, 0x357B4, 0x34891, 0x33405, 0x32B20, 0x3156A, 0x30A4F, 0x2F81F, 0x2E73A,
    0x2D970, 0x2C655, 0x2BAC1, 0x2A5E4, 0x29BAE, 0x2848B, 0x27DA3, 0x26286, 0x25CCC, 0x243E9,
    0x23F7D, 0x22058, 0x21E12, 0x20137,
};

constexpr uint32_t kRmqrFmtSub[64] = {
    0x20A7B, 0x2155E, 0x22B14, 0x23431, 0x248A5, 0x25780, 0x269CA, 0x276EF, 0x28FC7, 0x290E2,
    0x2AEA8, 0x2B18D, 0x2CD19, 0x2D23C, 0x2EC76, 0x2F353, 0x30103, 0x31E26, 0x3206C, 0x33F49,
    0x343DD, 0x35CF8, 0x362B2, 0x37D97, 0x384BF, 0x39B9A, 0x3A5D0, 0x3BAF5, 0x3C661, 0x3D944,
    0x3E70E, 0x3F82B, 0x003AE, 0x01C8B, 0x022C1, 0x03DE4, 0x04170, 0x05E55, 0x0601F, 0x07F3A,
    0x08612, 0x09937, 0x0A77D, 0x0B858, 0x0C4CC, 0x0DBE9, 0x0E5A3, 0x0FA86, 0x108D6, 0x117F3,
    0x129B9, 0x1369C, 0x14A08, 0x1552D, 0x16B67, 0x17442, 0x18D6A, 0x1924F, 0x1AC05, 0x1B320,
    0x1CFB4, 0x1D091, 0x1EEDB, 0x1F1FE,
};

int popcount32(uint32_t x) {
    int c = 0;
    while (x) {
        x &= (x - 1u);
        ++c;
    }
    return c;
}

const RmqrVersion *find_rmqr_version(int w, int h) {
    for (const auto &v : kRmqrVersions) {
        if (v.width == w && v.height == h) {
            return &v;
        }
    }
    return nullptr;
}

bool decode_rmqr_format(const BitMatrix &m, int &out_ver, bool &out_ec_h) {
    const int w = m.width();
    const int h = m.height();
    // Top-left format info (18 bits)
    uint32_t f1 = 0;
    for (int y = 3; y >= 1; --y) {
        f1 = (f1 << 1) | (m.get(11, y) ? 1u : 0u);
    }
    for (int x = 10; x >= 8; --x) {
        for (int y = 5; y >= 1; --y) {
            f1 = (f1 << 1) | (m.get(x, y) ? 1u : 0u);
        }
    }
    // Bottom-right format info (18 bits)
    uint32_t f2 = 0;
    for (int x = 3; x <= 5; ++x) {
        f2 = (f2 << 1) | (m.get(w - x, h - 6) ? 1u : 0u);
    }
    for (int x = 6; x <= 8; ++x) {
        for (int y = 2; y <= 6; ++y) {
            f2 = (f2 << 1) | (m.get(w - x, h - y) ? 1u : 0u);
        }
    }

    int best_dist = 4;
    int best_idx = -1;
    for (int i = 0; i < 64; ++i) {
        const int d1 = popcount32(f1 ^ kRmqrFmtMain[i]);
        const int d2 = popcount32(f2 ^ kRmqrFmtSub[i]);
        const int d = std::min(d1, d2);
        if (d < best_dist) {
            best_dist = d;
            best_idx = i;
        }
    }
    if (best_idx < 0) {
        return false;
    }
    out_ec_h = ((best_idx >> 5) & 1) != 0;
    out_ver = (best_idx & 0x1F) + 1;
    return true;
}

BitMatrix build_rmqr_function_pattern(const RmqrVersion &v) {
    const int w = v.width;
    const int h = v.height;
    BitMatrix fm(w, h);
    auto set_rect = [&](int x0, int y0, int rw, int rh) {
        for (int y = y0; y < y0 + rh; ++y) {
            for (int x = x0; x < x0 + rw; ++x) {
                fm.set(x, y, true);
            }
        }
    };
    // Outer timing borders (inside 1-module quiet-zone strip if included — here coordinates are
    // 0..w-1, 0..h-1 per ISO/IEC 23941:2022 where full symbol starts at (0,0)).
    // Note: in ZXing's buildFunctionPattern(), size = (width, height) WITHOUT quiet zone,
    // finder sits at (1,1), timing borders sit on x=0, x=w-1, y=0, y=h-1.
    set_rect(0, 0, w, 1);
    set_rect(0, h - 1, w, 1);
    set_rect(0, 1, 1, h - 2);
    set_rect(w - 1, 1, 1, h - 2);
    for (int i = 0; i < v.num_align; ++i) {
        const int cx = v.align[i];
        set_rect(cx - 1, 1, 3, 2);
        set_rect(cx - 1, h - 3, 3, 2);
        set_rect(cx, 3, 1, h - 6);
    }
    // Top-left finder + separator
    set_rect(1, 1, 7, 7 - (h == 7 ? 1 : 0));
    // Top-left format
    set_rect(8, 1, 3, 5);
    set_rect(11, 1, 1, 3);
    // Bottom-right sub-finder
    set_rect(w - 5, h - 5, 4, 4);
    // Bottom-right format
    set_rect(w - 8, h - 6, 3, 5);
    set_rect(w - 5, h - 6, 3, 1);
    // Corner finders
    fm.set(w - 2, 1, true);
    if (h > 9) {
        fm.set(1, h - 2, true);
    }
    return fm;
}

bool rmqr_deinterleave_and_rs(const std::vector<uint8_t> &raw, const RmqrEcSpec &ec,
                              std::vector<uint8_t> &out_data) {
    const int num_blocks = ec.b1_count + ec.b2_count;
    const int total = ec.b1_count * (ec.b1_data + ec.ec_cw) + ec.b2_count * (ec.b2_data + ec.ec_cw);
    if (static_cast<int>(raw.size()) < total || num_blocks <= 0) {
        return false;
    }
    std::vector<int> data_lens(static_cast<size_t>(num_blocks));
    std::vector<std::vector<int>> blocks(static_cast<size_t>(num_blocks));
    for (int i = 0; i < ec.b1_count; ++i) {
        data_lens[static_cast<size_t>(i)] = ec.b1_data;
        blocks[static_cast<size_t>(i)].resize(static_cast<size_t>(ec.b1_data + ec.ec_cw), 0);
    }
    for (int i = 0; i < ec.b2_count; ++i) {
        const size_t idx = static_cast<size_t>(ec.b1_count + i);
        data_lens[idx] = ec.b2_data;
        blocks[idx].resize(static_cast<size_t>(ec.b2_data + ec.ec_cw), 0);
    }
    const int max_data = std::max(static_cast<int>(ec.b1_data), static_cast<int>(ec.b2_data));
    int pos = 0;
    for (int j = 0; j < max_data; ++j) {
        for (int b = 0; b < num_blocks; ++b) {
            if (j < data_lens[static_cast<size_t>(b)]) {
                blocks[static_cast<size_t>(b)][static_cast<size_t>(j)] =
                    raw[static_cast<size_t>(pos++)];
            }
        }
    }
    for (int j = 0; j < ec.ec_cw; ++j) {
        for (int b = 0; b < num_blocks; ++b) {
            const int dl = data_lens[static_cast<size_t>(b)];
            blocks[static_cast<size_t>(b)][static_cast<size_t>(dl + j)] =
                raw[static_cast<size_t>(pos++)];
        }
    }
    const auto &gf = GfField::qr_256();
    out_data.clear();
    for (int b = 0; b < num_blocks; ++b) {
        if (!rs_decode_gf2m(gf, blocks[static_cast<size_t>(b)], ec.ec_cw)) {
            return false;
        }
        for (int j = 0; j < data_lens[static_cast<size_t>(b)]; ++j) {
            out_data.push_back(
                static_cast<uint8_t>(blocks[static_cast<size_t>(b)][static_cast<size_t>(j)]));
        }
    }
    return true;
}

bool decode_rmqr_stream(const std::vector<uint8_t> &data_cw, const RmqrVersion &v,
                        std::vector<uint8_t> &out_payload, std::string &out_text) {
    BitReader br(data_cw);
    out_payload.clear();
    out_text.clear();
    bool has_data = false;
    bool gs1 = false;

    while (br.available() >= 3) {
        uint32_t mode = 0;
        if (!br.read_bits(3, mode)) {
            break;
        }
        if (mode == 0) { // Terminator
            break;
        } else if (mode == 5 || mode == 6) { // FNC1
            gs1 = true;
            continue;
        } else if (mode == 7) { // ECI
            uint32_t b1 = 0;
            if (!br.read_bits(8, b1)) {
                return false;
            }
            if ((b1 & 0x80u) != 0) {
                uint32_t b2 = 0;
                if (!br.read_bits(8, b2)) {
                    return false;
                }
                if ((b1 & 0x40u) != 0) {
                    uint32_t b3 = 0;
                    if (!br.read_bits(8, b3)) {
                        return false;
                    }
                }
            }
            continue;
        }
        uint32_t count = 0;
        if (mode == 1) { // Numeric
            if (!br.read_bits(v.cci_num, count)) {
                break;
            }
            has_data = true;
            while (count >= 3) {
                uint32_t tr = 0;
                if (!br.read_bits(10, tr) || tr >= 1000) {
                    return false;
                }
                out_payload.push_back(static_cast<uint8_t>('0' + tr / 100));
                out_payload.push_back(static_cast<uint8_t>('0' + (tr / 10) % 10));
                out_payload.push_back(static_cast<uint8_t>('0' + tr % 10));
                count -= 3;
            }
            if (count == 2) {
                uint32_t pr = 0;
                if (!br.read_bits(7, pr) || pr >= 100) {
                    return false;
                }
                out_payload.push_back(static_cast<uint8_t>('0' + pr / 10));
                out_payload.push_back(static_cast<uint8_t>('0' + pr % 10));
            } else if (count == 1) {
                uint32_t sg = 0;
                if (!br.read_bits(4, sg) || sg >= 10) {
                    return false;
                }
                out_payload.push_back(static_cast<uint8_t>('0' + sg));
            }
        } else if (mode == 2) { // Alphanumeric
            if (!br.read_bits(v.cci_alpha, count)) {
                break;
            }
            has_data = true;
            while (count >= 2) {
                uint32_t pr = 0;
                if (!br.read_bits(11, pr) || pr >= 45 * 45) {
                    return false;
                }
                const char c1 = kRmqrAlnum[pr / 45];
                const char c2 = kRmqrAlnum[pr % 45];
                out_payload.push_back(static_cast<uint8_t>(gs1 && c1 == '%' ? 0x1D : c1));
                out_payload.push_back(static_cast<uint8_t>(gs1 && c2 == '%' ? 0x1D : c2));
                count -= 2;
            }
            if (count == 1) {
                uint32_t sg = 0;
                if (!br.read_bits(6, sg) || sg >= 45) {
                    return false;
                }
                const char c = kRmqrAlnum[sg];
                out_payload.push_back(static_cast<uint8_t>(gs1 && c == '%' ? 0x1D : c));
            }
        } else if (mode == 3) { // Byte
            if (!br.read_bits(v.cci_byte, count)) {
                break;
            }
            has_data = true;
            for (uint32_t i = 0; i < count; ++i) {
                uint32_t b = 0;
                if (!br.read_bits(8, b)) {
                    return false;
                }
                out_payload.push_back(static_cast<uint8_t>(b));
            }
        } else if (mode == 4) { // Kanji
            if (!br.read_bits(v.cci_kanji, count)) {
                break;
            }
            has_data = true;
            for (uint32_t i = 0; i < count; ++i) {
                uint32_t kv = 0;
                if (!br.read_bits(13, kv)) {
                    return false;
                }
                uint32_t assembled = ((kv / 0xC0u) << 8) | (kv % 0xC0u);
                assembled += (assembled < 0x1F00u) ? 0x8140u : 0xC140u;
                out_payload.push_back(static_cast<uint8_t>((assembled >> 8) & 0xFFu));
                out_payload.push_back(static_cast<uint8_t>(assembled & 0xFFu));
            }
        } else {
            return false;
        }
    }

    if (!has_data || out_payload.empty()) {
        return false;
    }
    out_text.assign(reinterpret_cast<const char *>(out_payload.data()), out_payload.size());
    return true;
}

bool try_decode_rmqr_single(const BitMatrix &m, DecodedSymbol &out_symbol) {
    const RmqrVersion *v = find_rmqr_version(m.width(), m.height());
    if (!v) {
        return false;
    }
    int fmt_ver = 0;
    bool ec_h = false;
    if (!decode_rmqr_format(m, fmt_ver, ec_h) || fmt_ver != v->version) {
        return false;
    }
    const RmqrEcSpec &ec = ec_h ? v->ec_h : v->ec_m;
    const int total_cw =
        ec.b1_count * (ec.b1_data + ec.ec_cw) + ec.b2_count * (ec.b2_data + ec.ec_cw);
    const BitMatrix func = build_rmqr_function_pattern(*v);

    std::vector<uint8_t> raw;
    raw.reserve(static_cast<size_t>(total_cw));
    uint8_t cur = 0;
    int bits_read = 0;
    bool up = true;
    for (int x = v->width - 2; x > 0; x -= 2) {
        for (int row = 0; row < v->height; ++row) {
            const int y = up ? (v->height - 1 - row) : row;
            for (int col = 0; col < 2; ++col) {
                const int xx = x - col;
                if (xx < 0 || func.get(xx, y)) {
                    continue;
                }
                const bool mask = (((y / 2) + (xx / 3)) % 2) == 0;
                const bool bit = m.get(xx, y) != mask;
                cur = static_cast<uint8_t>((cur << 1) | (bit ? 1u : 0u));
                if (++bits_read % 8 == 0) {
                    raw.push_back(cur);
                    cur = 0;
                }
            }
        }
        up = !up;
    }
    if (static_cast<int>(raw.size()) != total_cw) {
        return false;
    }

    std::vector<uint8_t> data_cw;
    if (!rmqr_deinterleave_and_rs(raw, ec, data_cw)) {
        return false;
    }
    std::vector<uint8_t> payload;
    std::string text;
    if (!decode_rmqr_stream(data_cw, *v, payload, text)) {
        return false;
    }
    out_symbol.format = BARCODE_FORMAT_RMQR_CODE;
    out_symbol.payload = std::move(payload);
    out_symbol.text = std::move(text);
    out_symbol.decoder_id = "rmqr_native";
    return true;
}

void add_unique_rmqr(std::vector<DecodedSymbol> &out, DecodedSymbol sym) {
    for (const auto &e : out) {
        if (e.format == sym.format && e.text == sym.text && e.payload == sym.payload) {
            return;
        }
    }
    out.push_back(std::move(sym));
}

bool try_rmqr_bbox(const BitMatrix &bits, int x0, int y0, int x1, int y1, int32_t base_orient,
                   std::vector<DecodedSymbol> &out_symbols) {
    const float bw = static_cast<float>(x1 - x0 + 1);
    const float bh = static_cast<float>(y1 - y0 + 1);
    if (bw < 27.0f || bh < 7.0f) {
        return false;
    }
    const float ratio = bw / bh;
    if (ratio < 1.7f || ratio > 25.0f) {
        return false;
    }

    // Score the 32 rMQR symbol sizes by aspect-ratio match (rMQR bounding box omits 1-mod quiet
    // zone — add 2 modules to width/height? No: dark outer border IS the timing pattern at 0..w-1).
    std::vector<std::pair<float, const RmqrVersion *>> cands;
    for (const auto &v : kRmqrVersions) {
        const float vr = static_cast<float>(v.width) / static_cast<float>(v.height);
        const float err = std::fabs(std::log(ratio / vr));
        if (err < 0.14f) {
            // Check module pitch consistency (must be >= 0.8 px/module and roughly square).
            const float mx = bw / static_cast<float>(v.width);
            const float my = bh / static_cast<float>(v.height);
            if (mx >= 0.8f && my >= 0.8f && std::fabs(mx - my) <= std::max(mx, my) * 0.15f) {
                cands.push_back({err, &v});
            }
        }
    }
    std::sort(cands.begin(), cands.end(),
              [](const auto &a, const auto &b) { return a.first < b.first; });
    if (cands.size() > 6) {
        cands.resize(6);
    }

    const Point2f tl{static_cast<float>(x0), static_cast<float>(y0)};
    const Point2f tr{static_cast<float>(x1 + 1), static_cast<float>(y0)};
    const Point2f br{static_cast<float>(x1 + 1), static_cast<float>(y1 + 1)};
    const Point2f bl{static_cast<float>(x0), static_cast<float>(y1 + 1)};

    for (const auto &cand : cands) {
        const RmqrVersion *v = cand.second;
        PerspectiveTransform t = PerspectiveTransform::quad_to_quad(
            {0.0f, 0.0f}, {static_cast<float>(v->width), 0.0f},
            {static_cast<float>(v->width), static_cast<float>(v->height)},
            {0.0f, static_cast<float>(v->height)}, tl, tr, br, bl);
        const BitMatrix grid = sample_grid(bits, v->width, v->height, t);
        if (grid.empty()) {
            continue;
        }
        DecodedSymbol sym;
        if (decode_rmqr_module_matrix(grid, sym)) {
            sym.orientation_degrees = (sym.orientation_degrees + base_orient) % 360;
            sym.bounding_box = barcode_rect_t{x0, y0, x1 - x0 + 1, y1 - y0 + 1};
            add_unique_rmqr(out_symbols, std::move(sym));
            return true;
        }
    }
    return false;
}

} // namespace

bool decode_rmqr_module_matrix(const BitMatrix &modules, DecodedSymbol &out_symbol) {
    if (modules.empty()) {
        return false;
    }
    if (try_decode_rmqr_single(modules, out_symbol)) {
        out_symbol.orientation_degrees = 0;
        return true;
    }
    BitMatrix r180 = modules.rotate_90_cw().rotate_90_cw();
    if (try_decode_rmqr_single(r180, out_symbol)) {
        out_symbol.orientation_degrees = 180;
        return true;
    }
    return false;
}

void decode_rmqr_from_matrix(const BitMatrix &bits, int32_t base_orientation,
                             std::vector<DecodedSymbol> &out_symbols) {
    const int w = bits.width();
    const int h = bits.height();
    if (w < 27 || h < 7) {
        return;
    }
    int gx0 = w, gy0 = h, gx1 = -1, gy1 = -1;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            if (bits.get(x, y)) {
                gx0 = std::min(gx0, x);
                gx1 = std::max(gx1, x);
                gy0 = std::min(gy0, y);
                gy1 = std::max(gy1, y);
            }
        }
    }
    if (gx1 > gx0 && gy1 > gy0) {
        if (try_rmqr_bbox(bits, gx0, gy0, gx1, gy1, base_orientation, out_symbols)) {
            return;
        }
    }
    // Also try 90-degree rotated bounding box for vertical rMQR symbols.
    if (h >= 27 && w >= 7) {
        BitMatrix rot = bits.rotate_90_cw();
        const int rw = rot.width();
        const int rh = rot.height();
        int rx0 = rw, ry0 = rh, rx1 = -1, ry1 = -1;
        for (int y = 0; y < rh; ++y) {
            for (int x = 0; x < rw; ++x) {
                if (rot.get(x, y)) {
                    rx0 = std::min(rx0, x);
                    rx1 = std::max(rx1, x);
                    ry0 = std::min(ry0, y);
                    ry1 = std::max(ry1, y);
                }
            }
        }
        if (rx1 > rx0 && ry1 > ry0) {
            try_rmqr_bbox(rot, rx0, ry0, rx1, ry1, (base_orientation + 90) % 360, out_symbols);
        }
    }
}

bool decode_rmqr_image(const GrayImageView &view, std::vector<DecodedSymbol> &out_symbols) {
    const size_t before = out_symbols.size();
    {
        BitMatrix b = binarize_otsu(view, false);
        decode_rmqr_from_matrix(b, 0, out_symbols);
    }
    if (out_symbols.size() == before) {
        BitMatrix b = binarize_adaptive(view, false);
        decode_rmqr_from_matrix(b, 0, out_symbols);
    }
    if (out_symbols.size() == before) {
        BitMatrix b = binarize_otsu(view, true);
        decode_rmqr_from_matrix(b, 0, out_symbols);
    }
    return out_symbols.size() > before;
}

} // namespace barcode::twod
