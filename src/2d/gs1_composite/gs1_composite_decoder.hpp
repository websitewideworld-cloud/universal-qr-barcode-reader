#ifndef BARCODE_2D_GS1_COMPOSITE_DECODER_HPP
#define BARCODE_2D_GS1_COMPOSITE_DECODER_HPP

#include "../../decoders/common/decoder_interface.hpp"
#include "../common/bit_matrix.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace barcode::twod {

/**
 * @brief Decodes an ISO/IEC 24723 GS1 Composite bitstring ('0'/'1' chars or MSB-first bytes)
 *        into GS1 element strings (using 0x1D as FNC1 group separator).
 */
bool decode_gs1_composite_bitstring(const std::string &bits, std::string &out_gs1_text);

/**
 * @brief Decodes a GS1 Composite CC-B / CC-C byte-compacted payload into GS1 element strings.
 */
bool decode_gs1_composite_bytes(const std::vector<uint8_t> &bytes, std::string &out_gs1_text);

/**
 * @brief Unpacks base-928 CC-A data codewords (chunks of up to 7 codewords -> 69 bits)
 *        into a '0'/'1' bitstring.
 */
std::string unpack_cca_base928(const std::vector<int> &codewords, int data_count);

/**
 * @brief Detects and decodes GS1 Composite CC-A 2D components (ISO/IEC 24723 Table 9-11)
 *        from a binarized image.
 */
void decode_cca_from_matrix(const BitMatrix &bits, int32_t base_orientation,
                            std::vector<DecodedSymbol> &out_symbols);

} // namespace barcode::twod

#endif // BARCODE_2D_GS1_COMPOSITE_DECODER_HPP
