#include "flattermarken_decoder.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

bool decode_direction(const std::vector<int32_t> &runs, bool starts_with_bar, int32_t row_y,
                      int32_t orientation_deg, DecodedSymbol &out_symbol) {
    // Deutsche Post Flattermarken: 9-module cell per digit.
    // '1'..'9' have one 1X bar in slot 0..8; '0' has 9X whitespace.
    const size_t first_bar = starts_with_bar ? 0 : 1;
    if (runs.size() < first_bar + 5) {
        return false;
    }

    // Collect bars and their cumulative x start offsets
    int32_t total_width = 0;
    std::vector<int32_t> bar_starts;
    std::vector<int32_t> bar_widths;
    int32_t cur_x = 0;
    for (size_t i = 0; i < runs.size(); ++i) {
        bool is_bar = starts_with_bar ? ((i % 2) == 0) : ((i % 2) == 1);
        if (is_bar) {
            bar_starts.push_back(cur_x);
            bar_widths.push_back(runs[i]);
        }
        cur_x += runs[i];
    }
    total_width = cur_x;

    if (bar_starts.size() < 3) {
        return false;
    }

    int32_t min_bw = *std::min_element(bar_widths.begin(), bar_widths.end());
    int32_t max_bw = *std::max_element(bar_widths.begin(), bar_widths.end());
    if (min_bw <= 0 || max_bw * 2 > min_bw * 3) {
        return false;
    }

    // Estimate uniform narrow bar unit X
    int64_t sum_bw = 0;
    for (int32_t w : bar_widths) {
        sum_bw += w;
    }
    double u = static_cast<double>(sum_bw) / static_cast<double>(bar_widths.size());
    double cell_w = 9.0 * u;

    // Require wide spacing typical of 9-module Flattermarken cells (never dense 1X/2X bars)
    int32_t max_gap = 0;
    for (size_t k = 1; k < bar_starts.size(); ++k) {
        int32_t gap = bar_starts[k] - (bar_starts[k - 1] + bar_widths[k - 1]);
        max_gap = std::max(max_gap, gap);
    }
    if (max_gap < static_cast<int32_t>(u * 4.0)) {
        return false;
    }

    // Determine origin (cell 0 start x): if starts_with_bar -> origin is 0; if total_width
    // divides cleanly into 9*X cells without symmetric margin -> origin is 0; else anchor first
    // bar.
    double origin = 0.0;
    int cell_count_estimate =
        static_cast<int>(std::round(static_cast<double>(total_width) / cell_w));
    if (starts_with_bar) {
        origin = 0.0;
    } else if (cell_count_estimate >= static_cast<int>(bar_starts.size()) &&
               std::abs(static_cast<double>(total_width) - cell_count_estimate * cell_w) <=
                   u * 0.6) {
        origin = 0.0;
    } else {
        origin = static_cast<double>(bar_starts[0]);
    }

    int prev_cell = -1;
    int total_cells = 0;
    std::string digits;
    if (origin == 0.0 && cell_count_estimate >= static_cast<int>(bar_starts.size()) &&
        std::abs(static_cast<double>(total_width) - cell_count_estimate * cell_w) <= u * 0.6) {
        total_cells = cell_count_estimate;
    }

    for (size_t k = 0; k < bar_starts.size(); ++k) {
        double rel = (static_cast<double>(bar_starts[k]) - origin) / u;
        if (rel < -0.4) {
            return false;
        }
        int cell = static_cast<int>(std::floor((rel + 0.4) / 9.0));
        double rem = rel - static_cast<double>(cell) * 9.0;
        int slot = static_cast<int>(std::round(rem));
        if (slot < 0 || slot > 8 || std::abs(rem - slot) > 0.45) {
            return false;
        }
        if (cell <= prev_cell) {
            return false;
        }
        for (int c = prev_cell + 1; c < cell; ++c) {
            digits.push_back('0');
        }
        digits.push_back(static_cast<char>('1' + slot));
        prev_cell = cell;
    }
    while (total_cells > 0 && prev_cell + 1 < total_cells) {
        digits.push_back('0');
        ++prev_cell;
    }

    if (digits.size() < 3) {
        return false;
    }

    out_symbol.format = BARCODE_FORMAT_FLATTERMARKEN;
    out_symbol.text = std::move(digits);
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = orientation_deg;
    out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
    out_symbol.decoder_id = "native_flattermarken";
    return true;
}

} // namespace

bool FlattermarkenDecoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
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
