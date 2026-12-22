#include "standard_2of5_decoder.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

constexpr uint8_t kStd2of5DigitMasks[10] = {
    0b00110, // 0
    0b10001, // 1
    0b01001, // 2
    0b11000, // 3
    0b00101, // 4
    0b10100, // 5
    0b01100, // 6
    0b00011, // 7
    0b10010, // 8
    0b01010  // 9
};

int match_std2of5_digit(const int32_t *runs) {
    // 5 bars at even indices (0,2,4,6,8), 4 narrow spaces at odd indices (1,3,5,7)
    int32_t bars[5];
    int32_t sorted[5];
    for (int i = 0; i < 5; ++i) {
        bars[i] = runs[i * 2];
        if (bars[i] <= 0) {
            return -1;
        }
        sorted[i] = bars[i];
    }
    std::sort(sorted, sorted + 5);
    const int32_t max_narrow = sorted[2];
    const int32_t min_wide = sorted[3];
    if (min_wide <= max_narrow) {
        return -1;
    }
    const int32_t threshold = (max_narrow + min_wide) / 2;

    uint8_t mask = 0;
    int wide_count = 0;
    for (int i = 0; i < 5; ++i) {
        mask <<= 1;
        if (bars[i] > threshold) {
            mask |= 1;
            ++wide_count;
        }
    }
    if (wide_count != 2) {
        return -1;
    }

    for (int d = 0; d < 10; ++d) {
        if (kStd2of5DigitMasks[d] == mask) {
            return d;
        }
    }
    return -1;
}

bool is_std2of5_start(const int32_t *runs) {
    // Wide bar, narrow space, wide bar, narrow space, narrow bar
    return runs[0] > runs[1] && runs[2] > runs[3] && runs[0] > runs[4] && runs[2] > runs[4] &&
           runs[1] > 0 && runs[3] > 0 && runs[4] > 0;
}

bool is_std2of5_stop(const int32_t *runs) {
    // Wide bar, narrow space, narrow bar, narrow space, wide bar
    return runs[0] > runs[1] && runs[4] > runs[3] && runs[0] > runs[2] && runs[4] > runs[2] &&
           runs[1] > 0 && runs[2] > 0 && runs[3] > 0;
}

bool decode_direction(const std::vector<int32_t> &runs, bool starts_with_bar, int32_t row_y,
                      int32_t orientation_deg, DecodedSymbol &out_symbol) {
    const size_t first_bar = starts_with_bar ? 0 : 1;
    // Minimum: Start(5) + space(1) + 1 digit(9) + space(1) + Stop(5) = 21 runs
    if (runs.size() < first_bar + 21) {
        return false;
    }

    for (size_t start_idx = first_bar; start_idx + 21 <= runs.size(); start_idx += 2) {
        if (start_idx > first_bar && runs[start_idx - 1] < runs[start_idx + 1] * 3) {
            continue;
        }
        if (!is_std2of5_start(&runs[start_idx])) {
            continue;
        }

        std::string text;
        size_t pos = start_idx + 6;
        bool found_stop = false;

        while (pos + 5 <= runs.size()) {
            if (!text.empty() && is_std2of5_stop(&runs[pos]) &&
                (pos + 5 == runs.size() || runs[pos + 5] >= runs[pos + 1] * 3)) {
                found_stop = true;
                break;
            }
            if (pos + 9 > runs.size()) {
                break;
            }
            int d = match_std2of5_digit(&runs[pos]);
            if (d < 0) {
                break;
            }
            text.push_back(static_cast<char>('0' + d));
            pos += 10;
        }

        if (!found_stop || text.empty()) {
            continue;
        }

        out_symbol.format = BARCODE_FORMAT_CODE_2_OF_5_STANDARD;
        out_symbol.text = std::move(text);
        out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
        out_symbol.orientation_degrees = orientation_deg;
        out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
        out_symbol.decoder_id = "native_standard_2of5";
        return true;
    }

    return false;
}

} // namespace

bool Standard2of5Decoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
                                          int32_t row_y, DecodedSymbol &out_symbol) const {
    if (decode_direction(runs, starts_with_bar, row_y, 0, out_symbol)) {
        return true;
    }

    std::vector<int32_t> rev_runs(runs.rbegin(), runs.rend());
    bool rev_starts_with_bar = starts_with_bar;
    if ((runs.size() % 2) == 0) {
        rev_starts_with_bar = !starts_with_bar;
    }
    return decode_direction(rev_runs, rev_starts_with_bar, row_y, 180, out_symbol);
}

} // namespace barcode
