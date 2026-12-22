#ifndef BARCODE_2D_DM_DECODER_HPP
#define BARCODE_2D_DM_DECODER_HPP

#include "../../decoders/common/decoder_interface.hpp"
#include "../common/bit_matrix.hpp"

#include <vector>

namespace barcode::twod {

/**
 * @brief Directly decodes an already-sampled Data Matrix ECC 200 module matrix
 *        (square, rectangular, and DMRE sizes) with finder border intact.
 */
bool decode_datamatrix_module_matrix(const BitMatrix &modules, DecodedSymbol &out_symbol);

/**
 * @brief Detects and decodes Data Matrix ECC 200 symbols from a binarized image.
 */
void decode_datamatrix_from_matrix(const BitMatrix &bits, int32_t base_orientation,
                                   std::vector<DecodedSymbol> &out_symbols);

/**
 * @brief High-level Data Matrix decoder operating on a GrayImageView.
 */
bool decode_datamatrix_image(const GrayImageView &view, std::vector<DecodedSymbol> &out_symbols);

} // namespace barcode::twod

#endif // BARCODE_2D_DM_DECODER_HPP
