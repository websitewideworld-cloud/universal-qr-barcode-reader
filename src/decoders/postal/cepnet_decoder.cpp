#include "cepnet_decoder.hpp"

#include "../../detection/postal_sampler.hpp"

#include <cstdint>
#include <string>

namespace barcode {
namespace {

constexpr uint8_t kCepNetMasks[10] = {0b11000, 0b00011, 0b00101, 0b00110, 0b01001,
                                      0b01010, 0b01100, 0b10001, 0b10010, 0b10100};

int match_cepnet_digit(const BarState *bars) {
    uint8_t mask = 0;
    int tall = 0;
    for (int i = 0; i < 5; ++i) {
        mask <<= 1;
        if (bars[i] == BarState::Full || bars[i] == BarState::Ascender) {
            mask |= 1;
            ++tall;
        }
    }
    if (tall != 2) {
        return -1;
    }
    for (int d = 0; d < 10; ++d) {
        if (kCepNetMasks[d] == mask) {
            return d;
        }
    }
    return -1;
}

} // namespace

bool CepNetDecoder::decode_image(const GrayImageView &view, DecodedSymbol &out_symbol) const {
    auto bars = sample_postal_bars(view);
    // CEPNet is 8-digit POSTNET: 1(F) + 8*5 + 5(check) + 1(F) = 47 bars
    if (bars.size() != 47 || bars.front() != BarState::Full || bars.back() != BarState::Full) {
        return false;
    }

    std::string digits;
    int sum = 0;
    for (size_t i = 1; i + 5 < bars.size(); i += 5) {
        int d = match_cepnet_digit(&bars[i]);
        if (d < 0) {
            return false;
        }
        digits.push_back(static_cast<char>('0' + d));
        sum += d;
    }
    if ((sum % 10) != 0 || digits.size() != 9) {
        return false;
    }

    out_symbol.format = BARCODE_FORMAT_BRAZILIAN_CEPNET;
    out_symbol.text = digits.substr(0, 8);
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = 0;
    out_symbol.bounding_box = barcode_rect_t{0, 0, view.width, view.height};
    out_symbol.decoder_id = "native_cepnet";
    return true;
}

} // namespace barcode
