#include "planet_decoder.hpp"

#include "../../detection/postal_sampler.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

constexpr uint8_t kPlanetMasks[10] = {0b00111, 0b11100, 0b11010, 0b11001, 0b10110,
                                      0b10101, 0b10011, 0b01110, 0b01101, 0b01011};

int match_planet_digit(const BarState *bars) {
    uint8_t mask = 0;
    int tall = 0;
    for (int i = 0; i < 5; ++i) {
        mask <<= 1;
        if (bars[i] == BarState::Full || bars[i] == BarState::Ascender) {
            mask |= 1;
            ++tall;
        }
    }
    if (tall != 3) {
        return -1;
    }
    for (int d = 0; d < 10; ++d) {
        if (kPlanetMasks[d] == mask) {
            return d;
        }
    }
    return -1;
}

} // namespace

bool PlanetDecoder::decode_image(const GrayImageView &view, DecodedSymbol &out_symbol) const {
    auto bars = sample_postal_bars(view);
    if (bars.size() != 62 && bars.size() != 72) {
        return false;
    }
    if (bars.front() != BarState::Full || bars.back() != BarState::Full) {
        return false;
    }

    std::string digits;
    int sum = 0;
    for (size_t i = 1; i + 5 < bars.size(); i += 5) {
        int d = match_planet_digit(&bars[i]);
        if (d < 0) {
            return false;
        }
        digits.push_back(static_cast<char>('0' + d));
        sum += d;
    }
    if ((sum % 10) != 0 || digits.size() < 2) {
        return false;
    }

    out_symbol.format = BARCODE_FORMAT_USPS_PLANET;
    out_symbol.text = digits.substr(0, digits.size() - 1);
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = 0;
    out_symbol.bounding_box = barcode_rect_t{0, 0, view.width, view.height};
    out_symbol.decoder_id = "native_planet";
    return true;
}

} // namespace barcode
