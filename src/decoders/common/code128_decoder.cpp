#include "code128_decoder.hpp"

#include "code128_common.hpp"

#include <string>
#include <vector>

namespace barcode {
namespace {

bool decode_direction(const std::vector<int32_t> &runs, bool starts_with_bar, int32_t row_y,
                      int32_t orientation_deg, DecodedSymbol &out_symbol, bool &out_has_fnc1) {
    std::vector<int> codes;
    if (!decode_code128_raw_codes_dir(runs, starts_with_bar, codes)) {
        return false;
    }

    // Translate codes to ASCII (ISO/IEC 15417)
    const int start_code = codes[0];
    int code_set = (start_code == 103) ? 0 : (start_code == 104 ? 1 : 2); // 0=A, 1=B, 2=C
    bool shift_next = false;
    std::string text;

    for (size_t i = 1; i + 1 < codes.size(); ++i) {
        int c = codes[i];
        int active_set = code_set;
        if (shift_next) {
            active_set = (code_set == 0) ? 1 : 0;
            shift_next = false;
        }

        if (active_set == 2) { // Code C
            if (c < 100) {
                text.push_back(static_cast<char>('0' + (c / 10)));
                text.push_back(static_cast<char>('0' + (c % 10)));
            } else if (c == 100) {
                code_set = 1;
            } else if (c == 101) {
                code_set = 0;
            }
        } else if (active_set == 1) { // Code B
            if (c < 96) {
                text.push_back(static_cast<char>(32 + c));
            } else if (c == 98) {
                shift_next = true;
            } else if (c == 99) {
                code_set = 2;
            } else if (c == 101) {
                code_set = 0;
            }
        } else { // Code A
            if (c < 64) {
                text.push_back(static_cast<char>(32 + c));
            } else if (c < 96) {
                text.push_back(static_cast<char>(c - 64));
            } else if (c == 98) {
                shift_next = true;
            } else if (c == 99) {
                code_set = 2;
            } else if (c == 100) {
                code_set = 1;
            }
        }
    }

    if (text.empty()) {
        return false;
    }

    out_has_fnc1 = (codes.size() >= 3 && codes[1] == 102);
    out_symbol.format = BARCODE_FORMAT_CODE_128;
    out_symbol.text = std::move(text);
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = orientation_deg;
    out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
    out_symbol.decoder_id = "native_code128";
    return true;
}

} // namespace

bool Code128Decoder::decode_scanline_ex(const std::vector<int32_t> &runs, bool starts_with_bar,
                                        int32_t row_y, DecodedSymbol &out_symbol,
                                        bool &out_has_fnc1) const {
    out_has_fnc1 = false;
    if (decode_direction(runs, starts_with_bar, row_y, 0, out_symbol, out_has_fnc1)) {
        return true;
    }

    std::vector<int32_t> rev_runs(runs.rbegin(), runs.rend());
    bool rev_starts_with_bar = starts_with_bar;
    if ((runs.size() % 2) == 0) {
        rev_starts_with_bar = !starts_with_bar;
    }
    return decode_direction(rev_runs, rev_starts_with_bar, row_y, 180, out_symbol, out_has_fnc1);
}

bool Code128Decoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
                                     int32_t row_y, DecodedSymbol &out_symbol) const {
    bool has_fnc1 = false;
    return decode_scanline_ex(runs, starts_with_bar, row_y, out_symbol, has_fnc1);
}

} // namespace barcode
