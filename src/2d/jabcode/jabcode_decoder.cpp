#include "jabcode_decoder.hpp"

#include "../common/perspective_transform.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

namespace barcode::twod {
namespace {

constexpr uint64_t kLdpcMetadataSeed = 38545ULL;
constexpr uint64_t kLdpcMessageSeed = 785465ULL;
constexpr uint64_t kInterleaveSeed = 226759ULL;
constexpr int kDistanceToBorder = 4;

// Thread-safe LCG64 PRNG matching ISO/IEC 23634 (no global mutable state).
struct Lcg64 {
    uint64_t seed = 42ULL;

    static uint32_t temper(uint32_t x) {
        x ^= x >> 11;
        x ^= (x << 7) & 0x9D2C5680u;
        x ^= (x << 15) & 0xEFC60000u;
        x ^= x >> 18;
        return x;
    }

    uint32_t next() {
        seed = 6364136223846793005ULL * seed + 1ULL;
        return temper(static_cast<uint32_t>(seed >> 32));
    }
};

struct Rgb {
    uint8_t r = 255;
    uint8_t g = 255;
    uint8_t b = 255;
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

Rgb read_rgb(const uint8_t *pixels, int32_t w, int32_t h, int32_t stride,
             barcode_pixel_format_t fmt, int x, int y) {
    if (x < 0 || y < 0 || x >= w || y >= h) {
        return {255, 255, 255};
    }
    const int ch = channels_for_format(fmt);
    const uint8_t *p = pixels + static_cast<size_t>(y) * static_cast<size_t>(stride) +
                       static_cast<size_t>(x) * static_cast<size_t>(ch);
    if (fmt == BARCODE_PIXEL_FORMAT_BGR888 || fmt == BARCODE_PIXEL_FORMAT_BGRA8888) {
        return {p[2], p[1], p[0]};
    }
    return {p[0], p[1], p[2]};
}

constexpr int kMasterPaletteIdx[4][8] = {
    {0, 3, 5, 6, 1, 2, 4, 7},
    {0, 6, 5, 3, 1, 2, 4, 7},
    {6, 0, 5, 3, 1, 2, 4, 7},
    {3, 0, 5, 6, 1, 2, 4, 7},
};

constexpr int kSlavePaletteIdx[8] = {3, 6, 5, 0, 1, 2, 4, 7};

constexpr int kSlavePalettePos[32][2] = {
    {4, 5},  {4, 6},  {4, 7},  {4, 8}, {4, 9}, {4, 10}, {4, 11}, {4, 12},
    {5, 12}, {5, 11}, {5, 10}, {5, 9}, {5, 8}, {5, 7},  {5, 6},  {5, 5},
    {6, 5},  {6, 6},  {6, 7},  {6, 8}, {6, 9}, {6, 10}, {6, 11}, {6, 12},
    {7, 12}, {7, 11}, {7, 10}, {7, 9}, {7, 8}, {7, 7},  {7, 6},  {7, 5},
};

constexpr uint8_t kNcColorTable[8][2] = {
    {0, 0}, {0, 3}, {0, 6}, {3, 0}, {3, 3}, {3, 6}, {6, 0}, {6, 3},
};

constexpr int kApNum[32] = {
    2, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 6, 6, 6, 6, 7, 7, 7, 7, 8, 8, 8, 8, 9, 9, 9,
};

constexpr int kApPos[32][9] = {
    {4, 18, 0, 0, 0, 0, 0, 0, 0},           {4, 22, 0, 0, 0, 0, 0, 0, 0},
    {4, 26, 0, 0, 0, 0, 0, 0, 0},           {4, 30, 0, 0, 0, 0, 0, 0, 0},
    {4, 34, 0, 0, 0, 0, 0, 0, 0},           {4, 17, 38, 0, 0, 0, 0, 0, 0},
    {4, 20, 42, 0, 0, 0, 0, 0, 0},          {4, 23, 46, 0, 0, 0, 0, 0, 0},
    {4, 26, 50, 0, 0, 0, 0, 0, 0},          {4, 14, 32, 54, 0, 0, 0, 0, 0},
    {4, 17, 39, 58, 0, 0, 0, 0, 0},         {4, 20, 46, 62, 0, 0, 0, 0, 0},
    {4, 23, 44, 66, 0, 0, 0, 0, 0},         {4, 26, 37, 51, 70, 0, 0, 0, 0},
    {4, 14, 36, 58, 74, 0, 0, 0, 0},        {4, 17, 39, 56, 78, 0, 0, 0, 0},
    {4, 20, 42, 63, 82, 0, 0, 0, 0},        {4, 23, 38, 54, 70, 86, 0, 0, 0},
    {4, 26, 38, 56, 77, 90, 0, 0, 0},       {4, 14, 33, 53, 72, 94, 0, 0, 0},
    {4, 17, 38, 59, 79, 98, 0, 0, 0},       {4, 20, 36, 53, 70, 86, 102, 0, 0},
    {4, 23, 36, 55, 74, 93, 106, 0, 0},     {4, 26, 36, 58, 79, 100, 110, 0, 0},
    {4, 14, 36, 58, 80, 92, 114, 0, 0},     {4, 17, 34, 52, 70, 88, 99, 118, 0},
    {4, 20, 37, 54, 72, 89, 106, 122, 0},   {4, 23, 38, 56, 74, 92, 113, 126, 0},
    {4, 26, 36, 58, 78, 98, 120, 130, 0},   {4, 14, 32, 49, 67, 84, 102, 112, 134},
    {4, 17, 35, 53, 71, 89, 107, 119, 138}, {4, 20, 38, 55, 73, 91, 108, 126, 142},
};

constexpr uint8_t kDecUpper[27] = {
    ' ', 'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M',
    'N', 'O', 'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X', 'Y', 'Z',
};
constexpr uint8_t kDecLower[27] = {
    ' ', 'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l', 'm',
    'n', 'o', 'p', 'q', 'r', 's', 't', 'u', 'v', 'w', 'x', 'y', 'z',
};
constexpr uint8_t kDecNumeric[13] = {
    ' ', '0', '1', '2', '3', '4', '5', '6', '7', '8', '9', ',', '.',
};
constexpr uint8_t kDecPunct[16] = {
    '!', '"', '$', '%', '&', '\'', '(', ')', ',', '-', '.', '/', ':', ';', '?', '@',
};
constexpr uint8_t kDecMixed[32] = {
    '#', '*', '+', '<', '=', '>', '[', '\\', ']', '^', '_', '`', '{', '|', '}', '~',
    9,   10,  13,  0,   0,   0,   0,   164,  167, 196, 214, 220, 223, 228, 246, 252,
};
constexpr uint8_t kDecAlnum[63] = {
    ' ', '0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'A', 'B', 'C', 'D', 'E',
    'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M', 'N', 'O', 'P', 'Q', 'R', 'S', 'T', 'U',
    'V', 'W', 'X', 'Y', 'Z', 'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k',
    'l', 'm', 'n', 'o', 'p', 'q', 'r', 's', 't', 'u', 'v', 'w', 'x', 'y', 'z',
};

// ---------------- LDPC (ISO/IEC 23634) ----------------

std::vector<uint32_t> create_matrix_a(int wc, int wr, int capacity, int &nb_pcb, int &offset) {
    nb_pcb = (wr < 4) ? (capacity / 2) : (capacity / wr * wc);
    const int effwidth = ((capacity + 31) / 32) * 32;
    offset = (capacity + 31) / 32;
    std::vector<uint32_t> mat(static_cast<size_t>(offset) * static_cast<size_t>(nb_pcb), 0);
    std::vector<int> perm(static_cast<size_t>(capacity));
    for (int i = 0; i < capacity; ++i) {
        perm[static_cast<size_t>(i)] = i;
    }

    for (int i = 0; i < capacity / wr; ++i) {
        for (int j = 0; j < wr; ++j) {
            const int idx = i * (effwidth + wr) + j;
            mat[static_cast<size_t>(idx / 32)] |= (1u << (31 - (idx % 32)));
        }
    }

    Lcg64 rng{kLdpcMessageSeed};
    for (int i = 1; i < wc; ++i) {
        const int off_index = i * (capacity / wr);
        for (int j = 0; j < capacity; ++j) {
            const int pos =
                static_cast<int>(static_cast<float>(rng.next()) / static_cast<float>(UINT32_MAX) *
                                 static_cast<float>(capacity - j));
            for (int k = 0; k < capacity / wr; ++k) {
                const int pcol = perm[static_cast<size_t>(pos)];
                const uint32_t bit =
                    (mat[static_cast<size_t>(pcol / 32 + k * offset)] >> (31 - (pcol % 32))) & 1u;
                mat[static_cast<size_t>((off_index + k) * offset + (j / 32))] |=
                    (bit << (31 - (j % 32)));
            }
            std::swap(perm[static_cast<size_t>(capacity - 1 - j)], perm[static_cast<size_t>(pos)]);
        }
    }
    return mat;
}

std::vector<uint32_t> create_metadata_matrix_a(int wc, int capacity, int &nb_pcb, int &offset) {
    nb_pcb = capacity / 2;
    offset = (capacity + 31) / 32;
    std::vector<uint32_t> mat(static_cast<size_t>(offset) * static_cast<size_t>(nb_pcb), 0);
    std::vector<int> perm(static_cast<size_t>(capacity));
    for (int i = 0; i < capacity; ++i) {
        perm[static_cast<size_t>(i)] = i;
    }

    Lcg64 rng{kLdpcMetadataSeed};
    int nb_once =
        static_cast<int>(static_cast<float>(capacity * nb_pcb) / static_cast<float>(wc) + 3.0f);
    nb_once /= nb_pcb;
    for (int i = 0; i < nb_pcb; ++i) {
        for (int j = 0; j < nb_once; ++j) {
            const int pos =
                static_cast<int>(static_cast<float>(rng.next()) / static_cast<float>(UINT32_MAX) *
                                 static_cast<float>(capacity - j));
            const int col = perm[static_cast<size_t>(pos)];
            mat[static_cast<size_t>(i * offset + col / 32)] |= (1u << (31 - (col % 32)));
            std::swap(perm[static_cast<size_t>(capacity - 1 - j)], perm[static_cast<size_t>(pos)]);
        }
    }
    return mat;
}

void gauss_jordan_decode(std::vector<uint32_t> &matrixA, int nb_pcb, int offset, int capacity,
                         int &matrix_rank) {
    std::vector<uint32_t> matrixH = matrixA;
    std::vector<int> col_arr(static_cast<size_t>(capacity), 0);
    std::vector<uint8_t> proc_col(static_cast<size_t>(capacity), 0);
    std::vector<int> zero_lines_nb(static_cast<size_t>(nb_pcb), 0);
    std::vector<int> swap_col(static_cast<size_t>(2 * capacity), 0);

    int loop = 0;
    int zero_lines = 0;
    for (int i = 0; i < nb_pcb; ++i) {
        int pivot_col = capacity + 1;
        for (int j = 0; j < capacity; ++j) {
            const int bit_idx = offset * 32 * i + j;
            if ((matrixH[static_cast<size_t>(bit_idx / 32)] >> (31 - (bit_idx % 32))) & 1u) {
                pivot_col = j;
                break;
            }
        }
        if (pivot_col < capacity) {
            proc_col[static_cast<size_t>(pivot_col)] = 1;
            col_arr[static_cast<size_t>(pivot_col)] = i;
            if (pivot_col >= nb_pcb) {
                swap_col[static_cast<size_t>(2 * loop)] = pivot_col;
                ++loop;
            }
            const int off_i = pivot_col / 32;
            const int off_b = pivot_col % 32;
            for (int j = 0; j < nb_pcb; ++j) {
                if (j != i &&
                    ((matrixH[static_cast<size_t>(off_i + j * offset)] >> (31 - off_b)) & 1u)) {
                    for (int k = 0; k < offset; ++k) {
                        matrixH[static_cast<size_t>(k + offset * j)] ^=
                            matrixH[static_cast<size_t>(k + offset * i)];
                    }
                }
            }
        } else {
            zero_lines_nb[static_cast<size_t>(zero_lines++)] = i;
        }
    }

    matrix_rank = nb_pcb - zero_lines;
    int loop2 = 0;
    for (int i = matrix_rank; i < nb_pcb; ++i) {
        if (col_arr[static_cast<size_t>(i)] > 0) {
            for (int j = 0; j < nb_pcb; ++j) {
                if (proc_col[static_cast<size_t>(j)] == 0) {
                    col_arr[static_cast<size_t>(j)] = col_arr[static_cast<size_t>(i)];
                    col_arr[static_cast<size_t>(i)] = 0;
                    proc_col[static_cast<size_t>(j)] = 1;
                    proc_col[static_cast<size_t>(i)] = 0;
                    swap_col[static_cast<size_t>(2 * loop)] = i;
                    swap_col[static_cast<size_t>(2 * loop + 1)] = j;
                    col_arr[static_cast<size_t>(i)] = j;
                    ++loop;
                    ++loop2;
                    break;
                }
            }
        }
    }
    int loop1 = 0;
    for (int kl = 0; kl < nb_pcb; ++kl) {
        if (proc_col[static_cast<size_t>(kl)] == 0 && loop1 < loop - loop2) {
            col_arr[static_cast<size_t>(kl)] =
                col_arr[static_cast<size_t>(swap_col[static_cast<size_t>(2 * loop1)])];
            proc_col[static_cast<size_t>(kl)] = 1;
            swap_col[static_cast<size_t>(2 * loop1 + 1)] = kl;
            ++loop1;
        }
    }
    loop1 = 0;
    for (int kl = 0; kl < nb_pcb; ++kl) {
        if (proc_col[static_cast<size_t>(kl)] == 0) {
            col_arr[static_cast<size_t>(kl)] = zero_lines_nb[static_cast<size_t>(loop1++)];
        }
    }

    // Rearrange matrixA rows & swap columns (encode == 0)
    for (int i = 0; i < nb_pcb; ++i) {
        const int src_row = col_arr[static_cast<size_t>(i)];
        for (int k = 0; k < offset; ++k) {
            matrixH[static_cast<size_t>(i * offset + k)] =
                matrixA[static_cast<size_t>(src_row * offset + k)];
        }
    }
    for (int i = 0; i < loop; ++i) {
        const int c1 = swap_col[static_cast<size_t>(2 * i)];
        const int c2 = swap_col[static_cast<size_t>(2 * i + 1)];
        for (int j = 0; j < nb_pcb; ++j) {
            const uint32_t b1 =
                (matrixH[static_cast<size_t>(c1 / 32 + j * offset)] >> (31 - (c1 % 32))) & 1u;
            const uint32_t b2 =
                (matrixH[static_cast<size_t>(c2 / 32 + j * offset)] >> (31 - (c2 % 32))) & 1u;
            if (b1 != b2) {
                matrixH[static_cast<size_t>(c1 / 32 + j * offset)] ^= (1u << (31 - (c1 % 32)));
                matrixH[static_cast<size_t>(c2 / 32 + j * offset)] ^= (1u << (31 - (c2 % 32)));
            }
        }
    }
    matrixA.swap(matrixH);
}

bool check_syndrome(const uint8_t *data, int start_pos, const std::vector<uint32_t> &mat,
                    int length, int rows, int offset) {
    for (int i = 0; i < rows; ++i) {
        int parity = 0;
        for (int j = 0; j < length; ++j) {
            const uint32_t m =
                (mat[static_cast<size_t>(i * offset + j / 32)] >> (31 - (j % 32))) & 1u;
            parity ^= static_cast<int>(m & (data[start_pos + j] & 1u));
        }
        if (parity != 0) {
            return false;
        }
    }
    return true;
}

void decode_ldpc_bitflip(uint8_t *data, int start_pos, const std::vector<uint32_t> &mat, int length,
                         int height, int offset, int max_iter, bool &is_correct) {
    std::vector<int> max_val(static_cast<size_t>(length), 0);
    std::vector<int> equal_max(static_cast<size_t>(length), 0);
    std::vector<int> prev_index(static_cast<size_t>(length), -1);
    int prev_count = 0;
    Lcg64 rng{12345ULL};

    is_correct = true;
    for (int kl = 0; kl < max_iter; ++kl) {
        std::fill(max_val.begin(), max_val.end(), 0);
        for (int j = 0; j < height; ++j) {
            int check = 0;
            for (int i = 0; i < length; ++i) {
                const uint32_t m =
                    (mat[static_cast<size_t>(j * offset + i / 32)] >> (31 - (i % 32))) & 1u;
                check ^= static_cast<int>(m & (data[start_pos + i] & 1u));
            }
            if (check != 0) {
                for (int k = 0; k < length; ++k) {
                    if ((mat[static_cast<size_t>(j * offset + k / 32)] >> (31 - (k % 32))) & 1u) {
                        ++max_val[static_cast<size_t>(k)];
                    }
                }
            }
        }
        int best = 0;
        int counter = 0;
        for (int j = 0; j < length; ++j) {
            bool used = false;
            for (int i = 0; i < prev_count; ++i) {
                if (prev_index[static_cast<size_t>(i)] == start_pos + j) {
                    used = true;
                    break;
                }
            }
            if (!used && max_val[static_cast<size_t>(j)] >= best) {
                if (max_val[static_cast<size_t>(j)] != best) {
                    counter = 0;
                }
                best = max_val[static_cast<size_t>(j)];
                equal_max[static_cast<size_t>(counter++)] = j;
            }
        }
        if (best > 0 && counter > 0) {
            is_correct = false;
            if (length < 36) {
                const int r = static_cast<int>(rng.next() % static_cast<uint32_t>(counter));
                const int pos = start_pos + equal_max[static_cast<size_t>(r)];
                prev_index[0] = pos;
                data[pos] ^= 1u;
                prev_count = 1;
            } else {
                for (int j = 0; j < counter; ++j) {
                    const int pos = start_pos + equal_max[static_cast<size_t>(j)];
                    prev_index[static_cast<size_t>(j)] = pos;
                    data[pos] ^= 1u;
                }
                prev_count = counter;
            }
        } else {
            is_correct = true;
            break;
        }
        if (!is_correct && kl + 1 < max_iter) {
            is_correct = true;
        }
    }
}

int decode_ldpc_hd(std::vector<uint8_t> &data, int length, int wc, int wr) {
    if (length <= 0 || static_cast<int>(data.size()) < length) {
        return 0;
    }
    const int max_iter = 25;
    int Pg = 0, Pn = 0;
    if (wr > 3) {
        Pg = wr * (length / wr);
        Pn = Pg * (wr - wc) / wr;
    } else {
        Pg = length;
        Pn = length / 2;
        wc = (Pn > 36) ? 3 : 2;
    }
    if (Pg <= 0 || Pn <= 0) {
        return 0;
    }

    int nb_sub_blocks = 1;
    for (int i = 1; i < 10000; ++i) {
        if (Pg / i < 2700) {
            nb_sub_blocks = i;
            break;
        }
    }
    int Pg_sub = 0, Pn_sub = 0;
    if (wr > 3) {
        Pg_sub = ((Pg / nb_sub_blocks) / wr) * wr;
        Pn_sub = Pg_sub * (wr - wc) / wr;
    } else {
        Pg_sub = Pg;
        Pn_sub = Pn;
    }
    if (Pg_sub <= 0) {
        return 0;
    }
    int decoding_iters = Pg / Pg_sub;
    nb_sub_blocks = decoding_iters;
    if (Pn_sub * nb_sub_blocks < Pn) {
        --decoding_iters;
    }

    int nb_pcb = 0, offset = 0, rank = 0;
    auto matA = (wr > 0) ? create_matrix_a(wc, wr, Pg_sub, nb_pcb, offset)
                         : create_metadata_matrix_a(wc, Pg_sub, nb_pcb, offset);
    gauss_jordan_decode(matA, nb_pcb, offset, Pg_sub, rank);

    const int old_Pg_sub = Pg_sub;
    const int old_Pn_sub = Pn_sub;
    for (int iter = 0; iter < nb_sub_blocks; ++iter) {
        const int start_pos = iter * old_Pg_sub;
        if (decoding_iters != nb_sub_blocks && iter == decoding_iters) {
            const int rem_Pg = Pg - decoding_iters * old_Pg_sub;
            const int rem_Pn = rem_Pg * (wr - wc) / wr;
            int nb_pcb1 = 0, off1 = 0, rank1 = 0;
            auto matA1 = create_matrix_a(wc, wr, rem_Pg, nb_pcb1, off1);
            gauss_jordan_decode(matA1, nb_pcb1, off1, rem_Pg, rank1);
            bool ok = check_syndrome(data.data(), start_pos, matA1, rem_Pg, rank1, off1);
            if (!ok) {
                decode_ldpc_bitflip(data.data(), start_pos, matA1, rem_Pg, rank1, off1, max_iter,
                                    ok);
                ok = check_syndrome(data.data(), start_pos, matA1, rem_Pg, rank1, off1);
                if (!ok) {
                    return 0;
                }
            }
            for (int i = 0; i < rem_Pn; ++i) {
                data[static_cast<size_t>(iter * old_Pn_sub + i)] =
                    data[static_cast<size_t>(start_pos + rank1 + i)];
            }
        } else {
            bool ok = check_syndrome(data.data(), start_pos, matA, Pg_sub, rank, offset);
            if (!ok) {
                decode_ldpc_bitflip(data.data(), start_pos, matA, Pg_sub, rank, offset, max_iter,
                                    ok);
                ok = check_syndrome(data.data(), start_pos, matA, Pg_sub, rank, offset);
                if (!ok) {
                    return 0;
                }
            }
            for (int i = 0; i < Pn_sub; ++i) {
                data[static_cast<size_t>(iter * old_Pn_sub + i)] =
                    data[static_cast<size_t>(start_pos + rank + i)];
            }
        }
    }
    return Pn;
}

void deinterleave_bits(std::vector<uint8_t> &data) {
    const int n = static_cast<int>(data.size());
    std::vector<int> idx(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i) {
        idx[static_cast<size_t>(i)] = i;
    }
    Lcg64 rng{kInterleaveSeed};
    for (int i = 0; i < n; ++i) {
        const int pos =
            static_cast<int>(static_cast<float>(rng.next()) / static_cast<float>(UINT32_MAX) *
                             static_cast<float>(n - i));
        std::swap(idx[static_cast<size_t>(n - 1 - i)], idx[static_cast<size_t>(pos)]);
    }
    std::vector<uint8_t> tmp = data;
    for (int i = 0; i < n; ++i) {
        data[static_cast<size_t>(idx[static_cast<size_t>(i)])] = tmp[static_cast<size_t>(i)];
    }
}

// ---------------- Color Classification & Metadata ----------------

uint8_t decode_module_nc(const Rgb &c) {
    if (c.r < 80 && c.g < 80 && c.b < 80) {
        return 0;
    }
    const double ave = (c.r + c.g + c.b) / 3.0;
    const double dr = c.r - ave, dg = c.g - ave, db = c.b - ave;
    const double std_dev = std::sqrt((dr * dr + dg * dg + db * db) / 3.0);

    const uint8_t rgb[3] = {c.r, c.g, c.b};
    int idx_min = 0, idx_mid = 1, idx_max = 2;
    if (rgb[idx_min] > rgb[idx_mid]) {
        std::swap(idx_min, idx_mid);
    }
    if (rgb[idx_min] > rgb[idx_max]) {
        std::swap(idx_min, idx_max);
    }
    if (rgb[idx_mid] > rgb[idx_max]) {
        std::swap(idx_mid, idx_max);
    }
    if (rgb[idx_max] == 0) {
        return 0;
    }
    const double norm_std = std_dev / static_cast<double>(rgb[idx_max]);
    if (norm_std > 0.08) {
        uint8_t bits[3] = {0, 0, 0};
        bits[idx_max] = 1;
        bits[idx_min] = 0;
        const double denom_min = std::max(1.0, static_cast<double>(rgb[idx_min]));
        const double denom_mid = std::max(1.0, static_cast<double>(rgb[idx_mid]));
        const double r1 = static_cast<double>(rgb[idx_mid]) / denom_min;
        const double r2 = static_cast<double>(rgb[idx_max]) / denom_mid;
        bits[idx_mid] = (r1 > r2) ? 1 : 0;
        return static_cast<uint8_t>((bits[0] << 2) | (bits[1] << 1) | bits[2]);
    }
    return 7;
}

uint8_t decode_nc_pair(uint8_t c0, uint8_t c1) {
    for (uint8_t i = 0; i < 8; ++i) {
        if (kNcColorTable[i][0] == c0 && kNcColorTable[i][1] == c1) {
            return i;
        }
    }
    return 8;
}

void next_master_meta_module(int h, int w, int next_count, int &x, int &y) {
    if (next_count % 4 == 0 || next_count % 4 == 2) {
        y = h - 1 - y;
    }
    if (next_count % 4 == 1 || next_count % 4 == 3) {
        x = w - 1 - x;
    }
    if (next_count % 4 == 0) {
        if (next_count <= 20 || (next_count >= 44 && next_count <= 68) ||
            (next_count >= 96 && next_count <= 124) || (next_count >= 156 && next_count <= 172)) {
            y += 1;
        } else if ((next_count > 20 && next_count < 44) || (next_count > 68 && next_count < 96) ||
                   (next_count > 124 && next_count < 156)) {
            x -= 1;
        }
    }
    if (next_count == 44 || next_count == 96 || next_count == 156) {
        std::swap(x, y);
    }
}

void compute_palette_thresholds(const std::vector<Rgb> &pal, int color_num,
                                std::array<std::array<float, 3>, 4> &ths) {
    for (int p = 0; p < 4; ++p) {
        const size_t base = static_cast<size_t>(p * color_num);
        if (color_num == 4) {
            const int r0 = std::max(pal[base + 0].r, pal[base + 1].r);
            const int r1 = std::min(pal[base + 2].r, pal[base + 3].r);
            const int g0 = std::max(pal[base + 0].g, pal[base + 2].g);
            const int g1 = std::min(pal[base + 1].g, pal[base + 3].g);
            const int b0 = std::max(pal[base + 2].b, pal[base + 3].b);
            const int b1 = std::min(pal[base + 0].b, pal[base + 1].b);
            ths[static_cast<size_t>(p)][0] = (r0 + r1) * 0.5f;
            ths[static_cast<size_t>(p)][1] = (g0 + g1) * 0.5f;
            ths[static_cast<size_t>(p)][2] = (b0 + b1) * 0.5f;
        } else if (color_num >= 8) {
            const int r0 =
                std::max({pal[base + 0].r, pal[base + 1].r, pal[base + 2].r, pal[base + 3].r});
            const int r1 =
                std::min({pal[base + 4].r, pal[base + 5].r, pal[base + 6].r, pal[base + 7].r});
            const int g0 =
                std::max({pal[base + 0].g, pal[base + 1].g, pal[base + 4].g, pal[base + 5].g});
            const int g1 =
                std::min({pal[base + 2].g, pal[base + 3].g, pal[base + 6].g, pal[base + 7].g});
            const int b0 =
                std::max({pal[base + 0].b, pal[base + 2].b, pal[base + 4].b, pal[base + 6].b});
            const int b1 =
                std::min({pal[base + 1].b, pal[base + 3].b, pal[base + 5].b, pal[base + 7].b});
            ths[static_cast<size_t>(p)][0] = (r0 + r1) * 0.5f;
            ths[static_cast<size_t>(p)][1] = (g0 + g1) * 0.5f;
            ths[static_cast<size_t>(p)][2] = (b0 + b1) * 0.5f;
        }
    }
}

uint8_t decode_module_hd(const Rgb &rgb, int x, int y, int mw, int mh, const std::vector<Rgb> &pal,
                         const std::vector<std::array<float, 3>> &norm_pal, int color_num,
                         const std::array<std::array<float, 3>, 4> &ths) {
    const int px[4] = {kDistanceToBorder - 1 + 3, mw - kDistanceToBorder - 3,
                       mw - kDistanceToBorder - 3, kDistanceToBorder - 1 + 3};
    const int py[4] = {kDistanceToBorder - 1, kDistanceToBorder - 1, mh - kDistanceToBorder,
                       mh - kDistanceToBorder};
    int p_idx = 0;
    float min_d = 1e18f;
    for (int i = 0; i < 4; ++i) {
        const float dx = static_cast<float>(x - px[i]);
        const float dy = static_cast<float>(y - py[i]);
        const float d = dx * dx + dy * dy;
        if (d < min_d) {
            min_d = d;
            p_idx = i;
        }
    }

    if (rgb.r < ths[static_cast<size_t>(p_idx)][0] && rgb.g < ths[static_cast<size_t>(p_idx)][1] &&
        rgb.b < ths[static_cast<size_t>(p_idx)][2]) {
        return 0;
    }

    const int mx = std::max({rgb.r, rgb.g, rgb.b});
    const float r = mx > 0 ? static_cast<float>(rgb.r) / static_cast<float>(mx) : 0.0f;
    const float g = mx > 0 ? static_cast<float>(rgb.g) / static_cast<float>(mx) : 0.0f;
    const float b = mx > 0 ? static_cast<float>(rgb.b) / static_cast<float>(mx) : 0.0f;

    float min1 = 1e18f;
    uint8_t idx1 = 0;
    for (int i = 0; i < color_num; ++i) {
        const auto &np = norm_pal[static_cast<size_t>(p_idx * color_num + i)];
        const float dr = np[0] - r, dg = np[1] - g, db = np[2] - b;
        const float diff = dr * dr + dg * dg + db * db;
        if (diff < min1) {
            min1 = diff;
            idx1 = static_cast<uint8_t>(i);
        }
    }
    if ((idx1 == 0 || (color_num >= 8 && idx1 == 7))) {
        const int top_idx = (color_num >= 8) ? 7 : 3;
        const int sum = rgb.r + rgb.g + rgb.b;
        const Rgb &p0 = pal[static_cast<size_t>(p_idx * color_num)];
        const Rgb &pt = pal[static_cast<size_t>(p_idx * color_num + top_idx)];
        const int mid = (p0.r + p0.g + p0.b + pt.r + pt.g + pt.b) / 2;
        idx1 = (sum < mid) ? 0 : static_cast<uint8_t>(top_idx);
    }
    return idx1;
}

void fill_data_map(std::vector<uint8_t> &dm, int w, int h, int is_slave) {
    const int vx = (w - 17) / 4 - 1;
    const int vy = (h - 17) / 4 - 1;
    if (vx < 0 || vx >= 32 || vy < 0 || vy >= 32) {
        return;
    }
    const int nx = kApNum[vx];
    const int ny = kApNum[vy];
    auto set_m = [&](int x, int y) {
        if (x >= 0 && y >= 0 && x < w && y < h) {
            dm[static_cast<size_t>(y * w + x)] = 1;
        }
    };
    for (int i = 0; i < ny; ++i) {
        for (int j = 0; j < nx; ++j) {
            const int xo = kApPos[vx][j] - 1;
            const int yo = kApPos[vy][i] - 1;
            set_m(xo, yo);
            set_m(xo - 1, yo);
            set_m(xo + 1, yo);
            set_m(xo, yo - 1);
            set_m(xo, yo + 1);
            if (i == 0 && (j == 0 || j == nx - 1)) {
                set_m(xo - 1, yo - 1);
                set_m(xo + 1, yo + 1);
                if (!is_slave) {
                    set_m(xo - 2, yo - 2);
                    set_m(xo - 1, yo - 2);
                    set_m(xo, yo - 2);
                    set_m(xo - 2, yo - 1);
                    set_m(xo - 2, yo);
                    set_m(xo + 2, yo + 2);
                    set_m(xo + 1, yo + 2);
                    set_m(xo, yo + 2);
                    set_m(xo + 2, yo + 1);
                    set_m(xo + 2, yo);
                }
            } else if (i == ny - 1 && (j == 0 || j == nx - 1)) {
                set_m(xo + 1, yo - 1);
                set_m(xo - 1, yo + 1);
                if (!is_slave) {
                    set_m(xo + 2, yo - 2);
                    set_m(xo + 1, yo - 2);
                    set_m(xo, yo - 2);
                    set_m(xo + 2, yo - 1);
                    set_m(xo + 2, yo);
                    set_m(xo - 2, yo + 2);
                    set_m(xo - 1, yo + 2);
                    set_m(xo, yo + 2);
                    set_m(xo - 2, yo + 1);
                    set_m(xo - 2, yo);
                }
            } else if ((i % 2 == 0 && j % 2 == 0) || (i % 2 == 1 && j % 2 == 1)) {
                set_m(xo - 1, yo - 1);
                set_m(xo + 1, yo + 1);
            } else {
                set_m(xo + 1, yo - 1);
                set_m(xo - 1, yo + 1);
            }
        }
    }
}

void demask_modules(std::vector<uint8_t> &raw_mod, const std::vector<uint8_t> &dm, int w, int h,
                    int mask_type, int color_num) {
    size_t cnt = 0;
    for (int x = 0; x < w; ++x) {
        for (int y = 0; y < h; ++y) {
            if (dm[static_cast<size_t>(y * w + x)] == 0) {
                if (cnt >= raw_mod.size()) {
                    return;
                }
                int idx = raw_mod[cnt];
                switch (mask_type) {
                case 0:
                    idx ^= (x + y) % color_num;
                    break;
                case 1:
                    idx ^= x % color_num;
                    break;
                case 2:
                    idx ^= y % color_num;
                    break;
                case 3:
                    idx ^= (x / 2 + y / 3) % color_num;
                    break;
                case 4:
                    idx ^= (x / 3 + y / 2) % color_num;
                    break;
                case 5:
                    idx ^= ((x + y) / 2 + (x + y) / 3) % color_num;
                    break;
                case 6:
                    idx ^= ((x * x * y) % 7 + (2 * x * x + 2 * y) % 19) % color_num;
                    break;
                case 7:
                    idx ^= ((x * y * y) % 5 + (2 * x + y * y) % 13) % color_num;
                    break;
                default:
                    break;
                }
                raw_mod[cnt++] = static_cast<uint8_t>(idx);
            }
        }
    }
}

bool decode_jab_bitstream(const std::vector<uint8_t> &bits, std::vector<uint8_t> &out_payload,
                          std::string &out_text) {
    out_payload.clear();
    out_text.clear();

    enum Mode {
        Upper = 0,
        Lower = 1,
        Numeric = 2,
        Punct = 3,
        Mixed = 4,
        Alnum = 5,
        Byte = 6,
        None = -1
    };
    static constexpr int kCharBits[7] = {5, 5, 4, 4, 5, 6, 8};

    Mode mode = Upper;
    Mode pre = None;
    size_t idx = 0;

    auto read_u = [&](int len, uint32_t &v) -> bool {
        if (idx + static_cast<size_t>(len) > bits.size()) {
            return false;
        }
        v = 0;
        for (int i = 0; i < len; ++i) {
            v = (v << 1) | (bits[idx++] & 1u);
        }
        return true;
    };

    bool eom = false;
    while (!eom && idx < bits.size()) {
        if (mode == Byte) {
            uint32_t len4 = 0;
            if (!read_u(4, len4)) {
                return false;
            }
            uint32_t byte_len = len4;
            if (len4 == 0) {
                uint32_t ext13 = 0;
                if (!read_u(13, ext13)) {
                    return false;
                }
                byte_len = ext13 + 16u;
            }
            for (uint32_t i = 0; i < byte_len; ++i) {
                uint32_t b = 0;
                if (!read_u(8, b)) {
                    return false;
                }
                out_payload.push_back(static_cast<uint8_t>(b));
            }
            mode = (pre == None) ? Upper : pre;
            continue;
        }

        uint32_t v = 0;
        if (!read_u(kCharBits[static_cast<int>(mode)], v)) {
            break;
        }
        switch (mode) {
        case Upper:
            if (v <= 26) {
                out_payload.push_back(kDecUpper[v]);
                if (pre != None) {
                    mode = pre;
                }
            } else if (v == 27) {
                mode = Punct;
                pre = Upper;
            } else if (v == 28) {
                mode = Lower;
                pre = None;
            } else if (v == 29) {
                mode = Numeric;
                pre = None;
            } else if (v == 30) {
                mode = Alnum;
                pre = None;
            } else {
                uint32_t s = 0;
                if (!read_u(2, s)) {
                    eom = true;
                    break;
                }
                if (s == 0) {
                    mode = Byte;
                    pre = Upper;
                } else if (s == 1) {
                    mode = Mixed;
                    pre = Upper;
                } else if (s == 2) {
                    return false; // ECI unsupported
                } else {
                    eom = true;
                }
            }
            break;
        case Lower:
            if (v <= 26) {
                out_payload.push_back(kDecLower[v]);
                if (pre != None) {
                    mode = pre;
                }
            } else if (v == 27) {
                mode = Punct;
                pre = Lower;
            } else if (v == 28) {
                mode = Upper;
                pre = Lower;
            } else if (v == 29) {
                mode = Numeric;
                pre = None;
            } else if (v == 30) {
                mode = Alnum;
                pre = None;
            } else {
                uint32_t s = 0;
                if (!read_u(2, s)) {
                    eom = true;
                    break;
                }
                if (s == 0) {
                    mode = Byte;
                    pre = Lower;
                } else if (s == 1) {
                    mode = Mixed;
                    pre = Lower;
                } else if (s == 2) {
                    mode = Upper;
                    pre = None;
                } else {
                    return false; // FNC1
                }
            }
            break;
        case Numeric:
            if (v <= 12) {
                out_payload.push_back(kDecNumeric[v]);
                if (pre != None) {
                    mode = pre;
                }
            } else if (v == 13) {
                mode = Punct;
                pre = Numeric;
            } else if (v == 14) {
                mode = Upper;
                pre = None;
            } else {
                uint32_t s = 0;
                if (!read_u(2, s)) {
                    eom = true;
                    break;
                }
                if (s == 0) {
                    mode = Byte;
                    pre = Numeric;
                } else if (s == 1) {
                    mode = Mixed;
                    pre = Numeric;
                } else if (s == 2) {
                    mode = Upper;
                    pre = Numeric;
                } else {
                    mode = Lower;
                    pre = None;
                }
            }
            break;
        case Punct:
            if (v <= 15) {
                out_payload.push_back(kDecPunct[v]);
                mode = (pre == None) ? Upper : pre;
            } else {
                return false;
            }
            break;
        case Mixed:
            if (v == 19) {
                out_payload.push_back(10);
                out_payload.push_back(13);
            } else if (v == 20) {
                out_payload.push_back(',');
                out_payload.push_back(' ');
            } else if (v == 21) {
                out_payload.push_back('.');
                out_payload.push_back(' ');
            } else if (v == 22) {
                out_payload.push_back(':');
                out_payload.push_back(' ');
            } else if (v < 32 && kDecMixed[v] != 0) {
                out_payload.push_back(kDecMixed[v]);
            } else {
                return false;
            }
            mode = (pre == None) ? Upper : pre;
            break;
        case Alnum:
            if (v <= 62) {
                out_payload.push_back(kDecAlnum[v]);
                if (pre != None) {
                    mode = pre;
                }
            } else {
                uint32_t s = 0;
                if (!read_u(2, s)) {
                    eom = true;
                    break;
                }
                if (s == 0) {
                    mode = Byte;
                    pre = Alnum;
                } else if (s == 1) {
                    mode = Mixed;
                    pre = Alnum;
                } else if (s == 2) {
                    mode = Punct;
                    pre = Alnum;
                } else {
                    mode = Upper;
                    pre = None;
                }
            }
            break;
        default:
            return false;
        }
    }

    if (out_payload.empty()) {
        return false;
    }
    out_text.assign(reinterpret_cast<const char *>(out_payload.data()), out_payload.size());
    return true;
}

struct SymbolGrid {
    int mw = 0;
    int mh = 0;
    std::vector<Rgb> px;

    const Rgb &at(int x, int y) const { return px[static_cast<size_t>(y * mw + x)]; }
};

bool decode_master_grid(const SymbolGrid &grid, std::vector<uint8_t> &out_bits, int &out_nc,
                        int &out_mask, int &out_wc, int &out_wr, uint8_t &out_docked_pos,
                        std::array<std::array<int, 4>, 4> &out_slave_meta) {
    const int mw = grid.mw;
    const int mh = grid.mh;
    if (mw < 21 || mh < 21 || ((mw - 17) % 4) != 0 || ((mh - 17) % 4) != 0) {
        return false;
    }

    std::vector<uint8_t> dm(static_cast<size_t>(mw * mh), 0);
    int x = 6, y = 1, mcnt = 0;

    // Metadata Part I: 4 modules -> 6 bits Nc
    uint8_t mc[4] = {0, 0, 0, 0};
    bool default_mode = false;
    for (int i = 0; i < 4; ++i) {
        const uint8_t rgb = decode_module_nc(grid.at(x, y));
        if (rgb != 0 && rgb != 3 && rgb != 6) {
            default_mode = true;
            break;
        }
        mc[i] = rgb;
        dm[static_cast<size_t>(y * mw + x)] = 1;
        ++mcnt;
        next_master_meta_module(mh, mw, mcnt, x, y);
    }

    int nc = 2;
    if (!default_mode) {
        const uint8_t b0 = decode_nc_pair(mc[0], mc[1]);
        const uint8_t b1 = decode_nc_pair(mc[2], mc[3]);
        if (b0 > 7 || b1 > 7) {
            default_mode = true;
        } else {
            std::vector<uint8_t> p1(6, 0);
            for (int i = 0; i < 3; ++i) {
                p1[static_cast<size_t>(i)] = (b0 >> (2 - i)) & 1u;
                p1[static_cast<size_t>(3 + i)] = (b1 >> (2 - i)) & 1u;
            }
            if (decode_ldpc_hd(p1, 6, 3, 0) <= 0) {
                return false;
            }
            nc = (p1[0] << 2) | (p1[1] << 1) | p1[2];
        }
    }
    if (default_mode) {
        x = 6;
        y = 1;
        mcnt = 0;
        std::fill(dm.begin(), dm.end(), 0);
        nc = 2;
    }

    const int color_num = 1 << (nc + 1);
    const int bits_per_mod = nc + 1;
    if (color_num < 4 || color_num > 64) {
        return false; // 4..64 color modes supported natively
    }

    std::vector<Rgb> pal(static_cast<size_t>(color_num * 4));
    const int fp_coords[4][2][2] = {
        {{3, 3}, {4, 3}},
        {{mw - 4, 3}, {mw - 5, 3}},
        {{mw - 4, mh - 4}, {mw - 5, mh - 4}},
        {{3, mh - 4}, {4, mh - 4}},
    };
    for (int i = 0; i < 4; ++i) {
        pal[static_cast<size_t>(i * color_num + (kMasterPaletteIdx[i][0] % color_num))] =
            grid.at(fp_coords[i][0][0], fp_coords[i][0][1]);
        pal[static_cast<size_t>(i * color_num + (kMasterPaletteIdx[i][1] % color_num))] =
            grid.at(fp_coords[i][1][0], fp_coords[i][1][1]);
    }
    for (int cc = 2; cc < color_num; ++cc) {
        for (int p = 0; p < 4; ++p) {
            pal[static_cast<size_t>(p * color_num + (kMasterPaletteIdx[p][cc] % color_num))] =
                grid.at(x, y);
            dm[static_cast<size_t>(y * mw + x)] = 1;
            ++mcnt;
            next_master_meta_module(mh, mw, mcnt, x, y);
        }
    }

    std::vector<std::array<float, 3>> norm_pal(pal.size());
    for (size_t i = 0; i < pal.size(); ++i) {
        const uint8_t mx = std::max({pal[i].r, pal[i].g, pal[i].b});
        if (mx > 0) {
            norm_pal[i][0] = static_cast<float>(pal[i].r) / static_cast<float>(mx);
            norm_pal[i][1] = static_cast<float>(pal[i].g) / static_cast<float>(mx);
            norm_pal[i][2] = static_cast<float>(pal[i].b) / static_cast<float>(mx);
        } else {
            norm_pal[i] = {0.0f, 0.0f, 0.0f};
        }
    }
    std::array<std::array<float, 3>, 4> ths{};
    compute_palette_thresholds(pal, color_num, ths);

    int wc = 4, wr = 9, mask = 7;
    if (!default_mode) {
        std::vector<uint8_t> p2(38, 0);
        int bit_cnt = 0;
        while (bit_cnt < 38) {
            const uint8_t val =
                decode_module_hd(grid.at(x, y), x, y, mw, mh, pal, norm_pal, color_num, ths);
            for (int b = 0; b < bits_per_mod && bit_cnt < 38; ++b) {
                p2[static_cast<size_t>(bit_cnt++)] = (val >> (bits_per_mod - 1 - b)) & 1u;
            }
            dm[static_cast<size_t>(y * mw + x)] = 1;
            ++mcnt;
            next_master_meta_module(mh, mw, mcnt, x, y);
        }
        if (decode_ldpc_hd(p2, 38, 4, 0) <= 0) {
            return false;
        }
        int vx = 0, vy = 0, e0 = 0, e1 = 0;
        for (int i = 0; i < 5; ++i) {
            vx = (vx << 1) | p2[static_cast<size_t>(i)];
            vy = (vy << 1) | p2[static_cast<size_t>(5 + i)];
        }
        if ((vx + 1) * 4 + 17 != mw || (vy + 1) * 4 + 17 != mh) {
            return false;
        }
        for (int i = 0; i < 3; ++i) {
            e0 = (e0 << 1) | p2[static_cast<size_t>(10 + i)];
            e1 = (e1 << 1) | p2[static_cast<size_t>(13 + i)];
        }
        wc = e0 + 3;
        wr = e1 + 4;
        if (wc >= wr) {
            return false;
        }
        mask = (p2[16] << 2) | (p2[17] << 1) | p2[18];
    }

    fill_data_map(dm, mw, mh, 0);

    std::vector<uint8_t> raw_mod;
    raw_mod.reserve(static_cast<size_t>(mw * mh));
    for (int cx = 0; cx < mw; ++cx) {
        for (int cy = 0; cy < mh; ++cy) {
            if (dm[static_cast<size_t>(cy * mw + cx)] == 0) {
                raw_mod.push_back(decode_module_hd(grid.at(cx, cy), cx, cy, mw, mh, pal, norm_pal,
                                                   color_num, ths));
            }
        }
    }
    demask_modules(raw_mod, dm, mw, mh, mask, color_num);

    std::vector<uint8_t> raw_bits;
    raw_bits.reserve(raw_mod.size() * static_cast<size_t>(bits_per_mod));
    for (uint8_t v : raw_mod) {
        for (int b = bits_per_mod - 1; b >= 0; --b) {
            raw_bits.push_back((v >> b) & 1u);
        }
    }
    const int Pg = (static_cast<int>(raw_bits.size()) / wr) * wr;
    if (Pg <= 0) {
        return false;
    }
    raw_bits.resize(static_cast<size_t>(Pg));
    deinterleave_bits(raw_bits);

    const int Pn = decode_ldpc_hd(raw_bits, Pg, wc, wr);
    if (Pn <= 0 || Pn > Pg) {
        return false;
    }

    int mo = Pn - 1;
    while (mo >= 0 && raw_bits[static_cast<size_t>(mo)] == 0) {
        --mo;
    }
    if (mo <= 4) {
        return false;
    }
    --mo; // Skip leading flag bit 1

    uint8_t docked = 0;
    for (int i = 0; i < 4; ++i) {
        if (mo < 0) {
            return false;
        }
        docked = static_cast<uint8_t>((docked << 1) | raw_bits[static_cast<size_t>(mo--)]);
    }
    out_docked_pos = docked;
    for (int i = 0; i < 4; ++i) {
        out_slave_meta[static_cast<size_t>(i)] = {(mw - 17) / 4, (mh - 17) / 4, wc, wr};
        if (docked & (0x08u >> i)) {
            if (mo < 1) {
                return false;
            }
            const int ss = raw_bits[static_cast<size_t>(mo--)];
            const int se = raw_bits[static_cast<size_t>(mo--)];
            if (ss) {
                if (mo < 4) {
                    return false;
                }
                int sv = 0;
                for (int k = 0; k < 5; ++k) {
                    sv = (sv << 1) | raw_bits[static_cast<size_t>(mo--)];
                }
                if (i == 2 || i == 3) {
                    out_slave_meta[static_cast<size_t>(i)][0] = sv + 1;
                } else {
                    out_slave_meta[static_cast<size_t>(i)][1] = sv + 1;
                }
            }
            if (se) {
                if (mo < 5) {
                    return false;
                }
                int swc = 0, swr = 0;
                for (int k = 0; k < 3; ++k) {
                    swc = (swc << 1) | raw_bits[static_cast<size_t>(mo--)];
                }
                for (int k = 0; k < 3; ++k) {
                    swr = (swr << 1) | raw_bits[static_cast<size_t>(mo--)];
                }
                out_slave_meta[static_cast<size_t>(i)][2] = swc + 3;
                out_slave_meta[static_cast<size_t>(i)][3] = swr + 4;
                if (out_slave_meta[static_cast<size_t>(i)][2] >=
                    out_slave_meta[static_cast<size_t>(i)][3]) {
                    return false;
                }
            }
        }
    }

    out_nc = nc;
    out_mask = mask;
    out_wc = wc;
    out_wr = wr;
    out_bits.assign(raw_bits.begin(), raw_bits.begin() + (mo + 1));
    return true;
}

bool decode_slave_grid(const SymbolGrid &grid, int nc, int mask, int wc, int wr, int host_pos,
                       std::vector<uint8_t> &out_bits) {
    const int mw = grid.mw;
    const int mh = grid.mh;
    if (mw < 21 || mh < 21 || ((mw - 17) % 4) != 0 || ((mh - 17) % 4) != 0) {
        return false;
    }
    const int color_num = 1 << (nc + 1);
    const int bits_per_mod = nc + 1;
    std::vector<uint8_t> dm(static_cast<size_t>(mw * mh), 0);
    std::vector<Rgb> pal(static_cast<size_t>(color_num * 4));
    const int fp_coords[4][2][2] = {
        {{3, 3}, {4, 3}},
        {{mw - 4, 3}, {mw - 5, 3}},
        {{mw - 4, mh - 4}, {mw - 5, mh - 4}},
        {{3, mh - 4}, {4, mh - 4}},
    };
    for (int i = 0; i < 4; ++i) {
        pal[static_cast<size_t>(i * color_num + (kSlavePaletteIdx[0] % color_num))] =
            grid.at(fp_coords[i][0][0], fp_coords[i][0][1]);
        pal[static_cast<size_t>(i * color_num + (kSlavePaletteIdx[1] % color_num))] =
            grid.at(fp_coords[i][1][0], fp_coords[i][1][1]);
    }
    for (int cc = 2; cc < color_num; ++cc) {
        const int sx = kSlavePalettePos[cc - 2][0];
        const int sy = kSlavePalettePos[cc - 2][1];
        const int coords[4][2] = {
            {sx, sy}, {mw - 1 - sy, sx}, {mw - 1 - sx, mh - 1 - sy}, {sy, mh - 1 - sx}};
        for (int p = 0; p < 4; ++p) {
            pal[static_cast<size_t>(p * color_num + (kSlavePaletteIdx[cc] % color_num))] =
                grid.at(coords[p][0], coords[p][1]);
            dm[static_cast<size_t>(coords[p][1] * mw + coords[p][0])] = 1;
        }
    }

    std::vector<std::array<float, 3>> norm_pal(pal.size());
    for (size_t i = 0; i < pal.size(); ++i) {
        const uint8_t mx = std::max({pal[i].r, pal[i].g, pal[i].b});
        if (mx > 0) {
            norm_pal[i] = {static_cast<float>(pal[i].r) / mx, static_cast<float>(pal[i].g) / mx,
                           static_cast<float>(pal[i].b) / mx};
        }
    }
    std::array<std::array<float, 3>, 4> ths{};
    compute_palette_thresholds(pal, color_num, ths);

    fill_data_map(dm, mw, mh, 1);
    std::vector<uint8_t> raw_mod;
    for (int cx = 0; cx < mw; ++cx) {
        for (int cy = 0; cy < mh; ++cy) {
            if (dm[static_cast<size_t>(cy * mw + cx)] == 0) {
                raw_mod.push_back(decode_module_hd(grid.at(cx, cy), cx, cy, mw, mh, pal, norm_pal,
                                                   color_num, ths));
            }
        }
    }
    demask_modules(raw_mod, dm, mw, mh, mask, color_num);
    std::vector<uint8_t> raw_bits;
    raw_bits.reserve(raw_mod.size() * static_cast<size_t>(bits_per_mod));
    for (uint8_t v : raw_mod) {
        for (int b = bits_per_mod - 1; b >= 0; --b) {
            raw_bits.push_back((v >> b) & 1u);
        }
    }
    const int Pg = (static_cast<int>(raw_bits.size()) / wr) * wr;
    if (Pg <= 0) {
        return false;
    }
    raw_bits.resize(static_cast<size_t>(Pg));
    deinterleave_bits(raw_bits);
    const int Pn = decode_ldpc_hd(raw_bits, Pg, wc, wr);
    if (Pn <= 0) {
        return false;
    }
    int mo = Pn - 1;
    while (mo >= 0 && raw_bits[static_cast<size_t>(mo)] == 0) {
        --mo;
    }
    if (mo <= 3) {
        return false;
    }
    --mo; // flag bit
    for (int i = 0; i < 4; ++i) {
        if (i != host_pos && mo >= 0) {
            --mo; // docked position bits (3 bits)
        }
    }
    out_bits.assign(raw_bits.begin(), raw_bits.begin() + (mo + 1));
    return true;
}

bool is_close_to_bg(const Rgb &c, const Rgb &bg) {
    const int lum_bg = (bg.r + bg.g + bg.b) / 3;
    if (lum_bg > 150) {
        return std::abs(static_cast<int>(c.r) - static_cast<int>(bg.r)) < 32 &&
               std::abs(static_cast<int>(c.g) - static_cast<int>(bg.g)) < 32 &&
               std::abs(static_cast<int>(c.b) - static_cast<int>(bg.b)) < 32;
    }
    return c.r > 215 && c.g > 215 && c.b > 215;
}

void add_unique_jab(std::vector<DecodedSymbol> &out, DecodedSymbol sym) {
    for (const auto &e : out) {
        if (e.format == sym.format && e.text == sym.text && e.payload == sym.payload) {
            return;
        }
    }
    out.push_back(std::move(sym));
}

} // namespace

void decode_jabcode_from_image(const uint8_t *pixels, int32_t width, int32_t height,
                               int32_t row_stride, barcode_pixel_format_t pixel_format,
                               std::vector<DecodedSymbol> &out_symbols) {
    if (!pixels || width < 21 || height < 21 || channels_for_format(pixel_format) == 0) {
        return;
    }

    const Rgb tl = read_rgb(pixels, width, height, row_stride, pixel_format, 0, 0);
    const Rgb tr = read_rgb(pixels, width, height, row_stride, pixel_format, width - 1, 0);
    const Rgb bl = read_rgb(pixels, width, height, row_stride, pixel_format, 0, height - 1);
    const Rgb br = read_rgb(pixels, width, height, row_stride, pixel_format, width - 1, height - 1);
    const Rgb bg{
        static_cast<uint8_t>((tl.r + tr.r + bl.r + br.r) / 4),
        static_cast<uint8_t>((tl.g + tr.g + bl.g + br.g) / 4),
        static_cast<uint8_t>((tl.b + tr.b + bl.b + br.b) / 4),
    };

    int x0 = width, y0 = height, x1 = -1, y1 = -1;
    int q_tl_x = 0, q_tl_y = 0, q_tr_x = 0, q_tr_y = 0, q_br_x = 0, q_br_y = 0, q_bl_x = 0,
        q_bl_y = 0;
    int min_sum = std::numeric_limits<int>::max(), max_sum = std::numeric_limits<int>::min();
    int max_diff = std::numeric_limits<int>::min(), min_diff = std::numeric_limits<int>::max();
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (!is_close_to_bg(read_rgb(pixels, width, height, row_stride, pixel_format, x, y),
                                bg)) {
                x0 = std::min(x0, x);
                x1 = std::max(x1, x);
                y0 = std::min(y0, y);
                y1 = std::max(y1, y);
                const int s = x + y;
                const int d = x - y;
                if (s < min_sum) {
                    min_sum = s;
                    q_tl_x = x;
                    q_tl_y = y;
                }
                if (s > max_sum) {
                    max_sum = s;
                    q_br_x = x;
                    q_br_y = y;
                }
                if (d > max_diff) {
                    max_diff = d;
                    q_tr_x = x;
                    q_tr_y = y;
                }
                if (d < min_diff) {
                    min_diff = d;
                    q_bl_x = x;
                    q_bl_y = y;
                }
            }
        }
    }
    if (x1 <= x0 || y1 <= y0) {
        return;
    }
    const int bw = x1 - x0 + 1;
    const int bh = y1 - y0 + 1;
    if (bw < 21 || bh < 21) {
        return;
    }

    auto try_bbox = [&](int deg, float mx, float my, int mw, int mh, int rx0, int ry0) -> bool {
        if (mw < 21 || mh < 21 || ((mw - 17) % 4) != 0 || ((mh - 17) % 4) != 0) {
            return false;
        }
        SymbolGrid grid;
        grid.mw = mw;
        grid.mh = mh;
        grid.px.resize(static_cast<size_t>(mw * mh));
        for (int r = 0; r < mh; ++r) {
            for (int c = 0; c < mw; ++c) {
                float sx = 0.0f, sy = 0.0f;
                if (deg == 0) {
                    sx = static_cast<float>(rx0) + (static_cast<float>(c) + 0.5f) * mx;
                    sy = static_cast<float>(ry0) + (static_cast<float>(r) + 0.5f) * my;
                } else if (deg == 90) {
                    sx = static_cast<float>(rx0 + (mw - 1 - r) * mx + 0.5f * mx);
                    sy = static_cast<float>(ry0 + c * my + 0.5f * my);
                } else if (deg == 180) {
                    sx = static_cast<float>(rx0) + (static_cast<float>(mw - 1 - c) + 0.5f) * mx;
                    sy = static_cast<float>(ry0) + (static_cast<float>(mh - 1 - r) + 0.5f) * my;
                } else {
                    sx = static_cast<float>(rx0 + r * mx + 0.5f * mx);
                    sy = static_cast<float>(ry0 + (mh - 1 - c) * my + 0.5f * my);
                }
                grid.px[static_cast<size_t>(r * mw + c)] =
                    read_rgb(pixels, width, height, row_stride, pixel_format,
                             static_cast<int>(std::lround(sx)), static_cast<int>(std::lround(sy)));
            }
        }

        // Verify corner finder cores quickly: (3,3) dark, (mw-4,3) dark, (mw-4,mh-4) yellow,
        // (3,mh-4) cyan
        const Rgb f0 = grid.at(3, 3);
        const Rgb f1 = grid.at(mw - 4, 3);
        const Rgb f2 = grid.at(mw - 4, mh - 4);
        const Rgb f3 = grid.at(3, mh - 4);
        if (f0.r > 130 || f0.g > 130 || f0.b > 130 || f1.r > 130 || f1.g > 130 || f1.b > 130) {
            return false;
        }
        if (f2.r < 120 || f2.g < 120 || f2.b > f2.r - 40 || f3.g < 120 || f3.b < 120 ||
            f3.r > f3.b - 40) {
            return false;
        }

        std::vector<uint8_t> master_bits;
        int nc = 0, mask = 0, wc = 0, wr = 0;
        uint8_t docked = 0;
        std::array<std::array<int, 4>, 4> slave_meta{};
        if (!decode_master_grid(grid, master_bits, nc, mask, wc, wr, docked, slave_meta)) {
            return false;
        }

        std::vector<uint8_t> all_bits = std::move(master_bits);
        // Decode docked secondary symbols (if present at docked positions 0..3)
        // Positions: 0=top (host_pos=1), 1=bottom (host_pos=0), 2=left (host_pos=3), 3=right
        // (host_pos=2)
        if (docked != 0) {
            static constexpr int kHostOpp[4] = {1, 0, 3, 2};
            for (int pos = 0; pos < 4; ++pos) {
                if (!(docked & (0x08u >> pos))) {
                    continue;
                }
                const int smw = slave_meta[static_cast<size_t>(pos)][0] * 4 + 17;
                const int smh = slave_meta[static_cast<size_t>(pos)][1] * 4 + 17;
                const int off_x = (pos == 2) ? -smw : ((pos == 3) ? mw : 0);
                const int off_y = (pos == 0) ? -smh : ((pos == 1) ? mh : 0);
                SymbolGrid sg;
                sg.mw = smw;
                sg.mh = smh;
                sg.px.resize(static_cast<size_t>(smw * smh));
                for (int r = 0; r < smh; ++r) {
                    for (int c = 0; c < smw; ++c) {
                        const int gc = c + off_x;
                        const int gr = r + off_y;
                        float sx = 0.0f, sy = 0.0f;
                        if (deg == 0) {
                            sx = static_cast<float>(rx0) + (static_cast<float>(gc) + 0.5f) * mx;
                            sy = static_cast<float>(ry0) + (static_cast<float>(gr) + 0.5f) * my;
                        } else if (deg == 90) {
                            sx = static_cast<float>(rx0) +
                                 (static_cast<float>(mw - 1 - gr) + 0.5f) * mx;
                            sy = static_cast<float>(ry0) + (static_cast<float>(gc) + 0.5f) * my;
                        } else if (deg == 180) {
                            sx = static_cast<float>(rx0) +
                                 (static_cast<float>(mw - 1 - gc) + 0.5f) * mx;
                            sy = static_cast<float>(ry0) +
                                 (static_cast<float>(mh - 1 - gr) + 0.5f) * my;
                        } else {
                            sx = static_cast<float>(rx0) + (static_cast<float>(gr) + 0.5f) * mx;
                            sy = static_cast<float>(ry0) +
                                 (static_cast<float>(mh - 1 - gc) + 0.5f) * my;
                        }
                        sg.px[static_cast<size_t>(r * smw + c)] = read_rgb(
                            pixels, width, height, row_stride, pixel_format,
                            static_cast<int>(std::lround(sx)), static_cast<int>(std::lround(sy)));
                    }
                }
                std::vector<uint8_t> sbits;
                if (decode_slave_grid(sg, nc, mask, slave_meta[static_cast<size_t>(pos)][2],
                                      slave_meta[static_cast<size_t>(pos)][3], kHostOpp[pos],
                                      sbits)) {
                    all_bits.insert(all_bits.end(), sbits.begin(), sbits.end());
                } else {
                    return false;
                }
            }
        }

        std::vector<uint8_t> payload;
        std::string text;
        if (!decode_jab_bitstream(all_bits, payload, text)) {
            return false;
        }

        DecodedSymbol sym;
        sym.format = BARCODE_FORMAT_JAB_CODE;
        sym.payload = std::move(payload);
        sym.text = std::move(text);
        sym.decoder_id = "jabcode_native";
        sym.orientation_degrees = deg;
        sym.bounding_box = barcode_rect_t{x0, y0, bw, bh};
        add_unique_jab(out_symbols, std::move(sym));
        return true;
    };

    // 1. Axis-aligned / 90-180-270 rotated bounding-box search (single symbol and docked 2-symbol)
    for (int vx = 1; vx <= 12; ++vx) {
        const int mw = vx * 4 + 17;
        const float m_from_w = static_cast<float>(bw) / static_cast<float>(mw);
        const float m_from_h = static_cast<float>(bh) / static_cast<float>(mw);
        // Single symbol (approx square or rect)
        if (m_from_w >= 1.5f) {
            const int vy_est = std::clamp(
                static_cast<int>(std::lround((static_cast<float>(bh) / m_from_w - 17.0f) / 4.0f)),
                1, 12);
            for (int vy : {vy_est, vx}) {
                const int mh = vy * 4 + 17;
                const float my = static_cast<float>(bh) / static_cast<float>(mh);
                if (std::abs(m_from_w - my) <= std::max(0.8f, 0.2f * m_from_w)) {
                    for (int deg : {0, 90, 180, 270}) {
                        if (try_bbox(deg, m_from_w, my, mw, mh, x0, y0)) {
                            return;
                        }
                    }
                }
            }
        }
        // Horizontally docked (width > height, height sets module size)
        if (bw > bh * 6 / 5 && m_from_h >= 1.5f) {
            const int m_px = static_cast<int>(std::lround(static_cast<float>(mw) * m_from_h));
            for (int rx : {x0, x1 + 1 - m_px}) {
                if (rx >= x0 && rx + m_px <= x1 + 1) {
                    for (int deg : {0, 180}) {
                        if (try_bbox(deg, m_from_h, m_from_h, mw, mw, rx, y0)) {
                            return;
                        }
                    }
                }
            }
        }
        // Vertically docked (height > width, width sets module size)
        if (bh > bw * 6 / 5 && m_from_w >= 1.5f) {
            const int m_px = static_cast<int>(std::lround(static_cast<float>(mw) * m_from_w));
            for (int ry : {y0, y1 + 1 - m_px}) {
                if (ry >= y0 && ry + m_px <= y1 + 1) {
                    for (int deg : {90, 270}) {
                        if (try_bbox(deg, m_from_w, m_from_w, mw, mw, x0, ry)) {
                            return;
                        }
                    }
                }
            }
        }
    }

    // 2. Perspective quad fallback for rotated / slightly warped symbols.
    const float qlen =
        std::hypot(static_cast<float>(q_tr_x - q_tl_x), static_cast<float>(q_tr_y - q_tl_y));
    const float qlen_v =
        std::hypot(static_cast<float>(q_bl_x - q_tl_x), static_cast<float>(q_bl_y - q_tl_y));
    if (qlen >= 21.0f && qlen_v >= 21.0f) {
        const float qc_x[4] = {static_cast<float>(q_tl_x), static_cast<float>(q_tr_x),
                               static_cast<float>(q_br_x), static_cast<float>(q_bl_x)};
        const float qc_y[4] = {static_cast<float>(q_tl_y), static_cast<float>(q_tr_y),
                               static_cast<float>(q_br_y), static_cast<float>(q_bl_y)};
        for (int vx = 1; vx <= 8; ++vx) {
            const int mw = vx * 4 + 17;
            if (qlen / static_cast<float>(mw) < 1.5f) {
                continue;
            }
            for (int rot = 0; rot < 4; ++rot) {
                const float x0d = qc_x[rot], y0d = qc_y[rot];
                const float x1d = qc_x[(rot + 1) & 3], y1d = qc_y[(rot + 1) & 3];
                const float x2d = qc_x[(rot + 2) & 3], y2d = qc_y[(rot + 2) & 3];
                const float x3d = qc_x[(rot + 3) & 3], y3d = qc_y[(rot + 3) & 3];
                const PerspectiveTransform pt = PerspectiveTransform::quad_to_quad(
                    Point2f{0.0f, 0.0f}, Point2f{static_cast<float>(mw), 0.0f},
                    Point2f{static_cast<float>(mw), static_cast<float>(mw)},
                    Point2f{0.0f, static_cast<float>(mw)}, Point2f{x0d, y0d}, Point2f{x1d, y1d},
                    Point2f{x2d, y2d}, Point2f{x3d, y3d});
                if (!pt.valid) {
                    continue;
                }
                SymbolGrid grid;
                grid.mw = mw;
                grid.mh = mw;
                grid.px.resize(static_cast<size_t>(mw * mw));
                for (int r = 0; r < mw; ++r) {
                    for (int c = 0; c < mw; ++c) {
                        const Point2f dst = pt.transform(static_cast<float>(c) + 0.5f,
                                                         static_cast<float>(r) + 0.5f);
                        grid.px[static_cast<size_t>(r * mw + c)] =
                            read_rgb(pixels, width, height, row_stride, pixel_format,
                                     static_cast<int>(std::lround(dst.x)),
                                     static_cast<int>(std::lround(dst.y)));
                    }
                }
                std::vector<uint8_t> master_bits;
                int nc = 0, mask = 0, wc = 0, wr = 0;
                uint8_t docked = 0;
                std::array<std::array<int, 4>, 4> slave_meta{};
                if (decode_master_grid(grid, master_bits, nc, mask, wc, wr, docked, slave_meta) &&
                    docked == 0) {
                    std::vector<uint8_t> payload;
                    std::string text;
                    if (decode_jab_bitstream(master_bits, payload, text)) {
                        DecodedSymbol sym;
                        sym.format = BARCODE_FORMAT_JAB_CODE;
                        sym.payload = std::move(payload);
                        sym.text = std::move(text);
                        sym.decoder_id = "jabcode_native";
                        sym.orientation_degrees = rot * 90;
                        sym.bounding_box = barcode_rect_t{x0, y0, bw, bh};
                        add_unique_jab(out_symbols, std::move(sym));
                        return;
                    }
                }
            }
        }
    }
}

} // namespace barcode::twod
