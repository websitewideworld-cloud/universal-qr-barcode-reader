#ifndef BARCODE_2D_ADAPTIVE_THRESHOLD_HPP
#define BARCODE_2D_ADAPTIVE_THRESHOLD_HPP

#include "../../image/gray_image.hpp"
#include "bit_matrix.hpp"

#include <cstdint>

namespace barcode::twod {

/**
 * @brief Binarizes a grayscale image using global Otsu thresholding.
 *        Dark pixels become true (1), light pixels become false (0).
 */
BitMatrix binarize_otsu(const GrayImageView &view, bool invert = false);

/**
 * @brief Binarizes a grayscale image using an integral-image local adaptive
 *        mean threshold (robust against shadows, gradients, and low contrast).
 */
BitMatrix binarize_adaptive(const GrayImageView &view, bool invert = false, int32_t block_size = 0,
                            int32_t bias = 8);

} // namespace barcode::twod

#endif // BARCODE_2D_ADAPTIVE_THRESHOLD_HPP
