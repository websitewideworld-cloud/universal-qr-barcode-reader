#include "industrial_2of5_decoder.hpp"

#include "standard_2of5_decoder.hpp"

namespace barcode {

bool Industrial2of5Decoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
                                            int32_t row_y, DecodedSymbol &out_symbol) const {
    Standard2of5Decoder std25;
    DecodedSymbol tmp;
    if (!std25.decode_scanline(runs, starts_with_bar, row_y, tmp)) {
        return false;
    }
    if (tmp.text.size() < 2) {
        return false;
    }
    out_symbol = tmp;
    out_symbol.format = BARCODE_FORMAT_CODE_2_OF_5_INDUSTRIAL;
    out_symbol.decoder_id = "native_industrial_2of5";
    return true;
}

} // namespace barcode
