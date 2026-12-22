#include "auspost_decoder.hpp"

#include "../../detection/postal_sampler.hpp"
#include "postal_math.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

constexpr char kAusGdSet[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz #";

// N Table (2 bars -> 0..9): 0=Full, 1=Ascender, 2=Descender, 3=Tracker
constexpr uint8_t kAusNTable[10][2] = {{0, 0}, {0, 1}, {0, 2}, {1, 0}, {1, 1},
                                       {1, 2}, {2, 0}, {2, 1}, {2, 2}, {3, 0}};

// C Table (3 bars -> 0..63 in kAusGdSet)
constexpr uint8_t kAusCTable[64][3] = {
    {2, 2, 2}, {3, 0, 0}, {3, 0, 1}, {3, 0, 2}, {3, 1, 0}, {3, 1, 1}, {3, 1, 2}, {3, 2, 0},
    {3, 2, 1}, {3, 2, 2}, {0, 0, 0}, {0, 0, 1}, {0, 0, 2}, {0, 1, 0}, {0, 1, 1}, {0, 1, 2},
    {0, 2, 0}, {0, 2, 1}, {0, 2, 2}, {1, 0, 0}, {1, 0, 1}, {1, 0, 2}, {1, 1, 0}, {1, 1, 1},
    {1, 1, 2}, {1, 2, 0}, {1, 2, 1}, {1, 2, 2}, {2, 0, 0}, {2, 0, 1}, {2, 0, 2}, {2, 1, 0},
    {2, 1, 1}, {2, 1, 2}, {2, 2, 0}, {2, 2, 1}, {0, 2, 3}, {0, 3, 0}, {0, 3, 1}, {0, 3, 2},
    {0, 3, 3}, {1, 0, 3}, {1, 1, 3}, {1, 2, 3}, {1, 3, 0}, {1, 3, 1}, {1, 3, 2}, {1, 3, 3},
    {2, 0, 3}, {2, 1, 3}, {2, 2, 3}, {2, 3, 0}, {2, 3, 1}, {2, 3, 2}, {2, 3, 3}, {3, 0, 3},
    {3, 1, 3}, {3, 2, 3}, {3, 3, 0}, {3, 3, 1}, {3, 3, 2}, {3, 3, 3}, {0, 0, 3}, {0, 1, 3}};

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

int decode_aus_n(uint8_t a, uint8_t b) {
    for (int d = 0; d < 10; ++d) {
        if (kAusNTable[d][0] == a && kAusNTable[d][1] == b) {
            return d;
        }
    }
    return -1;
}

int decode_aus_c(uint8_t a, uint8_t b, uint8_t c) {
    for (int i = 0; i < 64; ++i) {
        if (kAusCTable[i][0] == a && kAusCTable[i][1] == b && kAusCTable[i][2] == c) {
            return i;
        }
    }
    return -1;
}

bool decode_auspost_bars(const std::vector<BarState> &bars, int32_t orient, int32_t width,
                         int32_t height, DecodedSymbol &out_symbol) {
    const size_t n = bars.size();
    if (n != 37 && n != 52 && n != 67) {
        return false;
    }
    // Start & Stop guards: Ascender (1), Tracker (3)
    if (bars[0] != BarState::Ascender || bars[1] != BarState::Tracker ||
        bars[n - 2] != BarState::Ascender || bars[n - 1] != BarState::Tracker) {
        return false;
    }

    const size_t body_len = n - 4;
    if ((body_len % 3) != 0) {
        return false;
    }
    const size_t num_syms = body_len / 3;
    std::vector<uint8_t> codewords(num_syms);
    for (size_t i = 0; i < num_syms; ++i) {
        uint8_t b0 = bar_to_code(bars[2 + i * 3]);
        uint8_t b1 = bar_to_code(bars[2 + i * 3 + 1]);
        uint8_t b2 = bar_to_code(bars[2 + i * 3 + 2]);
        codewords[i] = static_cast<uint8_t>((b0 << 4) | (b1 << 2) | b2);
    }

    // Verify GF(64) (x^6 + x + 1 = 0x43) Reed-Solomon 4 parity symbols
    if (!gf_rs_verify_syndromes(0x43u, 64u, 4, codewords.data(), codewords.size())) {
        return false;
    }

    // Data bars (excluding 4 RS check symbols = 12 bars)
    const size_t data_bars = body_len - 12;
    std::vector<uint8_t> d_codes(data_bars);
    for (size_t i = 0; i < data_bars; ++i) {
        d_codes[i] = bar_to_code(bars[2 + i]);
    }

    int f0 = decode_aus_n(d_codes[0], d_codes[1]);
    int f1 = decode_aus_n(d_codes[2], d_codes[3]);
    if (f0 < 0 || f1 < 0) {
        return false;
    }
    const int fcc = f0 * 10 + f1;

    barcode_format_t detected_fmt = BARCODE_FORMAT_AUSTRALIA_POST_STANDARD;
    if (fcc == 45) {
        detected_fmt = BARCODE_FORMAT_AUSTRALIA_POST_REPLY_PAID;
    } else if (fcc == 87) {
        detected_fmt = BARCODE_FORMAT_AUSTRALIA_POST_ROUTING;
    } else if (fcc == 92) {
        detected_fmt = BARCODE_FORMAT_AUSTRALIA_POST_REDIRECTION;
    } else if (fcc != 11 && fcc != 59 && fcc != 62 && fcc != 0) {
        return false;
    }

    std::string dpid;
    dpid.reserve(8);
    for (int i = 0; i < 8; ++i) {
        int digit = decode_aus_n(d_codes[4 + i * 2], d_codes[4 + i * 2 + 1]);
        if (digit < 0) {
            return false;
        }
        dpid.push_back(static_cast<char>('0' + digit));
    }

    std::string text = dpid;
    if (n > 37) {
        // Customer Information field starts at offset 20 after Start(2)
        size_t cust_end = data_bars;
        while (cust_end > 20 && d_codes[cust_end - 1] == 3) {
            --cust_end;
        }
        const size_t cust_bars = cust_end - 20;
        if (cust_bars > 0) {
            bool can_n = (cust_bars % 2 == 0);
            std::string n_str;
            if (can_n) {
                for (size_t i = 20; i < cust_end; i += 2) {
                    int digit = decode_aus_n(d_codes[i], d_codes[i + 1]);
                    if (digit < 0) {
                        can_n = false;
                        break;
                    }
                    n_str.push_back(static_cast<char>('0' + digit));
                }
            }
            if (can_n) {
                text += n_str;
            } else {
                // C-table (align cust_bars up to multiple of 3 if trailing filler was '3')
                size_t c_end = ((cust_bars + 2) / 3) * 3 + 20;
                if (c_end <= data_bars) {
                    for (size_t i = 20; i < c_end; i += 3) {
                        int idx = decode_aus_c(d_codes[i], d_codes[i + 1], d_codes[i + 2]);
                        if (idx < 0 || idx >= 64) {
                            return false;
                        }
                        text.push_back(kAusGdSet[idx]);
                    }
                }
            }
        }
    }

    out_symbol.format = detected_fmt;
    out_symbol.text = std::move(text);
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = orient;
    out_symbol.bounding_box = barcode_rect_t{0, 0, width, height};
    out_symbol.decoder_id = "native_auspost";
    return true;
}

} // namespace

bool AusPostDecoder::decode_image(const GrayImageView &view, DecodedSymbol &out_symbol) const {
    auto bars = sample_postal_bars(view);
    if (bars.size() != 37 && bars.size() != 52 && bars.size() != 67) {
        return false;
    }
    if (decode_auspost_bars(bars, 0, view.width, view.height, out_symbol)) {
        return true;
    }
    return decode_auspost_bars(reverse_flip_4state_bars(bars), 180, view.width, view.height,
                               out_symbol);
}

} // namespace barcode
