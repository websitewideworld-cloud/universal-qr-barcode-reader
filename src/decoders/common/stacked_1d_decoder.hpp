#ifndef BARCODE_INTERNAL_STACKED_1D_DECODER_HPP
#define BARCODE_INTERNAL_STACKED_1D_DECODER_HPP

#include "decoder_interface.hpp"

namespace barcode {

class Stacked1DDecoder final : public OneDDecoder {
  public:
    explicit Stacked1DDecoder(barcode_format_t target_format) : target_format_(target_format) {}

    barcode_format_t format() const override { return target_format_; }

    const char *decoder_id() const override { return "native_stacked_1d"; }

    bool decode_scanline(const std::vector<int32_t> & /*runs*/, bool /*starts_with_bar*/,
                         int32_t /*row_y*/, DecodedSymbol & /*out_symbol*/) const override {
        return false;
    }

    bool decode_image(const GrayImageView &view, DecodedSymbol &out_symbol) const override;

  private:
    barcode_format_t target_format_;
};

} // namespace barcode

#endif // BARCODE_INTERNAL_STACKED_1D_DECODER_HPP
