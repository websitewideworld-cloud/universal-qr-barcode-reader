#ifndef BARCODE_2D_DOTCODE_DECODER_HPP
#define BARCODE_2D_DOTCODE_DECODER_HPP

#include "../../decoders/common/decoder_interface.hpp"
#include "../common/bit_matrix.hpp"

#include <vector>

namespace barcode::twod {

/**
 * @brief Detects and decodes AIM DotCode (AIMD013 Rev. 4.0) symbols from a binarized image.
 */
void decode_dotcode_from_matrix(const BitMatrix &bits, int32_t base_orientation,
                                std::vector<DecodedSymbol> &out_symbols);

/**
 * @brief High-level DotCode decoder operating on a GrayImageView.
 */
bool decode_dotcode_image(const GrayImageView &view, std::vector<DecodedSymbol> &out_symbols);

/**
 * @brief Directly decodes a sampled DotCode grid (height x width with (width + height) odd).
 */
bool decode_dotcode_module_matrix(const BitMatrix &modules, DecodedSymbol &out_symbol);

} // namespace barcode::twod

#endif // BARCODE_2D_DOTCODE_DECODER_HPP
