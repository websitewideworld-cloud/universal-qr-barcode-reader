#include "databar_stacked_decoder.hpp"

#include "../../detection/scanline.hpp"
#include "../../image/gray_image.hpp"
#include "databar_common.hpp"
#include "databar_omni_decoder.hpp"

#include <string>
#include <vector>

namespace barcode {

bool DataBarStackedDecoder::decode_image(const GrayImageView &view,
                                         DecodedSymbol &out_symbol) const {
    if (!view.is_valid() || view.height < 12) {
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
                    out_symbol.format = BARCODE_FORMAT_GS1_DATABAR_STACKED;
                    out_symbol.text = databar::format_gtin14_from_val13(val13);
                    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
                    out_symbol.orientation_degrees = 0;
                    out_symbol.bounding_box = barcode_rect_t{0, 0, view.width, view.height};
                    out_symbol.decoder_id = "native_databar_stacked";
                    return true;
                }
            }
        }
    }
    return false;
}

} // namespace barcode
