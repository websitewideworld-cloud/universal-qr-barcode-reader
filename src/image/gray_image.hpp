#ifndef BARCODE_INTERNAL_GRAY_IMAGE_HPP
#define BARCODE_INTERNAL_GRAY_IMAGE_HPP

#include "barcode/barcode_types.h"

#include <cstdint>
#include <vector>

namespace barcode {

struct GrayImageView {
    const uint8_t *data = nullptr;
    int32_t width = 0;
    int32_t height = 0;
    int32_t stride = 0;

    bool is_valid() const { return data != nullptr && width > 0 && height > 0 && stride >= width; }

    const uint8_t *row(int32_t y) const {
        return data + static_cast<size_t>(y) * static_cast<size_t>(stride);
    }
};

bool convert_to_gray(const uint8_t *pixels, int32_t width, int32_t height, int32_t row_stride,
                     barcode_pixel_format_t format, std::vector<uint8_t> &out_storage,
                     GrayImageView &out_view);

GrayImageView make_rotated_90(const GrayImageView &src, std::vector<uint8_t> &out_buf);
GrayImageView make_rotated_180(const GrayImageView &src, std::vector<uint8_t> &out_buf);
GrayImageView make_rotated_270(const GrayImageView &src, std::vector<uint8_t> &out_buf);
GrayImageView make_inverted(const GrayImageView &src, std::vector<uint8_t> &out_buf);

/**
 * @brief Returns true if the grayscale image has contrast range strictly greater than min_range.
 *        Exits early as soon as sufficient contrast is observed.
 */
bool has_sufficient_contrast(const GrayImageView &src, int32_t min_range = 10);

/**
 * @brief Downscales a grayscale image by an integer factor (2, 3, or 4) using box averaging.
 */
GrayImageView make_downscaled(const GrayImageView &src, int32_t factor,
                              std::vector<uint8_t> &out_buf);

/**
 * @brief Estimates dominant small-angle bar skew in degrees (excluding 0 deg) using fast
 *        projection-gradient variance across subsampled points.
 */
std::vector<float> estimate_skew_angles(const GrayImageView &src);

/**
 * @brief Bilinearly rotates an image clockwise by angle_deg, expanding canvas if needed
 *        and filling exterior pixels with background estimate (default 255).
 */
GrayImageView make_rotated_angle(const GrayImageView &src, float angle_deg,
                                 std::vector<uint8_t> &out_buf, uint8_t fill_val = 255);

/**
 * @brief If outer edges contain a continuous dark frame/border box, returns a zero-copy
 *        inset GrayImageView excluding the frame lines.
 */
bool try_strip_outer_border(const GrayImageView &src, GrayImageView &out_cropped);

} // namespace barcode

#endif // BARCODE_INTERNAL_GRAY_IMAGE_HPP
