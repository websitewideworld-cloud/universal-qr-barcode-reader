#include "ean_addon_decoder.hpp"

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

constexpr uint8_t kLPatterns[10][4] = {{3, 2, 1, 1}, {2, 2, 2, 1}, {2, 1, 2, 2}, {1, 4, 1, 1},
                                       {1, 1, 3, 2}, {1, 2, 3, 1}, {1, 1, 1, 4}, {1, 3, 1, 2},
                                       {1, 2, 1, 3}, {3, 1, 1, 2}};

constexpr uint8_t kGPatterns[10][4] = {{1, 1, 2, 3}, {1, 2, 2, 2}, {2, 2, 1, 2}, {1, 1, 4, 1},
                                       {2, 3, 1, 1}, {1, 3, 2, 1}, {4, 1, 1, 1}, {2, 1, 3, 1},
                                       {3, 1, 2, 1}, {2, 1, 1, 3}};

constexpr uint8_t kEan5Parity[10] = {0b11000, 0b10100, 0b10010, 0b10001, 0b01100,
                                     0b00110, 0b00011, 0b01010, 0b01001, 0b00101};

int match_4(const int32_t *runs, const uint8_t table[10][4]) {
    int32_t total = runs[0] + runs[1] + runs[2] + runs[3];
    if (total < 4) {
        return -1;
    }
    int best = -1;
    int32_t best_err = 1000000;
    const int32_t max_err = total * 25 / 100;
    for (int d = 0; d < 10; ++d) {
        int32_t err = 0;
        for (int i = 0; i < 4; ++i) {
            err += std::abs(runs[i] * 7 - static_cast<int32_t>(table[d][i]) * total);
        }
        if (err < best_err && err <= max_err * 7) {
            best_err = err;
            best = d;
        }
    }
    return best;
}

bool match_addon_guard(const int32_t *runs) {
    // 1, 1, 2
    return runs[0] > 0 && runs[1] > 0 && runs[2] > runs[0] &&
           std::max(runs[0], runs[1]) * 2 <= std::min(runs[0], runs[1]) * 3;
}

} // namespace

bool EanAddonDecoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
                                      int32_t row_y, DecodedSymbol &out_symbol) const {
    const size_t first_bar = starts_with_bar ? 0 : 1;

    if (target_format_ == BARCODE_FORMAT_EAN_2) {
        // Guard(3) + D1(4) + Sep(2) + D2(4) = 13 runs (+ optional trailing quiet zone)
        if ((runs.size() != first_bar + 13 && runs.size() != first_bar + 14) ||
            !match_addon_guard(&runs[first_bar])) {
            return false;
        }
        int32_t l0 = match_4(&runs[first_bar + 3], kLPatterns);
        int32_t g0 = match_4(&runs[first_bar + 3], kGPatterns);
        int32_t l1 = match_4(&runs[first_bar + 9], kLPatterns);
        int32_t g1 = match_4(&runs[first_bar + 9], kGPatterns);
        int d0 = (l0 >= 0) ? l0 : g0;
        int d1 = (l1 >= 0) ? l1 : g1;
        if (d0 < 0 || d1 < 0) {
            return false;
        }
        int parity = ((l0 < 0) ? 2 : 0) | ((l1 < 0) ? 1 : 0);
        int val = d0 * 10 + d1;
        if ((val % 4) != parity) {
            return false;
        }
        out_symbol.format = BARCODE_FORMAT_EAN_2;
        out_symbol.text = std::string(1, static_cast<char>('0' + d0)) +
                          std::string(1, static_cast<char>('0' + d1));
        out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
        out_symbol.orientation_degrees = 0;
        out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
        out_symbol.decoder_id = "native_ean_addon";
        return true;
    }

    if (target_format_ == BARCODE_FORMAT_EAN_5) {
        // Guard(3) + 5*4 + 4*2 = 31 runs (+ optional trailing quiet zone)
        if ((runs.size() != first_bar + 31 && runs.size() != first_bar + 32) ||
            !match_addon_guard(&runs[first_bar])) {
            return false;
        }
        std::string digits;
        uint8_t parity = 0;
        for (int i = 0; i < 5; ++i) {
            const int32_t *el = &runs[first_bar + 3 + i * 6];
            int l = match_4(el, kLPatterns);
            int g = match_4(el, kGPatterns);
            if (l < 0 && g < 0) {
                return false;
            }
            parity <<= 1;
            if (l >= 0) {
                digits.push_back(static_cast<char>('0' + l));
            } else {
                digits.push_back(static_cast<char>('0' + g));
                parity |= 1;
            }
        }
        int sum = ((digits[0] - '0') + (digits[2] - '0') + (digits[4] - '0')) * 3 +
                  ((digits[1] - '0') + (digits[3] - '0')) * 9;
        if (kEan5Parity[sum % 10] != parity) {
            return false;
        }
        out_symbol.format = BARCODE_FORMAT_EAN_5;
        out_symbol.text = std::move(digits);
        out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
        out_symbol.orientation_degrees = 0;
        out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
        out_symbol.decoder_id = "native_ean_addon";
        return true;
    }
    return false;
}

} // namespace barcode
