#include "codabar_decoder.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

struct CodabarEntry {
    char ch;
    uint8_t mask; // 7-bit wide/narrow mask: bit 6 = element 0 (bar), bit 0 = element 6 (bar)
};

constexpr CodabarEntry kCodabarTable[20] = {
    {'0', 0b0000011}, {'1', 0b0000110}, {'2', 0b0001001}, {'3', 0b1100000}, {'4', 0b0010010},
    {'5', 0b1000010}, {'6', 0b0100001}, {'7', 0b0100100}, {'8', 0b0110000}, {'9', 0b1001000},
    {'-', 0b0001100}, {'$', 0b0011000}, {':', 0b1000101}, {'/', 0b1010001}, {'.', 0b1010100},
    {'+', 0b0010101}, {'A', 0b0011010}, {'B', 0b0101001}, {'C', 0b0001011}, {'D', 0b0001110}};

bool is_start_stop(char ch) { return ch == 'A' || ch == 'B' || ch == 'C' || ch == 'D'; }

char match_codabar_char(const int32_t *runs) {
    int32_t min_r = runs[0];
    int32_t max_r = runs[0];
    for (int i = 0; i < 7; ++i) {
        if (runs[i] <= 0) {
            return '\0';
        }
        min_r = std::min(min_r, runs[i]);
        max_r = std::max(max_r, runs[i]);
    }
    if (max_r <= min_r) {
        return '\0';
    }
    const int32_t threshold = (min_r + max_r) / 2;

    uint8_t mask = 0;
    for (int i = 0; i < 7; ++i) {
        mask <<= 1;
        if (runs[i] > threshold) {
            mask |= 1;
        }
    }

    for (const auto &entry : kCodabarTable) {
        if (entry.mask == mask) {
            return entry.ch;
        }
    }
    return '\0';
}

bool decode_direction(const std::vector<int32_t> &runs, bool starts_with_bar, int32_t row_y,
                      int32_t orientation_deg, DecodedSymbol &out_symbol) {
    const size_t first_bar = starts_with_bar ? 0 : 1;
    // Minimum: Start(7) + space(1) + 1 char(7) + space(1) + Stop(7) = 23 runs
    if (runs.size() < first_bar + 23) {
        return false;
    }

    for (size_t start_idx = first_bar; start_idx + 23 <= runs.size(); start_idx += 2) {
        if (start_idx > first_bar && runs[start_idx - 1] < runs[start_idx] * 2) {
            continue;
        }
        char start_ch = match_codabar_char(&runs[start_idx]);
        if (!is_start_stop(start_ch)) {
            continue;
        }

        std::string text;
        size_t pos = start_idx + 8;
        bool found_stop = false;

        while (pos + 7 <= runs.size()) {
            char ch = match_codabar_char(&runs[pos]);
            if (ch == '\0') {
                break;
            }
            if (is_start_stop(ch)) {
                const int32_t *stop_ptr = runs.data() + pos;
                int32_t stop_min = *std::min_element(stop_ptr, stop_ptr + 7);
                if (pos + 7 == runs.size() || pos + 8 == runs.size() ||
                    runs[pos + 7] >= stop_min * 2) {
                    found_stop = true;
                    break;
                }
                break;
            }
            text.push_back(ch);
            pos += 8;
        }

        if (!found_stop || text.empty()) {
            continue;
        }

        out_symbol.format = BARCODE_FORMAT_CODABAR;
        out_symbol.text = std::move(text);
        out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
        out_symbol.orientation_degrees = orientation_deg;
        out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
        out_symbol.decoder_id = "native_codabar";
        return true;
    }

    return false;
}

} // namespace

bool CodabarDecoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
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
