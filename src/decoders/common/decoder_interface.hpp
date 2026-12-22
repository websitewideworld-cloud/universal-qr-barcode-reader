#ifndef BARCODE_INTERNAL_DECODER_INTERFACE_HPP
#define BARCODE_INTERNAL_DECODER_INTERFACE_HPP

#include "barcode/barcode_types.h"

#include <cstdint>
#include <string>
#include <vector>

namespace barcode {

struct GrayImageView;

struct DecodedSymbol {
    barcode_format_t format = BARCODE_FORMAT_UNKNOWN;
    std::vector<uint8_t> payload;
    std::string text;
    int32_t orientation_degrees = 0;
    barcode_rect_t bounding_box{0, 0, 0, 0};
    std::string decoder_id;
};

class OneDDecoder {
  public:
    virtual ~OneDDecoder() = default;
    virtual barcode_format_t format() const = 0;
    virtual const char *decoder_id() const = 0;
    virtual bool decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
                                 int32_t row_y, DecodedSymbol &out_symbol) const = 0;
    virtual bool decode_image(const GrayImageView & /*view*/,
                              DecodedSymbol & /*out_symbol*/) const {
        return false;
    }
};

} // namespace barcode

#endif // BARCODE_INTERNAL_DECODER_INTERFACE_HPP
