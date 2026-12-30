#include "adaptive_threshold.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

namespace barcode::twod {

void binarize_otsu_into(const GrayImageView &view, BitMatrix &out, bool invert) {
    if (!view.is_valid()) {
        out.reset(0, 0);
        return;
    }
    std::array<uint64_t, 256> hist{};
    for (int32_t y = 0; y < view.height; ++y) {
        const uint8_t *r = view.row(y);
        for (int32_t x = 0; x < view.width; ++x) {
            ++hist[r[x]];
        }
    }
    const double total = static_cast<double>(view.width) * static_cast<double>(view.height);
    double sum_all = 0.0;
    for (int i = 0; i < 256; ++i) {
        sum_all += static_cast<double>(i) * static_cast<double>(hist[static_cast<size_t>(i)]);
    }

    double sum_bg = 0.0;
    double w_bg = 0.0;
    double max_var = -1.0;
    int threshold = 128;

    for (int t = 0; t < 256; ++t) {
        w_bg += static_cast<double>(hist[static_cast<size_t>(t)]);
        if (w_bg == 0.0) {
            continue;
        }
        const double w_fg = total - w_bg;
        if (w_fg == 0.0) {
            break;
        }
        sum_bg += static_cast<double>(t) * static_cast<double>(hist[static_cast<size_t>(t)]);
        const double m_bg = sum_bg / w_bg;
        const double m_fg = (sum_all - sum_bg) / w_fg;
        const double diff = m_bg - m_fg;
        const double var = w_bg * w_fg * diff * diff;
        if (var > max_var) {
            max_var = var;
            threshold = t;
        }
    }

    out.reset(view.width, view.height);
    for (int32_t y = 0; y < view.height; ++y) {
        const uint8_t *r = view.row(y);
        for (int32_t x = 0; x < view.width; ++x) {
            const bool dark = invert ? (r[x] > threshold) : (r[x] <= threshold);
            if (dark) {
                out.set(x, y, true);
            }
        }
    }
}

BitMatrix binarize_otsu(const GrayImageView &view, bool invert) {
    BitMatrix out;
    binarize_otsu_into(view, out, invert);
    return out;
}

void binarize_adaptive_into(const GrayImageView &view, BitMatrix &out, bool invert,
                            int32_t block_size, int32_t bias) {
    if (!view.is_valid()) {
        out.reset(0, 0);
        return;
    }
    const int32_t w = view.width;
    const int32_t h = view.height;

    if (block_size <= 0) {
        const int32_t min_dim = std::min(w, h);
        block_size = std::max<int32_t>(15, std::min<int32_t>(65, (min_dim / 8) | 1));
    }
    if ((block_size & 1) == 0) {
        ++block_size;
    }
    const int32_t half = block_size / 2;

    // 1-padded integral image of size (h + 1) x (w + 1).
    // Use uint32_t when the maximum possible sum fits safely (saves 50% RAM & bandwidth).
    const size_t iw = static_cast<size_t>(w) + 1u;
    const size_t integral_elems = (static_cast<size_t>(h) + 1u) * iw;
    const bool fits_u32 =
        static_cast<uint64_t>(w) * static_cast<uint64_t>(h) * 255ull <= 0xFFFFFFFFull;

    // Global min/max to avoid turning flat uniform regions into speckle noise
    uint8_t gmin = 255;
    uint8_t gmax = 0;
    for (int32_t y = 0; y < h; ++y) {
        const uint8_t *src = view.row(y);
        for (int32_t x = 0; x < w; ++x) {
            gmin = std::min(gmin, src[x]);
            gmax = std::max(gmax, src[x]);
        }
    }
    const int32_t global_mid = (static_cast<int32_t>(gmin) + static_cast<int32_t>(gmax)) / 2;
    const int32_t low_contrast = (gmax - gmin) < 24;
    if (low_contrast) {
        binarize_otsu_into(view, out, invert);
        return;
    }

    out.reset(w, h);
    if (fits_u32) {
        thread_local std::vector<uint32_t> integral32;
        integral32.assign(integral_elems, 0u);
        for (int32_t y = 0; y < h; ++y) {
            const uint8_t *src = view.row(y);
            uint32_t row_sum = 0;
            uint32_t *cur = integral32.data() + static_cast<size_t>(y + 1) * iw;
            const uint32_t *prev = integral32.data() + static_cast<size_t>(y) * iw;
            for (int32_t x = 0; x < w; ++x) {
                row_sum += src[x];
                cur[x + 1] = prev[x + 1] + row_sum;
            }
        }
        for (int32_t y = 0; y < h; ++y) {
            const int32_t y0 = std::max<int32_t>(0, y - half);
            const int32_t y1 = std::min<int32_t>(h, y + half + 1);
            const uint32_t *r0 = integral32.data() + static_cast<size_t>(y0) * iw;
            const uint32_t *r1 = integral32.data() + static_cast<size_t>(y1) * iw;
            const uint8_t *src = view.row(y);
            for (int32_t x = 0; x < w; ++x) {
                const int32_t x0 = std::max<int32_t>(0, x - half);
                const int32_t x1 = std::min<int32_t>(w, x + half + 1);
                const uint32_t sum = r1[x1] - r0[x1] - r1[x0] + r0[x0];
                const uint32_t count =
                    static_cast<uint32_t>(x1 - x0) * static_cast<uint32_t>(y1 - y0);
                const int32_t mean = static_cast<int32_t>(sum / count);
                if (invert) {
                    const int32_t thresh = mean + bias;
                    if (src[x] > thresh && src[x] > global_mid - 40) {
                        out.set(x, y, true);
                    }
                } else {
                    const int32_t thresh = mean - bias;
                    if (src[x] < thresh && src[x] < global_mid + 40) {
                        out.set(x, y, true);
                    }
                }
            }
        }
    } else {
        std::vector<uint64_t> integral(integral_elems, 0u);
        for (int32_t y = 0; y < h; ++y) {
            const uint8_t *src = view.row(y);
            uint64_t row_sum = 0;
            uint64_t *cur = integral.data() + static_cast<size_t>(y + 1) * iw;
            const uint64_t *prev = integral.data() + static_cast<size_t>(y) * iw;
            for (int32_t x = 0; x < w; ++x) {
                row_sum += src[x];
                cur[x + 1] = prev[x + 1] + row_sum;
            }
        }
        for (int32_t y = 0; y < h; ++y) {
            const int32_t y0 = std::max<int32_t>(0, y - half);
            const int32_t y1 = std::min<int32_t>(h, y + half + 1);
            const uint64_t *r0 = integral.data() + static_cast<size_t>(y0) * iw;
            const uint64_t *r1 = integral.data() + static_cast<size_t>(y1) * iw;
            const uint8_t *src = view.row(y);
            for (int32_t x = 0; x < w; ++x) {
                const int32_t x0 = std::max<int32_t>(0, x - half);
                const int32_t x1 = std::min<int32_t>(w, x + half + 1);
                const uint64_t sum = r1[x1] - r0[x1] - r1[x0] + r0[x0];
                const uint64_t count =
                    static_cast<uint64_t>(x1 - x0) * static_cast<uint64_t>(y1 - y0);
                const int32_t mean = static_cast<int32_t>(sum / count);
                if (invert) {
                    const int32_t thresh = mean + bias;
                    if (src[x] > thresh && src[x] > global_mid - 40) {
                        out.set(x, y, true);
                    }
                } else {
                    const int32_t thresh = mean - bias;
                    if (src[x] < thresh && src[x] < global_mid + 40) {
                        out.set(x, y, true);
                    }
                }
            }
        }
    }
}

BitMatrix binarize_adaptive(const GrayImageView &view, bool invert, int32_t block_size,
                            int32_t bias) {
    BitMatrix out;
    binarize_adaptive_into(view, out, invert, block_size, bias);
    return out;
}

void morphological_close_3x3_into(const BitMatrix &src, BitMatrix &tmp, BitMatrix &dst) {
    if (src.empty()) {
        tmp.reset(0, 0);
        dst.reset(0, 0);
        return;
    }
    const int32_t w = src.width();
    const int32_t h = src.height();
    tmp.reset(w, h);
    dst.reset(w, h);

    // 3x3 dilation: dark if any pixel in the 3x3 neighborhood is dark
    for (int32_t y = 0; y < h; ++y) {
        const int32_t y0 = std::max<int32_t>(0, y - 1);
        const int32_t y1 = std::min<int32_t>(h - 1, y + 1);
        for (int32_t x = 0; x < w; ++x) {
            const int32_t x0 = std::max<int32_t>(0, x - 1);
            const int32_t x1 = std::min<int32_t>(w - 1, x + 1);
            bool any_dark = false;
            for (int32_t ny = y0; ny <= y1 && !any_dark; ++ny) {
                const uint8_t *r = src.row(ny);
                for (int32_t nx = x0; nx <= x1; ++nx) {
                    if (r[nx] != 0) {
                        any_dark = true;
                        break;
                    }
                }
            }
            if (any_dark) {
                tmp.set(x, y, true);
            }
        }
    }

    // 3x3 erosion: dark if all in-bounds pixels in the 3x3 neighborhood are dark
    for (int32_t y = 0; y < h; ++y) {
        const int32_t y0 = std::max<int32_t>(0, y - 1);
        const int32_t y1 = std::min<int32_t>(h - 1, y + 1);
        for (int32_t x = 0; x < w; ++x) {
            const int32_t x0 = std::max<int32_t>(0, x - 1);
            const int32_t x1 = std::min<int32_t>(w - 1, x + 1);
            bool all_dark = true;
            for (int32_t ny = y0; ny <= y1 && all_dark; ++ny) {
                const uint8_t *r = tmp.row(ny);
                for (int32_t nx = x0; nx <= x1; ++nx) {
                    if (r[nx] == 0) {
                        all_dark = false;
                        break;
                    }
                }
            }
            if (all_dark) {
                dst.set(x, y, true);
            }
        }
    }
}

} // namespace barcode::twod
