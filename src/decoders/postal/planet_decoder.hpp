#ifndef BARCODE_INTERNAL_PLANET_DECODER_HPP
#define BARCODE_INTERNAL_PLANET_DECODER_HPP

#include "../common/decoder_interface.hpp"

namespace barcode {

class PlanetDecoder final : public OneDDecoder {
  public:
    barcode_format_t format() const override { return BARCODE_FORMAT_USPS_PLANET; }

    const char *decoder_id() const override { return "native_planet"; }

    bool decode_scanline(const std::vector<int32_t> & /*runs*/, bool /*starts_with_bar*/,
                         int32_t /*row_y*/, DecodedSymbol & /*out_symbol*/) const override {
        return false;
    }

    bool decode_image(const GrayImageView &view, DecodedSymbol &out_symbol) const override;
};

} // namespace barcode

#endif // BARCODE_INTERNAL_PLANET_DECODER_HPP
