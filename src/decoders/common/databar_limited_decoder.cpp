#include "databar_limited_decoder.hpp"

#include "databar_common.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

constexpr uint32_t kCheckChars[89] = {
    0b101010101011100010u, 0b101010101001110010u, 0b101010101000111010u, 0b101010100101110010u,
    0b101010100100111010u, 0b101010100010111010u, 0b101010010101110010u, 0b101010010100111010u,
    0b101010010010111010u, 0b101010001010111010u, 0b101001010101110010u, 0b101001010100111010u,
    0b101001010010111010u, 0b101001001010111010u, 0b101000101010111010u, 0b100101010101110010u,
    0b100101010100111010u, 0b100101010010111010u, 0b100101001010111010u, 0b100100101010111010u,
    0b100010101010111010u, 0b101010101101100010u, 0b101010101100110010u, 0b101010101100011010u,
    0b101010100110110010u, 0b101010100110011010u, 0b101010100011011010u, 0b101010010110110010u,
    0b101010010110011010u, 0b101010010011011010u, 0b101010001011011010u, 0b101001010110110010u,
    0b101001010110011010u, 0b101001010011011010u, 0b101001001011011010u, 0b101000101011011010u,
    0b100101010110110010u, 0b100101010110011010u, 0b100101010011011010u, 0b100101001011011010u,
    0b100100101011011010u, 0b100010101011011010u, 0b101010101110100010u, 0b101010101110010010u,
    0b101010100111010010u, 0b101001010111010010u, 0b100101010111010010u, 0b101010110101100010u,
    0b101010110100110010u, 0b101010110100011010u, 0b101010110010110010u, 0b101001011010110010u,
    0b101001011010011010u, 0b101001011001011010u, 0b101001001101011010u, 0b101000101101011010u,
    0b100101011010110010u, 0b100101011010011010u, 0b100100101101011010u, 0b101011010101100010u,
    0b101011010100110010u, 0b101011010100011010u, 0b101011010010110010u, 0b101011010010011010u,
    0b101011001010110010u, 0b100101101010110010u, 0b100101101010011010u, 0b100101101001011010u,
    0b100101100101011010u, 0b100100110101011010u, 0b100010110101011010u, 0b101101010101100010u,
    0b101101010100110010u, 0b101101010100011010u, 0b101101010010110010u, 0b101101010010011010u,
    0b101101010001011010u, 0b101101001010110010u, 0b101101001010011010u, 0b101100101010110010u,
    0b110101010100110010u, 0b110101010100011010u, 0b110101010010110010u, 0b110101010010011010u,
    0b110101010001011010u, 0b110101001010011010u, 0b110101001001011010u, 0b110100101010011010u,
    0b110101010110010010u};

bool decode_limited_char(const int32_t *runs, int32_t &out_val, int32_t &out_chk) {
    constexpr int kGSum[7] = {0, 183064, 820064, 1000776, 1491021, 1979845, 1996939};
    constexpr int kTEven[7] = {28, 728, 6454, 203, 2408, 1, 16632};
    constexpr int kOddSum[7] = {17, 13, 9, 15, 11, 19, 7};
    constexpr int kOddWidest[7] = {6, 5, 3, 5, 4, 8, 1};

    int odd[7] = {};
    int evn[7] = {};
    if (!databar::normalize_runs_to_modules(runs, 14, 26, false, odd, evn)) {
        return false;
    }

    int chk = 0;
    for (int i = 13; i >= 0; --i) {
        int v = (i % 2 == 0) ? odd[i / 2] : evn[i / 2];
        chk = 3 * chk + v;
    }
    out_chk = chk;

    int odd_sum = 0;
    for (int i = 0; i < 7; ++i) {
        odd_sum += odd[i];
    }
    int group = -1;
    for (int g = 0; g < 7; ++g) {
        if (kOddSum[g] == odd_sum) {
            group = g;
            break;
        }
    }
    if (group < 0) {
        return false;
    }

    int odd_widest = kOddWidest[group];
    int evn_widest = 9 - odd_widest;
    int v_odd = databar::get_value(odd, 7, odd_widest, false);
    int v_evn = databar::get_value(evn, 7, evn_widest, true);
    out_val = v_odd * kTEven[group] + v_evn + kGSum[group];
    return true;
}

int decode_check_char(const int32_t *runs) {
    int odd[7] = {};
    int evn[7] = {};
    if (!databar::normalize_runs_to_modules(runs, 14, 18, false, odd, evn)) {
        return -1;
    }
    uint32_t bits = 0;
    for (int i = 0; i < 14; ++i) {
        int len = (i % 2 == 0) ? odd[i / 2] : evn[i / 2];
        int bit = (i % 2 == 0) ? 1 : 0;
        for (int k = 0; k < len; ++k) {
            bits = (bits << 1) | static_cast<uint32_t>(bit);
        }
    }
    for (int i = 0; i < 89; ++i) {
        if (kCheckChars[i] == bits) {
            return i;
        }
    }
    return -1;
}

bool decode_direction(const std::vector<int32_t> &runs, bool starts_with_bar, int32_t row_y,
                      int32_t orientation_deg, DecodedSymbol &out_symbol) {
    const size_t first_bar = starts_with_bar ? 0 : 1;
    // GuardBar(1) + LeftChar(14) + CheckChar(14) + RightChar(14) + RightGuard(2) = 45 runs
    if (runs.size() < first_bar + 45 || runs.size() > first_bar + 47) {
        return false;
    }

    for (size_t start_idx = first_bar; start_idx + 45 <= runs.size(); start_idx += 2) {
        if (runs[start_idx] <= 0 || runs[start_idx + 43] <= 0 || runs[start_idx + 44] <= 0) {
            continue;
        }
        int32_t left_val = 0, left_chk = 0;
        int32_t right_val = 0, right_chk = 0;
        if (!decode_limited_char(&runs[start_idx + 1], left_val, left_chk) ||
            !decode_limited_char(&runs[start_idx + 29], right_val, right_chk)) {
            continue;
        }
        int chk_idx = decode_check_char(&runs[start_idx + 15]);
        if (chk_idx < 0 || ((left_chk + 20 * right_chk) % 89) != chk_idx) {
            continue;
        }

        uint64_t sym_val =
            2013571ULL * static_cast<uint64_t>(left_val) + static_cast<uint64_t>(right_val);
        if (sym_val >= 2015133531096ULL) {
            sym_val -= 2015133531096ULL;
        }
        if (sym_val > 1999999999999ULL) {
            continue;
        }

        out_symbol.format = BARCODE_FORMAT_GS1_DATABAR_LIMITED;
        out_symbol.text = databar::format_gtin14_from_val13(sym_val);
        out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
        out_symbol.orientation_degrees = orientation_deg;
        out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
        out_symbol.decoder_id = "native_databar_limited";
        return true;
    }
    return false;
}

} // namespace

bool DataBarLimitedDecoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
                                            int32_t row_y, DecodedSymbol &out_symbol) const {
    if (decode_direction(runs, starts_with_bar, row_y, 0, out_symbol)) {
        return true;
    }

    std::vector<int32_t> rev_runs(runs.rbegin(), runs.rend());
    bool rev_starts_with_bar = starts_with_bar;
    if ((runs.size() % 2) == 0) {
        rev_starts_with_bar = !starts_with_bar;
    }
    return decode_direction(rev_runs, rev_starts_with_bar, row_y, 180, out_symbol);
}

} // namespace barcode
