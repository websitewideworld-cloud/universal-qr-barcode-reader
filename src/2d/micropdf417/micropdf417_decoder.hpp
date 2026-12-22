#ifndef BARCODE_2D_MICROPDF417_DECODER_HPP
#define BARCODE_2D_MICROPDF417_DECODER_HPP

#include "../../decoders/common/decoder_interface.hpp"
#include "../common/bit_matrix.hpp"

#include <vector>

namespace barcode::twod {

/**
 * @brief Detects and decodes MicroPDF417 (ISO/IEC 24728) symbols from a binarized image.
 */
void decode_micropdf417_from_matrix(const BitMatrix &bits, int32_t base_orientation,
                                    std::vector<DecodedSymbol> &out_symbols);

/**
 * @brief High-level MicroPDF417 decoder operating on a GrayImageView.
 */
bool decode_micropdf417_image(const GrayImageView &view, std::vector<DecodedSymbol> &out_symbols);

} // namespace barcode::twod

#endif // BARCODE_2D_MICROPDF417_DECODER_HPP
