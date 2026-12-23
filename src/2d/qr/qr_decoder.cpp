#include "qr_decoder.hpp"

#include "../common/adaptive_threshold.hpp"
#include "../common/bit_reader.hpp"
#include "../common/gf_rs.hpp"
#include "../common/perspective_transform.hpp"
#include "qr_tables.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

namespace barcode::twod {
namespace {

using qr::kMicroQrFormatMask;
using qr::kMicroQrSpecs;
using qr::kQrAlnumTable;
using qr::kQrFormatDecodeTable;
using qr::kQrVersionDecodeInfo;
using qr::kQrVersions;

int popcount32(uint32_t x) {
    int c = 0;
    while (x) {
        c += (x & 1u) ? 1 : 0;
        x >>= 1;
    }
    return c;
}

bool qr_mask_bit(int mask, int x, int y) {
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
        return ((y * x) % 2 + (y * x) % 3) == 0;
    case 6:
        return (((y * x) % 2 + (y * x) % 3) & 1) == 0;
    case 7:
        return (((y + x) % 2 + (y * x) % 3) & 1) == 0;
    default:
        return false;
    }
}

bool micro_qr_mask_bit(int mask, int x, int y) {
    switch (mask) {
    case 0:
        return (y & 1) == 0;
    case 1:
        return (((y / 2) + (x / 3)) & 1) == 0;
    case 2:
        return (((y * x) % 2 + (y * x) % 3) & 1) == 0;
    case 3:
        return (((y + x) % 2 + (y * x) % 3) & 1) == 0;
    default:
        return false;
    }
}

// QR format info ec bits: 01=L(0), 00=M(1), 11=Q(2), 10=H(3)
int qr_ec_bits_to_index(int ec_bits) {
    switch (ec_bits) {
    case 1:
        return 0; // L
    case 0:
        return 1; // M
    case 3:
        return 2; // Q
    case 2:
        return 3; // H
    default:
        return -1;
    }
}

bool decode_qr_format_bits(uint32_t raw1, uint32_t raw2, int &out_ec_idx, int &out_mask) {
    int best_dist = std::numeric_limits<int>::max();
    int best_val = -1;
    for (const auto &entry : kQrFormatDecodeTable) {
        const int d1 = popcount32(raw1 ^ entry.first);
        if (d1 == 0) {
            best_dist = 0;
            best_val = entry.second;
            break;
        }
        if (d1 < best_dist) {
            best_dist = d1;
            best_val = entry.second;
        }
        const int d2 = popcount32(raw2 ^ entry.first);
        if (d2 == 0) {
            best_dist = 0;
            best_val = entry.second;
            break;
        }
        if (d2 < best_dist) {
            best_dist = d2;
            best_val = entry.second;
        }
    }
    if (best_val < 0 || best_dist > 3) {
        return false;
    }
    out_ec_idx = qr_ec_bits_to_index((best_val >> 3) & 0x3);
    out_mask = best_val & 0x7;
    return out_ec_idx >= 0;
}

uint32_t read_qr_format_1(const BitMatrix &m) {
    uint32_t bits = 0;
    for (int i = 0; i <= 5; ++i) {
        bits = (bits << 1) | (m.get(i, 8) ? 1u : 0u);
    }
    bits = (bits << 1) | (m.get(7, 8) ? 1u : 0u);
    bits = (bits << 1) | (m.get(8, 8) ? 1u : 0u);
    bits = (bits << 1) | (m.get(8, 7) ? 1u : 0u);
    for (int j = 5; j >= 0; --j) {
        bits = (bits << 1) | (m.get(8, j) ? 1u : 0u);
    }
    return bits;
}

uint32_t read_qr_format_2(const BitMatrix &m) {
    const int dim = m.width();
    uint32_t bits = 0;
    for (int j = dim - 1; j >= dim - 7; --j) {
        bits = (bits << 1) | (m.get(8, j) ? 1u : 0u);
    }
    for (int i = dim - 8; i < dim; ++i) {
        bits = (bits << 1) | (m.get(i, 8) ? 1u : 0u);
    }
    return bits;
}

int decode_qr_version(const BitMatrix &m) {
    const int dim = m.width();
    if (dim != m.height() || dim < 21 || ((dim - 17) % 4) != 0) {
        return -1;
    }
    const int prov = (dim - 17) / 4;
    if (prov >= 1 && prov <= 6) {
        return prov;
    }
    if (prov < 7 || prov > 40) {
        return -1;
    }
    uint32_t v1 = 0;
    for (int j = 5; j >= 0; --j) {
        for (int i = dim - 9; i >= dim - 11; --i) {
            v1 = (v1 << 1) | (m.get(i, j) ? 1u : 0u);
        }
    }
    uint32_t v2 = 0;
    for (int i = 5; i >= 0; --i) {
        for (int j = dim - 9; j >= dim - 11; --j) {
            v2 = (v2 << 1) | (m.get(i, j) ? 1u : 0u);
        }
    }
    int best_dist = 4;
    int best_ver = -1;
    for (size_t idx = 0; idx < kQrVersionDecodeInfo.size(); ++idx) {
        const uint32_t target = kQrVersionDecodeInfo[idx];
        const int d1 = popcount32(v1 ^ target);
        if (d1 < best_dist) {
            best_dist = d1;
            best_ver = static_cast<int>(idx) + 7;
        }
        const int d2 = popcount32(v2 ^ target);
        if (d2 < best_dist) {
            best_dist = d2;
            best_ver = static_cast<int>(idx) + 7;
        }
    }
    return best_ver;
}

BitMatrix build_qr_function_pattern(int version) {
    const int dim = 17 + 4 * version;
    BitMatrix fp(dim, dim);
    auto fill_rect = [&](int x0, int y0, int w, int h) {
        for (int y = y0; y < y0 + h; ++y) {
            for (int x = x0; x < x0 + w; ++x) {
                fp.set(x, y, true);
            }
        }
    };
    // Finders + separators + format info
    fill_rect(0, 0, 9, 9);
    fill_rect(dim - 8, 0, 8, 9);
    fill_rect(0, dim - 8, 9, 8);
    // Timing patterns
    fill_rect(6, 0, 1, dim);
    fill_rect(0, 6, dim, 1);
    // Alignment patterns
    const auto &vi = kQrVersions[version - 1];
    for (int i = 0; i < vi.align_count; ++i) {
        for (int j = 0; j < vi.align_count; ++j) {
            if ((i == 0 && j == 0) || (i == 0 && j == vi.align_count - 1) ||
                (i == vi.align_count - 1 && j == 0)) {
                continue;
            }
            const int cx = vi.align_centers[j];
            const int cy = vi.align_centers[i];
            fill_rect(cx - 2, cy - 2, 5, 5);
        }
    }
    // Version info
    if (version >= 7) {
        fill_rect(dim - 11, 0, 3, 6);
        fill_rect(0, dim - 11, 6, 3);
    }
    return fp;
}

std::vector<uint8_t> extract_qr_codewords(const BitMatrix &m, int version, int mask) {
    const int dim = 17 + 4 * version;
    const BitMatrix fp = build_qr_function_pattern(version);
    std::vector<uint8_t> result;
    result.reserve(static_cast<size_t>((dim * dim) / 8));

    bool reading_up = true;
    int bit_count = 0;
    uint8_t cur_byte = 0;

    for (int j = dim - 1; j > 0; j -= 2) {
        if (j == 6) {
            --j; // Skip vertical timing column
        }
        for (int count = 0; count < dim; ++count) {
            const int y = reading_up ? (dim - 1 - count) : count;
            for (int col = 0; col < 2; ++col) {
                const int x = j - col;
                if (!fp.get(x, y)) {
                    const bool bit = m.get(x, y) != qr_mask_bit(mask, x, y);
                    cur_byte = static_cast<uint8_t>((cur_byte << 1) | (bit ? 1u : 0u));
                    ++bit_count;
                    if (bit_count == 8) {
                        result.push_back(cur_byte);
                        cur_byte = 0;
                        bit_count = 0;
                    }
                }
            }
        }
        reading_up = !reading_up;
    }
    return result;
}

bool decode_qr_blocks(const std::vector<uint8_t> &raw_cw, int version, int ec_idx,
                      std::vector<uint8_t> &out_data) {
    const auto &ec = kQrVersions[version - 1].ec[ec_idx];
    const int total_blocks = ec.g1.count + ec.g2.count;
    if (total_blocks <= 0) {
        return false;
    }
    const int expected_total = ec.g1.count * (ec.g1.data_codewords + ec.ec_codewords_per_block) +
                               ec.g2.count * (ec.g2.data_codewords + ec.ec_codewords_per_block);
    if (static_cast<int>(raw_cw.size()) < expected_total) {
        return false;
    }

    struct Block {
        int data_len = 0;
        std::vector<int> cw;
    };
    std::vector<Block> blocks(static_cast<size_t>(total_blocks));
    for (int i = 0; i < ec.g1.count; ++i) {
        blocks[static_cast<size_t>(i)].data_len = ec.g1.data_codewords;
        blocks[static_cast<size_t>(i)].cw.resize(
            static_cast<size_t>(ec.g1.data_codewords + ec.ec_codewords_per_block), 0);
    }
    for (int i = 0; i < ec.g2.count; ++i) {
        const size_t idx = static_cast<size_t>(ec.g1.count + i);
        blocks[idx].data_len = ec.g2.data_codewords;
        blocks[idx].cw.resize(static_cast<size_t>(ec.g2.data_codewords + ec.ec_codewords_per_block),
                              0);
    }

    const int shorter = ec.g1.data_codewords;
    const int longer = ec.g2.count > 0 ? ec.g2.data_codewords : shorter;
    int raw_idx = 0;
    for (int i = 0; i < shorter; ++i) {
        for (int b = 0; b < total_blocks; ++b) {
            blocks[static_cast<size_t>(b)].cw[static_cast<size_t>(i)] =
                raw_cw[static_cast<size_t>(raw_idx++)];
        }
    }
    if (longer > shorter) {
        for (int b = ec.g1.count; b < total_blocks; ++b) {
            blocks[static_cast<size_t>(b)].cw[static_cast<size_t>(shorter)] =
                raw_cw[static_cast<size_t>(raw_idx++)];
        }
    }
    for (int i = 0; i < ec.ec_codewords_per_block; ++i) {
        for (int b = 0; b < total_blocks; ++b) {
            auto &blk = blocks[static_cast<size_t>(b)];
            blk.cw[static_cast<size_t>(blk.data_len + i)] = raw_cw[static_cast<size_t>(raw_idx++)];
        }
    }

    out_data.clear();
    const auto &gf = GfField::qr_256();
    for (auto &blk : blocks) {
        if (!rs_decode_gf2m(gf, blk.cw, ec.ec_codewords_per_block)) {
            return false;
        }
        for (int i = 0; i < blk.data_len; ++i) {
            out_data.push_back(static_cast<uint8_t>(blk.cw[static_cast<size_t>(i)]));
        }
    }
    return true;
}

int qr_char_count_bits(int mode, int version) {
    if (version <= 9) {
        switch (mode) {
        case 1:
            return 10; // Numeric
        case 2:
            return 9; // Alphanumeric
        case 4:
            return 8; // Byte
        case 8:
            return 8; // Kanji
        default:
            return 0;
        }
    }
    if (version <= 26) {
        switch (mode) {
        case 1:
            return 12;
        case 2:
            return 11;
        case 4:
            return 16;
        case 8:
            return 10;
        default:
            return 0;
        }
    }
    switch (mode) {
    case 1:
        return 14;
    case 2:
        return 13;
    case 4:
        return 16;
    case 8:
        return 12;
    default:
        return 0;
    }
}

void append_latin1_or_utf8(const std::vector<uint8_t> &raw, std::string &out_text) {
    for (uint8_t b : raw) {
        out_text.push_back(static_cast<char>(b));
    }
}

bool decode_qr_byte_stream(const std::vector<uint8_t> &data, int version,
                           std::vector<uint8_t> &out_payload, std::string &out_text) {
    BitReader br(data);
    out_payload.clear();
    out_text.clear();

    bool fnc1_first = false;
    bool fnc1_second = false;
    bool has_data = false;

    while (br.available() >= 4) {
        uint32_t mode = 0;
        if (!br.read_bits(4, mode)) {
            break;
        }
        if (mode == 0) {
            break; // Terminator
        }
        if (mode == 5) { // FNC1 first position
            fnc1_first = true;
            continue;
        }
        if (mode == 9) { // FNC1 second position
            uint32_t app_id = 0;
            if (!br.read_bits(8, app_id)) {
                return false;
            }
            fnc1_second = true;
            continue;
        }
        if (mode == 3) { // Structured Append
            if (!br.skip_bits(16)) {
                return false;
            }
            continue;
        }
        if (mode == 7) { // ECI
            uint32_t first = 0;
            if (!br.read_bits(8, first)) {
                return false;
            }
            if ((first & 0x80u) == 0) {
                // 7-bit ECI
            } else if ((first & 0xC0u) == 0x80u) {
                if (!br.skip_bits(8)) {
                    return false;
                }
            } else if ((first & 0xE0u) == 0xC0u) {
                if (!br.skip_bits(16)) {
                    return false;
                }
            } else {
                return false;
            }
            continue;
        }
        if (mode == 13) { // Hanzi mode
            uint32_t subset = 0;
            uint32_t count = 0;
            const int count_bits = version <= 9 ? 8 : (version <= 26 ? 10 : 12);
            if (!br.read_bits(4, subset) || !br.read_bits(count_bits, count)) {
                return false;
            }
            for (uint32_t i = 0; i < count; ++i) {
                uint32_t v = 0;
                if (!br.read_bits(13, v)) {
                    return false;
                }
                const uint32_t assembled = ((v / 0x60u) << 8) | (v % 0x60u);
                const uint32_t gb = assembled + (assembled < 0x0A00u ? 0xA1A1u : 0xA6A1u);
                out_payload.push_back(static_cast<uint8_t>((gb >> 8) & 0xFFu));
                out_payload.push_back(static_cast<uint8_t>(gb & 0xFFu));
            }
            has_data = true;
            continue;
        }

        const int count_bits = qr_char_count_bits(static_cast<int>(mode), version);
        if (count_bits == 0) {
            return false;
        }
        uint32_t count = 0;
        if (!br.read_bits(count_bits, count)) {
            return false;
        }
        has_data = true;

        if (mode == 1) { // Numeric
            while (count >= 3) {
                uint32_t triple = 0;
                if (!br.read_bits(10, triple) || triple >= 1000) {
                    return false;
                }
                out_payload.push_back(static_cast<uint8_t>('0' + (triple / 100)));
                out_payload.push_back(static_cast<uint8_t>('0' + ((triple / 10) % 10)));
                out_payload.push_back(static_cast<uint8_t>('0' + (triple % 10)));
                count -= 3;
            }
            if (count == 2) {
                uint32_t pair = 0;
                if (!br.read_bits(7, pair) || pair >= 100) {
                    return false;
                }
                out_payload.push_back(static_cast<uint8_t>('0' + (pair / 10)));
                out_payload.push_back(static_cast<uint8_t>('0' + (pair % 10)));
            } else if (count == 1) {
                uint32_t single = 0;
                if (!br.read_bits(4, single) || single >= 10) {
                    return false;
                }
                out_payload.push_back(static_cast<uint8_t>('0' + single));
            }
        } else if (mode == 2) { // Alphanumeric
            const bool gs1 = fnc1_first || fnc1_second;
            while (count >= 2) {
                uint32_t pair = 0;
                if (!br.read_bits(11, pair) || pair >= 45 * 45) {
                    return false;
                }
                const char c1 = kQrAlnumTable[pair / 45];
                const char c2 = kQrAlnumTable[pair % 45];
                out_payload.push_back(static_cast<uint8_t>(gs1 && c1 == '%' ? 0x1D : c1));
                out_payload.push_back(static_cast<uint8_t>(gs1 && c2 == '%' ? 0x1D : c2));
                count -= 2;
            }
            if (count == 1) {
                uint32_t single = 0;
                if (!br.read_bits(6, single) || single >= 45) {
                    return false;
                }
                const char c = kQrAlnumTable[single];
                out_payload.push_back(static_cast<uint8_t>(gs1 && c == '%' ? 0x1D : c));
            }
        } else if (mode == 4) { // Byte
            for (uint32_t i = 0; i < count; ++i) {
                uint32_t b = 0;
                if (!br.read_bits(8, b)) {
                    return false;
                }
                out_payload.push_back(static_cast<uint8_t>(b));
            }
        } else if (mode == 8) { // Kanji (Shift-JIS raw bytes preserved)
            for (uint32_t i = 0; i < count; ++i) {
                uint32_t v = 0;
                if (!br.read_bits(13, v)) {
                    return false;
                }
                uint32_t assembled = ((v / 0xC0u) << 8) | (v % 0xC0u);
                assembled += (assembled < 0x1F00u) ? 0x8140u : 0xC140u;
                out_payload.push_back(static_cast<uint8_t>((assembled >> 8) & 0xFFu));
                out_payload.push_back(static_cast<uint8_t>(assembled & 0xFFu));
            }
        } else {
            return false;
        }
    }

    if (!has_data) {
        return false;
    }
    append_latin1_or_utf8(out_payload, out_text);
    return true;
}

bool try_decode_qr_single_matrix(const BitMatrix &modules, DecodedSymbol &out_symbol) {
    const int version = decode_qr_version(modules);
    if (version < 1 || version > 40) {
        return false;
    }
    int ec_idx = -1;
    int mask = -1;
    if (!decode_qr_format_bits(read_qr_format_1(modules), read_qr_format_2(modules), ec_idx,
                               mask)) {
        return false;
    }
    const std::vector<uint8_t> raw_cw = extract_qr_codewords(modules, version, mask);
    std::vector<uint8_t> data_cw;
    if (!decode_qr_blocks(raw_cw, version, ec_idx, data_cw)) {
        return false;
    }
    std::vector<uint8_t> payload;
    std::string text;
    if (!decode_qr_byte_stream(data_cw, version, payload, text)) {
        return false;
    }
    out_symbol.format = BARCODE_FORMAT_QR_CODE;
    out_symbol.payload = std::move(payload);
    out_symbol.text = std::move(text);
    out_symbol.decoder_id = "qr_model2_native";
    return true;
}

// --- Micro QR decoding helpers ---

uint32_t read_micro_qr_format(const BitMatrix &m) {
    // ISO/IEC 18004 Figure 19: x = 1..8 at y = 8, then y = 7..1 at x = 8
    uint32_t bits = 0;
    for (int i = 1; i <= 8; ++i) {
        bits = (bits << 1) | (m.get(i, 8) ? 1u : 0u);
    }
    for (int j = 7; j >= 1; --j) {
        bits = (bits << 1) | (m.get(8, j) ? 1u : 0u);
    }
    return bits;
}

bool decode_micro_qr_format(uint32_t raw, int &out_sym_num, int &out_mask) {
    // Valid Micro QR format words encode 5 data bits (3-bit symbol num, 2-bit mask) with BCH(15,5)
    // Generator polynomial: x^10 + x^8 + x^5 + x^4 + x^2 + x + 1 (0x537)
    int best_dist = 4;
    int best_data = -1;
    for (uint32_t data = 0; data < 32; ++data) {
        uint32_t d = data << 10;
        for (int i = 14; i >= 10; --i) {
            if ((d >> i) & 1u) {
                d ^= (0x537u << (i - 10));
            }
        }
        const uint32_t encoded = ((data << 10) | d) ^ kMicroQrFormatMask;
        const int dist = popcount32(raw ^ encoded);
        if (dist < best_dist) {
            best_dist = dist;
            best_data = static_cast<int>(data);
        }
    }
    if (best_data < 0) {
        return false;
    }
    out_sym_num = (best_data >> 2) & 0x7;
    out_mask = best_data & 0x3;
    return true;
}

bool is_micro_qr_function(int dim, int x, int y) {
    (void)dim;
    if (x == 0 || y == 0) {
        return true; // Timing patterns
    }
    if (x <= 8 && y <= 8) {
        return true; // Finder + separator + format
    }
    return false;
}

std::vector<uint8_t> extract_micro_qr_codewords(const BitMatrix &m,
                                                const qr::MicroQrSymbolSpec &spec, int mask) {
    const int dim = 9 + 2 * spec.version;
    const int total_cw = spec.data_cw + spec.ec_cw;
    std::vector<uint8_t> cw(static_cast<size_t>(total_cw), 0);

    bool reading_up = true;
    int cw_idx = 0;
    int bit_idx = 0;
    int bits_in_cur = (spec.has_half_cw && cw_idx == spec.data_cw - 1) ? 4 : 8;

    for (int j = dim - 1; j > 0; j -= 2) {
        for (int count = 0; count < dim; ++count) {
            const int y = reading_up ? (dim - 1 - count) : count;
            for (int col = 0; col < 2; ++col) {
                const int x = j - col;
                if (x < 0 || is_micro_qr_function(dim, x, y)) {
                    continue;
                }
                if (cw_idx >= total_cw) {
                    return cw;
                }
                const bool bit = m.get(x, y) != micro_qr_mask_bit(mask, x, y);
                cw[static_cast<size_t>(cw_idx)] =
                    static_cast<uint8_t>((cw[static_cast<size_t>(cw_idx)] << 1) | (bit ? 1u : 0u));
                ++bit_idx;
                if (bit_idx == bits_in_cur) {
                    if (spec.has_half_cw && cw_idx == spec.data_cw - 1) {
                        // ISO/IEC 18004: 4-bit partial final data codeword is placed in the MSBs
                        cw[static_cast<size_t>(cw_idx)] <<= 4;
                    }
                    ++cw_idx;
                    bit_idx = 0;
                    bits_in_cur = (spec.has_half_cw && cw_idx == spec.data_cw - 1) ? 4 : 8;
                }
            }
        }
        reading_up = !reading_up;
    }
    return cw;
}

bool decode_micro_qr_payload(const std::vector<uint8_t> &data_cw, const qr::MicroQrSymbolSpec &spec,
                             std::vector<uint8_t> &out_payload, std::string &out_text) {
    // Pack data bits tightly (respecting 4-bit half codeword on M1 / M3)
    std::vector<uint8_t> packed;
    uint32_t acc = 0;
    int acc_bits = 0;
    for (int i = 0; i < spec.data_cw; ++i) {
        const bool is_half = spec.has_half_cw && i == spec.data_cw - 1;
        const int nbits = is_half ? 4 : 8;
        const uint32_t val = is_half ? (static_cast<uint32_t>(data_cw[static_cast<size_t>(i)]) >> 4)
                                     : static_cast<uint32_t>(data_cw[static_cast<size_t>(i)]);
        acc = (acc << nbits) | (val & ((1u << nbits) - 1u));
        acc_bits += nbits;
        while (acc_bits >= 8) {
            acc_bits -= 8;
            packed.push_back(static_cast<uint8_t>((acc >> acc_bits) & 0xFFu));
        }
    }
    if (acc_bits > 0) {
        packed.push_back(static_cast<uint8_t>((acc << (8 - acc_bits)) & 0xFFu));
    }

    const int mode_bits = spec.version - 1; // M1=0, M2=1, M3=2, M4=3
    const int term_bits = 2 * spec.version + 1;
    BitReader br(packed);
    out_payload.clear();
    out_text.clear();
    bool has_data = false;

    while (true) {
        if (static_cast<int>(br.available()) < mode_bits) {
            break;
        }
        uint32_t mode = 0;
        if (mode_bits > 0) {
            if (!br.read_bits(mode_bits, mode)) {
                break;
            }
        }
        // Check terminator: all-zero of length term_bits
        if (mode == 0 && static_cast<int>(br.available()) < term_bits - mode_bits) {
            break;
        }
        // ISO/IEC 18004 Table 2: mode values for Micro QR
        const int count_bits_num = spec.version + 2; // M1:3, M2:4, M3:5, M4:6
        const int count_bits_alpha = spec.version + 1;
        const int count_bits_byte = spec.version + 1;
        const int count_bits_kanji = spec.version;

        if (mode == 0) { // Numeric
            uint32_t count = 0;
            if (!br.read_bits(count_bits_num, count)) {
                break;
            }
            if (count == 0) {
                break;
            }
            has_data = true;
            while (count >= 3) {
                uint32_t triple = 0;
                if (!br.read_bits(10, triple) || triple >= 1000) {
                    return false;
                }
                out_payload.push_back(static_cast<uint8_t>('0' + (triple / 100)));
                out_payload.push_back(static_cast<uint8_t>('0' + ((triple / 10) % 10)));
                out_payload.push_back(static_cast<uint8_t>('0' + (triple % 10)));
                count -= 3;
            }
            if (count == 2) {
                uint32_t pair = 0;
                if (!br.read_bits(7, pair) || pair >= 100) {
                    return false;
                }
                out_payload.push_back(static_cast<uint8_t>('0' + (pair / 10)));
                out_payload.push_back(static_cast<uint8_t>('0' + (pair % 10)));
            } else if (count == 1) {
                uint32_t single = 0;
                if (!br.read_bits(4, single) || single >= 10) {
                    return false;
                }
                out_payload.push_back(static_cast<uint8_t>('0' + single));
            }
        } else if (mode == 1 && spec.version >= 2) { // Alphanumeric
            uint32_t count = 0;
            if (!br.read_bits(count_bits_alpha, count)) {
                break;
            }
            has_data = true;
            while (count >= 2) {
                uint32_t pair = 0;
                if (!br.read_bits(11, pair) || pair >= 45 * 45) {
                    return false;
                }
                out_payload.push_back(static_cast<uint8_t>(kQrAlnumTable[pair / 45]));
                out_payload.push_back(static_cast<uint8_t>(kQrAlnumTable[pair % 45]));
                count -= 2;
            }
            if (count == 1) {
                uint32_t single = 0;
                if (!br.read_bits(6, single) || single >= 45) {
                    return false;
                }
                out_payload.push_back(static_cast<uint8_t>(kQrAlnumTable[single]));
            }
        } else if (mode == 2 && spec.version >= 3) { // Byte
            uint32_t count = 0;
            if (!br.read_bits(count_bits_byte, count)) {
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
        } else if (mode == 3 && spec.version >= 3) { // Kanji
            uint32_t count = 0;
            if (!br.read_bits(count_bits_kanji, count)) {
                break;
            }
            has_data = true;
            for (uint32_t i = 0; i < count; ++i) {
                uint32_t v = 0;
                if (!br.read_bits(13, v)) {
                    return false;
                }
                uint32_t assembled = ((v / 0xC0u) << 8) | (v % 0xC0u);
                assembled += (assembled < 0x1F00u) ? 0x8140u : 0xC140u;
                out_payload.push_back(static_cast<uint8_t>((assembled >> 8) & 0xFFu));
                out_payload.push_back(static_cast<uint8_t>(assembled & 0xFFu));
            }
        } else {
            return false;
        }
    }
    if (!has_data) {
        return false;
    }
    append_latin1_or_utf8(out_payload, out_text);
    return true;
}

bool try_decode_micro_qr_single_matrix(const BitMatrix &modules, DecodedSymbol &out_symbol) {
    const int dim = modules.width();
    if (dim != modules.height() || dim < 11 || dim > 17 || ((dim - 9) % 2) != 0) {
        return false;
    }
    // Validate white separator at index 7 and alternating timing tracks at indices 8..dim-1
    if (modules.get(7, 0) || modules.get(0, 7)) {
        return false;
    }
    for (int i = 8; i < dim; ++i) {
        const bool expect_dark = (i & 1) == 0;
        if (modules.get(i, 0) != expect_dark || modules.get(0, i) != expect_dark) {
            return false;
        }
    }
    int sym_num = -1;
    int mask = -1;
    if (!decode_micro_qr_format(read_micro_qr_format(modules), sym_num, mask)) {
        return false;
    }
    const auto &spec = kMicroQrSpecs[sym_num];
    if (9 + 2 * spec.version != dim) {
        return false;
    }
    std::vector<uint8_t> cw_bytes = extract_micro_qr_codewords(modules, spec, mask);
    std::vector<int> cw(cw_bytes.begin(), cw_bytes.end());
    if (!rs_decode_gf2m(GfField::qr_256(), cw, spec.ec_cw)) {
        return false;
    }
    std::vector<uint8_t> data_cw(static_cast<size_t>(spec.data_cw));
    for (int i = 0; i < spec.data_cw; ++i) {
        data_cw[static_cast<size_t>(i)] = static_cast<uint8_t>(cw[static_cast<size_t>(i)]);
    }
    std::vector<uint8_t> payload;
    std::string text;
    if (!decode_micro_qr_payload(data_cw, spec, payload, text)) {
        return false;
    }
    out_symbol.format = BARCODE_FORMAT_MICRO_QR_CODE;
    out_symbol.payload = std::move(payload);
    out_symbol.text = std::move(text);
    out_symbol.decoder_id = "micro_qr_native";
    return true;
}

// --- Finder pattern detector ---

struct FinderPattern {
    float x = 0.0f;
    float y = 0.0f;
    float mod_size = 0.0f;
    int count = 1;
};

bool found_ratio_11311(const int runs[5], float &out_mod_size) {
    int total = 0;
    for (int i = 0; i < 5; ++i) {
        if (runs[i] <= 0) {
            return false;
        }
        total += runs[i];
    }
    if (total < 7) {
        return false;
    }
    const float mod = static_cast<float>(total) / 7.0f;
    const float tol = mod * 0.55f;
    out_mod_size = mod;
    return std::fabs(runs[0] - mod) < tol && std::fabs(runs[1] - mod) < tol &&
           std::fabs(runs[2] - 3.0f * mod) < 3.0f * tol && std::fabs(runs[3] - mod) < tol &&
           std::fabs(runs[4] - mod) < tol;
}

float center_from_end(const int runs[5], int end) {
    return static_cast<float>(end - runs[4] - runs[3]) - static_cast<float>(runs[2]) * 0.5f;
}

float cross_check_dir(const BitMatrix &bits, int start_x, int start_y, int dx, int dy, int max_run,
                      int expected_total, float &out_mod) {
    const int w = bits.width();
    const int h = bits.height();
    int runs[5] = {0, 0, 0, 0, 0};

    int cx = start_x;
    int cy = start_y;
    while (cx >= 0 && cy >= 0 && cx < w && cy < h && bits.get(cx, cy)) {
        ++runs[2];
        cx -= dx;
        cy -= dy;
    }
    if (cx < 0 || cy < 0 || cx >= w || cy >= h) {
        return -1.0f;
    }
    while (cx >= 0 && cy >= 0 && cx < w && cy < h && !bits.get(cx, cy) && runs[1] <= max_run) {
        ++runs[1];
        cx -= dx;
        cy -= dy;
    }
    if (runs[1] == 0 || runs[1] > max_run) {
        return -1.0f;
    }
    while (cx >= 0 && cy >= 0 && cx < w && cy < h && bits.get(cx, cy) && runs[0] <= max_run) {
        ++runs[0];
        cx -= dx;
        cy -= dy;
    }
    if (runs[0] == 0 || runs[0] > max_run) {
        return -1.0f;
    }

    cx = start_x + dx;
    cy = start_y + dy;
    while (cx >= 0 && cy >= 0 && cx < w && cy < h && bits.get(cx, cy)) {
        ++runs[2];
        cx += dx;
        cy += dy;
    }
    while (cx >= 0 && cy >= 0 && cx < w && cy < h && !bits.get(cx, cy) && runs[3] <= max_run) {
        ++runs[3];
        cx += dx;
        cy += dy;
    }
    if (runs[3] == 0 || runs[3] > max_run) {
        return -1.0f;
    }
    while (cx >= 0 && cy >= 0 && cx < w && cy < h && bits.get(cx, cy) && runs[4] <= max_run) {
        ++runs[4];
        cx += dx;
        cy += dy;
    }
    if (runs[4] == 0 || runs[4] > max_run) {
        return -1.0f;
    }

    const int total = runs[0] + runs[1] + runs[2] + runs[3] + runs[4];
    if (5 * std::abs(total - expected_total) >= 2 * expected_total) {
        return -1.0f;
    }
    if (!found_ratio_11311(runs, out_mod)) {
        return -1.0f;
    }
    const int end_coord = dx != 0 ? cx : cy;
    return center_from_end(runs, end_coord);
}

bool cross_check_diagonal(const BitMatrix &bits, int cx, int cy, int max_run, int expected_total) {
    const int w = bits.width();
    const int h = bits.height();
    int runs[5] = {0, 0, 0, 0, 0};
    int i = 0;
    while (cx >= i && cy >= i && bits.get(cx - i, cy - i)) {
        ++runs[2];
        ++i;
    }
    if (runs[2] == 0) {
        return false;
    }
    while (cx >= i && cy >= i && !bits.get(cx - i, cy - i) && runs[1] <= max_run) {
        ++runs[1];
        ++i;
    }
    if (runs[1] == 0 || runs[1] > max_run) {
        return false;
    }
    while (cx >= i && cy >= i && bits.get(cx - i, cy - i) && runs[0] <= max_run) {
        ++runs[0];
        ++i;
    }
    if (runs[0] == 0 || runs[0] > max_run) {
        return false;
    }
    i = 1;
    while (cx + i < w && cy + i < h && bits.get(cx + i, cy + i)) {
        ++runs[2];
        ++i;
    }
    while (cx + i < w && cy + i < h && !bits.get(cx + i, cy + i) && runs[3] <= max_run) {
        ++runs[3];
        ++i;
    }
    if (runs[3] == 0 || runs[3] > max_run) {
        return false;
    }
    while (cx + i < w && cy + i < h && bits.get(cx + i, cy + i) && runs[4] <= max_run) {
        ++runs[4];
        ++i;
    }
    if (runs[4] == 0 || runs[4] > max_run) {
        return false;
    }
    const int total = runs[0] + runs[1] + runs[2] + runs[3] + runs[4];
    float mod = 0.0f;
    return std::abs(total - expected_total) < 2 * expected_total && found_ratio_11311(runs, mod);
}

std::vector<FinderPattern> detect_finder_patterns(const BitMatrix &bits, bool skip_diag = false) {
    const int w = bits.width();
    const int h = bits.height();
    std::vector<FinderPattern> patterns;
    const int row_step = std::max<int>(1, std::min(h, w) / 180);

    for (int y = 0; y < h; y += row_step) {
        int runs[5] = {0, 0, 0, 0, 0};
        int state = 0;
        for (int x = 0; x < w; ++x) {
            const bool dark = bits.get(x, y);
            if (dark) {
                if (state == 1 || state == 3) {
                    ++state;
                }
                ++runs[state];
            } else {
                if (state == 0 || state == 2 || state == 4) {
                    if (state == 4) {
                        float mod = 0.0f;
                        if (found_ratio_11311(runs, mod)) {
                            const int cx = static_cast<int>(center_from_end(runs, x));
                            const int total = runs[0] + runs[1] + runs[2] + runs[3] + runs[4];
                            float vmod = 0.0f;
                            const float cy =
                                cross_check_dir(bits, cx, y, 0, 1, runs[2] * 2, total, vmod);
                            if (cy >= 0.0f) {
                                float hmod = 0.0f;
                                const float rcx = cross_check_dir(bits, cx, static_cast<int>(cy), 1,
                                                                  0, runs[2] * 2, total, hmod);
                                if (rcx >= 0.0f &&
                                    (skip_diag || cross_check_diagonal(bits, static_cast<int>(rcx),
                                                                       static_cast<int>(cy),
                                                                       runs[2] * 2, total))) {
                                    const float fmod = (vmod + hmod) * 0.5f;
                                    bool merged = false;
                                    for (auto &fp : patterns) {
                                        if (std::fabs(fp.x - rcx) < fmod * 2.5f &&
                                            std::fabs(fp.y - cy) < fmod * 2.5f &&
                                            std::fabs(fp.mod_size - fmod) <
                                                std::max(1.5f, fmod * 0.5f)) {
                                            const float nc = static_cast<float>(fp.count + 1);
                                            fp.x = (fp.x * fp.count + rcx) / nc;
                                            fp.y = (fp.y * fp.count + cy) / nc;
                                            fp.mod_size = (fp.mod_size * fp.count + fmod) / nc;
                                            ++fp.count;
                                            merged = true;
                                            break;
                                        }
                                    }
                                    if (!merged) {
                                        patterns.push_back({rcx, cy, fmod, 1});
                                    }
                                }
                            }
                        }
                        runs[0] = runs[2];
                        runs[1] = runs[3];
                        runs[2] = runs[4];
                        runs[3] = 1;
                        runs[4] = 0;
                        state = 3;
                    } else {
                        ++state;
                        ++runs[state];
                    }
                } else {
                    ++runs[state];
                }
            }
        }
        if (state == 4) {
            float mod = 0.0f;
            if (found_ratio_11311(runs, mod)) {
                const int cx = static_cast<int>(center_from_end(runs, w));
                const int total = runs[0] + runs[1] + runs[2] + runs[3] + runs[4];
                float vmod = 0.0f;
                const float cy = cross_check_dir(bits, cx, y, 0, 1, runs[2] * 2, total, vmod);
                if (cy >= 0.0f) {
                    float hmod = 0.0f;
                    const float rcx = cross_check_dir(bits, cx, static_cast<int>(cy), 1, 0,
                                                      runs[2] * 2, total, hmod);
                    if (rcx >= 0.0f) {
                        const float fmod = (vmod + hmod) * 0.5f;
                        bool merged = false;
                        for (auto &fp : patterns) {
                            if (std::fabs(fp.x - rcx) < fmod * 2.5f &&
                                std::fabs(fp.y - cy) < fmod * 2.5f) {
                                const float nc = static_cast<float>(fp.count + 1);
                                fp.x = (fp.x * fp.count + rcx) / nc;
                                fp.y = (fp.y * fp.count + cy) / nc;
                                fp.mod_size = (fp.mod_size * fp.count + fmod) / nc;
                                ++fp.count;
                                merged = true;
                                break;
                            }
                        }
                        if (!merged) {
                            patterns.push_back({rcx, cy, fmod, 1});
                        }
                    }
                }
            }
        }
    }

    std::sort(patterns.begin(), patterns.end(),
              [](const FinderPattern &a, const FinderPattern &b) { return a.count > b.count; });
    if (patterns.size() > 18) {
        patterns.resize(18);
    }
    return patterns;
}

float dist_pt(Point2f a, Point2f b) {
    const float dx = a.x - b.x;
    const float dy = a.y - b.y;
    return std::sqrt(dx * dx + dy * dy);
}

bool find_alignment_dark_center(const BitMatrix &bits, float est_x, float est_y, float mod_size,
                                int radius_modules, Point2f &out_pt) {
    // QR alignment pattern is 5x5: dark outer ring, light 3x3 ring, dark center (1:1:1
    // light-dark-light!)
    const int w = bits.width();
    const int h = bits.height();
    const int allowance =
        static_cast<int>(std::ceil(mod_size * static_cast<float>(radius_modules)));
    const int x0 = std::max(0, static_cast<int>(est_x) - allowance);
    const int x1 = std::min(w, static_cast<int>(est_x) + allowance);
    const int y0 = std::max(0, static_cast<int>(est_y) - allowance);
    const int y1 = std::min(h, static_cast<int>(est_y) + allowance);
    const float tol = std::max(1.0f, mod_size * 0.75f);

    float best_dist = std::numeric_limits<float>::max();
    bool found = false;

    for (int y = y0; y < y1; ++y) {
        int runs[3] = {0, 0, 0}; // white, black, white
        int state = -1;
        for (int x = x0; x < x1; ++x) {
            const bool dark = bits.get(x, y);
            if (!dark) {
                if (state == -1) {
                    state = 0;
                    runs[0] = 1;
                } else if (state == 0) {
                    ++runs[0];
                } else if (state == 1) {
                    state = 2;
                    runs[2] = 1;
                } else if (state == 2) {
                    ++runs[2];
                }
            } else {
                if (state == 0) {
                    state = 1;
                    runs[1] = 1;
                } else if (state == 1) {
                    ++runs[1];
                } else if (state == 2) {
                    if (std::fabs(runs[0] - mod_size) < tol &&
                        std::fabs(runs[1] - mod_size) < tol &&
                        std::fabs(runs[2] - mod_size) < tol) {
                        const float cx =
                            static_cast<float>(x - runs[2]) - static_cast<float>(runs[1]) * 0.5f;
                        const int ix = static_cast<int>(cx);
                        // Verify dark center vertically with white-dark-white 1:1:1
                        int uy = y;
                        int dc = 0;
                        while (uy >= 0 && bits.get(ix, uy)) {
                            ++dc;
                            --uy;
                        }
                        int wtop = 0;
                        while (uy >= 0 && !bits.get(ix, uy) && wtop < allowance) {
                            ++wtop;
                            --uy;
                        }
                        int dy = y + 1;
                        while (dy < h && bits.get(ix, dy)) {
                            ++dc;
                            ++dy;
                        }
                        int wbot = 0;
                        while (dy < h && !bits.get(ix, dy) && wbot < allowance) {
                            ++wbot;
                            ++dy;
                        }
                        if (dc > 0 && wtop > 0 && wbot > 0 && std::fabs(wtop - mod_size) < tol &&
                            std::fabs(dc - mod_size) < tol && std::fabs(wbot - mod_size) < tol) {
                            const float cy =
                                static_cast<float>(dy - wbot) - static_cast<float>(dc) * 0.5f;
                            const float d = dist_pt({cx, cy}, {est_x, est_y});
                            if (d < best_dist) {
                                best_dist = d;
                                out_pt = {cx, cy};
                                found = true;
                            }
                        }
                    }
                    runs[0] = 0;
                    runs[1] = 1;
                    runs[2] = 0;
                    state = -1;
                }
            }
        }
    }
    return found;
}

void add_unique_2d(std::vector<DecodedSymbol> &out, DecodedSymbol sym) {
    for (const auto &e : out) {
        if (e.format == sym.format && e.text == sym.text && e.payload == sym.payload) {
            return;
        }
    }
    out.push_back(std::move(sym));
}

bool try_triple(const BitMatrix &bits, const FinderPattern &p0, const FinderPattern &p1,
                const FinderPattern &p2, int32_t base_orientation,
                std::vector<DecodedSymbol> &out_symbols) {
    Point2f pts[3] = {{p0.x, p0.y}, {p1.x, p1.y}, {p2.x, p2.y}};
    const float d01 = dist_pt(pts[0], pts[1]);
    const float d12 = dist_pt(pts[1], pts[2]);
    const float d02 = dist_pt(pts[0], pts[2]);

    // Top-left is opposite the longest side (hypotenuse)
    Point2f tl, a, b;
    if (d12 >= d01 && d12 >= d02) {
        tl = pts[0];
        a = pts[1];
        b = pts[2];
    } else if (d02 >= d01 && d02 >= d12) {
        tl = pts[1];
        a = pts[0];
        b = pts[2];
    } else {
        tl = pts[2];
        a = pts[0];
        b = pts[1];
    }
    // Cross product: (a - tl) x (b - tl) < 0 -> swap so tr = b, bl = a? Wait:
    // In screen coords (x right, y down): TL=(0,0), TR=(1,0), BL=(0,1):
    // (TR - TL) x (BL - TL) = 1*1 - 0*0 = +1 > 0.
    // So if cross(a - tl, b - tl) > 0, tr = a, bl = b; else tr = b, bl = a.
    const float cross = (a.x - tl.x) * (b.y - tl.y) - (a.y - tl.y) * (b.x - tl.x);
    Point2f tr = cross > 0 ? a : b;
    Point2f bl = cross > 0 ? b : a;

    const float side_top = dist_pt(tl, tr);
    const float side_left = dist_pt(tl, bl);
    if (side_top < 10.0f || side_left < 10.0f) {
        return false;
    }
    const float ratio = side_top / side_left;
    if (ratio < 0.5f || ratio > 2.0f) {
        return false;
    }

    const float mod = (p0.mod_size + p1.mod_size + p2.mod_size) / 3.0f;
    if (mod < 0.8f) {
        return false;
    }

    // Refine dimension along top & left
    int est_dim = static_cast<int>(std::lround((side_top + side_left) / (2.0f * mod))) + 7;
    switch (est_dim % 4) {
    case 0:
        ++est_dim;
        break;
    case 2:
        --est_dim;
        break;
    case 3:
        est_dim += 2;
        break;
    default:
        break;
    }
    if (est_dim < 21 || est_dim > 177) {
        return false;
    }

    const int dims_to_try[3] = {est_dim, est_dim - 4, est_dim + 4};
    for (int d_idx = 0; d_idx < 3; ++d_idx) {
        const int dim = dims_to_try[d_idx];
        if (dim < 21 || dim > 177 || ((dim - 17) % 4) != 0) {
            continue;
        }
        const int version = (dim - 17) / 4;
        const float modules_between = static_cast<float>(dim - 7);
        const Point2f br_approx = {tr.x - tl.x + bl.x, tr.y - tl.y + bl.y};

        auto sample_and_try = [&](Point2f br_pt, float br_grid_coord) -> bool {
            const PerspectiveTransform t = PerspectiveTransform::quad_to_quad(
                {3.5f, 3.5f}, {static_cast<float>(dim) - 3.5f, 3.5f},
                {br_grid_coord, br_grid_coord}, {3.5f, static_cast<float>(dim) - 3.5f}, tl, tr,
                br_pt, bl);
            const BitMatrix grid = sample_grid(bits, dim, dim, t);
            if (grid.empty()) {
                return false;
            }
            DecodedSymbol sym;
            if (try_decode_qr_single_matrix(grid, sym) ||
                try_decode_qr_single_matrix(grid.mirror_x(), sym)) {
                sym.orientation_degrees = base_orientation;
                const float minx = std::min({tl.x, tr.x, bl.x, br_pt.x});
                const float miny = std::min({tl.y, tr.y, bl.y, br_pt.y});
                const float maxx = std::max({tl.x, tr.x, bl.x, br_pt.x});
                const float maxy = std::max({tl.y, tr.y, bl.y, br_pt.y});
                sym.bounding_box = barcode_rect_t{static_cast<int32_t>(std::max(0.0f, minx)),
                                                  static_cast<int32_t>(std::max(0.0f, miny)),
                                                  static_cast<int32_t>(maxx - minx + 1.0f),
                                                  static_cast<int32_t>(maxy - miny + 1.0f)};
                add_unique_2d(out_symbols, std::move(sym));
                return true;
            }
            return false;
        };

        if (version >= 2) {
            const float correction = 1.0f - 3.0f / modules_between;
            const float est_ax = tl.x + correction * (br_approx.x - tl.x);
            const float est_ay = tl.y + correction * (br_approx.y - tl.y);
            Point2f align_pt;
            if (find_alignment_dark_center(bits, est_ax, est_ay, mod, 4, align_pt) &&
                sample_and_try(align_pt, static_cast<float>(dim) - 6.5f)) {
                return true;
            }
            if (find_alignment_dark_center(bits, est_ax, est_ay, mod, 8, align_pt) &&
                sample_and_try(align_pt, static_cast<float>(dim) - 6.5f)) {
                return true;
            }
        }
        // Fallback: direct parallelogram corner (works great for v1 and near-planar v2+)
        if (sample_and_try(br_approx, static_cast<float>(dim) - 3.5f)) {
            return true;
        }
    }
    return false;
}

} // namespace

bool decode_qr_payload_stream(const std::vector<uint8_t> &data, int version,
                              std::vector<uint8_t> &out_payload, std::string &out_text) {
    return decode_qr_byte_stream(data, version, out_payload, out_text);
}

bool decode_qr_module_matrix(const BitMatrix &modules, DecodedSymbol &out_symbol) {
    if (modules.empty() || modules.width() != modules.height()) {
        return false;
    }
    BitMatrix cur = modules;
    for (int rot = 0; rot < 4; ++rot) {
        if (try_decode_qr_single_matrix(cur, out_symbol)) {
            out_symbol.orientation_degrees = (rot * 90) % 360;
            return true;
        }
        cur = cur.rotate_90_cw();
    }
    cur = modules.mirror_x();
    for (int rot = 0; rot < 4; ++rot) {
        if (try_decode_qr_single_matrix(cur, out_symbol)) {
            out_symbol.orientation_degrees = (rot * 90) % 360;
            return true;
        }
        cur = cur.rotate_90_cw();
    }
    return false;
}

bool decode_micro_qr_module_matrix(const BitMatrix &modules, DecodedSymbol &out_symbol) {
    if (modules.empty() || modules.width() != modules.height()) {
        return false;
    }
    BitMatrix cur = modules;
    for (int rot = 0; rot < 4; ++rot) {
        if (try_decode_micro_qr_single_matrix(cur, out_symbol)) {
            out_symbol.orientation_degrees = (rot * 90) % 360;
            return true;
        }
        cur = cur.rotate_90_cw();
    }
    cur = modules.mirror_x();
    for (int rot = 0; rot < 4; ++rot) {
        if (try_decode_micro_qr_single_matrix(cur, out_symbol)) {
            out_symbol.orientation_degrees = (rot * 90) % 360;
            return true;
        }
        cur = cur.rotate_90_cw();
    }
    return false;
}

void decode_qr_from_matrix(const BitMatrix &bits, int32_t base_orientation,
                           std::vector<DecodedSymbol> &out_symbols) {
    if (bits.width() < 21 || bits.height() < 21) {
        return;
    }
    const auto patterns = detect_finder_patterns(bits, false);
    const size_t n = patterns.size();
    if (n < 3) {
        return;
    }
    const size_t max_i = std::min<size_t>(n, 12);
    for (size_t i = 0; i < max_i; ++i) {
        for (size_t j = i + 1; j < max_i; ++j) {
            for (size_t k = j + 1; k < max_i; ++k) {
                try_triple(bits, patterns[i], patterns[j], patterns[k], base_orientation,
                           out_symbols);
            }
        }
    }
}

void decode_micro_qr_from_matrix(const BitMatrix &bits, int32_t base_orientation,
                                 std::vector<DecodedSymbol> &out_symbols) {
    if (bits.width() < 11 || bits.height() < 11) {
        return;
    }
    const auto patterns = detect_finder_patterns(bits, true);
    if (patterns.empty()) {
        return;
    }
    const size_t max_p = std::min<size_t>(patterns.size(), 8);
    for (size_t i = 0; i < max_p; ++i) {
        const auto &fp = patterns[i];
        const float mod = fp.mod_size;
        if (mod < 0.8f) {
            continue;
        }
        // Try all 4 corner orientations (finder sits at TL after rotation)
        for (int ver = 1; ver <= 4; ++ver) {
            const int dim = 9 + 2 * ver;
            const float half = static_cast<float>(dim) * mod;
            const float ox = fp.x - 3.5f * mod;
            const float oy = fp.y - 3.5f * mod;

            auto try_box_scaled = [&](float x0, float y0, float w_px, float h_px) -> bool {
                PerspectiveTransform t = PerspectiveTransform::quad_to_quad(
                    {0.0f, 0.0f}, {static_cast<float>(dim), 0.0f},
                    {static_cast<float>(dim), static_cast<float>(dim)},
                    {0.0f, static_cast<float>(dim)}, {x0, y0}, {x0 + w_px, y0},
                    {x0 + w_px, y0 + h_px}, {x0, y0 + h_px});
                const BitMatrix grid = sample_grid(bits, dim, dim, t);
                if (grid.empty()) {
                    return false;
                }
                DecodedSymbol sym;
                if (decode_micro_qr_module_matrix(grid, sym)) {
                    sym.orientation_degrees = (sym.orientation_degrees + base_orientation) % 360;
                    sym.bounding_box =
                        barcode_rect_t{static_cast<int32_t>(std::max(0.0f, x0)),
                                       static_cast<int32_t>(std::max(0.0f, y0)),
                                       static_cast<int32_t>(w_px), static_cast<int32_t>(h_px)};
                    add_unique_2d(out_symbols, std::move(sym));
                    return true;
                }
                return false;
            };

            auto try_box = [&](float x0, float y0) -> bool {
                return try_box_scaled(x0, y0, half, half);
            };

            const float shift = static_cast<float>(dim - 7) * mod;
            if (try_box(ox, oy) || try_box(ox - shift, oy) || try_box(ox, oy - shift) ||
                try_box(ox - shift, oy - shift)) {
                break;
            }
            // Fallback for slight perspective/aspect ratio stretch on photographed Micro QR
            constexpr float kScales[] = {1.06f, 0.94f};
            bool matched = false;
            for (float sy : kScales) {
                for (float sx : {1.0f, 1.06f, 0.94f}) {
                    if (try_box_scaled(ox, oy, half * sx, half * sy)) {
                        matched = true;
                        break;
                    }
                }
                if (matched) {
                    break;
                }
            }
            if (matched) {
                break;
            }
        }
    }
}

bool decode_qr_image(const GrayImageView &view, std::vector<DecodedSymbol> &out_symbols) {
    const size_t before = out_symbols.size();
    // Pass 1: fast Otsu
    {
        BitMatrix b = binarize_otsu(view, false);
        decode_qr_from_matrix(b, 0, out_symbols);
        if (out_symbols.size() == before) {
            decode_micro_qr_from_matrix(b, 0, out_symbols);
        }
    }
    // Pass 2: adaptive local threshold (uneven lighting / shadows)
    if (out_symbols.size() == before) {
        BitMatrix b = binarize_adaptive(view, false);
        decode_qr_from_matrix(b, 0, out_symbols);
        if (out_symbols.size() == before) {
            decode_micro_qr_from_matrix(b, 0, out_symbols);
        }
    }
    // Pass 3: inverted reflectance (white modules on dark background)
    if (out_symbols.size() == before) {
        BitMatrix b = binarize_otsu(view, true);
        decode_qr_from_matrix(b, 0, out_symbols);
        if (out_symbols.size() == before) {
            decode_micro_qr_from_matrix(b, 0, out_symbols);
        }
    }
    if (out_symbols.size() == before) {
        BitMatrix b = binarize_adaptive(view, true);
        decode_qr_from_matrix(b, 0, out_symbols);
        if (out_symbols.size() == before) {
            decode_micro_qr_from_matrix(b, 0, out_symbols);
        }
    }
    return out_symbols.size() > before;
}

} // namespace barcode::twod
