#include "code32_decoder.hpp"

#include "../common/code39_decoder.hpp"

#include <cstdint>
#include <cstdio>
#include <string>

namespace barcode {
namespace {

constexpr char kCode32Alphabet[] = "0123456789BCDFGHJKLMNPQRSTUVWXYZ";

int code32_char_val(char ch) {
    for (int i = 0; i < 32; ++i) {
        if (kCode32Alphabet[i] == ch) {
            return i;
        }
    }
    return -1;
}

bool verify_code32_checksum(uint32_t value) {
    uint32_t check = value % 10;
    uint32_t body = value / 10;
    uint32_t sum = 0;
    for (int i = 0; i < 8; ++i) {
        uint32_t d = body % 10;
        body /= 10;
        if (i % 2 == 0) {
            uint32_t dbl = d * 2;
            sum += (dbl / 10) + (dbl % 10);
        } else {
            sum += d;
        }
    }
    return (sum % 10) == check;
}

} // namespace

bool Code32Decoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
                                    int32_t row_y, DecodedSymbol &out_symbol) const {
    Code39Decoder c39;
    DecodedSymbol tmp;
    if (!c39.decode_scanline(runs, starts_with_bar, row_y, tmp)) {
        return false;
    }
    if (tmp.text.size() != 6) {
        return false;
    }
    uint32_t val = 0;
    for (char ch : tmp.text) {
        int v = code32_char_val(ch);
        if (v < 0) {
            return false;
        }
        val = val * 32u + static_cast<uint32_t>(v);
    }
    if (!verify_code32_checksum(val)) {
        return false;
    }

    char buf[16];
    std::snprintf(buf, sizeof(buf), "A%09u", val);
    out_symbol.format = BARCODE_FORMAT_CODE_32;
    out_symbol.text = buf;
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = tmp.orientation_degrees;
    out_symbol.bounding_box = tmp.bounding_box;
    out_symbol.decoder_id = "native_code32";
    return true;
}

} // namespace barcode
