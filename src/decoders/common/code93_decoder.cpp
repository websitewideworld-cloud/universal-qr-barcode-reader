#include "code93_decoder.hpp"

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

// Code 93 element widths (6 elements per symbol, sum = 9). Index 47 = Start/Stop.
constexpr uint8_t kCode93Patterns[48][6] = {
    {1, 3, 1, 1, 1, 2}, {1, 1, 1, 2, 1, 3}, {1, 1, 1, 3, 1, 2}, {1, 1, 1, 4, 1, 1},
    {1, 2, 1, 1, 1, 3}, {1, 2, 1, 2, 1, 2}, {1, 2, 1, 3, 1, 1}, {1, 1, 1, 1, 1, 4},
    {1, 3, 1, 2, 1, 1}, {1, 4, 1, 1, 1, 1}, {2, 1, 1, 1, 1, 3}, {2, 1, 1, 2, 1, 2},
    {2, 1, 1, 3, 1, 1}, {2, 2, 1, 1, 1, 2}, {2, 2, 1, 2, 1, 1}, {2, 3, 1, 1, 1, 1},
    {1, 1, 2, 1, 1, 3}, {1, 1, 2, 2, 1, 2}, {1, 1, 2, 3, 1, 1}, {1, 2, 2, 1, 1, 2},
    {1, 3, 2, 1, 1, 1}, {1, 1, 1, 1, 2, 3}, {1, 1, 1, 2, 2, 2}, {1, 1, 1, 3, 2, 1},
    {1, 2, 1, 1, 2, 2}, {1, 3, 1, 1, 2, 1}, {2, 1, 2, 1, 1, 2}, {2, 1, 2, 2, 1, 1},
    {2, 1, 1, 1, 2, 2}, {2, 1, 1, 2, 2, 1}, {2, 2, 1, 1, 2, 1}, {2, 2, 2, 1, 1, 1},
    {1, 1, 2, 1, 2, 2}, {1, 1, 2, 2, 2, 1}, {1, 2, 2, 1, 2, 1}, {1, 2, 3, 1, 1, 1},
    {1, 2, 1, 1, 3, 1}, {3, 1, 1, 1, 1, 2}, {3, 1, 1, 2, 1, 1}, {3, 2, 1, 1, 1, 1},
    {1, 1, 2, 1, 3, 1}, {1, 1, 3, 1, 2, 1}, {2, 1, 1, 1, 3, 1}, {1, 2, 1, 2, 2, 1},
    {3, 1, 2, 1, 1, 1}, {3, 1, 1, 1, 2, 1}, {1, 2, 2, 2, 1, 1}, {1, 1, 1, 1, 4, 1}};

constexpr char kCode93Alphabet[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ-. $/+%abcd";

int match_code93_symbol(const int32_t *runs) {
    int32_t total = 0;
    for (int i = 0; i < 6; ++i) {
        if (runs[i] <= 0) {
            return -1;
        }
        total += runs[i];
    }
    if (total < 6) {
        return -1;
    }

    int best_code = -1;
    int32_t best_score = 10000000;
    const int32_t max_raw_err = (total * 42 / 100) * 9;
    const int32_t max_edge_err = (total * 28 / 100) * 9;

    for (int code = 0; code < 48; ++code) {
        int32_t raw_err = 0;
        for (int i = 0; i < 6; ++i) {
            int32_t expected = static_cast<int32_t>(kCode93Patterns[code][i]) * total;
            int32_t actual = runs[i] * 9;
            raw_err += std::abs(actual - expected);
        }
        int32_t edge_err = 0;
        for (int i = 0; i < 5; ++i) {
            int32_t exp_e =
                static_cast<int32_t>(kCode93Patterns[code][i] + kCode93Patterns[code][i + 1]) *
                total;
            int32_t act_e = (runs[i] + runs[i + 1]) * 9;
            edge_err += std::abs(act_e - exp_e);
        }
        if (edge_err <= max_edge_err && raw_err <= max_raw_err) {
            int32_t score = edge_err * 2 + raw_err;
            if (score < best_score) {
                best_score = score;
                best_code = code;
            }
        }
    }
    return best_code;
}

bool verify_check_digits(const std::vector<int> &data_and_checks) {
    if (data_and_checks.size() < 3) {
        return false;
    }
    const size_t data_len = data_and_checks.size() - 2;
    const int expected_c = data_and_checks[data_len];
    const int expected_k = data_and_checks[data_len + 1];

    int sum_c = 0;
    int weight = 1;
    for (size_t i = data_len; i > 0; --i) {
        sum_c += data_and_checks[i - 1] * weight;
        if (++weight > 20) {
            weight = 1;
        }
    }
    if ((sum_c % 47) != expected_c) {
        return false;
    }

    int sum_k = expected_c;
    weight = 2;
    for (size_t i = data_len; i > 0; --i) {
        sum_k += data_and_checks[i - 1] * weight;
        if (++weight > 15) {
            weight = 1;
        }
    }
    return (sum_k % 47) == expected_k;
}

bool decode_direction(const std::vector<int32_t> &runs, bool starts_with_bar, int32_t row_y,
                      int32_t orientation_deg, DecodedSymbol &out_symbol) {
    const size_t first_bar = starts_with_bar ? 0 : 1;
    // Minimum: Start(6) + 1 data(6) + C(6) + K(6) + Stop(6) + TermBar(1) = 31
    if (runs.size() < first_bar + 31) {
        return false;
    }

    for (size_t start_idx = first_bar; start_idx + 31 <= runs.size(); start_idx += 2) {
        if (match_code93_symbol(&runs[start_idx]) != 47) {
            continue;
        }

        std::vector<int> codes;
        size_t pos = start_idx + 6;
        bool found_stop = false;

        while (pos + 7 <= runs.size()) {
            int code = match_code93_symbol(&runs[pos]);
            if (code < 0) {
                break;
            }
            if (code == 47) {
                found_stop = true;
                break;
            }
            codes.push_back(code);
            pos += 6;
        }

        if (!found_stop || !verify_check_digits(codes)) {
            continue;
        }

        std::string text;
        const size_t data_len = codes.size() - 2;
        for (size_t i = 0; i < data_len; ++i) {
            int c = codes[i];
            if (c >= 43 && c <= 46 && i + 1 < data_len) {
                int next = codes[++i];
                if (next < 43) {
                    char n = kCode93Alphabet[next];
                    if (c == 46 && n >= 'A' && n <= 'Z') {
                        text.push_back(static_cast<char>('a' + (n - 'A')));
                    } else if (c == 43 && n >= 'A' && n <= 'Z') {
                        text.push_back(static_cast<char>(1 + (n - 'A')));
                    } else if (c == 45 && n >= 'A' && n <= 'O') {
                        text.push_back(static_cast<char>('!' + (n - 'A')));
                    } else if (c == 45 && n == 'Z') {
                        text.push_back(':');
                    } else if (c == 44 && n >= 'A' && n <= 'E') {
                        text.push_back(static_cast<char>(27 + (n - 'A')));
                    } else if (c == 44 && n >= 'F' && n <= 'J') {
                        text.push_back(";<=>?"[n - 'F']);
                    } else if (c == 44 && n >= 'K' && n <= 'O') {
                        text.push_back("[\\]^_"[n - 'K']);
                    } else if (c == 44 && n >= 'P' && n <= 'S') {
                        text.push_back("{|}~"[n - 'P']);
                    } else if (c == 44 && n == 'V') {
                        text.push_back('@');
                    } else if (c == 44 && n == 'W') {
                        text.push_back('`');
                    } else {
                        text.push_back(n);
                    }
                }
            } else if (c < 43) {
                text.push_back(kCode93Alphabet[c]);
            }
        }

        if (text.empty()) {
            continue;
        }

        out_symbol.format = BARCODE_FORMAT_CODE_93;
        out_symbol.text = std::move(text);
        out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
        out_symbol.orientation_degrees = orientation_deg;
        out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
        out_symbol.decoder_id = "native_code93";
        return true;
    }

    return false;
}

} // namespace

bool Code93Decoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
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
