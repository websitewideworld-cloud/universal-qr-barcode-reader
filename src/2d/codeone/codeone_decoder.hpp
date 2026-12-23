#ifndef BARCODE_2D_CODEONE_DECODER_HPP
#define BARCODE_2D_CODEONE_DECODER_HPP

#include "../../decoders/common/decoder_interface.hpp"
#include "../common/bit_matrix.hpp"

#include <vector>

namespace barcode::twod {

/**
 * @brief Detects and decodes AIM USS Code One (Versions A-H) symbols from a binarized image.
 */
void decode_codeone_from_matrix(const BitMatrix &bits, int32_t base_orientation,
                                std::vector<DecodedSymbol> &out_symbols);

/**
 * @brief High-level Code One decoder operating on a GrayImageView.
 */
bool decode_codeone_image(const GrayImageView &view, std::vector<DecodedSymbol> &out_symbols);

/**
 * @brief Directly decodes a sampled Code One module matrix (Versions A-H).
 */
bool decode_codeone_module_matrix(const BitMatrix &modules, DecodedSymbol &out_symbol);

} // namespace barcode::twod

#endif // BARCODE_2D_CODEONE_DECODER_HPP
