#include "itf_decoder.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

// 2-of-5 digit masks (bit 4 = element 0, bit 0 = element 4; 1 = wide, 0 = narrow)
constexpr uint8_t kItfDigitMasks[10] = {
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

int match_2of5_digit(const int32_t *elements) {
    int32_t sorted[5];
    for (int i = 0; i < 5; ++i) {
        if (elements[i] <= 0) {
            return -1;
        }
        sorted[i] = elements[i];
    }
    std::sort(sorted, sorted + 5);

    // 3 narrow, 2 wide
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
        if (elements[i] > threshold) {
            mask |= 1;
            ++wide_count;
        }
    }
    if (wide_count != 2) {
        return -1;
    }

    for (int d = 0; d < 10; ++d) {
        if (kItfDigitMasks[d] == mask) {
            return d;
        }
    }
    return -1;
}

bool is_itf_start(const int32_t *runs) {
    for (int i = 0; i < 4; ++i) {
        if (runs[i] <= 0) {
            return false;
        }
    }
    int32_t min_b = std::min(runs[0], runs[2]);
    int32_t max_b = std::max(runs[0], runs[2]);
    int32_t min_s = std::min(runs[1], runs[3]);
    int32_t max_s = std::max(runs[1], runs[3]);
    int32_t min_all = std::min(min_b, min_s);
    int32_t max_all = std::max(max_b, max_s);
    return max_b * 2 <= min_b * 3 + 2 && max_s * 2 <= min_s * 3 + 2 && max_all <= min_all * 2 + 2;
}

bool is_itf_stop(const int32_t *runs) {
    // Wide bar, narrow space, narrow bar
    if (runs[0] <= 0 || runs[1] <= 0 || runs[2] <= 0) {
        return false;
    }
    return runs[0] > runs[1] && runs[0] > runs[2] &&
           std::max(runs[1], runs[2]) <= std::min(runs[1], runs[2]) * 2 + 1;
}

bool decode_direction(const std::vector<int32_t> &runs, bool starts_with_bar, int32_t row_y,
                      int32_t orientation_deg, DecodedSymbol &out_symbol) {
    const size_t first_bar = starts_with_bar ? 0 : 1;
    // Minimum: Start(4) + 1 pair(10) + Stop(3) = 17 runs
    if (runs.size() < first_bar + 17) {
        return false;
    }

    for (size_t start_idx = first_bar; start_idx + 17 <= runs.size(); start_idx += 2) {
        if (start_idx > first_bar && runs[start_idx - 1] < runs[start_idx] * 3) {
            continue;
        }
        if (!is_itf_start(&runs[start_idx])) {
            continue;
        }

        const int32_t start_4x =
            runs[start_idx] + runs[start_idx + 1] + runs[start_idx + 2] + runs[start_idx + 3];
        std::string text;
        size_t pos = start_idx + 4;
        bool found_stop = false;

        while (pos + 3 <= runs.size()) {
            if (text.size() >= 2 && is_itf_stop(&runs[pos]) &&
                (pos + 3 == runs.size() || runs[pos + 3] * 16 >= start_4x * 15)) {
                found_stop = true;
                break;
            }
            if (pos + 10 > runs.size()) {
                break;
            }
            int32_t bars[5] = {runs[pos], runs[pos + 2], runs[pos + 4], runs[pos + 6],
                               runs[pos + 8]};
            int32_t spaces[5] = {runs[pos + 1], runs[pos + 3], runs[pos + 5], runs[pos + 7],
                                 runs[pos + 9]};
            int d1 = match_2of5_digit(bars);
            int d2 = match_2of5_digit(spaces);
            if (d1 < 0 || d2 < 0) {
                break;
            }
            text.push_back(static_cast<char>('0' + d1));
            text.push_back(static_cast<char>('0' + d2));
            pos += 10;
        }

        if (!found_stop || text.size() < 2) {
            continue;
        }

        out_symbol.format = BARCODE_FORMAT_ITF;
        out_symbol.text = std::move(text);
        out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
        out_symbol.orientation_degrees = orientation_deg;
        out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
        out_symbol.decoder_id = "native_itf";
        return true;
    }

    return false;
}

} // namespace

bool ItfDecoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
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
