#include "extended_variants_decoder.hpp"

#include "code128_decoder.hpp"
#include "code93_decoder.hpp"
#include "telepen_decoder.hpp"

#include <string>

namespace barcode {
namespace {

int hibc_mod43_val(char c) {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'A' && c <= 'Z') {
        return 10 + (c - 'A');
    }
    switch (c) {
    case '-':
        return 36;
    case '.':
        return 37;
    case ' ':
        return 38;
    case '$':
        return 39;
    case '/':
        return 40;
    case '+':
        return 41;
    case '%':
        return 42;
    default:
        return -1;
    }
}

bool verify_hibc_mod43(const std::string &s) {
    if (s.size() < 3 || s[0] != '+') {
        return false;
    }
    int sum = 0;
    for (size_t i = 0; i + 1 < s.size(); ++i) {
        int v = hibc_mod43_val(s[i]);
        if (v < 0) {
            return false;
        }
        sum += v;
    }
    return (sum % 43) == hibc_mod43_val(s.back());
}

} // namespace

bool ExtendedVariantDecoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
                                             int32_t row_y, DecodedSymbol &out_symbol) const {
    if (target_format_ == BARCODE_FORMAT_HIBC_CODE128) {
        Code128Decoder c128;
        DecodedSymbol tmp;
        if (!c128.decode_scanline(runs, starts_with_bar, row_y, tmp) ||
            !verify_hibc_mod43(tmp.text)) {
            return false;
        }
        out_symbol = tmp;
        out_symbol.text = tmp.text.substr(0, tmp.text.size() - 1);
        out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
        out_symbol.format = BARCODE_FORMAT_HIBC_CODE128;
        out_symbol.decoder_id = "native_extended_variant";
        return true;
    }
    if (target_format_ == BARCODE_FORMAT_CODE_93_EXTENDED) {
        if (runs.size() <= 45) {
            return false;
        }
        Code93Decoder c93;
        DecodedSymbol tmp;
        if (!c93.decode_scanline(runs, starts_with_bar, row_y, tmp)) {
            return false;
        }
        out_symbol = tmp;
        out_symbol.format = BARCODE_FORMAT_CODE_93_EXTENDED;
        out_symbol.decoder_id = "native_extended_variant";
        return true;
    }
    if (target_format_ == BARCODE_FORMAT_TELEPEN_NUMERIC) {
        TelepenDecoder tp;
        DecodedSymbol tmp;
        if (!tp.decode_scanline(runs, starts_with_bar, row_y, tmp)) {
            return false;
        }
        std::string numeric;
        numeric.reserve(tmp.text.size() * 2);
        for (unsigned char uc : tmp.text) {
            if (uc >= 27 && uc <= 126) {
                int val = static_cast<int>(uc) - 27;
                numeric.push_back(static_cast<char>('0' + (val / 10)));
                numeric.push_back(static_cast<char>('0' + (val % 10)));
            } else if (uc >= 17 && uc <= 26) {
                int val = static_cast<int>(uc) - 17;
                numeric.push_back(static_cast<char>('0' + val));
                numeric.push_back('X');
            } else {
                return false;
            }
        }
        out_symbol = tmp;
        out_symbol.format = BARCODE_FORMAT_TELEPEN_NUMERIC;
        out_symbol.text = std::move(numeric);
        out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
        out_symbol.decoder_id = "native_extended_variant";
        return true;
    }
    return false;
}

} // namespace barcode
