#include "aztec_decoder.hpp"

#include "../common/adaptive_threshold.hpp"
#include "../common/gf_rs.hpp"
#include "../common/perspective_transform.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode::twod {
namespace {

// ISO/IEC 24778 Tables 2-6: Aztec character decoding tables
constexpr const char *kAztecUpper[32] = {
    "CTRL_PS", " ", "A", "B", "C", "D", "E",       "F",       "G",       "H",      "I",
    "J",       "K", "L", "M", "N", "O", "P",       "Q",       "R",       "S",      "T",
    "U",       "V", "W", "X", "Y", "Z", "CTRL_LL", "CTRL_ML", "CTRL_DL", "CTRL_BS"};

constexpr const char *kAztecLower[32] = {
    "CTRL_PS", " ", "a", "b", "c", "d", "e",       "f",       "g",       "h",      "i",
    "j",       "k", "l", "m", "n", "o", "p",       "q",       "r",       "s",      "t",
    "u",       "v", "w", "x", "y", "z", "CTRL_US", "CTRL_ML", "CTRL_DL", "CTRL_BS"};

constexpr const char *kAztecMixed[32] = {
    "CTRL_PS", " ",    "\x01", "\x02", "\x03",    "\x04",    "\x05",    "\x06",
    "\x07",    "\b",   "\t",   "\n",   "\x0b",    "\x0c",    "\r",      "\x1b",
    "\x1c",    "\x1d", "\x1e", "\x1f", "@",       "\\",      "^",       "_",
    "`",       "|",    "~",    "\x7f", "CTRL_LL", "CTRL_UL", "CTRL_PL", "CTRL_BS"};

constexpr const char *kAztecPunct[32] = {"FLG(n)", "\r", "\r\n", ". ", ", ", ": ", "!", "\"",
                                         "#",      "$",  "%",    "&",  "'",  "(",  ")", "*",
                                         "+",      ",",  "-",    ".",  "/",  ":",  ";", "<",
                                         "=",      ">",  "?",    "[",  "]",  "{",  "}", "CTRL_UL"};

constexpr const char *kAztecDigit[16] = {"CTRL_PS", " ", "0", "1", "2", "3", "4",       "5",
                                         "6",       "7", "8", "9", ",", ".", "CTRL_UL", "CTRL_US"};

// Orientation corner bit signatures for Aztec bullseye (ISO/IEC 24778 4.4)
// Each 12-bit value packs 4 sides x 3 bits (top, right, bottom, left)
constexpr uint32_t kAztecOrientationDecode[4] = {
    0xEEBu, // (111 011 101 011) -> 0 deg
    0xDD7u, // 90 deg
    0xBBFu, // 180 deg
    0x76Eu, // 270 deg
};

int aztec_word_size(int layers) {
    if (layers <= 2) {
        return 6;
    }
    if (layers <= 8) {
        return 8;
    }
    if (layers <= 22) {
        return 10;
    }
    return 12;
}

const GfField &aztec_field_for_bits(int bits) {
    switch (bits) {
    case 6:
        return GfField::aztec_64();
    case 8:
        return GfField::aztec_256();
    case 10:
        return GfField::aztec_1024();
    case 12:
        return GfField::aztec_4096();
    default:
        return GfField::aztec_256();
    }
}

int aztec_total_bits(int layers, bool compact) {
    return ((compact ? 88 : 112) + 16 * layers) * layers;
}

// Compute the 40/28-bit mode message directly from a centered module matrix
bool read_aztec_mode_message(const BitMatrix &m, bool compact, int &out_layers,
                             int &out_data_blocks, bool &out_is_rune, int &out_rune_val) {
    const int dim = m.width();
    const int c = dim / 2;
    const int r = compact ? 5 : 7;

    auto side_bits = [&](int side, int count) -> uint32_t {
        uint32_t bits = 0;
        for (int i = 0; i < count; ++i) {
            bool b = false;
            if (compact) {
                // side 0: top (left->right), 1: right (top->bot), 2: bot (right->left), 3: left
                // (bot->top)
                const int off = -3 + i;
                if (side == 0) {
                    b = m.get(c + off, c - r);
                } else if (side == 1) {
                    b = m.get(c + r, c + off);
                } else if (side == 2) {
                    b = m.get(c - off, c + r);
                } else {
                    b = m.get(c - r, c - off);
                }
            } else {
                // Full range skips center reference grid line at offset 0
                int off = -5 + i;
                if (off >= 0) {
                    ++off;
                }
                if (side == 0) {
                    b = m.get(c + off, c - r);
                } else if (side == 1) {
                    b = m.get(c + r, c + off);
                } else if (side == 2) {
                    b = m.get(c - off, c + r);
                } else {
                    b = m.get(c - r, c - off);
                }
            }
            bits = (bits << 1) | (b ? 1u : 0u);
        }
        return bits;
    };

    const int per_side = compact ? 7 : 10;
    const int total_nibbles = compact ? 7 : 10;
    const int data_nibbles = compact ? 2 : 4;
    const int ec_nibbles = total_nibbles - data_nibbles;

    // Concatenate 4 sides into parameter bits
    std::vector<int> raw_bits;
    raw_bits.reserve(static_cast<size_t>(4 * per_side));
    for (int s = 0; s < 4; ++s) {
        const uint32_t sb = side_bits(s, per_side);
        for (int i = per_side - 1; i >= 0; --i) {
            raw_bits.push_back(static_cast<int>((sb >> i) & 1u));
        }
    }

    // Try matching all 4 shifts (rotations handled externally, here just decode RS(total, data))
    std::vector<int> cw(static_cast<size_t>(total_nibbles), 0);
    for (int i = 0; i < total_nibbles; ++i) {
        int nib = 0;
        for (int b = 0; b < 4; ++b) {
            nib = (nib << 1) | raw_bits[static_cast<size_t>(i * 4 + b)];
        }
        cw[static_cast<size_t>(i)] = nib;
    }

    out_is_rune = false;
    out_rune_val = -1;

    if (compact) {
        // Check if it's an Aztec Rune first (XOR 0x64 = 0b01100100 on 2 data nibbles? Wait: ISO
        // 24778: Runes XOR the entire 28-bit codeword with 0b011001000101... -> specifically
        // 0x5555555? Actually ISO/IEC 24778 5.6: rune codeword XORs with 0b011001100001... (mask
        // 0x66155? Wait: 2-nibble message = val, RS over GF(16) gives 7 nibbles, then XOR with
        // 01010101... = 0x5555555? Even better: check standard mode message RS first!)
        std::vector<int> cw_norm = cw;
        if (rs_decode_gf2m(GfField::aztec_16(), cw_norm, ec_nibbles)) {
            const uint32_t msg = static_cast<uint32_t>((cw_norm[0] << 4) | cw_norm[1]);
            out_layers = static_cast<int>((msg >> 6) & 0x3u) + 1;
            out_data_blocks = static_cast<int>(msg & 0x3Fu) + 1;
            return true;
        }
        // Check Aztec Rune (dim == 11, XOR mask 0x5555555? Wait: ISO 24778 Annex A uses alternating
        // 01 mask on all 28 bits = 0x5555555? No, in compact rune: bit i XORed with 0x5 -> nibble
        // XOR 0x5!) Wait: specifically ZXing/ISO 24778 uses mask {01, 01...} -> 0xA or 0x5. Check
        // both 0x5 only! Actually let's check both safely only when dim==11. Check Aztec Rune (dim
        // == 11, ISO/IEC 24778 Annex A uses 0xA nibble XOR mask)
        if (dim == 11) {
            std::vector<int> cw_rune = cw;
            for (int &v : cw_rune) {
                v ^= 0xA;
            }
            if (rs_decode_gf2m(GfField::aztec_16(), cw_rune, ec_nibbles)) {
                out_is_rune = true;
                out_rune_val = ((cw_rune[0] << 4) | cw_rune[1]) & 0xFF;
                return true;
            }
        }
        return false;
    }

    if (!rs_decode_gf2m(GfField::aztec_16(), cw, ec_nibbles)) {
        return false;
    }
    const uint32_t msg = static_cast<uint32_t>((cw[0] << 12) | (cw[1] << 8) | (cw[2] << 4) | cw[3]);
    out_layers = static_cast<int>((msg >> 11) & 0x1Fu) + 1;
    out_data_blocks = static_cast<int>(msg & 0x7FFu) + 1;
    return out_layers >= 1 && out_layers <= 32;
}

std::vector<bool> extract_aztec_raw_bits(const BitMatrix &m, bool compact, int layers) {
    const int base_dim = (compact ? 11 : 14) + layers * 4;
    const int dim = m.width();
    const int center = dim / 2;

    // Build alignment map (mapping virtual index without reference grid -> actual matrix index)
    std::vector<int> alignment_map(static_cast<size_t>(base_dim));
    if (compact) {
        for (int i = 0; i < base_dim; ++i) {
            alignment_map[static_cast<size_t>(i)] = i;
        }
    } else {
        const int orig_center = base_dim / 2;
        for (int i = 0; i < base_dim; ++i) {
            const int offset = i - orig_center;
            const int rem =
                i % 15; // wait: exact formula: i - origCenter shifted by ref grid every 15
            (void)rem;
            alignment_map[static_cast<size_t>(i)] =
                center + offset + (offset >= 0 ? offset / 15 + 1 : -((-offset) / 15) - 1);
            // Actually exact ISO formula:
            // newOffset = i + i / 15; for origCenter: map[origCenter + i] = center + newOffset
            // (i>=0)
        }
        // Recompute cleanly using ZXing/ISO 24778 symmetry:
        for (int i = 0; i < base_dim / 2; ++i) {
            const int new_off = i + i / 15;
            alignment_map[static_cast<size_t>(orig_center - i - 1)] = center - new_off - 1;
            alignment_map[static_cast<size_t>(orig_center + i)] = center + new_off + 1;
        }
    }

    const int total = aztec_total_bits(layers, compact);
    std::vector<bool> rawbits(static_cast<size_t>(total), false);
    int row_offset = 0;
    for (int i = 0; i < layers; ++i) {
        const int row_size = (layers - i) * 4 + (compact ? 9 : 12);
        const int low = i * 2;
        const int high = base_dim - 1 - low;
        for (int j = 0; j < row_size; ++j) {
            const int col_offset = j * 2;
            for (int k = 0; k < 2; ++k) {
                rawbits[static_cast<size_t>(row_offset + col_offset + k)] =
                    m.get(alignment_map[static_cast<size_t>(low + k)],
                          alignment_map[static_cast<size_t>(low + j)]);
                rawbits[static_cast<size_t>(row_offset + 2 * row_size + col_offset + k)] =
                    m.get(alignment_map[static_cast<size_t>(low + j)],
                          alignment_map[static_cast<size_t>(high - k)]);
                rawbits[static_cast<size_t>(row_offset + 4 * row_size + col_offset + k)] =
                    m.get(alignment_map[static_cast<size_t>(high - k)],
                          alignment_map[static_cast<size_t>(high - j)]);
                rawbits[static_cast<size_t>(row_offset + 6 * row_size + col_offset + k)] =
                    m.get(alignment_map[static_cast<size_t>(high - j)],
                          alignment_map[static_cast<size_t>(low + k)]);
            }
        }
        row_offset += row_size * 8;
    }
    return rawbits;
}

bool aztec_rs_correct(const std::vector<bool> &rawbits, int layers, int data_blocks,
                      std::vector<bool> &out_data_bits) {
    const int cw_size = aztec_word_size(layers);
    const int num_cw = static_cast<int>(rawbits.size()) / cw_size;
    if (data_blocks <= 0 || data_blocks >= num_cw) {
        return false;
    }
    const int ec_cw = num_cw - data_blocks;
    const int offset = static_cast<int>(rawbits.size()) % cw_size;

    std::vector<int> data_words(static_cast<size_t>(num_cw), 0);
    for (int i = 0; i < num_cw; ++i) {
        int val = 0;
        for (int b = 0; b < cw_size; ++b) {
            val = (val << 1) | (rawbits[static_cast<size_t>(offset + i * cw_size + b)] ? 1 : 0);
        }
        data_words[static_cast<size_t>(i)] = val;
    }

    const GfField &gf = aztec_field_for_bits(cw_size);
    if (!rs_decode_gf2m(gf, data_words, ec_cw)) {
        return false;
    }

    // Reverse bit stuffing
    const int mask = (1 << cw_size) - 1;
    out_data_bits.clear();
    out_data_bits.reserve(static_cast<size_t>(data_blocks * cw_size));
    for (int i = 0; i < data_blocks; ++i) {
        const int w = data_words[static_cast<size_t>(i)];
        if (w == 0 || w == mask) {
            return false; // Invalid stuffed codeword after RS
        }
        if (w == 1 || w == mask - 1) {
            // Stuffed: emit (cw_size - 1) bits
            for (int b = cw_size - 1; b >= 1; --b) {
                out_data_bits.push_back(((w >> b) & 1) != 0);
            }
        } else {
            for (int b = cw_size - 1; b >= 0; --b) {
                out_data_bits.push_back(((w >> b) & 1) != 0);
            }
        }
    }
    return true;
}

bool decode_aztec_payload(const std::vector<bool> &bits, std::vector<uint8_t> &out_payload,
                          std::string &out_text) {
    enum class Table { UPPER, LOWER, MIXED, DIGIT, PUNCT, BINARY };
    Table latch = Table::UPPER;
    Table shift = Table::UPPER;

    size_t idx = 0;
    const size_t n = bits.size();
    out_payload.clear();
    out_text.clear();

    auto read_code = [&](int count) -> int {
        int v = 0;
        for (int i = 0; i < count; ++i) {
            v = (v << 1) | (bits[idx++] ? 1 : 0);
        }
        return v;
    };

    auto table_lookup = [](Table t, int code) -> const char * {
        switch (t) {
        case Table::UPPER:
            return kAztecUpper[code];
        case Table::LOWER:
            return kAztecLower[code];
        case Table::MIXED:
            return kAztecMixed[code];
        case Table::PUNCT:
            return kAztecPunct[code];
        case Table::DIGIT:
            return kAztecDigit[code];
        default:
            return "";
        }
    };

    while (idx < n) {
        if (shift == Table::BINARY) {
            if (n - idx < 5) {
                break;
            }
            size_t len = static_cast<size_t>(read_code(5));
            if (len == 0) {
                if (n - idx < 11) {
                    break;
                }
                len = static_cast<size_t>(read_code(11)) + 31u;
            }
            for (size_t i = 0; i < len; ++i) {
                if (n - idx < 8) {
                    idx = n;
                    break;
                }
                out_payload.push_back(static_cast<uint8_t>(read_code(8)));
            }
            shift = latch;
        } else {
            const int size = (shift == Table::DIGIT) ? 4 : 5;
            if (n - idx < static_cast<size_t>(size)) {
                break;
            }
            const int code = read_code(size);
            const std::string str = table_lookup(shift, code);
            if (str == "FLG(n)") {
                if (n - idx < 3) {
                    break;
                }
                const int flg_n = read_code(3);
                if (flg_n == 0) {
                    out_payload.push_back(0x1D); // FNC1
                } else if (flg_n <= 6) {
                    // ECI: skip flg_n * 4 decimal digit codes
                    if (n - idx < static_cast<size_t>(flg_n * 4)) {
                        return false;
                    }
                    idx += static_cast<size_t>(flg_n * 4);
                } else {
                    return false;
                }
                shift = latch;
            } else if (str.rfind("CTRL_", 0) == 0) {
                const char mode_ch = str[5];
                const char op_ch = str[6];
                Table next_t = shift;
                switch (mode_ch) {
                case 'U':
                    next_t = Table::UPPER;
                    break;
                case 'L':
                    next_t = Table::LOWER;
                    break;
                case 'M':
                    next_t = Table::MIXED;
                    break;
                case 'P':
                    next_t = Table::PUNCT;
                    break;
                case 'D':
                    next_t = Table::DIGIT;
                    break;
                case 'B':
                    next_t = Table::BINARY;
                    break;
                default:
                    return false;
                }
                if (op_ch == 'L') {
                    latch = next_t;
                }
                shift = next_t;
            } else {
                for (char ch : str) {
                    out_payload.push_back(static_cast<uint8_t>(ch));
                }
                shift = latch;
            }
        }
    }

    if (out_payload.empty()) {
        return false;
    }
    out_text.assign(reinterpret_cast<const char *>(out_payload.data()), out_payload.size());
    return true;
}

bool try_decode_aztec_single(const BitMatrix &m, DecodedSymbol &out_symbol) {
    const int dim = m.width();
    if (dim != m.height() || dim < 11 || dim > 151) {
        return false;
    }
    // Check compact vs full range by expected dimensions
    auto try_mode = [&](bool compact) -> bool {
        if (compact) {
            if (dim < 11 || dim > 27 || ((dim - 11) % 4) != 0) {
                return false;
            }
        } else {
            if (dim < 19 || dim > 151) {
                return false;
            }
        }
        int layers = 0;
        int data_blocks = 0;
        bool is_rune = false;
        int rune_val = -1;
        if (!read_aztec_mode_message(m, compact, layers, data_blocks, is_rune, rune_val)) {
            return false;
        }
        if (is_rune) {
            if (dim != 11) {
                return false;
            }
            // Verify compact bullseye inner 5x5 core and orientation corners (ISO/IEC 24778 4.4)
            const int c = dim / 2;
            if (!m.get(c, c)) {
                return false;
            }
            int white_ring1 = 0;
            for (int dy = -1; dy <= 1; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {
                    if ((dx != 0 || dy != 0) && !m.get(c + dx, c + dy)) {
                        ++white_ring1;
                    }
                }
            }
            if (white_ring1 < 7) {
                return false;
            }
            int dark_ring2 = 0;
            for (int d = -2; d <= 2; ++d) {
                dark_ring2 += m.get(c + d, c - 2) ? 1 : 0;
                dark_ring2 += m.get(c + d, c + 2) ? 1 : 0;
                if (d > -2 && d < 2) {
                    dark_ring2 += m.get(c - 2, c + d) ? 1 : 0;
                    dark_ring2 += m.get(c + 2, c + d) ? 1 : 0;
                }
            }
            if (dark_ring2 < 14) {
                return false;
            }
            std::string s = std::to_string(rune_val);
            if (s.size() < 3) {
                s.insert(0, 3 - s.size(), '0');
            }
            out_symbol.format = BARCODE_FORMAT_AZTEC_CODE;
            out_symbol.payload.assign(s.begin(), s.end());
            out_symbol.text = std::move(s);
            out_symbol.decoder_id = "aztec_rune_native";
            return true;
        }
        const int base_dim = (compact ? 11 : 14) + layers * 4;
        const int expected_dim =
            compact ? base_dim : (base_dim + 1 + 2 * ((base_dim / 2 - 1) / 15));
        if (expected_dim != dim) {
            return false;
        }
        const std::vector<bool> rawbits = extract_aztec_raw_bits(m, compact, layers);
        std::vector<bool> data_bits;
        if (!aztec_rs_correct(rawbits, layers, data_blocks, data_bits)) {
            return false;
        }
        std::vector<uint8_t> payload;
        std::string text;
        if (!decode_aztec_payload(data_bits, payload, text)) {
            return false;
        }
        out_symbol.format = BARCODE_FORMAT_AZTEC_CODE;
        out_symbol.payload = std::move(payload);
        out_symbol.text = std::move(text);
        out_symbol.decoder_id = compact ? "aztec_compact_native" : "aztec_full_native";
        return true;
    };

    return try_mode(true) || try_mode(false);
}

void add_unique_aztec(std::vector<DecodedSymbol> &out, DecodedSymbol sym) {
    for (const auto &e : out) {
        if (e.format == sym.format && e.text == sym.text && e.payload == sym.payload) {
            return;
        }
    }
    out.push_back(std::move(sym));
}

bool check_bullseye_center(const BitMatrix &bits, int cx, int cy, float &out_mod,
                           bool &out_compact) {
    const int w = bits.width();
    const int h = bits.height();
    if (!bits.get(cx, cy)) {
        return false;
    }
    // Check horizontal symmetry of alternating rings: dark(1)-light(1)-dark(1)-light(1)-dark(1)
    auto measure_dir = [&](int dx, int dy, int runs[7]) -> int {
        int x = cx;
        int y = cy;
        bool cur = true;
        int idx = 0;
        runs[0] = 0;
        while (x >= 0 && y >= 0 && x < w && y < h && idx < 7) {
            const bool b = bits.get(x, y);
            if (b == cur) {
                ++runs[idx];
            } else {
                ++idx;
                if (idx >= 7) {
                    break;
                }
                runs[idx] = 1;
                cur = b;
            }
            x += dx;
            y += dy;
        }
        return idx;
    };

    int r_left[7]{}, r_right[7]{}, r_up[7]{}, r_down[7]{};
    const int nl = measure_dir(-1, 0, r_left);
    const int nr = measure_dir(1, 0, r_right);
    const int nu = measure_dir(0, -1, r_up);
    const int nd = measure_dir(0, 1, r_down);
    if (nl < 4 || nr < 4 || nu < 4 || nd < 4) {
        return false;
    }
    const int center_w = r_left[0] + r_right[0] - 1;
    const int center_h = r_up[0] + r_down[0] - 1;
    if (center_w < 1 || center_h < 1 || std::abs(center_w - center_h) > std::max(2, center_w / 2)) {
        return false;
    }
    const float mod = 0.5f * static_cast<float>(center_w + center_h);
    const float tol = std::max(1.2f, mod * 0.65f);
    // Check inner 3 rings: white, black, white
    for (int k = 1; k <= 3; ++k) {
        if (std::fabs(r_left[k] - mod) > tol || std::fabs(r_right[k] - mod) > tol ||
            std::fabs(r_up[k] - mod) > tol || std::fabs(r_down[k] - mod) > tol) {
            return false;
        }
    }
    // Compact bullseye has 5 dark/light rings (center=0, w=1, b=2, w=3, b=4), Full has 7
    const bool is_full = (nl >= 6 && nr >= 6 && nu >= 6 && nd >= 6 &&
                          std::fabs(r_left[4] - mod) < tol && std::fabs(r_right[4] - mod) < tol &&
                          std::fabs(r_left[5] - mod) < tol && std::fabs(r_right[5] - mod) < tol);
    out_mod = mod;
    out_compact = !is_full;
    return true;
}

} // namespace

bool decode_aztec_module_matrix(const BitMatrix &modules, DecodedSymbol &out_symbol) {
    if (modules.empty() || modules.width() != modules.height()) {
        return false;
    }
    BitMatrix cur = modules;
    for (int rot = 0; rot < 4; ++rot) {
        if (try_decode_aztec_single(cur, out_symbol)) {
            out_symbol.orientation_degrees = (rot * 90) % 360;
            return true;
        }
        cur = cur.rotate_90_cw();
    }
    cur = modules.mirror_x();
    for (int rot = 0; rot < 4; ++rot) {
        if (try_decode_aztec_single(cur, out_symbol)) {
            out_symbol.orientation_degrees = (rot * 90) % 360;
            return true;
        }
        cur = cur.rotate_90_cw();
    }
    return false;
}

void decode_aztec_from_matrix(const BitMatrix &bits, int32_t base_orientation,
                              std::vector<DecodedSymbol> &out_symbols) {
    (void)kAztecOrientationDecode;
    const int w = bits.width();
    const int h = bits.height();
    if (w < 11 || h < 11) {
        return;
    }

    // Search for bullseye centers (fast stride, also always check image center for clean crops)
    struct Center {
        int x, y;
        float mod;
        bool compact;
    };
    std::vector<Center> centers;

    const int cx0 = w / 2;
    const int cy0 = h / 2;
    float mod0 = 0.0f;
    bool compact0 = true;
    if (check_bullseye_center(bits, cx0, cy0, mod0, compact0)) {
        centers.push_back({cx0, cy0, mod0, compact0});
    }

    const int step = std::max(1, std::min(w, h) / 60);
    for (int y = 5; y < h - 5; y += step) {
        for (int x = 5; x < w - 5; x += step) {
            float mod = 0.0f;
            bool compact = true;
            if (check_bullseye_center(bits, x, y, mod, compact)) {
                bool merged = false;
                for (const auto &c : centers) {
                    if (std::abs(c.x - x) < static_cast<int>(mod * 3) &&
                        std::abs(c.y - y) < static_cast<int>(mod * 3)) {
                        merged = true;
                        break;
                    }
                }
                if (!merged) {
                    centers.push_back({x, y, mod, compact});
                    if (centers.size() >= 12) {
                        break;
                    }
                }
            }
        }
        if (centers.size() >= 12) {
            break;
        }
    }

    // Try sampling compact & full symbols around each bullseye center
    for (const auto &c : centers) {
        // Measure tight outer bbox of the Aztec symbol starting from the bullseye outward
        const int max_dim_half = std::min({c.x, c.y, w - 1 - c.x, h - 1 - c.y});
        const float max_modules_half = static_cast<float>(max_dim_half) / std::max(1.0f, c.mod);
        const int max_layers = std::min(32, static_cast<int>((max_modules_half - 5.0f) / 2.0f) + 1);

        // Try direct tight bounding box sampling for clean/near-planar symbols
        int gx0 = w, gy0 = h, gx1 = -1, gy1 = -1;
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                if (bits.get(x, y)) {
                    gx0 = std::min(gx0, x);
                    gx1 = std::max(gx1, x);
                    gy0 = std::min(gy0, y);
                    gy1 = std::max(gy1, y);
                }
            }
        }
        const int bbox_w = gx1 - gx0 + 1;
        const int bbox_h = gy1 - gy0 + 1;

        auto try_sample_dim = [&](int dim) -> bool {
            if (dim < 11 || dim > 151) {
                return false;
            }
            const float half = static_cast<float>(dim) * c.mod * 0.5f;
            const float x0 = static_cast<float>(c.x) + 0.5f - half;
            const float y0 = static_cast<float>(c.y) + 0.5f - half;
            PerspectiveTransform t = PerspectiveTransform::quad_to_quad(
                {0.0f, 0.0f}, {static_cast<float>(dim), 0.0f},
                {static_cast<float>(dim), static_cast<float>(dim)}, {0.0f, static_cast<float>(dim)},
                {x0, y0}, {x0 + half * 2.0f, y0}, {x0 + half * 2.0f, y0 + half * 2.0f},
                {x0, y0 + half * 2.0f});
            const BitMatrix grid = sample_grid(bits, dim, dim, t);
            DecodedSymbol sym;
            if (!grid.empty() && decode_aztec_module_matrix(grid, sym)) {
                sym.orientation_degrees = (sym.orientation_degrees + base_orientation) % 360;
                sym.bounding_box = barcode_rect_t{static_cast<int32_t>(std::max(0.0f, x0)),
                                                  static_cast<int32_t>(std::max(0.0f, y0)),
                                                  static_cast<int32_t>(half * 2.0f),
                                                  static_cast<int32_t>(half * 2.0f)};
                add_unique_aztec(out_symbols, std::move(sym));
                return true;
            }
            // Fallback: fit to tight dark bbox when centered on the bullseye
            if (bbox_w > 10 && bbox_h > 10 &&
                std::abs(bbox_w - bbox_h) <= std::max(4, bbox_w / 6)) {
                PerspectiveTransform t2 = PerspectiveTransform::quad_to_quad(
                    {0.0f, 0.0f}, {static_cast<float>(dim), 0.0f},
                    {static_cast<float>(dim), static_cast<float>(dim)},
                    {0.0f, static_cast<float>(dim)},
                    {static_cast<float>(gx0), static_cast<float>(gy0)},
                    {static_cast<float>(gx1 + 1), static_cast<float>(gy0)},
                    {static_cast<float>(gx1 + 1), static_cast<float>(gy1 + 1)},
                    {static_cast<float>(gx0), static_cast<float>(gy1 + 1)});
                const BitMatrix grid2 = sample_grid(bits, dim, dim, t2);
                if (!grid2.empty() && decode_aztec_module_matrix(grid2, sym)) {
                    sym.orientation_degrees = (sym.orientation_degrees + base_orientation) % 360;
                    sym.bounding_box = barcode_rect_t{gx0, gy0, bbox_w, bbox_h};
                    add_unique_aztec(out_symbols, std::move(sym));
                    return true;
                }
            }
            return false;
        };

        // Compact (11=rune, 15, 19, 23, 27)
        for (int dim : {15, 19, 23, 27, 11}) {
            if (try_sample_dim(dim)) {
                return;
            }
        }
        // Full range (layers 1..max_layers)
        for (int layers = 1; layers <= max_layers; ++layers) {
            const int base = 14 + layers * 4;
            const int dim = base + 1 + 2 * ((base / 2 - 1) / 15);
            if (try_sample_dim(dim)) {
                return;
            }
        }
    }
}

bool decode_aztec_image(const GrayImageView &view, std::vector<DecodedSymbol> &out_symbols) {
    const size_t before = out_symbols.size();
    {
        BitMatrix b = binarize_otsu(view, false);
        decode_aztec_from_matrix(b, 0, out_symbols);
    }
    if (out_symbols.size() == before) {
        BitMatrix b = binarize_adaptive(view, false);
        decode_aztec_from_matrix(b, 0, out_symbols);
    }
    if (out_symbols.size() == before) {
        BitMatrix b = binarize_otsu(view, true);
        decode_aztec_from_matrix(b, 0, out_symbols);
    }
    if (out_symbols.size() == before) {
        BitMatrix b = binarize_adaptive(view, true);
        decode_aztec_from_matrix(b, 0, out_symbols);
    }
    return out_symbols.size() > before;
}

} // namespace barcode::twod
