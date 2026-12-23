#include "pdf417_decoder.hpp"

#include "../common/adaptive_threshold.hpp"
#include "../common/gf_rs.hpp"
#include "../gs1_composite/gs1_composite_decoder.hpp"
#include "pdf417_tables.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <map>
#include <string>
#include <vector>

namespace barcode::twod {
namespace {

using pdf417::kCodewordTable;
using pdf417::kSymbolTable;

// PDF417 start (17 modules, 8 runs) & stop (18 modules, 9 runs) patterns
constexpr std::array<int, 8> kStartPattern = {8, 1, 1, 1, 1, 1, 1, 3};
constexpr std::array<int, 9> kStopPattern = {7, 1, 1, 3, 1, 1, 1, 2, 1};

// Compaction mode constants (ISO/IEC 15438 5.4)
constexpr int kTextCompactionModeLatch = 900;
constexpr int kByteCompactionModeLatch = 901;
constexpr int kNumericCompactionModeLatch = 902;
constexpr int kByteCompactionModeLatch6 = 924;
constexpr int kModeShiftToByteMode = 913;
constexpr int kEciCharset = 927;
constexpr int kEciGeneralPurpose = 926;
constexpr int kEciUserDefined = 925;
constexpr int kMacroPdf417ControlBlock = 928;
constexpr int kMacroPdf417Terminator = 922;
constexpr int kBeginMacroPdf417OptionalField = 923;

constexpr char kPunctChars[29] = {';', '<',  '>',  '@', '[', '\\', ']', '_', '`', '~',
                                  '!', '\r', '\t', ',', ':', '\n', '-', '.', '$', '/',
                                  '"', '|',  '*',  '(', ')', '?',  '{', '}', '\''};
constexpr char kMixedChars[25] = {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', '&', '\r', '\t',
                                  ',', ':', '#', '-', '.', '$', '/', '+', '%', '*', '=', '^'};

// Big-integer base-900 -> decimal string (strips leading '1' sentinel per ISO/IEC 15438 5.4.3)
std::string decode_base900_to_decimal(const std::vector<int> &digits) {
    // Store decimal digits in little-endian base 10^4 chunks or simple base 10
    std::vector<uint8_t> dec = {0};
    for (int d : digits) {
        int carry = d;
        for (size_t i = 0; i < dec.size(); ++i) {
            const int v = static_cast<int>(dec[i]) * 900 + carry;
            dec[i] = static_cast<uint8_t>(v % 10);
            carry = v / 10;
        }
        while (carry > 0) {
            dec.push_back(static_cast<uint8_t>(carry % 10));
            carry /= 10;
        }
    }
    std::string s;
    s.reserve(dec.size());
    for (auto it = dec.rbegin(); it != dec.rend(); ++it) {
        s.push_back(static_cast<char>('0' + *it));
    }
    if (!s.empty() && s[0] == '1') {
        s.erase(s.begin());
    }
    return s;
}

bool decode_pdf417_stream_impl(const std::vector<int> &cw, std::vector<uint8_t> &out_payload,
                               std::string &out_text, MacroPdf417Info *out_macro = nullptr) {
    if (out_macro) {
        *out_macro = MacroPdf417Info{};
    }
    if (cw.empty()) {
        return false;
    }
    const int length = cw[0];
    if (length <= 1 || length > static_cast<int>(cw.size())) {
        return false;
    }

    enum class TextMode { ALPHA, LOWER, MIXED, PUNCT, ALPHA_SHIFT, PUNCT_SHIFT };
    out_payload.clear();
    out_text.clear();

    auto emit_byte = [&](uint8_t b) { out_payload.push_back(b); };

    int idx = 1;
    // Default compaction mode at start of PDF417 is Text Alpha
    auto decode_text = [&](int &pos) {
        std::vector<int> sub;
        while (pos < length) {
            const int c = cw[static_cast<size_t>(pos)];
            if (c < kTextCompactionModeLatch) {
                sub.push_back(c / 30);
                sub.push_back(c % 30);
                ++pos;
            } else if (c == kTextCompactionModeLatch) {
                sub.push_back(kTextCompactionModeLatch);
                ++pos;
            } else if (c == kModeShiftToByteMode) {
                if (pos + 1 >= length) {
                    ++pos;
                    break;
                }
                sub.push_back(kModeShiftToByteMode);
                sub.push_back(cw[static_cast<size_t>(pos + 1)]);
                pos += 2;
            } else {
                break;
            }
        }

        TextMode mode = TextMode::ALPHA;
        TextMode prior = TextMode::ALPHA;
        for (size_t i = 0; i < sub.size(); ++i) {
            const int s = sub[i];
            if (s == kModeShiftToByteMode && i + 1 < sub.size()) {
                emit_byte(static_cast<uint8_t>(sub[++i] & 0xFF));
                continue;
            }
            if (s == kTextCompactionModeLatch) {
                mode = TextMode::ALPHA;
                continue;
            }
            if (s < 0 || s >= 30) {
                continue;
            }
            switch (mode) {
            case TextMode::ALPHA:
                if (s < 26) {
                    emit_byte(static_cast<uint8_t>('A' + s));
                } else if (s == 26) {
                    emit_byte(' ');
                } else if (s == 27) {
                    mode = TextMode::LOWER;
                } else if (s == 28) {
                    mode = TextMode::MIXED;
                } else if (s == 29) {
                    prior = mode;
                    mode = TextMode::PUNCT_SHIFT;
                }
                break;
            case TextMode::LOWER:
                if (s < 26) {
                    emit_byte(static_cast<uint8_t>('a' + s));
                } else if (s == 26) {
                    emit_byte(' ');
                } else if (s == 27) {
                    prior = mode;
                    mode = TextMode::ALPHA_SHIFT;
                } else if (s == 28) {
                    mode = TextMode::MIXED;
                } else if (s == 29) {
                    prior = mode;
                    mode = TextMode::PUNCT_SHIFT;
                }
                break;
            case TextMode::MIXED:
                if (s < 25) {
                    emit_byte(static_cast<uint8_t>(kMixedChars[s]));
                } else if (s == 25) {
                    mode = TextMode::PUNCT;
                } else if (s == 26) {
                    emit_byte(' ');
                } else if (s == 27) {
                    mode = TextMode::LOWER;
                } else if (s == 28) {
                    mode = TextMode::ALPHA;
                } else if (s == 29) {
                    prior = mode;
                    mode = TextMode::PUNCT_SHIFT;
                }
                break;
            case TextMode::PUNCT:
                if (s < 29) {
                    emit_byte(static_cast<uint8_t>(kPunctChars[s]));
                } else if (s == 29) {
                    mode = TextMode::ALPHA;
                }
                break;
            case TextMode::ALPHA_SHIFT:
                mode = prior;
                if (s < 26) {
                    emit_byte(static_cast<uint8_t>('A' + s));
                } else if (s == 26) {
                    emit_byte(' ');
                }
                break;
            case TextMode::PUNCT_SHIFT:
                mode = prior;
                if (s < 29) {
                    emit_byte(static_cast<uint8_t>(kPunctChars[s]));
                } else if (s == 29) {
                    mode = TextMode::ALPHA;
                }
                break;
            }
        }
    };

    auto decode_byte = [&](int mode, int &pos) {
        std::vector<int> vals;
        while (pos < length) {
            const int c = cw[static_cast<size_t>(pos)];
            if (c < 900) {
                vals.push_back(c);
                ++pos;
            } else {
                break;
            }
        }
        size_t i = 0;
        while (vals.size() - i >= 5) {
            // Convert 5 base-900 digits -> 6 bytes
            uint64_t acc = 0;
            for (int k = 0; k < 5; ++k) {
                acc = acc * 900u + static_cast<uint64_t>(vals[i + static_cast<size_t>(k)]);
            }
            for (int k = 5; k >= 0; --k) {
                emit_byte(static_cast<uint8_t>((acc >> (8 * k)) & 0xFFu));
            }
            i += 5;
        }
        // Remaining 1..4 codewords (if mode 901, each is a direct byte; if 924, only if exact)
        if (mode == kByteCompactionModeLatch || vals.size() - i < 5) {
            while (i < vals.size()) {
                emit_byte(static_cast<uint8_t>(vals[i++] & 0xFF));
            }
        }
    };

    auto decode_numeric = [&](int &pos) {
        std::vector<int> chunk;
        while (pos < length) {
            const int c = cw[static_cast<size_t>(pos)];
            if (c < 900) {
                chunk.push_back(c);
                ++pos;
                if (chunk.size() == 15) {
                    const std::string s = decode_base900_to_decimal(chunk);
                    for (char ch : s) {
                        emit_byte(static_cast<uint8_t>(ch));
                    }
                    chunk.clear();
                }
            } else {
                break;
            }
        }
        if (!chunk.empty()) {
            const std::string s = decode_base900_to_decimal(chunk);
            for (char ch : s) {
                emit_byte(static_cast<uint8_t>(ch));
            }
        }
    };

    // Start decoding
    if (idx < length && cw[static_cast<size_t>(idx)] < 900) {
        decode_text(idx);
    }
    while (idx < length) {
        const int c = cw[static_cast<size_t>(idx++)];
        if (c == kTextCompactionModeLatch) {
            decode_text(idx);
        } else if (c == kByteCompactionModeLatch || c == kByteCompactionModeLatch6) {
            decode_byte(c, idx);
        } else if (c == kNumericCompactionModeLatch) {
            decode_numeric(idx);
        } else if (c == kModeShiftToByteMode) {
            if (idx < length) {
                emit_byte(static_cast<uint8_t>(cw[static_cast<size_t>(idx++)] & 0xFF));
            }
        } else if (c == kEciCharset) {
            if (idx < length) {
                ++idx;
            }
        } else if (c == kEciGeneralPurpose) {
            idx = std::min(length, idx + 2);
        } else if (c == kEciUserDefined) {
            if (idx < length) {
                ++idx;
            }
        } else if (c == kMacroPdf417ControlBlock) {
            // ISO/IEC 15438 §5.4.4 Macro PDF417 Control Block
            if (out_macro && idx + 2 <= length) {
                MacroPdf417Info info;
                info.present = true;
                // Segment Index (2 codewords in base-900 numeric compaction, ISO/IEC 15438 §5.4.4)
                const std::vector<int> seg_cws = {cw[static_cast<size_t>(idx)],
                                                  cw[static_cast<size_t>(idx + 1)]};
                idx += 2;
                if (seg_cws[0] < 900 && seg_cws[1] < 900) {
                    const std::string seg_str = decode_base900_to_decimal(seg_cws);
                    if (!seg_str.empty()) {
                        info.segment_index =
                            static_cast<int32_t>(std::strtol(seg_str.c_str(), nullptr, 10));
                    }
                }
                // File ID: variable number of codewords < 900 formatted as decimal triples
                while (idx < length && cw[static_cast<size_t>(idx)] < 900) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "%03d", cw[static_cast<size_t>(idx++)]);
                    info.file_id += buf;
                }
                // Optional fields (923 + designator 0..6) and terminator (922)
                auto decode_opt_text = [&](int &p) -> std::string {
                    std::vector<int> sub;
                    while (p < length && cw[static_cast<size_t>(p)] < 900) {
                        sub.push_back(cw[static_cast<size_t>(p)] / 30);
                        sub.push_back(cw[static_cast<size_t>(p)] % 30);
                        ++p;
                    }
                    std::string res;
                    TextMode m = TextMode::ALPHA;
                    TextMode pr = TextMode::ALPHA;
                    for (int s : sub) {
                        if (s < 0 || s >= 30) {
                            continue;
                        }
                        switch (m) {
                        case TextMode::ALPHA:
                            if (s < 26)
                                res.push_back(static_cast<char>('A' + s));
                            else if (s == 26)
                                res.push_back(' ');
                            else if (s == 27)
                                m = TextMode::LOWER;
                            else if (s == 28)
                                m = TextMode::MIXED;
                            else {
                                pr = m;
                                m = TextMode::PUNCT_SHIFT;
                            }
                            break;
                        case TextMode::LOWER:
                            if (s < 26)
                                res.push_back(static_cast<char>('a' + s));
                            else if (s == 26)
                                res.push_back(' ');
                            else if (s == 27) {
                                pr = m;
                                m = TextMode::ALPHA_SHIFT;
                            } else if (s == 28)
                                m = TextMode::MIXED;
                            else {
                                pr = m;
                                m = TextMode::PUNCT_SHIFT;
                            }
                            break;
                        case TextMode::MIXED:
                            if (s < 25)
                                res.push_back(kMixedChars[s]);
                            else if (s == 25)
                                m = TextMode::PUNCT;
                            else if (s == 26)
                                res.push_back(' ');
                            else if (s == 27)
                                m = TextMode::LOWER;
                            else if (s == 28)
                                m = TextMode::ALPHA;
                            else {
                                pr = m;
                                m = TextMode::PUNCT_SHIFT;
                            }
                            break;
                        case TextMode::PUNCT:
                            if (s < 29)
                                res.push_back(kPunctChars[s]);
                            else
                                m = TextMode::ALPHA;
                            break;
                        case TextMode::ALPHA_SHIFT:
                            m = pr;
                            if (s < 26)
                                res.push_back(static_cast<char>('A' + s));
                            else if (s == 26)
                                res.push_back(' ');
                            break;
                        case TextMode::PUNCT_SHIFT:
                            m = pr;
                            if (s < 29)
                                res.push_back(kPunctChars[s]);
                            break;
                        }
                    }
                    return res;
                };
                auto decode_opt_numeric = [&](int &p) -> std::string {
                    std::vector<int> chunk;
                    while (p < length && cw[static_cast<size_t>(p)] < 900) {
                        chunk.push_back(cw[static_cast<size_t>(p++)]);
                    }
                    return chunk.empty() ? std::string() : decode_base900_to_decimal(chunk);
                };
                while (idx < length) {
                    const int tag = cw[static_cast<size_t>(idx++)];
                    if (tag == kMacroPdf417Terminator) {
                        info.is_last_segment = true;
                        break;
                    }
                    if (tag != kBeginMacroPdf417OptionalField || idx >= length) {
                        break;
                    }
                    const int desig = cw[static_cast<size_t>(idx++)];
                    if (desig == 0) {
                        info.filename = decode_opt_text(idx);
                    } else if (desig == 1) {
                        std::vector<int> cnt_cws;
                        while (idx < length && cw[static_cast<size_t>(idx)] < 900) {
                            cnt_cws.push_back(cw[static_cast<size_t>(idx++)]);
                        }
                        if (!cnt_cws.empty()) {
                            const std::string cnt_str = decode_base900_to_decimal(cnt_cws);
                            if (!cnt_str.empty()) {
                                info.segment_count =
                                    static_cast<int32_t>(std::strtol(cnt_str.c_str(), nullptr, 10));
                            }
                        }
                    } else if (desig == 2) {
                        info.timestamp = decode_opt_numeric(idx);
                    } else if (desig == 3) {
                        info.sender = decode_opt_text(idx);
                    } else if (desig == 4) {
                        info.addressee = decode_opt_text(idx);
                    } else if (desig == 5) {
                        const std::string fs = decode_opt_numeric(idx);
                        if (!fs.empty()) {
                            info.file_size = std::strtoll(fs.c_str(), nullptr, 10);
                        }
                    } else if (desig == 6) {
                        const std::string cs = decode_opt_numeric(idx);
                        if (!cs.empty()) {
                            info.checksum =
                                static_cast<int32_t>(std::strtol(cs.c_str(), nullptr, 10));
                        }
                    } else {
                        while (idx < length && cw[static_cast<size_t>(idx)] < 900) {
                            ++idx;
                        }
                    }
                }
                *out_macro = std::move(info);
            }
            break;
        } else if (c == kMacroPdf417Terminator || c == kBeginMacroPdf417OptionalField) {
            break;
        }
    }

    if (out_payload.empty()) {
        return false;
    }
    out_text.assign(reinterpret_cast<const char *>(out_payload.data()), out_payload.size());
    return true;
}

// --- Pattern & codeword lookup ---

int lookup_symbol_codeword(uint32_t symbol_17bit, int &out_cluster) {
    if ((symbol_17bit & 0xFFFF0000u) != 0x10000u) {
        return -1;
    }
    const uint16_t key = static_cast<uint16_t>(symbol_17bit & 0xFFFFu);
    auto it = std::lower_bound(kSymbolTable.begin(), kSymbolTable.end(), key);
    if (it != kSymbolTable.end() && *it == key) {
        const int v =
            static_cast<int>(kCodewordTable[static_cast<size_t>(it - kSymbolTable.begin())]) - 1;
        out_cluster = (v / 929) * 3;
        return v % 929;
    }
    return -1;
}

int runs8_to_codeword(const int runs[8], int &out_cluster) {
    int total = 0;
    for (int i = 0; i < 8; ++i) {
        if (runs[i] <= 0) {
            return -1;
        }
        total += runs[i];
    }
    if (total < 17) {
        return -1;
    }
    const float mod = static_cast<float>(total) / 17.0f;
    // Sample 17 module bits
    int mod_counts[8];
    int sum = 0;
    for (int i = 0; i < 8; ++i) {
        mod_counts[i] =
            std::max(1, static_cast<int>(std::lround(static_cast<float>(runs[i]) / mod)));
        sum += mod_counts[i];
    }
    // Try exact rounding first
    auto encode_bits = [&](const int mc[8]) -> uint32_t {
        uint32_t bits = 0;
        for (int i = 0; i < 8; ++i) {
            const uint32_t b = (i & 1) == 0 ? 1u : 0u;
            for (int k = 0; k < mc[i]; ++k) {
                bits = (bits << 1) | b;
            }
        }
        return bits;
    };
    if (sum == 17) {
        const int cw = lookup_symbol_codeword(encode_bits(mod_counts), out_cluster);
        if (cw >= 0) {
            return cw;
        }
    }
    // Fallback: if nearest-neighbor aliasing adds/drops 1px across the 8 runs (e.g. sum=18 or
    // sum=16 at ~1px/module), try adjusting a single run by -1/+1 to reach sum=17.
    if (sum == 18) {
        for (int i = 0; i < 8; ++i) {
            if (mod_counts[i] > 1) {
                --mod_counts[i];
                const int cw = lookup_symbol_codeword(encode_bits(mod_counts), out_cluster);
                if (cw >= 0) {
                    return cw;
                }
                ++mod_counts[i];
            }
        }
    } else if (sum == 16) {
        for (int i = 0; i < 8; ++i) {
            if (mod_counts[i] < 9) {
                ++mod_counts[i];
                const int cw = lookup_symbol_codeword(encode_bits(mod_counts), out_cluster);
                if (cw >= 0) {
                    return cw;
                }
                --mod_counts[i];
            }
        }
    }

    // Fallback: proportional fractional sampling of the 17 module centers
    uint32_t sym = 0;
    int run_idx = 0;
    int run_end = runs[0];
    for (int m = 0; m < 17; ++m) {
        const float pos = (static_cast<float>(m) + 0.5f) * mod;
        while (run_idx < 7 && pos >= static_cast<float>(run_end)) {
            ++run_idx;
            run_end += runs[run_idx];
        }
        sym = (sym << 1) | ((run_idx & 1) == 0 ? 1u : 0u);
    }
    return lookup_symbol_codeword(sym, out_cluster);
}

template <size_t N>
bool match_pattern(const int runs[N], const std::array<int, N> &pat, float &out_mod) {
    int total = 0;
    int pat_total = 0;
    for (size_t i = 0; i < N; ++i) {
        if (runs[i] <= 0) {
            return false;
        }
        total += runs[i];
        pat_total += pat[i];
    }
    if (total < pat_total) {
        return false;
    }
    const float mod = static_cast<float>(total) / static_cast<float>(pat_total);
    float max_err = 0.0f;
    for (size_t i = 0; i < N; ++i) {
        const float expected = static_cast<float>(pat[i]) * mod;
        const float err = std::fabs(static_cast<float>(runs[i]) - expected) / expected;
        max_err = std::max(max_err, err);
    }
    if (max_err > 0.60f) {
        return false;
    }
    out_mod = mod;
    return true;
}

void extract_row_runs(const BitMatrix &bits, int y, std::vector<int> &runs,
                      std::vector<int> &starts) {
    runs.clear();
    starts.clear();
    const int w = bits.width();
    int x = 0;
    // Skip leading white quiet zone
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

void add_unique_pdf(std::vector<DecodedSymbol> &out, DecodedSymbol sym) {
    for (const auto &e : out) {
        if (e.format == sym.format && e.text == sym.text && e.payload == sym.payload) {
            return;
        }
    }
    out.push_back(std::move(sym));
}

void scan_pdf417_oriented(const BitMatrix &bits, int32_t base_orient,
                          std::vector<DecodedSymbol> &out_symbols) {
    const int w = bits.width();
    const int h = bits.height();
    if (w < 69 || h < 3) {
        return;
    }

    std::vector<int> runs;
    std::vector<int> starts;
    // Key: (row_count, ec_level, col_count) -> map<row_num, data_cw>
    struct SymMeta {
        int row_count = -1;
        int ec_level = -1;
        int col_count = -1;
        bool is_compact = false;
        bool operator<(const SymMeta &o) const {
            if (row_count != o.row_count) {
                return row_count < o.row_count;
            }
            if (ec_level != o.ec_level) {
                return ec_level < o.ec_level;
            }
            if (col_count != o.col_count) {
                return col_count < o.col_count;
            }
            return is_compact < o.is_compact;
        }
    };
    std::map<SymMeta, std::map<int, std::vector<int>>> tables;
    std::map<SymMeta, barcode_rect_t> bboxes;

    const int y_step = std::max(1, h / 160);
    for (int y = 0; y < h; y += y_step) {
        extract_row_runs(bits, y, runs, starts);
        if (runs.size() < 24) { // start(8) + left_ind(8) + >=1 cw(8)
            continue;
        }
        // Find start pattern
        for (size_t i = 0; i + 16 < runs.size(); i += 2) {
            float start_mod = 0.0f;
            if (!match_pattern<8>(&runs[i], kStartPattern, start_mod)) {
                continue;
            }
            // Left row indicator immediately follows start pattern
            int l_cluster = -1;
            const int l_cw = runs8_to_codeword(&runs[i + 8], l_cluster);
            if (l_cw < 0 || l_cluster < 0) {
                continue;
            }
            const int row_num_base = (l_cw / 30) * 3 + (l_cluster / 3);
            const int row_info = l_cw % 30;
            int col_count = -1;
            if (l_cluster == 6) {
                col_count = row_info + 1;
            }

            // Collect subsequent 8-run codewords until stop pattern or end
            std::vector<int> row_cws;
            std::vector<int> row_clusters;
            size_t pos = i + 16;
            size_t end_x_idx = pos;
            bool saw_stop_pattern = false;
            while (pos + 8 <= runs.size()) {
                float stop_mod = 0.0f;
                if (pos + 9 <= runs.size() &&
                    match_pattern<9>(&runs[pos], kStopPattern, stop_mod) &&
                    std::fabs(stop_mod - start_mod) < start_mod * 0.7f) {
                    end_x_idx = pos + 8;
                    saw_stop_pattern = true;
                    break;
                }
                int c_cluster = -1;
                const int cw = runs8_to_codeword(&runs[pos], c_cluster);
                row_cws.push_back(cw);
                row_clusters.push_back(c_cluster);
                pos += 8;
                end_x_idx = pos - 1;
            }
            if (row_cws.empty()) {
                continue;
            }

            // Check right row indicator (standard PDF417) vs Compact/Truncated PDF417
            // (ISO/IEC 15438 5.2.9: omits right row indicator and full stop pattern).
            int data_end = static_cast<int>(row_cws.size());
            const int r_cw = row_cws.back();
            const int r_cluster = row_clusters.back();
            bool has_right_ind = false;
            bool is_compact_row = false;
            if (r_cw >= 0 && r_cluster == l_cluster && saw_stop_pattern) {
                const int r_info = r_cw % 30;
                if (l_cluster == 0) {
                    col_count = r_info + 1;
                }
                has_right_ind = true;
                --data_end;
            } else if (!saw_stop_pattern && pos + 8 > runs.size()) {
                // Verify all remaining codewords match l_cluster (strict compact check).
                int valid_cluster = 0;
                for (size_t k = 0; k < row_cws.size(); ++k) {
                    if (row_cws[k] >= 0 && row_clusters[k] == l_cluster) {
                        ++valid_cluster;
                    }
                }
                if (valid_cluster == static_cast<int>(row_cws.size())) {
                    is_compact_row = true;
                }
            }
            if (!has_right_ind && !is_compact_row) {
                continue;
            }
            if (col_count < 0) {
                col_count = data_end;
            }
            if (col_count >= 1 && col_count <= 30 && data_end == col_count && row_num_base >= 0 &&
                row_num_base < 90) {
                std::vector<int> data_slice(row_cws.begin(), row_cws.begin() + data_end);
                const int x_bucket = starts[i] / std::max(8, static_cast<int>(start_mod * 4.0f));
                SymMeta key{col_count, x_bucket, 0, is_compact_row};
                auto &row_map = tables[key];
                auto &dst = row_map[row_num_base];
                if (dst.empty()) {
                    dst = data_slice;
                } else {
                    for (size_t k = 0; k < dst.size() && k < data_slice.size(); ++k) {
                        if (dst[k] < 0 && data_slice[k] >= 0) {
                            dst[k] = data_slice[k];
                        }
                    }
                }
                // Record EC/row_count hints into auxiliary negative row keys
                if (l_cluster == 0) {
                    row_map[-100 - row_num_base] = {row_info}; // (row_count - 1) / 3
                } else if (l_cluster == 3) {
                    row_map[-200 - row_num_base] = {row_info}; // ec*3 + (row_count - 1)%3
                }
                if (has_right_ind) {
                    const int r_info = r_cw % 30;
                    if (l_cluster == 3) {
                        row_map[-100 - row_num_base] = {r_info};
                    } else if (l_cluster == 6) {
                        row_map[-200 - row_num_base] = {r_info};
                    }
                }
                const int sx = starts[i];
                const int ex = end_x_idx < starts.size() ? starts[end_x_idx] : w;
                auto it_bb = bboxes.find(key);
                if (it_bb == bboxes.end()) {
                    bboxes[key] = barcode_rect_t{sx, y, ex - sx, 1};
                } else {
                    auto &bb = it_bb->second;
                    const int minx = std::min(bb.x, sx);
                    const int maxx = std::max(bb.x + bb.width, ex);
                    const int miny = std::min(bb.y, y);
                    const int maxy = std::max(bb.y + bb.height, y + 1);
                    bb = barcode_rect_t{minx, miny, maxx - minx, maxy - miny};
                }
            }
            break;
        }
    }

    // Assemble & decode each candidate PDF417 symbol table
    for (const auto &kv : tables) {
        const SymMeta &key = kv.first;
        const int col_count = key.row_count; // stored col_count in key.row_count
        const auto &row_map = kv.second;

        int max_row = -1;
        int row_div3 = -1;
        int row_mod3 = -1;
        int ec_level = -1;
        for (const auto &rk : row_map) {
            if (rk.first >= 0) {
                max_row = std::max(max_row, rk.first);
            } else if (rk.first <= -100 && rk.first > -200 && !rk.second.empty()) {
                row_div3 = rk.second[0];
            } else if (rk.first <= -200 && rk.first > -300 && !rk.second.empty()) {
                ec_level = rk.second[0] / 3;
                row_mod3 = rk.second[0] % 3;
            }
        }
        int row_count =
            (row_div3 >= 0 && row_mod3 >= 0) ? (row_div3 * 3 + row_mod3 + 1) : (max_row + 1);
        if (row_count < 3 || row_count > 90 || col_count < 1 || col_count > 30) {
            continue;
        }
        const int total_cw = row_count * col_count;
        std::vector<int> flat(static_cast<size_t>(total_cw), 0);
        std::vector<int> erasures;
        for (int r = 0; r < row_count; ++r) {
            auto it = row_map.find(r);
            for (int c = 0; c < col_count; ++c) {
                const int idx = r * col_count + c;
                if (it == row_map.end() || c >= static_cast<int>(it->second.size()) ||
                    it->second[static_cast<size_t>(c)] < 0) {
                    flat[static_cast<size_t>(idx)] = 0;
                    erasures.push_back(idx);
                } else {
                    flat[static_cast<size_t>(idx)] = it->second[static_cast<size_t>(c)];
                }
            }
        }

        // If ec_level wasn't directly observed from a row%3==1/2 row, try plausible levels
        std::vector<int> ec_candidates;
        if (ec_level >= 0 && ec_level <= 8) {
            ec_candidates.push_back(ec_level);
        } else {
            for (int lv = 0; lv <= 5; ++lv) {
                ec_candidates.push_back(lv);
            }
        }

        for (int lv : ec_candidates) {
            const int ec_count = 1 << (lv + 1);
            if (ec_count >= total_cw || static_cast<int>(erasures.size()) > ec_count) {
                continue;
            }
            DecodedSymbol sym;
            if (decode_pdf417_codewords(flat, ec_count, erasures, sym)) {
                if (key.is_compact) {
                    sym.format = BARCODE_FORMAT_COMPACT_PDF417;
                    sym.decoder_id = "compact_pdf417_native";
                }
                sym.orientation_degrees = base_orient;
                sym.bounding_box = bboxes[key];
                add_unique_pdf(out_symbols, std::move(sym));
                break;
            }
        }
    }
}

} // namespace

bool decode_pdf417_stream(const std::vector<int> &cw, std::vector<uint8_t> &out_payload,
                          std::string &out_text) {
    return decode_pdf417_stream_impl(cw, out_payload, out_text, nullptr);
}

bool decode_pdf417_stream_with_macro(const std::vector<int> &cw, std::vector<uint8_t> &out_payload,
                                     std::string &out_text, MacroPdf417Info &out_macro) {
    return decode_pdf417_stream_impl(cw, out_payload, out_text, &out_macro);
}

int lookup_pdf417_symbol_codeword(uint32_t symbol_17bit, int &out_cluster) {
    return lookup_symbol_codeword(symbol_17bit, out_cluster);
}

int pdf417_runs8_to_codeword(const int runs[8], int &out_cluster) {
    return runs8_to_codeword(runs, out_cluster);
}

bool decode_pdf417_codewords(std::vector<int> codewords, int ec_count,
                             const std::vector<int> &erasures, DecodedSymbol &out_symbol) {
    if (ec_count < 2 || static_cast<int>(codewords.size()) <= ec_count) {
        return false;
    }
    if (!rs_decode_mod929(codewords, ec_count, erasures)) {
        return false;
    }
    const int data_len = static_cast<int>(codewords.size()) - ec_count;
    codewords.resize(static_cast<size_t>(data_len));
    // Check for GS1 Composite CC-C (codeword[1] == 920, ISO/IEC 24723 §9b).
    if (data_len >= 3 && codewords[1] == 920) {
        std::vector<int> ccc_stream;
        ccc_stream.reserve(static_cast<size_t>(data_len));
        const int eff_len = std::min(data_len, codewords[0]);
        ccc_stream.push_back(eff_len - 1);
        for (int i = 2; i < eff_len; ++i) {
            ccc_stream.push_back(codewords[static_cast<size_t>(i)]);
        }
        std::vector<uint8_t> raw_bytes;
        std::string raw_text;
        std::string gs1_text;
        if (decode_pdf417_stream_impl(ccc_stream, raw_bytes, raw_text, nullptr) &&
            decode_gs1_composite_bytes(raw_bytes, gs1_text)) {
            out_symbol.format = BARCODE_FORMAT_GS1_COMPOSITE_CCC;
            out_symbol.payload.assign(gs1_text.begin(), gs1_text.end());
            out_symbol.text = std::move(gs1_text);
            out_symbol.decoder_id = "gs1_ccc_native";
            return true;
        }
    }
    std::vector<uint8_t> payload;
    std::string text;
    MacroPdf417Info macro;
    if (!decode_pdf417_stream_impl(codewords, payload, text, &macro)) {
        return false;
    }
    out_symbol.format = BARCODE_FORMAT_PDF417;
    out_symbol.payload = std::move(payload);
    out_symbol.text = std::move(text);
    out_symbol.decoder_id = "pdf417_native";
    out_symbol.macro_pdf417 = std::move(macro);
    return true;
}

void decode_pdf417_from_matrix(const BitMatrix &bits, int32_t base_orientation,
                               std::vector<DecodedSymbol> &out_symbols) {
    const size_t before = out_symbols.size();
    scan_pdf417_oriented(bits, base_orientation, out_symbols);
    if (out_symbols.size() == before) {
        BitMatrix r180 = bits.rotate_90_cw().rotate_90_cw();
        scan_pdf417_oriented(r180, (base_orientation + 180) % 360, out_symbols);
    }
    if (out_symbols.size() == before) {
        BitMatrix r90 = bits.rotate_90_cw();
        scan_pdf417_oriented(r90, (base_orientation + 90) % 360, out_symbols);
    }
    if (out_symbols.size() == before) {
        BitMatrix r270 = bits.rotate_90_cw().rotate_90_cw().rotate_90_cw();
        scan_pdf417_oriented(r270, (base_orientation + 270) % 360, out_symbols);
    }
}

bool decode_pdf417_image(const GrayImageView &view, std::vector<DecodedSymbol> &out_symbols) {
    const size_t before = out_symbols.size();
    {
        BitMatrix b = binarize_otsu(view, false);
        decode_pdf417_from_matrix(b, 0, out_symbols);
    }
    if (out_symbols.size() == before) {
        BitMatrix b = binarize_adaptive(view, false);
        decode_pdf417_from_matrix(b, 0, out_symbols);
    }
    if (out_symbols.size() == before) {
        BitMatrix b = binarize_otsu(view, true);
        decode_pdf417_from_matrix(b, 0, out_symbols);
    }
    if (out_symbols.size() == before) {
        BitMatrix b = binarize_adaptive(view, true);
        decode_pdf417_from_matrix(b, 0, out_symbols);
    }
    return out_symbols.size() > before;
}

} // namespace barcode::twod
