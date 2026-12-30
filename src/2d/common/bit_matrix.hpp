#ifndef BARCODE_2D_BIT_MATRIX_HPP
#define BARCODE_2D_BIT_MATRIX_HPP

#include <algorithm>
#include <cstdint>
#include <vector>

namespace barcode::twod {

struct Point2f {
    float x = 0.0f;
    float y = 0.0f;
};

class BitMatrix {
  public:
    BitMatrix() = default;
    BitMatrix(int32_t width, int32_t height)
        : width_(width > 0 ? width : 0), height_(height > 0 ? height : 0),
          bits_(static_cast<size_t>(width_) * static_cast<size_t>(height_), 0) {}

    int32_t width() const { return width_; }
    int32_t height() const { return height_; }
    bool empty() const { return width_ <= 0 || height_ <= 0; }

    void reset(int32_t width, int32_t height) {
        width_ = width > 0 ? width : 0;
        height_ = height > 0 ? height : 0;
        bits_.assign(static_cast<size_t>(width_) * static_cast<size_t>(height_), 0);
    }

    bool get(int32_t x, int32_t y) const {
        if (x < 0 || y < 0 || x >= width_ || y >= height_) {
            return false;
        }
        return bits_[static_cast<size_t>(y) * static_cast<size_t>(width_) +
                     static_cast<size_t>(x)] != 0;
    }

    void set(int32_t x, int32_t y, bool val = true) {
        if (x < 0 || y < 0 || x >= width_ || y >= height_) {
            return;
        }
        bits_[static_cast<size_t>(y) * static_cast<size_t>(width_) + static_cast<size_t>(x)] =
            val ? 1u : 0u;
    }

    void flip(int32_t x, int32_t y) {
        if (x < 0 || y < 0 || x >= width_ || y >= height_) {
            return;
        }
        auto &b =
            bits_[static_cast<size_t>(y) * static_cast<size_t>(width_) + static_cast<size_t>(x)];
        b = b ? 0u : 1u;
    }

    void invert_all() {
        for (auto &b : bits_) {
            b = b ? 0u : 1u;
        }
    }

    const uint8_t *row(int32_t y) const {
        return bits_.data() + static_cast<size_t>(y) * static_cast<size_t>(width_);
    }

    BitMatrix rotate_90_cw() const {
        BitMatrix out(height_, width_);
        for (int32_t y = 0; y < height_; ++y) {
            for (int32_t x = 0; x < width_; ++x) {
                if (get(x, y)) {
                    out.set(height_ - 1 - y, x, true);
                }
            }
        }
        return out;
    }

    BitMatrix mirror_x() const {
        BitMatrix out(width_, height_);
        for (int32_t y = 0; y < height_; ++y) {
            for (int32_t x = 0; x < width_; ++x) {
                if (get(x, y)) {
                    out.set(width_ - 1 - x, y, true);
                }
            }
        }
        return out;
    }

    BitMatrix transpose() const {
        BitMatrix out(height_, width_);
        for (int32_t y = 0; y < height_; ++y) {
            for (int32_t x = 0; x < width_; ++x) {
                if (get(x, y)) {
                    out.set(y, x, true);
                }
            }
        }
        return out;
    }

  private:
    int32_t width_ = 0;
    int32_t height_ = 0;
    std::vector<uint8_t> bits_; // 1 = dark/black module, 0 = light/white module
};

} // namespace barcode::twod

#endif // BARCODE_2D_BIT_MATRIX_HPP
