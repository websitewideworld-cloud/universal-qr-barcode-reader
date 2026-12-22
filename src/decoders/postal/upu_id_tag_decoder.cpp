#include "upu_id_tag_decoder.hpp"

#include "../../detection/postal_sampler.hpp"
#include "postal_math.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace barcode {
namespace {

int bar_to_fadt_val(BarState s) {
    switch (s) {
    case BarState::Full:
        return 0; // F
    case BarState::Ascender:
        return 1; // A
    case BarState::Descender:
        return 2; // D
    case BarState::Tracker:
        return 3; // T
    }
    return -1;
}

void rs_63_51_encode(const uint8_t data_c12_to_24[13], uint8_t out_r[12]) {
    // GF(64) with primitive polynomial x^6 + x + 1 (67), 12 roots alpha^1 .. alpha^12
    uint8_t alog[64]{};
    uint8_t logt[64]{};
    uint32_t v = 1;
    for (uint32_t i = 0; i < 63; ++i) {
        alog[i] = static_cast<uint8_t>(v);
        logt[v] = static_cast<uint8_t>(i);
        v <<= 1;
        if (v & 64u) {
            v ^= 67u;
        }
    }
    auto gf_mul = [&](uint8_t a, uint8_t b) -> uint8_t {
        if (a == 0 || b == 0) {
            return 0;
        }
        return alog[(static_cast<uint32_t>(logt[a]) + static_cast<uint32_t>(logt[b])) % 63u];
    };

    uint8_t g[13]{};
    g[0] = 1;
    uint8_t root = alog[1];
    for (int i = 0; i < 12; ++i) {
        for (int j = 12; j > 0; --j) {
            g[j] = static_cast<uint8_t>(g[j - 1] ^ gf_mul(g[j], root));
        }
        g[0] = gf_mul(g[0], root);
        root = gf_mul(root, 2);
    }

    // Message polynomial d[0..62]: d[0..11]=0, d[12..24]=data_c12_to_24, d[25..62]=0
    uint8_t d[63]{};
    for (int i = 0; i < 13; ++i) {
        d[12 + i] = data_c12_to_24[i];
    }
    for (int i = 62; i >= 12; --i) {
        uint8_t fb = d[i];
        if (fb != 0) {
            for (int j = 0; j < 12; ++j) {
                d[i - 12 + j] = static_cast<uint8_t>(d[i - 12 + j] ^ gf_mul(g[j], fb));
            }
        }
    }
    for (int i = 0; i < 12; ++i) {
        out_r[i] = d[i];
    }
}

bool decode_upu_s18d_dir(const std::vector<BarState> &bars, int32_t orientation_deg,
                         DecodedSymbol &out_symbol) {
    // UPU S18d 4-State ID-tag: 57 bars (19 symbols) or 75 bars (25 symbols)
    if (bars.size() != 57 && bars.size() != 75) {
        return false;
    }
    const size_t total_syms = bars.size() / 3;
    std::vector<uint8_t> syms(total_syms);
    for (size_t i = 0; i < total_syms; ++i) {
        const int b0 = bar_to_fadt_val(bars[i * 3]);
        const int b1 = bar_to_fadt_val(bars[i * 3 + 1]);
        const int b2 = bar_to_fadt_val(bars[i * 3 + 2]);
        if (b0 < 0 || b1 < 0 || b2 < 0) {
            return false;
        }
        syms[i] = static_cast<uint8_t>((b0 << 4) | (b1 << 2) | b2);
    }

    // syms[0..12] correspond to c[24]..c[12] in reverse order
    uint8_t data_c[13]{};
    for (int i = 0; i < 13; ++i) {
        data_c[12 - i] = syms[static_cast<size_t>(i)];
    }

    uint8_t expected_r[12]{};
    rs_63_51_encode(data_c, expected_r);
    const size_t parity_syms = total_syms - 13; // 6 for 57 bars, 12 for 75 bars
    for (size_t i = 0; i < parity_syms; ++i) {
        if (syms[13 + i] != expected_r[11 - i]) {
            return false;
        }
    }

    // Reconstruct 78-bit binary string from syms[0..12]
    uint64_t hi = 0; // top 18 bits
    uint64_t lo = 0; // bottom 60 bits
    for (size_t i = 0; i < 13; ++i) {
        if (i < 3) {
            hi = (hi << 6) | syms[i];
        } else {
            lo = (lo << 6) | syms[i];
        }
    }
    auto get_bits = [&](int start_bit, int len) -> uint64_t {
        uint64_t val = 0;
        for (int k = 0; k < len; ++k) {
            int pos = start_bit + k;
            uint64_t bit = 0;
            if (pos < 18) {
                bit = (hi >> (17 - pos)) & 1ULL;
            } else {
                bit = (lo >> (77 - pos)) & 1ULL;
            }
            val = (val << 1) | bit;
        }
        return val;
    };

    // Bit layout (78 bits):
    // [0..3]: formatcode (0010=J18C, 0011=J18D)
    // [4..11]: first 8 bits of tag_bits (b04..11)
    // [12..17]: leftsync (must be 22 = 010110)
    // [18..59]: middle 42 bits of tag_bits
    // [60..65]: rightsync (must be 38 = 100110)
    // [66..77]: last 12 bits of tag_bits
    const uint32_t fmt_code = static_cast<uint32_t>(get_bits(0, 4));
    const uint32_t left_sync = static_cast<uint32_t>(get_bits(12, 6));
    const uint32_t right_sync = static_cast<uint32_t>(get_bits(60, 6));
    if ((fmt_code != 2u && fmt_code != 3u) || left_sync != 22u || right_sync != 38u) {
        return false;
    }

    // Extract 62 tag_bits into a 64-bit integer (bits 0..61 MSB->LSB)
    uint64_t tag = 0;
    auto push_bits = [&](uint64_t v, int len) { tag = (tag << len) | v; };
    push_bits(get_bits(4, 8), 8);
    push_bits(get_bits(18, 42), 42);
    push_bits(get_bits(66, 12), 12);

    auto tag_bits = [&](int idx, int len) -> uint32_t {
        return static_cast<uint32_t>((tag >> (62 - idx - len)) & ((1ULL << len) - 1ULL));
    };

    // b0..15: 3-char issuer (base-40: Z=0..A=25, 9=26..0=35)
    static constexpr char kBase36[37] = "ZYXWVUTSRQPONMLKJIHGFEDCBA9876543210";
    const uint32_t iss_val = tag_bits(0, 16);
    const uint32_t i0 = iss_val / 1600u;
    const uint32_t i1 = (iss_val / 40u) % 40u;
    const uint32_t i2 = iss_val % 40u;
    if (i0 >= 36u || i1 >= 36u || i2 >= 36u) {
        return false;
    }
    std::string iss;
    iss.push_back(kBase36[i0]);
    iss.push_back(kBase36[i1]);
    iss.push_back(kBase36[i2]);

    // b16..27: 3 hex digits (equipment)
    char eq[4]{};
    std::snprintf(eq, sizeof(eq), "%03X", tag_bits(16, 12));

    // b28..29: priority ("N","L","H","U")
    static constexpr char kPri[5] = "NLHU";
    const char pri = kPri[tag_bits(28, 2)];

    // b30..49 (20 bits) + b50..51 (tracking 2 bits) + b52..61 (10 bits)
    const uint32_t s_hi = tag_bits(30, 20);
    const uint32_t track_idx = tag_bits(50, 2);
    const uint32_t s_lo = tag_bits(52, 10);
    const uint32_t b34_63 = (s_hi << 10) | s_lo;
    static constexpr char kTrack[5] = "TFDN";
    const char track = kTrack[track_idx];

    std::string text;
    if (fmt_code == 2u) {
        const uint32_t serial = b34_63 % 16384u;
        const uint32_t dt = b34_63 / 16384u;
        const uint32_t mon = (dt / 5120u) + 1u;
        const uint32_t rem1 = dt % 5120u;
        const uint32_t day = rem1 / 160u;
        const uint32_t rem2 = rem1 % 160u;
        const uint32_t hour = rem2 / 6u;
        const uint32_t min10 = rem2 % 6u;
        if (mon < 1u || mon > 12u || day < 1u || day > 31u || hour > 23u || min10 > 5u) {
            return false;
        }
        char buf[32]{};
        std::snprintf(buf, sizeof(buf), "J18C%s%s%c%02u%02u%02u%u%05u%c", iss.c_str(), eq, pri, mon,
                      day, hour, min10, serial, track);
        text = buf;
    } else {
        if (b34_63 > 1073741823u) {
            return false;
        }
        char buf[32]{};
        std::snprintf(buf, sizeof(buf), "J18D%s%s%c%012u%c", iss.c_str(), eq, pri, b34_63, track);
        text = buf;
    }

    out_symbol.format = BARCODE_FORMAT_UPU_ID_TAG;
    out_symbol.text = std::move(text);
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = orientation_deg;
    out_symbol.bounding_box = barcode_rect_t{0, 0, 0, 0};
    out_symbol.decoder_id = "native_upu_s18d";
    return true;
}

} // namespace

bool UpuIdTagDecoder::decode_image(const GrayImageView &view, DecodedSymbol &out_symbol) const {
    const std::vector<BarState> bars = sample_postal_bars(view);
    if (decode_upu_s18d_dir(bars, 0, out_symbol)) {
        return true;
    }
    const std::vector<BarState> rev = reverse_flip_4state_bars(bars);
    return decode_upu_s18d_dir(rev, 180, out_symbol);
}

} // namespace barcode
