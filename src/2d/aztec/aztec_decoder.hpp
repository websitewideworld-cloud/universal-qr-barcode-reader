#ifndef BARCODE_2D_AZTEC_DECODER_HPP
#define BARCODE_2D_AZTEC_DECODER_HPP

#include "../../decoders/common/decoder_interface.hpp"
#include "../common/bit_matrix.hpp"

#include <vector>

namespace barcode::twod {

/**
 * @brief Directly decodes an already-sampled Aztec module matrix
 *        (Compact 1..4, Full Range 1..32, or Aztec Rune).
 */
bool decode_aztec_module_matrix(const BitMatrix &modules, DecodedSymbol &out_symbol);

/**
 * @brief Detects and decodes Aztec Code symbols from a binarized image.
 */
void decode_aztec_from_matrix(const BitMatrix &bits, int32_t base_orientation,
                              std::vector<DecodedSymbol> &out_symbols);

/**
 * @brief High-level Aztec Code decoder operating on a GrayImageView.
 */
bool decode_aztec_image(const GrayImageView &view, std::vector<DecodedSymbol> &out_symbols);

} // namespace barcode::twod

#endif // BARCODE_2D_AZTEC_DECODER_HPP
