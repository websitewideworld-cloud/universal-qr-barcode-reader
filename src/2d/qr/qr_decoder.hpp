#ifndef BARCODE_2D_QR_DECODER_HPP
#define BARCODE_2D_QR_DECODER_HPP

#include "../../decoders/common/decoder_interface.hpp"
#include "../common/bit_matrix.hpp"

#include <vector>

namespace barcode::twod {

/**
 * @brief Decodes all valid QR Code Model 2 symbols (versions 1..40, EC L/M/Q/H,
 *        all 8 masks, Numeric/Alphanumeric/Byte/Kanji/ECI/FNC1/Structured Append)
 *        found in the given binarized image.
 */
void decode_qr_from_matrix(const BitMatrix &bits, int32_t base_orientation,
                           std::vector<DecodedSymbol> &out_symbols);

/**
 * @brief Decodes all valid Micro QR Code symbols (M1, M2, M3, M4) found in the
 *        given binarized image.
 */
void decode_micro_qr_from_matrix(const BitMatrix &bits, int32_t base_orientation,
                                 std::vector<DecodedSymbol> &out_symbols);

/**
 * @brief High-level QR Code + Micro QR decoder running on a GrayImageView.
 */
bool decode_qr_image(const GrayImageView &view, std::vector<DecodedSymbol> &out_symbols);

/**
 * @brief Directly decodes an already-sampled QR Model 2 module matrix (useful for unit tests).
 */
bool decode_qr_module_matrix(const BitMatrix &modules, DecodedSymbol &out_symbol);

/**
 * @brief Directly decodes an already-sampled Micro QR module matrix (useful for unit tests).
 */
bool decode_micro_qr_module_matrix(const BitMatrix &modules, DecodedSymbol &out_symbol);

/**
 * @brief Parses an error-corrected QR Model 2 payload byte stream (stops cleanly at 0000
 * terminator, preserving public data ahead of any SQRC private-data segment).
 */
bool decode_qr_payload_stream(const std::vector<uint8_t> &data, int version,
                              std::vector<uint8_t> &out_payload, std::string &out_text);

} // namespace barcode::twod

#endif // BARCODE_2D_QR_DECODER_HPP
