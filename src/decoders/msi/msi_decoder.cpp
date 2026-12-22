#include "msi_decoder.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

bool verify_luhn(const std::string &digits) {
    if (digits.size() < 2) {
        return false;
    }
    int sum = 0;
    bool dbl = true;
    for (size_t i = digits.size() - 1; i > 0; --i) {
        int d = digits[i - 1] - '0';
        if (dbl) {
            d *= 2;
            if (d > 9) {
                d -= 9;
            }
        }
        sum += d;
        dbl = !dbl;
    }
    int check = (10 - (sum % 10)) % 10;
    return check == (digits.back() - '0');
}

bool verify_mod11(const std::string &digits, int max_weight, size_t &strip_len) {
    // Check 1-digit check (0..9)
    if (digits.size() >= 2) {
        size_t data_len = digits.size() - 1;
        int sum = 0;
        int weight = 2;
        for (size_t i = data_len; i > 0; --i) {
            sum += (digits[i - 1] - '0') * weight;
            if (++weight > max_weight) {
                weight = 2;
            }
        }
        int chk = (11 - (sum % 11)) % 11;
        if (chk < 10 && chk == (digits.back() - '0')) {
            strip_len = 1;
            return true;
        }
    }
    // Check 2-digit "10" check value
    if (digits.size() >= 3 && digits[digits.size() - 2] == '1' && digits.back() == '0') {
        size_t data_len = digits.size() - 2;
        int sum = 0;
        int weight = 2;
        for (size_t i = data_len; i > 0; --i) {
            sum += (digits[i - 1] - '0') * weight;
            if (++weight > max_weight) {
                weight = 2;
            }
        }
        if (((11 - (sum % 11)) % 11) == 10) {
            strip_len = 2;
            return true;
        }
    }
    return false;
}

bool decode_direction(const std::vector<int32_t> &runs, bool starts_with_bar, int32_t row_y,
                      int32_t orientation_deg, DecodedSymbol &out_symbol) {
    const size_t first_bar = starts_with_bar ? 0 : 1;
    // Start(2) + 2 digits(16) + Stop(3) = 21 runs
    if (runs.size() < first_bar + 21) {
        return false;
    }

    for (size_t start_idx = first_bar; start_idx + 21 <= runs.size(); start_idx += 2) {
        if (start_idx > first_bar && runs[start_idx - 1] < runs[start_idx + 1] * 3) {
            continue;
        }
        if (runs[start_idx] <= runs[start_idx + 1]) {
            continue;
        }

        std::string digits;
        size_t pos = start_idx + 2;
        bool found_stop = false;
        int32_t min_sym = std::min(runs[start_idx], runs[start_idx + 1]);
        int32_t max_sym = std::max(runs[start_idx], runs[start_idx + 1]);
        if (max_sym * 2 < min_sym * 3) {
            continue;
        }

        while (pos + 3 <= runs.size()) {
            // Stop: narrow bar, wide space, narrow bar
            if (digits.size() >= 2 && runs[pos] < runs[pos + 1] && runs[pos + 2] < runs[pos + 1] &&
                runs[pos + 1] * 2 >= std::max(runs[pos], runs[pos + 2]) * 3 &&
                (pos + 3 == runs.size() || pos + 4 == runs.size() ||
                 runs[pos + 3] >= runs[pos] * 3)) {
                found_stop = true;
                break;
            }
            if (pos + 8 > runs.size()) {
                break;
            }
            int32_t dmin = runs[pos];
            int32_t dmax = runs[pos];
            for (int k = 1; k < 8; ++k) {
                dmin = std::min(dmin, runs[pos + k]);
                dmax = std::max(dmax, runs[pos + k]);
            }
            if (dmin <= 0 || dmax * 2 < dmin * 3) {
                break;
            }
            const int32_t thr2 = dmin + dmax;
            int d = 0;
            bool ok = true;
            for (int b = 0; b < 4; ++b) {
                int32_t bar = runs[pos + b * 2];
                int32_t space = runs[pos + b * 2 + 1];
                if ((bar * 2 > thr2) == (space * 2 > thr2)) {
                    ok = false;
                    break;
                }
                d = (d << 1) | (bar > space ? 1 : 0);
            }
            if (!ok || d > 9) {
                break;
            }
            digits.push_back(static_cast<char>('0' + d));
            pos += 8;
        }

        if (!found_stop) {
            continue;
        }
        size_t strip_len = 0;
        if (verify_luhn(digits)) {
            strip_len = 1;
        } else if (digits.size() >= 4 && verify_mod11(digits, 7, strip_len)) {
            // IBM Mod-11 matched
        } else if (digits.size() >= 4 && verify_mod11(digits, 9, strip_len)) {
            // NCR Mod-11 matched
        } else {
            continue;
        }

        out_symbol.format = BARCODE_FORMAT_MSI_PLESSEY;
        out_symbol.text = digits.substr(0, digits.size() - strip_len);
        out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
        out_symbol.orientation_degrees = orientation_deg;
        out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
        out_symbol.decoder_id = "native_msi";
        return true;
    }

    return false;
}

} // namespace

bool MsiDecoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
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
