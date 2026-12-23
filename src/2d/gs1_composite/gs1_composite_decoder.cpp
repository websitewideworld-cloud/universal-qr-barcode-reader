#include "gs1_composite_decoder.hpp"

#include "../common/gf_rs.hpp"
#include "../pdf417/pdf417_decoder.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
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

// ISO/IEC 24723 Tables 9, 10, 11: all 17 CC-A variants.
struct CcaVariant {
    uint8_t cols;
    uint8_t rows;
    uint8_t ec_cw;
    uint8_t left_rap;   // 1-based
    uint8_t centre_rap; // 1-based, 0 if cols==2
    uint8_t right_rap;  // 1-based
    uint8_t cluster;    // 0, 1, 2 (pre-divided by 3)
};

constexpr CcaVariant kCcaVariants[17] = {
    {2, 5, 4, 39, 0, 19, 2},  {2, 6, 4, 1, 0, 33, 0},   {2, 7, 5, 32, 0, 12, 1},
    {2, 8, 5, 8, 0, 40, 1},   {2, 9, 6, 14, 0, 46, 1},  {2, 10, 6, 43, 0, 23, 0},
    {2, 12, 7, 20, 0, 52, 1}, {3, 4, 4, 11, 43, 23, 1}, {3, 5, 5, 1, 33, 13, 0},
    {3, 6, 6, 5, 37, 17, 1},  {3, 7, 7, 15, 47, 27, 2}, {3, 8, 7, 21, 1, 33, 2},
    {4, 3, 4, 40, 20, 52, 0}, {4, 4, 5, 43, 23, 3, 0},  {4, 5, 6, 46, 26, 6, 0},
    {4, 6, 7, 34, 14, 46, 0}, {4, 7, 8, 29, 9, 41, 1},
};

int read_bits_str(const std::string &bits, size_t &bp, size_t k) {
    if (bp + k > bits.size()) {
        return -1;
    }
    int v = 0;
    for (size_t i = 0; i < k; ++i) {
        v = (v << 1) | (bits[bp + i] == '1' ? 1 : 0);
    }
    bp += k;
    return v;
}

bool decode_general_field(const std::string &bits, size_t &bp, std::string &out) {
    enum class Mode { NUM, ALPHA, ISO };
    Mode mode = Mode::NUM;
    const size_t n = bits.size();

    auto iso8_char = [](int v) -> char {
        switch (v) {
        case 232:
            return '!';
        case 233:
            return '"';
        case 234:
            return '%';
        case 235:
            return '&';
        case 236:
            return '\'';
        case 237:
            return '(';
        case 238:
            return ')';
        case 239:
            return '*';
        case 240:
            return '+';
        case 241:
            return ',';
        case 242:
            return '-';
        case 243:
            return '.';
        case 244:
            return '/';
        case 245:
            return ':';
        case 246:
            return ';';
        case 247:
            return '<';
        case 248:
            return '=';
        case 249:
            return '>';
        case 250:
            return '?';
        case 251:
            return '_';
        case 252:
            return ' ';
        default:
            return '\0';
        }
    };

    while (bp < n) {
        if (mode == Mode::NUM) {
            if (n - bp < 4u) {
                break;
            }
            if (n - bp < 7u) {
                const int v = read_bits_str(bits, bp, 4);
                if (v >= 1 && v <= 10) {
                    out.push_back(static_cast<char>('0' + (v - 1)));
                }
                break;
            }
            size_t peek = bp;
            if (read_bits_str(bits, peek, 4) == 0) {
                bp += 4;
                mode = Mode::ALPHA;
                continue;
            }
            const int v = read_bits_str(bits, bp, 7);
            if (v < 8) {
                break;
            }
            const int x = v - 8;
            const int d1 = x / 11;
            const int d2 = x % 11;
            out.push_back(d1 == 10 ? static_cast<char>(0x1D) : static_cast<char>('0' + d1));
            out.push_back(d2 == 10 ? static_cast<char>(0x1D) : static_cast<char>('0' + d2));
        } else if (mode == Mode::ALPHA) {
            if (n - bp < 5u) {
                break;
            }
            const int v5 = read_bits_str(bits, bp, 5);
            if (v5 == 15) {
                out.push_back(static_cast<char>(0x1D));
                mode = Mode::NUM;
            } else if (v5 < 4) {
                bp -= 2; // 000 = 3-bit numeric latch
                mode = Mode::NUM;
            } else if (v5 == 4) {
                mode = Mode::ISO;
            } else if (v5 >= 5 && v5 <= 14) {
                out.push_back(static_cast<char>('0' + (v5 - 5)));
            } else {
                bp -= 5;
                if (n - bp < 6u) {
                    break;
                }
                const int v6 = read_bits_str(bits, bp, 6);
                if (v6 >= 32 && v6 <= 57) {
                    out.push_back(static_cast<char>('A' + (v6 - 32)));
                } else if (v6 == 58) {
                    out.push_back('*');
                } else if (v6 == 59) {
                    out.push_back(',');
                } else if (v6 == 60) {
                    out.push_back('-');
                } else if (v6 == 61) {
                    out.push_back('.');
                } else if (v6 == 62) {
                    out.push_back('/');
                } else {
                    break;
                }
            }
        } else { // Mode::ISO
            if (n - bp < 5u) {
                break;
            }
            const int v5 = read_bits_str(bits, bp, 5);
            if (v5 == 15) {
                out.push_back(static_cast<char>(0x1D));
                mode = Mode::NUM;
            } else if (v5 < 4) {
                bp -= 2; // 000 = 3-bit numeric latch
                mode = Mode::NUM;
            } else if (v5 == 4) {
                mode = Mode::ALPHA;
            } else if (v5 >= 5 && v5 <= 14) {
                out.push_back(static_cast<char>('0' + (v5 - 5)));
            } else {
                bp -= 5;
                if (n - bp < 7u) {
                    break;
                }
                const int v7 = read_bits_str(bits, bp, 7);
                if (v7 >= 64 && v7 <= 89) {
                    out.push_back(static_cast<char>('A' + (v7 - 64)));
                } else if (v7 >= 96 && v7 <= 121) {
                    out.push_back(static_cast<char>('a' + (v7 - 96)));
                } else {
                    bp -= 7;
                    if (n - bp < 8u) {
                        break;
                    }
                    const int v8 = read_bits_str(bits, bp, 8);
                    const char ch = iso8_char(v8);
                    if (ch != '\0') {
                        out.push_back(ch);
                    }
                }
            }
        }
    }
    // Trim trailing FNC1 separator added by padding
    while (!out.empty() && static_cast<uint8_t>(out.back()) == 0x1Du) {
        out.pop_back();
    }
    return !out.empty();
}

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
    int mc[6];
    int sum = 0;
    for (int i = 0; i < 6; ++i) {
        mc[i] = std::max(1, static_cast<int>(std::lround(static_cast<float>(runs[i]) / mod)));
        sum += mc[i];
    }
    if (sum != 10) {
        return 0;
    }
    const auto &table = is_center ? kCRaps : kLrRaps;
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
    return 0;
}

void add_unique_cc(std::vector<DecodedSymbol> &out, DecodedSymbol sym) {
    for (const auto &e : out) {
        if (e.format == sym.format && e.text == sym.text && e.payload == sym.payload) {
            return;
        }
    }
    out.push_back(std::move(sym));
}

} // namespace

bool decode_gs1_composite_bitstring(const std::string &bits, std::string &out_gs1_text) {
    out_gs1_text.clear();
    if (bits.size() < 4u) {
        return false;
    }
    size_t bp = 0;
    if (bits[0] == '0') {
        bp = 1;
        return decode_general_field(bits, bp, out_gs1_text);
    }
    if (bits.size() >= 4u && bits[0] == '1' && bits[1] == '0') {
        bp = 2;
        if (bits[2] == '1' && bits[3] == '1') {
            bp = 4;
            std::string tail;
            if (!decode_general_field(bits, bp, tail)) {
                return false;
            }
            out_gs1_text = "10" + tail;
            return true;
        }
        if (bits.size() < 19u) {
            return false;
        }
        const int d = read_bits_str(bits, bp, 16);
        const int ai_bit = read_bits_str(bits, bp, 1);
        if (d < 0 || ai_bit < 0) {
            return false;
        }
        const int yr = d / 384;
        const int rem = d % 384;
        const int mo = rem / 32 + 1;
        const int dy = rem % 32;
        if (mo < 1 || mo > 12 || dy < 1 || dy > 31) {
            return false;
        }
        char head[16];
        std::snprintf(head, sizeof(head), "%s%02d%02d%02d", ai_bit == 0 ? "11" : "17", yr, mo, dy);
        std::string tail;
        decode_general_field(bits, bp, tail);
        if (!tail.empty() && static_cast<uint8_t>(tail[0]) == 0x1Du) {
            out_gs1_text = std::string(head) + tail.substr(1);
        } else if (!tail.empty()) {
            out_gs1_text = std::string(head) + "10" + tail;
        } else {
            out_gs1_text = head;
        }
        return true;
    }
    return false;
}

bool decode_gs1_composite_bytes(const std::vector<uint8_t> &bytes, std::string &out_gs1_text) {
    if (bytes.empty()) {
        return false;
    }
    std::string bits;
    bits.reserve(bytes.size() * 8u);
    for (uint8_t b : bytes) {
        for (int k = 7; k >= 0; --k) {
            bits.push_back(((b >> k) & 1u) ? '1' : '0');
        }
    }
    return decode_gs1_composite_bitstring(bits, out_gs1_text);
}

std::string unpack_cca_base928(const std::vector<int> &codewords, int data_count) {
    std::string out;
    int idx = 0;
    while (idx < data_count) {
        const int cnt = std::min(7, data_count - idx);
        const int bit_cnt = (cnt == 7) ? 69 : (cnt * 10 - 1);
        // Big integer (up to 69 bits -> 3 x uint32_t) in base 928
        uint64_t limbs[2] = {0, 0}; // low 64 bits, high 5 bits
        for (int i = 0; i < cnt; ++i) {
            const uint64_t d = static_cast<uint64_t>(codewords[static_cast<size_t>(idx + i)]);
            const uint64_t lo_hi = (limbs[0] >> 32) * 928ull;
            const uint64_t lo_lo = (limbs[0] & 0xFFFFFFFFull) * 928ull + d;
            const uint64_t mid = lo_hi + (lo_lo >> 32);
            limbs[0] = (mid << 32) | (lo_lo & 0xFFFFFFFFull);
            limbs[1] = limbs[1] * 928ull + (mid >> 32);
        }
        for (int b = bit_cnt - 1; b >= 0; --b) {
            const bool bit =
                (b < 64) ? (((limbs[0] >> b) & 1ull) != 0) : (((limbs[1] >> (b - 64)) & 1ull) != 0);
            out.push_back(bit ? '1' : '0');
        }
        idx += cnt;
    }
    return out;
}

void decode_cca_from_matrix(const BitMatrix &bits, int32_t base_orientation,
                            std::vector<DecodedSymbol> &out_symbols) {
    const int w = bits.width();
    const int h = bits.height();
    if (w < 40 || h < 6) {
        return;
    }

    struct CcaRow {
        int left_rap = 0;
        int right_rap = 0;
        int centre_rap = 0;
        int cols = 0;
        std::vector<int> cws;
        std::vector<int> clusters;
    };

    // Collect candidate rows by y-coordinate
    std::map<int, CcaRow> rows;
    for (int y = 0; y < h; ++y) {
        // Extract horizontal alternating run lengths starting from first dark pixel
        int x = 0;
        while (x < w && !bits.get(x, y)) {
            ++x;
        }
        if (x >= w) {
            continue;
        }
        std::vector<int> runs;
        bool cur = true;
        int run_len = 0;
        for (; x < w; ++x) {
            const bool p = bits.get(x, y);
            if (p == cur) {
                ++run_len;
            } else {
                runs.push_back(run_len);
                cur = p;
                run_len = 1;
            }
        }
        runs.push_back(run_len);

        // Try 4-col (32 data runs + 18 RAP runs + stop = 51 runs) and 2-col (16+12+1=29 runs)
        // Layout:
        //   cols=2: L(6) CW0(8) CW1(8) R(6) Stop(1) -> 29 runs
        //   cols=3: CW0(8) C(6) CW1(8) CW2(8) R(6) Stop(1) -> 37 runs
        //   cols=4: L(6) CW0(8) CW1(8) C(6) CW2(8) CW3(8) R(6) Stop(1) -> 51 runs
        for (size_t s = 0; s < runs.size(); s += 2) {
            const size_t rem = runs.size() - s;
            if (rem >= 51u) {
                const int lr = match_rap(&runs[s], false);
                const int cr = match_rap(&runs[s + 22], true);
                const int rr = match_rap(&runs[s + 44], false);
                if (lr > 0 && cr > 0 && rr > 0) {
                    CcaRow row;
                    row.cols = 4;
                    row.left_rap = lr;
                    row.centre_rap = cr;
                    row.right_rap = rr;
                    row.cws.resize(4, -1);
                    row.clusters.resize(4, -1);
                    const size_t off[4] = {s + 6, s + 14, s + 28, s + 36};
                    for (int k = 0; k < 4; ++k) {
                        row.cws[static_cast<size_t>(k)] = pdf417_runs8_to_codeword(
                            &runs[off[k]], row.clusters[static_cast<size_t>(k)]);
                    }
                    rows[y] = std::move(row);
                    break;
                }
            }
            if (rem >= 29u) {
                const int lr = match_rap(&runs[s], false);
                const int rr = match_rap(&runs[s + 22], false);
                if (lr > 0 && rr > 0) {
                    CcaRow row;
                    row.cols = 2;
                    row.left_rap = lr;
                    row.right_rap = rr;
                    row.cws.resize(2, -1);
                    row.clusters.resize(2, -1);
                    const size_t off[2] = {s + 6, s + 14};
                    for (int k = 0; k < 2; ++k) {
                        row.cws[static_cast<size_t>(k)] = pdf417_runs8_to_codeword(
                            &runs[off[k]], row.clusters[static_cast<size_t>(k)]);
                    }
                    rows[y] = std::move(row);
                    break;
                }
            }
        }
    }

    if (rows.empty()) {
        return;
    }

    // Try matching all 17 CC-A variants against collected row RAP signatures
    for (int vi = 0; vi < 17; ++vi) {
        const auto &var = kCcaVariants[vi];
        if (var.cols == 3) {
            continue;
        }
        const int total_cw = var.cols * var.rows;
        const int data_cw = total_cw - var.ec_cw;
        std::vector<int> cws(static_cast<size_t>(total_cw), 0);
        std::vector<bool> seen(static_cast<size_t>(var.rows), false);
        int seen_rows = 0;
        for (const auto &kv : rows) {
            const auto &row = kv.second;
            if (row.cols != var.cols) {
                continue;
            }
            for (int r = 0; r < var.rows; ++r) {
                const int exp_lr = ((var.left_rap - 1 + r) % 52) + 1;
                const int exp_rr = ((var.right_rap - 1 + r) % 52) + 1;
                const int exp_cr = var.centre_rap ? (((var.centre_rap - 1 + r) % 52) + 1) : 0;
                if (row.left_rap == exp_lr && row.right_rap == exp_rr && row.centre_rap == exp_cr &&
                    !seen[static_cast<size_t>(r)]) {
                    seen[static_cast<size_t>(r)] = true;
                    ++seen_rows;
                    for (int c = 0; c < var.cols; ++c) {
                        cws[static_cast<size_t>(r * var.cols + c)] =
                            row.cws[static_cast<size_t>(c)];
                    }
                    break;
                }
            }
        }
        if (seen_rows < var.rows) {
            continue;
        }
        std::vector<int> erasures;
        for (int i = 0; i < total_cw; ++i) {
            if (cws[static_cast<size_t>(i)] < 0) {
                cws[static_cast<size_t>(i)] = 0;
                erasures.push_back(i);
            }
        }
        if (static_cast<int>(erasures.size()) > var.ec_cw) {
            continue;
        }
        if (!rs_decode_mod929(cws, var.ec_cw, erasures)) {
            continue;
        }
        const std::string bitstr = unpack_cca_base928(cws, data_cw);
        std::string gs1_text;
        if (!decode_gs1_composite_bitstring(bitstr, gs1_text)) {
            continue;
        }
        DecodedSymbol sym;
        sym.format = BARCODE_FORMAT_GS1_COMPOSITE_CCA;
        sym.payload.assign(gs1_text.begin(), gs1_text.end());
        sym.text = std::move(gs1_text);
        sym.orientation_degrees = base_orientation;
        sym.decoder_id = "gs1_cca_native";
        add_unique_cc(out_symbols, std::move(sym));
        return;
    }
}

} // namespace barcode::twod
