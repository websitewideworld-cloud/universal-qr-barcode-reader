#ifndef BARCODE_2D_GRIDMATRIX_DECODER_HPP
#define BARCODE_2D_GRIDMATRIX_DECODER_HPP

#include "../../decoders/common/decoder_interface.hpp"
#include "../common/bit_matrix.hpp"

#include <vector>

namespace barcode::twod {

/**
 * @brief Detects and decodes AIM Grid Matrix (AIMD014) symbols from a binarized image.
 */
void decode_gridmatrix_from_matrix(const BitMatrix &bits, int32_t base_orientation,
                                   std::vector<DecodedSymbol> &out_symbols);

/**
 * @brief High-level Grid Matrix decoder operating on a GrayImageView.
 */
bool decode_gridmatrix_image(const GrayImageView &view, std::vector<DecodedSymbol> &out_symbols);

/**
 * @brief Directly decodes a sampled Grid Matrix module matrix (size x size, size = 6 + 12*layers).
 */
bool decode_gridmatrix_module_matrix(const BitMatrix &modules, DecodedSymbol &out_symbol);

} // namespace barcode::twod

#endif // BARCODE_2D_GRIDMATRIX_DECODER_HPP
