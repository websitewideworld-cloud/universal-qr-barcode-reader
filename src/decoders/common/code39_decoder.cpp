#include "code39_decoder.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

struct Code39Entry {
    char ch;
    uint16_t mask; // 9-bit wide/narrow mask: bit 8 = element 0 (bar), bit 0 = element 8 (bar)
};

// ISO/IEC 16388 Code 39 9-element patterns (3 wide = 1, 6 narrow = 0)
constexpr Code39Entry kCode39Table[] = {
    {'0', 0b000110100}, {'1', 0b100100001}, {'2', 0b001100001}, {'3', 0b101100000},
    {'4', 0b000110001}, {'5', 0b100110000}, {'6', 0b001110000}, {'7', 0b000100101},
    {'8', 0b100100100}, {'9', 0b001100100}, {'A', 0b100001001}, {'B', 0b001001001},
    {'C', 0b101001000}, {'D', 0b000011001}, {'E', 0b100011000}, {'F', 0b001011000},
    {'G', 0b000001101}, {'H', 0b100001100}, {'I', 0b001001100}, {'J', 0b000011100},
    {'K', 0b100000011}, {'L', 0b001000011}, {'M', 0b101000010}, {'N', 0b000010011},
    {'O', 0b100010010}, {'P', 0b001010010}, {'Q', 0b000000111}, {'R', 0b100000110},
    {'S', 0b001000110}, {'T', 0b000010110}, {'U', 0b110000001}, {'V', 0b011000001},
    {'W', 0b111000000}, {'X', 0b010010001}, {'Y', 0b110010000}, {'Z', 0b011010000},
    {'-', 0b010000101}, {'.', 0b110000100}, {' ', 0b011000100}, {'$', 0b010101000},
    {'/', 0b010100010}, {'+', 0b010001010}, {'%', 0b000101010}, {'*', 0b010010100}};

char match_code39_char(const int32_t *runs) {
    int32_t sorted[9];
    for (int i = 0; i < 9; ++i) {
        if (runs[i] <= 0) {
            return '\0';
        }
        sorted[i] = runs[i];
    }
    std::sort(sorted, sorted + 9);

    // 6 narrow elements, 3 wide elements
    const int32_t max_narrow = sorted[5];
    const int32_t min_wide = sorted[6];
    if (min_wide <= max_narrow) {
        return '\0';
    }
    const int32_t threshold = (max_narrow + min_wide) / 2;

    uint16_t mask = 0;
    int wide_count = 0;
    for (int i = 0; i < 9; ++i) {
        mask <<= 1;
        if (runs[i] > threshold) {
            mask |= 1;
            ++wide_count;
        }
    }
    if (wide_count != 3) {
        return '\0';
    }

    for (const auto &entry : kCode39Table) {
        if (entry.mask == mask) {
            return entry.ch;
        }
    }
    return '\0';
}

bool decode_direction(const std::vector<int32_t> &runs, bool starts_with_bar, int32_t row_y,
                      int32_t orientation_deg, DecodedSymbol &out_symbol) {
    const size_t first_bar = starts_with_bar ? 0 : 1;
    // Minimum: '*' (9) + interchar space (1) + 1 char (9) + interchar space (1) + '*' (9) = 29 runs
    if (runs.size() < first_bar + 29) {
        return false;
    }

    for (size_t start_idx = first_bar; start_idx + 29 <= runs.size(); start_idx += 2) {
        if (match_code39_char(&runs[start_idx]) != '*') {
            continue;
        }

        std::string text;
        size_t pos = start_idx + 10; // skip 9 elements of '*' + 1 inter-character space
        bool found_stop = false;

        while (pos + 9 <= runs.size()) {
            char ch = match_code39_char(&runs[pos]);
            if (ch == '\0') {
                break;
            }
            if (ch == '*') {
                found_stop = true;
                break;
            }
            text.push_back(ch);
            pos += 10; // 9 elements + 1 inter-character space
        }

        if (!found_stop || text.empty()) {
            continue;
        }

        out_symbol.format = BARCODE_FORMAT_CODE_39;
        out_symbol.text = std::move(text);
        out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
        out_symbol.orientation_degrees = orientation_deg;
        out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
        out_symbol.decoder_id = "native_code39";
        return true;
    }

    return false;
}

} // namespace

bool Code39Decoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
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
