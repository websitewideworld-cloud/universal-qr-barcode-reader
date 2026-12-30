#include "gray_image.hpp"

#include <algorithm>
#include <cmath>

namespace barcode {

bool convert_to_gray(const uint8_t *pixels, int32_t width, int32_t height, int32_t row_stride,
                     barcode_pixel_format_t format, std::vector<uint8_t> &out_storage,
                     GrayImageView &out_view) {
    if (!pixels || width <= 0 || height <= 0) {
        return false;
    }

    if (format == BARCODE_PIXEL_FORMAT_GRAY8) {
        if (row_stride < width) {
            return false;
        }
        out_view.data = pixels;
        out_view.width = width;
        out_view.height = height;
        out_view.stride = row_stride;
        return true;
    }

    int32_t bpp = 0;
    int r_idx = 0, g_idx = 1, b_idx = 2;
    switch (format) {
    case BARCODE_PIXEL_FORMAT_RGB888:
        bpp = 3;
        break;
    case BARCODE_PIXEL_FORMAT_RGBA8888:
        bpp = 4;
        break;
    case BARCODE_PIXEL_FORMAT_BGR888:
        bpp = 3;
        r_idx = 2;
        b_idx = 0;
        break;
    case BARCODE_PIXEL_FORMAT_BGRA8888:
        bpp = 4;
        r_idx = 2;
        b_idx = 0;
        break;
    default:
        return false;
    }

    if (static_cast<int64_t>(row_stride) <
        static_cast<int64_t>(width) * static_cast<int64_t>(bpp)) {
        return false;
    }

    const size_t total_pixels = static_cast<size_t>(width) * static_cast<size_t>(height);
    constexpr size_t kMaxPixels = 64u * 1024u * 1024u;
    if (total_pixels == 0 || total_pixels > kMaxPixels) {
        return false;
    }

    out_storage.resize(total_pixels);
    for (int32_t y = 0; y < height; ++y) {
        const uint8_t *src_row = pixels + static_cast<size_t>(y) * static_cast<size_t>(row_stride);
        uint8_t *dst_row = out_storage.data() + static_cast<size_t>(y) * static_cast<size_t>(width);
        for (int32_t x = 0; x < width; ++x) {
            const uint8_t *px = src_row + static_cast<size_t>(x) * static_cast<size_t>(bpp);
            uint32_t gray = (77u * px[r_idx] + 150u * px[g_idx] + 29u * px[b_idx] + 128u) >> 8;
            dst_row[x] = static_cast<uint8_t>(gray);
        }
    }

    out_view.data = out_storage.data();
    out_view.width = width;
    out_view.height = height;
    out_view.stride = width;
    return true;
}

GrayImageView make_rotated_90(const GrayImageView &src, std::vector<uint8_t> &out_buf) {
    if (!src.is_valid()) {
        return {};
    }
    const int32_t nw = src.height;
    const int32_t nh = src.width;
    out_buf.resize(static_cast<size_t>(nw) * static_cast<size_t>(nh));
    for (int32_t y = 0; y < src.height; ++y) {
        const uint8_t *srow = src.row(y);
        const int32_t dx = src.height - 1 - y;
        for (int32_t x = 0; x < src.width; ++x) {
            out_buf[static_cast<size_t>(x) * static_cast<size_t>(nw) + static_cast<size_t>(dx)] =
                srow[x];
        }
    }
    return GrayImageView{out_buf.data(), nw, nh, nw};
}

GrayImageView make_rotated_180(const GrayImageView &src, std::vector<uint8_t> &out_buf) {
    if (!src.is_valid()) {
        return {};
    }
    out_buf.resize(static_cast<size_t>(src.width) * static_cast<size_t>(src.height));
    for (int32_t y = 0; y < src.height; ++y) {
        const uint8_t *srow = src.row(src.height - 1 - y);
        uint8_t *drow = out_buf.data() + static_cast<size_t>(y) * static_cast<size_t>(src.width);
        for (int32_t x = 0; x < src.width; ++x) {
            drow[x] = srow[src.width - 1 - x];
        }
    }
    return GrayImageView{out_buf.data(), src.width, src.height, src.width};
}

GrayImageView make_rotated_270(const GrayImageView &src, std::vector<uint8_t> &out_buf) {
    if (!src.is_valid()) {
        return {};
    }
    const int32_t nw = src.height;
    const int32_t nh = src.width;
    out_buf.resize(static_cast<size_t>(nw) * static_cast<size_t>(nh));
    for (int32_t y = 0; y < src.height; ++y) {
        const uint8_t *srow = src.row(y);
        for (int32_t x = 0; x < src.width; ++x) {
            const int32_t dy = src.width - 1 - x;
            out_buf[static_cast<size_t>(dy) * static_cast<size_t>(nw) + static_cast<size_t>(y)] =
                srow[x];
        }
    }
    return GrayImageView{out_buf.data(), nw, nh, nw};
}

GrayImageView make_inverted(const GrayImageView &src, std::vector<uint8_t> &out_buf) {
    if (!src.is_valid()) {
        return {};
    }
    out_buf.resize(static_cast<size_t>(src.width) * static_cast<size_t>(src.height));
    for (int32_t y = 0; y < src.height; ++y) {
        const uint8_t *srow = src.row(y);
        uint8_t *drow = out_buf.data() + static_cast<size_t>(y) * static_cast<size_t>(src.width);
        for (int32_t x = 0; x < src.width; ++x) {
            drow[x] = static_cast<uint8_t>(255u - srow[x]);
        }
    }
    return GrayImageView{out_buf.data(), src.width, src.height, src.width};
}

bool has_sufficient_contrast(const GrayImageView &src, int32_t min_range) {
    if (!src.is_valid()) {
        return false;
    }
    if (min_range <= 0) {
        return true;
    }
    uint8_t min_v = 255;
    uint8_t max_v = 0;
    for (int32_t y = 0; y < src.height; ++y) {
        const uint8_t *srow = src.row(y);
        for (int32_t x = 0; x < src.width; ++x) {
            const uint8_t v = srow[x];
            if (v < min_v) {
                min_v = v;
            }
            if (v > max_v) {
                max_v = v;
            }
            if (static_cast<int32_t>(max_v) - static_cast<int32_t>(min_v) > min_range) {
                return true;
            }
        }
    }
    return false;
}

GrayImageView make_downscaled(const GrayImageView &src, int32_t factor,
                              std::vector<uint8_t> &out_buf) {
    if (!src.is_valid() || factor < 2 || factor > 8) {
        return {};
    }
    const int32_t nw = src.width / factor;
    const int32_t nh = src.height / factor;
    if (nw <= 0 || nh <= 0) {
        return {};
    }
    const uint32_t area = static_cast<uint32_t>(factor) * static_cast<uint32_t>(factor);
    out_buf.resize(static_cast<size_t>(nw) * static_cast<size_t>(nh));
    for (int32_t dy = 0; dy < nh; ++dy) {
        uint8_t *drow = out_buf.data() + static_cast<size_t>(dy) * static_cast<size_t>(nw);
        const int32_t sy0 = dy * factor;
        for (int32_t dx = 0; dx < nw; ++dx) {
            const int32_t sx0 = dx * factor;
            uint32_t sum = 0;
            for (int32_t ky = 0; ky < factor; ++ky) {
                const uint8_t *srow = src.row(sy0 + ky);
                for (int32_t kx = 0; kx < factor; ++kx) {
                    sum += srow[sx0 + kx];
                }
            }
            drow[dx] = static_cast<uint8_t>((sum + area / 2u) / area);
        }
    }
    return GrayImageView{out_buf.data(), nw, nh, nw};
}

std::vector<float> estimate_skew_angles(const GrayImageView &src) {
    std::vector<float> candidates;
    if (!src.is_valid() || src.width < 16 || src.height < 16) {
        return candidates;
    }

    static constexpr float kAngles[] = {-15.0f, -12.0f, -9.0f, -6.0f, -4.0f, -2.0f, -1.0f,
                                        1.0f,   2.0f,   4.0f,  6.0f,  9.0f,  12.0f, 15.0f};
    const int32_t step_x = std::max<int32_t>(1, src.width / 128);
    const int32_t step_y = std::max<int32_t>(1, src.height / 24);
    const float cx = 0.5f * static_cast<float>(src.width - 1);
    const float cy = 0.5f * static_cast<float>(src.height - 1);
    const int32_t bins = std::max<int32_t>(16, std::min<int32_t>(512, src.width));

    struct ScoredAngle {
        float angle;
        double score;
    };
    std::vector<ScoredAngle> scored;
    std::vector<int32_t> sum_bins(static_cast<size_t>(bins), 0);
    std::vector<int32_t> cnt_bins(static_cast<size_t>(bins), 0);

    double score_0 = 0.0;
    auto eval_angle = [&](float ang) -> double {
        const float rad = ang * 0.017453292519943295f;
        const float ca = std::cos(rad);
        const float sa = std::sin(rad);

        double horiz_energy = 0.0;
        std::fill(sum_bins.begin(), sum_bins.end(), 0);
        std::fill(cnt_bins.begin(), cnt_bins.end(), 0);
        for (int32_t y = 0; y < src.height; y += step_y) {
            const uint8_t *row = src.row(y);
            const float dy = static_cast<float>(y) - cy;
            for (int32_t x = 0; x < src.width; x += step_x) {
                const float dx = static_cast<float>(x) - cx;
                const float rx = dx * ca + dy * sa + cx;
                const int32_t b = static_cast<int32_t>(rx * static_cast<float>(bins) /
                                                       static_cast<float>(src.width));
                if (b >= 0 && b < bins) {
                    const size_t bu = static_cast<size_t>(b);
                    sum_bins[bu] += row[x];
                    cnt_bins[bu] += 1;
                }
            }
        }
        double prev_mean = -1.0;
        for (int32_t b = 0; b < bins; ++b) {
            const size_t bu = static_cast<size_t>(b);
            if (cnt_bins[bu] > 0) {
                double m = static_cast<double>(sum_bins[bu]) / static_cast<double>(cnt_bins[bu]);
                if (prev_mean >= 0.0) {
                    double d = m - prev_mean;
                    horiz_energy += d * d;
                }
                prev_mean = m;
            }
        }
        return horiz_energy;
    };

    score_0 = eval_angle(0.0f);

    for (float ang : kAngles) {
        scored.push_back(ScoredAngle{ang, eval_angle(ang)});
    }

    std::sort(scored.begin(), scored.end(),
              [](const ScoredAngle &a, const ScoredAngle &b) { return a.score > b.score; });

    for (size_t i = 0; i < std::min<size_t>(3, scored.size()); ++i) {
        if (scored[i].score > score_0 * 1.005) {
            candidates.push_back(scored[i].angle);
        }
    }
    return candidates;
}

GrayImageView make_rotated_angle(const GrayImageView &src, float angle_deg,
                                 std::vector<uint8_t> &out_buf, uint8_t fill_val) {
    if (!src.is_valid() || src.width > 4096 || src.height > 4096) {
        return {};
    }
    const float rad = angle_deg * 0.017453292519943295f;
    const float ca = std::cos(rad);
    const float sa = std::sin(rad);
    const float scx = 0.5f * static_cast<float>(src.width - 1);
    const float scy = 0.5f * static_cast<float>(src.height - 1);

    const int32_t nw =
        static_cast<int32_t>(std::ceil(std::abs(src.width * ca) + std::abs(src.height * sa))) + 2;
    const int32_t nh =
        static_cast<int32_t>(std::ceil(std::abs(src.width * sa) + std::abs(src.height * ca))) + 2;
    if (nw <= 0 || nh <= 0 || nw > 4608 || nh > 4608) {
        return {};
    }
    out_buf.assign(static_cast<size_t>(nw) * static_cast<size_t>(nh), fill_val);
    const float dcx = 0.5f * static_cast<float>(nw - 1);
    const float dcy = 0.5f * static_cast<float>(nh - 1);

    for (int32_t y = 0; y < nh; ++y) {
        const float dy = static_cast<float>(y) - dcy;
        uint8_t *drow = out_buf.data() + static_cast<size_t>(y) * static_cast<size_t>(nw);
        for (int32_t x = 0; x < nw; ++x) {
            const float dx = static_cast<float>(x) - dcx;
            const float sx = dx * ca + dy * sa + scx;
            const float sy = -dx * sa + dy * ca + scy;
            const int32_t x0 = static_cast<int32_t>(std::floor(sx));
            const int32_t y0 = static_cast<int32_t>(std::floor(sy));
            if (x0 >= 0 && x0 + 1 < src.width && y0 >= 0 && y0 + 1 < src.height) {
                const float fx = sx - static_cast<float>(x0);
                const float fy = sy - static_cast<float>(y0);
                const uint8_t *r0 = src.row(y0);
                const uint8_t *r1 = src.row(y0 + 1);
                const float v0 =
                    static_cast<float>(r0[x0]) * (1.0f - fx) + static_cast<float>(r0[x0 + 1]) * fx;
                const float v1 =
                    static_cast<float>(r1[x0]) * (1.0f - fx) + static_cast<float>(r1[x0 + 1]) * fx;
                const int32_t val = static_cast<int32_t>(std::lround(v0 * (1.0f - fy) + v1 * fy));
                drow[x] = static_cast<uint8_t>(std::max<int32_t>(0, std::min<int32_t>(255, val)));
            }
        }
    }
    return GrayImageView{out_buf.data(), nw, nh, nw};
}

bool try_strip_outer_border(const GrayImageView &src, GrayImageView &out_cropped) {
    if (!src.is_valid() || src.width < 24 || src.height < 24) {
        return false;
    }

    auto is_border_row = [&](int32_t y) -> bool {
        const uint8_t *row = src.row(y);
        int32_t dark = 0;
        for (int32_t x = 0; x < src.width; ++x) {
            if (row[x] < 128) {
                ++dark;
            }
        }
        return dark * 10 >= src.width * 7;
    };
    auto is_border_col = [&](int32_t x) -> bool {
        int32_t dark = 0;
        for (int32_t y = 0; y < src.height; ++y) {
            if (src.row(y)[x] < 128) {
                ++dark;
            }
        }
        return dark * 10 >= src.height * 7;
    };

    const int32_t max_trim = std::min<int32_t>(12, std::min(src.width, src.height) / 6);
    int32_t top = 0;
    int32_t bot = src.height - 1;
    int32_t left = 0;
    int32_t right = src.width - 1;

    bool has_top = false;
    bool has_bot = false;
    bool has_left = false;
    bool has_right = false;

    int32_t scan_top = 0;
    while (scan_top < max_trim && !is_border_row(scan_top)) {
        ++scan_top;
    }
    if (scan_top < max_trim) {
        while (scan_top < max_trim && is_border_row(scan_top)) {
            ++scan_top;
        }
        top = scan_top;
        has_top = true;
    }

    int32_t scan_bot = src.height - 1;
    while (src.height - 1 - scan_bot < max_trim && !is_border_row(scan_bot)) {
        --scan_bot;
    }
    if (src.height - 1 - scan_bot < max_trim) {
        while (src.height - 1 - scan_bot < max_trim && is_border_row(scan_bot)) {
            --scan_bot;
        }
        bot = scan_bot;
        has_bot = true;
    }

    int32_t scan_left = 0;
    while (scan_left < max_trim && !is_border_col(scan_left)) {
        ++scan_left;
    }
    if (scan_left < max_trim) {
        while (scan_left < max_trim && is_border_col(scan_left)) {
            ++scan_left;
        }
        left = scan_left;
        has_left = true;
    }

    int32_t scan_right = src.width - 1;
    while (src.width - 1 - scan_right < max_trim && !is_border_col(scan_right)) {
        --scan_right;
    }
    if (src.width - 1 - scan_right < max_trim) {
        while (src.width - 1 - scan_right < max_trim && is_border_col(scan_right)) {
            --scan_right;
        }
        right = scan_right;
        has_right = true;
    }

    // Only treat as decorative enclosing frame if both top & bottom horizontal rules
    // (or >= 3 enclosing border sides) are detected
    const bool found_border = (has_top && has_bot) && (has_left || has_right);
    if (!found_border || right - left + 1 < 12 || bot - top + 1 < 8) {
        return false;
    }

    out_cropped.data = src.data + static_cast<size_t>(top) * static_cast<size_t>(src.stride) + left;
    out_cropped.width = right - left + 1;
    out_cropped.height = bot - top + 1;
    out_cropped.stride = src.stride;
    return true;
}

} // namespace barcode
