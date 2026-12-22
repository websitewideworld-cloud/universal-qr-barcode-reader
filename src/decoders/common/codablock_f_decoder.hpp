#ifndef BARCODE_INTERNAL_CODABLOCK_F_DECODER_HPP
#define BARCODE_INTERNAL_CODABLOCK_F_DECODER_HPP

#include "decoder_interface.hpp"

namespace barcode {

class CodablockFDecoder final : public OneDDecoder {
  public:
    barcode_format_t format() const override { return BARCODE_FORMAT_CODABLOCK_F; }

    const char *decoder_id() const override { return "native_codablock_f"; }

    bool decode_scanline(const std::vector<int32_t> & /*runs*/, bool /*starts_with_bar*/,
                         int32_t /*row_y*/, DecodedSymbol & /*out_symbol*/) const override {
        return false;
    }

    bool decode_image(const GrayImageView &view, DecodedSymbol &out_symbol) const override;
};

} // namespace barcode

#endif // BARCODE_INTERNAL_CODABLOCK_F_DECODER_HPP
