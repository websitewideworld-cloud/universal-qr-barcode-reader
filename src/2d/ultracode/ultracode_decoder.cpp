#include "ultracode_decoder.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode::twod {
namespace {

constexpr int kMod = 283;
constexpr int kGen = 3;

// AIMD/TSC15032-43 v0.99c tile table (octal digits: 1=C, 3=M, 5=Y, 6=G).
constexpr uint16_t kUltTiles[285] = {
    013135, 013136, 013153, 013156, 013163, 013165, 013513, 013515, 013516, 013531, //   0-9
    013535, 013536, 013561, 013563, 013565, 013613, 013615, 013616, 013631, 013635, //  10-19
    013636, 013651, 013653, 013656, 015135, 015136, 015153, 015163, 015165, 015313, //  20-29
    015315, 015316, 015351, 015353, 015356, 015361, 015363, 015365, 015613, 015615, //  30-39
    015616, 015631, 015635, 015636, 015651, 015653, 015656, 016135, 016136, 016153, //  40-49
    016156, 016165, 016313, 016315, 016316, 016351, 016353, 016356, 016361, 016363, //  50-59
    016365, 016513, 016515, 016516, 016531, 016535, 016536, 016561, 016563, 016565, //  60-69
    031315, 031316, 031351, 031356, 031361, 031365, 031513, 031515, 031516, 031531, //  70-79
    031535, 031536, 031561, 031563, 031565, 031613, 031615, 031631, 031635, 031636, //  80-89
    031651, 031653, 031656, 035131, 035135, 035136, 035151, 035153, 035156, 035161, //  90-99
    035163, 035165, 035315, 035316, 035351, 035356, 035361, 035365, 035613, 035615, // 100-109
    035616, 035631, 035635, 035636, 035651, 035653, 035656, 036131, 036135, 036136, // 110-119
    036151, 036153, 036156, 036163, 036165, 036315, 036316, 036351, 036356, 036361, // 120-129
    036365, 036513, 036515, 036516, 036531, 036535, 036536, 036561, 036563, 036565, // 130-139
    051313, 051315, 051316, 051351, 051353, 051356, 051361, 051363, 051365, 051513, // 140-149
    051516, 051531, 051536, 051561, 051563, 051613, 051615, 051616, 051631, 051635, // 150-159
    051636, 051651, 051653, 051656, 053131, 053135, 053136, 053151, 053153, 053156, // 160-169
    053161, 053163, 053165, 053513, 053516, 053531, 053536, 053561, 053563, 053613, // 170-179
    053615, 053616, 053631, 053635, 053636, 053651, 053653, 053656, 056131, 056135, // 180-189
    056136, 056151, 056153, 056156, 056161, 056163, 056165, 056313, 056315, 056316, // 190-199
    056351, 056353, 056356, 056361, 056363, 056365, 056513, 056516, 056531, 056536, // 200-209
    056561, 056563, 061313, 061315, 061316, 061351, 061353, 061356, 061361, 061363, // 210-219
    061365, 061513, 061515, 061516, 061531, 061535, 061536, 061561, 061563, 061565, // 220-229
    061615, 061631, 061635, 061651, 061653, 063131, 063135, 063136, 063151, 063153, // 230-239
    063156, 063161, 063163, 063165, 063513, 063515, 063516, 063531, 063535, 063536, // 240-249
    063561, 063563, 063565, 063613, 063615, 063631, 063635, 063651, 063653, 065131, // 250-259
    065135, 065136, 065151, 065153, 065156, 065161, 065163, 065165, 065313, 065315, // 260-269
    065316, 065351, 065353, 065356, 065361, 065363, 065365, 065613, 065615, 065631, // 270-279
    065635, 065651, 065653, 056565, 051515                                          // 280-284
};

int lookup_tile(uint16_t pattern) {
    for (int i = 0; i < 285; ++i) {
        if (kUltTiles[i] == pattern) {
            return i;
        }
    }
    return -1;
}

int mod_add(int a, int b) {
    int s = a + b;
    return s >= kMod ? s - kMod : s;
}

int mod_sub(int a, int b) {
    int s = a - b;
    return s < 0 ? s + kMod : s;
}

int mod_mul(int a, int b) { return static_cast<int>((static_cast<int64_t>(a) * b) % kMod); }

int mod_pow(int base, int exp) {
    int r = 1;
    base %= kMod;
    while (exp > 0) {
        if (exp & 1) {
            r = mod_mul(r, base);
        }
        base = mod_mul(base, base);
        exp >>= 1;
    }
    return r;
}

int mod_inv(int a) {
    if (a == 0) {
        return 0;
    }
    return mod_pow(a, kMod - 2);
}

// Reed-Solomon decoder over prime field GF(283), primitive generator 3, fcr = 1.
bool rs_decode_mod283(std::vector<int> &cw, int ec_len) {
    const int n = static_cast<int>(cw.size());
    if (ec_len <= 0 || n <= ec_len || n > 282) {
        return false;
    }
    // Check erasures (-1)
    std::vector<int> erasure_pos;
    for (int i = 0; i < n; ++i) {
        if (cw[static_cast<size_t>(i)] < 0) {
            erasure_pos.push_back(n - 1 - i);
            cw[static_cast<size_t>(i)] = 0;
        }
    }
    if (static_cast<int>(erasure_pos.size()) > ec_len) {
        return false;
    }

    std::vector<int> syn(static_cast<size_t>(ec_len), 0);
    bool nonzero = false;
    for (int i = 0; i < ec_len; ++i) {
        const int r = mod_pow(kGen, i + 1);
        int val = 0;
        for (int j = 0; j < n; ++j) {
            val = mod_add(mod_mul(val, r), cw[static_cast<size_t>(j)]);
        }
        syn[static_cast<size_t>(i)] = val;
        if (val != 0) {
            nonzero = true;
        }
    }
    if (!nonzero) {
        return true;
    }

    // Build erasure locator Lambda_e(x) = prod(1 - x * 3^pos)
    std::vector<int> era_loc{1};
    for (int pos : erasure_pos) {
        const int alpha = mod_pow(kGen, pos);
        std::vector<int> next(era_loc.size() + 1, 0);
        for (size_t i = 0; i < era_loc.size(); ++i) {
            next[i] = mod_add(next[i], era_loc[i]);
            next[i + 1] = mod_sub(next[i + 1], mod_mul(era_loc[i], alpha));
        }
        era_loc.swap(next);
    }

    // Forney syndrome: S_f = S * Lambda_e mod x^ec_len
    std::vector<int> fsyn(static_cast<size_t>(ec_len), 0);
    for (int i = 0; i < ec_len; ++i) {
        int v = 0;
        for (size_t j = 0; j < era_loc.size() && static_cast<int>(j) <= i; ++j) {
            v = mod_add(v, mod_mul(era_loc[j], syn[static_cast<size_t>(i - static_cast<int>(j))]));
        }
        fsyn[static_cast<size_t>(i)] = v;
    }

    // Berlekamp-Massey over GF(283) starting after erasures
    const int num_era = static_cast<int>(erasure_pos.size());
    std::vector<int> C{1}, B{1};
    int L = 0, m = 1, b = 1;
    for (int step = num_era; step < ec_len; ++step) {
        int d = fsyn[static_cast<size_t>(step)];
        for (int i = 1; i <= L; ++i) {
            if (i < static_cast<int>(C.size()) && step - i >= 0) {
                d = mod_add(
                    d, mod_mul(C[static_cast<size_t>(i)], fsyn[static_cast<size_t>(step - i)]));
            }
        }
        if (d == 0) {
            ++m;
        } else {
            const std::vector<int> T = C;
            const int coef = mod_mul(d, mod_inv(b));
            if (C.size() < B.size() + static_cast<size_t>(m)) {
                C.resize(B.size() + static_cast<size_t>(m), 0);
            }
            for (size_t i = 0; i < B.size(); ++i) {
                C[i + static_cast<size_t>(m)] =
                    mod_sub(C[i + static_cast<size_t>(m)], mod_mul(coef, B[i]));
            }
            if (2 * L <= (step - num_era)) {
                L = (step - num_era) + 1 - L;
                B = T;
                b = d;
                m = 1;
            } else {
                ++m;
            }
        }
    }

    if (2 * L + num_era > ec_len) {
        return false;
    }

    // Combined locator Lambda = C * era_loc
    std::vector<int> lam(C.size() + era_loc.size() - 1, 0);
    for (size_t i = 0; i < C.size(); ++i) {
        for (size_t j = 0; j < era_loc.size(); ++j) {
            lam[i + j] = mod_add(lam[i + j], mod_mul(C[i], era_loc[j]));
        }
    }
    while (lam.size() > 1 && lam.back() == 0) {
        lam.pop_back();
    }

    // Chien search for roots X_k^{-1}
    std::vector<int> err_deg;
    for (int pos = 0; pos < n; ++pos) {
        const int inv_x = mod_inv(mod_pow(kGen, pos));
        int val = 0;
        int p = 1;
        for (size_t i = 0; i < lam.size(); ++i) {
            val = mod_add(val, mod_mul(lam[i], p));
            p = mod_mul(p, inv_x);
        }
        if (val == 0) {
            err_deg.push_back(pos);
        }
    }
    if (static_cast<int>(err_deg.size()) != static_cast<int>(lam.size()) - 1) {
        return false;
    }

    // Error evaluator Omega(x) = S(x) * Lambda(x) mod x^ec_len
    std::vector<int> omega(static_cast<size_t>(ec_len), 0);
    for (int i = 0; i < ec_len; ++i) {
        int v = 0;
        for (size_t j = 0; j < lam.size() && static_cast<int>(j) <= i; ++j) {
            v = mod_add(v, mod_mul(lam[j], syn[static_cast<size_t>(i - static_cast<int>(j))]));
        }
        omega[static_cast<size_t>(i)] = v;
    }

    // Formal derivative Lambda'(x)
    std::vector<int> lam_d(lam.size() > 1 ? lam.size() - 1 : 1, 0);
    for (size_t i = 1; i < lam.size(); ++i) {
        lam_d[i - 1] = mod_mul(lam[i], static_cast<int>(i));
    }

    // Forney magnitudes (fcr = 1 => multiply by X_k^{1-fcr} = 1)
    for (int pos : err_deg) {
        const int xk_inv = mod_inv(mod_pow(kGen, pos));
        int num = 0;
        int p = 1;
        for (int i = 0; i < ec_len; ++i) {
            num = mod_add(num, mod_mul(omega[static_cast<size_t>(i)], p));
            p = mod_mul(p, xk_inv);
        }
        int den = 0;
        p = 1;
        for (size_t i = 0; i < lam_d.size(); ++i) {
            den = mod_add(den, mod_mul(lam_d[i], p));
            p = mod_mul(p, xk_inv);
        }
        if (den == 0) {
            return false;
        }
        const int mag = mod_mul(mod_sub(0, num), mod_inv(den));
        const int idx = n - 1 - pos;
        cw[static_cast<size_t>(idx)] = mod_sub(cw[static_cast<size_t>(idx)], mag);
    }

    // Re-verify all syndromes == 0
    for (int i = 0; i < ec_len; ++i) {
        const int r = mod_pow(kGen, i + 1);
        int val = 0;
        for (int j = 0; j < n; ++j) {
            val = mod_add(mod_mul(val, r), cw[static_cast<size_t>(j)]);
        }
        if (val != 0) {
            return false;
        }
    }
    return true;
}

struct Rgb {
    int r = 255;
    int g = 255;
    int b = 255;
};

int channels_for_format(barcode_pixel_format_t fmt) {
    switch (fmt) {
    case BARCODE_PIXEL_FORMAT_RGB888:
    case BARCODE_PIXEL_FORMAT_BGR888:
        return 3;
    case BARCODE_PIXEL_FORMAT_RGBA8888:
    case BARCODE_PIXEL_FORMAT_BGRA8888:
        return 4;
    default:
        return 0;
    }
}

Rgb sample_rgb(const uint8_t *pixels, int32_t width, int32_t height, int32_t row_stride,
               barcode_pixel_format_t fmt, int x, int y) {
    if (x < 0 || y < 0 || x >= width || y >= height) {
        return {255, 255, 255};
    }
    const int ch = channels_for_format(fmt);
    const uint8_t *p = pixels + static_cast<size_t>(y) * static_cast<size_t>(row_stride) +
                       static_cast<size_t>(x) * static_cast<size_t>(ch);
    if (fmt == BARCODE_PIXEL_FORMAT_BGR888 || fmt == BARCODE_PIXEL_FORMAT_BGRA8888) {
        return {p[2], p[1], p[0]};
    }
    return {p[0], p[1], p[2]};
}

// Classify pixel to Ultracode palette index: 1=C, 3=M, 5=Y, 6=G, 7=K, 8=W.
int classify_color(const Rgb &c) {
    const int mx = std::max({c.r, c.g, c.b});
    const int mn = std::min({c.r, c.g, c.b});
    const int chroma = mx - mn;
    if (mx < 110 && chroma < 80) {
        return 7; // Black (K)
    }
    if (mn > 155 && chroma < 70) {
        return 8; // White (W)
    }
    if (chroma < 45) {
        return (mx + mn) < 255 ? 7 : 8;
    }
    // Data tile primaries: Cyan (0,255,255), Magenta (255,0,255), Yellow (255,255,0), Green
    // (0,255,0)
    const auto d2 = [&](int r, int g, int b) {
        return (c.r - r) * (c.r - r) + (c.g - g) * (c.g - g) + (c.b - b) * (c.b - b);
    };
    const int dc = d2(0, 255, 255);
    const int dm = d2(255, 0, 255);
    const int dy = d2(255, 255, 0);
    const int dg = d2(0, 255, 0);
    int best = 1;
    int best_d = dc;
    if (dm < best_d) {
        best_d = dm;
        best = 3;
    }
    if (dy < best_d) {
        best_d = dy;
        best = 5;
    }
    if (dg < best_d) {
        best = 6;
    }
    return best;
}

bool decode_ultra_stream(int start_cw, const std::vector<int> &data_cws,
                         std::vector<uint8_t> &out_payload, std::string &out_text) {
    out_payload.clear();
    out_text.clear();

    enum class Mode { EightBit, Ascii };
    Mode mode = Mode::EightBit;
    size_t idx = 0;

    if (start_cw == 272 || start_cw == 273) {
        mode = Mode::Ascii;
    } else if (start_cw == 281) {
        const char *p = "http://";
        out_payload.insert(out_payload.end(), p, p + 7);
    } else if (start_cw == 282) {
        const char *p = "https://";
        out_payload.insert(out_payload.end(), p, p + 8);
    } else if (start_cw >= 275 && start_cw <= 278) {
        // ECI outside ISO-8859 consumes 1 extra codeword
        if (idx < data_cws.size()) {
            ++idx;
        }
    } else if (start_cw == 280 || (start_cw >= 257 && start_cw <= 271)) {
        // 8-bit mode (ISO 8859 / binary)
    } else {
        return false;
    }

    while (idx < data_cws.size()) {
        const int cw = data_cws[idx++];
        if (cw < 0 || cw >= 283) {
            return false;
        }
        if (mode == Mode::EightBit) {
            if (cw <= 255) {
                out_payload.push_back(static_cast<uint8_t>(cw));
            } else if (cw == 267) {
                mode = Mode::Ascii;
            } else if (cw == 268) {
                out_payload.push_back(0x1Du); // FNC1
            } else if (cw == 269) {
                // FNC3 reader init
            } else if (cw == 272 || cw == 274) {
                if (idx + 1 < data_cws.size()) {
                    idx += 2;
                } else {
                    break;
                }
            } else if (cw == 275) {
                if (idx + 2 < data_cws.size()) {
                    idx += 3;
                } else {
                    break;
                }
            } else {
                // Unimplemented C43 / special latch
                return false;
            }
        } else {
            if (cw <= 127) {
                out_payload.push_back(static_cast<uint8_t>(cw));
            } else if (cw >= 128 && cw <= 227) {
                const int d = cw - 128;
                out_payload.push_back(static_cast<uint8_t>('0' + (d / 10)));
                out_payload.push_back(static_cast<uint8_t>('0' + (d % 10)));
            } else if (cw >= 228 && cw <= 237) {
                out_payload.push_back(static_cast<uint8_t>('0' + (cw - 228)));
                out_payload.push_back(',');
            } else if (cw >= 238 && cw <= 247) {
                out_payload.push_back(',');
                out_payload.push_back(static_cast<uint8_t>('0' + (cw - 238)));
            } else if (cw >= 248 && cw <= 257) {
                out_payload.push_back(static_cast<uint8_t>('0' + (cw - 248)));
                out_payload.push_back('/');
            } else if (cw >= 259 && cw <= 268) {
                out_payload.push_back('/');
                out_payload.push_back(static_cast<uint8_t>('0' + (cw - 259)));
            } else if (cw == 271) {
                // FNC3
            } else if (cw == 272) {
                out_payload.push_back(0x1Du); // FNC1
            } else if (cw == 282) {
                mode = Mode::EightBit;
            } else {
                return false;
            }
        }
    }

    if (out_payload.empty()) {
        return false;
    }
    out_text.assign(reinterpret_cast<const char *>(out_payload.data()), out_payload.size());
    return true;
}

void add_unique_ultra(std::vector<DecodedSymbol> &out, DecodedSymbol sym) {
    for (const auto &e : out) {
        if (e.format == sym.format && e.text == sym.text && e.payload == sym.payload) {
            return;
        }
    }
    out.push_back(std::move(sym));
}

} // namespace

void decode_ultracode_from_image(const uint8_t *pixels, int32_t width, int32_t height,
                                 int32_t row_stride, barcode_pixel_format_t pixel_format,
                                 std::vector<DecodedSymbol> &out_symbols) {
    if (!pixels || width < 11 || height < 13 || channels_for_format(pixel_format) == 0) {
        return;
    }

    // Tight bounding box of non-white pixels (K or chromatic).
    int x0 = width, y0 = height, x1 = -1, y1 = -1;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (classify_color(sample_rgb(pixels, width, height, row_stride, pixel_format, x, y)) !=
                8) {
                x0 = std::min(x0, x);
                x1 = std::max(x1, x);
                y0 = std::min(y0, y);
                y1 = std::max(y1, y);
            }
        }
    }
    if (x1 <= x0 || y1 <= y0) {
        return;
    }
    const int bw = x1 - x0 + 1;
    const int bh = y1 - y0 + 1;
    if (bw < 11 || bh < 13) {
        return;
    }

    auto try_sample = [&](int total_h, int total_w, bool flip180) -> bool {
        const float mh = static_cast<float>(bh) / static_cast<float>(total_h);
        const float mw = static_cast<float>(bw) / static_cast<float>(total_w);
        if (mh < 1.0f || mw < 1.0f || std::abs(mh - mw) > std::max(0.6f, 0.25f * mh)) {
            return false;
        }
        auto get_mod = [&](int col, int row) -> int {
            const int sc = flip180 ? (total_w - 1 - col) : col;
            const int sr = flip180 ? (total_h - 1 - row) : row;
            const int px = x0 + static_cast<int>((static_cast<float>(sc) + 0.5f) * mw);
            const int py = y0 + static_cast<int>((static_cast<float>(sr) + 0.5f) * mh);
            return classify_color(
                sample_rgb(pixels, width, height, row_stride, pixel_format, px, py));
        };

        // Verify structural K borders & primary vertical clock track at x=1.
        int ok = 0, tot = 0;
        for (int r = 0; r < total_h; ++r) {
            ++tot;
            if (get_mod(0, r) == 7) {
                ++ok;
            }
            ++tot;
            if (get_mod(3, r) == 7) {
                ++ok;
            }
            ++tot;
            if (get_mod(total_w - 1, r) == 7) {
                ++ok;
            }
            ++tot;
            const int exp_clk = ((r & 1) == 0) ? 7 : 8;
            if (get_mod(1, r) == exp_clk) {
                ++ok;
            }
        }
        for (int c = 0; c < total_w; ++c) {
            ++tot;
            if (get_mod(c, 0) == 7) {
                ++ok;
            }
            ++tot;
            if (get_mod(c, total_h - 1) == 7) {
                ++ok;
            }
        }
        if (tot == 0 || ok * 10 < tot * 9) {
            return false;
        }

        // Extract vertical 5-module tiles in column-major order.
        const int rows = (total_h - 1) / 6;
        const int cols = total_w - 6;
        if (cols < 5 || cols > 65) {
            return false;
        }

        std::vector<int> raw;
        for (int tx = 0; tx < cols; ++tx) {
            if (tx == 14 || tx == 30 || tx == 46) {
                continue; // Secondary vertical clock tracks
            }
            for (int r = 0; r < rows; ++r) {
                uint16_t pat = 0;
                bool valid_colors = true;
                for (int j = 0; j < 5; ++j) {
                    const int col = get_mod(tx + 5, r * 6 + 1 + j);
                    if (col != 1 && col != 3 && col != 5 && col != 6) {
                        valid_colors = false;
                        break;
                    }
                    pat = static_cast<uint16_t>((pat << 3) | static_cast<uint16_t>(col));
                }
                raw.push_back(valid_colors ? lookup_tile(pat) : -1);
            }
        }

        // Trim trailing pads (284) after QCC? Layout: ... pads (284), QCC (last non-pad? Wait: QCC
        // is placed AFTER pads in zint_ultra!).
        if (raw.size() < 8) {
            return false;
        }
        const int qcc_last = raw.back();
        const int mcc = raw[1];
        // Locate separator (283) to infer qcc robustly.
        int qcc = -1;
        for (size_t i = 5; i < raw.size() && i <= 110; ++i) {
            if (raw[i] == 283) {
                qcc = static_cast<int>(i) - 3;
                break;
            }
        }
        if (qcc < 3 || qcc > 101) {
            if (qcc_last >= 3 && qcc_last <= 101) {
                qcc = qcc_last;
            } else {
                return false;
            }
        }
        const int data_cw_count = (mcc >= 3 && mcc <= 279) ? mcc : (raw[2 + qcc] - qcc);
        if (data_cw_count < 3 || data_cw_count + qcc > 282) {
            return false;
        }
        if (static_cast<int>(raw.size()) < data_cw_count + qcc + 3) {
            return false;
        }

        // Reconstruct contiguous RS codeword block: [start, MCC, ACC, SCR..., Data..., RSEC...]
        std::vector<int> rs_block;
        rs_block.reserve(static_cast<size_t>(data_cw_count + qcc));
        rs_block.push_back(raw[0]); // Start
        rs_block.push_back(data_cw_count);
        for (int i = 0; i < data_cw_count - 2; ++i) {
            const int v = raw[static_cast<size_t>(4 + qcc + i)];
            rs_block.push_back(v >= 0 && v < kMod ? v : -1);
        }
        for (int i = 0; i < qcc; ++i) {
            const int v = raw[static_cast<size_t>(2 + i)];
            rs_block.push_back(v >= 0 && v < kMod ? v : -1);
        }

        if (!rs_decode_mod283(rs_block, qcc)) {
            return false;
        }

        const int start_cw = rs_block[0];
        const int acc = rs_block[2];
        const int scr_count = (acc >= 70) ? ((acc >= 210) ? 3 : 1) : 0;
        const int dr_start = 3 + scr_count;
        if (dr_start >= data_cw_count) {
            return false;
        }

        std::vector<int> data_cws(rs_block.begin() + dr_start, rs_block.begin() + data_cw_count);
        std::vector<uint8_t> payload;
        std::string text;
        if (!decode_ultra_stream(start_cw, data_cws, payload, text)) {
            return false;
        }

        DecodedSymbol sym;
        sym.format = BARCODE_FORMAT_ULTRACODE;
        sym.payload = std::move(payload);
        sym.text = std::move(text);
        sym.decoder_id = "ultracode_native";
        sym.orientation_degrees = flip180 ? 180 : 0;
        sym.bounding_box = barcode_rect_t{x0, y0, bw, bh};
        add_unique_ultra(out_symbols, std::move(sym));
        return true;
    };

    for (int rows = 2; rows <= 5; ++rows) {
        const int total_h = rows * 6 + 1;
        const float mh = static_cast<float>(bh) / static_cast<float>(total_h);
        if (mh < 1.0f) {
            continue;
        }
        const int est_w = static_cast<int>(std::lround(static_cast<float>(bw) / mh));
        for (int dw : {0, -1, 1}) {
            const int tw = est_w + dw;
            if (tw < 11 || tw > 72) {
                continue;
            }
            if (try_sample(total_h, tw, false) || try_sample(total_h, tw, true)) {
                return;
            }
        }
    }
}

} // namespace barcode::twod
