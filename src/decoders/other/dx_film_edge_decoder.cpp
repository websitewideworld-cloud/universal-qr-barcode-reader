#include "dx_film_edge_decoder.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

bool decode_direction(const std::vector<int32_t> &runs, bool starts_with_bar, int32_t row_y,
                      int32_t orientation_deg, DecodedSymbol &out_symbol) {
    const size_t first_bar = starts_with_bar ? 0 : 1;
    // DX Film Edge: 12-module, 18-module, or 23-module (NO_FN data track)
    if (runs.size() < first_bar + 7 || runs.size() > first_bar + 24) {
        return false;
    }

    for (size_t start_idx = first_bar; start_idx + 7 <= runs.size(); start_idx += 2) {
        if (start_idx > first_bar && runs[start_idx - 1] < runs[start_idx] * 3) {
            continue;
        }
        int32_t unit = std::min(runs[start_idx], runs[start_idx + 1]);
        int32_t max_g = std::max(runs[start_idx], runs[start_idx + 1]);
        if (unit <= 0 || max_g * 2 > unit * 3 || runs[start_idx + 2] < unit) {
            continue;
        }

        // Convert runs into module bits
        std::vector<int> bits;
        for (size_t i = start_idx; i < runs.size(); ++i) {
            int count = (runs[i] + unit / 2) / unit;
            if (count <= 0 || count > 20) {
                break;
            }
            int bit = ((i - start_idx) % 2 == 0) ? 1 : 0;
            for (int k = 0; k < count; ++k) {
                bits.push_back(bit);
            }
            if (bits.size() >= 23) {
                break;
            }
        }

        if (bits.size() == 23 && bits[0] == 1 && bits[1] == 0 && bits[2] == 1 && bits[3] == 0 &&
            bits[4] == 1 && bits[20] == 1 && bits[21] == 0 && bits[22] == 1 && bits[5] == 0 &&
            bits[13] == 0 && bits[19] == 0) {
            int sum = 0;
            for (int i = 5; i < 18; ++i) {
                sum += bits[i];
            }
            if ((sum % 2) == bits[18]) {
                int dx1 = 0;
                for (int i = 6; i < 13; ++i) {
                    dx1 = (dx1 << 1) | bits[i];
                }
                int dx2 = 0;
                for (int i = 14; i < 18; ++i) {
                    dx2 = (dx2 << 1) | bits[i];
                }
                if (dx1 > 0) {
                    out_symbol.format = BARCODE_FORMAT_DX_FILM_EDGE;
                    out_symbol.text = std::to_string(dx1) + "-" + std::to_string(dx2);
                    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
                    out_symbol.orientation_degrees = orientation_deg;
                    out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
                    out_symbol.decoder_id = "native_dx_film_edge";
                    return true;
                }
            }
        }

        if (bits.size() != 12 && bits.size() != 18) {
            continue;
        }
        // Check start 101 and stop 101
        if (bits[0] != 1 || bits[1] != 0 || bits[2] != 1) {
            continue;
        }
        if (bits[bits.size() - 3] != 1 || bits[bits.size() - 2] != 0 ||
            bits[bits.size() - 1] != 1) {
            continue;
        }

        int dx1 = 0;
        for (int i = 3; i < 9 && static_cast<size_t>(i) < bits.size() - 3; ++i) {
            dx1 = (dx1 << 1) | bits[i];
        }
        out_symbol.format = BARCODE_FORMAT_DX_FILM_EDGE;
        out_symbol.text = std::to_string(dx1);
        out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
        out_symbol.orientation_degrees = orientation_deg;
        out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
        out_symbol.decoder_id = "native_dx_film_edge";
        return true;
    }
    return false;
}

} // namespace

bool DxFilmEdgeDecoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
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
