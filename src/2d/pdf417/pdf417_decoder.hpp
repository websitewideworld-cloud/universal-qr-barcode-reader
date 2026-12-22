#ifndef BARCODE_2D_PDF417_DECODER_HPP
#define BARCODE_2D_PDF417_DECODER_HPP

#include "../../decoders/common/decoder_interface.hpp"
#include "../common/bit_matrix.hpp"

#include <vector>

namespace barcode::twod {

/**
 * @brief Detects and decodes PDF417 (standard and compact/truncated) symbols
 *        from a binarized image.
 */
void decode_pdf417_from_matrix(const BitMatrix &bits, int32_t base_orientation,
                               std::vector<DecodedSymbol> &out_symbols);

/**
 * @brief High-level PDF417 decoder operating on a GrayImageView.
 */
bool decode_pdf417_image(const GrayImageView &view, std::vector<DecodedSymbol> &out_symbols);

/**
 * @brief Directly decodes PDF417 codewords (length-prefixed + ec_count parity)
 *        using Reed-Solomon mod-929 and ISO/IEC 15438 compaction decoders.
 */
bool decode_pdf417_codewords(std::vector<int> codewords, int ec_count,
                             const std::vector<int> &erasures, DecodedSymbol &out_symbol);

} // namespace barcode::twod

#endif // BARCODE_2D_PDF417_DECODER_HPP
