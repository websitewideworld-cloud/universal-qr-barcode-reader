#include "korea_post_decoder.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

// 6-bit slot presence mask for Korea Post digits 0..9 (each digit spans 6 slots of 4X = 24X)
constexpr uint8_t kKoreaDigitSlotMasks[10] = {
    0b111001, // 0
    0b001111, // 1
    0b010111, // 2
    0b100111, // 3
    0b011011, // 4
    0b101011, // 5
    0b110011, // 6
    0b011101, // 7
    0b101101, // 8
    0b110101  // 9
};

bool decode_korea_bars(const std::vector<int32_t> &bar_starts,
                       const std::vector<int32_t> &bar_widths, bool reversed, int32_t row_y,
                       int32_t orient, DecodedSymbol &out_symbol) {
    // Korea Post always encodes 7 digits (6 data reversed + 1 check) with exactly 4 bars per digit
    if (bar_starts.size() != 28) {
        return false;
    }

    int32_t min_bw = *std::min_element(bar_widths.begin(), bar_widths.end());
    int32_t max_bw = *std::max_element(bar_widths.begin(), bar_widths.end());
    if (min_bw <= 0 || max_bw * 2 > min_bw * 3) {
        return false;
    }

    int64_t sum_bw = 0;
    for (int32_t w : bar_widths) {
        sum_bw += w;
    }
    const double u = static_cast<double>(sum_bw) / 28.0;
    const double pitch = 4.0 * u;

    // Anchor to check digit's final bar at slot 41 (forward rightmost, reversed leftmost)
    const double anchor_x = static_cast<double>(reversed ? bar_starts.front() : bar_starts.back());
    bool slots[42]{};
    for (size_t k = 0; k < 28; ++k) {
        double dist = reversed ? (static_cast<double>(bar_starts[k]) - anchor_x)
                               : (anchor_x - static_cast<double>(bar_starts[k]));
        int offset = static_cast<int>(std::round(dist / pitch));
        if (std::abs(dist / pitch - offset) > 0.38 || offset < 0 || offset > 41) {
            return false;
        }
        int slot = 41 - offset;
        if (slots[slot]) {
            return false;
        }
        slots[slot] = true;
    }

    int raw_digits[7]{};
    for (int d_idx = 0; d_idx < 7; ++d_idx) {
        uint8_t mask = 0;
        for (int s = 0; s < 6; ++s) {
            mask = static_cast<uint8_t>((mask << 1) | (slots[d_idx * 6 + s] ? 1u : 0u));
        }
        int found = -1;
        for (int v = 0; v < 10; ++v) {
            if (kKoreaDigitSlotMasks[v] == mask) {
                found = v;
                break;
            }
        }
        if (found < 0) {
            return false;
        }
        raw_digits[d_idx] = found;
    }

    // First 6 symbols represent the 6-digit payload in reverse order; 7th is Mod-10 check
    int sum = 0;
    std::string text(6, '0');
    for (int i = 0; i < 6; ++i) {
        int val = raw_digits[5 - i];
        sum += val;
        text[static_cast<size_t>(i)] = static_cast<char>('0' + val);
    }
    int expected_chk = (10 - (sum % 10)) % 10;
    if (raw_digits[6] != expected_chk) {
        return false;
    }

    out_symbol.format = BARCODE_FORMAT_KOREA_POST;
    out_symbol.text = std::move(text);
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = orient;
    out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
    out_symbol.decoder_id = "native_korea_post";
    return true;
}

} // namespace

bool KoreaPostDecoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
                                       int32_t row_y, DecodedSymbol &out_symbol) const {
    std::vector<int32_t> bar_starts;
    std::vector<int32_t> bar_widths;
    int32_t x = 0;
    for (size_t i = 0; i < runs.size(); ++i) {
        bool is_bar = starts_with_bar ? ((i % 2) == 0) : ((i % 2) == 1);
        if (is_bar) {
            bar_starts.push_back(x);
            bar_widths.push_back(runs[i]);
        }
        x += runs[i];
    }

    if (bar_starts.size() != 28) {
        return false;
    }
    if (decode_korea_bars(bar_starts, bar_widths, false, row_y, 0, out_symbol)) {
        return true;
    }
    return decode_korea_bars(bar_starts, bar_widths, true, row_y, 180, out_symbol);
}

} // namespace barcode
