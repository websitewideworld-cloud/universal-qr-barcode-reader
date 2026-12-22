#include "pharmacode_one_track_decoder.hpp"

#include "../../detection/scanline.hpp"
#include "../../image/gray_image.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

bool is_patch_code_pattern(const std::vector<int32_t> &runs, size_t first_bar, int32_t threshold) {
    // Patch Code has 6 bars with narrow outer bars (0, 5) and spaces ~= narrow bar width
    if (runs[first_bar] > threshold || runs[first_bar + 10] > threshold) {
        return false;
    }
    uint8_t mask = 0;
    for (int i = 1; i <= 4; ++i) {
        mask <<= 1;
        if (runs[first_bar + i * 2] > threshold) {
            mask |= 1;
        }
    }
    return mask == 0b1100 || mask == 0b1001 || mask == 0b1010 || mask == 0b0110 || mask == 0b0011 ||
           mask == 0b0101;
}

bool decode_pharma_scanline_dir(const std::vector<int32_t> &runs, bool starts_with_bar,
                                uint32_t &out_value) {
    const size_t first_bar = starts_with_bar ? 0 : 1;
    if (runs.size() < first_bar + 3) {
        return false;
    }

    const size_t rem = runs.size() - first_bar;
    const bool has_trailing_space = (rem % 2) == 0;
    const size_t elem_count = has_trailing_space ? (rem - 1) : rem;
    if (elem_count < 3 || elem_count > 31 || (elem_count % 2) != 1) {
        return false;
    }

    // Without quiet zones, accept only if starts and ends on a bar across the full scanline
    const size_t bar_count = (elem_count + 1) / 2;
    if (bar_count < 2 || bar_count > 16) {
        return false;
    }

    int32_t min_bar = runs[first_bar];
    int32_t max_bar = runs[first_bar];
    int32_t min_space = runs[first_bar + 1];
    int32_t max_space = runs[first_bar + 1];

    for (size_t i = 0; i < bar_count; ++i) {
        int32_t b = runs[first_bar + i * 2];
        if (b <= 0) {
            return false;
        }
        min_bar = std::min(min_bar, b);
        max_bar = std::max(max_bar, b);
        if (i + 1 < bar_count) {
            int32_t s = runs[first_bar + i * 2 + 1];
            if (s <= 0) {
                return false;
            }
            min_space = std::min(min_space, s);
            max_space = std::max(max_space, s);
        }
    }

    if (has_trailing_space && runs.back() < min_space * 3) {
        return false;
    }
    if (max_space > min_space * 2 || max_bar > min_bar * 4 || min_space * 2 > max_bar * 3) {
        return false;
    }

    const int32_t threshold = (max_bar >= min_bar * 2) ? ((min_bar + max_bar) / 2) : (min_bar * 2);

    // Yield to Patch Code when 6 bars match Patch patterns and spaces equal narrow bar
    if (first_bar > 0 && bar_count == 6 && min_space * 3 <= min_bar * 4 &&
        is_patch_code_pattern(runs, first_bar, threshold)) {
        return false;
    }

    // Verify bimodal bar widths (narrow or wide, never mixed 1:1.5:3 multi-width)
    for (size_t i = 0; i < bar_count; ++i) {
        int32_t b = runs[first_bar + i * 2];
        if (b <= threshold && b * 2 > min_bar * 3) {
            return false;
        }
    }

    uint32_t value = 0;
    for (size_t i = 0; i < bar_count; ++i) {
        int32_t b = runs[first_bar + (bar_count - 1 - i) * 2];
        uint32_t bit = (b > threshold) ? 2u : 1u;
        value += bit * (1u << i);
    }

    if (value < 3 || value > 131070) {
        return false;
    }
    out_value = value;
    return true;
}

bool decode_pharma_runs(const std::vector<int32_t> &runs, bool starts_with_bar, uint32_t &out_value,
                        int32_t &out_orient) {
    if (decode_pharma_scanline_dir(runs, starts_with_bar, out_value)) {
        out_orient = 0;
        return true;
    }
    std::vector<int32_t> rev_runs(runs.rbegin(), runs.rend());
    bool rev_starts_with_bar = (runs.size() % 2 == 0) ? !starts_with_bar : starts_with_bar;
    if (decode_pharma_scanline_dir(rev_runs, rev_starts_with_bar, out_value)) {
        out_orient = 180;
        return true;
    }
    return false;
}

} // namespace

bool PharmacodeOneTrackDecoder::decode_image(const GrayImageView &view,
                                             DecodedSymbol &out_symbol) const {
    if (!view.is_valid() || view.height < 6 || view.width < 6) {
        return false;
    }

    // Require consistent bar pattern across middle vertical band AND adjacent row coherence
    std::vector<int32_t> runs;
    auto try_horizontal = [&](ScanlineMode mode) -> bool {
        int agree_count = 0;
        uint32_t common_val = 0;
        int32_t common_orient = 0;
        for (int k = 1; k <= 5; ++k) {
            int32_t y = (view.height * (30 + k * 8)) / 100; // 38%, 46%, 54%, 62%, 70%
            if (y >= view.height - 1) {
                y = view.height - 2;
            }
            const uint8_t *r0 = view.row(y);
            const uint8_t *r1 = view.row(y + 1);
            uint8_t rmin = 255, rmax = 0;
            for (int32_t x = 0; x < view.width; ++x) {
                rmin = std::min(rmin, r0[x]);
                rmax = std::max(rmax, r0[x]);
            }
            if (static_cast<int32_t>(rmax) - static_cast<int32_t>(rmin) < 14) {
                agree_count = 0;
                break;
            }
            const uint8_t thr =
                static_cast<uint8_t>((static_cast<int32_t>(rmin) + static_cast<int32_t>(rmax)) / 2);
            int32_t same_px = 0;
            for (int32_t x = 0; x < view.width; ++x) {
                if ((r0[x] < thr) == (r1[x] < thr)) {
                    ++same_px;
                }
            }
            if (same_px * 10 < view.width * 8) {
                agree_count = 0;
                break;
            }
            bool starts_with_bar = false;
            extract_run_lengths_mode(r0, view.width, mode, false, runs, starts_with_bar);
            uint32_t val = 0;
            int32_t orient = 0;
            if (!decode_pharma_runs(runs, starts_with_bar, val, orient)) {
                agree_count = 0;
                break;
            }
            if (agree_count == 0) {
                common_val = val;
                common_orient = orient;
            } else if (val != common_val) {
                agree_count = 0;
                break;
            }
            ++agree_count;
        }
        if (agree_count == 5) {
            out_symbol.format = BARCODE_FORMAT_PHARMACODE_ONE_TRACK;
            out_symbol.text = std::to_string(common_val);
            out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
            out_symbol.orientation_degrees = common_orient;
            out_symbol.bounding_box = barcode_rect_t{0, 0, view.width, view.height};
            out_symbol.decoder_id = "native_pharmacode_1t";
            return true;
        }
        return false;
    };

    if (try_horizontal(ScanlineMode::GlobalMidpoint) ||
        try_horizontal(ScanlineMode::LocalAdaptive)) {
        return true;
    }

    // Check 90 / 270 deg vertical column consistency + adjacent column coherence
    int agree_count = 0;
    uint32_t common_val = 0;
    int32_t common_orient = 0;
    std::vector<uint8_t> col(static_cast<size_t>(view.height));
    for (int k = 1; k <= 5; ++k) {
        int32_t x = (view.width * (30 + k * 8)) / 100;
        if (x >= view.width - 1) {
            x = view.width - 2;
        }
        uint8_t cmin = 255, cmax = 0;
        for (int32_t y = 0; y < view.height; ++y) {
            const uint8_t v = view.row(y)[x];
            cmin = std::min(cmin, v);
            cmax = std::max(cmax, v);
            col[static_cast<size_t>(y)] = v;
        }
        if (static_cast<int32_t>(cmax) - static_cast<int32_t>(cmin) < 14) {
            return false;
        }
        const uint8_t thr =
            static_cast<uint8_t>((static_cast<int32_t>(cmin) + static_cast<int32_t>(cmax)) / 2);
        int32_t same_px = 0;
        for (int32_t y = 0; y < view.height; ++y) {
            const uint8_t *row = view.row(y);
            if ((row[x] < thr) == (row[x + 1] < thr)) {
                ++same_px;
            }
        }
        if (same_px * 10 < view.height * 8) {
            return false;
        }
        bool starts_with_bar = false;
        extract_run_lengths_mode(col.data(), view.height, ScanlineMode::LocalAdaptive, false, runs,
                                 starts_with_bar);
        uint32_t val = 0;
        int32_t orient = 0;
        if (!decode_pharma_runs(runs, starts_with_bar, val, orient)) {
            return false;
        }
        if (agree_count == 0) {
            common_val = val;
            common_orient = (orient == 180) ? 270 : 90;
        } else if (val != common_val) {
            return false;
        }
        ++agree_count;
    }
    if (agree_count == 5) {
        out_symbol.format = BARCODE_FORMAT_PHARMACODE_ONE_TRACK;
        out_symbol.text = std::to_string(common_val);
        out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
        out_symbol.orientation_degrees = common_orient;
        out_symbol.bounding_box = barcode_rect_t{0, 0, view.width, view.height};
        out_symbol.decoder_id = "native_pharmacode_1t";
        return true;
    }

    return false;
}

} // namespace barcode
