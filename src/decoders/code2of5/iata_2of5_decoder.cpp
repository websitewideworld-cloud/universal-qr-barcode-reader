#include "iata_2of5_decoder.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

constexpr uint8_t k2of5DigitMasks[10] = {0b00110, 0b10001, 0b01001, 0b11000, 0b00101,
                                         0b10100, 0b01100, 0b00011, 0b10010, 0b01010};

int match_2of5_bars(const int32_t *runs) {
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
    for (int i = 0; i < 4; ++i) {
        if (runs[i * 2 + 1] <= 0 || runs[i * 2 + 1] > threshold) {
            return -1;
        }
    }
    for (int d = 0; d < 10; ++d) {
        if (k2of5DigitMasks[d] == mask) {
            return d;
        }
    }
    return -1;
}

bool is_iata_start(const int32_t *runs) {
    // Narrow bar, narrow space, narrow bar
    int32_t min_r = std::min({runs[0], runs[1], runs[2]});
    int32_t max_r = std::max({runs[0], runs[1], runs[2]});
    return min_r > 0 && max_r * 2 <= min_r * 3;
}

bool is_iata_stop(const int32_t *runs) {
    // Wide bar, narrow space, narrow bar
    return runs[0] > runs[1] && runs[0] > runs[2] && runs[1] > 0 && runs[2] > 0 &&
           std::max(runs[1], runs[2]) * 2 <= std::min(runs[1], runs[2]) * 3;
}

bool decode_direction(const std::vector<int32_t> &runs, bool starts_with_bar, int32_t row_y,
                      int32_t orientation_deg, DecodedSymbol &out_symbol) {
    const size_t first_bar = starts_with_bar ? 0 : 1;
    // Start(3) + space(1) + 1 digit(9) + space(1) + Stop(3) = 17 runs
    if (runs.size() < first_bar + 17) {
        return false;
    }

    for (size_t start_idx = first_bar; start_idx + 17 <= runs.size(); start_idx += 2) {
        if (start_idx > first_bar && runs[start_idx - 1] < runs[start_idx] * 3) {
            continue;
        }
        if (!is_iata_start(&runs[start_idx])) {
            continue;
        }

        std::string text;
        size_t pos = start_idx + 4;
        bool found_stop = false;

        while (pos + 3 <= runs.size()) {
            if (!text.empty() && is_iata_stop(&runs[pos]) &&
                (pos + 3 == runs.size() || runs[pos + 3] >= runs[pos + 1] * 3)) {
                found_stop = true;
                break;
            }
            if (pos + 9 > runs.size()) {
                break;
            }
            int d = match_2of5_bars(&runs[pos]);
            if (d < 0) {
                break;
            }
            text.push_back(static_cast<char>('0' + d));
            pos += 10;
        }

        if (!found_stop || text.empty()) {
            continue;
        }

        out_symbol.format = BARCODE_FORMAT_CODE_2_OF_5_IATA;
        out_symbol.text = std::move(text);
        out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
        out_symbol.orientation_degrees = orientation_deg;
        out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
        out_symbol.decoder_id = "native_iata_2of5";
        return true;
    }

    return false;
}

} // namespace

bool Iata2of5Decoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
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
