#ifndef BARCODE_INTERNAL_DECODER_INTERFACE_HPP
#define BARCODE_INTERNAL_DECODER_INTERFACE_HPP

#include "barcode/barcode_types.h"

#include <cstdint>
#include <string>
#include <vector>

namespace barcode {

struct GrayImageView;

struct MacroPdf417Info {
    bool present = false;
    int32_t segment_index = 0;
    int32_t segment_count = -1;
    bool is_last_segment = false;
    std::string file_id;
    std::string filename;
    std::string timestamp;
    std::string sender;
    std::string addressee;
    int64_t file_size = -1;
    int32_t checksum = -1;
};

struct DecodedSymbol {
    barcode_format_t format = BARCODE_FORMAT_UNKNOWN;
    std::vector<uint8_t> payload;
    std::string text;
    int32_t orientation_degrees = 0;
    barcode_rect_t bounding_box{0, 0, 0, 0};
    std::string decoder_id;
    MacroPdf417Info macro_pdf417;
    int32_t confidence = 0;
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
