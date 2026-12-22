#include "mailmark_decoder.hpp"

#include "../../detection/postal_sampler.hpp"
#include "postal_math.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

constexpr char kSetA[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
constexpr char kSetL[] = "ABDEFGHJLNPQRSTUWXYZ";

constexpr char kMailmarkPostcodeFmt[6][9] = {
    {'A', 'N', 'A', 'N', 'L', 'L', 'N', 'L', 'S'}, {'A', 'A', 'N', 'N', 'L', 'L', 'N', 'L', 'S'},
    {'A', 'A', 'N', 'N', 'N', 'L', 'L', 'N', 'L'}, {'A', 'A', 'N', 'A', 'N', 'L', 'L', 'N', 'L'},
    {'A', 'N', 'N', 'L', 'L', 'N', 'L', 'S', 'S'}, {'A', 'N', 'N', 'N', 'L', 'L', 'N', 'L', 'S'}};

constexpr uint8_t kMailmarkSymOdd[32] = {
    0x01, 0x02, 0x04, 0x07, 0x08, 0x0B, 0x0D, 0x0E, 0x10, 0x13, 0x15, 0x16, 0x19, 0x1A, 0x1C, 0x1F,
    0x20, 0x23, 0x25, 0x26, 0x29, 0x2A, 0x2C, 0x2F, 0x31, 0x32, 0x34, 0x37, 0x38, 0x3B, 0x3D, 0x3E};

constexpr uint8_t kMailmarkSymEven[30] = {
    0x03, 0x05, 0x06, 0x09, 0x0A, 0x0C, 0x0F, 0x11, 0x12, 0x14, 0x17, 0x18, 0x1B, 0x1D, 0x1E,
    0x21, 0x22, 0x24, 0x27, 0x28, 0x2B, 0x2D, 0x2E, 0x30, 0x33, 0x35, 0x36, 0x39, 0x3A, 0x3C};

constexpr uint8_t kMailmarkExtC[22] = {3, 5, 7, 11, 13, 14, 16, 17, 19, 0,  1,
                                       2, 4, 6, 8,  9,  10, 12, 15, 18, 20, 21};

constexpr uint8_t kMailmarkExtL[26] = {2, 5, 7, 8, 13, 14, 15, 16, 21, 22, 23, 0,  1,
                                       3, 4, 6, 9, 10, 11, 12, 17, 18, 19, 20, 24, 25};

int find_sym(const uint8_t *tbl, int len, uint8_t v) {
    for (int i = 0; i < len; ++i) {
        if (tbl[i] == v) {
            return i;
        }
    }
    return -1;
}

bool decode_mailmark_bars(const std::vector<BarState> &bars, int32_t orient, int32_t width,
                          int32_t height, DecodedSymbol &out_symbol) {
    if (bars.size() != 66 && bars.size() != 78) {
        return false;
    }
    const int length = (bars.size() == 66) ? 22 : 26;
    const int data_top = (length == 22) ? 15 : 18;
    const int data_step = (length == 22) ? 8 : 10;
    const int check_count = (length == 22) ? 6 : 7;

    uint8_t extender[26]{};
    for (int i = 0; i < length; ++i) {
        uint8_t ext = 0;
        for (int j = 0; j < 3; ++j) {
            BarState st = bars[static_cast<size_t>(i * 3 + j)];
            uint8_t hi = static_cast<uint8_t>(1u << (5 - j));
            uint8_t lo = static_cast<uint8_t>(1u << (2 - j));
            if (st == BarState::Full) {
                ext = static_cast<uint8_t>(ext | hi | lo);
            } else if (st == BarState::Ascender) {
                ext = static_cast<uint8_t>(ext | ((i % 2) ? lo : hi));
            } else if (st == BarState::Descender) {
                ext = static_cast<uint8_t>(ext | ((i % 2) ? hi : lo));
            }
        }
        extender[i] = ext;
    }

    uint8_t syms[26]{};
    for (int i = 0; i < length; ++i) {
        uint8_t ext_val = (length == 22) ? extender[kMailmarkExtC[i]] : extender[kMailmarkExtL[i]];
        int decoded = (i <= data_step) ? find_sym(kMailmarkSymEven, 30, ext_val)
                                       : find_sym(kMailmarkSymOdd, 32, ext_val);
        if (decoded < 0) {
            return false;
        }
        syms[i] = static_cast<uint8_t>(decoded);
    }

    // Verify GF(32) (x^5 + x^2 + 1 = 0x25) Reed-Solomon syndromes over all symbols
    if (!gf_rs_verify_syndromes(0x25u, 32u, check_count, syms, static_cast<size_t>(length))) {
        return false;
    }

    Uint128 cdv{};
    for (int j = 0; j <= data_step; ++j) {
        cdv.mul_add(30, syms[j]);
    }
    for (int j = data_step + 1; j <= data_top; ++j) {
        cdv.mul_add(32, syms[j]);
    }

    int version_id = static_cast<int>(cdv.div_mod(4)) + 1;
    int format = static_cast<int>(cdv.div_mod(5));
    int mail_class = static_cast<int>(cdv.div_mod(15));
    uint64_t supply_chain = cdv.div_mod((length == 22) ? 100ULL : 1000000ULL);
    uint64_t item_id = cdv.div_mod(100000000ULL);

    // Remaining value is destination_postcode
    if (cdv.w[2] != 0 || cdv.w[3] != 0) {
        return false;
    }
    uint64_t dpc = cdv.lo64();

    char postcode[10]{};
    if (dpc == 0) {
        std::string intl = "XY11     ";
        for (int i = 0; i < 9; ++i) {
            postcode[i] = intl[static_cast<size_t>(i)];
        }
    } else {
        static constexpr uint64_t kOffsets[6] = {
            1ULL,
            1ULL + 5408000000ULL,
            1ULL + 5408000000ULL + 5408000000ULL,
            1ULL + 5408000000ULL + 5408000000ULL + 54080000000ULL,
            1ULL + 5408000000ULL + 5408000000ULL + 54080000000ULL + 140608000000ULL,
            1ULL + 5408000000ULL + 5408000000ULL + 54080000000ULL + 140608000000ULL + 208000000ULL};
        int ptype = 0;
        uint64_t b = 0;
        for (int pt = 6; pt >= 1; --pt) {
            if (dpc >= kOffsets[pt - 1]) {
                ptype = pt;
                b = dpc - kOffsets[pt - 1];
                break;
            }
        }
        if (ptype == 0) {
            return false;
        }
        const char *pat = kMailmarkPostcodeFmt[ptype - 1];
        for (int i = 8; i >= 0; --i) {
            switch (pat[i]) {
            case 'A':
                postcode[i] = kSetA[b % 26];
                b /= 26;
                break;
            case 'L':
                postcode[i] = kSetL[b % 20];
                b /= 20;
                break;
            case 'N':
                postcode[i] = static_cast<char>('0' + (b % 10));
                b /= 10;
                break;
            default:
                postcode[i] = ' ';
                break;
            }
        }
        if (b != 0) {
            return false;
        }
    }

    std::string text;
    text.reserve(static_cast<size_t>(length));
    text.push_back(static_cast<char>('0' + format));
    text.push_back(static_cast<char>('0' + version_id));
    text.push_back(
        static_cast<char>(mail_class < 10 ? ('0' + mail_class) : ('A' + mail_class - 10)));

    int sc_digits = (length == 22) ? 2 : 6;
    std::string sc(static_cast<size_t>(sc_digits), '0');
    for (int i = sc_digits - 1; i >= 0; --i) {
        sc[static_cast<size_t>(i)] = static_cast<char>('0' + (supply_chain % 10));
        supply_chain /= 10;
    }
    text += sc;

    std::string iid(8, '0');
    for (int i = 7; i >= 0; --i) {
        iid[static_cast<size_t>(i)] = static_cast<char>('0' + (item_id % 10));
        item_id /= 10;
    }
    text += iid;
    text.append(postcode, 9);

    // Trim trailing padding spaces when returning normalized text? Keep trimmed unless non-padded
    while (!text.empty() && text.back() == ' ') {
        text.pop_back();
    }

    out_symbol.format = BARCODE_FORMAT_ROYAL_MAIL_MAILMARK;
    out_symbol.text = std::move(text);
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = orient;
    out_symbol.bounding_box = barcode_rect_t{0, 0, width, height};
    out_symbol.decoder_id = "native_mailmark";
    return true;
}

} // namespace

bool MailmarkDecoder::decode_image(const GrayImageView &view, DecodedSymbol &out_symbol) const {
    auto bars = sample_postal_bars(view);
    if (bars.size() != 66 && bars.size() != 78) {
        return false;
    }
    if (decode_mailmark_bars(bars, 0, view.width, view.height, out_symbol)) {
        return true;
    }
    return decode_mailmark_bars(reverse_flip_4state_bars(bars), 180, view.width, view.height,
                                out_symbol);
}

} // namespace barcode
