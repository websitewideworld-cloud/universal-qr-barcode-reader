#include "scanline.hpp"

#include <algorithm>
#include <vector>

namespace barcode {
namespace {

inline uint8_t median3(uint8_t a, uint8_t b, uint8_t c) {
    return std::max(std::min(a, b), std::min(std::max(a, b), c));
}

inline void push_run(std::vector<int32_t> &runs, bool is_bar, bool &cur_bar, int32_t &run_len,
                     bool first_sample, bool &out_starts_with_bar) {
    if (first_sample) {
        cur_bar = is_bar;
        out_starts_with_bar = is_bar;
        run_len = 1;
        return;
    }
    if (is_bar == cur_bar) {
        ++run_len;
    } else {
        runs.push_back(run_len);
        cur_bar = is_bar;
        run_len = 1;
    }
}

struct ScanlineScratch {
    std::vector<uint8_t> work;
    std::vector<int32_t> blk_thr;
    std::vector<int32_t> blk_cx;
    std::vector<int32_t> left_thr;
    std::vector<int32_t> right_thr;
};

} // namespace

void extract_run_lengths(const uint8_t *row, int32_t width, std::vector<int32_t> &out_runs,
                         bool &out_starts_with_bar) {
    extract_run_lengths_mode(row, width, ScanlineMode::GlobalMidpoint, false, out_runs,
                             out_starts_with_bar);
}

void extract_run_lengths_mode(const uint8_t *row, int32_t width, ScanlineMode mode, bool invert,
                              std::vector<int32_t> &out_runs, bool &out_starts_with_bar) {
    out_runs.clear();
    out_starts_with_bar = false;
    if (!row || width <= 0) {
        return;
    }

    uint8_t min_val = 255;
    uint8_t max_val = 0;
    for (int32_t x = 0; x < width; ++x) {
        const uint8_t v = invert ? static_cast<uint8_t>(255u - row[x]) : row[x];
        if (v < min_val)
            min_val = v;
        if (v > max_val)
            max_val = v;
    }

    const int32_t global_range = static_cast<int32_t>(max_val) - static_cast<int32_t>(min_val);
    if (global_range < 14) {
        return;
    }

    if (mode == ScanlineMode::GlobalMidpoint) {
        const uint8_t threshold = static_cast<uint8_t>(
            (static_cast<int32_t>(min_val) + static_cast<int32_t>(max_val)) / 2);
        bool cur_bar = false;
        int32_t run_len = 0;
        for (int32_t x = 0; x < width; ++x) {
            const uint8_t v = invert ? static_cast<uint8_t>(255u - row[x]) : row[x];
            push_run(out_runs, v < threshold, cur_bar, run_len, x == 0, out_starts_with_bar);
        }
        out_runs.push_back(run_len);
        return;
    }

    // Reuse per-thread scratch buffers to avoid heap churn across scanlines
    thread_local ScanlineScratch scratch;

    // Prepare filtered/pre-processed intensities for adaptive & subpixel modes
    auto &work = scratch.work;
    work.resize(static_cast<size_t>(width));
    if (mode == ScanlineMode::LocalAdaptiveMedian3) {
        for (int32_t x = 0; x < width; ++x) {
            const uint8_t a = row[x > 0 ? x - 1 : 0];
            const uint8_t b = row[x];
            const uint8_t c = row[x + 1 < width ? x + 1 : width - 1];
            const uint8_t m = median3(a, b, c);
            work[static_cast<size_t>(x)] = invert ? static_cast<uint8_t>(255u - m) : m;
        }
    } else if (mode == ScanlineMode::Subpixel4xSharpen) {
        for (int32_t x = 0; x < width; ++x) {
            const int32_t pm2 = row[x >= 2 ? x - 2 : 0];
            const int32_t pm1 = row[x >= 1 ? x - 1 : 0];
            const int32_t p0 = row[x];
            const int32_t pp1 = row[x + 1 < width ? x + 1 : width - 1];
            const int32_t pp2 = row[x + 2 < width ? x + 2 : width - 1];
            // 5-tap 1D deconvolution recovers narrow bars/spaces merged by motion or defocus blur
            const int32_t avg5 = (pm2 + pm1 + p0 + pp1 + pp2) / 5;
            int32_t sharp = p0 + 2 * (p0 - avg5);
            sharp = std::max<int32_t>(0, std::min<int32_t>(255, sharp));
            uint8_t v = static_cast<uint8_t>(sharp);
            work[static_cast<size_t>(x)] = invert ? static_cast<uint8_t>(255u - v) : v;
        }
    } else {
        for (int32_t x = 0; x < width; ++x) {
            work[static_cast<size_t>(x)] = invert ? static_cast<uint8_t>(255u - row[x]) : row[x];
        }
    }

    // Piecewise local extrema thresholding with propagation across uniform quiet zones
    const int32_t bw = std::max<int32_t>(12, std::min<int32_t>(32, width / 14));
    const int32_t nb = std::max<int32_t>(1, (width + bw - 1) / bw);
    const int32_t active_thresh = std::max<int32_t>(14, global_range / 4);

    auto &blk_thr = scratch.blk_thr;
    blk_thr.assign(static_cast<size_t>(nb), -1);
    auto &blk_cx = scratch.blk_cx;
    blk_cx.assign(static_cast<size_t>(nb), 0);
    bool any_active = false;

    for (int32_t b = 0; b < nb; ++b) {
        const int32_t x0 = b * bw;
        const int32_t x1 = std::min(width, x0 + bw);
        blk_cx[static_cast<size_t>(b)] = (x0 + x1) / 2;
        uint8_t bmin = 255;
        uint8_t bmax = 0;
        for (int32_t x = x0; x < x1; ++x) {
            const uint8_t v = work[static_cast<size_t>(x)];
            bmin = std::min(bmin, v);
            bmax = std::max(bmax, v);
        }
        if (static_cast<int32_t>(bmax) - static_cast<int32_t>(bmin) >= active_thresh) {
            blk_thr[static_cast<size_t>(b)] =
                (static_cast<int32_t>(bmin) + static_cast<int32_t>(bmax)) / 2;
            any_active = true;
        }
    }

    if (!any_active) {
        const int32_t gmid = (static_cast<int32_t>(min_val) + static_cast<int32_t>(max_val)) / 2;
        std::fill(blk_thr.begin(), blk_thr.end(), gmid);
    } else {
        auto &left_thr = scratch.left_thr;
        left_thr.assign(static_cast<size_t>(nb), -1);
        auto &right_thr = scratch.right_thr;
        right_thr.assign(static_cast<size_t>(nb), -1);
        int32_t last = -1;
        for (int32_t b = 0; b < nb; ++b) {
            if (blk_thr[static_cast<size_t>(b)] >= 0) {
                last = blk_thr[static_cast<size_t>(b)];
            }
            left_thr[static_cast<size_t>(b)] = last;
        }
        last = -1;
        for (int32_t b = nb - 1; b >= 0; --b) {
            if (blk_thr[static_cast<size_t>(b)] >= 0) {
                last = blk_thr[static_cast<size_t>(b)];
            }
            right_thr[static_cast<size_t>(b)] = last;
        }
        for (int32_t b = 0; b < nb; ++b) {
            const size_t idx = static_cast<size_t>(b);
            if (blk_thr[idx] < 0) {
                if (left_thr[idx] >= 0 && right_thr[idx] >= 0) {
                    blk_thr[idx] = (left_thr[idx] + right_thr[idx]) / 2;
                } else {
                    blk_thr[idx] = (left_thr[idx] >= 0) ? left_thr[idx] : right_thr[idx];
                }
            }
        }
    }

    auto threshold_at = [&](int32_t x) -> int32_t {
        if (nb == 1 || x <= blk_cx[0]) {
            return blk_thr[0];
        }
        if (x >= blk_cx[static_cast<size_t>(nb - 1)]) {
            return blk_thr[static_cast<size_t>(nb - 1)];
        }
        int32_t b = std::min<int32_t>(nb - 2, x / bw);
        while (b + 1 < nb - 1 && x > blk_cx[static_cast<size_t>(b + 1)]) {
            ++b;
        }
        while (b > 0 && x < blk_cx[static_cast<size_t>(b)]) {
            --b;
        }
        const int32_t c0 = blk_cx[static_cast<size_t>(b)];
        const int32_t c1 = blk_cx[static_cast<size_t>(b + 1)];
        if (c1 <= c0) {
            return blk_thr[static_cast<size_t>(b)];
        }
        const int32_t t0 = blk_thr[static_cast<size_t>(b)];
        const int32_t t1 = blk_thr[static_cast<size_t>(b + 1)];
        return t0 + ((t1 - t0) * (x - c0)) / (c1 - c0);
    };

    bool cur_bar = false;
    int32_t run_len = 0;
    if (mode == ScanlineMode::Subpixel4xSharpen) {
        bool first = true;
        for (int32_t x = 0; x + 1 < width; ++x) {
            const int32_t v0 = work[static_cast<size_t>(x)];
            const int32_t v1 = work[static_cast<size_t>(x + 1)];
            const int32_t thr4 = threshold_at(x) * 4;
            for (int32_t k = 0; k < 4; ++k) {
                const int32_t interp4 = v0 * (4 - k) + v1 * k;
                push_run(out_runs, interp4 < thr4, cur_bar, run_len, first, out_starts_with_bar);
                first = false;
            }
        }
        const int32_t last_thr = threshold_at(width - 1);
        const bool last_bar = work[static_cast<size_t>(width - 1)] < last_thr;
        for (int32_t k = 0; k < 4; ++k) {
            push_run(out_runs, last_bar, cur_bar, run_len, first, out_starts_with_bar);
            first = false;
        }
        out_runs.push_back(run_len);
    } else {
        for (int32_t x = 0; x < width; ++x) {
            const int32_t thr = threshold_at(x);
            push_run(out_runs, static_cast<int32_t>(work[static_cast<size_t>(x)]) < thr, cur_bar,
                     run_len, x == 0, out_starts_with_bar);
        }
        out_runs.push_back(run_len);
    }
}

} // namespace barcode
