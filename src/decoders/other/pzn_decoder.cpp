#include "pzn_decoder.hpp"

#include "../common/code39_decoder.hpp"

#include <string>

namespace barcode {

bool PznDecoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
                                 int32_t row_y, DecodedSymbol &out_symbol) const {
    Code39Decoder c39;
    DecodedSymbol tmp;
    if (!c39.decode_scanline(runs, starts_with_bar, row_y, tmp)) {
        return false;
    }
    if (tmp.text.size() != 8 && tmp.text.size() != 9) {
        return false;
    }
    if (tmp.text[0] != '-') {
        return false;
    }
    const std::string digits = tmp.text.substr(1);
    int sum = 0;
    const int start_weight = (digits.size() == 7) ? 2 : 1;
    for (size_t i = 0; i + 1 < digits.size(); ++i) {
        if (digits[i] < '0' || digits[i] > '9') {
            return false;
        }
        sum += (digits[i] - '0') * (start_weight + static_cast<int>(i));
    }
    int check = sum % 11;
    if (check == 10 || digits.back() < '0' || digits.back() > '9' ||
        check != (digits.back() - '0')) {
        return false;
    }

    out_symbol.format = BARCODE_FORMAT_PZN;
    out_symbol.text = "PZN -" + digits;
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = tmp.orientation_degrees;
    out_symbol.bounding_box = tmp.bounding_box;
    out_symbol.decoder_id = "native_pzn";
    return true;
}

} // namespace barcode
