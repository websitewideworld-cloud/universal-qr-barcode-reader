#include "matrix_2of5_decoder.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

constexpr uint8_t kMatrix2of5Masks[10] = {0b00110, 0b10001, 0b01001, 0b11000, 0b00101,
                                          0b10100, 0b01100, 0b00011, 0b10010, 0b01010};

int match_matrix_digit(const int32_t *runs) {
    int32_t sorted[5];
    for (int i = 0; i < 5; ++i) {
        if (runs[i] <= 0) {
            return -1;
        }
        sorted[i] = runs[i];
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
        if (runs[i] > threshold) {
            mask |= 1;
            ++wide_count;
        }
    }
    if (wide_count != 2) {
        return -1;
    }
    for (int d = 0; d < 10; ++d) {
        if (kMatrix2of5Masks[d] == mask) {
            return d;
        }
    }
    return -1;
}

bool is_matrix_start_stop(const int32_t *runs) {
    // Wide bar, narrow space, narrow bar, narrow space, narrow bar
    const int32_t min_n = std::min(std::min(runs[1], runs[2]), std::min(runs[3], runs[4]));
    const int32_t max_n = std::max(std::max(runs[1], runs[2]), std::max(runs[3], runs[4]));
    if (min_n <= 0 || max_n > min_n * 2) {
        return false;
    }
    const int64_t r0 = runs[0];
    return r0 * 2 >= static_cast<int64_t>(max_n) * 3 && r0 <= static_cast<int64_t>(min_n) * 6;
}

bool decode_direction(const std::vector<int32_t> &runs, bool starts_with_bar, int32_t row_y,
                      int32_t orientation_deg, DecodedSymbol &out_symbol) {
    const size_t first_bar = starts_with_bar ? 0 : 1;
    // Start(5) + space(1) + 1 digit(5) + space(1) + Stop(5) = 17 runs
    if (runs.size() < first_bar + 17) {
        return false;
    }

    for (size_t start_idx = first_bar; start_idx + 17 <= runs.size(); start_idx += 2) {
        if (start_idx > first_bar && runs[start_idx - 1] < runs[start_idx] * 2) {
            continue;
        }
        if (!is_matrix_start_stop(&runs[start_idx])) {
            continue;
        }

        const int64_t start_bar = runs[start_idx];
        int32_t max_digit_wide = 0;
        std::string text;
        size_t pos = start_idx + 6;
        bool found_stop = false;

        while (pos + 5 <= runs.size()) {
            if (!text.empty() && is_matrix_start_stop(&runs[pos]) &&
                (pos + 5 == runs.size() || runs[pos + 5] >= runs[pos + 1] * 3)) {
                if (max_digit_wide > 0 &&
                    (start_bar > static_cast<int64_t>(max_digit_wide) * 2 ||
                     static_cast<int64_t>(runs[pos]) > static_cast<int64_t>(max_digit_wide) * 2)) {
                    break;
                }
                found_stop = true;
                break;
            }
            int d = match_matrix_digit(&runs[pos]);
            if (d < 0) {
                break;
            }
            const int32_t digit_max = *std::max_element(runs.data() + pos, runs.data() + pos + 5);
            if (digit_max > max_digit_wide) {
                max_digit_wide = digit_max;
            }
            text.push_back(static_cast<char>('0' + d));
            pos += 6;
        }

        if (!found_stop || text.empty()) {
            continue;
        }

        out_symbol.format = BARCODE_FORMAT_MATRIX_2_OF_5;
        out_symbol.text = std::move(text);
        out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
        out_symbol.orientation_degrees = orientation_deg;
        out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
        out_symbol.decoder_id = "native_matrix_2of5";
        return true;
    }
    return false;
}

} // namespace

bool Matrix2of5Decoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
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
