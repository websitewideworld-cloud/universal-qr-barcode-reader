#ifndef BARCODE_INTERNAL_UPU_ID_TAG_DECODER_HPP
#define BARCODE_INTERNAL_UPU_ID_TAG_DECODER_HPP

#include "../common/decoder_interface.hpp"

namespace barcode {

class UpuIdTagDecoder final : public OneDDecoder {
  public:
    barcode_format_t format() const override { return BARCODE_FORMAT_UPU_ID_TAG; }

    const char *decoder_id() const override { return "native_upu_id_tag"; }

    bool decode_scanline(const std::vector<int32_t> & /*runs*/, bool /*starts_with_bar*/,
                         int32_t /*row_y*/, DecodedSymbol & /*out_symbol*/) const override {
        return false;
    }

    bool decode_image(const GrayImageView &view, DecodedSymbol &out_symbol) const override;
};

} // namespace barcode

#endif // BARCODE_INTERNAL_UPU_ID_TAG_DECODER_HPP
