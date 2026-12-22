#ifndef BARCODE_INTERNAL_DATABAR_EXPANDED_DECODER_HPP
#define BARCODE_INTERNAL_DATABAR_EXPANDED_DECODER_HPP

#include "decoder_interface.hpp"

namespace barcode {

struct GrayImageView;

class DataBarExpandedDecoder final : public OneDDecoder {
  public:
    barcode_format_t format() const override { return BARCODE_FORMAT_GS1_DATABAR_EXPANDED; }

    const char *decoder_id() const override { return "native_databar_expanded"; }

    bool decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar, int32_t row_y,
                         DecodedSymbol &out_symbol) const override;

    static bool decode_expanded_image(const GrayImageView &view, barcode_format_t fmt,
                                      DecodedSymbol &out_symbol);
};

} // namespace barcode

#endif // BARCODE_INTERNAL_DATABAR_EXPANDED_DECODER_HPP
