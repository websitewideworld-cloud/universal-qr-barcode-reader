#include "batch11_decoders.hpp"

#include "../../detection/postal_sampler.hpp"
#include "../common/code128_decoder.hpp"
#include "../common/ean_upc_decoder.hpp"
#include "../msi/uk_plessey_decoder.hpp"

#include <algorithm>
#include <cstdint>
#include <string>

namespace barcode {

bool Batch11Decoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
                                     int32_t row_y, DecodedSymbol &out_symbol) const {
    if (target_format_ == BARCODE_FORMAT_PLESSEY) {
        UkPlesseyDecoder pl;
        DecodedSymbol tmp;
        if (!pl.decode_scanline(runs, starts_with_bar, row_y, tmp)) {
            return false;
        }
        out_symbol = tmp;
        out_symbol.format = BARCODE_FORMAT_PLESSEY;
        out_symbol.decoder_id = "native_batch11";
        return true;
    }
    if (target_format_ == BARCODE_FORMAT_DPD) {
        Code128Decoder c128;
        DecodedSymbol tmp;
        if (!c128.decode_scanline(runs, starts_with_bar, row_y, tmp) || tmp.text.size() != 28) {
            return false;
        }
        out_symbol = tmp;
        out_symbol.format = BARCODE_FORMAT_DPD;
        out_symbol.decoder_id = "native_batch11";
        return true;
    }
    if (target_format_ == BARCODE_FORMAT_ISBN_13 || target_format_ == BARCODE_FORMAT_ISSN ||
        target_format_ == BARCODE_FORMAT_JAN_13) {
        EanUpcDecoder ean(BARCODE_FORMAT_EAN_13);
        DecodedSymbol tmp;
        if (!ean.decode_scanline(runs, starts_with_bar, row_y, tmp)) {
            return false;
        }
        if (target_format_ == BARCODE_FORMAT_ISBN_13 && tmp.text.rfind("978", 0) != 0 &&
            tmp.text.rfind("979", 0) != 0) {
            return false;
        }
        if (target_format_ == BARCODE_FORMAT_ISSN && tmp.text.rfind("977", 0) != 0) {
            return false;
        }
        if (target_format_ == BARCODE_FORMAT_JAN_13 && tmp.text.rfind("45", 0) != 0 &&
            tmp.text.rfind("49", 0) != 0) {
            return false;
        }
        out_symbol = tmp;
        out_symbol.format = target_format_;
        out_symbol.decoder_id = "native_batch11";
        return true;
    }
    return false;
}

bool Batch11Decoder::decode_image(const GrayImageView &view, DecodedSymbol &out_symbol) const {
    if (target_format_ != BARCODE_FORMAT_DAFT || !view.is_valid() || view.height < 6 ||
        view.width < 10) {
        return false;
    }
    auto bars = sample_postal_bars(view);
    if (bars.size() < 4 || bars.size() > 576) {
        return false;
    }
    // Verify uniform bar and gap pitch on center tracker row so non-postal 1D barcodes never match
    const std::vector<uint8_t> thr_x =
        compute_adaptive_column_thresholds(view, view.height / 4, (view.height * 3) / 4);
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
    if (max_y <= min_y + 4) {
        return false;
    }
    const int32_t mid_y = min_y + (max_y - min_y + 1) / 2;
    const uint8_t *mid = view.row(mid_y);
    const uint8_t *mid_prev = view.row(mid_y - 1);
    const uint8_t *mid_next = view.row(mid_y + 1);
    int32_t min_bw = view.width;
    int32_t max_bw = 0;
    int32_t min_sp = view.width;
    int32_t max_sp = 0;
    int32_t prev_end = -1;
    for (int32_t x = 0; x < view.width;) {
        if (mid[x] >= thr_x[static_cast<size_t>(x)]) {
            ++x;
            continue;
        }
        int32_t s = x;
        while (x < view.width && mid[x] < thr_x[static_cast<size_t>(x)]) {
            ++x;
        }
        const int32_t cx = (s + x - 1) / 2;
        const uint8_t tcx = thr_x[static_cast<size_t>(cx)];
        if (mid_prev[cx] >= tcx || mid_next[cx] >= tcx) {
            return false;
        }
        min_bw = std::min(min_bw, x - s);
        max_bw = std::max(max_bw, x - s);
        if (prev_end >= 0) {
            const int32_t gx = (prev_end + s - 1) / 2;
            const uint8_t tgx = thr_x[static_cast<size_t>(gx)];
            if (mid_prev[gx] < tgx || mid_next[gx] < tgx) {
                return false;
            }
            min_sp = std::min(min_sp, s - prev_end);
            max_sp = std::max(max_sp, s - prev_end);
        }
        prev_end = x;
    }
    if (min_bw <= 0 || max_bw > min_bw * 2 || max_sp > min_sp * 2) {
        return false;
    }

    std::string text;
    bool has_half = false;
    for (BarState st : bars) {
        if (st == BarState::Descender) {
            text.push_back('D');
            has_half = true;
        } else if (st == BarState::Ascender) {
            text.push_back('A');
            has_half = true;
        } else if (st == BarState::Full) {
            text.push_back('F');
        } else {
            text.push_back('T');
            has_half = true;
        }
    }
    if (!has_half) {
        return false;
    }
    out_symbol.format = BARCODE_FORMAT_DAFT;
    out_symbol.text = std::move(text);
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = 0;
    out_symbol.bounding_box = barcode_rect_t{0, 0, view.width, view.height};
    out_symbol.decoder_id = "native_batch11";
    return true;
}

} // namespace barcode
