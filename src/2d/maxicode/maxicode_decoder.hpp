#ifndef BARCODE_2D_MAXICODE_DECODER_HPP
#define BARCODE_2D_MAXICODE_DECODER_HPP

#include "../../decoders/common/decoder_interface.hpp"
#include "../common/bit_matrix.hpp"

#include <vector>

namespace barcode::twod {

/**
 * @brief Detects and decodes MaxiCode (ISO/IEC 16023) symbols from a binarized image.
 */
void decode_maxicode_from_matrix(const BitMatrix &bits, int32_t base_orientation,
                                 std::vector<DecodedSymbol> &out_symbols);

/**
 * @brief High-level MaxiCode decoder operating on a GrayImageView.
 */
bool decode_maxicode_image(const GrayImageView &view, std::vector<DecodedSymbol> &out_symbols);

/**
 * @brief Directly decodes a sampled 30x33 MaxiCode hexagonal module matrix.
 */
bool decode_maxicode_module_matrix(const BitMatrix &modules, DecodedSymbol &out_symbol);

} // namespace barcode::twod

#endif // BARCODE_2D_MAXICODE_DECODER_HPP
