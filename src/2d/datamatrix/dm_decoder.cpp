#include "dm_decoder.hpp"

#include "../common/adaptive_threshold.hpp"
#include "../common/gf_rs.hpp"
#include "../common/perspective_transform.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <queue>
#include <string>
#include <vector>

namespace barcode::twod {
namespace {

struct DmVersion {
    uint16_t sym_h;
    uint16_t sym_w;
    uint16_t reg_h;
    uint16_t reg_w;
    uint8_t ec_cw;
    uint8_t b1_count;
    uint16_t b1_data;
    uint8_t b2_count;
    uint16_t b2_data;
};

// ISO/IEC 16022:2006 Table 7 + ISO/IEC 21471:2020 (DMRE)
constexpr DmVersion kDmVersions[] = {
    {10, 10, 8, 8, 5, 1, 3, 0, 0},
    {12, 12, 10, 10, 7, 1, 5, 0, 0},
    {14, 14, 12, 12, 10, 1, 8, 0, 0},
    {16, 16, 14, 14, 12, 1, 12, 0, 0},
    {18, 18, 16, 16, 14, 1, 18, 0, 0},
    {20, 20, 18, 18, 18, 1, 22, 0, 0},
    {22, 22, 20, 20, 20, 1, 30, 0, 0},
    {24, 24, 22, 22, 24, 1, 36, 0, 0},
    {26, 26, 24, 24, 28, 1, 44, 0, 0},
    {32, 32, 14, 14, 36, 1, 62, 0, 0},
    {36, 36, 16, 16, 42, 1, 86, 0, 0},
    {40, 40, 18, 18, 48, 1, 114, 0, 0},
    {44, 44, 20, 20, 56, 1, 144, 0, 0},
    {48, 48, 22, 22, 68, 1, 174, 0, 0},
    {52, 52, 24, 24, 42, 2, 102, 0, 0},
    {64, 64, 14, 14, 56, 2, 140, 0, 0},
    {72, 72, 16, 16, 36, 4, 92, 0, 0},
    {80, 80, 18, 18, 48, 4, 114, 0, 0},
    {88, 88, 20, 20, 56, 4, 144, 0, 0},
    {96, 96, 22, 22, 68, 4, 174, 0, 0},
    {104, 104, 24, 24, 56, 6, 136, 0, 0},
    {120, 120, 18, 18, 68, 6, 175, 0, 0},
    {132, 132, 20, 20, 62, 8, 163, 0, 0},
    {144, 144, 22, 22, 62, 8, 156, 2, 155},
    // Rectangular
    {8, 18, 6, 16, 7, 1, 5, 0, 0},
    {8, 32, 6, 14, 11, 1, 10, 0, 0},
    {12, 26, 10, 24, 14, 1, 16, 0, 0},
    {12, 36, 10, 16, 18, 1, 22, 0, 0},
    {16, 36, 14, 16, 24, 1, 32, 0, 0},
    {16, 48, 14, 22, 28, 1, 49, 0, 0},
    // DMRE
    {8, 48, 6, 22, 15, 1, 18, 0, 0},
    {8, 64, 6, 14, 18, 1, 24, 0, 0},
    {8, 80, 6, 18, 22, 1, 32, 0, 0},
    {8, 96, 6, 22, 28, 1, 38, 0, 0},
    {8, 120, 6, 18, 32, 1, 49, 0, 0},
    {8, 144, 6, 22, 36, 1, 63, 0, 0},
    {12, 64, 10, 14, 27, 1, 43, 0, 0},
    {12, 88, 10, 20, 36, 1, 64, 0, 0},
    {16, 64, 14, 14, 36, 1, 62, 0, 0},
    {20, 36, 18, 16, 28, 1, 44, 0, 0},
    {20, 44, 18, 20, 34, 1, 56, 0, 0},
    {20, 64, 18, 14, 42, 1, 84, 0, 0},
    {22, 48, 20, 22, 38, 1, 72, 0, 0},
    {24, 48, 22, 22, 41, 1, 80, 0, 0},
    {24, 64, 22, 14, 46, 1, 108, 0, 0},
    {26, 40, 24, 18, 38, 1, 70, 0, 0},
    {26, 48, 24, 22, 42, 1, 90, 0, 0},
    {26, 64, 24, 14, 50, 1, 118, 0, 0},
};

const DmVersion *find_dm_version(int h, int w) {
    for (const auto &v : kDmVersions) {
        if (v.sym_h == h && v.sym_w == w) {
            return &v;
        }
    }
    return nullptr;
}

BitMatrix strip_dm_alignment_borders(const BitMatrix &m, const DmVersion &v) {
    const int data_h = v.sym_h - (v.sym_h / (v.reg_h + 2)) * 2;
    const int data_w = v.sym_w - (v.sym_w / (v.reg_w + 2)) * 2;
    BitMatrix out(data_w, data_h);
    const int num_v_reg = v.sym_h / (v.reg_h + 2);
    const int num_h_reg = v.sym_w / (v.reg_w + 2);
    for (int vr = 0; vr < num_v_reg; ++vr) {
        const int src_y0 = vr * (v.reg_h + 2) + 1;
        const int dst_y0 = vr * v.reg_h;
        for (int hr = 0; hr < num_h_reg; ++hr) {
            const int src_x0 = hr * (v.reg_w + 2) + 1;
            const int dst_x0 = hr * v.reg_w;
            for (int y = 0; y < v.reg_h; ++y) {
                for (int x = 0; x < v.reg_w; ++x) {
                    if (m.get(src_x0 + x, src_y0 + y)) {
                        out.set(dst_x0 + x, dst_y0 + y, true);
                    }
                }
            }
        }
    }
    return out;
}

std::vector<uint8_t> read_dm_codewords(const BitMatrix &data_m, const DmVersion &v) {
    const int num_rows = data_m.height();
    const int num_cols = data_m.width();
    const int total_cw = v.b1_count * (v.b1_data + v.ec_cw) + v.b2_count * (v.b2_data + v.ec_cw);
    std::vector<uint8_t> result;
    result.reserve(static_cast<size_t>(total_cw));
    BitMatrix visited(num_cols, num_rows);

    auto read_mod = [&](int row, int col) -> uint8_t {
        if (row < 0) {
            row += num_rows;
            col += 4 - ((num_rows + 4) % 8);
        }
        if (col < 0) {
            col += num_cols;
            row += 4 - ((num_cols + 4) % 8);
        }
        row = ((row % num_rows) + num_rows) % num_rows;
        col = ((col % num_cols) + num_cols) % num_cols;
        visited.set(col, row, true);
        return data_m.get(col, row) ? 1u : 0u;
    };

    auto read_utah = [&](int r, int c) -> uint8_t {
        uint8_t b = 0;
        b = static_cast<uint8_t>((b << 1) | read_mod(r - 2, c - 2));
        b = static_cast<uint8_t>((b << 1) | read_mod(r - 2, c - 1));
        b = static_cast<uint8_t>((b << 1) | read_mod(r - 1, c - 2));
        b = static_cast<uint8_t>((b << 1) | read_mod(r - 1, c - 1));
        b = static_cast<uint8_t>((b << 1) | read_mod(r - 1, c));
        b = static_cast<uint8_t>((b << 1) | read_mod(r, c - 2));
        b = static_cast<uint8_t>((b << 1) | read_mod(r, c - 1));
        b = static_cast<uint8_t>((b << 1) | read_mod(r, c));
        return b;
    };

    auto read_corner1 = [&]() -> uint8_t {
        uint8_t b = 0;
        b = static_cast<uint8_t>((b << 1) | read_mod(num_rows - 1, 0));
        b = static_cast<uint8_t>((b << 1) | read_mod(num_rows - 1, 1));
        b = static_cast<uint8_t>((b << 1) | read_mod(num_rows - 1, 2));
        b = static_cast<uint8_t>((b << 1) | read_mod(0, num_cols - 2));
        b = static_cast<uint8_t>((b << 1) | read_mod(0, num_cols - 1));
        b = static_cast<uint8_t>((b << 1) | read_mod(1, num_cols - 1));
        b = static_cast<uint8_t>((b << 1) | read_mod(2, num_cols - 1));
        b = static_cast<uint8_t>((b << 1) | read_mod(3, num_cols - 1));
        return b;
    };

    auto read_corner2 = [&]() -> uint8_t {
        uint8_t b = 0;
        b = static_cast<uint8_t>((b << 1) | read_mod(num_rows - 3, 0));
        b = static_cast<uint8_t>((b << 1) | read_mod(num_rows - 2, 0));
        b = static_cast<uint8_t>((b << 1) | read_mod(num_rows - 1, 0));
        b = static_cast<uint8_t>((b << 1) | read_mod(0, num_cols - 4));
        b = static_cast<uint8_t>((b << 1) | read_mod(0, num_cols - 3));
        b = static_cast<uint8_t>((b << 1) | read_mod(0, num_cols - 2));
        b = static_cast<uint8_t>((b << 1) | read_mod(0, num_cols - 1));
        b = static_cast<uint8_t>((b << 1) | read_mod(1, num_cols - 1));
        return b;
    };

    auto read_corner3 = [&]() -> uint8_t {
        uint8_t b = 0;
        b = static_cast<uint8_t>((b << 1) | read_mod(num_rows - 1, 0));
        b = static_cast<uint8_t>((b << 1) | read_mod(num_rows - 1, num_cols - 1));
        b = static_cast<uint8_t>((b << 1) | read_mod(0, num_cols - 3));
        b = static_cast<uint8_t>((b << 1) | read_mod(0, num_cols - 2));
        b = static_cast<uint8_t>((b << 1) | read_mod(0, num_cols - 1));
        b = static_cast<uint8_t>((b << 1) | read_mod(1, num_cols - 3));
        b = static_cast<uint8_t>((b << 1) | read_mod(1, num_cols - 2));
        b = static_cast<uint8_t>((b << 1) | read_mod(1, num_cols - 1));
        return b;
    };

    auto read_corner4 = [&]() -> uint8_t {
        uint8_t b = 0;
        b = static_cast<uint8_t>((b << 1) | read_mod(num_rows - 3, 0));
        b = static_cast<uint8_t>((b << 1) | read_mod(num_rows - 2, 0));
        b = static_cast<uint8_t>((b << 1) | read_mod(num_rows - 1, 0));
        b = static_cast<uint8_t>((b << 1) | read_mod(0, num_cols - 2));
        b = static_cast<uint8_t>((b << 1) | read_mod(0, num_cols - 1));
        b = static_cast<uint8_t>((b << 1) | read_mod(1, num_cols - 1));
        b = static_cast<uint8_t>((b << 1) | read_mod(2, num_cols - 1));
        b = static_cast<uint8_t>((b << 1) | read_mod(3, num_cols - 1));
        return b;
    };

    int row = 4;
    int col = 0;
    bool c1 = false, c2 = false, c3 = false, c4 = false;

    do {
        if (row == num_rows && col == 0 && !c1) {
            result.push_back(read_corner1());
            c1 = true;
        } else if (row == num_rows - 2 && col == 0 && (num_cols & 3) != 0 && !c2) {
            result.push_back(read_corner2());
            c2 = true;
        } else if (row == num_rows + 4 && col == 2 && (num_cols & 7) == 0 && !c3) {
            result.push_back(read_corner3());
            c3 = true;
        } else if (row == num_rows - 2 && col == 0 && (num_cols & 7) == 4 && !c4) {
            result.push_back(read_corner4());
            c4 = true;
        }

        do {
            if (row < num_rows && col >= 0 && !visited.get(col, row)) {
                result.push_back(read_utah(row, col));
            }
            row -= 2;
            col += 2;
        } while (row >= 0 && col < num_cols);
        ++row;
        col += 3;

        do {
            if (row >= 0 && col < num_cols && !visited.get(col, row)) {
                result.push_back(read_utah(row, col));
            }
            row += 2;
            col -= 2;
        } while (row < num_rows && col >= 0);
        row += 3;
        ++col;
    } while (row < num_rows || col < num_cols);

    return result;
}

bool dm_deinterleave_and_rs(const std::vector<uint8_t> &raw, const DmVersion &v,
                            std::vector<uint8_t> &out_data) {
    const int num_blocks = v.b1_count + v.b2_count;
    const int expected = v.b1_count * (v.b1_data + v.ec_cw) + v.b2_count * (v.b2_data + v.ec_cw);
    if (static_cast<int>(raw.size()) < expected || num_blocks <= 0) {
        return false;
    }
    std::vector<int> data_lens(static_cast<size_t>(num_blocks));
    std::vector<std::vector<int>> blocks(static_cast<size_t>(num_blocks));
    for (int i = 0; i < v.b1_count; ++i) {
        data_lens[static_cast<size_t>(i)] = v.b1_data;
        blocks[static_cast<size_t>(i)].resize(static_cast<size_t>(v.b1_data + v.ec_cw), 0);
    }
    for (int i = 0; i < v.b2_count; ++i) {
        const size_t idx = static_cast<size_t>(v.b1_count + i);
        data_lens[idx] = v.b2_data;
        blocks[idx].resize(static_cast<size_t>(v.b2_data + v.ec_cw), 0);
    }

    const int max_data = std::max(static_cast<int>(v.b1_data), static_cast<int>(v.b2_data));
    int pos = 0;
    for (int j = 0; j < max_data; ++j) {
        for (int b = 0; b < num_blocks; ++b) {
            if (j < data_lens[static_cast<size_t>(b)]) {
                blocks[static_cast<size_t>(b)][static_cast<size_t>(j)] =
                    raw[static_cast<size_t>(pos++)];
            }
        }
    }
    for (int j = 0; j < v.ec_cw; ++j) {
        for (int b = 0; b < num_blocks; ++b) {
            const int dl = data_lens[static_cast<size_t>(b)];
            blocks[static_cast<size_t>(b)][static_cast<size_t>(dl + j)] =
                raw[static_cast<size_t>(pos++)];
        }
    }

    const auto &gf = GfField::datamatrix_256();
    out_data.clear();
    for (int b = 0; b < num_blocks; ++b) {
        if (!rs_decode_gf2m(gf, blocks[static_cast<size_t>(b)], v.ec_cw)) {
            return false;
        }
    }
    // Re-interleave corrected data codewords across blocks (ISO/IEC 16022 5.6 / 5.7)
    for (int j = 0; j < max_data; ++j) {
        for (int b = 0; b < num_blocks; ++b) {
            if (j < data_lens[static_cast<size_t>(b)]) {
                out_data.push_back(
                    static_cast<uint8_t>(blocks[static_cast<size_t>(b)][static_cast<size_t>(j)]));
            }
        }
    }
    return true;
}

// Data Matrix C40 / Text / X12 tables (ISO/IEC 16022 Tables C.1 / C.2 / C.3)
constexpr char kC40Basic[40] = {0,   0,   0,   ' ', '0', '1', '2', '3', '4', '5',
                                '6', '7', '8', '9', 'A', 'B', 'C', 'D', 'E', 'F',
                                'G', 'H', 'I', 'J', 'K', 'L', 'M', 'N', 'O', 'P',
                                'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X', 'Y', 'Z'};

constexpr char kC40Shift2[27] = {'!', '"', '#', '$', '%', '&',  '\'', '(', ')',
                                 '*', '+', ',', '-', '.', '/',  ':',  ';', '<',
                                 '=', '>', '?', '@', '[', '\\', ']',  '^', '_'};

constexpr char kTextBasic[40] = {0,   0,   0,   ' ', '0', '1', '2', '3', '4', '5',
                                 '6', '7', '8', '9', 'a', 'b', 'c', 'd', 'e', 'f',
                                 'g', 'h', 'i', 'j', 'k', 'l', 'm', 'n', 'o', 'p',
                                 'q', 'r', 's', 't', 'u', 'v', 'w', 'x', 'y', 'z'};

constexpr char kTextShift3[32] = {'`', 'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J',
                                  'K', 'L', 'M', 'N', 'O', 'P', 'Q', 'R', 'S', 'T', 'U',
                                  'V', 'W', 'X', 'Y', 'Z', '{', '|', '}', '~', 127};

constexpr char kC40Shift3[32] = {'`', 'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j',
                                 'k', 'l', 'm', 'n', 'o', 'p', 'q', 'r', 's', 't', 'u',
                                 'v', 'w', 'x', 'y', 'z', '{', '|', '}', '~', 127};

uint8_t unmask_base256(int val, int pos_1based) {
    const int pseudo = ((149 * pos_1based) % 255) + 1;
    int temp = val - pseudo;
    return static_cast<uint8_t>(temp >= 0 ? temp : temp + 256);
}

bool decode_dm_bytes(const std::vector<uint8_t> &cw, std::vector<uint8_t> &out_payload,
                     std::string &out_text) {
    enum class Mode { ASCII, C40, TEXT, X12, EDIFACT, BASE256 };
    Mode mode = Mode::ASCII;
    size_t idx = 0;
    const size_t n = cw.size();
    bool upper_shift = false;
    out_payload.clear();
    out_text.clear();

    auto emit = [&](uint8_t b) {
        if (upper_shift) {
            out_payload.push_back(static_cast<uint8_t>(b + 128));
            upper_shift = false;
        } else {
            out_payload.push_back(b);
        }
    };

    auto decode_c40_or_text = [&](bool is_text) -> bool {
        int shift = 0;
        while (idx < n) {
            const uint8_t b1 = cw[idx++];
            if (b1 == 254) {
                mode = Mode::ASCII;
                return true;
            }
            if (idx >= n) {
                return false;
            }
            const uint8_t b2 = cw[idx++];
            const int v = (static_cast<int>(b1) << 8) + b2 - 1;
            const int c[3] = {v / 1600, (v / 40) % 40, v % 40};
            for (int k = 0; k < 3; ++k) {
                const int val = c[k];
                if (shift == 0) {
                    if (val < 3) {
                        shift = val + 1;
                    } else if (val < 40) {
                        emit(static_cast<uint8_t>(is_text ? kTextBasic[val] : kC40Basic[val]));
                    } else {
                        return false;
                    }
                } else if (shift == 1) {
                    emit(static_cast<uint8_t>(val));
                    shift = 0;
                } else if (shift == 2) {
                    if (val < 27) {
                        emit(static_cast<uint8_t>(kC40Shift2[val]));
                    } else if (val == 27) {
                        emit(0x1D); // FNC1
                    } else if (val == 30) {
                        upper_shift = true;
                    } else {
                        return false;
                    }
                    shift = 0;
                } else if (shift == 3) {
                    if (val < 32) {
                        emit(static_cast<uint8_t>(is_text ? kTextShift3[val] : kC40Shift3[val]));
                    } else {
                        return false;
                    }
                    shift = 0;
                }
            }
            if (idx < n && cw[idx] == 254) {
                ++idx;
                mode = Mode::ASCII;
                return true;
            }
        }
        mode = Mode::ASCII;
        return true;
    };

    while (idx < n) {
        if (mode == Mode::ASCII) {
            const uint8_t entry = cw[idx++];
            if (entry == 129) {
                break; // End of message
            } else if (entry >= 1 && entry <= 128) {
                emit(static_cast<uint8_t>(entry - 1));
            } else if (entry >= 130 && entry <= 229) {
                const int d = entry - 130;
                emit(static_cast<uint8_t>('0' + (d / 10)));
                emit(static_cast<uint8_t>('0' + (d % 10)));
            } else if (entry == 230) {
                mode = Mode::C40;
            } else if (entry == 231) {
                mode = Mode::BASE256;
            } else if (entry == 232) {
                // FNC1 (GS1 separator)
                if (!out_payload.empty()) {
                    emit(0x1D);
                }
            } else if (entry == 233) {
                // Structured Append: skip 2 bytes
                if (idx + 2 > n) {
                    return false;
                }
                idx += 2;
            } else if (entry == 234 || entry == 236 || entry == 237) {
                // Reader programming / macro headers
            } else if (entry == 235) {
                upper_shift = true;
            } else if (entry == 238) {
                mode = Mode::X12;
            } else if (entry == 239) {
                mode = Mode::TEXT;
            } else if (entry == 240) {
                mode = Mode::EDIFACT;
            } else if (entry == 241) {
                // ECI: skip 1 byte
                if (idx >= n) {
                    return false;
                }
                ++idx;
            } else if (entry == 0 || entry >= 242) {
                return false;
            }
        } else if (mode == Mode::C40) {
            if (!decode_c40_or_text(false)) {
                return false;
            }
        } else if (mode == Mode::TEXT) {
            if (!decode_c40_or_text(true)) {
                return false;
            }
        } else if (mode == Mode::X12) {
            while (idx < n) {
                const uint8_t b1 = cw[idx++];
                if (b1 == 254) {
                    mode = Mode::ASCII;
                    break;
                }
                if (idx >= n) {
                    return false;
                }
                const uint8_t b2 = cw[idx++];
                const int v = (static_cast<int>(b1) << 8) + b2 - 1;
                const int c[3] = {v / 1600, (v / 40) % 40, v % 40};
                for (int val : c) {
                    if (val == 0) {
                        emit(13);
                    } else if (val == 1) {
                        emit('*');
                    } else if (val == 2) {
                        emit('>');
                    } else if (val == 3) {
                        emit(' ');
                    } else if (val >= 4 && val <= 13) {
                        emit(static_cast<uint8_t>('0' + (val - 4)));
                    } else if (val >= 14 && val <= 39) {
                        emit(static_cast<uint8_t>('A' + (val - 14)));
                    } else {
                        return false;
                    }
                }
                if (idx < n && cw[idx] == 254) {
                    ++idx;
                    mode = Mode::ASCII;
                    break;
                }
            }
        } else if (mode == Mode::EDIFACT) {
            bool done = false;
            while (idx < n && !done) {
                uint32_t acc = 0;
                int cnt = 0;
                for (int k = 0; k < 4 && idx < n; ++k) {
                    acc = (acc << 6) | (cw[idx++] & 0x3Fu);
                    ++cnt;
                }
                // Wait: EDIFACT packs 4 6-bit chars in 3 bytes
                // Re-read properly from idx - cnt:
                idx -= static_cast<size_t>(cnt);
                if (idx + 3 > n) {
                    return false;
                }
                const uint32_t w = (static_cast<uint32_t>(cw[idx]) << 16) |
                                   (static_cast<uint32_t>(cw[idx + 1]) << 8) |
                                   static_cast<uint32_t>(cw[idx + 2]);
                idx += 3;
                for (int s = 18; s >= 0; s -= 6) {
                    const uint8_t ch = static_cast<uint8_t>((w >> s) & 0x3Fu);
                    if (ch == 0x1F) {
                        mode = Mode::ASCII;
                        done = true;
                        break;
                    }
                    emit(static_cast<uint8_t>((ch & 0x20u) == 0 ? (ch | 0x40u) : ch));
                }
            }
        } else if (mode == Mode::BASE256) {
            if (idx >= n) {
                return false;
            }
            const uint8_t d1 = unmask_base256(cw[idx], static_cast<int>(idx) + 1);
            ++idx;
            size_t len = 0;
            if (d1 == 0) {
                len = n - idx;
            } else if (d1 < 250) {
                len = d1;
            } else {
                if (idx >= n) {
                    return false;
                }
                const uint8_t d2 = unmask_base256(cw[idx], static_cast<int>(idx) + 1);
                ++idx;
                len = static_cast<size_t>(250 * (d1 - 249) + d2);
            }
            if (idx + len > n) {
                return false;
            }
            for (size_t i = 0; i < len; ++i) {
                out_payload.push_back(unmask_base256(cw[idx], static_cast<int>(idx) + 1));
                ++idx;
            }
            mode = Mode::ASCII;
        }
    }

    if (out_payload.empty()) {
        return false;
    }
    out_text.assign(reinterpret_cast<const char *>(out_payload.data()), out_payload.size());
    return true;
}

bool try_decode_dm_single(const BitMatrix &modules, DecodedSymbol &out_symbol) {
    const DmVersion *v = find_dm_version(modules.height(), modules.width());
    if (!v) {
        return false;
    }
    // Check solid L-finder (left col + bottom row) & alternating timing borders (top row + right
    // col)
    int solid_ok = 0;
    int solid_tot = v->sym_h + v->sym_w;
    for (int y = 0; y < v->sym_h; ++y) {
        if (modules.get(0, y)) {
            ++solid_ok;
        }
    }
    for (int x = 0; x < v->sym_w; ++x) {
        if (modules.get(x, v->sym_h - 1)) {
            ++solid_ok;
        }
    }
    if (solid_ok * 100 < solid_tot * 75) {
        return false;
    }
    const BitMatrix data_m = strip_dm_alignment_borders(modules, *v);
    const std::vector<uint8_t> raw = read_dm_codewords(data_m, *v);
    std::vector<uint8_t> data_cw;
    if (!dm_deinterleave_and_rs(raw, *v, data_cw)) {
        return false;
    }
    std::vector<uint8_t> payload;
    std::string text;
    if (!decode_dm_bytes(data_cw, payload, text)) {
        return false;
    }
    out_symbol.format = BARCODE_FORMAT_DATA_MATRIX;
    out_symbol.payload = std::move(payload);
    out_symbol.text = std::move(text);
    out_symbol.decoder_id = "datamatrix_ecc200_native";
    return true;
}

int count_transitions_line(const BitMatrix &bits, Point2f a, Point2f b) {
    const float dx = b.x - a.x;
    const float dy = b.y - a.y;
    const int steps =
        std::max(1, static_cast<int>(std::ceil(std::max(std::fabs(dx), std::fabs(dy)))));
    bool last = bits.get(static_cast<int>(std::floor(a.x)), static_cast<int>(std::floor(a.y)));
    int trans = 0;
    for (int i = 1; i <= steps; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(steps);
        const int ix = static_cast<int>(std::floor(a.x + dx * t));
        const int iy = static_cast<int>(std::floor(a.y + dy * t));
        const bool cur = bits.get(ix, iy);
        if (cur != last) {
            ++trans;
            last = cur;
        }
    }
    return trans;
}

void add_unique_dm(std::vector<DecodedSymbol> &out, DecodedSymbol sym) {
    for (const auto &e : out) {
        if (e.format == sym.format && e.text == sym.text && e.payload == sym.payload) {
            return;
        }
    }
    out.push_back(std::move(sym));
}

bool try_quad_dm(const BitMatrix &bits, Point2f tl, Point2f tr, Point2f br, Point2f bl,
                 int32_t base_orient, std::vector<DecodedSymbol> &out_symbols) {
    // Inset probe lines slightly inward so right/bottom edges don't graze the white quiet zone
    const Point2f center{(tl.x + tr.x + br.x + bl.x) * 0.25f, (tl.y + tr.y + br.y + bl.y) * 0.25f};
    auto nudge = [&](Point2f p, float frac) -> Point2f {
        const float dx = center.x - p.x;
        const float dy = center.y - p.y;
        const float len = std::sqrt(dx * dx + dy * dy);
        if (len < 1e-3f) {
            return p;
        }
        const float step = std::min(len * 0.1f, frac);
        return {p.x + (dx / len) * step, p.y + (dy / len) * step};
    };
    const int t_top = std::max(count_transitions_line(bits, nudge(tl, 1.0f), nudge(tr, 1.0f)),
                               count_transitions_line(bits, nudge(tl, 2.5f), nudge(tr, 2.5f)));
    const int t_right = std::max(count_transitions_line(bits, nudge(tr, 1.0f), nudge(br, 1.0f)),
                                 count_transitions_line(bits, nudge(tr, 2.5f), nudge(br, 2.5f)));
    const int t_bot = std::max(count_transitions_line(bits, nudge(br, 1.0f), nudge(bl, 1.0f)),
                               count_transitions_line(bits, nudge(br, 2.5f), nudge(bl, 2.5f)));
    const int t_left = std::max(count_transitions_line(bits, nudge(bl, 1.0f), nudge(tl, 1.0f)),
                                count_transitions_line(bits, nudge(bl, 2.5f), nudge(tl, 2.5f)));

    // Estimate width/height from transitions (timing edge has dim-1 transitions)
    const int est_w = std::max(t_top, t_bot) + 1;
    const int est_h = std::max(t_left, t_right) + 1;

    // Collect top candidate dimensions
    std::vector<std::pair<int, const DmVersion *>> cands;
    for (const auto &v : kDmVersions) {
        const int dw = std::abs(static_cast<int>(v.sym_w) - est_w);
        const int dh = std::abs(static_cast<int>(v.sym_h) - est_h);
        if (dw <= 4 && dh <= 4) {
            cands.push_back({dw + dh, &v});
        }
        const int dw2 = std::abs(static_cast<int>(v.sym_w) - est_h);
        const int dh2 = std::abs(static_cast<int>(v.sym_h) - est_w);
        if (v.sym_w != v.sym_h && dw2 <= 4 && dh2 <= 4) {
            cands.push_back({dw2 + dh2 + 1, &v});
        }
    }
    std::sort(cands.begin(), cands.end(),
              [](const auto &a, const auto &b) { return a.first < b.first; });
    if (cands.size() > 6) {
        cands.resize(6);
    }

    for (const auto &cand : cands) {
        const DmVersion *v = cand.second;
        const int gw = v->sym_w;
        const int gh = v->sym_h;
        for (int rot = 0; rot < 4; ++rot) {
            Point2f dst[4] = {tl, tr, br, bl};
            const Point2f d0 = dst[rot];
            const Point2f d1 = dst[(rot + 1) & 3];
            const Point2f d2 = dst[(rot + 2) & 3];
            const Point2f d3 = dst[(rot + 3) & 3];
            PerspectiveTransform t =
                PerspectiveTransform::quad_to_quad({0.0f, 0.0f}, {static_cast<float>(gw), 0.0f},
                                                   {static_cast<float>(gw), static_cast<float>(gh)},
                                                   {0.0f, static_cast<float>(gh)}, d0, d1, d2, d3);
            const BitMatrix grid = sample_grid(bits, gw, gh, t);
            if (grid.empty()) {
                continue;
            }
            DecodedSymbol sym;
            if (decode_datamatrix_module_matrix(grid, sym)) {
                sym.orientation_degrees = (sym.orientation_degrees + base_orient) % 360;
                const float minx = std::min({tl.x, tr.x, br.x, bl.x});
                const float miny = std::min({tl.y, tr.y, br.y, bl.y});
                const float maxx = std::max({tl.x, tr.x, br.x, bl.x});
                const float maxy = std::max({tl.y, tr.y, br.y, bl.y});
                sym.bounding_box = barcode_rect_t{static_cast<int32_t>(std::max(0.0f, minx)),
                                                  static_cast<int32_t>(std::max(0.0f, miny)),
                                                  static_cast<int32_t>(maxx - minx + 1.0f),
                                                  static_cast<int32_t>(maxy - miny + 1.0f)};
                add_unique_dm(out_symbols, std::move(sym));
                return true;
            }
        }
    }
    return false;
}

} // namespace

bool decode_datamatrix_module_matrix(const BitMatrix &modules, DecodedSymbol &out_symbol) {
    if (modules.empty()) {
        return false;
    }
    BitMatrix cur = modules;
    for (int rot = 0; rot < 4; ++rot) {
        if (try_decode_dm_single(cur, out_symbol)) {
            out_symbol.orientation_degrees = (rot * 90) % 360;
            return true;
        }
        cur = cur.rotate_90_cw();
    }
    cur = modules.mirror_x();
    for (int rot = 0; rot < 4; ++rot) {
        if (try_decode_dm_single(cur, out_symbol)) {
            out_symbol.orientation_degrees = (rot * 90) % 360;
            return true;
        }
        cur = cur.rotate_90_cw();
    }
    return false;
}

void decode_datamatrix_from_matrix(const BitMatrix &bits, int32_t base_orientation,
                                   std::vector<DecodedSymbol> &out_symbols) {
    const int w = bits.width();
    const int h = bits.height();
    if (w < 10 || h < 8) {
        return;
    }

    // Fast path: axis-aligned tight bounding boxes of dark connected components (L-finder connects
    // the entire left/bottom edges and often most of the symbol).
    BitMatrix visited(w, h);
    struct Comp {
        int minx, miny, maxx, maxy;
        int area;
        std::vector<Point2f> border_pts;
    };
    std::vector<Comp> comps;
    std::vector<std::pair<int, int>> stack;

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            if (!bits.get(x, y) || visited.get(x, y)) {
                continue;
            }
            Comp c{x, y, x, y, 0, {}};
            stack.clear();
            stack.push_back({x, y});
            visited.set(x, y, true);
            while (!stack.empty()) {
                auto [cx, cy] = stack.back();
                stack.pop_back();
                ++c.area;
                c.minx = std::min(c.minx, cx);
                c.maxx = std::max(c.maxx, cx);
                c.miny = std::min(c.miny, cy);
                c.maxy = std::max(c.maxy, cy);
                const bool on_edge =
                    (cx == 0 || cy == 0 || cx == w - 1 || cy == h - 1 || !bits.get(cx - 1, cy) ||
                     !bits.get(cx + 1, cy) || !bits.get(cx, cy - 1) || !bits.get(cx, cy + 1));
                if (on_edge && c.border_pts.size() < 4096) {
                    c.border_pts.push_back(
                        {static_cast<float>(cx) + 0.5f, static_cast<float>(cy) + 0.5f});
                }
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
            const int bw = c.maxx - c.minx + 1;
            const int bh = c.maxy - c.miny + 1;
            if (bw >= 8 && bh >= 8 && c.area >= 20) {
                comps.push_back(std::move(c));
            }
        }
    }

    // Sort largest components first
    std::sort(comps.begin(), comps.end(),
              [](const Comp &a, const Comp &b) { return a.area > b.area; });
    if (comps.size() > 16) {
        comps.resize(16);
    }

    for (const auto &c : comps) {
        // 1) Axis-aligned bbox (with +0.5/-0.5 edge framing)
        const Point2f tl{static_cast<float>(c.minx), static_cast<float>(c.miny)};
        const Point2f tr{static_cast<float>(c.maxx + 1), static_cast<float>(c.miny)};
        const Point2f br{static_cast<float>(c.maxx + 1), static_cast<float>(c.maxy + 1)};
        const Point2f bl{static_cast<float>(c.minx), static_cast<float>(c.maxy + 1)};
        if (try_quad_dm(bits, tl, tr, br, bl, base_orientation, out_symbols)) {
            continue;
        }
        // 2) Extreme corner points (handles rotated/perspective symbols!)
        if (c.border_pts.size() >= 4) {
            Point2f p_sum_min = c.border_pts[0], p_sum_max = c.border_pts[0];
            Point2f p_dif_min = c.border_pts[0], p_dif_max = c.border_pts[0];
            for (const auto &p : c.border_pts) {
                if (p.x + p.y < p_sum_min.x + p_sum_min.y) {
                    p_sum_min = p;
                }
                if (p.x + p.y > p_sum_max.x + p_sum_max.y) {
                    p_sum_max = p;
                }
                if (p.y - p.x < p_dif_min.y - p_dif_min.x) {
                    p_dif_min = p;
                }
                if (p.y - p.x > p_dif_max.y - p_dif_max.x) {
                    p_dif_max = p;
                }
            }
            try_quad_dm(bits, p_sum_min, p_dif_min, p_sum_max, p_dif_max, base_orientation,
                        out_symbols);
        }
    }

    // Also try global tight dark bounding box (covers clean single-symbol crops where the top/right
    // dashed border pixels are separate components from the L-finder!)
    if (out_symbols.empty()) {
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
        if (gx1 - gx0 >= 8 && gy1 - gy0 >= 8) {
            try_quad_dm(bits, {static_cast<float>(gx0), static_cast<float>(gy0)},
                        {static_cast<float>(gx1 + 1), static_cast<float>(gy0)},
                        {static_cast<float>(gx1 + 1), static_cast<float>(gy1 + 1)},
                        {static_cast<float>(gx0), static_cast<float>(gy1 + 1)}, base_orientation,
                        out_symbols);
        }
    }
}

bool decode_datamatrix_image(const GrayImageView &view, std::vector<DecodedSymbol> &out_symbols) {
    const size_t before = out_symbols.size();
    {
        BitMatrix b = binarize_otsu(view, false);
        decode_datamatrix_from_matrix(b, 0, out_symbols);
    }
    if (out_symbols.size() == before) {
        BitMatrix b = binarize_adaptive(view, false);
        decode_datamatrix_from_matrix(b, 0, out_symbols);
    }
    if (out_symbols.size() == before) {
        BitMatrix b = binarize_otsu(view, true);
        decode_datamatrix_from_matrix(b, 0, out_symbols);
    }
    if (out_symbols.size() == before) {
        BitMatrix b = binarize_adaptive(view, true);
        decode_datamatrix_from_matrix(b, 0, out_symbols);
    }
    return out_symbols.size() > before;
}

} // namespace barcode::twod
