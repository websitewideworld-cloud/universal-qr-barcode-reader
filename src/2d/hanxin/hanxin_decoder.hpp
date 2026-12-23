#ifndef BARCODE_2D_HANXIN_DECODER_HPP
#define BARCODE_2D_HANXIN_DECODER_HPP

#include "../../decoders/common/decoder_interface.hpp"
#include "../common/bit_matrix.hpp"

#include <vector>

namespace barcode::twod {

/**
 * @brief Detects and decodes Han Xin Code (ISO/IEC 20830:2021 / GB/T 21049) symbols
 *        from a binarized image.
 */
void decode_hanxin_from_matrix(const BitMatrix &bits, int32_t base_orientation,
                               std::vector<DecodedSymbol> &out_symbols);

/**
 * @brief High-level Han Xin Code decoder operating on a GrayImageView.
 */
bool decode_hanxin_image(const GrayImageView &view, std::vector<DecodedSymbol> &out_symbols);

/**
 * @brief Directly decodes a sampled Han Xin module matrix (size x size, size = 21 + 2 * version).
 */
bool decode_hanxin_module_matrix(const BitMatrix &modules, DecodedSymbol &out_symbol);

} // namespace barcode::twod

#endif // BARCODE_2D_HANXIN_DECODER_HPP
