#include "japanpost_decoder.hpp"

#include "../../detection/postal_sampler.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

// Japan Post (Kasutama) 4-state triplets: 0=Full, 1=Ascender, 2=Descender, 3=Tracker
struct JapanEntry {
    char sym;
    uint8_t check_val;
    uint8_t b0;
    uint8_t b1;
    uint8_t b2;
};

constexpr JapanEntry kJapanTable[19] = {
    {'1', 1, 0, 0, 3},  {'2', 2, 0, 2, 1},  {'3', 3, 2, 0, 1},  {'4', 4, 0, 1, 2},
    {'5', 5, 0, 3, 0},  {'6', 6, 2, 1, 0},  {'7', 7, 1, 0, 2},  {'8', 8, 1, 2, 0},
    {'9', 9, 3, 0, 0},  {'0', 0, 0, 3, 3},  {'-', 10, 3, 0, 3}, {'a', 11, 2, 1, 3},
    {'b', 12, 2, 3, 1}, {'c', 13, 1, 2, 3}, {'d', 14, 3, 2, 1}, {'e', 15, 1, 3, 2},
    {'f', 16, 3, 1, 2}, {'g', 17, 3, 3, 0}, {'h', 18, 0, 0, 0}};

uint8_t bar_to_code(BarState b) {
    switch (b) {
    case BarState::Full:
        return 0;
    case BarState::Ascender:
        return 1;
    case BarState::Descender:
        return 2;
    case BarState::Tracker:
        return 3;
    }
    return 3;
}

bool decode_japan_bars(const std::vector<BarState> &bars, int32_t orient, int32_t width,
                       int32_t height, DecodedSymbol &out_symbol) {
    if (bars.size() != 67) {
        return false;
    }
    // Start = Full, Descender (0, 2); Stop = Descender, Full (2, 0)
    if (bars[0] != BarState::Full || bars[1] != BarState::Descender ||
        bars[65] != BarState::Descender || bars[66] != BarState::Full) {
        return false;
    }

    char syms[21]{};
    int sum = 0;
    int check_val = 0;
    for (int i = 0; i < 21; ++i) {
        uint8_t c0 = bar_to_code(bars[static_cast<size_t>(2 + i * 3)]);
        uint8_t c1 = bar_to_code(bars[static_cast<size_t>(2 + i * 3 + 1)]);
        uint8_t c2 = bar_to_code(bars[static_cast<size_t>(2 + i * 3 + 2)]);
        int matched = -1;
        for (int k = 0; k < 19; ++k) {
            if (kJapanTable[k].b0 == c0 && kJapanTable[k].b1 == c1 && kJapanTable[k].b2 == c2) {
                matched = k;
                break;
            }
        }
        if (matched < 0) {
            return false;
        }
        syms[i] = kJapanTable[matched].sym;
        if (i < 20) {
            sum += kJapanTable[matched].check_val;
        } else {
            check_val = kJapanTable[matched].check_val;
        }
    }

    int expected_chk = 19 - (sum % 19);
    if (expected_chk == 19) {
        expected_chk = 0;
    }
    if (check_val != expected_chk) {
        return false;
    }

    // Reconstruct alphanumeric string and strip trailing 'd' pad symbols
    std::string text;
    bool hit_pad = false;
    for (int i = 0; i < 20;) {
        char c = syms[i];
        if (c == 'd') {
            hit_pad = true;
            ++i;
            continue;
        }
        if (hit_pad) {
            return false;
        }
        if ((c >= '0' && c <= '9') || c == '-') {
            text.push_back(c);
            ++i;
        } else if (c >= 'a' && c <= 'c' && i + 1 < 20 && syms[i + 1] >= '0' && syms[i + 1] <= '9') {
            int digit = syms[i + 1] - '0';
            char letter = '\0';
            if (c == 'a') {
                letter = static_cast<char>('A' + digit);
            } else if (c == 'b') {
                letter = static_cast<char>('K' + digit);
            } else if (digit <= 5) {
                letter = static_cast<char>('U' + digit);
            } else {
                return false;
            }
            text.push_back(letter);
            i += 2;
        } else {
            return false;
        }
    }

    if (text.empty()) {
        return false;
    }

    out_symbol.format = BARCODE_FORMAT_JAPAN_POST;
    out_symbol.text = std::move(text);
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = orient;
    out_symbol.bounding_box = barcode_rect_t{0, 0, width, height};
    out_symbol.decoder_id = "native_japanpost";
    return true;
}

} // namespace

bool JapanPostDecoder::decode_image(const GrayImageView &view, DecodedSymbol &out_symbol) const {
    auto bars = sample_postal_bars(view);
    if (bars.size() != 67) {
        return false;
    }
    if (decode_japan_bars(bars, 0, view.width, view.height, out_symbol)) {
        return true;
    }
    std::vector<BarState> rev_bars(bars.rbegin(), bars.rend());
    for (auto &b : rev_bars) {
        if (b == BarState::Ascender) {
            b = BarState::Descender;
        } else if (b == BarState::Descender) {
            b = BarState::Ascender;
        }
    }
    return decode_japan_bars(rev_bars, 180, view.width, view.height, out_symbol);
}

} // namespace barcode
