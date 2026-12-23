#include "micropdf417_decoder.hpp"

#include "../common/adaptive_threshold.hpp"
#include "../common/gf_rs.hpp"
#include "../gs1_composite/gs1_composite_decoder.hpp"
#include "../pdf417/pdf417_decoder.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace barcode::twod {
namespace {

// ISO/IEC 24728 Table 2: Left/Right Row Address Patterns (6 runs, 10 modules).
constexpr std::array<std::array<uint8_t, 6>, 52> kLrRaps = {{
    {2, 2, 1, 3, 1, 1}, {3, 1, 1, 3, 1, 1}, {3, 1, 2, 2, 1, 1}, {2, 2, 2, 2, 1, 1},
    {2, 1, 3, 2, 1, 1}, {2, 1, 4, 1, 1, 1}, {2, 2, 3, 1, 1, 1}, {3, 1, 3, 1, 1, 1},
    {3, 2, 2, 1, 1, 1}, {4, 1, 2, 1, 1, 1}, {4, 2, 1, 1, 1, 1}, {3, 3, 1, 1, 1, 1},
    {2, 4, 1, 1, 1, 1}, {2, 3, 2, 1, 1, 1}, {2, 3, 1, 2, 1, 1}, {3, 2, 1, 2, 1, 1},
    {4, 1, 1, 2, 1, 1}, {4, 1, 1, 1, 2, 1}, {4, 1, 1, 1, 1, 2}, {3, 2, 1, 1, 1, 2},
    {3, 1, 2, 1, 1, 2}, {3, 1, 1, 2, 1, 2}, {3, 1, 1, 2, 2, 1}, {3, 1, 1, 1, 3, 1},
    {3, 1, 1, 1, 2, 2}, {3, 1, 1, 1, 1, 3}, {2, 2, 1, 1, 1, 3}, {2, 2, 1, 1, 2, 2},
    {2, 2, 1, 1, 3, 1}, {2, 2, 1, 2, 2, 1}, {2, 2, 2, 1, 2, 1}, {3, 1, 2, 1, 2, 1},
    {3, 2, 1, 1, 2, 1}, {2, 3, 1, 1, 2, 1}, {2, 3, 1, 1, 1, 2}, {2, 2, 2, 1, 1, 2},
    {2, 1, 3, 1, 1, 2}, {2, 1, 2, 2, 1, 2}, {2, 1, 2, 2, 2, 1}, {2, 1, 2, 1, 3, 1},
    {2, 1, 2, 1, 2, 2}, {2, 1, 2, 1, 1, 3}, {2, 1, 1, 2, 1, 3}, {2, 1, 1, 1, 2, 3},
    {2, 1, 1, 1, 3, 2}, {2, 1, 1, 1, 4, 1}, {2, 1, 1, 2, 3, 1}, {2, 1, 1, 2, 2, 2},
    {2, 1, 1, 3, 1, 2}, {2, 1, 1, 3, 2, 1}, {2, 1, 1, 4, 1, 1}, {2, 1, 2, 3, 1, 1},
}};

// ISO/IEC 24728 Table 3: Center Row Address Patterns (6 runs, 10 modules).
constexpr std::array<std::array<uint8_t, 6>, 52> kCRaps = {{
    {1, 1, 2, 2, 3, 1}, {1, 2, 1, 2, 3, 1}, {1, 2, 2, 1, 3, 1}, {1, 3, 1, 1, 3, 1},
    {1, 3, 1, 2, 2, 1}, {1, 3, 2, 1, 2, 1}, {1, 4, 1, 1, 2, 1}, {1, 4, 1, 2, 1, 1},
    {1, 4, 2, 1, 1, 1}, {1, 3, 3, 1, 1, 1}, {1, 3, 2, 2, 1, 1}, {1, 3, 1, 3, 1, 1},
    {1, 2, 2, 3, 1, 1}, {1, 2, 3, 2, 1, 1}, {1, 2, 4, 1, 1, 1}, {1, 1, 5, 1, 1, 1},
    {1, 1, 4, 2, 1, 1}, {1, 1, 4, 1, 2, 1}, {1, 2, 3, 1, 2, 1}, {1, 2, 3, 1, 1, 2},
    {1, 2, 2, 2, 1, 2}, {1, 2, 2, 2, 2, 1}, {1, 2, 1, 3, 2, 1}, {1, 2, 1, 4, 1, 1},
    {1, 1, 2, 4, 1, 1}, {1, 1, 3, 3, 1, 1}, {1, 1, 3, 2, 2, 1}, {1, 1, 3, 2, 1, 2},
    {1, 1, 3, 1, 2, 2}, {1, 2, 2, 1, 2, 2}, {1, 3, 1, 1, 2, 2}, {1, 3, 1, 1, 1, 3},
    {1, 2, 2, 1, 1, 3}, {1, 1, 3, 1, 1, 3}, {1, 1, 2, 2, 1, 3}, {1, 1, 2, 2, 2, 2},
    {1, 1, 2, 3, 1, 2}, {1, 1, 2, 3, 2, 1}, {1, 1, 1, 4, 2, 1}, {1, 1, 1, 3, 3, 1},
    {1, 1, 1, 3, 2, 2}, {1, 1, 1, 2, 3, 2}, {1, 1, 1, 2, 2, 3}, {1, 1, 1, 1, 3, 3},
    {1, 1, 1, 1, 2, 4}, {1, 1, 1, 2, 1, 4}, {1, 1, 2, 1, 1, 4}, {1, 2, 1, 1, 1, 4},
    {1, 2, 1, 1, 2, 3}, {1, 2, 1, 1, 3, 2}, {1, 1, 2, 1, 3, 2}, {1, 1, 2, 1, 4, 1},
}};

struct MpdfVariant {
    uint8_t cols;
    uint8_t rows;
    uint8_t ec_cw;
    uint8_t rot_fam;
    uint8_t start_row; // 1-based RAP index
};

// ISO/IEC 24728 Table 1 (all 34 symbol configurations).
constexpr MpdfVariant kVariants[34] = {
    {1, 11, 7, 8, 1},    {1, 14, 7, 0, 8},    {1, 17, 7, 0, 36},  {1, 20, 8, 0, 19},
    {1, 24, 8, 8, 9},    {1, 28, 8, 8, 25},   {2, 8, 8, 0, 1},    {2, 11, 9, 8, 1},
    {2, 14, 9, 0, 8},    {2, 17, 10, 0, 36},  {2, 20, 11, 0, 19}, {2, 23, 13, 8, 9},
    {2, 26, 15, 8, 27},  {3, 6, 12, 0, 1},    {3, 8, 14, 0, 7},   {3, 10, 16, 0, 15},
    {3, 12, 18, 0, 25},  {3, 15, 21, 0, 37},  {3, 20, 26, 16, 1}, {3, 26, 32, 8, 1},
    {3, 32, 38, 8, 21},  {3, 38, 44, 16, 15}, {3, 44, 50, 24, 1}, {4, 4, 8, 24, 47},
    {4, 6, 12, 0, 1},    {4, 8, 14, 0, 7},    {4, 10, 16, 0, 15}, {4, 12, 18, 0, 25},
    {4, 15, 21, 0, 37},  {4, 20, 26, 16, 1},  {4, 26, 32, 8, 1},  {4, 32, 38, 8, 21},
    {4, 38, 44, 16, 15}, {4, 44, 50, 24, 1},
};

int match_rap(const int runs[6], bool is_center) {
    int total = 0;
    for (int i = 0; i < 6; ++i) {
        if (runs[i] <= 0) {
            return 0;
        }
        total += runs[i];
    }
    if (total < 10) {
        return 0;
    }
    const float mod = static_cast<float>(total) / 10.0f;
    // Exact integer rounding to 10 modules first.
    int mc[6];
    int sum = 0;
    for (int i = 0; i < 6; ++i) {
        mc[i] = std::max(1, static_cast<int>(std::lround(static_cast<float>(runs[i]) / mod)));
        sum += mc[i];
    }
    const auto &table = is_center ? kCRaps : kLrRaps;
    if (sum == 10) {
        for (size_t idx = 0; idx < 52; ++idx) {
            bool eq = true;
            for (int k = 0; k < 6; ++k) {
                if (mc[k] != static_cast<int>(table[idx][static_cast<size_t>(k)])) {
                    eq = false;
                    break;
                }
            }
            if (eq) {
                return static_cast<int>(idx) + 1;
            }
        }
    }
    return 0;
}

int rap_cluster(int rap_idx_1based) { return ((rap_idx_1based - 1) % 3) * 3; }

int compute_rot_fam(int li, int ri) {
    if (li <= 0 || ri <= 0) {
        return -1;
    }
    int diff = ri - li;
    if (diff < -4) {
        diff += 52;
    }
    const int fam = ((diff + 4) / 8) * 8;
    const int off = diff - fam;
    if (fam > 24 || std::abs(off) > 3) {
        return -1;
    }
    return fam;
}

void extract_row_runs_mpdf(const BitMatrix &bits, int y, std::vector<int> &runs,
                           std::vector<int> &starts) {
    runs.clear();
    starts.clear();
    const int w = bits.width();
    int x = 0;
    while (x < w && !bits.get(x, y)) {
        ++x;
    }
    while (x < w) {
        const bool val = bits.get(x, y);
        const int sx = x;
        while (x < w && bits.get(x, y) == val) {
            ++x;
        }
        starts.push_back(sx);
        runs.push_back(x - sx);
    }
}

void add_unique_mpdf(std::vector<DecodedSymbol> &out, DecodedSymbol sym) {
    for (const auto &e : out) {
        if (e.format == sym.format && e.text == sym.text && e.payload == sym.payload) {
            return;
        }
    }
    out.push_back(std::move(sym));
}

bool try_decode_mpdf_variant(const MpdfVariant &v, const std::map<int, std::vector<int>> &rows,
                             int32_t base_orient, barcode_rect_t bbox,
                             std::vector<DecodedSymbol> &out_symbols) {
    const int total_cw = v.cols * v.rows;
    if (total_cw <= v.ec_cw) {
        return false;
    }
    std::vector<int> flat(static_cast<size_t>(total_cw), 0);
    std::vector<int> erasures;
    int present_rows = 0;
    for (int r = 0; r < v.rows; ++r) {
        const int rap_id = ((v.start_row - 1 + r) % 52) + 1;
        auto it = rows.find(rap_id);
        if (it != rows.end()) {
            ++present_rows;
        }
        for (int c = 0; c < v.cols; ++c) {
            const int idx = r * v.cols + c;
            if (it == rows.end() || c >= static_cast<int>(it->second.size()) ||
                it->second[static_cast<size_t>(c)] < 0) {
                flat[static_cast<size_t>(idx)] = 0;
                erasures.push_back(idx);
            } else {
                flat[static_cast<size_t>(idx)] = it->second[static_cast<size_t>(c)];
            }
        }
    }
    if (present_rows < 3 || static_cast<int>(erasures.size()) > v.ec_cw) {
        return false;
    }
    if (!rs_decode_mod929(flat, v.ec_cw, erasures)) {
        return false;
    }
    const int data_len = total_cw - v.ec_cw;
    // Check for GS1 Composite CC-B (leading codeword 920, ISO/IEC 24723 §9a).
    if (data_len >= 2 && flat[0] == 920) {
        std::vector<int> ccb_stream;
        ccb_stream.reserve(static_cast<size_t>(data_len));
        ccb_stream.push_back(data_len);
        for (int i = 1; i < data_len; ++i) {
            ccb_stream.push_back(flat[static_cast<size_t>(i)]);
        }
        std::vector<uint8_t> raw_bytes;
        std::string raw_text;
        std::string gs1_text;
        if (decode_pdf417_stream(ccb_stream, raw_bytes, raw_text) &&
            decode_gs1_composite_bytes(raw_bytes, gs1_text)) {
            DecodedSymbol sym;
            sym.format = BARCODE_FORMAT_GS1_COMPOSITE_CCB;
            sym.payload.assign(gs1_text.begin(), gs1_text.end());
            sym.text = std::move(gs1_text);
            sym.orientation_degrees = base_orient;
            sym.bounding_box = bbox;
            sym.decoder_id = "gs1_ccb_native";
            add_unique_mpdf(out_symbols, std::move(sym));
            return true;
        }
    }
    // Strip trailing 900 padding codewords and prepend synthetic length for PDF417 stream decoder.
    std::vector<int> stream;
    stream.reserve(static_cast<size_t>(data_len) + 1u);
    stream.push_back(data_len + 1);
    for (int i = 0; i < data_len; ++i) {
        stream.push_back(flat[static_cast<size_t>(i)]);
    }
    std::vector<uint8_t> payload;
    std::string text;
    if (!decode_pdf417_stream(stream, payload, text)) {
        return false;
    }
    DecodedSymbol sym;
    sym.format = BARCODE_FORMAT_MICRO_PDF417;
    sym.payload = std::move(payload);
    sym.text = std::move(text);
    sym.orientation_degrees = base_orient;
    sym.bounding_box = bbox;
    sym.decoder_id = "micropdf417_native";
    add_unique_mpdf(out_symbols, std::move(sym));
    return true;
}

void scan_micropdf417_oriented(const BitMatrix &bits, int32_t base_orient,
                               std::vector<DecodedSymbol> &out_symbols) {
    const int w = bits.width();
    const int h = bits.height();
    if (w < 38 || h < 4) {
        return;
    }

    // Collect rows keyed by (cols, x_bucket) -> rap_id -> data codewords.
    struct BucketKey {
        int cols;
        int x_bucket;
        bool operator<(const BucketKey &o) const {
            return cols != o.cols ? cols < o.cols : x_bucket < o.x_bucket;
        }
    };
    struct Bucket {
        std::map<int, std::vector<int>> rows;
        std::map<int, int> rot_fam_votes;
        barcode_rect_t bbox{0, 0, 0, 0};
        bool has_bbox = false;
    };
    std::map<BucketKey, Bucket> buckets;

    std::vector<int> runs;
    std::vector<int> starts;
    const int y_step = std::max(1, h / 160);
    for (int y = 0; y < h; y += y_step) {
        extract_row_runs_mpdf(bits, y, runs, starts);
        // Minimum runs: 1-col = 6(L) + 8(CW) + 6(R) = 20 runs (+ optional trailing stop bar)
        if (runs.size() < 20) {
            continue;
        }
        for (size_t i = 0; i + 20 <= runs.size(); i += 2) {
            const int li = match_rap(&runs[i], false);
            if (li == 0) {
                continue;
            }
            const int base_cl = rap_cluster(li);
            const size_t rem = runs.size() - i;

            // Try 1, 2, 3, and 4 column layouts anchored at run i.
            auto try_layout = [&](int cols) -> bool {
                int needed = 6 + cols * 8 + 6 + (cols > 2 ? 6 : 0);
                if (rem < static_cast<size_t>(needed)) {
                    return false;
                }
                int cw[4] = {-1, -1, -1, -1};
                int cl[4] = {-1, -1, -1, -1};
                int ci = 0;
                int ri = 0;
                size_t p = i + 6;
                if (cols == 1) {
                    cw[0] = pdf417_runs8_to_codeword(&runs[p], cl[0]);
                    p += 8;
                    ri = match_rap(&runs[p], false);
                } else if (cols == 2) {
                    cw[0] = pdf417_runs8_to_codeword(&runs[p], cl[0]);
                    p += 8;
                    cw[1] = pdf417_runs8_to_codeword(&runs[p], cl[1]);
                    p += 8;
                    ri = match_rap(&runs[p], false);
                } else if (cols == 3) {
                    cw[0] = pdf417_runs8_to_codeword(&runs[p], cl[0]);
                    p += 8;
                    ci = match_rap(&runs[p], true);
                    p += 6;
                    cw[1] = pdf417_runs8_to_codeword(&runs[p], cl[1]);
                    p += 8;
                    cw[2] = pdf417_runs8_to_codeword(&runs[p], cl[2]);
                    p += 8;
                    ri = match_rap(&runs[p], false);
                } else if (cols == 4) {
                    cw[0] = pdf417_runs8_to_codeword(&runs[p], cl[0]);
                    p += 8;
                    cw[1] = pdf417_runs8_to_codeword(&runs[p], cl[1]);
                    p += 8;
                    ci = match_rap(&runs[p], true);
                    p += 6;
                    cw[2] = pdf417_runs8_to_codeword(&runs[p], cl[2]);
                    p += 8;
                    cw[3] = pdf417_runs8_to_codeword(&runs[p], cl[3]);
                    p += 8;
                    ri = match_rap(&runs[p], false);
                }
                if (ri == 0 || (cols > 2 && ci == 0)) {
                    return false;
                }
                // Check rotation family consistency.
                const int rf = cols > 2 ? compute_rot_fam(li, ci) : compute_rot_fam(li, ri);
                if (rf < 0) {
                    return false;
                }
                const int right_cl = cols > 2 ? rap_cluster(ci) : base_cl;
                int ok_cw = 0;
                for (int c = 0; c < cols; ++c) {
                    const int exp_cl = (cols == 3 && c >= 1)   ? right_cl
                                       : (cols == 4 && c >= 2) ? right_cl
                                                               : base_cl;
                    if (cw[c] >= 0 && cl[c] == exp_cl) {
                        ++ok_cw;
                    }
                }
                if (ok_cw == 0) {
                    return false;
                }
                int lrap_sum = 0;
                for (int k = 0; k < 6; ++k) {
                    lrap_sum += runs[i + static_cast<size_t>(k)];
                }
                const int x_bucket = starts[i] / std::max(8, lrap_sum);
                BucketKey key{cols, x_bucket};
                auto &b = buckets[key];
                auto &dst = b.rows[li];
                if (dst.empty()) {
                    dst.assign(static_cast<size_t>(cols), -1);
                }
                for (int c = 0; c < cols; ++c) {
                    const int exp_cl = (cols == 3 && c >= 1)   ? right_cl
                                       : (cols == 4 && c >= 2) ? right_cl
                                                               : base_cl;
                    if (dst[static_cast<size_t>(c)] < 0 && cw[c] >= 0 && cl[c] == exp_cl) {
                        dst[static_cast<size_t>(c)] = cw[c];
                    }
                }
                b.rot_fam_votes[rf]++;
                const int sx = starts[i];
                const int ex = (p + 6 < starts.size()) ? starts[p + 6] : w;
                if (!b.has_bbox) {
                    b.bbox = barcode_rect_t{sx, y, ex - sx, 1};
                    b.has_bbox = true;
                } else {
                    const int minx = std::min(b.bbox.x, sx);
                    const int maxx = std::max(b.bbox.x + b.bbox.width, ex);
                    const int miny = std::min(b.bbox.y, y);
                    const int maxy = std::max(b.bbox.y + b.bbox.height, y + 1);
                    b.bbox = barcode_rect_t{minx, miny, maxx - minx, maxy - miny};
                }
                return true;
            };

            // Try 4-col down to 1-col (prefer largest valid exact layout on this row).
            if (try_layout(4) || try_layout(3) || try_layout(2) || try_layout(1)) {
                break;
            }
        }
    }

    for (const auto &kv : buckets) {
        const int cols = kv.first.cols;
        const Bucket &b = kv.second;
        if (b.rows.size() < 3) {
            continue;
        }
        int best_rf = -1;
        int best_votes = 0;
        for (const auto &rv : b.rot_fam_votes) {
            if (rv.second > best_votes) {
                best_votes = rv.second;
                best_rf = rv.first;
            }
        }
        // Try matching ISO/IEC 24728 variants matching cols & rotation family.
        bool decoded = false;
        for (const auto &v : kVariants) {
            if (v.cols != cols) {
                continue;
            }
            if (best_rf >= 0 && v.rot_fam != best_rf) {
                continue;
            }
            if (try_decode_mpdf_variant(v, b.rows, base_orient, b.bbox, out_symbols)) {
                decoded = true;
                break;
            }
        }
        if (!decoded) {
            // Fallback: try all variants with matching column count.
            for (const auto &v : kVariants) {
                if (v.cols == cols &&
                    try_decode_mpdf_variant(v, b.rows, base_orient, b.bbox, out_symbols)) {
                    break;
                }
            }
        }
    }
}

} // namespace

void decode_micropdf417_from_matrix(const BitMatrix &bits, int32_t base_orientation,
                                    std::vector<DecodedSymbol> &out_symbols) {
    const size_t before = out_symbols.size();
    scan_micropdf417_oriented(bits, base_orientation, out_symbols);
    if (out_symbols.size() == before) {
        BitMatrix r180 = bits.rotate_90_cw().rotate_90_cw();
        scan_micropdf417_oriented(r180, (base_orientation + 180) % 360, out_symbols);
    }
    if (out_symbols.size() == before) {
        BitMatrix r90 = bits.rotate_90_cw();
        scan_micropdf417_oriented(r90, (base_orientation + 90) % 360, out_symbols);
    }
    if (out_symbols.size() == before) {
        BitMatrix r270 = bits.rotate_90_cw().rotate_90_cw().rotate_90_cw();
        scan_micropdf417_oriented(r270, (base_orientation + 270) % 360, out_symbols);
    }
}

bool decode_micropdf417_image(const GrayImageView &view, std::vector<DecodedSymbol> &out_symbols) {
    const size_t before = out_symbols.size();
    {
        BitMatrix b = binarize_otsu(view, false);
        decode_micropdf417_from_matrix(b, 0, out_symbols);
    }
    if (out_symbols.size() == before) {
        BitMatrix b = binarize_adaptive(view, false);
        decode_micropdf417_from_matrix(b, 0, out_symbols);
    }
    if (out_symbols.size() == before) {
        BitMatrix b = binarize_otsu(view, true);
        decode_micropdf417_from_matrix(b, 0, out_symbols);
    }
    return out_symbols.size() > before;
}

} // namespace barcode::twod
