#include "code11_decoder.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

struct Code11Entry {
    char ch;
    uint8_t mask; // 5-bit wide/narrow mask: bit 4 = element 0 (bar), bit 0 = element 4 (bar)
};

constexpr Code11Entry kCode11Table[12] = {
    {'0', 0b00001}, {'1', 0b10001}, {'2', 0b01001}, {'3', 0b11000}, {'4', 0b00101}, {'5', 0b10100},
    {'6', 0b01100}, {'7', 0b00011}, {'8', 0b10010}, {'9', 0b10000}, {'-', 0b00100}, {'*', 0b00110}};

char match_code11_char(const int32_t *runs) {
    int32_t min_r = runs[0];
    int32_t max_r = runs[0];
    for (int i = 0; i < 5; ++i) {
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
    for (int i = 0; i < 5; ++i) {
        mask <<= 1;
        if (runs[i] > threshold) {
            mask |= 1;
        }
    }
    for (const auto &entry : kCode11Table) {
        if (entry.mask == mask) {
            return entry.ch;
        }
    }
    return '\0';
}

int code11_val(char ch) { return (ch == '-') ? 10 : (ch - '0'); }

bool verify_code11_c_only(const std::string &chars) {
    if (chars.size() < 2) {
        return false;
    }
    const size_t data_len = chars.size() - 1;
    int sum = 0;
    int weight = 1;
    for (size_t i = data_len; i > 0; --i) {
        sum += code11_val(chars[i - 1]) * weight;
        if (++weight > 10) {
            weight = 1;
        }
    }
    return (sum % 11) == code11_val(chars.back());
}

bool verify_code11_c_and_k(const std::string &chars) {
    if (chars.size() < 3) {
        return false;
    }
    const size_t data_len = chars.size() - 2;
    int c_sum = 0;
    int weight = 1;
    for (size_t i = data_len; i > 0; --i) {
        c_sum += code11_val(chars[i - 1]) * weight;
        if (++weight > 10) {
            weight = 1;
        }
    }
    if ((c_sum % 11) != code11_val(chars[data_len])) {
        return false;
    }
    int k_sum = 0;
    weight = 1;
    for (size_t i = data_len + 1; i > 0; --i) {
        k_sum += code11_val(chars[i - 1]) * weight;
        if (++weight > 9) {
            weight = 1;
        }
    }
    return (k_sum % 11) == code11_val(chars.back());
}

bool decode_direction(const std::vector<int32_t> &runs, bool starts_with_bar, int32_t row_y,
                      int32_t orientation_deg, DecodedSymbol &out_symbol) {
    const size_t first_bar = starts_with_bar ? 0 : 1;
    // Start(5) + space(1) + 2 chars(11) + space(1) + Stop(5) = 23 runs
    if (runs.size() < first_bar + 23) {
        return false;
    }

    for (size_t start_idx = first_bar; start_idx + 23 <= runs.size(); start_idx += 2) {
        if (start_idx > first_bar && runs[start_idx - 1] < runs[start_idx] * 2) {
            continue;
        }
        if (match_code11_char(&runs[start_idx]) != '*') {
            continue;
        }

        std::string chars;
        size_t pos = start_idx + 6;
        bool found_stop = false;

        while (pos + 5 <= runs.size()) {
            char ch = match_code11_char(&runs[pos]);
            if (ch == '\0') {
                break;
            }
            if (ch == '*') {
                const int32_t *stop_ptr = runs.data() + pos;
                int32_t stop_min = *std::min_element(stop_ptr, stop_ptr + 5);
                if (pos + 5 == runs.size() || pos + 6 == runs.size() ||
                    runs[pos + 5] >= stop_min * 2) {
                    found_stop = true;
                    break;
                }
                break;
            }
            chars.push_back(ch);
            pos += 6;
        }

        if (!found_stop || chars.size() < 2) {
            continue;
        }

        std::string payload;
        if (chars.size() >= 13) {
            if (!verify_code11_c_and_k(chars)) {
                continue;
            }
            payload = chars.substr(0, chars.size() - 2);
        } else if (verify_code11_c_only(chars)) {
            payload = chars.substr(0, chars.size() - 1);
        } else if (verify_code11_c_and_k(chars)) {
            payload = chars.substr(0, chars.size() - 2);
        } else {
            continue;
        }

        out_symbol.format = BARCODE_FORMAT_CODE_11;
        out_symbol.text = std::move(payload);
        out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
        out_symbol.orientation_degrees = orientation_deg;
        out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
        out_symbol.decoder_id = "native_code11";
        return true;
    }

    return false;
}

} // namespace

bool Code11Decoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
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
