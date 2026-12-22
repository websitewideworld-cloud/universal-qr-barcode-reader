#ifndef BARCODE_INTERNAL_GS1_128_DECODER_HPP
#define BARCODE_INTERNAL_GS1_128_DECODER_HPP

#include "decoder_interface.hpp"

namespace barcode {

class Gs1128Decoder final : public OneDDecoder {
  public:
    barcode_format_t format() const override { return BARCODE_FORMAT_GS1_128; }

    const char *decoder_id() const override { return "native_gs1_128"; }

    bool decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar, int32_t row_y,
                         DecodedSymbol &out_symbol) const override;
};

} // namespace barcode

#endif // BARCODE_INTERNAL_GS1_128_DECODER_HPP
