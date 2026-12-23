#pragma once

#include "../../../include/barcode/barcode_types.h"
#include "../../decoders/common/decoder_interface.hpp"

#include <cstdint>
#include <vector>

namespace barcode::twod {

// Original native C++17 JAB Code (ISO/IEC 23634:2022) color decoder.
// Attribution: Reference algorithms and LDPC/palette parameters derived from
// Fraunhofer SIT libjabcode (MIT License, commit 3b56eef7).
// Preserves original RGB/RGBA/BGR/BGRA color information; does not run on grayscale.
void decode_jabcode_from_image(const uint8_t *pixels, int32_t width, int32_t height,
                               int32_t row_stride, barcode_pixel_format_t pixel_format,
                               std::vector<DecodedSymbol> &out_symbols);

} // namespace barcode::twod
