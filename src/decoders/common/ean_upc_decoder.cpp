#include "ean_upc_decoder.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

// L-patterns (odd parity, 4 elements: space, bar, space, bar on left; sum = 7)
constexpr uint8_t kLPatterns[10][4] = {{3, 2, 1, 1}, {2, 2, 2, 1}, {2, 1, 2, 2}, {1, 4, 1, 1},
                                       {1, 1, 3, 2}, {1, 2, 3, 1}, {1, 1, 1, 4}, {1, 3, 1, 2},
                                       {1, 2, 1, 3}, {3, 1, 1, 2}};

// G-patterns (even parity, reverse of L-patterns)
constexpr uint8_t kGPatterns[10][4] = {{1, 1, 2, 3}, {1, 2, 2, 2}, {2, 2, 1, 2}, {1, 1, 4, 1},
                                       {2, 3, 1, 1}, {1, 3, 2, 1}, {4, 1, 1, 1}, {2, 1, 3, 1},
                                       {3, 1, 2, 1}, {2, 1, 1, 3}};

// EAN-13 first-digit parity table (0 = L, 1 = G)
constexpr uint8_t kEan13FirstDigit[10] = {0b000000, 0b001011, 0b001101, 0b001110, 0b010011,
                                          0b011001, 0b011100, 0b010101, 0b010110, 0b011010};

// UPC-E parity patterns for check digit 0..9 (ns=0; ns=1 is bitwise complement)
constexpr uint8_t kUpcEParity[10] = {0b111000, 0b110100, 0b110010, 0b110001, 0b101100,
                                     0b100110, 0b100011, 0b101010, 0b101001, 0b100101};

int match_4_elements_score(const int32_t *runs, const uint8_t table[10][4], int32_t &out_score) {
    int32_t total = runs[0] + runs[1] + runs[2] + runs[3];
    if (runs[0] <= 0 || runs[1] <= 0 || runs[2] <= 0 || runs[3] <= 0 || total < 4) {
        return -1;
    }
    const int32_t e01 = runs[0] + runs[1];
    const int32_t e12 = runs[1] + runs[2];
    const int32_t e23 = runs[2] + runs[3];
    int best = -1;
    int32_t best_score = 10000000;
    const int32_t max_raw_err = total * 7 * 40 / 100;
    const int32_t max_edge_err = total * 7 * 28 / 100;
    for (int d = 0; d < 10; ++d) {
        int32_t raw_err = 0;
        for (int i = 0; i < 4; ++i) {
            int32_t expected = static_cast<int32_t>(table[d][i]) * total;
            int32_t actual = runs[i] * 7;
            raw_err += std::abs(actual - expected);
        }
        int32_t edge_err =
            std::abs(e01 * 7 - static_cast<int32_t>(table[d][0] + table[d][1]) * total) +
            std::abs(e12 * 7 - static_cast<int32_t>(table[d][1] + table[d][2]) * total) +
            std::abs(e23 * 7 - static_cast<int32_t>(table[d][2] + table[d][3]) * total);
        if (edge_err <= max_edge_err && raw_err <= max_raw_err) {
            int32_t score = edge_err * 3 + raw_err;
            if (score < best_score) {
                best_score = score;
                best = d;
            }
        }
    }
    out_score = best_score;
    return best;
}

int match_4_elements(const int32_t *runs, const uint8_t table[10][4]) {
    int32_t dummy_score = 0;
    return match_4_elements_score(runs, table, dummy_score);
}

int match_lg_element(const int32_t *runs, bool &is_g) {
    int32_t score_l = 10000000;
    int32_t score_g = 10000000;
    int l = match_4_elements_score(runs, kLPatterns, score_l);
    int g = match_4_elements_score(runs, kGPatterns, score_g);
    if (l < 0 && g < 0) {
        return -1;
    }
    if (g >= 0 && (l < 0 || score_g < score_l)) {
        is_g = true;
        return g;
    }
    is_g = false;
    return l;
}

bool match_guard3(const int32_t *runs) {
    if (runs[0] <= 0 || runs[1] <= 0 || runs[2] <= 0) {
        return false;
    }
    const int32_t total = runs[0] + runs[1] + runs[2];
    const int32_t p0 = runs[0] + runs[1];
    const int32_t p1 = runs[1] + runs[2];
    const int32_t max_r = std::max({runs[0], runs[1], runs[2]});
    const int32_t min_r = std::min({runs[0], runs[1], runs[2]});
    return max_r <= min_r * 3 && std::abs(p0 * 3 - total * 2) * 100 <= total * 2 * 35 &&
           std::abs(p1 * 3 - total * 2) * 100 <= total * 2 * 35;
}

bool match_center5(const int32_t *runs) {
    int32_t total = 0;
    int32_t min_r = runs[0];
    int32_t max_r = runs[0];
    for (int i = 0; i < 5; ++i) {
        if (runs[i] <= 0) {
            return false;
        }
        total += runs[i];
        min_r = std::min(min_r, runs[i]);
        max_r = std::max(max_r, runs[i]);
    }
    if (max_r > min_r * 3) {
        return false;
    }
    for (int i = 0; i < 4; ++i) {
        const int32_t pair = runs[i] + runs[i + 1];
        if (std::abs(pair * 5 - total * 2) * 100 > total * 2 * 35) {
            return false;
        }
    }
    return true;
}

bool verify_upcean_checksum(const std::string &digits) {
    int sum = 0;
    const size_t n = digits.size();
    for (size_t i = 0; i + 1 < n; ++i) {
        int d = digits[i] - '0';
        size_t pos_from_right = n - 1 - i;
        sum += (pos_from_right % 2 == 1) ? (d * 3) : d;
    }
    int check = (10 - (sum % 10)) % 10;
    return check == (digits.back() - '0');
}

bool decode_ean13_or_upca(const std::vector<int32_t> &runs, size_t start_idx,
                          barcode_format_t target, int32_t row_y, int32_t orientation_deg,
                          DecodedSymbol &out_symbol) {
    // 3(start) + 24(left 6) + 5(center) + 24(right 6) + 3(end) = 59 runs
    if (start_idx + 59 > runs.size()) {
        return false;
    }
    if (!match_guard3(&runs[start_idx]) || !match_center5(&runs[start_idx + 27]) ||
        !match_guard3(&runs[start_idx + 56])) {
        return false;
    }
    const int32_t start_tot = runs[start_idx] + runs[start_idx + 1] + runs[start_idx + 2];
    const int32_t end_tot = runs[start_idx + 56] + runs[start_idx + 57] + runs[start_idx + 58];
    if (end_tot * 2 < start_tot || end_tot > start_tot * 2) {
        return false;
    }
    if (start_idx + 59 < runs.size() && runs[start_idx + 59] * 3 < start_tot * 4 + start_tot / 2) {
        return false;
    }

    std::string digits;
    uint8_t parity_mask = 0;
    for (int i = 0; i < 6; ++i) {
        const int32_t *el = &runs[start_idx + 3 + i * 4];
        bool is_g = false;
        int d = match_lg_element(el, is_g);
        if (d < 0) {
            return false;
        }
        parity_mask <<= 1;
        digits.push_back(static_cast<char>('0' + d));
        if (is_g) {
            parity_mask |= 1;
        }
    }

    int first_digit = -1;
    for (int d = 0; d < 10; ++d) {
        if (kEan13FirstDigit[d] == parity_mask) {
            first_digit = d;
            break;
        }
    }
    if (first_digit < 0) {
        return false;
    }

    for (int i = 0; i < 6; ++i) {
        const int32_t *el = &runs[start_idx + 32 + i * 4];
        int r = match_4_elements(el, kLPatterns);
        if (r < 0) {
            return false;
        }
        digits.push_back(static_cast<char>('0' + r));
    }

    std::string full = std::string(1, static_cast<char>('0' + first_digit)) + digits;
    if (!verify_upcean_checksum(full)) {
        return false;
    }

    if (target == BARCODE_FORMAT_UPC_A) {
        if (first_digit != 0) {
            return false;
        }
        out_symbol.format = BARCODE_FORMAT_UPC_A;
        out_symbol.text = full.substr(1);
    } else if (target == BARCODE_FORMAT_EAN_13) {
        if (first_digit == 0) {
            return false;
        }
        out_symbol.format = BARCODE_FORMAT_EAN_13;
        out_symbol.text = std::move(full);
    } else {
        return false;
    }

    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = orientation_deg;
    out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
    out_symbol.decoder_id = "native_ean_upc";
    return true;
}

bool decode_ean8(const std::vector<int32_t> &runs, size_t start_idx, int32_t row_y,
                 int32_t orientation_deg, DecodedSymbol &out_symbol) {
    // 3(start) + 16(left 4) + 5(center) + 16(right 4) + 3(end) = 43 runs
    if (start_idx + 43 > runs.size()) {
        return false;
    }
    if (!match_guard3(&runs[start_idx]) || !match_center5(&runs[start_idx + 19]) ||
        !match_guard3(&runs[start_idx + 40])) {
        return false;
    }
    const int32_t start_tot = runs[start_idx] + runs[start_idx + 1] + runs[start_idx + 2];
    const int32_t end_tot = runs[start_idx + 40] + runs[start_idx + 41] + runs[start_idx + 42];
    if (end_tot * 2 < start_tot || end_tot > start_tot * 2) {
        return false;
    }
    if (start_idx + 43 < runs.size() && runs[start_idx + 43] * 3 < start_tot * 4 + start_tot / 2) {
        return false;
    }

    std::string digits;
    for (int i = 0; i < 4; ++i) {
        int d = match_4_elements(&runs[start_idx + 3 + i * 4], kLPatterns);
        if (d < 0) {
            return false;
        }
        digits.push_back(static_cast<char>('0' + d));
    }
    for (int i = 0; i < 4; ++i) {
        int d = match_4_elements(&runs[start_idx + 24 + i * 4], kLPatterns);
        if (d < 0) {
            return false;
        }
        digits.push_back(static_cast<char>('0' + d));
    }

    if (!verify_upcean_checksum(digits)) {
        return false;
    }

    out_symbol.format = BARCODE_FORMAT_EAN_8;
    out_symbol.text = std::move(digits);
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = orientation_deg;
    out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
    out_symbol.decoder_id = "native_ean_upc";
    return true;
}

bool decode_upce(const std::vector<int32_t> &runs, size_t start_idx, int32_t row_y,
                 int32_t orientation_deg, DecodedSymbol &out_symbol) {
    // 3(start) + 24(6 digits) + 6(end guard: 1,1,1,1,1,1) = 33 runs
    if (start_idx + 33 > runs.size()) {
        return false;
    }
    if (!match_guard3(&runs[start_idx]) || !match_guard3(&runs[start_idx + 27]) ||
        !match_guard3(&runs[start_idx + 30])) {
        return false;
    }
    const int32_t start_tot = runs[start_idx] + runs[start_idx + 1] + runs[start_idx + 2];
    const int32_t end_h1 = runs[start_idx + 27] + runs[start_idx + 28] + runs[start_idx + 29];
    const int32_t end_h2 = runs[start_idx + 30] + runs[start_idx + 31] + runs[start_idx + 32];
    if (end_h1 * 2 < start_tot || end_h1 > start_tot * 2 || end_h2 * 2 < start_tot ||
        end_h2 > start_tot * 2) {
        return false;
    }
    if (start_idx + 33 < runs.size() && runs[start_idx + 33] * 3 < start_tot * 4 + start_tot / 2) {
        return false;
    }

    std::string digits;
    uint8_t parity_mask = 0;
    for (int i = 0; i < 6; ++i) {
        const int32_t *el = &runs[start_idx + 3 + i * 4];
        bool is_g = false;
        int d = match_lg_element(el, is_g);
        if (d < 0) {
            return false;
        }
        parity_mask <<= 1;
        digits.push_back(static_cast<char>('0' + d));
        if (is_g) {
            parity_mask |= 1;
        }
    }

    int ns = -1;
    int check_digit = -1;
    for (int d = 0; d < 10; ++d) {
        if (kUpcEParity[d] == parity_mask) {
            ns = 0;
            check_digit = d;
            break;
        }
        if ((kUpcEParity[d] ^ 0b111111) == parity_mask) {
            ns = 1;
            check_digit = d;
            break;
        }
    }
    if (ns < 0) {
        return false;
    }

    std::string full = std::string(1, static_cast<char>('0' + ns)) + digits +
                       std::string(1, static_cast<char>('0' + check_digit));
    out_symbol.format = BARCODE_FORMAT_UPC_E;
    out_symbol.text = std::move(full);
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = orientation_deg;
    out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
    out_symbol.decoder_id = "native_ean_upc";
    return true;
}

bool decode_direction(const std::vector<int32_t> &runs, bool starts_with_bar,
                      barcode_format_t target, int32_t row_y, int32_t orientation_deg,
                      DecodedSymbol &out_symbol) {
    const size_t first_bar = starts_with_bar ? 0 : 1;
    for (size_t start_idx = first_bar; start_idx + 33 <= runs.size(); start_idx += 2) {
        const int32_t guard_tot = runs[start_idx] + runs[start_idx + 1] + runs[start_idx + 2];
        if (start_idx > first_bar && runs[start_idx - 1] * 3 < guard_tot * 4 + guard_tot / 2) {
            continue;
        }
        if (target == BARCODE_FORMAT_EAN_13 || target == BARCODE_FORMAT_UPC_A) {
            if (decode_ean13_or_upca(runs, start_idx, target, row_y, orientation_deg, out_symbol)) {
                return true;
            }
        } else if (target == BARCODE_FORMAT_EAN_8) {
            if (decode_ean8(runs, start_idx, row_y, orientation_deg, out_symbol)) {
                return true;
            }
        } else if (target == BARCODE_FORMAT_UPC_E) {
            if (decode_upce(runs, start_idx, row_y, orientation_deg, out_symbol)) {
                return true;
            }
        }
    }
    return false;
}

} // namespace

bool EanUpcDecoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
                                    int32_t row_y, DecodedSymbol &out_symbol) const {
    if (decode_direction(runs, starts_with_bar, target_format_, row_y, 0, out_symbol)) {
        return true;
    }

    std::vector<int32_t> rev_runs(runs.rbegin(), runs.rend());
    bool rev_starts_with_bar = starts_with_bar;
    if ((runs.size() % 2) == 0) {
        rev_starts_with_bar = !starts_with_bar;
    }
    return decode_direction(rev_runs, rev_starts_with_bar, target_format_, row_y, 180, out_symbol);
}

} // namespace barcode
