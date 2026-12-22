#include "postnet_decoder.hpp"

#include "../../detection/postal_sampler.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

constexpr uint8_t kPostnetMasks[10] = {0b11000, 0b00011, 0b00101, 0b00110, 0b01001,
                                       0b01010, 0b01100, 0b10001, 0b10010, 0b10100};

int match_postnet_digit(const BarState *bars) {
    uint8_t mask = 0;
    int tall = 0;
    for (int i = 0; i < 5; ++i) {
        mask <<= 1;
        if (bars[i] == BarState::Full || bars[i] == BarState::Ascender) {
            mask |= 1;
            ++tall;
        }
    }
    if (tall != 2) {
        return -1;
    }
    for (int d = 0; d < 10; ++d) {
        if (kPostnetMasks[d] == mask) {
            return d;
        }
    }
    return -1;
}

} // namespace

bool PostnetDecoder::decode_image(const GrayImageView &view, DecodedSymbol &out_symbol) const {
    auto bars = sample_postal_bars(view);
    if (bars.size() != 32 && bars.size() != 52 && bars.size() != 62) {
        if (!view.is_valid() || view.height < 6 || view.width < 10) {
            return false;
        }
        const std::vector<uint8_t> thr_x =
            compute_adaptive_column_thresholds(view, view.height / 2, view.height);
        if (thr_x.empty()) {
            return false;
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
            return false;
        }
        const int32_t top_y = min_y + (max_y - min_y + 1) / 6;
        const int32_t bot_y = max_y - 1;
        const uint8_t *bot_row = view.row(bot_y);
        bars.clear();
        int32_t x = 0;
        while (x < view.width) {
            if (bot_row[x] >= thr_x[static_cast<size_t>(x)]) {
                ++x;
                continue;
            }
            int32_t bar_start = x;
            while (x < view.width && bot_row[x] < thr_x[static_cast<size_t>(x)]) {
                ++x;
            }
            int32_t cx = (bar_start + x - 1) / 2;
            bars.push_back((view.row(top_y)[cx] < thr_x[static_cast<size_t>(cx)])
                               ? BarState::Full
                               : BarState::Descender);
        }
    }
    if (bars.size() != 32 && bars.size() != 52 && bars.size() != 62) {
        return false;
    }
    if (bars.front() != BarState::Full || bars.back() != BarState::Full) {
        return false;
    }

    std::string digits;
    int sum = 0;
    for (size_t i = 1; i + 5 < bars.size(); i += 5) {
        int d = match_postnet_digit(&bars[i]);
        if (d < 0) {
            return false;
        }
        digits.push_back(static_cast<char>('0' + d));
        sum += d;
    }
    if ((sum % 10) != 0 || digits.size() < 2) {
        return false;
    }

    out_symbol.format = BARCODE_FORMAT_POSTNET;
    out_symbol.text = digits.substr(0, digits.size() - 1);
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = 0;
    out_symbol.bounding_box = barcode_rect_t{0, 0, view.width, view.height};
    out_symbol.decoder_id = "native_postnet";
    return true;
}

} // namespace barcode
