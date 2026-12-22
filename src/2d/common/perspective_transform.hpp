#ifndef BARCODE_2D_PERSPECTIVE_TRANSFORM_HPP
#define BARCODE_2D_PERSPECTIVE_TRANSFORM_HPP

#include "bit_matrix.hpp"

#include <cstdint>

namespace barcode::twod {

/**
 * @brief 3x3 projective homography mapping (x, y) -> (x', y').
 */
struct PerspectiveTransform {
    double a11 = 1.0, a12 = 0.0, a13 = 0.0;
    double a21 = 0.0, a22 = 1.0, a23 = 0.0;
    double a31 = 0.0, a32 = 0.0, a33 = 1.0;

    bool valid = false;

    Point2f transform(float x, float y) const {
        const double dx = static_cast<double>(x);
        const double dy = static_cast<double>(y);
        const double denom = a13 * dx + a23 * dy + a33;
        if (denom == 0.0) {
            return {0.0f, 0.0f};
        }
        return {static_cast<float>((a11 * dx + a21 * dy + a31) / denom),
                static_cast<float>((a12 * dx + a22 * dy + a32) / denom)};
    }

    static PerspectiveTransform square_to_quad(Point2f p0, Point2f p1, Point2f p2, Point2f p3);
    static PerspectiveTransform quad_to_square(Point2f p0, Point2f p1, Point2f p2, Point2f p3);
    static PerspectiveTransform quad_to_quad(Point2f s0, Point2f s1, Point2f s2, Point2f s3,
                                             Point2f d0, Point2f d1, Point2f d2, Point2f d3);
    PerspectiveTransform times(const PerspectiveTransform &other) const;
    PerspectiveTransform adjoint() const;
};

/**
 * @brief Samples a binary grid of size grid_w x grid_h from a BitMatrix using
 *        a transform mapping grid coordinates (x + 0.5, y + 0.5) to image coords.
 */
BitMatrix sample_grid(const BitMatrix &image, int32_t grid_w, int32_t grid_h,
                      const PerspectiveTransform &grid_to_image);

} // namespace barcode::twod

#endif // BARCODE_2D_PERSPECTIVE_TRANSFORM_HPP
