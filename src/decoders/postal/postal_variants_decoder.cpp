#include "postal_variants_decoder.hpp"

#include "../../detection/postal_sampler.hpp"
#include "postal_math.hpp"
#include "rm4scc_decoder.hpp"

#include <cctype>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

int bar_to_hadt(BarState s) {
    switch (s) {
    case BarState::Full:
        return 0; // H
    case BarState::Ascender:
        return 1; // A
    case BarState::Descender:
        return 2; // D
    case BarState::Tracker:
        return 3; // T
    }
    return -1;
}

uint8_t bars3_to_sym(const BarState *b) {
    return static_cast<uint8_t>((bar_to_hadt(b[0]) << 4) | (bar_to_hadt(b[1]) << 2) |
                                bar_to_hadt(b[2]));
}

uint8_t bars2_to_sym(const BarState *b) {
    return static_cast<uint8_t>((bar_to_hadt(b[0]) << 2) | bar_to_hadt(b[1]));
}

// US Patent 5,602,382 Table 1 & Table 2 (H=0, A=1, D=2, T=3)
char decode_postbar_a(const BarState *b) {
    static constexpr uint8_t kABars[26] = {
        0b000010, 0b000100, 0b000101, 0b000110, 0b001000, 0b001001, 0b001010, 0b000001, 0b010001,
        0b010010, 0b010100, 0b010101, 0b000000, 0b011000, 0b011001, 0b011010, 0b100000, 0b100001,
        0b100010, 0b100100, 0b100101, 0b100110, 0b101000, 0b101001, 0b101010, 0b010000};
    const uint8_t v = bars3_to_sym(b);
    for (int i = 0; i < 26; ++i) {
        if (kABars[i] == v) {
            return static_cast<char>('A' + i);
        }
    }
    return '\0';
}

char decode_postbar_n(const BarState *b) {
    static constexpr uint8_t kNBars[10] = {0b0000, 0b0001, 0b0010, 0b0100, 0b0101,
                                           0b0110, 0b1000, 0b1001, 0b1010, 0b1100};
    const uint8_t v = bars2_to_sym(b);
    for (int i = 0; i < 10; ++i) {
        if (kNBars[i] == v) {
            return static_cast<char>('0' + i);
        }
    }
    return '\0';
}

char decode_postbar_z(const BarState *b) {
    static constexpr char kZChars[38] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    static constexpr uint8_t kZBars[37] = {
        0b000011, 0b000000, 0b000001, 0b000010, 0b000100, 0b000101, 0b000110, 0b001000,
        0b001001, 0b001010, 0b010000, 0b010001, 0b010010, 0b010100, 0b010101, 0b010110,
        0b011000, 0b011001, 0b011010, 0b100000, 0b100001, 0b100010, 0b100100, 0b100101,
        0b100110, 0b101000, 0b101001, 0b101010, 0b110000, 0b110001, 0b110010, 0b110100,
        0b110101, 0b110110, 0b111000, 0b111001, 0b111010};
    const uint8_t v = bars3_to_sym(b);
    for (int i = 0; i < 37; ++i) {
        if (kZBars[i] == v) {
            return kZChars[i];
        }
    }
    return '\0';
}

bool decode_postbar_dir(const std::vector<BarState> &bars, barcode_format_t target_format,
                        int32_t orientation_deg, DecodedSymbol &out_symbol) {
    size_t expected_bars = 0;
    int nc = 0;
    if (target_format == BARCODE_FORMAT_POSTBAR_C10) {
        expected_bars = 56;
        nc = 10;
    } else if (target_format == BARCODE_FORMAT_POSTBAR_G12) {
        expected_bars = 49;
        nc = 4;
    } else if (target_format == BARCODE_FORMAT_POSTBAR_D22) {
        expected_bars = 79;
        nc = 4;
    } else {
        return false;
    }

    if (bars.size() != expected_bars) {
        return false;
    }
    if (bars[0] != BarState::Ascender || bars[1] != BarState::Tracker ||
        bars[expected_bars - 2] != BarState::Ascender ||
        bars[expected_bars - 1] != BarState::Tracker) {
        return false;
    }

    const size_t rs_bars = (target_format == BARCODE_FORMAT_POSTBAR_C10) ? 48 : (expected_bars - 4);
    const size_t total_syms = rs_bars / 3;
    std::vector<uint8_t> syms(total_syms);
    for (size_t i = 0; i < total_syms; ++i) {
        syms[i] = bars3_to_sym(&bars[2 + i * 3]);
    }
    if (!gf_rs_verify_syndromes(67, 64, nc, syms.data(), total_syms)) {
        return false;
    }

    std::string text;
    const char dci = decode_postbar_z(&bars[2]);
    if (dci == '\0') {
        return false;
    }
    text.push_back(dci);

    if (target_format == BARCODE_FORMAT_POSTBAR_C10) {
        if (dci < 'V' || dci > 'Z') {
            return false;
        }
        size_t pos = 5;
        for (int i = 0; i < 3; ++i) {
            char a = decode_postbar_a(&bars[pos]);
            char n = decode_postbar_n(&bars[pos + 3]);
            if (a == '\0' || n == '\0') {
                return false;
            }
            text.push_back(a);
            text.push_back(n);
            pos += 5;
        }
        for (int i = 0; i < 4; ++i) {
            int b = bar_to_hadt(bars[50 + i]);
            if (b < 0 || b > 3) {
                return false;
            }
            text.push_back(static_cast<char>('0' + b));
        }
    } else if (target_format == BARCODE_FORMAT_POSTBAR_G12) {
        if (dci < '1' || dci > '9') {
            return false;
        }
        for (int i = 0; i < 3; ++i) {
            char n = decode_postbar_n(&bars[5 + i * 2]);
            if (n == '\0') {
                return false;
            }
            text.push_back(n);
        }
        for (int i = 0; i < 8; ++i) {
            char z = decode_postbar_z(&bars[11 + i * 3]);
            if (z == '\0') {
                return false;
            }
            text.push_back(z);
        }
    } else if (target_format == BARCODE_FORMAT_POSTBAR_D22) {
        if (dci < 'A' || dci > 'L') {
            return false;
        }
        size_t pos = 5;
        for (int i = 0; i < 3; ++i) {
            char a = decode_postbar_a(&bars[pos]);
            char n = decode_postbar_n(&bars[pos + 3]);
            if (a == '\0' || n == '\0') {
                return false;
            }
            text.push_back(a);
            text.push_back(n);
            pos += 5;
        }
        for (int i = 0; i < 15; ++i) {
            char z = decode_postbar_z(&bars[20 + i * 3]);
            if (z == '\0') {
                return false;
            }
            text.push_back(z);
        }
    }

    out_symbol.format = target_format;
    out_symbol.text = std::move(text);
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = orientation_deg;
    out_symbol.bounding_box = barcode_rect_t{0, 0, 0, 0};
    out_symbol.decoder_id = "native_postbar";
    return true;
}

} // namespace

bool PostalVariantDecoder::decode_image(const GrayImageView &view,
                                        DecodedSymbol &out_symbol) const {
    if (target_format_ == BARCODE_FORMAT_SINGAPORE_POST) {
        Rm4sccDecoder rm4;
        DecodedSymbol tmp;
        if (!rm4.decode_image(view, tmp) || tmp.text.size() != 6) {
            return false;
        }
        for (char c : tmp.text) {
            if (!std::isdigit(static_cast<unsigned char>(c))) {
                return false;
            }
        }
        out_symbol = tmp;
        out_symbol.format = BARCODE_FORMAT_SINGAPORE_POST;
        out_symbol.decoder_id = "native_postal_variant";
        return true;
    }

    const std::vector<BarState> bars = sample_postal_bars(view);
    if (decode_postbar_dir(bars, target_format_, 0, out_symbol)) {
        return true;
    }
    const std::vector<BarState> rev = reverse_flip_4state_bars(bars);
    return decode_postbar_dir(rev, target_format_, 180, out_symbol);
}

} // namespace barcode
