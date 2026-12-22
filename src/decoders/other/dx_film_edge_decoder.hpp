#ifndef BARCODE_INTERNAL_DX_FILM_EDGE_DECODER_HPP
#define BARCODE_INTERNAL_DX_FILM_EDGE_DECODER_HPP

#include "../common/decoder_interface.hpp"

namespace barcode {

class DxFilmEdgeDecoder final : public OneDDecoder {
  public:
    barcode_format_t format() const override { return BARCODE_FORMAT_DX_FILM_EDGE; }

    const char *decoder_id() const override { return "native_dx_film_edge"; }

    bool decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar, int32_t row_y,
                         DecodedSymbol &out_symbol) const override;
};

} // namespace barcode

#endif // BARCODE_INTERNAL_DX_FILM_EDGE_DECODER_HPP
