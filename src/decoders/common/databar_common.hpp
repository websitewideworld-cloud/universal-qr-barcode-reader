#ifndef BARCODE_INTERNAL_DATABAR_COMMON_HPP
#define BARCODE_INTERNAL_DATABAR_COMMON_HPP

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>

namespace barcode {
namespace databar {

inline int combins(int n, int r) {
    if (r < 0 || r > n) {
        return 0;
    }
    int min_denom = (n - r > r) ? r : (n - r);
    int max_denom = (n - r > r) ? (n - r) : r;
    int val = 1;
    int j = 1;
    for (int i = n; i > max_denom; --i) {
        val *= i;
        if (j <= min_denom) {
            val /= j;
            ++j;
        }
    }
    while (j <= min_denom) {
        val /= j;
        ++j;
    }
    return val;
}

inline int get_value(const int *widths, int elements, int max_width, bool no_narrow) {
    int n = 0;
    for (int i = 0; i < elements; ++i) {
        n += widths[i];
    }
    int val = 0;
    int narrow_mask = 0;
    for (int bar = 0; bar < elements - 1; ++bar) {
        int elm_width = 1;
        for (narrow_mask |= (1 << bar); elm_width < widths[bar];
             ++elm_width, narrow_mask &= ~(1 << bar)) {
            int sub_val = combins(n - elm_width - 1, elements - bar - 2);
            if (no_narrow && narrow_mask == 0 &&
                (n - elm_width - (elements - bar - 1) >= elements - bar - 1)) {
                sub_val -= combins(n - elm_width - (elements - bar), elements - bar - 2);
            }
            if (elements - bar - 1 > 1) {
                int less_val = 0;
                for (int mxw = n - elm_width - (elements - bar - 2); mxw > max_width; --mxw) {
                    less_val += combins(n - elm_width - mxw - 1, elements - bar - 3);
                }
                sub_val -= less_val * (elements - 1 - bar);
            } else if (n - elm_width > max_width) {
                --sub_val;
            }
            val += sub_val;
        }
        n -= elm_width;
    }
    return val;
}

inline bool normalize_runs_to_modules(const int32_t *runs, int count, int num_modules,
                                      bool reversed, int *odd_out, int *evn_out) {
    int32_t total = 0;
    for (int i = 0; i < count; ++i) {
        if (runs[i] <= 0) {
            return false;
        }
        total += runs[i];
    }
    if (total < num_modules) {
        return false;
    }
    const double mod_size = static_cast<double>(total) / static_cast<double>(num_modules);
    int mods[16] = {};
    double rem[16] = {};
    int sum = 0;
    for (int i = 0; i < count; ++i) {
        int idx = reversed ? (count - 1 - i) : i;
        double exact = static_cast<double>(runs[idx]) / mod_size;
        int rounded = std::max(1, static_cast<int>(std::floor(exact + 0.5)));
        mods[i] = rounded;
        rem[i] = exact - static_cast<double>(rounded);
        sum += rounded;
    }
    while (sum != num_modules) {
        if (sum < num_modules) {
            int best = -1;
            double best_r = -1e9;
            for (int i = 0; i < count; ++i) {
                if (rem[i] > best_r) {
                    best_r = rem[i];
                    best = i;
                }
            }
            if (best < 0)
                return false;
            ++mods[best];
            rem[best] -= 1.0;
            ++sum;
        } else {
            int best = -1;
            double best_r = 1e9;
            for (int i = 0; i < count; ++i) {
                if (mods[i] > 1 && rem[i] < best_r) {
                    best_r = rem[i];
                    best = i;
                }
            }
            if (best < 0)
                return false;
            --mods[best];
            rem[best] += 1.0;
            --sum;
        }
    }
    for (int i = 0; i < count; ++i) {
        if (i % 2 == 0) {
            odd_out[i / 2] = mods[i];
        } else {
            evn_out[i / 2] = mods[i];
        }
    }
    return true;
}

inline std::string format_gtin14_from_val13(uint64_t val13) {
    char digits[14] = {};
    uint64_t v = val13;
    for (int i = 12; i >= 0; --i) {
        digits[i] = static_cast<char>('0' + (v % 10));
        v /= 10;
    }
    int sum = 0;
    for (int i = 0; i < 13; ++i) {
        int d = digits[i] - '0';
        sum += (i % 2 == 0) ? (d * 3) : d;
    }
    int chk = (10 - (sum % 10)) % 10;
    return std::string("01") + digits + static_cast<char>('0' + chk);
}

} // namespace databar
} // namespace barcode

#endif // BARCODE_INTERNAL_DATABAR_COMMON_HPP
