#ifndef BARCODE_2D_QR_MODEL1_DECODER_HPP
#define BARCODE_2D_QR_MODEL1_DECODER_HPP

#include "../../decoders/common/decoder_interface.hpp"
#include "../common/bit_matrix.hpp"

#include <vector>

namespace barcode::twod {

/**
 * @brief Detects and decodes QR Code Model 1 (ISO/IEC 18004:2000 Annex M, Versions 1-14)
 *        distinct from Model 2.
 */
void decode_qr_model1_from_matrix(const BitMatrix &bits, int32_t base_orientation,
                                  std::vector<DecodedSymbol> &out_symbols);

/**
 * @brief Directly decodes a sampled QR Code Model 1 module matrix (size = 17 + 4 * version).
 */
bool decode_qr_model1_module_matrix(const BitMatrix &modules, DecodedSymbol &out_symbol);

} // namespace barcode::twod

#endif // BARCODE_2D_QR_MODEL1_DECODER_HPP
