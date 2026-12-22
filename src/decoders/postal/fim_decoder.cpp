#include "fim_decoder.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

// USPS FIM 9-bit (legacy unit) and 17-bit (standard 1/32" module) patterns
struct FimEntry {
    char code;
    uint16_t mask9;
    uint32_t mask17;
};

constexpr FimEntry kFimTable[5] = {{'A', 0b110010011, 0b10100000100000101u},
                                   {'B', 0b101101101, 0b10001010100010101u},
                                   {'C', 0b110101011, 0b10100010001000101u},
                                   {'D', 0b111010111, 0b10101000100010101u},
                                   {'E', 0b101000101, 0u}};

bool decode_direction(const std::vector<int32_t> &runs, bool starts_with_bar, int32_t row_y,
                      int32_t orientation_deg, DecodedSymbol &out_symbol) {
    const size_t first_bar = starts_with_bar ? 0 : 1;
    // FIM has 5 to 7 bars -> 9 to 13 runs starting and ending with bars (optional trailing space).
    const size_t rem = runs.size() > first_bar ? (runs.size() - first_bar) : 0;
    const bool has_trailing_space = (rem % 2) == 0;
    const size_t elem_count = has_trailing_space ? (rem - 1) : rem;
    if (elem_count < 5 || elem_count > 13 || (elem_count % 2) != 1) {
        return false;
    }

    const size_t end_pos = first_bar + elem_count;
    int32_t unit = *std::min_element(runs.begin() + static_cast<ptrdiff_t>(first_bar),
                                     runs.begin() + static_cast<ptrdiff_t>(end_pos));
    if (unit <= 0) {
        return false;
    }
    if (has_trailing_space && runs.back() < unit) {
        return false;
    }

    uint32_t mask = 0;
    int bit_count = 0;
    for (size_t i = first_bar; i < end_pos; ++i) {
        int count = (runs[i] + unit / 2) / unit;
        if (count <= 0 || count > 6) {
            return false;
        }
        int bit = ((i - first_bar) % 2 == 0) ? 1 : 0;
        for (int k = 0; k < count; ++k) {
            mask = (mask << 1) | static_cast<uint32_t>(bit);
            ++bit_count;
        }
    }
    if (bit_count != 9 && bit_count != 17) {
        return false;
    }

    for (const auto &entry : kFimTable) {
        if ((bit_count == 9 && entry.mask9 == mask) || (bit_count == 17 && entry.mask17 == mask)) {
            out_symbol.format = BARCODE_FORMAT_FIM;
            out_symbol.text = std::string(1, entry.code);
            out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
            out_symbol.orientation_degrees = orientation_deg;
            out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
            out_symbol.decoder_id = "native_fim";
            return true;
        }
    }
    return false;
}

} // namespace

bool FimDecoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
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
