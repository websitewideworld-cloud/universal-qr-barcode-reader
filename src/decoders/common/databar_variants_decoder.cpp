#include "databar_variants_decoder.hpp"

#include "../../detection/scanline.hpp"
#include "../../image/gray_image.hpp"
#include "databar_common.hpp"
#include "databar_expanded_decoder.hpp"
#include "databar_omni_decoder.hpp"

#include <string>
#include <vector>

namespace barcode {

bool DataBarVariantDecoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
                                            int32_t row_y, DecodedSymbol &out_symbol) const {
    if (target_format_ != BARCODE_FORMAT_GS1_DATABAR_TRUNCATED) {
        return false;
    }
    DataBarOmniDecoder omni;
    DecodedSymbol tmp;
    if (!omni.decode_scanline(runs, starts_with_bar, row_y, tmp)) {
        return false;
    }
    out_symbol = tmp;
    out_symbol.format = BARCODE_FORMAT_GS1_DATABAR_TRUNCATED;
    out_symbol.decoder_id = "native_databar_variant";
    return true;
}

bool DataBarVariantDecoder::decode_image(const GrayImageView &view,
                                         DecodedSymbol &out_symbol) const {
    if (!view.is_valid() || view.height < 24) {
        return false;
    }
    if (target_format_ == BARCODE_FORMAT_GS1_DATABAR_EXPANDED_STACKED) {
        return DataBarExpandedDecoder::decode_expanded_image(
            view, BARCODE_FORMAT_GS1_DATABAR_EXPANDED_STACKED, out_symbol);
    }
    if (target_format_ != BARCODE_FORMAT_GS1_DATABAR_STACKED_OMNI) {
        return false;
    }

    std::vector<DataBar14Pair> left_pairs;
    std::vector<DataBar14Pair> right_pairs;
    std::vector<int32_t> runs;

    const int32_t step = std::max<int32_t>(1, view.height / 24);
    for (ScanlineMode mode : {ScanlineMode::GlobalMidpoint, ScanlineMode::LocalAdaptive}) {
        left_pairs.clear();
        right_pairs.clear();
        for (int32_t y = 0; y < view.height; y += step) {
            bool starts_with_bar = false;
            extract_run_lengths_mode(view.row(y), view.width, mode, false, runs, starts_with_bar);
            if (runs.size() < 25 || runs.size() > 27) {
                continue;
            }
            DataBar14Pair lp{};
            if (decode_databar14_pair(&runs[2], false, lp)) {
                left_pairs.push_back(lp);
            }
            DataBar14Pair rp{};
            if (decode_databar14_pair(&runs[2], true, rp)) {
                right_pairs.push_back(rp);
            }
        }
        for (const auto &lp : left_pairs) {
            for (const auto &rp : right_pairs) {
                uint64_t val13 = 0;
                if (verify_databar14_checksum(lp, rp, val13)) {
                    out_symbol.format = BARCODE_FORMAT_GS1_DATABAR_STACKED_OMNI;
                    out_symbol.text = databar::format_gtin14_from_val13(val13);
                    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
                    out_symbol.orientation_degrees = 0;
                    out_symbol.bounding_box = barcode_rect_t{0, 0, view.width, view.height};
                    out_symbol.decoder_id = "native_databar_variant";
                    return true;
                }
            }
        }
    }
    return false;
}

} // namespace barcode
