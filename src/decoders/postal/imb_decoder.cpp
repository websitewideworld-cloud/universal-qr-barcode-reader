#include "imb_decoder.hpp"

#include "../../detection/postal_sampler.hpp"
#include "postal_math.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

// USPS-B-3200 Appendix D Table IV (1-indexed mapping into bar_map[130])
constexpr uint8_t kImbBarToCharIdx[130] = {
    67,  6,   78,  16,  86, 95,  34,  40,  45,  113, 117, 121, 62, 87, 18,  104, 41, 76, 57,
    119, 115, 72,  97,  2,  127, 26,  105, 35,  122, 52,  114, 7,  24, 82,  68,  63, 94, 44,
    77,  112, 70,  100, 39, 30,  107, 15,  125, 85,  10,  65,  54, 88, 20,  106, 46, 66, 8,
    116, 29,  61,  99,  80, 90,  37,  123, 51,  25,  84,  129, 56, 4,  109, 96,  28, 36, 47,
    11,  71,  33,  102, 21, 9,   17,  49,  124, 79,  64,  91,  42, 69, 53,  60,  14, 1,  27,
    103, 126, 75,  89,  50, 120, 19,  32,  110, 92,  111, 130, 59, 31, 12,  81,  43, 55, 5,
    74,  22,  101, 128, 58, 118, 48,  108, 38,  98,  93,  23,  83, 13, 73,  3};

uint16_t reverse13(uint16_t v) {
    uint16_t r = 0;
    for (int i = 0; i < 13; ++i) {
        r = static_cast<uint16_t>((r << 1) | (v & 1u));
        v >>= 1;
    }
    return r;
}

int popcount13(uint16_t v) {
    int c = 0;
    for (int i = 0; i < 13; ++i) {
        c += (v >> i) & 1u;
    }
    return c;
}

void build_nof13_lut(int bits, uint16_t *out_tbl, int table_len, uint16_t *out_rev_idx) {
    std::fill(out_rev_idx, out_rev_idx + 8192, static_cast<uint16_t>(0xFFFFu));
    int lo = 0;
    int hi = table_len - 1;
    for (int val = 0; val < 8192; ++val) {
        uint16_t u = static_cast<uint16_t>(val);
        if (popcount13(u) != bits) {
            continue;
        }
        uint16_t rv = reverse13(u);
        if (rv < u) {
            continue;
        }
        if (u == rv) {
            out_tbl[hi] = u;
            out_rev_idx[u] = static_cast<uint16_t>(hi);
            --hi;
        } else {
            out_tbl[lo] = u;
            out_rev_idx[u] = static_cast<uint16_t>(lo);
            ++lo;
            out_tbl[lo] = rv;
            out_rev_idx[rv] = static_cast<uint16_t>(lo);
            ++lo;
        }
    }
}

uint16_t usps_crc11(const uint8_t bytes[13]) {
    constexpr uint16_t poly = 0x0F35u;
    uint16_t fcs = 0x07FFu;
    uint16_t data = static_cast<uint16_t>(bytes[0] << 5);
    for (int bit = 2; bit < 8; ++bit) {
        if ((fcs ^ data) & 0x0400u) {
            fcs = static_cast<uint16_t>((fcs << 1) ^ poly);
        } else {
            fcs = static_cast<uint16_t>(fcs << 1);
        }
        fcs &= 0x07FFu;
        data = static_cast<uint16_t>(data << 1);
    }
    for (int bi = 1; bi < 13; ++bi) {
        data = static_cast<uint16_t>(bytes[bi] << 3);
        for (int bit = 0; bit < 8; ++bit) {
            if ((fcs ^ data) & 0x0400u) {
                fcs = static_cast<uint16_t>((fcs << 1) ^ poly);
            } else {
                fcs = static_cast<uint16_t>(fcs << 1);
            }
            fcs &= 0x07FFu;
            data = static_cast<uint16_t>(data << 1);
        }
    }
    return fcs;
}

bool decode_imb_bars(const std::vector<BarState> &bars, int32_t orient, int32_t width,
                     int32_t height, DecodedSymbol &out_symbol) {
    if (bars.size() != 65) {
        return false;
    }

    // Require non-uniform 4-state bars (exclude pure Full bars)
    bool has_half = false;
    uint8_t bar_map[130]{};
    for (size_t i = 0; i < 65; ++i) {
        if (bars[i] != BarState::Full) {
            has_half = true;
        }
        if (bars[i] == BarState::Full) {
            bar_map[i] = 1;
            bar_map[i + 65] = 1;
        } else if (bars[i] == BarState::Descender) {
            bar_map[i] = 1;
            bar_map[i + 65] = 0;
        } else if (bars[i] == BarState::Ascender) {
            bar_map[i] = 0;
            bar_map[i + 65] = 1;
        } else {
            bar_map[i] = 0;
            bar_map[i + 65] = 0;
        }
    }
    if (!has_half) {
        return false;
    }

    // Build reverse N-of-13 LUTs once
    static uint16_t lut5[1287];
    static uint16_t lut2[78];
    static uint16_t rev5[8192];
    static uint16_t rev2[8192];
    static const bool lut_ready = []() {
        build_nof13_lut(5, lut5, 1287, rev5);
        build_nof13_lut(2, lut2, 78, rev2);
        return true;
    }();
    (void)lut_ready;

    uint16_t fcs_low = 0;
    uint32_t codewords[10]{};
    for (int i = 0; i < 10; ++i) {
        uint16_t ch = 0;
        for (int j = 0; j < 13; ++j) {
            if (bar_map[kImbBarToCharIdx[13 * i + j] - 1]) {
                ch = static_cast<uint16_t>(ch | (1u << j));
            }
        }
        int bits = popcount13(ch);
        if (bits == 8 || bits == 11) {
            ch = static_cast<uint16_t>(0x1FFFu - ch);
            fcs_low = static_cast<uint16_t>(fcs_low | (1u << i));
            bits = 13 - bits;
        }
        if (bits == 5 && rev5[ch] != 0xFFFFu) {
            codewords[i] = rev5[ch];
        } else if (bits == 2 && rev2[ch] != 0xFFFFu) {
            codewords[i] = 1287u + rev2[ch];
        } else {
            return false;
        }
    }

    uint16_t fcs_msb = 0;
    if (codewords[0] >= 659u) {
        codewords[0] -= 659u;
        fcs_msb = 1024u;
    }
    const uint16_t expected_fcs = static_cast<uint16_t>(fcs_low | fcs_msb);
    if ((codewords[9] & 1u) != 0) {
        return false;
    }
    codewords[9] >>= 1;
    if (codewords[9] >= 636u || codewords[0] >= 659u) {
        return false;
    }

    Uint128 accum{};
    accum.mul_add(1, codewords[0]);
    for (int j = 1; j <= 8; ++j) {
        accum.mul_add(1365, codewords[j]);
    }
    accum.mul_add(636, codewords[9]);

    uint8_t byte_array[13]{};
    accum.to_be13(byte_array);
    byte_array[0] &= 0x3Fu; // Clear bits 102 and 103
    if (usps_crc11(byte_array) != expected_fcs) {
        return false;
    }

    // Extract 20-digit tracking code (digits 19 down to 0) + optional routing ZIP
    char tracker[21]{};
    for (int i = 19; i >= 2; --i) {
        tracker[i] = static_cast<char>('0' + accum.div_mod(10));
    }
    tracker[1] = static_cast<char>('0' + accum.div_mod(5));
    tracker[0] = static_cast<char>('0' + accum.div_mod(10));

    std::string text(tracker, 20);
    if (!accum.is_zero()) {
        std::string zip;
        if (accum.ge_u64(1000100001ULL)) {
            accum.sub_u64(1000100001ULL);
            uint64_t zv = accum.lo64();
            if (accum.w[2] != 0 || accum.w[3] != 0 || zv > 99999999999ULL) {
                return false;
            }
            zip.assign(11, '0');
            for (int i = 10; i >= 0; --i) {
                zip[static_cast<size_t>(i)] = static_cast<char>('0' + (zv % 10));
                zv /= 10;
            }
        } else if (accum.ge_u64(100001ULL)) {
            accum.sub_u64(100001ULL);
            uint64_t zv = accum.lo64();
            if (zv > 999999999ULL) {
                return false;
            }
            zip.assign(9, '0');
            for (int i = 8; i >= 0; --i) {
                zip[static_cast<size_t>(i)] = static_cast<char>('0' + (zv % 10));
                zv /= 10;
            }
        } else {
            accum.sub_u64(1ULL);
            uint64_t zv = accum.lo64();
            if (zv > 99999ULL) {
                return false;
            }
            zip.assign(5, '0');
            for (int i = 4; i >= 0; --i) {
                zip[static_cast<size_t>(i)] = static_cast<char>('0' + (zv % 10));
                zv /= 10;
            }
        }
        text.push_back('-');
        text += zip;
    }

    out_symbol.format = BARCODE_FORMAT_USPS_INTELLIGENT_MAIL;
    out_symbol.text = std::move(text);
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = orient;
    out_symbol.bounding_box = barcode_rect_t{0, 0, width, height};
    out_symbol.decoder_id = "native_imb";
    return true;
}

} // namespace

bool ImbDecoder::decode_image(const GrayImageView &view, DecodedSymbol &out_symbol) const {
    auto bars = sample_postal_bars(view);
    if (bars.size() != 65) {
        return false;
    }
    if (decode_imb_bars(bars, 0, view.width, view.height, out_symbol)) {
        return true;
    }
    return decode_imb_bars(reverse_flip_4state_bars(bars), 180, view.width, view.height,
                           out_symbol);
}

} // namespace barcode
