#include "itf14_decoder.hpp"

#include "itf_decoder.hpp"

#include <string>

namespace barcode {

bool Itf14Decoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
                                   int32_t row_y, DecodedSymbol &out_symbol) const {
    ItfDecoder itf;
    DecodedSymbol tmp;
    if (!itf.decode_scanline(runs, starts_with_bar, row_y, tmp)) {
        return false;
    }
    if (tmp.text.size() != 14) {
        return false;
    }

    int sum = 0;
    for (size_t i = 0; i < 13; ++i) {
        int d = tmp.text[i] - '0';
        sum += (i % 2 == 0) ? (d * 3) : d;
    }
    int check = (10 - (sum % 10)) % 10;
    if (check != (tmp.text[13] - '0')) {
        return false;
    }

    out_symbol.format = BARCODE_FORMAT_ITF_14;
    out_symbol.text = tmp.text;
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = tmp.orientation_degrees;
    out_symbol.bounding_box = tmp.bounding_box;
    out_symbol.decoder_id = "native_itf14";
    return true;
}

} // namespace barcode
