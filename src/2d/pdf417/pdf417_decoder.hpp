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

/**
 * @brief Decodes a length-prefixed ISO/IEC 15438 PDF417/MicroPDF417 codeword stream
 *        into raw payload bytes and text. Shared with the MicroPDF417 decoder.
 */
bool decode_pdf417_stream(const std::vector<int> &cw, std::vector<uint8_t> &out_payload,
                          std::string &out_text);

/**
 * @brief Decodes a length-prefixed PDF417 codeword stream and extracts optional
 *        Macro PDF417 control block metadata (ISO/IEC 15438 §5.4.4).
 */
bool decode_pdf417_stream_with_macro(const std::vector<int> &cw, std::vector<uint8_t> &out_payload,
                                     std::string &out_text, MacroPdf417Info &out_macro);

/**
 * @brief Looks up a 17-bit PDF417 bar/space symbol pattern and returns its codeword
 *        (0..928) and cluster (0, 3, 6), or -1 if invalid.
 */
int lookup_pdf417_symbol_codeword(uint32_t symbol_17bit, int &out_cluster);

/**
 * @brief Converts an 8-run PDF417 codeword bar/space sequence into a codeword and cluster.
 */
int pdf417_runs8_to_codeword(const int runs[8], int &out_cluster);

} // namespace barcode::twod

#endif // BARCODE_2D_PDF417_DECODER_HPP
