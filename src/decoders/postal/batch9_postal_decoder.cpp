#include "batch9_postal_decoder.hpp"

#include "../code2of5/datalogic_2of5_decoder.hpp"
#include "../common/code128_decoder.hpp"

#include <cctype>
#include <string>

namespace barcode {

bool Batch9PostalDecoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
                                          int32_t row_y, DecodedSymbol &out_symbol) const {
    if (target_format_ == BARCODE_FORMAT_CHINA_POST) {
        DataLogic2of5Decoder dl;
        DecodedSymbol tmp;
        if (!dl.decode_scanline(runs, starts_with_bar, row_y, tmp) || tmp.text.size() != 11) {
            return false;
        }
        out_symbol = tmp;
        out_symbol.format = BARCODE_FORMAT_CHINA_POST;
        out_symbol.decoder_id = "native_batch9_postal";
        return true;
    }

    if (target_format_ == BARCODE_FORMAT_SWISS_POST) {
        Code128Decoder c128;
        DecodedSymbol tmp;
        if (!c128.decode_scanline(runs, starts_with_bar, row_y, tmp) || tmp.text.size() != 18) {
            return false;
        }
        if (tmp.text.rfind("99", 0) != 0 && tmp.text.rfind("98", 0) != 0) {
            return false;
        }
        for (char c : tmp.text) {
            if (!std::isdigit(static_cast<unsigned char>(c))) {
                return false;
            }
        }
        out_symbol = tmp;
        out_symbol.format = BARCODE_FORMAT_SWISS_POST;
        out_symbol.decoder_id = "native_batch9_postal";
        return true;
    }

    return false;
}

bool Batch9PostalDecoder::decode_image(const GrayImageView & /*view*/,
                                       DecodedSymbol & /*out_symbol*/) const {
    return false;
}

} // namespace barcode
