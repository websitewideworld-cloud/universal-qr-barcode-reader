#include "dotcode_decoder.hpp"

#include "../common/adaptive_threshold.hpp"
#include "../common/gf_rs.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode::twod {
namespace {

// AIMD013 Rev. 4.0 Annex C: 113 constant-weight (5-of-9) dot patterns.
constexpr uint16_t kDotPatterns[113] = {
    0x155, 0x0ab, 0x0ad, 0x0b5, 0x0d5, 0x156, 0x15a, 0x16a, 0x1aa, 0x0ae, 0x0b6, 0x0ba, 0x0d6,
    0x0da, 0x0ea, 0x12b, 0x12d, 0x135, 0x14b, 0x14d, 0x153, 0x159, 0x165, 0x169, 0x195, 0x1a5,
    0x1a9, 0x057, 0x05b, 0x05d, 0x06b, 0x06d, 0x075, 0x097, 0x09b, 0x09d, 0x0a7, 0x0b3, 0x0b9,
    0x0cb, 0x0cd, 0x0d3, 0x0d9, 0x0e5, 0x0e9, 0x12e, 0x136, 0x13a, 0x14e, 0x15c, 0x166, 0x16c,
    0x172, 0x174, 0x196, 0x19a, 0x1a6, 0x1ac, 0x1b2, 0x1b4, 0x1ca, 0x1d2, 0x1d4, 0x05e, 0x06e,
    0x076, 0x07a, 0x09e, 0x0bc, 0x0ce, 0x0dc, 0x0e6, 0x0ec, 0x0f2, 0x0f4, 0x117, 0x11b, 0x11d,
    0x127, 0x133, 0x139, 0x147, 0x163, 0x171, 0x18b, 0x18d, 0x193, 0x199, 0x1a3, 0x1b1, 0x1c5,
    0x1c9, 0x1d1, 0x02f, 0x037, 0x03b, 0x03d, 0x04f, 0x067, 0x073, 0x079, 0x08f, 0x0c7, 0x0e3,
    0x0f1, 0x11e, 0x13c, 0x178, 0x18e, 0x19c, 0x1b8, 0x1c6, 0x1cc,
};

constexpr int kMaskSteps[4] = {0, 3, 7, 17};

int lookup_dot_pattern(uint16_t bits9) {
    for (int i = 0; i < 113; ++i) {
        if (kDotPatterns[i] == bits9) {
            return i;
        }
    }
    return -1;
}

bool is_corner_dot(int col, int row, int h, int w) {
    if (col == 0 && row == 0) {
        return true;
    }
    if (h & 1) {
        if ((col == w - 2 && row == 0) || (col == w - 1 && row == 1)) {
            return true;
        }
        if (col == 0 && row == h - 1) {
            return true;
        }
    } else {
        if (col == w - 1 && row == 0) {
            return true;
        }
        if ((col == 0 && row == h - 2) || (col == 1 && row == h - 1)) {
            return true;
        }
    }
    if ((col == w - 2 && row == h - 1) || (col == w - 1 && row == h - 2)) {
        return true;
    }
    return false;
}

// AIMD013 Annex F: decode Code Set A, B, C, and Binary mode codewords.
bool decode_dotcode_codewords(const std::vector<int> &cw, std::vector<uint8_t> &out_payload,
                              std::string &out_text) {
    enum class Mode { A, B, C, BIN };
    Mode mode = Mode::C;
    size_t i = 0;
    const size_t n = cw.size();
    out_payload.clear();
    out_text.clear();

    auto decode_a = [&](int v) -> bool {
        if (v < 64) {
            out_payload.push_back(static_cast<uint8_t>(v + 32));
        } else if (v < 96) {
            out_payload.push_back(static_cast<uint8_t>(v - 64));
        } else if (v == 101) {
            // Shift B
            if (i >= n) {
                return true;
            }
            const int vb = cw[i++];
            if (vb < 96) {
                out_payload.push_back(static_cast<uint8_t>(vb + 32));
            } else if (vb == 96) {
                out_payload.push_back(0x1D);
            }
        } else if (v == 102) {
            mode = Mode::B;
        } else if (v == 103 || v == 104 || v == 105) {
            // 2/3/4 Shift C (AIMD013 Annex F)
            const int cnt = v - 101;
            for (int k = 0; k < cnt && i < n; ++k) {
                const int vc = cw[i++];
                if (vc >= 0 && vc < 100) {
                    out_payload.push_back(static_cast<uint8_t>('0' + (vc / 10)));
                    out_payload.push_back(static_cast<uint8_t>('0' + (vc % 10)));
                }
            }
        } else if (v == 106) {
            mode = Mode::C;
        } else if (v == 107) {
            if (!out_payload.empty()) {
                out_payload.push_back(0x1D);
            }
        } else if (v == 108) {
            // FNC2 (ECI or Structured Append) — skip
            if (i < n && cw[i] >= 40) {
                i = std::min(n, i + 3);
            } else if (i < n) {
                ++i;
            }
        } else if (v == 109) {
            // FNC3 (Reader init)
        } else if (v == 110) {
            mode = Mode::BIN;
        }
        return true;
    };

    auto decode_b = [&](int v) -> bool {
        if (v < 96) {
            out_payload.push_back(static_cast<uint8_t>(v + 32));
        } else if (v == 96) {
            out_payload.push_back('\t');
        } else if (v == 97) {
            out_payload.insert(out_payload.end(), {'[', ')', '>', 0x1E, '0', '5', 0x1D});
        } else if (v == 98) {
            out_payload.insert(out_payload.end(), {'[', ')', '>', 0x1E, '0', '6', 0x1D});
        } else if (v == 99) {
            out_payload.insert(out_payload.end(), {'[', ')', '>', 0x1E, '1', '2', 0x1D});
        } else if (v == 100) {
            out_payload.insert(out_payload.end(), {'[', ')', '>', 0x1E});
        } else if (v == 101) {
            // Shift A
            if (i >= n) {
                return true;
            }
            const int va = cw[i++];
            if (va < 64) {
                out_payload.push_back(static_cast<uint8_t>(va + 32));
            } else if (va < 96) {
                out_payload.push_back(static_cast<uint8_t>(va - 64));
            }
        } else if (v == 102) {
            mode = Mode::A;
        } else if (v == 103 || v == 104 || v == 105) {
            // 2/3/4 Shift C (AIMD013 Annex F)
            const int cnt = v - 101;
            for (int k = 0; k < cnt && i < n; ++k) {
                const int vc = cw[i++];
                if (vc >= 0 && vc < 100) {
                    out_payload.push_back(static_cast<uint8_t>('0' + (vc / 10)));
                    out_payload.push_back(static_cast<uint8_t>('0' + (vc % 10)));
                }
            }
        } else if (v == 106) {
            mode = Mode::C;
        } else if (v == 107) {
            if (!out_payload.empty()) {
                out_payload.push_back(0x1D);
            }
        } else if (v == 108) {
            if (i < n && cw[i] >= 40) {
                i = std::min(n, i + 3);
            } else if (i < n) {
                ++i;
            }
        } else if (v == 110) {
            mode = Mode::BIN;
        }
        return true;
    };

    while (i < n) {
        if (mode == Mode::C) {
            const int v = cw[i++];
            if (v >= 0 && v < 100) {
                out_payload.push_back(static_cast<uint8_t>('0' + (v / 10)));
                out_payload.push_back(static_cast<uint8_t>('0' + (v % 10)));
            } else if (v == 100) {
                mode = Mode::A;
            } else if (v == 101) {
                // Latch A
                mode = Mode::A;
            } else if (v >= 102 && v <= 105) {
                // 1/2/3/4 Shift B (AIMD013 Annex F)
                const int cnt = v - 101;
                for (int k = 0; k < cnt && i < n; ++k) {
                    const int vb = cw[i++];
                    if (vb < 96) {
                        out_payload.push_back(static_cast<uint8_t>(vb + 32));
                    }
                }
            } else if (v == 106) {
                mode = Mode::B;
            } else if (v == 107) {
                if (!out_payload.empty()) {
                    out_payload.push_back(0x1D);
                }
            } else if (v == 108) {
                if (i < n && cw[i] >= 40) {
                    i = std::min(n, i + 3);
                } else if (i < n) {
                    ++i;
                }
            } else if (v == 109) {
                // FNC3
            } else if (v == 110) {
                mode = Mode::BIN;
            } else if (v == 111) {
                break; // End / unsupported
            }
        } else if (mode == Mode::A) {
            if (!decode_a(cw[i++])) {
                return false;
            }
        } else if (mode == Mode::B) {
            if (!decode_b(cw[i++])) {
                return false;
            }
        } else { // Binary (base-103 -> base-259)
            std::vector<int> chunk;
            while (i < n && cw[i] < 103) {
                chunk.push_back(cw[i++]);
                if (chunk.size() == 6) {
                    uint64_t val = 0;
                    for (int d : chunk) {
                        val = val * 103u + static_cast<uint64_t>(d);
                    }
                    unsigned int bytes[5];
                    for (int k = 4; k >= 0; --k) {
                        bytes[k] = static_cast<unsigned int>(val % 259u);
                        val /= 259u;
                    }
                    for (unsigned int b : bytes) {
                        if (b < 256u) {
                            out_payload.push_back(static_cast<uint8_t>(b));
                        }
                    }
                    chunk.clear();
                }
            }
            if (chunk.size() >= 2) {
                uint64_t val = 0;
                for (int d : chunk) {
                    val = val * 103u + static_cast<uint64_t>(d);
                }
                const size_t nbytes = chunk.size() - 1;
                std::vector<unsigned int> bytes(nbytes);
                for (size_t k = nbytes; k > 0; --k) {
                    bytes[k - 1] = static_cast<unsigned int>(val % 259u);
                    val /= 259u;
                }
                for (unsigned int b : bytes) {
                    if (b < 256u) {
                        out_payload.push_back(static_cast<uint8_t>(b));
                    }
                }
            }
            if (i < n && cw[i] == 109) {
                ++i;
                mode = Mode::A;
            } else if (i < n && cw[i] >= 103) {
                ++i;
                mode = Mode::B;
            }
        }
    }

    if (out_payload.empty()) {
        return false;
    }
    out_text.assign(reinterpret_cast<const char *>(out_payload.data()), out_payload.size());
    return true;
}

void add_unique_dc(std::vector<DecodedSymbol> &out, DecodedSymbol sym) {
    for (const auto &e : out) {
        if (e.format == sym.format && e.text == sym.text && e.payload == sym.payload) {
            return;
        }
    }
    out.push_back(std::move(sym));
}

// Cluster sorted 1D coordinates within `tol` and return cluster means.
std::vector<float> cluster_coords(std::vector<float> vals, float tol) {
    std::vector<float> centers;
    if (vals.empty()) {
        return centers;
    }
    std::sort(vals.begin(), vals.end());
    size_t i = 0;
    while (i < vals.size()) {
        float sum = vals[i];
        size_t cnt = 1;
        size_t j = i + 1;
        while (j < vals.size() && vals[j] - vals[j - 1] <= tol) {
            sum += vals[j];
            ++cnt;
            ++j;
        }
        centers.push_back(sum / static_cast<float>(cnt));
        i = j;
    }
    return centers;
}

float median_positive_diff(const std::vector<float> &centers) {
    std::vector<float> diffs;
    for (size_t i = 1; i < centers.size(); ++i) {
        const float d = centers[i] - centers[i - 1];
        if (d > 0.5f) {
            diffs.push_back(d);
        }
    }
    if (diffs.empty()) {
        return 0.0f;
    }
    std::sort(diffs.begin(), diffs.end());
    // Take lower quartile to prefer single-step pitch even if an entire row/col is empty.
    return diffs[diffs.size() / 4];
}

// Estimate DotCode grid via connected-component dot centroids.
bool sample_dotcode_from_components(const BitMatrix &bits, BitMatrix &out_grid,
                                    barcode_rect_t &out_bbox) {
    const int w = bits.width();
    const int h = bits.height();
    BitMatrix visited(w, h);
    std::vector<float> cxs;
    std::vector<float> cys;
    std::vector<int> sizes;
    std::vector<std::pair<int, int>> stack;
    int gx0 = w, gy0 = h, gx1 = -1, gy1 = -1;

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            if (!bits.get(x, y) || visited.get(x, y)) {
                continue;
            }
            int minx = x, maxx = x, miny = y, maxy = y, area = 0;
            double sx = 0.0, sy = 0.0;
            stack.clear();
            stack.push_back({x, y});
            visited.set(x, y, true);
            while (!stack.empty()) {
                auto [cx, cy] = stack.back();
                stack.pop_back();
                ++area;
                sx += static_cast<double>(cx) + 0.5;
                sy += static_cast<double>(cy) + 0.5;
                minx = std::min(minx, cx);
                maxx = std::max(maxx, cx);
                miny = std::min(miny, cy);
                maxy = std::max(maxy, cy);
                const int nx[4] = {cx - 1, cx + 1, cx, cx};
                const int ny[4] = {cy, cy, cy - 1, cy + 1};
                for (int k = 0; k < 4; ++k) {
                    if (nx[k] >= 0 && ny[k] >= 0 && nx[k] < w && ny[k] < h &&
                        bits.get(nx[k], ny[k]) && !visited.get(nx[k], ny[k])) {
                        visited.set(nx[k], ny[k], true);
                        stack.push_back({nx[k], ny[k]});
                    }
                }
            }
            const int bw = maxx - minx + 1;
            const int bh = maxy - miny + 1;
            if (area >= 4 && bw >= 2 && bh >= 2 && bw <= w / 3 && bh <= h / 3 &&
                std::max(bw, bh) <= 2 * std::min(bw, bh) + 2) {
                cxs.push_back(static_cast<float>(sx / area));
                cys.push_back(static_cast<float>(sy / area));
                sizes.push_back(std::max(bw, bh));
                gx0 = std::min(gx0, minx);
                gx1 = std::max(gx1, maxx);
                gy0 = std::min(gy0, miny);
                gy1 = std::max(gy1, maxy);
            }
        }
    }
    if (cxs.size() < 12) {
        return false;
    }
    std::sort(sizes.begin(), sizes.end());
    const float dot_diam = static_cast<float>(sizes[sizes.size() / 2]);
    const float tol = std::max(1.5f, dot_diam * 0.45f);
    const auto x_clusters = cluster_coords(cxs, tol);
    const auto y_clusters = cluster_coords(cys, tol);
    if (x_clusters.size() < 5 || y_clusters.size() < 5) {
        return false;
    }
    const float step_x = median_positive_diff(x_clusters);
    const float step_y = median_positive_diff(y_clusters);
    if (step_x < 1.5f || step_y < 1.5f) {
        return false;
    }
    const float x0 = x_clusters.front();
    const float y0 = y_clusters.front();
    const int gw = static_cast<int>(std::lround((x_clusters.back() - x0) / step_x)) + 1;
    const int gh = static_cast<int>(std::lround((y_clusters.back() - y0) / step_y)) + 1;
    if (gw < 5 || gh < 5 || gw > 200 || gh > 200 || ((gw + gh) & 1) == 0) {
        return false;
    }

    out_grid = BitMatrix(gw, gh);
    for (int r = 0; r < gh; ++r) {
        const int iy = static_cast<int>(std::lround(y0 + static_cast<float>(r) * step_y));
        for (int c = 0; c < gw; ++c) {
            const int ix = static_cast<int>(std::lround(x0 + static_cast<float>(c) * step_x));
            if (bits.get(ix, iy)) {
                out_grid.set(c, r, true);
            }
        }
    }
    out_bbox = barcode_rect_t{gx0, gy0, gx1 - gx0 + 1, gy1 - gy0 + 1};
    return true;
}

} // namespace

bool decode_dotcode_module_matrix(const BitMatrix &modules, DecodedSymbol &out_symbol) {
    const int w = modules.width();
    const int h = modules.height();
    if (w < 5 || h < 5 || w > 200 || h > 200 || ((w + h) & 1) == 0) {
        return false;
    }

    // DotCode dots sit strictly on even parity (col + row) % 2 == 0;
    // reject matrices with significant dark noise on odd-parity (non-dot) positions.
    int odd_dark = 0;
    int odd_total = 0;
    for (int row = 0; row < h; ++row) {
        for (int col = 0; col < w; ++col) {
            if ((col + row) & 1) {
                ++odd_total;
                if (modules.get(col, row)) {
                    ++odd_dark;
                }
            }
        }
    }
    if (odd_total > 0 && odd_dark * 20 > odd_total) {
        return false;
    }

    const int n_dots = (w * h) / 2;
    if (n_dots < 20) {
        return false;
    }

    std::vector<uint8_t> stream;
    stream.reserve(static_cast<size_t>(n_dots));
    if (h & 1) {
        // Horizontal folding (bottom-to-top rows, left-to-right cols)
        for (int row = 0; row < h; ++row) {
            for (int col = 0; col < w; ++col) {
                if (!((col + row) & 1) && !is_corner_dot(col, row, h, w)) {
                    stream.push_back(modules.get(col, h - row - 1) ? 1u : 0u);
                }
            }
        }
        // Append the 6 reserved corner dots (AIMD013 Annex A)
        stream.push_back(modules.get(w - 2, 0) ? 1u : 0u);
        stream.push_back(modules.get(w - 2, h - 1) ? 1u : 0u);
        stream.push_back(modules.get(w - 1, 1) ? 1u : 0u);
        stream.push_back(modules.get(w - 1, h - 2) ? 1u : 0u);
        stream.push_back(modules.get(0, 0) ? 1u : 0u);
        stream.push_back(modules.get(0, h - 1) ? 1u : 0u);
    } else {
        // Vertical folding (left-to-right cols, top-to-bottom rows)
        for (int col = 0; col < w; ++col) {
            for (int row = 0; row < h; ++row) {
                if (!((col + row) & 1) && !is_corner_dot(col, row, h, w)) {
                    stream.push_back(modules.get(col, row) ? 1u : 0u);
                }
            }
        }
        // Append the 6 reserved corner dots (AIMD013 Annex A)
        stream.push_back(modules.get(w - 1, h - 2) ? 1u : 0u);
        stream.push_back(modules.get(0, h - 2) ? 1u : 0u);
        stream.push_back(modules.get(w - 2, h - 1) ? 1u : 0u);
        stream.push_back(modules.get(1, h - 1) ? 1u : 0u);
        stream.push_back(modules.get(w - 1, 0) ? 1u : 0u);
        stream.push_back(modules.get(0, 0) ? 1u : 0u);
    }

    if (static_cast<int>(stream.size()) < 2 + 9 * 4) {
        return false;
    }
    const int num_cw = (n_dots - 2) / 9;
    // Recover data_len such that data_len + (3 + data_len / 2) <= num_cw (maximal data_len).
    // Mask occupies the leading 2 dots outside the 9-bit codewords.
    int data_len = 0;
    while (true) {
        const int next_d = data_len + 1;
        const int next_ec = 3 + (next_d / 2);
        if (next_d + next_ec > num_cw) {
            break;
        }
        data_len = next_d;
    }
    const int ec_len = 3 + (data_len / 2);
    const int total_cw = data_len + 1 + ec_len;
    if (data_len < 1 || (total_cw - 1) > num_cw ||
        2 + (total_cw - 1) * 9 > static_cast<int>(stream.size())) {
        return false;
    }

    const int mask_from_bits = (stream[0] << 1) | stream[1];
    std::vector<int> raw(static_cast<size_t>(total_cw), 0);
    std::vector<int> erasures;
    raw[0] = mask_from_bits;
    for (int k = 1; k < total_cw; ++k) {
        uint16_t bits9 = 0;
        const int base = 2 + (k - 1) * 9;
        for (int b = 0; b < 9; ++b) {
            bits9 = static_cast<uint16_t>((bits9 << 1) | stream[static_cast<size_t>(base + b)]);
        }
        const int cw_val = lookup_dot_pattern(bits9);
        if (cw_val < 0) {
            raw[static_cast<size_t>(k)] = 0;
            erasures.push_back(k);
        } else {
            raw[static_cast<size_t>(k)] = cw_val;
        }
    }

    if (static_cast<int>(erasures.size()) > ec_len) {
        return false;
    }
    if (!rs_decode_mod113(raw, ec_len, erasures)) {
        return false;
    }

    const int mask = raw[0];
    if (mask < 0 || mask > 3) {
        return false;
    }
    const int step = kMaskSteps[mask];
    std::vector<int> data(static_cast<size_t>(data_len), 0);
    int weight = 0;
    for (int j = 0; j < data_len; ++j) {
        int v = (raw[static_cast<size_t>(j + 1)] - weight) % 113;
        if (v < 0) {
            v += 113;
        }
        data[static_cast<size_t>(j)] = v;
        weight += step;
    }

    std::vector<uint8_t> payload;
    std::string text;
    if (!decode_dotcode_codewords(data, payload, text)) {
        return false;
    }
    out_symbol.format = BARCODE_FORMAT_DOTCODE;
    out_symbol.payload = std::move(payload);
    out_symbol.text = std::move(text);
    out_symbol.decoder_id = "dotcode_native";
    return true;
}

void decode_dotcode_from_matrix(const BitMatrix &bits, int32_t base_orientation,
                                std::vector<DecodedSymbol> &out_symbols) {
    const int w = bits.width();
    const int h = bits.height();
    if (w < 10 || h < 10) {
        return;
    }

    BitMatrix grid;
    barcode_rect_t bbox{0, 0, 0, 0};
    if (!sample_dotcode_from_components(bits, grid, bbox)) {
        return;
    }

    DecodedSymbol sym;
    if (decode_dotcode_module_matrix(grid, sym)) {
        sym.orientation_degrees = base_orientation;
        sym.bounding_box = bbox;
        add_unique_dc(out_symbols, std::move(sym));
        return;
    }
    // Try 180-degree rotation
    BitMatrix r180 = grid.rotate_90_cw().rotate_90_cw();
    if (decode_dotcode_module_matrix(r180, sym)) {
        sym.orientation_degrees = (base_orientation + 180) % 360;
        sym.bounding_box = bbox;
        add_unique_dc(out_symbols, std::move(sym));
    }
}

bool decode_dotcode_image(const GrayImageView &view, std::vector<DecodedSymbol> &out_symbols) {
    const size_t before = out_symbols.size();
    {
        BitMatrix b = binarize_otsu(view, false);
        decode_dotcode_from_matrix(b, 0, out_symbols);
    }
    if (out_symbols.size() == before) {
        BitMatrix b = binarize_adaptive(view, false);
        decode_dotcode_from_matrix(b, 0, out_symbols);
    }
    if (out_symbols.size() == before) {
        BitMatrix b = binarize_otsu(view, true);
        decode_dotcode_from_matrix(b, 0, out_symbols);
    }
    return out_symbols.size() > before;
}

} // namespace barcode::twod
