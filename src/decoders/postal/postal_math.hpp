#ifndef BARCODE_INTERNAL_POSTAL_MATH_HPP
#define BARCODE_INTERNAL_POSTAL_MATH_HPP

#include "../../detection/postal_sampler.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace barcode {

// Portable 128-bit unsigned big integer (little-endian 32-bit limbs)
struct Uint128 {
    std::array<uint32_t, 4> w{};

    void mul_add(uint64_t mul, uint64_t add) {
        uint64_t carry = add;
        for (size_t i = 0; i < 4; ++i) {
            uint64_t v = static_cast<uint64_t>(w[i]) * mul + carry;
            w[i] = static_cast<uint32_t>(v & 0xFFFFFFFFu);
            carry = v >> 32;
        }
    }

    uint64_t div_mod(uint64_t divisor) {
        uint64_t rem = 0;
        for (int i = 3; i >= 0; --i) {
            uint64_t cur = (rem << 32) | w[static_cast<size_t>(i)];
            w[static_cast<size_t>(i)] = static_cast<uint32_t>(cur / divisor);
            rem = cur % divisor;
        }
        return rem;
    }

    uint64_t lo64() const {
        return static_cast<uint64_t>(w[0]) | (static_cast<uint64_t>(w[1]) << 32);
    }

    bool is_zero() const { return w[0] == 0 && w[1] == 0 && w[2] == 0 && w[3] == 0; }

    bool ge_u64(uint64_t v) const { return (w[3] != 0 || w[2] != 0) || lo64() >= v; }

    void sub_u64(uint64_t sub) {
        uint64_t lo = lo64();
        if (lo >= sub) {
            uint64_t diff = lo - sub;
            w[0] = static_cast<uint32_t>(diff & 0xFFFFFFFFu);
            w[1] = static_cast<uint32_t>(diff >> 32);
        } else {
            uint64_t diff = lo - sub;
            w[0] = static_cast<uint32_t>(diff & 0xFFFFFFFFu);
            w[1] = static_cast<uint32_t>(diff >> 32);
            if (w[2] > 0) {
                --w[2];
            } else {
                w[2] = 0xFFFFFFFFu;
                --w[3];
            }
        }
    }

    // Export lowest 13 bytes big-endian for USPS IMb CRC-11
    void to_be13(uint8_t out[13]) const {
        for (int i = 0; i < 13; ++i) {
            int byte_le = 12 - i;
            out[i] = static_cast<uint8_t>(
                (w[static_cast<size_t>(byte_le / 4)] >> ((byte_le % 4) * 8)) & 0xFFu);
        }
    }
};

// Verify systematic Reed-Solomon codeword polynomial over GF(2^m) with generator roots
// alpha^1 .. alpha^parity_count (codewords[0] is highest degree).
inline bool gf_rs_verify_syndromes(uint32_t prim_poly, uint32_t gf_size, int parity_count,
                                   const uint8_t *codewords, size_t total_len) {
    if (gf_size > 256 || !codewords || total_len == 0) {
        return false;
    }
    uint8_t alog[256]{};
    uint8_t logt[256]{};
    uint32_t v = 1;
    for (uint32_t i = 0; i < gf_size - 1; ++i) {
        alog[i] = static_cast<uint8_t>(v);
        logt[v] = static_cast<uint8_t>(i);
        v <<= 1;
        if (v & gf_size) {
            v ^= prim_poly;
        }
    }

    const uint32_t mod_mask = gf_size - 1;
    for (int r = 1; r <= parity_count; ++r) {
        uint8_t root_log = static_cast<uint8_t>(r % mod_mask);
        uint8_t s = 0;
        for (size_t i = 0; i < total_len; ++i) {
            if (s != 0) {
                uint32_t idx = (static_cast<uint32_t>(logt[s]) + root_log) % mod_mask;
                s = alog[idx];
            }
            s ^= codewords[i];
        }
        if (s != 0) {
            return false;
        }
    }
    return true;
}

inline std::vector<BarState> reverse_flip_4state_bars(const std::vector<BarState> &bars) {
    std::vector<BarState> rev(bars.rbegin(), bars.rend());
    for (auto &b : rev) {
        if (b == BarState::Ascender) {
            b = BarState::Descender;
        } else if (b == BarState::Descender) {
            b = BarState::Ascender;
        }
    }
    return rev;
}

} // namespace barcode

#endif // BARCODE_INTERNAL_POSTAL_MATH_HPP
