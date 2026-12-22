#include "maxicode_decoder.hpp"

#include "../common/adaptive_threshold.hpp"
#include "../common/gf_rs.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace barcode::twod {
namespace {

constexpr int kGridW = 30;
constexpr int kGridH = 33;

// ISO/IEC 16023 Annex A bit-to-grid mapping (-1/-2/-3 = fixed/orientation/finder cells).
constexpr int16_t kBitGrid[kGridH][kGridW] = {
    {121, 120, 127, 126, 133, 132, 139, 138, 145, 144, 151, 150, 157, 156, 163,
     162, 169, 168, 175, 174, 181, 180, 187, 186, 193, 192, 199, 198, -2,  -2},
    {123, 122, 129, 128, 135, 134, 141, 140, 147, 146, 153, 152, 159, 158, 165,
     164, 171, 170, 177, 176, 183, 182, 189, 188, 195, 194, 201, 200, 816, -3},
    {125, 124, 131, 130, 137, 136, 143, 142, 149, 148, 155, 154, 161, 160, 167,
     166, 173, 172, 179, 178, 185, 184, 191, 190, 197, 196, 203, 202, 818, 817},
    {283, 282, 277, 276, 271, 270, 265, 264, 259, 258, 253, 252, 247, 246, 241,
     240, 235, 234, 229, 228, 223, 222, 217, 216, 211, 210, 205, 204, 819, -3},
    {285, 284, 279, 278, 273, 272, 267, 266, 261, 260, 255, 254, 249, 248, 243,
     242, 237, 236, 231, 230, 225, 224, 219, 218, 213, 212, 207, 206, 821, 820},
    {287, 286, 281, 280, 275, 274, 269, 268, 263, 262, 257, 256, 251, 250, 245,
     244, 239, 238, 233, 232, 227, 226, 221, 220, 215, 214, 209, 208, 822, -3},
    {289, 288, 295, 294, 301, 300, 307, 306, 313, 312, 319, 318, 325, 324, 331,
     330, 337, 336, 343, 342, 349, 348, 355, 354, 361, 360, 367, 366, 824, 823},
    {291, 290, 297, 296, 303, 302, 309, 308, 315, 314, 321, 320, 327, 326, 333,
     332, 339, 338, 345, 344, 351, 350, 357, 356, 363, 362, 369, 368, 825, -3},
    {293, 292, 299, 298, 305, 304, 311, 310, 317, 316, 323, 322, 329, 328, 335,
     334, 341, 340, 347, 346, 353, 352, 359, 358, 365, 364, 371, 370, 827, 826},
    {409, 408, 403, 402, 397, 396, 391, 390, 79,  78,  -2,  -2,  13,  12,  37,
     36,  2,   -1,  44,  43,  109, 108, 385, 384, 379, 378, 373, 372, 828, -3},
    {411, 410, 405, 404, 399, 398, 393, 392, 81,  80,  40,  -2,  15,  14,  39,
     38,  3,   -1,  -1,  45,  111, 110, 387, 386, 381, 380, 375, 374, 830, 829},
    {413, 412, 407, 406, 401, 400, 395, 394, 83,  82,  41,  -3,  -3,  -3,  -3,
     -3,  5,   4,   47,  46,  113, 112, 389, 388, 383, 382, 377, 376, 831, -3},
    {415, 414, 421, 420, 427, 426, 103, 102, 55,  54,  16,  -3,  -3,  -3,  -3,
     -3,  -3,  -3,  20,  19,  85,  84,  433, 432, 439, 438, 445, 444, 833, 832},
    {417, 416, 423, 422, 429, 428, 105, 104, 57,  56,  -3,  -3,  -3,  -3,  -3,
     -3,  -3,  -3,  22,  21,  87,  86,  435, 434, 441, 440, 447, 446, 834, -3},
    {419, 418, 425, 424, 431, 430, 107, 106, 59,  58,  -3,  -3,  -3,  -3,  -3,
     -3,  -3,  -3,  -3,  23,  89,  88,  437, 436, 443, 442, 449, 448, 836, 835},
    {481, 480, 475, 474, 469, 468, 48, -2,  30,  -3,  -3,  -3,  -3,  -3,  -3,
     -3,  -3,  -3,  -3,  0,   53,  52, 463, 462, 457, 456, 451, 450, 837, -3},
    {483, 482, 477, 476, 471, 470, 49, -1,  -2,  -3,  -3,  -3,  -3,  -3,  -3,
     -3,  -3,  -3,  -3,  -3,  -2,  -1, 465, 464, 459, 458, 453, 452, 839, 838},
    {485, 484, 479, 478, 473, 472, 51, 50,  31,  -3,  -3,  -3,  -3,  -3,  -3,
     -3,  -3,  -3,  -3,  1,   -2,  42, 467, 466, 461, 460, 455, 454, 840, -3},
    {487, 486, 493, 492, 499, 498, 97, 96,  61,  60,  -3,  -3,  -3,  -3,  -3,
     -3,  -3,  -3,  -3,  26,  91,  90, 505, 504, 511, 510, 517, 516, 842, 841},
    {489, 488, 495, 494, 501, 500, 99, 98,  63,  62,  -3,  -3,  -3,  -3,  -3,
     -3,  -3,  -3,  28,  27,  93,  92, 507, 506, 513, 512, 519, 518, 843, -3},
    {491, 490, 497, 496, 503, 502, 101, 100, 65,  64,  17,  -3,  -3,  -3,  -3,
     -3,  -3,  -3,  18,  29,  95,  94,  509, 508, 515, 514, 521, 520, 845, 844},
    {559, 558, 553, 552, 547, 546, 541, 540, 73,  72,  32,  -3,  -3,  -3,  -3,
     -3,  -3,  10,  67,  66,  115, 114, 535, 534, 529, 528, 523, 522, 846, -3},
    {561, 560, 555, 554, 549, 548, 543, 542, 75,  74,  -2,  -1,  7,   6,   35,
     34,  11,  -2,  69,  68,  117, 116, 537, 536, 531, 530, 525, 524, 848, 847},
    {563, 562, 557, 556, 551, 550, 545, 544, 77,  76,  -2,  33,  9,   8,   25,
     24,  -1,  -2,  71,  70,  119, 118, 539, 538, 533, 532, 527, 526, 849, -3},
    {565, 564, 571, 570, 577, 576, 583, 582, 589, 588, 595, 594, 601, 600, 607,
     606, 613, 612, 619, 618, 625, 624, 631, 630, 637, 636, 643, 642, 851, 850},
    {567, 566, 573, 572, 579, 578, 585, 584, 591, 590, 597, 596, 603, 602, 609,
     608, 615, 614, 621, 620, 627, 626, 633, 632, 639, 638, 645, 644, 852, -3},
    {569, 568, 575, 574, 581, 580, 587, 586, 593, 592, 599, 598, 605, 604, 611,
     610, 617, 616, 623, 622, 629, 628, 635, 634, 641, 640, 647, 646, 854, 853},
    {727, 726, 721, 720, 715, 714, 709, 708, 703, 702, 697, 696, 691, 690, 685,
     684, 679, 678, 673, 672, 667, 666, 661, 660, 655, 654, 649, 648, 855, -3},
    {729, 728, 723, 722, 717, 716, 711, 710, 705, 704, 699, 698, 693, 692, 687,
     686, 681, 680, 675, 674, 669, 668, 663, 662, 657, 656, 651, 650, 857, 856},
    {731, 730, 725, 724, 719, 718, 713, 712, 707, 706, 701, 700, 695, 694, 689,
     688, 683, 682, 677, 676, 671, 670, 665, 664, 659, 658, 653, 652, 858, -3},
    {733, 732, 739, 738, 745, 744, 751, 750, 757, 756, 763, 762, 769, 768, 775,
     774, 781, 780, 787, 786, 793, 792, 799, 798, 805, 804, 811, 810, 860, 859},
    {735, 734, 741, 740, 747, 746, 753, 752, 759, 758, 765, 764, 771, 770, 777,
     776, 783, 782, 789, 788, 795, 794, 801, 800, 807, 806, 813, 812, 861, -3},
    {737, 736, 743, 742, 749, 748, 755, 754, 761, 760, 767, 766, 773, 772, 779,
     778, 785, 784, 791, 790, 797, 796, 803, 802, 809, 808, 815, 814, 863, 862},
};

constexpr int16_t kSh0 = 0x100;
constexpr int16_t kSh1 = 0x101;
constexpr int16_t kSh2 = 0x102;
constexpr int16_t kSh3 = 0x103;
constexpr int16_t kSh4 = 0x104;
constexpr int16_t kTwShA = 0x105;
constexpr int16_t kTrShA = 0x106;
constexpr int16_t kLatA = 0x107;
constexpr int16_t kLatB = 0x108;
constexpr int16_t kLock = 0x109;
constexpr int16_t kEci = 0x10A;
constexpr int16_t kNs = 0x10B;
constexpr int16_t kPad = 0x10C;

constexpr char kFs = 0x1C;
constexpr char kGs = 0x1D;
constexpr char kRs = 0x1E;

// ISO/IEC 16023 Table 1 character sets A-E
constexpr std::array<int16_t, 64> kCharsets[5] = {
    {'\r', 'A',  'B', 'C', 'D', 'E', 'F', 'G',  'H', 'I', 'J', 'K',  'L',  'M',  'N',  'O',
     'P',  'Q',  'R', 'S', 'T', 'U', 'V', 'W',  'X', 'Y', 'Z', kEci, kFs,  kGs,  kRs,  kNs,
     ' ',  kPad, '"', '#', '$', '%', '&', '\'', '(', ')', '*', '+',  ',',  '-',  '.',  '/',
     '0',  '1',  '2', '3', '4', '5', '6', '7',  '8', '9', ':', kSh1, kSh2, kSh3, kSh4, kLatB},
    {'`', 'a',  'b', 'c', 'd', 'e', 'f', 'g',  'h',    'i',    'j',  'k',  'l',  'm',  'n',  'o',
     'p', 'q',  'r', 's', 't', 'u', 'v', 'w',  'x',    'y',    'z',  kEci, kFs,  kGs,  kRs,  kNs,
     '{', kPad, '}', '~', 127, ';', '<', '=',  '>',    '?',    '[',  '\\', ']',  '^',  '_',  ' ',
     ',', '.',  '/', ':', '@', '!', '|', kPad, kTwShA, kTrShA, kPad, kSh0, kSh2, kSh3, kSh4, kLatA},
    {0xC0, 0xC1, 0xC2, 0xC3, 0xC4, 0xC5, 0xC6,  0xC7, 0xC8,  0xC9, 0xCA, 0xCB, 0xCC,
     0xCD, 0xCE, 0xCF, 0xD0, 0xD1, 0xD2, 0xD3,  0xD4, 0xD5,  0xD6, 0xD7, 0xD8, 0xD9,
     0xDA, kEci, kFs,  kGs,  kRs,  kNs,  0xDB,  0xDC, 0xDD,  0xDE, 0xDF, 0xAA, 0xAC,
     0xB1, 0xB2, 0xB3, 0xB5, 0xB9, 0xBA, 0xBC,  0xBD, 0xBE,  0x80, 0x81, 0x82, 0x83,
     0x84, 0x85, 0x86, 0x87, 0x88, 0x89, kLatA, ' ',  kLock, kSh3, kSh4, kLatB},
    {0xE0, 0xE1, 0xE2, 0xE3, 0xE4, 0xE5, 0xE6,  0xE7, 0xE8, 0xE9,  0xEA, 0xEB, 0xEC,
     0xED, 0xEE, 0xEF, 0xF0, 0xF1, 0xF2, 0xF3,  0xF4, 0xF5, 0xF6,  0xF7, 0xF8, 0xF9,
     0xFA, kEci, kFs,  kGs,  kRs,  kNs,  0xFB,  0xFC, 0xFD, 0xFE,  0xFF, 0xA1, 0xA8,
     0xAB, 0xAF, 0xB0, 0xB4, 0xB7, 0xB8, 0xBB,  0xBF, 0x8A, 0x8B,  0x8C, 0x8D, 0x8E,
     0x8F, 0x90, 0x91, 0x92, 0x93, 0x94, kLatA, ' ',  kSh2, kLock, kSh4, kLatB},
    {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06,  0x07, 0x08, 0x09, 0x0A,  0x0B, 0x0C,
     0x0D, 0x0E, 0x0F, 0x10, 0x11, 0x12, 0x13,  0x14, 0x15, 0x16, 0x17,  0x18, 0x19,
     0x1A, kEci, kPad, kPad, 0x1B, kNs,  kFs,   kGs,  kRs,  0x1F, 0x9F,  0xA0, 0xA2,
     0xA3, 0xA4, 0xA5, 0xA6, 0xA7, 0xA9, 0xAD,  0xAE, 0xB6, 0x95, 0x96,  0x97, 0x98,
     0x99, 0x9A, 0x9B, 0x9C, 0x9D, 0x9E, kLatA, ' ',  kSh2, kSh3, kLock, kLatB},
};

bool correct_mc_rs(std::vector<uint8_t> &cw, int start, int data_len, int ec_len, int stride,
                   int offset) {
    const int total = data_len + ec_len;
    std::vector<int> block;
    block.reserve(static_cast<size_t>((total + stride - 1) / stride));
    for (int i = offset; i < total; i += stride) {
        block.push_back(cw[static_cast<size_t>(start + i)]);
    }
    const auto &gf = GfField::aztec_64();
    if (!rs_decode_gf2m(gf, block, ec_len / stride)) {
        return false;
    }
    size_t bi = 0;
    for (int i = offset; i < data_len; i += stride) {
        cw[static_cast<size_t>(start + i)] = static_cast<uint8_t>(block[bi++]);
    }
    return true;
}

int get_bit_1based(const std::vector<uint8_t> &bytes, int bit1) {
    const int b = bit1 - 1;
    return (bytes[static_cast<size_t>(b / 6)] >> (5 - (b % 6))) & 1;
}

uint32_t get_bits_field(const std::vector<uint8_t> &bytes, std::initializer_list<int> positions) {
    uint32_t val = 0;
    for (int pos : positions) {
        val = (val << 1) | static_cast<uint32_t>(get_bit_1based(bytes, pos));
    }
    return val;
}

std::string format_digits(uint32_t val, int width) {
    std::string s = std::to_string(val);
    if (static_cast<int>(s.size()) < width) {
        s.insert(0, static_cast<size_t>(width - static_cast<int>(s.size())), '0');
    } else if (static_cast<int>(s.size()) > width) {
        s.resize(static_cast<size_t>(width));
    }
    return s;
}

bool decode_mc_stream(const std::vector<uint8_t> &bytes, int start, int len,
                      std::vector<uint8_t> &out) {
    int set = 0;
    int last_set = 0;
    int shift = -1;
    for (int i = start; i < start + len; ++i) {
        if (i < 0 || static_cast<size_t>(i) >= bytes.size()) {
            return false;
        }
        const int sym = bytes[static_cast<size_t>(i)] & 0x3Fu;
        const int16_t c = kCharsets[set][sym];
        switch (c) {
        case kLatA:
            set = 0;
            shift = -1;
            break;
        case kLatB:
            set = 1;
            shift = -1;
            break;
        case kSh0:
        case kSh1:
        case kSh2:
        case kSh3:
        case kSh4:
            last_set = set;
            set = c - kSh0;
            shift = 1;
            break;
        case kTwShA:
            last_set = set;
            set = 0;
            shift = 2;
            break;
        case kTrShA:
            last_set = set;
            set = 0;
            shift = 3;
            break;
        case kNs: {
            if (i + 5 >= start + len || static_cast<size_t>(i + 5) >= bytes.size()) {
                return false;
            }
            const uint32_t v = (static_cast<uint32_t>(bytes[static_cast<size_t>(i + 1)]) << 24) |
                               (static_cast<uint32_t>(bytes[static_cast<size_t>(i + 2)]) << 18) |
                               (static_cast<uint32_t>(bytes[static_cast<size_t>(i + 3)]) << 12) |
                               (static_cast<uint32_t>(bytes[static_cast<size_t>(i + 4)]) << 6) |
                               static_cast<uint32_t>(bytes[static_cast<size_t>(i + 5)]);
            const std::string ns = format_digits(v, 9);
            out.insert(out.end(), ns.begin(), ns.end());
            i += 5;
            break;
        }
        case kLock:
            shift = -1;
            break;
        case kEci: {
            if (++i >= start + len) {
                return false;
            }
            const int b1 = bytes[static_cast<size_t>(i)];
            if ((b1 & 0x20) != 0) {
                if (++i >= start + len) {
                    return false;
                }
                if ((b1 & 0x10) != 0) {
                    if (++i >= start + len) {
                        return false;
                    }
                    if ((b1 & 0x08) != 0 && ++i >= start + len) {
                        return false;
                    }
                }
            }
            break;
        }
        case kPad:
            if (i == start) {
                if (++i >= start + len) {
                    return false;
                }
            }
            shift = -1;
            break;
        default:
            out.push_back(static_cast<uint8_t>(c));
            break;
        }
        if (shift-- == 0) {
            set = last_set;
        }
    }
    return true;
}

void add_unique_mc(std::vector<DecodedSymbol> &out, DecodedSymbol sym) {
    for (const auto &e : out) {
        if (e.format == sym.format && e.text == sym.text && e.payload == sym.payload) {
            return;
        }
    }
    out.push_back(std::move(sym));
}

bool try_bbox_maxicode(const BitMatrix &bits, int x0, int y0, int x1, int y1,
                       int32_t base_orientation, std::vector<DecodedSymbol> &out_symbols) {
    const float span_x = static_cast<float>(x1 - x0 + 1);
    const float span_y = static_cast<float>(y1 - y0 + 1);
    if (span_x < 30.0f || span_y < 33.0f) {
        return false;
    }
    // Check aspect ratio: MaxiCode is nominally square (~0.97-1.08 ratio)
    const float ratio = span_x / span_y;
    if (ratio < 0.72f || ratio > 1.38f) {
        return false;
    }

    // Try slight pitch refinements around the tight bounding box (handles hexagon edge framing).
    const float ox_base = static_cast<float>(x0);
    const float oy_base = static_cast<float>(y0);
    constexpr float kOffsets[3] = {0.0f, -0.25f, 0.25f};
    for (float dy_frac : kOffsets) {
        for (float dx_frac : kOffsets) {
            BitMatrix grid(kGridW, kGridH);
            const float cell_w = span_x / static_cast<float>(kGridW) * 1.0f;
            const float cell_h = span_y / static_cast<float>(kGridH);
            const float hx = (static_cast<float>(kGridW) - 0.5f);
            const float mod_x = (span_x - cell_w * 0.0f) / (hx + 1.0f);
            for (int r = 0; r < kGridH; ++r) {
                const float py = oy_base + (static_cast<float>(r) + 0.5f + dy_frac) * cell_h;
                const int iy = static_cast<int>(std::floor(py));
                for (int c = 0; c < kGridW; ++c) {
                    const float shift = ((r & 1) != 0) ? 0.5f : 0.0f;
                    const float px =
                        ox_base + (static_cast<float>(c) + 0.5f + shift + dx_frac) * mod_x;
                    const int ix = static_cast<int>(std::floor(px));
                    if (bits.get(ix, iy)) {
                        grid.set(c, r, true);
                    }
                }
            }
            DecodedSymbol sym;
            if (decode_maxicode_module_matrix(grid, sym)) {
                sym.orientation_degrees = base_orientation;
                sym.bounding_box = barcode_rect_t{x0, y0, x1 - x0 + 1, y1 - y0 + 1};
                add_unique_mc(out_symbols, std::move(sym));
                return true;
            }
        }
    }
    return false;
}

} // namespace

bool decode_maxicode_module_matrix(const BitMatrix &modules, DecodedSymbol &out_symbol) {
    if (modules.width() != kGridW || modules.height() != kGridH) {
        return false;
    }

    // Read 144 6-bit codewords from the staggered hexagonal grid.
    std::vector<uint8_t> cw(144, 0);
    for (int y = 0; y < kGridH; ++y) {
        for (int x = 0; x < kGridW; ++x) {
            const int bit = kBitGrid[y][x];
            if (bit >= 0 && modules.get(x, y)) {
                cw[static_cast<size_t>(bit / 6)] |= static_cast<uint8_t>(1u << (5 - (bit % 6)));
            }
        }
    }

    // Primary message error correction: RS(20, 10) over GF(64).
    if (!correct_mc_rs(cw, 0, 10, 10, 1, 0)) {
        return false;
    }

    const int mode = cw[0] & 0x0F;
    std::vector<uint8_t> data;
    switch (mode) {
    case 2:
    case 3:
    case 4:
    case 6:
        if (!correct_mc_rs(cw, 20, 84, 40, 2, 0) || !correct_mc_rs(cw, 20, 84, 40, 2, 1)) {
            return false;
        }
        data.resize(94, 0);
        break;
    case 5:
        if (!correct_mc_rs(cw, 20, 68, 56, 2, 0) || !correct_mc_rs(cw, 20, 68, 56, 2, 1)) {
            return false;
        }
        data.resize(78, 0);
        break;
    default:
        return false;
    }

    std::copy_n(cw.begin(), 10, data.begin());
    std::copy_n(cw.begin() + 20, data.size() - 10, data.begin() + 10);

    std::vector<uint8_t> payload;
    if (mode == 2 || mode == 3) {
        std::string postcode;
        if (mode == 2) {
            const uint32_t pc_len =
                std::min<uint32_t>(get_bits_field(data, {39, 40, 41, 42, 31, 32}), 9u);
            const uint32_t pc_val =
                get_bits_field(data, {33, 34, 35, 36, 25, 26, 27, 28, 29, 30, 19, 20, 21, 22, 23,
                                      24, 13, 14, 15, 16, 17, 18, 7,  8,  9,  10, 11, 12, 1,  2});
            postcode = format_digits(pc_val, static_cast<int>(pc_len));
        } else {
            const int idxs[6] = {
                static_cast<int>(get_bits_field(data, {39, 40, 41, 42, 31, 32})),
                static_cast<int>(get_bits_field(data, {33, 34, 35, 36, 25, 26})),
                static_cast<int>(get_bits_field(data, {27, 28, 29, 30, 19, 20})),
                static_cast<int>(get_bits_field(data, {21, 22, 23, 24, 13, 14})),
                static_cast<int>(get_bits_field(data, {15, 16, 17, 18, 7, 8})),
                static_cast<int>(get_bits_field(data, {9, 10, 11, 12, 1, 2})),
            };
            for (int idx : idxs) {
                const int16_t ch = kCharsets[0][idx & 0x3F];
                if (ch >= 0 && ch < 0x100) {
                    postcode.push_back(static_cast<char>(ch));
                }
            }
        }
        const uint32_t country = std::min<uint32_t>(
            get_bits_field(data, {53, 54, 43, 44, 45, 46, 47, 48, 37, 38}), 999u);
        const uint32_t service = std::min<uint32_t>(
            get_bits_field(data, {55, 56, 57, 58, 59, 60, 49, 50, 51, 52}), 999u);
        if (!decode_mc_stream(data, 10, 84, payload)) {
            return false;
        }
        std::string header =
            postcode + kGs + format_digits(country, 3) + kGs + format_digits(service, 3) + kGs;
        std::string s(payload.begin(), payload.end());
        const std::string prefix = std::string("[)>") + kRs + "01" + kGs;
        if (s.size() >= 9 && s.compare(0, prefix.size(), prefix) == 0) {
            s.insert(9, header);
        } else {
            s.insert(0, header);
        }
        payload.assign(s.begin(), s.end());
    } else if (mode == 4 || mode == 6) {
        if (!decode_mc_stream(data, 1, 93, payload)) {
            return false;
        }
    } else if (mode == 5) {
        if (!decode_mc_stream(data, 1, 77, payload)) {
            return false;
        }
    }

    if (payload.empty()) {
        return false;
    }
    out_symbol.format = BARCODE_FORMAT_MAXICODE;
    out_symbol.text.assign(reinterpret_cast<const char *>(payload.data()), payload.size());
    out_symbol.payload = std::move(payload);
    out_symbol.decoder_id = "maxicode_native";
    return true;
}

void decode_maxicode_from_matrix(const BitMatrix &bits, int32_t base_orientation,
                                 std::vector<DecodedSymbol> &out_symbols) {
    const int w = bits.width();
    const int h = bits.height();
    if (w < kGridW || h < kGridH) {
        return;
    }
    // Tight global dark bounding box (covers clean/cropped MaxiCode symbols directly).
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
    if (gx1 > gx0 && gy1 > gy0) {
        try_bbox_maxicode(bits, gx0, gy0, gx1, gy1, base_orientation, out_symbols);
    }
}

bool decode_maxicode_image(const GrayImageView &view, std::vector<DecodedSymbol> &out_symbols) {
    const size_t before = out_symbols.size();
    {
        BitMatrix b = binarize_otsu(view, false);
        decode_maxicode_from_matrix(b, 0, out_symbols);
    }
    if (out_symbols.size() == before) {
        BitMatrix b = binarize_adaptive(view, false);
        decode_maxicode_from_matrix(b, 0, out_symbols);
    }
    if (out_symbols.size() == before) {
        BitMatrix b = binarize_otsu(view, true);
        decode_maxicode_from_matrix(b, 0, out_symbols);
    }
    return out_symbols.size() > before;
}

} // namespace barcode::twod
