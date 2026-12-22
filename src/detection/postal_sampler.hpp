#ifndef BARCODE_INTERNAL_POSTAL_SAMPLER_HPP
#define BARCODE_INTERNAL_POSTAL_SAMPLER_HPP

#include "../image/gray_image.hpp"

#include <cstdint>
#include <vector>

namespace barcode {

enum class BarState : uint8_t {
    Tracker = 0,   // middle only
    Ascender = 1,  // top + middle
    Descender = 2, // middle + bottom
    Full = 3       // top + middle + bottom
};

/**
 * @brief Computes smoothed piecewise-local dark/light intensity thresholds per image column
 *        to tolerate shadows and uneven illumination. Returns empty if global contrast < 16.
 */
std::vector<uint8_t> compute_adaptive_column_thresholds(const GrayImageView &view, int32_t y_band0,
                                                        int32_t y_band1);

/**
 * @brief Extracts vertical bar states from a height-modulated postal barcode image
 *        using adaptive local contrast thresholding and border resilience.
 */
std::vector<BarState> sample_postal_bars(const GrayImageView &view);

} // namespace barcode

#endif // BARCODE_INTERNAL_POSTAL_SAMPLER_HPP
