#include "rm4scc_decoder.hpp"

#include "../../detection/postal_sampler.hpp"
#include "postal_math.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

// RM4SCC 4-bar encoding: 2 bits per bar (0=T, 1=A, 2=D, 3=F)
struct Rm4Entry {
    char ch;
    uint8_t top;
    uint8_t bot;
};

constexpr Rm4Entry kRm4Table[36] = {
    {'0', 0b0011, 0b0011}, {'1', 0b0011, 0b0101}, {'2', 0b0011, 0b0110}, {'3', 0b0011, 0b1001},
    {'4', 0b0011, 0b1010}, {'5', 0b0011, 0b1100}, {'6', 0b0101, 0b0011}, {'7', 0b0101, 0b0101},
    {'8', 0b0101, 0b0110}, {'9', 0b0101, 0b1001}, {'A', 0b0101, 0b1010}, {'B', 0b0101, 0b1100},
    {'C', 0b0110, 0b0011}, {'D', 0b0110, 0b0101}, {'E', 0b0110, 0b0110}, {'F', 0b0110, 0b1001},
    {'G', 0b0110, 0b1010}, {'H', 0b0110, 0b1100}, {'I', 0b1001, 0b0011}, {'J', 0b1001, 0b0101},
    {'K', 0b1001, 0b0110}, {'L', 0b1001, 0b1001}, {'M', 0b1001, 0b1010}, {'N', 0b1001, 0b1100},
    {'O', 0b1010, 0b0011}, {'P', 0b1010, 0b0101}, {'Q', 0b1010, 0b0110}, {'R', 0b1010, 0b1001},
    {'S', 0b1010, 0b1010}, {'T', 0b1010, 0b1100}, {'U', 0b1100, 0b0011}, {'V', 0b1100, 0b0101},
    {'W', 0b1100, 0b0110}, {'X', 0b1100, 0b1001}, {'Y', 0b1100, 0b1010}, {'Z', 0b1100, 0b1100}};

int match_rm4_idx(const BarState *bars) {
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
    for (int i = 0; i < 36; ++i) {
        if (kRm4Table[i].top == top && kRm4Table[i].bot == bot) {
            return i;
        }
    }
    return -1;
}

bool decode_rm4_bars(const std::vector<BarState> &bars, int32_t orient, int32_t width,
                     int32_t height, DecodedSymbol &out_symbol) {
    if (bars.size() < 10 || (bars.size() - 2) % 4 != 0) {
        return false;
    }
    if (bars.front() != BarState::Ascender || bars.back() != BarState::Full) {
        return false;
    }

    std::vector<int> indices;
    std::string text;
    for (size_t i = 1; i + 4 < bars.size(); i += 4) {
        int idx = match_rm4_idx(&bars[i]);
        if (idx < 0) {
            return false;
        }
        indices.push_back(idx);
        text.push_back(kRm4Table[idx].ch);
    }
    if (indices.size() < 2) {
        return false;
    }

    // Verify Royal Mail Mod-6 row (top) & column (bottom) check character (1..6)
    int row_sum = 0;
    int col_sum = 0;
    for (size_t i = 0; i + 1 < indices.size(); ++i) {
        row_sum += (indices[i] / 6) + 1;
        col_sum += (indices[i] % 6) + 1;
    }
    int exp_row = (row_sum % 6 == 0) ? 6 : (row_sum % 6);
    int exp_col = (col_sum % 6 == 0) ? 6 : (col_sum % 6);
    int chk_idx = indices.back();
    if (((chk_idx / 6) + 1) != exp_row || ((chk_idx % 6) + 1) != exp_col) {
        return false;
    }

    out_symbol.format = BARCODE_FORMAT_ROYAL_MAIL_RM4SCC;
    out_symbol.text = text.substr(0, text.size() - 1);
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = orient;
    out_symbol.bounding_box = barcode_rect_t{0, 0, width, height};
    out_symbol.decoder_id = "native_rm4scc";
    return true;
}

} // namespace

bool Rm4sccDecoder::decode_image(const GrayImageView &view, DecodedSymbol &out_symbol) const {
    auto bars = sample_postal_bars(view);
    if (bars.size() < 10 || (bars.size() - 2) % 4 != 0) {
        return false;
    }
    if (decode_rm4_bars(bars, 0, view.width, view.height, out_symbol)) {
        return true;
    }
    return decode_rm4_bars(reverse_flip_4state_bars(bars), 180, view.width, view.height,
                           out_symbol);
}

} // namespace barcode
