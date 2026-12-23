#pragma once

#include "../../../include/barcode/barcode_types.h"
#include "../../decoders/common/decoder_interface.hpp"

#include <cstdint>
#include <vector>

namespace barcode::twod {

// Original native C++17 AIM Ultracode (AIMD/TSC15032-43 v0.99c) color decoder.
// Preserves original RGB/RGBA/BGR/BGRA color information; does not run on grayscale.
void decode_ultracode_from_image(const uint8_t *pixels, int32_t width, int32_t height,
                                 int32_t row_stride, barcode_pixel_format_t pixel_format,
                                 std::vector<DecodedSymbol> &out_symbols);

} // namespace barcode::twod
