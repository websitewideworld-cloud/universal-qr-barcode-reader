#include "postal_sampler.hpp"

#include <algorithm>
#include <vector>

namespace barcode {

std::vector<uint8_t> compute_adaptive_column_thresholds(const GrayImageView &view, int32_t y_band0,
                                                        int32_t y_band1) {
    std::vector<uint8_t> thr_x;
    if (!view.is_valid()) {
        return thr_x;
    }

    uint8_t gmin = 255;
    uint8_t gmax = 0;
    for (int32_t y = 0; y < view.height; ++y) {
        const uint8_t *row = view.row(y);
        for (int32_t x = 0; x < view.width; ++x) {
            gmin = std::min(gmin, row[x]);
            gmax = std::max(gmax, row[x]);
        }
    }
    const int32_t global_range = static_cast<int32_t>(gmax) - static_cast<int32_t>(gmin);
    if (global_range < 16) {
        return thr_x;
    }

    const int32_t bw = std::max<int32_t>(12, std::min<int32_t>(40, view.width / 10));
    const int32_t nb = std::max<int32_t>(1, (view.width + bw - 1) / bw);
    const int32_t active_thresh = std::max<int32_t>(16, global_range / 4);
    const int32_t yb0 = std::max<int32_t>(0, std::min<int32_t>(view.height - 1, y_band0));
    const int32_t yb1 = std::max<int32_t>(yb0 + 1, std::min<int32_t>(view.height, y_band1));

    std::vector<int32_t> blk_thr(static_cast<size_t>(nb), -1);
    std::vector<int32_t> blk_cx(static_cast<size_t>(nb), 0);
    bool any_active = false;

    for (int32_t b = 0; b < nb; ++b) {
        const int32_t x0 = b * bw;
        const int32_t x1 = std::min(view.width, x0 + bw);
        blk_cx[static_cast<size_t>(b)] = (x0 + x1) / 2;
        uint8_t bmin = 255;
        uint8_t bmax = 0;
        for (int32_t y = yb0; y < yb1; ++y) {
            const uint8_t *row = view.row(y);
            for (int32_t x = x0; x < x1; ++x) {
                bmin = std::min(bmin, row[x]);
                bmax = std::max(bmax, row[x]);
            }
        }
        if (static_cast<int32_t>(bmax) - static_cast<int32_t>(bmin) >= active_thresh) {
            blk_thr[static_cast<size_t>(b)] =
                (static_cast<int32_t>(bmin) + static_cast<int32_t>(bmax)) / 2;
            any_active = true;
        }
    }

    if (!any_active) {
        const int32_t gmid = (static_cast<int32_t>(gmin) + static_cast<int32_t>(gmax)) / 2;
        std::fill(blk_thr.begin(), blk_thr.end(), gmid);
    } else {
        std::vector<int32_t> left_thr(static_cast<size_t>(nb), -1);
        std::vector<int32_t> right_thr(static_cast<size_t>(nb), -1);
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

    thr_x.resize(static_cast<size_t>(view.width));
    for (int32_t x = 0; x < view.width; ++x) {
        int32_t t = blk_thr[0];
        if (nb > 1) {
            if (x >= blk_cx[static_cast<size_t>(nb - 1)]) {
                t = blk_thr[static_cast<size_t>(nb - 1)];
            } else if (x > blk_cx[0]) {
                int32_t b = std::min<int32_t>(nb - 2, x / bw);
                while (b + 1 < nb - 1 && x > blk_cx[static_cast<size_t>(b + 1)]) {
                    ++b;
                }
                while (b > 0 && x < blk_cx[static_cast<size_t>(b)]) {
                    --b;
                }
                const int32_t c0 = blk_cx[static_cast<size_t>(b)];
                const int32_t c1 = blk_cx[static_cast<size_t>(b + 1)];
                if (c1 > c0) {
                    t = blk_thr[static_cast<size_t>(b)] +
                        ((blk_thr[static_cast<size_t>(b + 1)] - blk_thr[static_cast<size_t>(b)]) *
                         (x - c0)) /
                            (c1 - c0);
                } else {
                    t = blk_thr[static_cast<size_t>(b)];
                }
            }
        }
        thr_x[static_cast<size_t>(x)] =
            static_cast<uint8_t>(std::max<int32_t>(1, std::min<int32_t>(254, t)));
    }
    return thr_x;
}

std::vector<BarState> sample_postal_bars(const GrayImageView &view) {
    std::vector<BarState> states;
    if (!view.is_valid() || view.height < 6 || view.width < 10) {
        return states;
    }

    const int32_t yb0 = view.height / 4;
    const int32_t yb1 = std::max(yb0 + 1, (view.height * 3) / 4);
    const std::vector<uint8_t> thr_x = compute_adaptive_column_thresholds(view, yb0, yb1);
    if (thr_x.empty()) {
        return states;
    }

    int32_t min_y = view.height;
    int32_t max_y = -1;
    for (int32_t y = 0; y < view.height; ++y) {
        const uint8_t *row = view.row(y);
        int32_t dark_cnt = 0;
        for (int32_t x = 0; x < view.width; ++x) {
            if (row[x] < thr_x[static_cast<size_t>(x)]) {
                ++dark_cnt;
            }
        }
        if (dark_cnt >= 3 && dark_cnt * 4 < view.width * 3) {
            min_y = std::min(min_y, y);
            max_y = std::max(max_y, y);
        }
    }
    if (max_y <= min_y + 2) {
        return states;
    }

    const int32_t total_h = max_y - min_y + 1;
    const int32_t top_y = min_y + total_h / 6;
    const int32_t mid_y = min_y + total_h / 2;
    const int32_t bot_y = max_y - total_h / 6;

    auto is_dark = [&](int32_t y, int32_t x) -> bool {
        return view.row(y)[x] < thr_x[static_cast<size_t>(x)];
    };

    auto mid_active = [&](int32_t x) -> bool {
        int cnt = 0;
        for (int32_t dy = -1; dy <= 1; ++dy) {
            int32_t yy = std::max<int32_t>(0, std::min<int32_t>(view.height - 1, mid_y + dy));
            if (is_dark(yy, x)) {
                ++cnt;
            }
        }
        return cnt >= 2 || is_dark(mid_y, x);
    };

    struct RawBar {
        int32_t cx;
        int32_t start_x;
        int32_t end_x;
        BarState state;
    };
    std::vector<RawBar> raw_bars;

    int32_t x = 0;
    while (x < view.width) {
        if (!mid_active(x)) {
            ++x;
            continue;
        }
        int32_t bar_start = x;
        while (x < view.width && mid_active(x)) {
            ++x;
        }
        int32_t cx = (bar_start + x - 1) / 2;
        bool has_top = is_dark(top_y, cx);
        bool has_bot = is_dark(bot_y, cx);
        if (!has_top && bar_start + 2 <= x &&
            (is_dark(top_y, std::max<int32_t>(bar_start, cx - 1)) &&
             is_dark(top_y, std::min<int32_t>(x - 1, cx + 1)))) {
            has_top = true;
        }
        if (!has_bot && bar_start + 2 <= x &&
            (is_dark(bot_y, std::max<int32_t>(bar_start, cx - 1)) &&
             is_dark(bot_y, std::min<int32_t>(x - 1, cx + 1)))) {
            has_bot = true;
        }

        BarState st = BarState::Tracker;
        if (has_top && has_bot) {
            st = BarState::Full;
        } else if (has_top) {
            st = BarState::Ascender;
        } else if (has_bot) {
            st = BarState::Descender;
        }
        raw_bars.push_back(RawBar{cx, bar_start, x, st});
    }

    if (raw_bars.size() >= 6) {
        std::vector<int32_t> pitches;
        pitches.reserve(raw_bars.size() - 1);
        for (size_t i = 1; i < raw_bars.size(); ++i) {
            pitches.push_back(raw_bars[i].cx - raw_bars[i - 1].cx);
        }
        std::sort(pitches.begin(), pitches.end());
        const int32_t med_pitch = std::max<int32_t>(2, pitches[pitches.size() / 2]);

        size_t b0 = 0;
        size_t b1 = raw_bars.size();
        if (b1 - b0 >= 6 && (raw_bars[b0 + 1].cx - raw_bars[b0].cx) > med_pitch * 4) {
            ++b0;
        }
        if (b1 - b0 >= 6 && (raw_bars[b1 - 1].cx - raw_bars[b1 - 2].cx) > med_pitch * 4) {
            --b1;
        }
        for (size_t i = b0; i < b1; ++i) {
            const int32_t bw_i = raw_bars[i].end_x - raw_bars[i].start_x;
            if (med_pitch >= 4 && bw_i == 1 && (i == b0 || i + 1 == b1)) {
                const int32_t gap = (i == b0 && i + 1 < b1) ? (raw_bars[i + 1].cx - raw_bars[i].cx)
                                                            : (raw_bars[i].cx - raw_bars[i - 1].cx);
                if (gap > med_pitch * 2) {
                    continue;
                }
            }
            states.push_back(raw_bars[i].state);
        }
    } else {
        for (const auto &rb : raw_bars) {
            states.push_back(rb.state);
        }
    }
    return states;
}

} // namespace barcode
