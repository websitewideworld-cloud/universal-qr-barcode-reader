#include "databar_omni_decoder.hpp"

#include "databar_common.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

constexpr uint8_t kFinderPatterns[9][5] = {{3, 8, 2, 1, 1}, {3, 5, 5, 1, 1}, {3, 3, 7, 1, 1},
                                           {3, 1, 9, 1, 1}, {2, 7, 4, 1, 1}, {2, 5, 6, 1, 1},
                                           {2, 3, 8, 1, 1}, {1, 5, 7, 1, 1}, {1, 3, 9, 1, 1}};

int match_finder(const int32_t *runs, bool reversed) {
    int32_t total = 0;
    for (int i = 0; i < 5; ++i) {
        if (runs[i] <= 0) {
            return -1;
        }
        total += runs[i];
    }
    if (total < 10) {
        return -1;
    }

    int best = -1;
    int32_t best_err = 1000000;
    const int32_t max_err = total * 25 / 100;
    for (int f = 0; f < 9; ++f) {
        int32_t err = 0;
        for (int i = 0; i < 5; ++i) {
            int r_idx = reversed ? (4 - i) : i;
            int32_t expected = static_cast<int32_t>(kFinderPatterns[f][i]) * total;
            int32_t actual = runs[r_idx] * 15;
            err += std::abs(actual - expected);
        }
        if (err < best_err && err <= max_err * 15) {
            best_err = err;
            best = f;
        }
    }
    return best;
}

bool decode_data_character(const int32_t *runs, bool outside_char, bool right_pair, int &out_val,
                           int &out_chk) {
    constexpr int kOutsideEvenTotalSubset[5] = {1, 10, 34, 70, 126};
    constexpr int kInsideOddTotalSubset[4] = {4, 20, 48, 81};
    constexpr int kOutsideGsum[5] = {0, 161, 961, 2015, 2715};
    constexpr int kInsideGsum[4] = {0, 336, 1036, 1516};
    constexpr int kOutsideOddWidest[5] = {8, 6, 4, 3, 1};
    constexpr int kInsideOddWidest[4] = {2, 4, 6, 8};

    int odd[4] = {};
    int evn[4] = {};
    const int num_mods = outside_char ? 16 : 15;
    if (!databar::normalize_runs_to_modules(runs, 8, num_mods, outside_char == right_pair, odd,
                                            evn)) {
        return false;
    }

    int odd_chk = 0;
    int evn_chk = 0;
    for (int i = 3; i >= 0; --i) {
        odd_chk = odd_chk * 9 + odd[i];
        evn_chk = evn_chk * 9 + evn[i];
    }
    out_chk = odd_chk + 3 * evn_chk;

    if (outside_char) {
        int odd_sum = odd[0] + odd[1] + odd[2] + odd[3];
        if ((odd_sum & 1) != 0 || odd_sum < 4 || odd_sum > 12) {
            return false;
        }
        int group = (12 - odd_sum) / 2;
        int odd_widest = kOutsideOddWidest[group];
        int evn_widest = 9 - odd_widest;
        int v_odd = databar::get_value(odd, 4, odd_widest, false);
        int v_evn = databar::get_value(evn, 4, evn_widest, true);
        out_val = v_odd * kOutsideEvenTotalSubset[group] + v_evn + kOutsideGsum[group];
        return true;
    }

    int evn_sum = evn[0] + evn[1] + evn[2] + evn[3];
    if ((evn_sum & 1) != 0 || evn_sum < 4 || evn_sum > 10) {
        return false;
    }
    int group = (10 - evn_sum) / 2;
    int odd_widest = kInsideOddWidest[group];
    int evn_widest = 9 - odd_widest;
    int v_odd = databar::get_value(odd, 4, odd_widest, true);
    int v_evn = databar::get_value(evn, 4, evn_widest, false);
    out_val = v_evn * kInsideOddTotalSubset[group] + v_odd + kInsideGsum[group];
    return true;
}

bool decode_direction(const std::vector<int32_t> &runs, bool starts_with_bar, int32_t row_y,
                      int32_t orientation_deg, DecodedSymbol &out_symbol) {
    const size_t first_bar = starts_with_bar ? 0 : 1;
    // Standard 46-run DataBar Omni: Guard(1w,1b) + LeftPair(21) + RightPair(21) + Guard(1w,1b) = 46
    // (or 45 runs from first_bar if no leading white guard)
    if (runs.size() < first_bar + 45 || runs.size() > first_bar + 48) {
        return false;
    }

    for (size_t start_idx = first_bar; start_idx + 45 <= runs.size(); start_idx += 2) {
        if (start_idx == 0) {
            continue;
        }
        // Left guard: white(start_idx-1), bar(start_idx); Right guard: white(start_idx+43),
        // bar(start_idx+44)
        if (runs[start_idx] <= 0 || runs[start_idx - 1] <= 0 || runs[start_idx + 43] <= 0 ||
            runs[start_idx + 44] <= 0 ||
            std::max(runs[start_idx], runs[start_idx + 44]) >
                std::min(runs[start_idx], runs[start_idx + 44]) * 2) {
            continue;
        }

        DataBar14Pair left_pair{};
        DataBar14Pair right_pair{};
        if (!decode_databar14_pair(&runs[start_idx + 1], false, left_pair) ||
            !decode_databar14_pair(&runs[start_idx + 22], true, right_pair)) {
            continue;
        }

        uint64_t val13 = 0;
        if (!verify_databar14_checksum(left_pair, right_pair, val13)) {
            continue;
        }

        out_symbol.format = BARCODE_FORMAT_GS1_DATABAR_OMNIDIRECTIONAL;
        out_symbol.text = databar::format_gtin14_from_val13(val13);
        out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
        out_symbol.orientation_degrees = orientation_deg;
        out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
        out_symbol.decoder_id = "native_databar_omni";
        return true;
    }
    return false;
}

} // namespace

bool decode_databar14_pair(const int32_t *pair_runs, bool right_pair, DataBar14Pair &out_pair) {
    int f = match_finder(&pair_runs[8], right_pair);
    if (f < 0) {
        return false;
    }
    const int32_t *outside_runs = right_pair ? &pair_runs[13] : &pair_runs[0];
    const int32_t *inside_runs = right_pair ? &pair_runs[0] : &pair_runs[13];
    if (!decode_data_character(outside_runs, true, right_pair, out_pair.left_val,
                               out_pair.left_chk) ||
        !decode_data_character(inside_runs, false, right_pair, out_pair.right_val,
                               out_pair.right_chk)) {
        return false;
    }
    out_pair.finder = f;
    return true;
}

bool verify_databar14_checksum(const DataBar14Pair &left_p, const DataBar14Pair &right_p,
                               uint64_t &out_val13) {
    int left_sum = left_p.left_chk + 4 * left_p.right_chk;
    int right_sum = right_p.left_chk + 4 * right_p.right_chk;
    int a = (left_sum + 16 * right_sum) % 79;
    int b = 9 * left_p.finder + right_p.finder;
    if (b > 72) {
        --b;
    }
    if (b > 8) {
        --b;
    }
    if (a != b) {
        return false;
    }

    uint64_t lv = static_cast<uint64_t>(1597) * static_cast<uint64_t>(left_p.left_val) +
                  static_cast<uint64_t>(left_p.right_val);
    uint64_t rv = static_cast<uint64_t>(1597) * static_cast<uint64_t>(right_p.left_val) +
                  static_cast<uint64_t>(right_p.right_val);
    uint64_t res = 4537077ULL * lv + rv;
    if (res >= 10000000000000ULL) {
        res -= 10000000000000ULL;
    }
    if (res > 9999999999999ULL) {
        return false;
    }
    out_val13 = res;
    return true;
}

bool DataBarOmniDecoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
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
