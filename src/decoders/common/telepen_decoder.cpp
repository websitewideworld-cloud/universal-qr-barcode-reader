#include "telepen_decoder.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

bool check_even_parity(uint8_t byte_val) {
    int ones = 0;
    for (int i = 0; i < 8; ++i) {
        if ((byte_val >> i) & 1) {
            ++ones;
        }
    }
    return (ones % 2) == 0;
}

bool decode_telepen_bits(const std::vector<int32_t> &runs, size_t start_idx, int32_t unit,
                         std::string &out_text) {
    const int32_t threshold = unit * 2;
    std::vector<uint8_t> bytes;
    uint8_t cur_byte = 0;
    int bit_pos = 0;
    bool in_zero_pair = false;

    for (size_t i = start_idx; i + 1 < runs.size(); i += 2) {
        bool wide_bar = runs[i] > threshold;
        bool wide_space = runs[i + 1] > threshold;

        if (bit_pos == 7 && !wide_bar && wide_space && !in_zero_pair && cur_byte == 0x7Au &&
            runs[i + 1] >= unit * 5) {
            cur_byte |= 0x80u;
            bit_pos = 8;
        } else if (!wide_bar && !wide_space) {
            cur_byte |= static_cast<uint8_t>(1u << bit_pos++);
        } else if (wide_bar && !wide_space) {
            if (in_zero_pair) {
                return false;
            }
            bit_pos += 2;
        } else if (wide_bar && wide_space) {
            if (in_zero_pair) {
                return false;
            }
            bit_pos++;
            cur_byte |= static_cast<uint8_t>(1u << bit_pos++);
            bit_pos++;
        } else {
            if (!in_zero_pair) {
                bit_pos++;
                cur_byte |= static_cast<uint8_t>(1u << bit_pos++);
                in_zero_pair = true;
            } else {
                cur_byte |= static_cast<uint8_t>(1u << bit_pos++);
                bit_pos++;
                in_zero_pair = false;
            }
        }

        if (bit_pos >= 8) {
            if (!check_even_parity(cur_byte)) {
                return false;
            }
            uint8_t ch = cur_byte & 0x7Fu;
            bytes.push_back(ch);
            if (bytes.size() == 1 && ch != '_') {
                return false;
            }
            if (bytes.size() >= 3 && ch == 'z') {
                if (bytes.size() >= 4) {
                    int sum = 0;
                    for (size_t k = 1; k + 2 < bytes.size(); ++k) {
                        sum += bytes[k];
                    }
                    uint8_t expected_chk = static_cast<uint8_t>((127 - (sum % 127)) % 127);
                    if (bytes[bytes.size() - 2] == expected_chk) {
                        out_text.assign(bytes.begin() + 1, bytes.end() - 2);
                        return !out_text.empty();
                    }
                }
                out_text.assign(bytes.begin() + 1, bytes.end() - 1);
                return !out_text.empty();
            }
            cur_byte = 0;
            bit_pos -= 8;
        }
    }
    return false;
}

bool decode_direction(const std::vector<int32_t> &runs, bool starts_with_bar, int32_t row_y,
                      int32_t orientation_deg, DecodedSymbol &out_symbol) {
    const size_t first_bar = starts_with_bar ? 0 : 1;
    if (runs.size() < first_bar + 24) {
        return false;
    }

    for (size_t start_idx = first_bar; start_idx + 24 <= runs.size(); start_idx += 2) {
        if (start_idx > first_bar && runs[start_idx - 1] < runs[start_idx] * 3) {
            continue;
        }
        int32_t unit = runs[start_idx];
        if (unit <= 0) {
            continue;
        }
        std::string text;
        if (decode_telepen_bits(runs, start_idx, unit, text)) {
            out_symbol.format = BARCODE_FORMAT_TELEPEN;
            out_symbol.text = std::move(text);
            out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
            out_symbol.orientation_degrees = orientation_deg;
            out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
            out_symbol.decoder_id = "native_telepen";
            return true;
        }
    }
    return false;
}

} // namespace

bool TelepenDecoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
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
