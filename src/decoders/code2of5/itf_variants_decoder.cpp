#include "itf_variants_decoder.hpp"

#include "itf_decoder.hpp"

#include <string>

namespace barcode {

bool ItfVariantDecoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
                                        int32_t row_y, DecodedSymbol &out_symbol) const {
    ItfDecoder itf;
    DecodedSymbol tmp;
    if (!itf.decode_scanline(runs, starts_with_bar, row_y, tmp)) {
        return false;
    }

    if (target_format_ == BARCODE_FORMAT_ITF_6) {
        if (tmp.text.size() != 6) {
            return false;
        }
    } else if (target_format_ == BARCODE_FORMAT_DEUTSCHE_POST_IDENTCODE) {
        if (tmp.text.size() != 12) {
            return false;
        }
    } else if (target_format_ == BARCODE_FORMAT_DEUTSCHE_POST_LEITCODE) {
        if (tmp.text.size() != 14) {
            return false;
        }
    } else {
        return false;
    }

    int sum = 0;
    const size_t n = tmp.text.size();
    const bool is_dp = (target_format_ == BARCODE_FORMAT_DEUTSCHE_POST_IDENTCODE ||
                        target_format_ == BARCODE_FORMAT_DEUTSCHE_POST_LEITCODE);
    for (size_t i = 0; i + 1 < n; ++i) {
        int d = tmp.text[i] - '0';
        if (is_dp) {
            sum += (i % 2 == 0) ? (d * 4) : (d * 9);
        } else {
            sum += ((n - 1 - i) % 2 == 1) ? (d * 3) : d;
        }
    }
    int check = (10 - (sum % 10)) % 10;
    if (check != (tmp.text.back() - '0')) {
        return false;
    }

    out_symbol.format = target_format_;
    out_symbol.text = tmp.text;
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = tmp.orientation_degrees;
    out_symbol.bounding_box = tmp.bounding_box;
    out_symbol.decoder_id = "native_itf_variant";
    return true;
}

} // namespace barcode
