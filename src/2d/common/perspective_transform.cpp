#include "perspective_transform.hpp"

#include <cmath>

namespace barcode::twod {

PerspectiveTransform PerspectiveTransform::square_to_quad(Point2f p0, Point2f p1, Point2f p2,
                                                          Point2f p3) {
    PerspectiveTransform t;
    const double dx3 = static_cast<double>(p0.x - p1.x + p2.x - p3.x);
    const double dy3 = static_cast<double>(p0.y - p1.y + p2.y - p3.y);
    if (std::fabs(dx3) < 1e-12 && std::fabs(dy3) < 1e-12) {
        // Affine case
        t.a11 = p1.x - p0.x;
        t.a21 = p2.x - p1.x;
        t.a31 = p0.x;
        t.a12 = p1.y - p0.y;
        t.a22 = p2.y - p1.y;
        t.a32 = p0.y;
        t.a13 = 0.0;
        t.a23 = 0.0;
        t.a33 = 1.0;
        t.valid = true;
        return t;
    }
    const double dx1 = static_cast<double>(p1.x - p2.x);
    const double dx2 = static_cast<double>(p3.x - p2.x);
    const double dy1 = static_cast<double>(p1.y - p2.y);
    const double dy2 = static_cast<double>(p3.y - p2.y);
    const double denom = dx1 * dy2 - dx2 * dy1;
    if (std::fabs(denom) < 1e-12) {
        return {};
    }
    const double a13 = (dx3 * dy2 - dx2 * dy3) / denom;
    const double a23 = (dx1 * dy3 - dx3 * dy1) / denom;
    t.a11 = static_cast<double>(p1.x - p0.x) + a13 * p1.x;
    t.a21 = static_cast<double>(p3.x - p0.x) + a23 * p3.x;
    t.a31 = p0.x;
    t.a12 = static_cast<double>(p1.y - p0.y) + a13 * p1.y;
    t.a22 = static_cast<double>(p3.y - p0.y) + a23 * p3.y;
    t.a32 = p0.y;
    t.a13 = a13;
    t.a23 = a23;
    t.a33 = 1.0;
    t.valid = true;
    return t;
}

PerspectiveTransform PerspectiveTransform::adjoint() const {
    PerspectiveTransform adj;
    adj.a11 = a22 * a33 - a23 * a32;
    adj.a21 = a23 * a31 - a21 * a33;
    adj.a31 = a21 * a32 - a22 * a31;
    adj.a12 = a13 * a32 - a12 * a33;
    adj.a22 = a11 * a33 - a13 * a31;
    adj.a32 = a12 * a31 - a11 * a32;
    adj.a13 = a12 * a23 - a13 * a22;
    adj.a23 = a13 * a21 - a11 * a23;
    adj.a33 = a11 * a22 - a12 * a21;
    adj.valid = valid;
    return adj;
}

PerspectiveTransform PerspectiveTransform::quad_to_square(Point2f p0, Point2f p1, Point2f p2,
                                                          Point2f p3) {
    return square_to_quad(p0, p1, p2, p3).adjoint();
}

PerspectiveTransform PerspectiveTransform::times(const PerspectiveTransform &other) const {
    if (!valid || !other.valid) {
        return {};
    }
    PerspectiveTransform r;
    r.a11 = a11 * other.a11 + a21 * other.a12 + a31 * other.a13;
    r.a21 = a11 * other.a21 + a21 * other.a22 + a31 * other.a23;
    r.a31 = a11 * other.a31 + a21 * other.a32 + a31 * other.a33;
    r.a12 = a12 * other.a11 + a22 * other.a12 + a32 * other.a13;
    r.a22 = a12 * other.a21 + a22 * other.a22 + a32 * other.a23;
    r.a32 = a12 * other.a31 + a22 * other.a32 + a32 * other.a33;
    r.a13 = a13 * other.a11 + a23 * other.a12 + a33 * other.a13;
    r.a23 = a13 * other.a21 + a23 * other.a22 + a33 * other.a23;
    r.a33 = a13 * other.a31 + a23 * other.a32 + a33 * other.a33;
    r.valid = true;
    return r;
}

PerspectiveTransform PerspectiveTransform::quad_to_quad(Point2f s0, Point2f s1, Point2f s2,
                                                        Point2f s3, Point2f d0, Point2f d1,
                                                        Point2f d2, Point2f d3) {
    const auto q2s = quad_to_square(s0, s1, s2, s3);
    const auto s2q = square_to_quad(d0, d1, d2, d3);
    return s2q.times(q2s);
}

BitMatrix sample_grid(const BitMatrix &image, int32_t grid_w, int32_t grid_h,
                      const PerspectiveTransform &grid_to_image) {
    if (image.empty() || grid_w <= 0 || grid_h <= 0 || !grid_to_image.valid) {
        return {};
    }
    BitMatrix out(grid_w, grid_h);
    const int32_t img_w = image.width();
    const int32_t img_h = image.height();
    for (int32_t y = 0; y < grid_h; ++y) {
        const float fy = static_cast<float>(y) + 0.5f;
        for (int32_t x = 0; x < grid_w; ++x) {
            const float fx = static_cast<float>(x) + 0.5f;
            const Point2f pt = grid_to_image.transform(fx, fy);
            const int32_t ix = static_cast<int32_t>(std::floor(pt.x));
            const int32_t iy = static_cast<int32_t>(std::floor(pt.y));
            if (ix < 0 || iy < 0 || ix >= img_w || iy >= img_h) {
                return {};
            }
            if (image.get(ix, iy)) {
                out.set(x, y, true);
            }
        }
    }
    return out;
}

} // namespace barcode::twod
