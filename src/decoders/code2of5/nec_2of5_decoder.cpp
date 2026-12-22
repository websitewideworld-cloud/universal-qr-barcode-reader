#include "nec_2of5_decoder.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

constexpr uint8_t kNec2of5Masks[10] = {0b11000, 0b00011, 0b00101, 0b00110, 0b01001,
                                       0b01010, 0b01100, 0b10001, 0b10010, 0b10100};

int match_nec_digit(const int32_t *runs) {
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
        if (kNec2of5Masks[d] == mask) {
            return d;
        }
    }
    return -1;
}

enum class NecVariant {
    None,
    NecStd, // Start: 3,1,1  Stop: 1,1,3
    Coop    // Start: 3,1,3  Stop: 1,3,3
};

NecVariant detect_nec_start(const int32_t *runs) {
    if (runs[0] <= 0 || runs[1] <= 0 || runs[2] <= 0) {
        return NecVariant::None;
    }
    // Wide bar, narrow space, narrow bar (NEC standard)
    if (runs[0] > runs[1] && runs[0] > runs[2] &&
        std::max(runs[1], runs[2]) * 2 <= std::min(runs[1], runs[2]) * 3) {
        return NecVariant::NecStd;
    }
    // Wide bar, narrow space, wide bar (COOP 2 of 5)
    if (runs[0] > runs[1] && runs[2] > runs[1] &&
        std::max(runs[0], runs[2]) * 2 <= std::min(runs[0], runs[2]) * 3) {
        return NecVariant::Coop;
    }
    return NecVariant::None;
}

bool is_nec_stop(const int32_t *runs, NecVariant variant, int32_t &out_narrow) {
    if (runs[0] <= 0 || runs[1] <= 0 || runs[2] <= 0) {
        return false;
    }
    if (variant == NecVariant::NecStd) {
        // Narrow bar, narrow space, wide bar
        out_narrow = std::min(runs[0], runs[1]);
        return runs[2] > runs[0] && runs[2] > runs[1] &&
               std::max(runs[0], runs[1]) * 2 <= std::min(runs[0], runs[1]) * 3;
    }
    if (variant == NecVariant::Coop) {
        // Narrow bar, wide space, wide bar
        out_narrow = runs[0];
        return runs[1] > runs[0] && runs[2] > runs[0] &&
               std::max(runs[1], runs[2]) * 2 <= std::min(runs[1], runs[2]) * 3;
    }
    return false;
}

bool decode_direction(const std::vector<int32_t> &runs, bool starts_with_bar, int32_t row_y,
                      int32_t orientation_deg, DecodedSymbol &out_symbol) {
    const size_t first_bar = starts_with_bar ? 0 : 1;
    // Start(3) + space(1) + 1 digit(5) + space(1) + Stop(3) = 13 runs (+ quiet zone)
    if (first_bar == 0 || runs.size() < first_bar + 14) {
        return false;
    }

    for (size_t start_idx = first_bar; start_idx + 13 <= runs.size(); start_idx += 2) {
        if (runs[start_idx - 1] < runs[start_idx + 1] * 3) {
            continue;
        }
        const NecVariant variant = detect_nec_start(&runs[start_idx]);
        if (variant == NecVariant::None) {
            continue;
        }

        std::string text;
        size_t pos = start_idx + 4;
        bool found_stop = false;
        const int32_t unit = (variant == NecVariant::NecStd)
                                 ? std::min(runs[start_idx + 1], runs[start_idx + 2])
                                 : runs[start_idx + 1];

        while (pos + 3 <= runs.size()) {
            if (runs[pos - 1] > unit * 2) {
                break;
            }
            int32_t stop_narrow = 0;
            if (!text.empty() && is_nec_stop(&runs[pos], variant, stop_narrow) &&
                (pos + 3 == runs.size() || runs[pos + 3] >= stop_narrow * 3)) {
                found_stop = true;
                break;
            }
            if (pos + 5 > runs.size()) {
                break;
            }
            int d = match_nec_digit(&runs[pos]);
            if (d < 0) {
                break;
            }
            text.push_back(static_cast<char>('0' + d));
            pos += 6;
        }

        if (!found_stop || text.empty()) {
            continue;
        }

        out_symbol.format = BARCODE_FORMAT_NEC_2_OF_5;
        out_symbol.text = std::move(text);
        out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
        out_symbol.orientation_degrees = orientation_deg;
        out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
        out_symbol.decoder_id = "native_nec_2of5";
        return true;
    }
    return false;
}

} // namespace

bool Nec2of5Decoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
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
