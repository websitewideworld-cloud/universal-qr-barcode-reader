#include "kix_decoder.hpp"

#include "../../detection/postal_sampler.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

struct KixEntry {
    char ch;
    uint8_t top;
    uint8_t bot;
};

constexpr KixEntry kKixTable[36] = {
    {'0', 0b0011, 0b0011}, {'1', 0b0011, 0b0101}, {'2', 0b0011, 0b0110}, {'3', 0b0011, 0b1001},
    {'4', 0b0011, 0b1010}, {'5', 0b0011, 0b1100}, {'6', 0b0101, 0b0011}, {'7', 0b0101, 0b0101},
    {'8', 0b0101, 0b0110}, {'9', 0b0101, 0b1001}, {'A', 0b0101, 0b1010}, {'B', 0b0101, 0b1100},
    {'C', 0b0110, 0b0011}, {'D', 0b0110, 0b0101}, {'E', 0b0110, 0b0110}, {'F', 0b0110, 0b1001},
    {'G', 0b0110, 0b1010}, {'H', 0b0110, 0b1100}, {'I', 0b1001, 0b0011}, {'J', 0b1001, 0b0101},
    {'K', 0b1001, 0b0110}, {'L', 0b1001, 0b1001}, {'M', 0b1001, 0b1010}, {'N', 0b1001, 0b1100},
    {'O', 0b1010, 0b0011}, {'P', 0b1010, 0b0101}, {'Q', 0b1010, 0b0110}, {'R', 0b1010, 0b1001},
    {'S', 0b1010, 0b1010}, {'T', 0b1010, 0b1100}, {'U', 0b1100, 0b0011}, {'V', 0b1100, 0b0101},
    {'W', 0b1100, 0b0110}, {'X', 0b1100, 0b1001}, {'Y', 0b1100, 0b1010}, {'Z', 0b1100, 0b1100}};

char match_kix_char(const BarState *bars) {
    uint8_t top = 0;
    uint8_t bot = 0;
    for (int i = 0; i < 4; ++i) {
        top <<= 1;
        bot <<= 1;
        if (bars[i] == BarState::Ascender || bars[i] == BarState::Full) {
            top |= 1;
        }
        if (bars[i] == BarState::Descender || bars[i] == BarState::Full) {
            bot |= 1;
        }
    }
    for (const auto &e : kKixTable) {
        if (e.top == top && e.bot == bot) {
            return e.ch;
        }
    }
    return '\0';
}

} // namespace

bool KixDecoder::decode_image(const GrayImageView &view, DecodedSymbol &out_symbol) const {
    auto bars = sample_postal_bars(view);
    if (bars.size() != 24 && bars.size() != 44) {
        return false;
    }

    std::string text;
    for (size_t i = 0; i + 3 < bars.size(); i += 4) {
        char ch = match_kix_char(&bars[i]);
        if (ch == '\0') {
            return false;
        }
        text.push_back(ch);
    }

    out_symbol.format = BARCODE_FORMAT_DUTCH_POST_KIX;
    out_symbol.text = std::move(text);
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = 0;
    out_symbol.bounding_box = barcode_rect_t{0, 0, view.width, view.height};
    out_symbol.decoder_id = "native_kix";
    return true;
}

} // namespace barcode
