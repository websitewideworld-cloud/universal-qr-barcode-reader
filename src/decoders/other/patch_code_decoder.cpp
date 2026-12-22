#include "patch_code_decoder.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

struct PatchEntry {
    const char *name;
    uint8_t mask; // 4 inner bars (1=wide, 0=narrow)
};

constexpr PatchEntry kPatchTable6[6] = {{"1", 0b1100}, {"2", 0b1001}, {"3", 0b1010},
                                        {"4", 0b0110}, {"6", 0b0011}, {"T", 0b0101}};

// Kodak CAT No. 845 9380 4-bar mapping (1=wide, 0=narrow)
constexpr PatchEntry kPatchTable4[6] = {{"1", 0b0011}, {"2", 0b1001}, {"3", 0b0101},
                                        {"4", 0b0110}, {"6", 0b1100}, {"T", 0b1010}};

} // namespace

bool PatchCodeDecoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
                                       int32_t row_y, DecodedSymbol &out_symbol) const {
    const size_t first_bar = starts_with_bar ? 0 : 1;
    if (first_bar == 0) {
        return false;
    }

    // Mode A: 6 bars + 5 spaces = 11 runs (+ trailing quiet zone = 12 runs)
    if (runs.size() == first_bar + 12) {
        int32_t min_b = runs[first_bar];
        int32_t max_b = runs[first_bar];
        for (int i = 0; i < 6; ++i) {
            int32_t b = runs[first_bar + i * 2];
            if (b <= 0) {
                return false;
            }
            min_b = std::min(min_b, b);
            max_b = std::max(max_b, b);
        }
        if (max_b <= min_b) {
            return false;
        }
        const int32_t threshold = (min_b + max_b) / 2;
        if (runs[first_bar] > threshold || runs[first_bar + 10] > threshold) {
            return false;
        }

        uint8_t mask = 0;
        for (int i = 1; i <= 4; ++i) {
            mask <<= 1;
            if (runs[first_bar + i * 2] > threshold) {
                mask |= 1;
            }
        }

        for (const auto &entry : kPatchTable6) {
            if (entry.mask == mask) {
                out_symbol.format = BARCODE_FORMAT_PATCH_CODE;
                out_symbol.text = entry.name;
                out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
                out_symbol.orientation_degrees = 0;
                out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
                out_symbol.decoder_id = "native_patch_code";
                return true;
            }
        }
        return false;
    }

    // Mode B: Kodak CAT No. 845 9380 4 bars + 3 spaces = 7 runs (+ trailing quiet zone = 8 runs)
    if (runs.size() == first_bar + 8) {
        int32_t min_b = runs[first_bar];
        int32_t max_b = runs[first_bar];
        for (int i = 0; i < 4; ++i) {
            int32_t b = runs[first_bar + i * 2];
            if (b <= 0) {
                return false;
            }
            min_b = std::min(min_b, b);
            max_b = std::max(max_b, b);
        }
        int32_t min_s = runs[first_bar + 1];
        int32_t max_s = runs[first_bar + 1];
        for (int i = 0; i < 3; ++i) {
            int32_t s = runs[first_bar + i * 2 + 1];
            if (s <= 0) {
                return false;
            }
            min_s = std::min(min_s, s);
            max_s = std::max(max_s, s);
        }
        if (max_b < min_b * 2 || max_s * 2 > min_s * 3) {
            return false;
        }
        if (runs[0] < min_b * 3 || runs[first_bar + 7] < min_b * 3) {
            return false;
        }
        const int32_t threshold = (min_b + max_b) / 2;
        uint8_t mask = 0;
        for (int i = 0; i < 4; ++i) {
            mask <<= 1;
            if (runs[first_bar + i * 2] > threshold) {
                mask |= 1;
            }
        }
        for (const auto &entry : kPatchTable4) {
            if (entry.mask == mask) {
                out_symbol.format = BARCODE_FORMAT_PATCH_CODE;
                out_symbol.text = entry.name;
                out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
                out_symbol.orientation_degrees = 0;
                out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
                out_symbol.decoder_id = "native_patch_code";
                return true;
            }
        }
    }
    return false;
}

} // namespace barcode
