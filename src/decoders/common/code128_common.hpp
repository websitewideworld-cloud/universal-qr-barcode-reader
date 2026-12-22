#ifndef BARCODE_INTERNAL_CODE128_COMMON_HPP
#define BARCODE_INTERNAL_CODE128_COMMON_HPP

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <vector>

namespace barcode {

// ISO/IEC 15417 Code 128 character patterns (0..105) plus BS EN 12323 Code 16K pattern 106.
inline constexpr uint8_t kCode128Patterns[107][6] = {
    {2, 1, 2, 2, 2, 2}, {2, 2, 2, 1, 2, 2}, {2, 2, 2, 2, 2, 1}, {1, 2, 1, 2, 2, 3},
    {1, 2, 1, 3, 2, 2}, {1, 3, 1, 2, 2, 2}, {1, 2, 2, 2, 1, 3}, {1, 2, 2, 3, 1, 2},
    {1, 3, 2, 2, 1, 2}, {2, 2, 1, 2, 1, 3}, {2, 2, 1, 3, 1, 2}, {2, 3, 1, 2, 1, 2},
    {1, 1, 2, 2, 3, 2}, {1, 2, 2, 1, 3, 2}, {1, 2, 2, 2, 3, 1}, {1, 1, 3, 2, 2, 2},
    {1, 2, 3, 1, 2, 2}, {1, 2, 3, 2, 2, 1}, {2, 2, 3, 2, 1, 1}, {2, 2, 1, 1, 3, 2},
    {2, 2, 1, 2, 3, 1}, {2, 1, 3, 2, 1, 2}, {2, 2, 3, 1, 1, 2}, {3, 1, 2, 1, 3, 1},
    {3, 1, 1, 2, 2, 2}, {3, 2, 1, 1, 2, 2}, {3, 2, 1, 2, 2, 1}, {3, 1, 2, 2, 1, 2},
    {3, 2, 2, 1, 1, 2}, {3, 2, 2, 2, 1, 1}, {2, 1, 2, 1, 2, 3}, {2, 1, 2, 3, 2, 1},
    {2, 3, 2, 1, 2, 1}, {1, 1, 1, 3, 2, 3}, {1, 3, 1, 1, 2, 3}, {1, 3, 1, 3, 2, 1},
    {1, 1, 2, 3, 1, 3}, {1, 3, 2, 1, 1, 3}, {1, 3, 2, 3, 1, 1}, {2, 1, 1, 3, 1, 3},
    {2, 3, 1, 1, 1, 3}, {2, 3, 1, 3, 1, 1}, {1, 1, 2, 1, 3, 3}, {1, 1, 2, 3, 3, 1},
    {1, 3, 2, 1, 3, 1}, {1, 1, 3, 1, 2, 3}, {1, 1, 3, 3, 2, 1}, {1, 3, 3, 1, 2, 1},
    {3, 1, 3, 1, 2, 1}, {2, 1, 1, 3, 3, 1}, {2, 3, 1, 1, 3, 1}, {2, 1, 3, 1, 1, 3},
    {2, 1, 3, 3, 1, 1}, {2, 1, 3, 1, 3, 1}, {3, 1, 1, 1, 2, 3}, {3, 1, 1, 3, 2, 1},
    {3, 3, 1, 1, 2, 1}, {3, 1, 2, 1, 1, 3}, {3, 1, 2, 3, 1, 1}, {3, 3, 2, 1, 1, 1},
    {3, 1, 4, 1, 1, 1}, {2, 2, 1, 4, 1, 1}, {4, 3, 1, 1, 1, 1}, {1, 1, 1, 2, 2, 4},
    {1, 1, 1, 4, 2, 2}, {1, 2, 1, 1, 2, 4}, {1, 2, 1, 4, 2, 1}, {1, 4, 1, 1, 2, 2},
    {1, 4, 1, 2, 2, 1}, {1, 1, 2, 2, 1, 4}, {1, 1, 2, 4, 1, 2}, {1, 2, 2, 1, 1, 4},
    {1, 2, 2, 4, 1, 1}, {1, 4, 2, 1, 1, 2}, {1, 4, 2, 2, 1, 1}, {2, 4, 1, 2, 1, 1},
    {2, 2, 1, 1, 1, 4}, {4, 1, 3, 1, 1, 1}, {2, 4, 1, 1, 1, 2}, {1, 3, 4, 1, 1, 1},
    {1, 1, 1, 2, 4, 2}, {1, 2, 1, 1, 4, 2}, {1, 2, 1, 2, 4, 1}, {1, 1, 4, 2, 1, 2},
    {1, 2, 4, 1, 1, 2}, {1, 2, 4, 2, 1, 1}, {4, 1, 1, 2, 1, 2}, {4, 2, 1, 1, 1, 2},
    {4, 2, 1, 2, 1, 1}, {2, 1, 2, 1, 4, 1}, {2, 1, 4, 1, 2, 1}, {4, 1, 2, 1, 2, 1},
    {1, 1, 1, 1, 4, 3}, {1, 1, 1, 3, 4, 1}, {1, 3, 1, 1, 4, 1}, {1, 1, 4, 1, 1, 3},
    {1, 1, 4, 3, 1, 1}, {4, 1, 1, 1, 1, 3}, {4, 1, 1, 3, 1, 1}, {1, 1, 3, 1, 4, 1},
    {1, 1, 4, 1, 3, 1}, {3, 1, 1, 1, 4, 1}, {4, 1, 1, 1, 3, 1}, {2, 1, 1, 4, 1, 2},
    {2, 1, 1, 2, 1, 4}, {2, 1, 1, 2, 3, 2}, {2, 1, 1, 1, 3, 3}};

inline constexpr uint8_t kCode128StopPattern[7] = {2, 3, 3, 1, 1, 1, 2};

inline int match_code128_pattern(const int32_t *runs, int max_count = 106, bool reversed = false) {
    int32_t total = 0;
    for (int i = 0; i < 6; ++i) {
        if (runs[i] <= 0) {
            return -1;
        }
        total += runs[i];
    }
    if (total < 6) {
        return -1;
    }

    int best_code = -1;
    int32_t best_score = 10000000;
    const int32_t max_raw_err = (total * 38 / 100) * 11;
    const int32_t max_edge_err = (total * 24 / 100) * 11;

    for (int code = 0; code < max_count; ++code) {
        int32_t raw_err = 0;
        bool elem_ok = true;
        for (int i = 0; i < 6; ++i) {
            const uint8_t pat_w = kCode128Patterns[code][reversed ? (5 - i) : i];
            const int32_t expected = static_cast<int32_t>(pat_w) * total;
            const int32_t actual = runs[i] * 11;
            const int32_t diff = std::abs(actual - expected);
            if (diff * 10 > total * 10) {
                elem_ok = false;
                break;
            }
            raw_err += diff;
        }
        if (!elem_ok || raw_err > max_raw_err) {
            continue;
        }
        int32_t edge_err = 0;
        for (int i = 0; i < 5; ++i) {
            const int p0 = kCode128Patterns[code][reversed ? (5 - i) : i];
            const int p1 = kCode128Patterns[code][reversed ? (4 - i) : (i + 1)];
            edge_err += std::abs((runs[i] + runs[i + 1]) * 11 - (p0 + p1) * total);
        }
        if (edge_err <= max_edge_err) {
            int32_t score = edge_err * 2 + raw_err;
            if (score < best_score) {
                best_score = score;
                best_code = code;
            }
        }
    }
    return best_code;
}

inline bool match_code128_stop(const int32_t *runs) {
    int32_t total = 0;
    for (int i = 0; i < 7; ++i) {
        if (runs[i] <= 0) {
            return false;
        }
        total += runs[i];
    }
    if (total < 7) {
        return false;
    }
    const int32_t max_err = total * 20 / 100;
    int32_t err = 0;
    for (int i = 0; i < 7; ++i) {
        const int32_t expected = static_cast<int32_t>(kCode128StopPattern[i]) * total;
        const int32_t actual = runs[i] * 13;
        const int32_t diff = std::abs(actual - expected);
        // Require per-element deviation under 0.6 modules so Code 18 ('2') + 2-bar never
        // falsely matches Stop {2,3,3,1,1,1,2}.
        if (diff * 10 > total * 6) {
            return false;
        }
        err += diff;
    }
    return err <= max_err * 13;
}

inline bool decode_code128_raw_codes_dir(const std::vector<int32_t> &runs, bool starts_with_bar,
                                         std::vector<int> &out_codes) {
    out_codes.clear();
    const size_t first_bar = starts_with_bar ? 0 : 1;
    if (runs.size() < first_bar + 19) {
        return false;
    }

    for (size_t start_idx = first_bar; start_idx + 19 <= runs.size(); start_idx += 2) {
        int start_code = match_code128_pattern(&runs[start_idx], 106, false);
        if (start_code < 103 || start_code > 105) {
            continue;
        }

        std::vector<int> codes;
        codes.push_back(start_code);

        size_t pos = start_idx + 6;
        bool found_stop = false;
        while (pos + 7 <= runs.size()) {
            if (match_code128_stop(&runs[pos])) {
                found_stop = true;
                break;
            }
            if (pos + 6 > runs.size()) {
                break;
            }
            int code = match_code128_pattern(&runs[pos], 106, false);
            if (code < 0) {
                break;
            }
            codes.push_back(code);
            pos += 6;
        }

        if (!found_stop || codes.size() < 3) {
            continue;
        }

        const int checksum_code = codes.back();
        int sum = codes[0];
        for (size_t i = 1; i + 1 < codes.size(); ++i) {
            sum += static_cast<int>(i) * codes[i];
        }
        if ((sum % 103) != checksum_code) {
            continue;
        }

        out_codes = std::move(codes);
        return true;
    }
    return false;
}

} // namespace barcode

#endif // BARCODE_INTERNAL_CODE128_COMMON_HPP
