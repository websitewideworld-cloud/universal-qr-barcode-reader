#ifndef BARCODE_INTERNAL_DATABAR_OMNI_DECODER_HPP
#define BARCODE_INTERNAL_DATABAR_OMNI_DECODER_HPP

#include "decoder_interface.hpp"

namespace barcode {

struct DataBar14Pair {
    int left_val = 0;
    int left_chk = 0;
    int right_val = 0;
    int right_chk = 0;
    int finder = -1; // 0..8
};

bool decode_databar14_pair(const int32_t *pair_runs, bool right_pair, DataBar14Pair &out_pair);
bool verify_databar14_checksum(const DataBar14Pair &left_p, const DataBar14Pair &right_p,
                               uint64_t &out_val13);

class DataBarOmniDecoder final : public OneDDecoder {
  public:
    barcode_format_t format() const override { return BARCODE_FORMAT_GS1_DATABAR_OMNIDIRECTIONAL; }

    const char *decoder_id() const override { return "native_databar_omni"; }

    bool decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar, int32_t row_y,
                         DecodedSymbol &out_symbol) const override;
};

} // namespace barcode

#endif // BARCODE_INTERNAL_DATABAR_OMNI_DECODER_HPP
