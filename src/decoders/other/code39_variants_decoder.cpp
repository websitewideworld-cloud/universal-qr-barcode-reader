#include "code39_variants_decoder.hpp"

#include "../common/code39_decoder.hpp"

#include <cctype>
#include <string>

namespace barcode {
namespace {

int mod43_val(char ch) {
    if (ch >= '0' && ch <= '9') {
        return ch - '0';
    }
    if (ch >= 'A' && ch <= 'Z') {
        return 10 + (ch - 'A');
    }
    switch (ch) {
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

bool verify_mod43(const std::string &s) {
    if (s.size() < 2) {
        return false;
    }
    int sum = 0;
    for (size_t i = 0; i + 1 < s.size(); ++i) {
        int v = mod43_val(s[i]);
        if (v < 0) {
            return false;
        }
        sum += v;
    }
    return (sum % 43) == mod43_val(s.back());
}

} // namespace

bool Code39VariantDecoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
                                           int32_t row_y, DecodedSymbol &out_symbol) const {
    Code39Decoder c39;
    DecodedSymbol tmp;
    if (!c39.decode_scanline(runs, starts_with_bar, row_y, tmp)) {
        return false;
    }

    if (target_format_ == BARCODE_FORMAT_TRI_OPTIC) {
        if (tmp.text.size() != 6) {
            return false;
        }
        out_symbol.text = tmp.text;
    } else if (target_format_ == BARCODE_FORMAT_HIBC_CODE39) {
        if (tmp.text.size() < 3 || tmp.text[0] != '+' || !verify_mod43(tmp.text)) {
            return false;
        }
        out_symbol.text = tmp.text.substr(0, tmp.text.size() - 1);
    } else if (target_format_ == BARCODE_FORMAT_LOGMARS) {
        if (!verify_mod43(tmp.text)) {
            return false;
        }
        out_symbol.text = tmp.text.substr(0, tmp.text.size() - 1);
    } else if (target_format_ == BARCODE_FORMAT_VIN) {
        if (tmp.text.size() != 17) {
            return false;
        }
        out_symbol.text = tmp.text;
    } else if (target_format_ == BARCODE_FORMAT_CODE_39_EXTENDED) {
        if (tmp.text.find('$') == std::string::npos && tmp.text.find('%') == std::string::npos &&
            tmp.text.find('/') == std::string::npos && tmp.text.find('+') == std::string::npos) {
            return false;
        }
        std::string decoded;
        decoded.reserve(tmp.text.size());
        for (size_t i = 0; i < tmp.text.size(); ++i) {
            char c = tmp.text[i];
            if ((c == '+' || c == '$' || c == '/' || c == '%') && i + 1 < tmp.text.size()) {
                char n = tmp.text[++i];
                if (c == '+' && n >= 'A' && n <= 'Z') {
                    decoded.push_back(static_cast<char>('a' + (n - 'A')));
                } else if (c == '$' && n >= 'A' && n <= 'Z') {
                    decoded.push_back(static_cast<char>(1 + (n - 'A')));
                } else if (c == '/' && n >= 'A' && n <= 'O') {
                    decoded.push_back(static_cast<char>('!' + (n - 'A')));
                } else if (c == '/' && n == 'Z') {
                    decoded.push_back(':');
                } else if (c == '%' && n >= 'A' && n <= 'E') {
                    decoded.push_back(static_cast<char>(27 + (n - 'A')));
                } else if (c == '%' && n >= 'F' && n <= 'J') {
                    decoded.push_back(";<=>?"[n - 'F']);
                } else if (c == '%' && n >= 'K' && n <= 'O') {
                    decoded.push_back("[\\]^_"[n - 'K']);
                } else if (c == '%' && n >= 'P' && n <= 'S') {
                    decoded.push_back("{|}~"[n - 'P']);
                } else if (c == '%' && n == 'U') {
                    decoded.push_back('\0');
                } else if (c == '%' && n == 'V') {
                    decoded.push_back('@');
                } else if (c == '%' && n == 'W') {
                    decoded.push_back('`');
                } else {
                    return false;
                }
            } else {
                decoded.push_back(c);
            }
        }
        out_symbol.text = decoded;
    } else {
        return false;
    }

    out_symbol.format = target_format_;
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = tmp.orientation_degrees;
    out_symbol.bounding_box = tmp.bounding_box;
    out_symbol.decoder_id = "native_code39_variant";
    return true;
}

} // namespace barcode
