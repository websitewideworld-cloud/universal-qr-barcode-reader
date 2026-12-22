#include "channel_code_decoder.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace barcode {
namespace {

// Exact ANSI/AIM BC12-1998 Channel Code rank counter.
// Trailing-1s flags (0..3) summarize how many trailing consecutive 1s precede step k:
//   0: none (bm1 > 1)
//   1: (bm1 == 1)
//   2: (sm1 == 1 && bm1 == 1)
//   3: (bm2 == 1 && sm1 == 1 && bm1 == 1)
int trailing_ones_state(int bm2, int sm1, int bm1) {
    if (bm1 != 1) {
        return 0;
    }
    if (sm1 != 1) {
        return 1;
    }
    if (bm2 != 1) {
        return 2;
    }
    return 3;
}

int32_t dp_count(int k, int s_m, int b_m, int state, int32_t memo[7][9][9][4]) {
    int32_t &cached = memo[k][s_m][b_m][state];
    if (cached >= 0) {
        return cached;
    }
    int bm2 = (state == 3) ? 1 : 0;
    int sm1 = (state >= 2) ? 1 : 0;
    int bm1 = (state >= 1) ? 1 : 2;
    int32_t total = 0;

    for (int sv = 1; sv <= s_m; ++sv) {
        bool skip_b1 = false;
        if (k == 0) {
            skip_b1 = (sv == 1);
        } else if (k == 1) {
            skip_b1 = (sm1 == 1 && bm1 == 1 && sv == 1);
        } else {
            skip_b1 = (bm2 == 1 && sm1 == 1 && bm1 == 1 && sv == 1);
        }
        int b_start = skip_b1 ? 2 : 1;
        int next_sm = s_m + 1 - sv;
        for (int bv = b_start; bv <= b_m; ++bv) {
            if (k == 6) {
                int s7 = next_sm;
                int b7 = b_m + 1 - bv;
                if (bm1 + sv + bv + s7 + b7 != 5) {
                    ++total;
                }
            } else {
                int nstate = trailing_ones_state(bm1, sv, bv);
                total += dp_count(k + 1, next_sm, b_m + 1 - bv, nstate, memo);
            }
        }
    }
    cached = total;
    return total;
}

int32_t channel_rank_from_runs(int C, const int S_obs[8], const int B_obs[8]) {
    if (C < 3 || C > 8) {
        return -1;
    }
    int32_t memo[7][9][9][4];
    std::memset(memo, -1, sizeof(memo));

    const int k0 = 8 - C;
    int s_m = C;
    int b_m = C;
    int bm2 = (k0 >= 2) ? 1 : 0;
    int sm1 = 1;
    int bm1 = 1;
    int32_t rank = 0;

    for (int step = 0; step < C - 1; ++step) {
        int k = k0 + step;
        int obs_s = S_obs[step];
        int obs_b = B_obs[step];
        if (obs_s < 1 || obs_s > s_m) {
            return -1;
        }
        for (int sv = 1; sv <= obs_s; ++sv) {
            bool skip_b1 = false;
            if (k == 0) {
                skip_b1 = (sv == 1);
            } else if (k == 1) {
                skip_b1 = (sm1 == 1 && bm1 == 1 && sv == 1);
            } else {
                skip_b1 = (bm2 == 1 && sm1 == 1 && bm1 == 1 && sv == 1);
            }
            int b_start = skip_b1 ? 2 : 1;
            int max_bv = (sv == obs_s) ? (obs_b - 1) : b_m;
            if (sv == obs_s && (obs_b < b_start || obs_b > b_m)) {
                return -1;
            }
            int next_sm = s_m + 1 - sv;
            for (int bv = b_start; bv <= max_bv; ++bv) {
                if (k == 6) {
                    int s7 = next_sm;
                    int b7 = b_m + 1 - bv;
                    if (bm1 + sv + bv + s7 + b7 != 5) {
                        ++rank;
                    }
                } else {
                    rank += dp_count(k + 1, next_sm, b_m + 1 - bv, trailing_ones_state(bm1, sv, bv),
                                     memo);
                }
            }
        }
        if (k == 6) {
            int s7 = s_m + 1 - obs_s;
            int b7 = b_m + 1 - obs_b;
            if (S_obs[C - 1] != s7 || B_obs[C - 1] != b7 || bm1 + obs_s + obs_b + s7 + b7 == 5) {
                return -1;
            }
        }
        s_m = s_m + 1 - obs_s;
        b_m = b_m + 1 - obs_b;
        bm2 = bm1;
        sm1 = obs_s;
        bm1 = obs_b;
    }
    return rank;
}

bool quantize_channel_elements(const int32_t *raw, int count, int target_sum, double module_u,
                               int out[8]) {
    int32_t total = 0;
    for (int i = 0; i < count; ++i) {
        if (raw[i] <= 0) {
            return false;
        }
        total += raw[i];
    }
    if (total < count || module_u <= 0.0) {
        return false;
    }

    const double expected_total = static_cast<double>(target_sum) * module_u;
    if (static_cast<double>(total) < expected_total * 0.65 ||
        static_cast<double>(total) > expected_total * 1.40) {
        return false;
    }

    double frac[8]{};
    int cur_sum = 0;
    for (int i = 0; i < count; ++i) {
        double exact = (static_cast<double>(raw[i]) * static_cast<double>(target_sum)) /
                       static_cast<double>(total);
        int q = static_cast<int>(std::floor(exact + 1e-9));
        if (q < 1) {
            q = 1;
        }
        out[i] = q;
        frac[i] = exact - q;
        cur_sum += q;
    }
    while (cur_sum < target_sum) {
        int best = 0;
        for (int i = 1; i < count; ++i) {
            if (frac[i] > frac[best]) {
                best = i;
            }
        }
        ++out[best];
        frac[best] = -1.0;
        ++cur_sum;
    }
    while (cur_sum > target_sum) {
        int best = -1;
        for (int i = 0; i < count; ++i) {
            if (out[i] > 1 && (best < 0 || frac[i] < frac[best])) {
                best = i;
            }
        }
        if (best < 0) {
            return false;
        }
        --out[best];
        frac[best] = 2.0;
        --cur_sum;
    }

    for (int i = 0; i < count; ++i) {
        if (std::abs(static_cast<double>(raw[i]) - static_cast<double>(out[i]) * module_u) >
            0.55 * module_u) {
            return false;
        }
    }
    return true;
}

bool decode_direction(const std::vector<int32_t> &runs, bool starts_with_bar, int32_t row_y,
                      int32_t orientation_deg, bool reversed, DecodedSymbol &out_symbol) {
    const size_t first_bar = starts_with_bar ? 0 : 1;
    // Channel Code: 9-element finder {1,1,1,1,1,1,1,1,1} + 2*C data runs (C in 3..8) => 15..25 runs
    if (runs.size() < first_bar + 15) {
        return false;
    }

    for (size_t s = first_bar; s + 15 <= runs.size(); s += 2) {
        // Finder is 9 alternating bars+spaces of 1X (at start when forward, at end when reversed)
        if (!reversed) {
            if (s > first_bar && runs[s - 1] < runs[s]) {
                continue;
            }
            int32_t min_f = runs[s];
            int32_t max_f = runs[s];
            int64_t sum_f = 0;
            bool ok = true;
            for (int i = 0; i < 9; ++i) {
                const int32_t r = runs[s + static_cast<size_t>(i)];
                if (r <= 0) {
                    ok = false;
                    break;
                }
                min_f = std::min(min_f, r);
                max_f = std::max(max_f, r);
                sum_f += r;
            }
            if (!ok || max_f * 2 > min_f * 3) {
                continue;
            }
            const double finder_u = static_cast<double>(sum_f) / 9.0;

            const size_t avail = runs.size() - (s + 9);
            for (int C = 3; C <= 8; ++C) {
                const size_t need = static_cast<size_t>(C) * 2;
                if (avail < need) {
                    break;
                }
                if (avail > need) {
                    if (avail == need + 1 && runs[s + 9 + need] >= min_f) {
                        // Trailing space right after Channel Code
                    } else if (runs[s + 9 + need] < min_f * 2) {
                        continue;
                    }
                }

                int32_t s_raw[8]{};
                int32_t b_raw[8]{};
                for (int i = 0; i < C; ++i) {
                    s_raw[i] = runs[s + 9 + static_cast<size_t>(i) * 2];
                    b_raw[i] = runs[s + 9 + static_cast<size_t>(i) * 2 + 1];
                }
                int S[8]{};
                int B[8]{};
                if (!quantize_channel_elements(s_raw, C, 2 * C - 1, finder_u, S) ||
                    !quantize_channel_elements(b_raw, C, 2 * C - 1, finder_u, B)) {
                    continue;
                }
                int32_t val = channel_rank_from_runs(C, S, B);
                if (val >= 0) {
                    std::string digits = std::to_string(val);
                    while (static_cast<int>(digits.size()) < C - 1) {
                        digits.insert(digits.begin(), '0');
                    }
                    out_symbol.format = BARCODE_FORMAT_CHANNEL_CODE;
                    out_symbol.text = std::move(digits);
                    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
                    out_symbol.orientation_degrees = orientation_deg;
                    out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
                    out_symbol.decoder_id = "native_channel_code";
                    return true;
                }
            }
        } else {
            // Reversed orientation: 2*C data runs first (bar, space...), then 9-element 1X finder
            for (int C = 3; C <= 8; ++C) {
                const size_t need = static_cast<size_t>(C) * 2;
                if (s + need + 9 > runs.size()) {
                    break;
                }
                size_t f_off = s + need;
                int32_t min_f = runs[f_off];
                int32_t max_f = runs[f_off];
                int64_t sum_f = 0;
                bool ok = true;
                for (int i = 0; i < 9; ++i) {
                    const int32_t r = runs[f_off + static_cast<size_t>(i)];
                    if (r <= 0) {
                        ok = false;
                        break;
                    }
                    min_f = std::min(min_f, r);
                    max_f = std::max(max_f, r);
                    sum_f += r;
                }
                if (!ok || max_f * 2 > min_f * 3) {
                    continue;
                }
                const double finder_u = static_cast<double>(sum_f) / 9.0;
                if (s + need + 9 < runs.size() && runs[s + need + 9] < min_f) {
                    continue;
                }
                int32_t s_raw[8]{};
                int32_t b_raw[8]{};
                for (int i = 0; i < C; ++i) {
                    // Forward was (S[0], B[0], ..., S[C-1], B[C-1]); reversed starts with B[C-1]
                    size_t rev_i = static_cast<size_t>(C - 1 - i) * 2;
                    b_raw[i] = runs[s + rev_i];
                    s_raw[i] = runs[s + rev_i + 1];
                }
                int S[8]{};
                int B[8]{};
                if (!quantize_channel_elements(s_raw, C, 2 * C - 1, finder_u, S) ||
                    !quantize_channel_elements(b_raw, C, 2 * C - 1, finder_u, B)) {
                    continue;
                }
                int32_t val = channel_rank_from_runs(C, S, B);
                if (val >= 0) {
                    std::string digits = std::to_string(val);
                    while (static_cast<int>(digits.size()) < C - 1) {
                        digits.insert(digits.begin(), '0');
                    }
                    out_symbol.format = BARCODE_FORMAT_CHANNEL_CODE;
                    out_symbol.text = std::move(digits);
                    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
                    out_symbol.orientation_degrees = orientation_deg;
                    out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
                    out_symbol.decoder_id = "native_channel_code";
                    return true;
                }
            }
        }
    }
    return false;
}

} // namespace

bool ChannelCodeDecoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
                                         int32_t row_y, DecodedSymbol &out_symbol) const {
    if (decode_direction(runs, starts_with_bar, row_y, 0, false, out_symbol)) {
        return true;
    }
    std::vector<int32_t> rev_runs(runs.rbegin(), runs.rend());
    bool rev_bar = (runs.size() % 2 == 0) ? !starts_with_bar : starts_with_bar;
    return decode_direction(rev_runs, rev_bar, row_y, 180, true, out_symbol);
}

} // namespace barcode
