#include "databar_expanded_decoder.hpp"

#include "../../detection/scanline.hpp"
#include "../../image/gray_image.hpp"
#include "databar_common.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace barcode {
namespace {

constexpr int kFinderCount = 6;
constexpr uint8_t kExpFinders[kFinderCount][5] = {{1, 8, 4, 1, 1}, {3, 6, 4, 1, 1},
                                                  {3, 4, 6, 1, 1}, {3, 2, 8, 1, 1},
                                                  {2, 6, 5, 1, 1}, {2, 2, 9, 1, 1}};

// Returns signed finder in [-6..-1] (R2L) or [1..6] (L2R), or 0 if invalid.
int match_exp_finder(const int32_t *runs, bool r2l) {
    int32_t total = 0;
    for (int i = 0; i < 5; ++i) {
        if (runs[i] <= 0) {
            return 0;
        }
        total += runs[i];
    }
    if (total < 10) {
        return 0;
    }
    int best = 0;
    int32_t best_err = 1000000;
    const int32_t max_err = total * 25 / 100;
    for (int f = 0; f < kFinderCount; ++f) {
        int32_t err = 0;
        for (int i = 0; i < 5; ++i) {
            int idx = r2l ? (4 - i) : i;
            err += std::abs(runs[idx] * 15 - static_cast<int32_t>(kExpFinders[f][i]) * total);
        }
        if (err < best_err && err <= max_err * 15) {
            best_err = err;
            best = f + 1;
        }
    }
    return r2l ? -best : best;
}

struct ExpChar {
    int value = 0;
    int checksum = 0;
    bool valid = false;
};

struct ExpPair {
    ExpChar left;
    ExpChar right;
    int finder = 0;
    int32_t row_y = 0;
};

ExpChar decode_exp_char(const int32_t *runs, int finder, bool reversed) {
    constexpr int kWidest[5] = {7, 5, 4, 3, 1};
    constexpr int kEvenTotal[5] = {4, 20, 52, 104, 204};
    constexpr int kGSum[5] = {0, 348, 1388, 2948, 3988};
    static constexpr int kWeights[24][8] = {{0, 0, 0, 0, 0, 0, 0, 0},
                                            {1, 3, 9, 27, 81, 32, 96, 77},
                                            {20, 60, 180, 118, 143, 7, 21, 63},
                                            {189, 145, 13, 39, 117, 140, 209, 205},
                                            {193, 157, 49, 147, 19, 57, 171, 91},
                                            {62, 186, 136, 197, 169, 85, 44, 132},
                                            {185, 133, 188, 142, 4, 12, 36, 108},
                                            {113, 128, 173, 97, 80, 29, 87, 50},
                                            {150, 28, 84, 41, 123, 158, 52, 156},
                                            {46, 138, 203, 187, 139, 206, 196, 166},
                                            {76, 17, 51, 153, 37, 111, 122, 155},
                                            {43, 129, 176, 106, 107, 110, 119, 146},
                                            {16, 48, 144, 10, 30, 90, 59, 177},
                                            {109, 116, 137, 200, 178, 112, 125, 164},
                                            {70, 210, 208, 202, 184, 130, 179, 115},
                                            {134, 191, 151, 31, 93, 68, 204, 190},
                                            {148, 22, 66, 198, 172, 94, 71, 2},
                                            {6, 18, 54, 162, 64, 192, 154, 40},
                                            {120, 149, 25, 75, 14, 42, 126, 167},
                                            {79, 26, 78, 23, 69, 207, 199, 175},
                                            {103, 98, 83, 38, 114, 131, 182, 124},
                                            {161, 61, 183, 127, 170, 88, 53, 159},
                                            {55, 165, 73, 8, 24, 72, 5, 15},
                                            {45, 135, 194, 160, 58, 174, 100, 89}};

    int odd[4] = {};
    int evn[4] = {};
    if (!databar::normalize_runs_to_modules(runs, 8, 17, reversed, odd, evn)) {
        return {};
    }

    int weight_row = 4 * (std::abs(finder) - 1) + (finder < 0 ? 2 : 0) + (reversed ? 1 : 0);
    if (weight_row < 0 || weight_row >= 24) {
        return {};
    }
    int chk = 0;
    for (int i = 0; i < 4; ++i) {
        chk += odd[i] * kWeights[weight_row][2 * i];
        chk += evn[i] * kWeights[weight_row][2 * i + 1];
    }

    int odd_sum = odd[0] + odd[1] + odd[2] + odd[3];
    if ((odd_sum & 1) != 0 || odd_sum < 5 || odd_sum > 13) {
        return {};
    }
    int group = (13 - odd_sum) / 2;
    int odd_w = kWidest[group];
    int evn_w = 9 - odd_w;
    int v_odd = databar::get_value(odd, 4, odd_w, true);
    int v_evn = databar::get_value(evn, 4, evn_w, false);
    int val = v_odd * kEvenTotal[group] + v_evn + kGSum[group];
    return {val, chk, true};
}

class BitReader {
  public:
    explicit BitReader(std::vector<uint8_t> bits) : bits_(std::move(bits)) {}
    size_t remaining() const { return bits_.size() - pos_; }
    uint32_t peek(size_t n) const {
        uint32_t v = 0;
        for (size_t i = 0; i < n && pos_ + i < bits_.size(); ++i) {
            v = (v << 1) | bits_[pos_ + i];
        }
        return v;
    }
    uint32_t read(size_t n) {
        uint32_t v = peek(n);
        pos_ = std::min(bits_.size(), pos_ + n);
        return v;
    }
    void skip(size_t n) { pos_ = std::min(bits_.size(), pos_ + n); }

  private:
    std::vector<uint8_t> bits_;
    size_t pos_ = 0;
};

std::string pad_num(uint32_t v, int width) {
    std::string s = std::to_string(v);
    while (static_cast<int>(s.size()) < width) {
        s.insert(s.begin(), '0');
    }
    return s;
}

std::string decode_gtin_block(const std::string &prefix, BitReader &br) {
    std::string out = prefix;
    for (int i = 0; i < 4; ++i) {
        out += pad_num(br.read(10), 3);
    }
    int sum = 0;
    for (int i = 0; i < 13; ++i) {
        int d = out[2 + i] - '0';
        sum += (i % 2 == 0) ? (d * 3) : d;
    }
    out.push_back(static_cast<char>('0' + ((10 - (sum % 10)) % 10)));
    return out;
}

std::string decode_general_purpose(BitReader &br) {
    enum State { NUMERIC, ALPHA, ISO646 };
    State st = NUMERIC;
    std::string res;
    while (br.remaining() >= 3) {
        if (st == NUMERIC) {
            if (br.remaining() < 4) {
                break;
            }
            if (br.remaining() < 7) {
                uint32_t v = br.read(4);
                if (v > 0) {
                    res.push_back(static_cast<char>('0' + (v - 1)));
                }
            } else if (br.peek(4) == 0) {
                br.skip(4);
                st = ALPHA;
            } else {
                uint32_t v = br.read(7);
                if (v < 8) {
                    break;
                }
                int d1 = static_cast<int>((v - 8) / 11);
                int d2 = static_cast<int>((v - 8) % 11);
                res.push_back(d1 == 10 ? '\x1d' : static_cast<char>('0' + d1));
                res.push_back(d2 == 10 ? '\x1d' : static_cast<char>('0' + d2));
            }
        } else if (st == ALPHA) {
            if (br.remaining() < 5 &&
                ((0b00100u >> (5 - br.remaining())) == br.peek(br.remaining()))) {
                break;
            }
            if (br.peek(1) == 1) {
                if (br.remaining() < 6) {
                    break;
                }
                uint32_t v = br.read(6);
                static constexpr const char *kLut = "*,-./";
                if (v < 58) {
                    res.push_back(static_cast<char>(v + 33));
                } else if (v < 63) {
                    res.push_back(kLut[v - 58]);
                } else {
                    break;
                }
            } else if (br.peek(3) == 0) {
                br.skip(3);
                st = NUMERIC;
            } else {
                if (br.remaining() < 5) {
                    break;
                }
                uint32_t v = br.read(5);
                if (v == 4) {
                    st = ISO646;
                } else if (v == 15) {
                    res.push_back('\x1d');
                    st = NUMERIC;
                    if (br.remaining() >= 7 && br.peek(7) < 8) {
                        br.skip(3);
                    }
                } else {
                    res.push_back(static_cast<char>(v + 43));
                }
            }
        } else {
            if (br.remaining() < 5 &&
                ((0b00100u >> (5 - br.remaining())) == br.peek(br.remaining()))) {
                break;
            }
            if (br.peek(3) == 0) {
                br.skip(3);
                st = NUMERIC;
            } else {
                uint32_t v5 = br.peek(5);
                if (v5 < 16) {
                    br.skip(5);
                    if (v5 == 4) {
                        st = ALPHA;
                    } else if (v5 == 15) {
                        res.push_back('\x1d');
                        st = NUMERIC;
                    } else {
                        res.push_back(static_cast<char>(v5 + 43));
                    }
                } else if (v5 < 29) {
                    if (br.remaining() < 7) {
                        break;
                    }
                    uint32_t v = br.read(7);
                    res.push_back(static_cast<char>(v < 90 ? v + 1 : v + 7));
                } else {
                    if (br.remaining() < 8) {
                        break;
                    }
                    static constexpr const char *kLut232 = "!\"%&'()*+,-./:;<=>?_ ";
                    uint32_t v = br.read(8);
                    if (v < 232 || v > 252) {
                        break;
                    }
                    res.push_back(kLut232[v - 232]);
                }
            }
        }
    }
    if (!res.empty() && res.back() == '\x1d') {
        res.pop_back();
    }
    return res;
}

std::string decode_expanded_pairs(const std::vector<ExpPair> &pairs) {
    if (pairs.empty() || !pairs.front().left.valid) {
        return {};
    }
    int chk_sum = 0;
    for (const auto &p : pairs) {
        chk_sum += p.left.checksum + (p.right.valid ? p.right.checksum : 0);
    }
    int expected = (chk_sum % 211) + 211 * (2 * static_cast<int>(pairs.size()) - 4 -
                                            (pairs.back().right.valid ? 0 : 1));
    if (pairs.front().left.value != expected) {
        return {};
    }

    std::vector<uint8_t> bits;
    auto push12 = [&](int val) {
        for (int b = 11; b >= 0; --b) {
            bits.push_back(static_cast<uint8_t>((val >> b) & 1));
        }
    };
    if (pairs.front().right.valid) {
        push12(pairs.front().right.value);
    }
    for (size_t i = 1; i < pairs.size(); ++i) {
        push12(pairs[i].left.value);
        if (pairs[i].right.valid) {
            push12(pairs[i].right.value);
        }
    }

    BitReader br(std::move(bits));
    if (br.remaining() < 5) {
        return {};
    }
    br.read(1); // linkage bit
    if (br.peek(1) == 1) {
        br.skip(1);
        br.skip(2);
        std::string hdr = decode_gtin_block(std::string("01") + std::to_string(br.read(4)), br);
        return hdr + decode_general_purpose(br);
    }
    if (br.peek(2) == 0) {
        br.skip(2);
        br.skip(2);
        return decode_general_purpose(br);
    }
    uint32_t b4 = br.peek(4);
    if (b4 == 4) {
        br.skip(4);
        return decode_gtin_block("019", br) + "3103" + pad_num(br.read(15), 6);
    }
    if (b4 == 5) {
        br.skip(4);
        std::string out = decode_gtin_block("019", br);
        uint32_t w = br.read(15);
        out += (w < 10000) ? "3202" : "3203";
        out += pad_num(w < 10000 ? w : w - 10000, 6);
        return out;
    }
    return {};
}

std::vector<ExpPair> parse_row_pairs(const std::vector<int32_t> &runs, size_t start_pos,
                                     int32_t row_y = 0) {
    std::vector<ExpPair> row;
    size_t pos = start_pos;
    while (pos + 13 <= runs.size()) {
        int fl = match_exp_finder(&runs[pos + 8], false);
        int fr = match_exp_finder(&runs[pos + 8], true);
        int f = (fl != 0) ? fl : fr;
        if (f == 0) {
            break;
        }
        ExpChar cl = decode_exp_char(&runs[pos], f, false);
        if (!cl.valid) {
            break;
        }
        ExpChar cr{};
        if (pos + 21 <= runs.size()) {
            cr = decode_exp_char(&runs[pos + 13], f, true);
        }
        ExpPair pair{cl, cr, f, row_y};
        row.push_back(pair);
        if (!cr.valid) {
            break;
        }
        pos += 21;
    }
    return row;
}

bool match_sequence(const std::map<int, std::vector<ExpPair>> &by_finder, const int *seq,
                    size_t seq_len, size_t idx, std::vector<ExpPair> &stack, std::string &out_text,
                    bool require_multi_row) {
    if (idx == seq_len) {
        if (require_multi_row) {
            int32_t min_y = stack.front().row_y;
            int32_t max_y = stack.front().row_y;
            for (const auto &sp : stack) {
                min_y = std::min(min_y, sp.row_y);
                max_y = std::max(max_y, sp.row_y);
            }
            if (max_y - min_y < 4) {
                return false;
            }
        }
        out_text = decode_expanded_pairs(stack);
        return !out_text.empty();
    }
    auto it = by_finder.find(seq[idx]);
    if (it == by_finder.end()) {
        return false;
    }
    for (const auto &p : it->second) {
        if (!p.right.valid && idx + 1 != seq_len) {
            continue;
        }
        stack.push_back(p);
        if (match_sequence(by_finder, seq, seq_len, idx + 1, stack, out_text, require_multi_row)) {
            return true;
        }
        stack.pop_back();
    }
    return false;
}

std::string solve_pair_map(const std::map<int, std::vector<ExpPair>> &by_finder,
                           bool require_multi_row) {
    static const std::vector<std::vector<int>> kSeqs = {{1, -1},
                                                        {1, -2, 2},
                                                        {1, -3, 2, -4},
                                                        {1, -5, 2, -4, 3},
                                                        {1, -5, 2, -4, 4, -6},
                                                        {1, -5, 2, -4, 5, -6, 6},
                                                        {1, -1, 2, -2, 3, -3, 4, -4},
                                                        {1, -1, 2, -2, 3, -3, 4, -5, 5},
                                                        {1, -1, 2, -2, 3, -3, 4, -5, 6, -6},
                                                        {1, -1, 2, -2, 3, -4, 4, -5, 5, -6, 6}};

    auto it = by_finder.find(1);
    if (it == by_finder.end()) {
        return {};
    }
    for (const auto &first : it->second) {
        int seq_idx = (first.left.value / 211 + 4 + 1) / 2 - 2;
        if (seq_idx < 0 || seq_idx >= static_cast<int>(kSeqs.size())) {
            continue;
        }
        const auto &seq = kSeqs[static_cast<size_t>(seq_idx)];
        std::vector<ExpPair> stack = {first};
        std::string text;
        if (match_sequence(by_finder, seq.data(), seq.size(), 1, stack, text, require_multi_row)) {
            return text;
        }
    }
    return {};
}

} // namespace

bool DataBarExpandedDecoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
                                             int32_t row_y, DecodedSymbol &out_symbol) const {
    const size_t first_bar = starts_with_bar ? 0 : 1;
    if (runs.size() < first_bar + 30) {
        return false;
    }
    auto try_dir = [&](const std::vector<int32_t> &r, size_t off, int32_t deg) -> bool {
        if (off >= r.size()) {
            return false;
        }
        auto row = parse_row_pairs(r, off, row_y);
        if (row.size() < 2) {
            return false;
        }
        std::string text = decode_expanded_pairs(row);
        if (text.empty()) {
            return false;
        }
        out_symbol.format = BARCODE_FORMAT_GS1_DATABAR_EXPANDED;
        out_symbol.text = std::move(text);
        out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
        out_symbol.orientation_degrees = deg;
        out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
        out_symbol.decoder_id = "native_databar_expanded";
        return true;
    };
    if (first_bar > 0 && try_dir(runs, first_bar + 1, 0)) {
        return true;
    }
    std::vector<int32_t> rev_runs(runs.rbegin(), runs.rend());
    bool rev_bar = (runs.size() % 2 == 0) ? !starts_with_bar : starts_with_bar;
    const size_t rev_first = rev_bar ? 0 : 1;
    return rev_first > 0 && try_dir(rev_runs, rev_first + 1, 180);
}

bool DataBarExpandedDecoder::decode_expanded_image(const GrayImageView &view, barcode_format_t fmt,
                                                   DecodedSymbol &out_symbol) {
    if (!view.is_valid() || view.height < 24) {
        return false;
    }
    const bool is_stacked = (fmt == BARCODE_FORMAT_GS1_DATABAR_EXPANDED_STACKED);
    for (ScanlineMode mode : {ScanlineMode::GlobalMidpoint, ScanlineMode::LocalAdaptive}) {
        std::map<int, std::vector<ExpPair>> by_finder;
        std::vector<int32_t> runs;
        bool single_row_complete = false;
        int distinct_pair_rows = 0;
        const int32_t step = std::max<int32_t>(1, view.height / 32);
        for (int32_t y = 0; y < view.height; y += step) {
            bool starts_with_bar = false;
            extract_run_lengths_mode(view.row(y), view.width, mode, false, runs, starts_with_bar);
            if (runs.size() < 16) {
                continue;
            }
            bool row_had_new = false;
            for (size_t offset : {size_t(1), size_t(2)}) {
                if (offset >= runs.size()) {
                    continue;
                }
                auto row = parse_row_pairs(runs, offset, y);
                if (row.size() >= 2 && !decode_expanded_pairs(row).empty()) {
                    single_row_complete = true;
                }
                for (const auto &p : row) {
                    auto &vec = by_finder[p.finder];
                    if (vec.size() < 4) {
                        bool seen = false;
                        for (const auto &e : vec) {
                            if (e.left.value == p.left.value && e.right.value == p.right.value) {
                                seen = true;
                                break;
                            }
                        }
                        if (!seen) {
                            vec.push_back(p);
                            row_had_new = true;
                        }
                    }
                }
            }
            if (row_had_new) {
                ++distinct_pair_rows;
            }
        }
        if (is_stacked && (distinct_pair_rows < 2 || single_row_complete)) {
            continue;
        }
        std::string text = solve_pair_map(by_finder, is_stacked);
        if (!text.empty()) {
            out_symbol.format = fmt;
            out_symbol.text = std::move(text);
            out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
            out_symbol.orientation_degrees = 0;
            out_symbol.bounding_box = barcode_rect_t{0, 0, view.width, view.height};
            out_symbol.decoder_id = "native_databar_expanded";
            return true;
        }
    }
    return false;
}

} // namespace barcode
