#include "posicode_decoder.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

// Codeword 0..45 -> (s1, s2, s3) in Version A (sums to 6); Version B adds +1 to each space.
constexpr uint8_t kPosiTriplesA[46][3] = {
    {4, 1, 1}, {3, 2, 1}, {2, 3, 1}, {1, 4, 1}, {3, 1, 2}, {2, 2, 2}, {1, 3, 2}, {2, 1, 3},
    {1, 2, 3}, {1, 1, 4}, {8, 1, 1}, {7, 2, 1}, {6, 3, 1}, {5, 4, 1}, {4, 5, 1}, {3, 6, 1},
    {2, 7, 1}, {1, 8, 1}, {7, 1, 2}, {6, 2, 2}, {5, 3, 2}, {4, 4, 2}, {3, 5, 2}, {2, 6, 2},
    {1, 7, 2}, {6, 1, 3}, {5, 2, 3}, {4, 3, 3}, {3, 4, 3}, {2, 5, 3}, {1, 6, 3}, {5, 1, 4},
    {4, 2, 4}, {3, 3, 4}, {2, 4, 4}, {1, 5, 4}, {4, 1, 5}, {3, 2, 5}, {2, 3, 5}, {1, 4, 5},
    {3, 1, 6}, {2, 2, 6}, {1, 3, 6}, {2, 1, 7}, {1, 2, 7}, {1, 1, 8},
};

// Note: cw 0..9 in Version A/B have sum 6 (A) or 9 (B), cw 10..45 have sum 10 (A) or 13 (B)!
// Wait: {8,1,1} sums to 10! In PosiCode, codewords 0..9 have 3 spaces summing to 6 (A) / 9 (B),
// and codewords 10..45 have 3 spaces summing to 10 (A) / 13 (B)!
int match_posicode_cw(const int32_t *runs, double unit, bool is_version_b) {
    // 6 runs: bar, space, bar, space, bar, space
    const int offset = is_version_b ? 1 : 0;
    const double b0 = static_cast<double>(runs[0]);
    const double b1 = static_cast<double>(runs[2]);
    const double b2 = static_cast<double>(runs[4]);
    if (b0 <= 0 || b1 <= 0 || b2 <= 0) {
        return -1;
    }
    // All bars in PosiCode have nominal width 1X; use center-to-center distance d = (b_left/2 + s +
    // b_right/2) Quantize center-to-center distances in units of `unit` (where d_space = d_center -
    // 1)
    int s[3]{};
    for (int i = 0; i < 3; ++i) {
        const double center_dist =
            (0.5 * static_cast<double>(runs[i * 2]) + static_cast<double>(runs[i * 2 + 1]) +
             0.5 * static_cast<double>(runs[i * 2 + 2])) /
            unit;
        s[i] = static_cast<int>(std::lround(center_dist)) - 1;
        if (s[i] < 1 + offset || s[i] > 8 + offset) {
            return -1;
        }
    }
    for (int cw = 0; cw < 46; ++cw) {
        const int exp2 = kPosiTriplesA[cw][2] + offset;
        if (s[0] == kPosiTriplesA[cw][0] + offset && s[1] == kPosiTriplesA[cw][1] + offset &&
            (s[2] == exp2 || (cw < 10 && s[2] == exp2 + 1))) {
            return cw;
        }
    }
    return -1;
}

bool compute_expected_check_spaces(const std::vector<int> &rcws, bool is_version_b,
                                   std::array<int, 6> &out_spaces) {
    static constexpr int kC2W[5][8] = {
        {495, 330, 210, 126, 70, 35, 15, 5},
        {165, 120, 84, 56, 35, 20, 10, 4},
        {45, 36, 28, 21, 15, 10, 6, 3},
        {9, 8, 7, 6, 5, 4, 3, 2},
        {1, 1, 1, 1, 1, 1, 1, 1},
    };
    uint32_t v = 0;
    for (int cw_in : rcws) {
        uint32_t cw = static_cast<uint32_t>(cw_in);
        for (int b = 0; b < 6; ++b) {
            if (((cw ^ v) & 1u) != 0u) {
                v ^= 7682u;
            }
            v >>= 1;
            cw >>= 1;
        }
    }
    const int target = static_cast<int>((v & 1023u) + 45u);
    int d[6] = {2, 2, 2, 2, 2, 2};
    int r = 0, c = 0, w = 0, sum = 0;
    int guard = 0;
    while (sum != target && guard++ < 256) {
        if (r >= 5 || c >= 8) {
            return false;
        }
        int t = sum + kC2W[r][c];
        if (t == target) {
            ++w;
            d[r] = w + 2;
            sum = t;
        } else if (t > target) {
            d[r] = w + 2;
            ++r;
            w = 0;
        } else {
            ++c;
            ++w;
            sum = t;
        }
    }
    if (sum != target) {
        return false;
    }
    d[5] = 20 - (d[0] + d[1] + d[2] + d[3] + d[4]);
    const int offset = is_version_b ? 1 : 0;
    for (int i = 0; i < 6; ++i) {
        out_spaces[static_cast<size_t>(5 - i)] = (d[i] + offset) - 1;
    }
    return true;
}

std::string decode_posicode_codewords(const std::vector<int> &rcws) {
    // Character maps for states 0 (normal), 1 (shift/latch 1), 2 (shift/latch 2)
    static constexpr int kSet0[46] = {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'A', 'B',
                                      'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M', 'N',
                                      'O', 'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X', 'Y', 'Z',
                                      '-', '.', ' ', '$', '/', '+', '%', -2,  -5,  -6};
    static constexpr int kSet1[46] = {'^', ';', '<', '=', '>', '?', '@', '[', '\\', ']', 'a', 'b',
                                      'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k',  'l', 'm', 'n',
                                      'o', 'p', 'q', 'r', 's', 't', 'u', 'v', 'w',  'x', 'y', 'z',
                                      '_', '`', 127, '{', '|', '}', '~', -1,  -4,   -6};
    static constexpr int kSet2[46] = {'\'', 27, 28, 29,  30,  31,  '!', '"', '#', '&', 1,  2,
                                      3,    4,  5,  6,   7,   8,   9,   10,  11,  12,  13, 14,
                                      15,   16, 17, 18,  19,  20,  21,  22,  23,  24,  25, 26,
                                      40,   41, 0,  '*', ',', ':', -7,  -8,  -9,  -10};

    std::string out;
    int latch = 0;
    int shift = -1;
    for (int cw : rcws) {
        if (cw < 0 || cw >= 46) {
            return {};
        }
        const int active = (shift >= 0) ? shift : latch;
        shift = -1;
        int val = 0;
        if (active == 0) {
            val = kSet0[cw];
        } else if (active == 1) {
            val = kSet1[cw];
        } else {
            val = kSet2[cw];
        }
        if (val == -1) {
            latch = 0;
        } else if (val == -2) {
            latch = 1;
        } else if (val == -4) {
            shift = 0;
        } else if (val == -5) {
            shift = 1;
        } else if (val == -6) {
            shift = 2;
        } else if (val >= 0) {
            out.push_back(static_cast<char>(val));
        }
    }
    return out;
}

bool decode_posicode_dir(const std::vector<int32_t> &runs, bool starts_with_bar, int32_t row_y,
                         int32_t orientation_deg, DecodedSymbol &out_symbol) {
    const size_t first_bar = starts_with_bar ? 0 : 1;
    // Start(8) + >=1 data cw(6) + Check(12) + Stop(11) = 37 runs (+ quiet zone)
    if (runs.size() < first_bar + 37) {
        return false;
    }

    for (size_t start_idx = first_bar; start_idx + 37 <= runs.size(); start_idx += 2) {
        if (start_idx > 0 && runs[start_idx - 1] < runs[start_idx] * 2) {
            continue;
        }
        // Start A (8 runs): 1, 11..12, 1, 1, 1, 1, 1, 2   |   Start B (8 runs): 1, 12, 1, 2, 1, 3,
        // 1, 2
        const int32_t b0 = runs[start_idx];
        const int32_t s_long = runs[start_idx + 1];
        const int32_t b1 = runs[start_idx + 2];
        const int32_t s1 = runs[start_idx + 3];
        const int32_t b2 = runs[start_idx + 4];
        const int32_t s2 = runs[start_idx + 5];
        const int32_t b3 = runs[start_idx + 6];
        const int32_t s3 = runs[start_idx + 7];
        if (b0 <= 0 || b1 <= 0 || b2 <= 0 || b3 <= 0 || s1 <= 0 || s2 <= 0 || s3 <= 0 ||
            s_long < b0 * 8) {
            continue;
        }

        const double center_gap = (0.5 * b0 + s_long + 0.5 * b1);
        const double bar_avg = (b0 + b1 + b2 + b3) / 4.0;
        const double ratio_gap = center_gap / bar_avg;
        if (ratio_gap < 10.5 || ratio_gap > 15.5) {
            continue;
        }

        for (int ver = 0; ver < 2; ++ver) {
            const bool is_b = (ver == 0);
            const double cd_s1 = (0.5 * b1 + s1 + 0.5 * b2);
            double unit = 0.0;
            if (is_b) {
                if (cd_s1 / bar_avg < 2.3) {
                    continue;
                }
                unit = (center_gap + cd_s1) / 16.0;
            } else {
                if (cd_s1 / bar_avg >= 2.5) {
                    continue;
                }
                unit = center_gap / 13.0;
            }
            if (unit <= 0.5) {
                continue;
            }

            // Find Stop: 6 bars + 5 spaces (1, s, 1, s, 1, s, 1, s, 1, 11..12, 1)
            const int exp_stop_s = is_b ? 2 : 1;
            for (size_t check_pos = start_idx + 14; check_pos + 23 <= runs.size(); check_pos += 6) {
                const size_t stop_pos = check_pos + 12;
                bool stop_ok = true;
                for (int i = 0; i < 4; ++i) {
                    const double cd = (0.5 * runs[stop_pos + i * 2] + runs[stop_pos + i * 2 + 1] +
                                       0.5 * runs[stop_pos + i * 2 + 2]) /
                                      unit;
                    if (static_cast<int>(std::lround(cd)) - 1 != exp_stop_s) {
                        stop_ok = false;
                        break;
                    }
                }
                if (!stop_ok) {
                    continue;
                }
                const double stop_gap =
                    (0.5 * runs[stop_pos + 8] + runs[stop_pos + 9] + 0.5 * runs[stop_pos + 10]) /
                    unit;
                const int stop_gap_x = static_cast<int>(std::lround(stop_gap)) - 1;
                if (stop_gap_x < 10 || stop_gap_x > 13) {
                    continue;
                }
                if (stop_pos + 11 < runs.size() && runs[stop_pos + 11] < unit * 2.0) {
                    continue;
                }

                // Decode data codewords between start_idx+8 and check_pos
                std::vector<int> rcws;
                bool data_ok = true;
                for (size_t p = start_idx + 8; p < check_pos; p += 6) {
                    int cw = match_posicode_cw(&runs[p], unit, is_b);
                    if (cw < 0) {
                        data_ok = false;
                        break;
                    }
                    rcws.push_back(cw);
                }
                if (!data_ok || rcws.empty()) {
                    continue;
                }

                // Verify 12-run check character
                std::array<int, 6> exp_chk{};
                if (!compute_expected_check_spaces(rcws, is_b, exp_chk)) {
                    continue;
                }
                bool chk_ok = true;
                for (int i = 0; i < 6; ++i) {
                    const double cd = (0.5 * runs[check_pos + i * 2] + runs[check_pos + i * 2 + 1] +
                                       0.5 * runs[check_pos + i * 2 + 2]) /
                                      unit;
                    if (static_cast<int>(std::lround(cd)) - 1 != exp_chk[static_cast<size_t>(i)]) {
                        chk_ok = false;
                        break;
                    }
                }
                if (!chk_ok) {
                    continue;
                }

                std::string text = decode_posicode_codewords(rcws);
                if (text.empty()) {
                    continue;
                }

                out_symbol.format = BARCODE_FORMAT_POSICODE;
                out_symbol.text = std::move(text);
                out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
                out_symbol.orientation_degrees = orientation_deg;
                out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
                out_symbol.decoder_id = "native_posicode";
                return true;
            }
        }
    }
    return false;
}

} // namespace

bool PosiCodeDecoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
                                      int32_t row_y, DecodedSymbol &out_symbol) const {
    if (decode_posicode_dir(runs, starts_with_bar, row_y, 0, out_symbol)) {
        return true;
    }
    std::vector<int32_t> rev_runs(runs.rbegin(), runs.rend());
    bool rev_starts_with_bar = starts_with_bar;
    if ((runs.size() % 2) == 0) {
        rev_starts_with_bar = !starts_with_bar;
    }
    return decode_posicode_dir(rev_runs, rev_starts_with_bar, row_y, 180, out_symbol);
}

} // namespace barcode
