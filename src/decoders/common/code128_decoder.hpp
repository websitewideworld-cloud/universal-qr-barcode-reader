#ifndef BARCODE_INTERNAL_CODE128_DECODER_HPP
#define BARCODE_INTERNAL_CODE128_DECODER_HPP

#include "decoder_interface.hpp"

namespace barcode {

class Code128Decoder final : public OneDDecoder {
  public:
    barcode_format_t format() const override { return BARCODE_FORMAT_CODE_128; }

    const char *decoder_id() const override { return "native_code128"; }

    bool decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar, int32_t row_y,
                         DecodedSymbol &out_symbol) const override;

    bool decode_scanline_ex(const std::vector<int32_t> &runs, bool starts_with_bar, int32_t row_y,
                            DecodedSymbol &out_symbol, bool &out_has_fnc1) const;
};

} // namespace barcode

#endif // BARCODE_INTERNAL_CODE128_DECODER_HPP
