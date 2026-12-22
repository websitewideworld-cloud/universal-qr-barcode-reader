#include "bc412_decoder.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

// SEMI T1-95 BC412 alphabet (35 characters, 'O' excluded)
constexpr char kBc412Alphabet[] = "0R9GLVHA8EZ4NTS1J2Q6C7DYKBUIX3FWP5M";

// 4 space widths per character (each bar is 1 module; spaces sum to 8 modules -> total 12)
constexpr uint8_t kBc412Spaces[35][4] = {
    {1, 1, 1, 5}, {3, 1, 2, 2}, {1, 3, 1, 3}, {2, 1, 2, 3}, {2, 2, 3, 1}, {3, 3, 1, 1},
    {2, 1, 3, 2}, {1, 3, 2, 2}, {1, 2, 4, 1}, {1, 5, 1, 1}, {5, 1, 1, 1}, {1, 1, 5, 1},
    {2, 3, 2, 1}, {3, 2, 1, 2}, {3, 1, 3, 1}, {1, 1, 2, 4}, {2, 2, 1, 3}, {1, 1, 3, 3},
    {3, 1, 1, 3}, {1, 2, 2, 3}, {1, 4, 1, 2}, {1, 2, 3, 2}, {1, 4, 2, 1}, {4, 2, 1, 1},
    {2, 2, 2, 2}, {1, 3, 3, 1}, {3, 2, 2, 1}, {2, 1, 4, 1}, {4, 1, 2, 1}, {1, 1, 4, 2},
    {2, 1, 1, 4}, {4, 1, 1, 2}, {2, 4, 1, 1}, {1, 2, 1, 4}, {2, 3, 1, 2}};

int match_bc412_char(const int32_t *bars, const int32_t *spaces) {
    int32_t min_b = bars[0];
    int32_t max_b = bars[0];
    int32_t total_sp = 0;
    for (int i = 0; i < 4; ++i) {
        if (bars[i] <= 0 || spaces[i] <= 0) {
            return -1;
        }
        min_b = std::min(min_b, bars[i]);
        max_b = std::max(max_b, bars[i]);
        total_sp += spaces[i];
    }
    if (max_b > min_b * 2 || total_sp < 4) {
        return -1;
    }

    int sp[4]{};
    double frac[4]{};
    int sum_sp = 0;
    for (int i = 0; i < 4; ++i) {
        double exact = (static_cast<double>(spaces[i]) * 8.0) / static_cast<double>(total_sp);
        int q = static_cast<int>(std::floor(exact + 1e-9));
        if (q < 1) {
            q = 1;
        }
        sp[i] = q;
        frac[i] = exact - q;
        sum_sp += q;
    }
    while (sum_sp < 8) {
        int best = 0;
        for (int i = 1; i < 4; ++i) {
            if (frac[i] > frac[best]) {
                best = i;
            }
        }
        ++sp[best];
        frac[best] = -1.0;
        ++sum_sp;
    }
    while (sum_sp > 8) {
        int best = -1;
        for (int i = 0; i < 4; ++i) {
            if (sp[i] > 1 && (best < 0 || frac[i] < frac[best])) {
                best = i;
            }
        }
        if (best < 0) {
            return -1;
        }
        --sp[best];
        frac[best] = 2.0;
        --sum_sp;
    }

    for (int idx = 0; idx < 35; ++idx) {
        if (sp[0] == kBc412Spaces[idx][0] && sp[1] == kBc412Spaces[idx][1] &&
            sp[2] == kBc412Spaces[idx][2] && sp[3] == kBc412Spaces[idx][3]) {
            return idx;
        }
    }
    return -1;
}

bool decode_direction(const std::vector<int32_t> &runs, bool starts_with_bar, int32_t row_y,
                      int32_t orientation_deg, bool reversed, DecodedSymbol &out_symbol) {
    const size_t first_bar = starts_with_bar ? 0 : 1;
    // Start(2) + >=8 chars (64) + Stop(3) = 69 runs (Stop=3,Start=2 when reversed)
    if (runs.size() < first_bar + 69) {
        return false;
    }

    for (size_t s = first_bar; s + 69 <= runs.size(); s += 2) {
        int32_t unit_ref = runs[s];
        if (unit_ref <= 0) {
            continue;
        }
        if (s > first_bar && runs[s - 1] < unit_ref * 2) {
            continue;
        }

        size_t pos = s;
        if (!reversed) {
            int32_t s0 = runs[s + 1];
            if (s0 * 2 <= unit_ref * 3 || s0 > unit_ref * 3) {
                continue;
            }
            pos = s + 2;
        } else {
            if (std::max({runs[s], runs[s + 1], runs[s + 2]}) > unit_ref * 2 ||
                std::min({runs[s], runs[s + 1], runs[s + 2]}) * 2 < unit_ref) {
                continue;
            }
            pos = s + 3;
        }

        std::vector<int> posns;
        bool found_stop = false;
        while (pos + 2 <= runs.size()) {
            if (!reversed) {
                if (pos + 3 <= runs.size() && posns.size() >= 8 &&
                    std::max({runs[pos], runs[pos + 1], runs[pos + 2]}) <= unit_ref * 2 &&
                    std::min({runs[pos], runs[pos + 1], runs[pos + 2]}) * 2 >= unit_ref &&
                    (pos + 3 == runs.size() || pos + 4 == runs.size() ||
                     runs[pos + 3] >= unit_ref * 2)) {
                    found_stop = true;
                    break;
                }
            } else {
                // Reversed ends on Stop-of-fwd Start={s=2, b=1}
                if (posns.size() >= 8 && runs[pos] * 2 > runs[pos + 1] * 3 &&
                    runs[pos] <= runs[pos + 1] * 3 &&
                    (pos + 2 == runs.size() || pos + 3 == runs.size() ||
                     runs[pos + 2] >= unit_ref * 2)) {
                    found_stop = true;
                    break;
                }
            }
            if (pos + 8 > runs.size() || posns.size() >= 19) {
                break;
            }
            int32_t cb[4];
            int32_t cs[4];
            if (!reversed) {
                cb[0] = runs[pos];
                cs[0] = runs[pos + 1];
                cb[1] = runs[pos + 2];
                cs[1] = runs[pos + 3];
                cb[2] = runs[pos + 4];
                cs[2] = runs[pos + 5];
                cb[3] = runs[pos + 6];
                cs[3] = runs[pos + 7];
            } else {
                // In reversed order char is (s3, b3, s2, b2, s1, b1, s0, b0)
                cs[3] = runs[pos];
                cb[3] = runs[pos + 1];
                cs[2] = runs[pos + 2];
                cb[2] = runs[pos + 3];
                cs[1] = runs[pos + 4];
                cb[1] = runs[pos + 5];
                cs[0] = runs[pos + 6];
                cb[0] = runs[pos + 7];
            }
            int idx = match_bc412_char(cb, cs);
            if (idx < 0) {
                break;
            }
            posns.push_back(idx);
            pos += 8;
        }

        if (!found_stop || posns.size() < 8 || posns.size() > 19) {
            continue;
        }
        if (reversed) {
            std::reverse(posns.begin(), posns.end());
        }

        // Verify SEMI T1-95 Mod-35 check character at index 1
        int counter_odd = 0;
        int counter_even = 0;
        for (size_t i = 0; i < posns.size(); ++i) {
            if (i == 1) {
                continue;
            }
            if ((i % 2) != 0) {
                counter_even += posns[i];
            } else {
                counter_odd += posns[i];
            }
        }
        int expected_chk = (((counter_odd % 35) + 2 * (counter_even % 35)) % 35 * 17) % 35;
        if (posns[1] != expected_chk) {
            continue;
        }

        std::string text;
        text.reserve(posns.size() - 1);
        text.push_back(kBc412Alphabet[posns[0]]);
        for (size_t i = 2; i < posns.size(); ++i) {
            text.push_back(kBc412Alphabet[posns[i]]);
        }

        out_symbol.format = BARCODE_FORMAT_BC412;
        out_symbol.text = std::move(text);
        out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
        out_symbol.orientation_degrees = orientation_deg;
        out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
        out_symbol.decoder_id = "native_bc412";
        return true;
    }
    return false;
}

} // namespace

bool Bc412Decoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
                                   int32_t row_y, DecodedSymbol &out_symbol) const {
    if (decode_direction(runs, starts_with_bar, row_y, 0, false, out_symbol)) {
        return true;
    }
    std::vector<int32_t> rev_runs(runs.rbegin(), runs.rend());
    bool rev_bar = (runs.size() % 2 == 0) ? !starts_with_bar : starts_with_bar;
    return decode_direction(rev_runs, rev_bar, row_y, 180, true, out_symbol);
}

} // namespace barcode
