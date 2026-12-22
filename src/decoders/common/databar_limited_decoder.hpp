#ifndef BARCODE_INTERNAL_DATABAR_LIMITED_DECODER_HPP
#define BARCODE_INTERNAL_DATABAR_LIMITED_DECODER_HPP

#include "decoder_interface.hpp"

namespace barcode {

class DataBarLimitedDecoder final : public OneDDecoder {
  public:
    barcode_format_t format() const override { return BARCODE_FORMAT_GS1_DATABAR_LIMITED; }

    const char *decoder_id() const override { return "native_databar_limited"; }

    bool decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar, int32_t row_y,
                         DecodedSymbol &out_symbol) const override;
};

} // namespace barcode

#endif // BARCODE_INTERNAL_DATABAR_LIMITED_DECODER_HPP
