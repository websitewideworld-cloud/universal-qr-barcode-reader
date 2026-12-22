#ifndef BARCODE_2D_RMQR_DECODER_HPP
#define BARCODE_2D_RMQR_DECODER_HPP

#include "../../decoders/common/decoder_interface.hpp"
#include "../common/bit_matrix.hpp"

#include <vector>

namespace barcode::twod {

/**
 * @brief Detects and decodes Rectangular Micro QR (rMQR, ISO/IEC 23941) symbols
 *        from a binarized image.
 */
void decode_rmqr_from_matrix(const BitMatrix &bits, int32_t base_orientation,
                             std::vector<DecodedSymbol> &out_symbols);

/**
 * @brief High-level rMQR decoder operating on a GrayImageView.
 */
bool decode_rmqr_image(const GrayImageView &view, std::vector<DecodedSymbol> &out_symbols);

/**
 * @brief Directly decodes a sampled rMQR module matrix (e.g. 43x7 .. 139x17).
 */
bool decode_rmqr_module_matrix(const BitMatrix &modules, DecodedSymbol &out_symbol);

} // namespace barcode::twod

#endif // BARCODE_2D_RMQR_DECODER_HPP
