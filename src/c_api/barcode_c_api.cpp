#include "barcode/barcode.h"

#include "../2d/aztec/aztec_decoder.hpp"
#include "../2d/codeone/codeone_decoder.hpp"
#include "../2d/common/adaptive_threshold.hpp"
#include "../2d/datamatrix/dm_decoder.hpp"
#include "../2d/dotcode/dotcode_decoder.hpp"
#include "../2d/gridmatrix/gridmatrix_decoder.hpp"
#include "../2d/gs1_composite/gs1_composite_decoder.hpp"
#include "../2d/hanxin/hanxin_decoder.hpp"
#include "../2d/jabcode/jabcode_decoder.hpp"
#include "../2d/maxicode/maxicode_decoder.hpp"
#include "../2d/micropdf417/micropdf417_decoder.hpp"
#include "../2d/pdf417/pdf417_decoder.hpp"
#include "../2d/qr/qr_decoder.hpp"
#include "../2d/qr/qr_model1_decoder.hpp"
#include "../2d/rmqr/rmqr_decoder.hpp"
#include "../2d/ultracode/ultracode_decoder.hpp"
#include "../decoders/code11/code11_decoder.hpp"
#include "../decoders/code2of5/datalogic_2of5_decoder.hpp"
#include "../decoders/code2of5/iata_2of5_decoder.hpp"
#include "../decoders/code2of5/industrial_2of5_decoder.hpp"
#include "../decoders/code2of5/itf14_decoder.hpp"
#include "../decoders/code2of5/itf_decoder.hpp"
#include "../decoders/code2of5/itf_variants_decoder.hpp"
#include "../decoders/code2of5/matrix_2of5_decoder.hpp"
#include "../decoders/code2of5/nec_2of5_decoder.hpp"
#include "../decoders/code2of5/standard_2of5_decoder.hpp"
#include "../decoders/common/codabar_decoder.hpp"
#include "../decoders/common/codablock_f_decoder.hpp"
#include "../decoders/common/code128_decoder.hpp"
#include "../decoders/common/code39_decoder.hpp"
#include "../decoders/common/code93_decoder.hpp"
#include "../decoders/common/databar_expanded_decoder.hpp"
#include "../decoders/common/databar_limited_decoder.hpp"
#include "../decoders/common/databar_omni_decoder.hpp"
#include "../decoders/common/databar_stacked_decoder.hpp"
#include "../decoders/common/databar_variants_decoder.hpp"
#include "../decoders/common/decoder_interface.hpp"
#include "../decoders/common/ean_addon_decoder.hpp"
#include "../decoders/common/ean_upc_decoder.hpp"
#include "../decoders/common/extended_variants_decoder.hpp"
#include "../decoders/common/gs1_128_decoder.hpp"
#include "../decoders/common/stacked_1d_decoder.hpp"
#include "../decoders/common/telepen_decoder.hpp"
#include "../decoders/msi/msi_decoder.hpp"
#include "../decoders/msi/uk_plessey_decoder.hpp"
#include "../decoders/other/batch11_decoders.hpp"
#include "../decoders/other/bc412_decoder.hpp"
#include "../decoders/other/channel_code_decoder.hpp"
#include "../decoders/other/code32_decoder.hpp"
#include "../decoders/other/code39_variants_decoder.hpp"
#include "../decoders/other/dx_film_edge_decoder.hpp"
#include "../decoders/other/flattermarken_decoder.hpp"
#include "../decoders/other/patch_code_decoder.hpp"
#include "../decoders/other/posicode_decoder.hpp"
#include "../decoders/other/pzn_decoder.hpp"
#include "../decoders/pharmacode/pharmacode_one_track_decoder.hpp"
#include "../decoders/pharmacode/pharmacode_two_track_decoder.hpp"
#include "../decoders/postal/auspost_decoder.hpp"
#include "../decoders/postal/batch9_postal_decoder.hpp"
#include "../decoders/postal/cepnet_decoder.hpp"
#include "../decoders/postal/fim_decoder.hpp"
#include "../decoders/postal/imb_decoder.hpp"
#include "../decoders/postal/japanpost_decoder.hpp"
#include "../decoders/postal/kix_decoder.hpp"
#include "../decoders/postal/korea_post_decoder.hpp"
#include "../decoders/postal/mailmark_decoder.hpp"
#include "../decoders/postal/planet_decoder.hpp"
#include "../decoders/postal/postal_variants_decoder.hpp"
#include "../decoders/postal/postnet_decoder.hpp"
#include "../decoders/postal/rm4scc_decoder.hpp"
#include "../decoders/postal/upu_id_tag_decoder.hpp"
#include "../detection/scanline.hpp"
#include "../image/gray_image.hpp"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <map>
#include <memory>
#include <new>
#include <string>
#include <tuple>
#include <vector>

struct barcode_engine {
    std::vector<std::unique_ptr<barcode::OneDDecoder>> decoders;
};

struct barcode_result_list {
    std::vector<barcode::DecodedSymbol> storage;
    std::vector<barcode_result_t> items;
};

namespace {

struct DecodeScratch {
    std::vector<uint8_t> gray_storage;
    std::vector<uint8_t> rot_buf;
    std::vector<uint8_t> inv_buf;
    std::vector<uint8_t> skew_buf;
    std::vector<uint8_t> downscale_buf;
    std::vector<int32_t> runs;
    std::vector<uint8_t> smoothed_row;
    std::vector<uint8_t> column;
    std::vector<int32_t> scan_indices;
    barcode::twod::BitMatrix bit_matrix;
    barcode::twod::BitMatrix denoise_tmp;
    barcode::twod::BitMatrix denoise_out;
};

void build_center_first_indices(int32_t dim, int32_t step, std::vector<int32_t> &out) {
    out.clear();
    if (dim <= 0 || step <= 0) {
        return;
    }
    const int32_t mid = dim / 2;
    out.push_back(mid);
    for (int32_t offset = step; mid - offset >= 0 || mid + offset < dim; offset += step) {
        if (mid - offset >= 0) {
            out.push_back(mid - offset);
        }
        if (mid + offset < dim) {
            out.push_back(mid + offset);
        }
    }
}

DecodeScratch &get_decode_scratch() {
    thread_local DecodeScratch scratch;
    return scratch;
}

barcode_decode_options_t make_default_options() {
    barcode_decode_options_t opts{};
    opts.struct_size = static_cast<uint32_t>(sizeof(barcode_decode_options_t));
    opts.max_results = 0;
    opts.enable_inverted = 1;
    opts.enable_downscale = 1;
    opts.enable_adaptive = 1;
    opts.min_contrast_range = 10;
    opts.orientation_hint = 0;
    opts.flags = 0;
    opts.scan_mode = BARCODE_SCAN_MODE_DEFAULT;
    opts.roi = barcode_rect_t{0, 0, 0, 0};
    opts.allowed_formats = nullptr;
    opts.allowed_format_count = 0;
    opts.enable_denoise = 0;
    opts.is_pure = 0;
    opts.text_mode = BARCODE_TEXT_MODE_PLAIN;
    opts.character_set = BARCODE_CHARSET_AUTO;
    opts.min_confidence = 0;
    return opts;
}

bool resolve_options(const barcode_decode_options_t *in_opts, barcode_decode_options_t &out_opts) {
    out_opts = make_default_options();
    if (!in_opts) {
        return true;
    }
    if (in_opts->struct_size < sizeof(uint32_t)) {
        return false;
    }
    const size_t copy_bytes =
        std::min(static_cast<size_t>(in_opts->struct_size), sizeof(barcode_decode_options_t));
    std::memcpy(&out_opts, in_opts, copy_bytes);
    out_opts.struct_size = static_cast<uint32_t>(sizeof(barcode_decode_options_t));
    if (out_opts.max_results < 0 || out_opts.min_contrast_range < 0) {
        return false;
    }
    if (out_opts.orientation_hint != 0 && out_opts.orientation_hint != 90 &&
        out_opts.orientation_hint != 180 && out_opts.orientation_hint != 270) {
        return false;
    }
    if (out_opts.scan_mode < BARCODE_SCAN_MODE_DEFAULT ||
        out_opts.scan_mode > BARCODE_SCAN_MODE_ROBUST) {
        return false;
    }
    if (out_opts.roi.x < 0 || out_opts.roi.y < 0 || out_opts.roi.width < 0 ||
        out_opts.roi.height < 0) {
        return false;
    }
    if (out_opts.allowed_format_count > 0 && !out_opts.allowed_formats) {
        return false;
    }
    if (out_opts.text_mode < BARCODE_TEXT_MODE_PLAIN ||
        out_opts.text_mode > BARCODE_TEXT_MODE_ECI) {
        return false;
    }
    if (out_opts.character_set < BARCODE_CHARSET_AUTO ||
        out_opts.character_set > BARCODE_CHARSET_BINARY) {
        return false;
    }
    if (out_opts.min_confidence < 0 || out_opts.min_confidence > 100) {
        return false;
    }
    return true;
}

inline bool format_allowed(const barcode_decode_options_t &opts, barcode_format_t fmt) {
    if (!opts.allowed_formats || opts.allowed_format_count == 0) {
        return true;
    }
    for (size_t i = 0; i < opts.allowed_format_count; ++i) {
        if (opts.allowed_formats[i] == fmt) {
            return true;
        }
    }
    return false;
}

bool apply_roi(const barcode::GrayImageView &src, const barcode_rect_t &roi,
               barcode::GrayImageView &out_view, int32_t &out_ox, int32_t &out_oy) {
    if (roi.width == 0 || roi.height == 0) {
        out_view = src;
        out_ox = 0;
        out_oy = 0;
        return true;
    }
    if (roi.x >= src.width || roi.y >= src.height) {
        return false;
    }
    const int32_t rw = std::min(roi.width, src.width - roi.x);
    const int32_t rh = std::min(roi.height, src.height - roi.y);
    if (rw <= 0 || rh <= 0) {
        return false;
    }
    out_view = barcode::GrayImageView{src.row(roi.y) + roi.x, rw, rh, src.stride};
    out_ox = roi.x;
    out_oy = roi.y;
    return true;
}

bool is_matrix_2d_format(barcode_format_t fmt) {
    switch (fmt) {
    case BARCODE_FORMAT_QR_CODE:
    case BARCODE_FORMAT_QR_CODE_MODEL_1:
    case BARCODE_FORMAT_MICRO_QR_CODE:
    case BARCODE_FORMAT_DATA_MATRIX:
    case BARCODE_FORMAT_AZTEC_CODE:
    case BARCODE_FORMAT_PDF417:
    case BARCODE_FORMAT_COMPACT_PDF417:
    case BARCODE_FORMAT_MICRO_PDF417:
    case BARCODE_FORMAT_MAXICODE:
    case BARCODE_FORMAT_RMQR_CODE:
    case BARCODE_FORMAT_DOTCODE:
    case BARCODE_FORMAT_HAN_XIN:
    case BARCODE_FORMAT_GRID_MATRIX:
    case BARCODE_FORMAT_CODE_ONE:
    case BARCODE_FORMAT_GS1_COMPOSITE_CCA:
    case BARCODE_FORMAT_GS1_COMPOSITE_CCB:
    case BARCODE_FORMAT_GS1_COMPOSITE_CCC:
        return true;
    default:
        return false;
    }
}

bool is_strong_checksummed_1d(barcode_format_t fmt) {
    switch (fmt) {
    case BARCODE_FORMAT_CODE_128:
    case BARCODE_FORMAT_GS1_128:
    case BARCODE_FORMAT_HIBC_CODE128:
    case BARCODE_FORMAT_EAN_13:
    case BARCODE_FORMAT_EAN_8:
    case BARCODE_FORMAT_EAN_2:
    case BARCODE_FORMAT_EAN_5:
    case BARCODE_FORMAT_UPC_A:
    case BARCODE_FORMAT_UPC_E:
    case BARCODE_FORMAT_ISBN_13:
    case BARCODE_FORMAT_ISSN:
    case BARCODE_FORMAT_JAN_13:
    case BARCODE_FORMAT_CODE_93:
    case BARCODE_FORMAT_CODE_93_EXTENDED:
    case BARCODE_FORMAT_GS1_DATABAR_OMNIDIRECTIONAL:
    case BARCODE_FORMAT_GS1_DATABAR_LIMITED:
    case BARCODE_FORMAT_GS1_DATABAR_EXPANDED:
    case BARCODE_FORMAT_GS1_DATABAR_STACKED:
    case BARCODE_FORMAT_GS1_DATABAR_TRUNCATED:
    case BARCODE_FORMAT_GS1_DATABAR_STACKED_OMNI:
    case BARCODE_FORMAT_GS1_DATABAR_EXPANDED_STACKED:
    case BARCODE_FORMAT_TELEPEN:
    case BARCODE_FORMAT_TELEPEN_NUMERIC:
    case BARCODE_FORMAT_CODABLOCK_F:
    case BARCODE_FORMAT_CODE_16K:
    case BARCODE_FORMAT_CODE_49:
    case BARCODE_FORMAT_AUSTRALIA_POST_STANDARD:
    case BARCODE_FORMAT_AUSTRALIA_POST_REPLY_PAID:
    case BARCODE_FORMAT_AUSTRALIA_POST_ROUTING:
    case BARCODE_FORMAT_AUSTRALIA_POST_REDIRECTION:
    case BARCODE_FORMAT_DUTCH_POST_KIX:
    case BARCODE_FORMAT_JAPAN_POST:
    case BARCODE_FORMAT_USPS_INTELLIGENT_MAIL:
    case BARCODE_FORMAT_ROYAL_MAIL_MAILMARK:
    case BARCODE_FORMAT_ROYAL_MAIL_RM4SCC:
    case BARCODE_FORMAT_POSTBAR_C10:
    case BARCODE_FORMAT_POSTBAR_D22:
    case BARCODE_FORMAT_POSTBAR_G12:
    case BARCODE_FORMAT_SINGAPORE_POST:
    case BARCODE_FORMAT_SWISS_POST:
    case BARCODE_FORMAT_CHINA_POST:
        return true;
    default:
        return false;
    }
}

bool any_matrix_2d_allowed(const barcode_decode_options_t &opts) {
    if (!opts.allowed_formats || opts.allowed_format_count == 0) {
        return true;
    }
    for (size_t i = 0; i < opts.allowed_format_count; ++i) {
        if (is_matrix_2d_format(opts.allowed_formats[i])) {
            return true;
        }
    }
    return false;
}

bool is_valid_utf8(const std::string &s) {
    const size_t n = s.size();
    size_t i = 0;
    while (i < n) {
        const auto c = static_cast<uint8_t>(s[i]);
        if (c < 0x80u) {
            ++i;
        } else if (c >= 0xC2u && c <= 0xDFu) {
            if (i + 1 >= n) {
                return false;
            }
            const auto c1 = static_cast<uint8_t>(s[i + 1]);
            if ((c1 & 0xC0u) != 0x80u) {
                return false;
            }
            i += 2;
        } else if (c >= 0xE0u && c <= 0xEFu) {
            if (i + 2 >= n) {
                return false;
            }
            const auto c1 = static_cast<uint8_t>(s[i + 1]);
            const auto c2 = static_cast<uint8_t>(s[i + 2]);
            if ((c2 & 0xC0u) != 0x80u) {
                return false;
            }
            if (c == 0xE0u) {
                if (c1 < 0xA0u || c1 > 0xBFu) {
                    return false;
                }
            } else if (c == 0xEDu) {
                if (c1 < 0x80u || c1 > 0x9Fu) {
                    return false;
                }
            } else if ((c1 & 0xC0u) != 0x80u) {
                return false;
            }
            i += 3;
        } else if (c >= 0xF0u && c <= 0xF4u) {
            if (i + 3 >= n) {
                return false;
            }
            const auto c1 = static_cast<uint8_t>(s[i + 1]);
            const auto c2 = static_cast<uint8_t>(s[i + 2]);
            const auto c3 = static_cast<uint8_t>(s[i + 3]);
            if ((c2 & 0xC0u) != 0x80u || (c3 & 0xC0u) != 0x80u) {
                return false;
            }
            if (c == 0xF0u) {
                if (c1 < 0x90u || c1 > 0xBFu) {
                    return false;
                }
            } else if (c == 0xF4u) {
                if (c1 < 0x80u || c1 > 0x8Fu) {
                    return false;
                }
            } else if ((c1 & 0xC0u) != 0x80u) {
                return false;
            }
            i += 4;
        } else {
            return false;
        }
    }
    return true;
}

std::string latin1_to_utf8(const uint8_t *data, size_t len) {
    std::string out;
    out.reserve(len + len / 4);
    for (size_t i = 0; i < len; ++i) {
        const uint8_t b = data[i];
        if (b < 0x80u) {
            out.push_back(static_cast<char>(b));
        } else {
            out.push_back(static_cast<char>(0xC0u | (b >> 6)));
            out.push_back(static_cast<char>(0x80u | (b & 0x3Fu)));
        }
    }
    return out;
}

std::string sanitize_utf8(const std::string &s) {
    std::string out;
    out.reserve(s.size());
    const size_t n = s.size();
    size_t i = 0;
    while (i < n) {
        const auto c = static_cast<uint8_t>(s[i]);
        if (c < 0x80u) {
            out.push_back(static_cast<char>(c));
            ++i;
            continue;
        }
        size_t seq_len = 0;
        if (c >= 0xC2u && c <= 0xDFu && i + 1 < n) {
            const auto c1 = static_cast<uint8_t>(s[i + 1]);
            if ((c1 & 0xC0u) == 0x80u) {
                seq_len = 2;
            }
        } else if (c >= 0xE0u && c <= 0xEFu && i + 2 < n) {
            const auto c1 = static_cast<uint8_t>(s[i + 1]);
            const auto c2 = static_cast<uint8_t>(s[i + 2]);
            const bool c1_ok = (c == 0xE0u)   ? (c1 >= 0xA0u && c1 <= 0xBFu)
                               : (c == 0xEDu) ? (c1 >= 0x80u && c1 <= 0x9Fu)
                                              : ((c1 & 0xC0u) == 0x80u);
            if (c1_ok && (c2 & 0xC0u) == 0x80u) {
                seq_len = 3;
            }
        } else if (c >= 0xF0u && c <= 0xF4u && i + 3 < n) {
            const auto c1 = static_cast<uint8_t>(s[i + 1]);
            const auto c2 = static_cast<uint8_t>(s[i + 2]);
            const auto c3 = static_cast<uint8_t>(s[i + 3]);
            const bool c1_ok = (c == 0xF0u)   ? (c1 >= 0x90u && c1 <= 0xBFu)
                               : (c == 0xF4u) ? (c1 >= 0x80u && c1 <= 0x8Fu)
                                              : ((c1 & 0xC0u) == 0x80u);
            if (c1_ok && (c2 & 0xC0u) == 0x80u && (c3 & 0xC0u) == 0x80u) {
                seq_len = 4;
            }
        }
        if (seq_len > 0) {
            out.append(s, i, seq_len);
            i += seq_len;
        } else {
            out.push_back('?');
            ++i;
        }
    }
    return out;
}

void get_raw_bytes(const barcode::DecodedSymbol &sym, const uint8_t *&data, size_t &len) {
    if (!sym.payload.empty()) {
        data = sym.payload.data();
        len = sym.payload.size();
    } else {
        data = reinterpret_cast<const uint8_t *>(sym.text.data());
        len = sym.text.size();
    }
}

std::string apply_charset(const barcode::DecodedSymbol &sym, int32_t charset) {
    switch (charset) {
    case BARCODE_CHARSET_UTF8:
        return sanitize_utf8(sym.text);
    case BARCODE_CHARSET_ISO_8859_1: {
        const uint8_t *data = nullptr;
        size_t len = 0;
        get_raw_bytes(sym, data, len);
        return latin1_to_utf8(data, len);
    }
    case BARCODE_CHARSET_ASCII: {
        std::string out;
        out.reserve(sym.text.size());
        for (char ch : sym.text) {
            const auto b = static_cast<uint8_t>(ch);
            out.push_back(b < 0x80u ? ch : '?');
        }
        return out;
    }
    case BARCODE_CHARSET_BINARY: {
        const uint8_t *data = nullptr;
        size_t len = 0;
        get_raw_bytes(sym, data, len);
        return std::string(reinterpret_cast<const char *>(data), len);
    }
    case BARCODE_CHARSET_AUTO:
    default:
        if (is_valid_utf8(sym.text)) {
            return sym.text;
        }
        return latin1_to_utf8(reinterpret_cast<const uint8_t *>(sym.text.data()), sym.text.size());
    }
}

std::string apply_text_mode(const barcode::DecodedSymbol &sym, const std::string &charset_text,
                            int32_t text_mode) {
    static constexpr char kHex[] = "0123456789ABCDEF";
    switch (text_mode) {
    case BARCODE_TEXT_MODE_ESCAPED: {
        std::string out;
        out.reserve(charset_text.size());
        for (char ch : charset_text) {
            const auto b = static_cast<uint8_t>(ch);
            switch (b) {
            case 0x00u:
                out.append("<NUL>");
                break;
            case 0x09u:
                out.append("<TAB>");
                break;
            case 0x0Au:
                out.append("<LF>");
                break;
            case 0x0Du:
                out.append("<CR>");
                break;
            case 0x1Bu:
                out.append("<ESC>");
                break;
            case 0x1Cu:
                out.append("<FS>");
                break;
            case 0x1Du:
                out.append("<GS>");
                break;
            case 0x1Eu:
                out.append("<RS>");
                break;
            case 0x1Fu:
                out.append("<US>");
                break;
            case 0x7Fu:
                out.append("<DEL>");
                break;
            case '\\':
                out.append("\\\\");
                break;
            default:
                if (b < 0x20u) {
                    out.append("\\x");
                    out.push_back(kHex[(b >> 4) & 0x0Fu]);
                    out.push_back(kHex[b & 0x0Fu]);
                } else {
                    out.push_back(ch);
                }
                break;
            }
        }
        return out;
    }
    case BARCODE_TEXT_MODE_HEX: {
        const uint8_t *data = nullptr;
        size_t len = 0;
        get_raw_bytes(sym, data, len);
        std::string out;
        if (len > 0) {
            out.reserve(len * 3 - 1);
            for (size_t i = 0; i < len; ++i) {
                if (i > 0) {
                    out.push_back(' ');
                }
                const uint8_t b = data[i];
                out.push_back(kHex[(b >> 4) & 0x0Fu]);
                out.push_back(kHex[b & 0x0Fu]);
            }
        }
        return out;
    }
    case BARCODE_TEXT_MODE_HRI: {
        std::string out;
        out.reserve(charset_text.size());
        for (char ch : charset_text) {
            const auto b = static_cast<uint8_t>(ch);
            if (b == 0x1Du) {
                out.push_back(' ');
            } else if (b < 0x20u || b == 0x7Fu) {
                continue;
            } else {
                out.push_back(ch);
            }
        }
        return out;
    }
    case BARCODE_TEXT_MODE_ECI:
        if (is_valid_utf8(charset_text)) {
            return charset_text;
        }
        return latin1_to_utf8(reinterpret_cast<const uint8_t *>(charset_text.data()),
                              charset_text.size());
    case BARCODE_TEXT_MODE_PLAIN:
    default:
        return charset_text;
    }
}

void format_symbol_text(barcode::DecodedSymbol &sym, const barcode_decode_options_t &opts) {
    if (opts.character_set != BARCODE_CHARSET_AUTO || opts.text_mode != BARCODE_TEXT_MODE_PLAIN) {
        const std::string charset_text = apply_charset(sym, opts.character_set);
        sym.text = apply_text_mode(sym, charset_text, opts.text_mode);
    } else if (!is_valid_utf8(sym.text)) {
        sym.text =
            latin1_to_utf8(reinterpret_cast<const uint8_t *>(sym.text.data()), sym.text.size());
    }
}

inline bool reached_max(const barcode_result_list_t *list, int32_t max_results) {
    return max_results > 0 && static_cast<int32_t>(list->storage.size()) >= max_results;
}

inline void scale_bbox(barcode::DecodedSymbol &sym, int32_t scale) {
    if (scale > 1) {
        sym.bounding_box.x *= scale;
        sym.bounding_box.y *= scale;
        sym.bounding_box.width *= scale;
        sym.bounding_box.height *= scale;
    }
}

void finalize_result_list(barcode_result_list_t *list, const barcode_decode_options_t &opts) {
    std::stable_sort(list->storage.begin(), list->storage.end(),
                     [](const barcode::DecodedSymbol &a, const barcode::DecodedSymbol &b) {
                         return a.confidence > b.confidence;
                     });
    if (opts.max_results > 0 && list->storage.size() > static_cast<size_t>(opts.max_results)) {
        list->storage.resize(static_cast<size_t>(opts.max_results));
    }
    list->items.clear();
    list->items.reserve(list->storage.size());
    for (auto &sym : list->storage) {
        format_symbol_text(sym, opts);
        barcode_result_t item{};
        item.format = sym.format;
        item.payload = sym.payload.empty() ? nullptr : sym.payload.data();
        item.payload_length = sym.payload.size();
        item.text = sym.text.c_str();
        item.orientation_degrees = sym.orientation_degrees;
        item.bounding_box = sym.bounding_box;
        item.decoder_id = sym.decoder_id.c_str();
        list->items.push_back(item);
    }
}

} // namespace

static bool is_weak_fallback_format(barcode_format_t fmt) {
    return fmt == BARCODE_FORMAT_DAFT || fmt == BARCODE_FORMAT_PHARMACODE_ONE_TRACK ||
           fmt == BARCODE_FORMAT_PHARMACODE_TWO_TRACK;
}

static bool is_short_unchecksummed_2of5(barcode_format_t fmt, const std::string &text) {
    if (text.size() > 2) {
        return false;
    }
    return fmt == BARCODE_FORMAT_ITF || fmt == BARCODE_FORMAT_CODE_2_OF_5_STANDARD ||
           fmt == BARCODE_FORMAT_CODE_2_OF_5_IATA || fmt == BARCODE_FORMAT_CODE_2_OF_5_DATA_LOGIC ||
           fmt == BARCODE_FORMAT_CODE_2_OF_5_INDUSTRIAL || fmt == BARCODE_FORMAT_MATRIX_2_OF_5 ||
           fmt == BARCODE_FORMAT_NEC_2_OF_5;
}

static int32_t min_consensus_hits(int32_t span_dim, barcode_format_t fmt, const std::string &text) {
    if (span_dim < 4) {
        return 1;
    }
    if (is_short_unchecksummed_2of5(fmt, text) || text.size() <= 1) {
        return (span_dim >= 16) ? 4 : 2;
    }
    return 2;
}

static int32_t compute_confidence(barcode_format_t fmt, const std::string &text, int32_t hits,
                                  bool from_inverted, bool from_deskew, bool from_denoise) {
    int32_t score = 0;
    if (is_matrix_2d_format(fmt) || fmt == BARCODE_FORMAT_ULTRACODE ||
        fmt == BARCODE_FORMAT_JAB_CODE) {
        score = 96;
        if (from_denoise) {
            score -= 4;
        }
        if (from_inverted) {
            score -= 2;
        }
        return std::max<int32_t>(80, std::min<int32_t>(100, score));
    }
    if (is_weak_fallback_format(fmt) || is_short_unchecksummed_2of5(fmt, text)) {
        score = 55 + std::min<int32_t>(hits, 6);
    } else if (is_strong_checksummed_1d(fmt)) {
        score = 90 + std::min<int32_t>(hits, 5);
    } else {
        score = 82 + std::min<int32_t>(hits, 8);
    }
    if (from_inverted) {
        score -= 3;
    }
    if (from_deskew) {
        score -= 4;
    }
    return std::max<int32_t>(1, std::min<int32_t>(100, score));
}

static bool add_unique_symbol(barcode_result_list_t *list, barcode::DecodedSymbol sym,
                              int32_t min_confidence = 0) {
    if (min_confidence > 0 && sym.confidence < min_confidence) {
        return false;
    }
    for (auto &existing : list->storage) {
        if (existing.format == sym.format && existing.text == sym.text) {
            if (sym.confidence > existing.confidence) {
                existing.confidence = sym.confidence;
            }
            return false;
        }
    }
    list->storage.push_back(std::move(sym));
    return true;
}

static bool run_image_decoders(barcode_engine_t *engine, const barcode::GrayImageView &view,
                               bool weak_only, int32_t base_orient,
                               const barcode_decode_options_t &opts, barcode_result_list_t *list,
                               int32_t max_results = 0, bool from_inverted = false,
                               bool from_deskew = false) {
    const size_t before = list->storage.size();
    for (const auto &decoder : engine->decoders) {
        if (reached_max(list, max_results)) {
            break;
        }
        if (!format_allowed(opts, decoder->format())) {
            continue;
        }
        const bool is_weak = is_weak_fallback_format(decoder->format());
        if (weak_only ? !is_weak : is_weak) {
            continue;
        }
        barcode::DecodedSymbol sym;
        if (decoder->decode_image(view, sym)) {
            sym.orientation_degrees = (sym.orientation_degrees + base_orient) % 360;
            sym.confidence =
                compute_confidence(sym.format, sym.text, 1, from_inverted, from_deskew, false);
            add_unique_symbol(list, std::move(sym), opts.min_confidence);
        }
    }
    return list->storage.size() > before;
}

static bool run_scanline_consensus(barcode_engine_t *engine, const barcode::GrayImageView &view,
                                   barcode::ScanlineMode mode, bool invert, int32_t num_samples,
                                   int32_t base_orient, const barcode_decode_options_t &opts,
                                   barcode_result_list_t *list, int32_t max_results = 0,
                                   bool from_inverted = false, bool from_deskew = false) {
    using Key = std::pair<barcode_format_t, std::string>;
    struct Vote {
        int32_t hits = 0;
        bool emitted = false;
        barcode::DecodedSymbol first_sym;
    };

    DecodeScratch &scratch = get_decode_scratch();
    std::vector<int32_t> &runs = scratch.runs;
    std::vector<int32_t> &scan_indices = scratch.scan_indices;
    bool found_any = false;

    // Horizontal scanlines across rows (center-first ordering for faster early lock)
    {
        std::map<Key, Vote> votes;
        const int32_t step = std::max<int32_t>(1, view.height / num_samples);
        build_center_first_indices(view.height, step, scan_indices);
        std::vector<uint8_t> &smoothed_row = scratch.smoothed_row;
        for (int32_t y : scan_indices) {
            const uint8_t *row_ptr = view.row(y);
            if (mode == barcode::ScanlineMode::Subpixel4xSharpen && view.height >= 3) {
                smoothed_row.resize(static_cast<size_t>(view.width));
                const uint8_t *rp = view.row(std::max<int32_t>(0, y - 1));
                const uint8_t *rc = view.row(y);
                const uint8_t *rn = view.row(std::min<int32_t>(view.height - 1, y + 1));
                for (int32_t x = 0; x < view.width; ++x) {
                    smoothed_row[static_cast<size_t>(x)] = static_cast<uint8_t>(
                        (static_cast<uint32_t>(rp[x]) + 2u * rc[x] + rn[x]) >> 2);
                }
                row_ptr = smoothed_row.data();
            }
            bool starts_with_bar = false;
            barcode::extract_run_lengths_mode(row_ptr, view.width, mode, invert, runs,
                                              starts_with_bar);
            if (runs.size() < 5) {
                continue;
            }
            for (const auto &decoder : engine->decoders) {
                if (is_weak_fallback_format(decoder->format()) ||
                    !format_allowed(opts, decoder->format())) {
                    continue;
                }
                barcode::DecodedSymbol sym;
                if (decoder->decode_scanline(runs, starts_with_bar, y, sym)) {
                    Key k{sym.format, sym.text};
                    auto &v = votes[k];
                    if (v.hits == 0) {
                        sym.orientation_degrees = (sym.orientation_degrees + base_orient) % 360;
                        v.first_sym = std::move(sym);
                    }
                    ++v.hits;
                    if (max_results > 0 && !v.emitted &&
                        v.hits >= min_consensus_hits(view.height, k.first, k.second)) {
                        const int32_t conf = compute_confidence(k.first, k.second, v.hits,
                                                                from_inverted, from_deskew, false);
                        if (conf >= opts.min_confidence) {
                            v.first_sym.confidence = conf;
                            v.emitted = true;
                            const size_t before = list->storage.size();
                            add_unique_symbol(list, std::move(v.first_sym), opts.min_confidence);
                            if (list->storage.size() > before) {
                                found_any = true;
                            }
                            if (reached_max(list, max_results)) {
                                return true;
                            }
                        }
                    }
                }
            }
        }
        for (auto &kv : votes) {
            if (kv.second.emitted) {
                continue;
            }
            const int32_t min_hits =
                min_consensus_hits(view.height, kv.first.first, kv.first.second);
            if (kv.second.hits >= min_hits) {
                kv.second.first_sym.confidence =
                    compute_confidence(kv.first.first, kv.first.second, kv.second.hits,
                                       from_inverted, from_deskew, false);
                const size_t before = list->storage.size();
                add_unique_symbol(list, std::move(kv.second.first_sym), opts.min_confidence);
                if (list->storage.size() > before) {
                    kv.second.emitted = true;
                    found_any = true;
                }
            }
        }
    }
    if (found_any) {
        return true;
    }

    // Vertical scanlines across columns (handles 90 / 270 deg 1D linear barcodes)
    {
        std::map<Key, Vote> votes;
        const int32_t x_step = std::max<int32_t>(1, view.width / num_samples);
        build_center_first_indices(view.width, x_step, scan_indices);
        std::vector<uint8_t> &column = scratch.column;
        column.resize(static_cast<size_t>(view.height));
        for (int32_t x : scan_indices) {
            for (int32_t y = 0; y < view.height; ++y) {
                column[static_cast<size_t>(y)] = view.row(y)[x];
            }
            bool starts_with_bar = false;
            barcode::extract_run_lengths_mode(column.data(), view.height, mode, invert, runs,
                                              starts_with_bar);
            if (runs.size() < 5) {
                continue;
            }
            for (const auto &decoder : engine->decoders) {
                if (is_weak_fallback_format(decoder->format()) ||
                    !format_allowed(opts, decoder->format())) {
                    continue;
                }
                barcode::DecodedSymbol sym;
                if (decoder->decode_scanline(runs, starts_with_bar, x, sym)) {
                    const int32_t col_orient = (sym.orientation_degrees == 180) ? 270 : 90;
                    sym.orientation_degrees = (col_orient + base_orient) % 360;
                    sym.bounding_box = barcode_rect_t{x, 0, 1, view.height};
                    Key k{sym.format, sym.text};
                    auto &v = votes[k];
                    if (v.hits == 0) {
                        v.first_sym = std::move(sym);
                    }
                    ++v.hits;
                    if (max_results > 0 && !v.emitted &&
                        v.hits >= min_consensus_hits(view.width, k.first, k.second)) {
                        const int32_t conf = compute_confidence(k.first, k.second, v.hits,
                                                                from_inverted, from_deskew, false);
                        if (conf >= opts.min_confidence) {
                            v.first_sym.confidence = conf;
                            v.emitted = true;
                            const size_t before = list->storage.size();
                            add_unique_symbol(list, std::move(v.first_sym), opts.min_confidence);
                            if (list->storage.size() > before) {
                                found_any = true;
                            }
                            if (reached_max(list, max_results)) {
                                return true;
                            }
                        }
                    }
                }
            }
        }
        for (auto &kv : votes) {
            if (kv.second.emitted) {
                continue;
            }
            const int32_t min_hits =
                min_consensus_hits(view.width, kv.first.first, kv.first.second);
            if (kv.second.hits >= min_hits) {
                kv.second.first_sym.confidence =
                    compute_confidence(kv.first.first, kv.first.second, kv.second.hits,
                                       from_inverted, from_deskew, false);
                const size_t before = list->storage.size();
                add_unique_symbol(list, std::move(kv.second.first_sym), opts.min_confidence);
                if (list->storage.size() > before) {
                    kv.second.emitted = true;
                    found_any = true;
                }
            }
        }
    }
    return found_any;
}

static bool try_structured_view(barcode_engine_t *engine, const barcode::GrayImageView &view,
                                int32_t base_orient, bool fast_only,
                                const barcode_decode_options_t &opts, barcode_result_list_t *list,
                                int32_t max_results = 0, bool from_inverted = false) {
    if (run_image_decoders(engine, view, false, base_orient, opts, list, max_results, from_inverted,
                           false)) {
        return true;
    }
    if (run_scanline_consensus(engine, view, barcode::ScanlineMode::GlobalMidpoint, false, 16,
                               base_orient, opts, list, max_results, from_inverted, false)) {
        return true;
    }
    if (run_scanline_consensus(engine, view, barcode::ScanlineMode::LocalAdaptive, false, 24,
                               base_orient, opts, list, max_results, from_inverted, false)) {
        return true;
    }
    if (fast_only) {
        return false;
    }
    if (run_scanline_consensus(engine, view, barcode::ScanlineMode::LocalAdaptiveMedian3, false, 24,
                               base_orient, opts, list, max_results, from_inverted, false)) {
        return true;
    }
    if (run_scanline_consensus(engine, view, barcode::ScanlineMode::Subpixel4xSharpen, false, 24,
                               base_orient, opts, list, max_results, from_inverted, false)) {
        return true;
    }
    return false;
}

static bool run_2d_on_matrix(const barcode::twod::BitMatrix &bits, int32_t base_orient,
                             const barcode_decode_options_t &opts, barcode_result_list_t *list,
                             int32_t max_results = 0, int32_t bbox_scale = 1,
                             bool from_denoise = false, bool from_inverted = false) {
    const size_t before = list->storage.size();
    std::vector<barcode::DecodedSymbol> syms;
    auto flush_syms = [&]() {
        for (auto &s : syms) {
            if (!format_allowed(opts, s.format)) {
                continue;
            }
            scale_bbox(s, bbox_scale);
            s.confidence =
                compute_confidence(s.format, s.text, 1, from_inverted, false, from_denoise);
            add_unique_symbol(list, std::move(s), opts.min_confidence);
            if (reached_max(list, max_results)) {
                break;
            }
        }
        syms.clear();
    };

    if (format_allowed(opts, BARCODE_FORMAT_QR_CODE)) {
        barcode::twod::decode_qr_from_matrix(bits, base_orient, syms);
    }
    if (syms.empty() && format_allowed(opts, BARCODE_FORMAT_QR_CODE_MODEL_1)) {
        barcode::twod::decode_qr_model1_from_matrix(bits, base_orient, syms);
    }
    if (syms.empty() && format_allowed(opts, BARCODE_FORMAT_MICRO_QR_CODE)) {
        barcode::twod::decode_micro_qr_from_matrix(bits, base_orient, syms);
    }
    flush_syms();
    if (reached_max(list, max_results)) {
        return list->storage.size() > before;
    }

    auto try_step = [&](bool allowed, auto fn) {
        if (allowed && !reached_max(list, max_results)) {
            fn(bits, base_orient, syms);
            flush_syms();
        }
    };
    try_step(format_allowed(opts, BARCODE_FORMAT_DATA_MATRIX),
             barcode::twod::decode_datamatrix_from_matrix);
    try_step(format_allowed(opts, BARCODE_FORMAT_AZTEC_CODE),
             barcode::twod::decode_aztec_from_matrix);
    try_step(format_allowed(opts, BARCODE_FORMAT_PDF417) ||
                 format_allowed(opts, BARCODE_FORMAT_COMPACT_PDF417),
             barcode::twod::decode_pdf417_from_matrix);
    try_step(format_allowed(opts, BARCODE_FORMAT_MICRO_PDF417),
             barcode::twod::decode_micropdf417_from_matrix);
    try_step(format_allowed(opts, BARCODE_FORMAT_MAXICODE),
             barcode::twod::decode_maxicode_from_matrix);
    try_step(format_allowed(opts, BARCODE_FORMAT_RMQR_CODE),
             barcode::twod::decode_rmqr_from_matrix);
    try_step(format_allowed(opts, BARCODE_FORMAT_DOTCODE),
             barcode::twod::decode_dotcode_from_matrix);
    try_step(format_allowed(opts, BARCODE_FORMAT_HAN_XIN),
             barcode::twod::decode_hanxin_from_matrix);
    try_step(format_allowed(opts, BARCODE_FORMAT_GRID_MATRIX),
             barcode::twod::decode_gridmatrix_from_matrix);
    try_step(format_allowed(opts, BARCODE_FORMAT_CODE_ONE),
             barcode::twod::decode_codeone_from_matrix);
    try_step(format_allowed(opts, BARCODE_FORMAT_GS1_COMPOSITE_CCA) ||
                 format_allowed(opts, BARCODE_FORMAT_GS1_COMPOSITE_CCB) ||
                 format_allowed(opts, BARCODE_FORMAT_GS1_COMPOSITE_CCC),
             barcode::twod::decode_cca_from_matrix);
    return list->storage.size() > before;
}

static barcode_status_t decode_gray_view(barcode_engine_t *engine,
                                         const barcode::GrayImageView &src_view,
                                         const barcode_decode_options_t &opts,
                                         barcode_result_list_t **out_results) {
    barcode::GrayImageView view;
    int32_t roi_ox = 0;
    int32_t roi_oy = 0;
    if (!apply_roi(src_view, opts.roi, view, roi_ox, roi_oy)) {
        return BARCODE_STATUS_INVALID_ARGUMENT;
    }

    auto *list = new (std::nothrow) barcode_result_list_t();
    if (!list) {
        return BARCODE_STATUS_OUT_OF_MEMORY;
    }

    // Fast empty/uniform-frame rejection (contrast range <= min_contrast_range -> early NOT_FOUND)
    if (opts.min_contrast_range > 0 &&
        !barcode::has_sufficient_contrast(view, opts.min_contrast_range)) {
        *out_results = list;
        return BARCODE_STATUS_NOT_FOUND;
    }

    DecodeScratch &scratch = get_decode_scratch();
    const int32_t max_results = opts.max_results;
    const bool is_fast = (opts.scan_mode == BARCODE_SCAN_MODE_FAST);
    const bool is_robust = (opts.scan_mode == BARCODE_SCAN_MODE_ROBUST);
    const bool is_pure = (opts.is_pure != 0);
    const bool enable_inverted = is_robust ? true : (opts.enable_inverted != 0);
    const bool enable_downscale = is_robust ? true : (opts.enable_downscale != 0);
    const bool enable_adaptive = is_fast ? false : (is_robust ? true : (opts.enable_adaptive != 0));
    const bool enable_denoise = (opts.enable_denoise != 0);

    barcode::GrayImageView work_view = view;
    barcode::GrayImageView stripped;
    bool has_border = !is_pure && barcode::try_strip_outer_border(view, stripped);

    // Progressive RS/BCH-verified 2D pipeline (runs before 1D so uneven lighting, shadows,
    // or inverted 2D symbols are never hijacked by unchecksummed 1D fallbacks):
    //   1. Fast global Otsu
    //   2. Fast global inverted Otsu (if enabled, skipped in pure mode)
    //   3. Downscaled 2x/3x/4x global Otsu (+ inverted) for high-resolution frames (if enabled)
    //   4. Local adaptive threshold (+ inverted) fallback (if enabled)
    //   5. 3x3 morphological closing denoise (+ inverted) fallback (if enable_denoise)
    if (work_view.width >= 11 && work_view.height >= 8 && any_matrix_2d_allowed(opts)) {
        barcode::twod::binarize_otsu_into(work_view, scratch.bit_matrix, false);
        bool otsu_ready = true;
        bool found_2d = run_2d_on_matrix(scratch.bit_matrix, 0, opts, list, max_results);

        if (!is_pure) {
            if (!found_2d && enable_inverted && !reached_max(list, max_results)) {
                scratch.bit_matrix.invert_all();
                otsu_ready = false;
                found_2d = run_2d_on_matrix(scratch.bit_matrix, 0, opts, list, max_results, 1,
                                            false, true);
            }

            if (!found_2d && enable_downscale && !reached_max(list, max_results)) {
                const int32_t max_dim = std::max(work_view.width, work_view.height);
                const int32_t min_dim = std::min(work_view.width, work_view.height);
                if (min_dim >= 320 || max_dim >= 640) {
                    const int32_t factors[3] = {2, 3, 4};
                    for (int32_t factor : factors) {
                        if (factor == 3 && max_dim < 960) {
                            continue;
                        }
                        if (factor == 4 && max_dim < 1280) {
                            continue;
                        }
                        const barcode::GrayImageView ds =
                            barcode::make_downscaled(work_view, factor, scratch.downscale_buf);
                        if (!ds.is_valid() || ds.width < 21 || ds.height < 21) {
                            continue;
                        }
                        barcode::twod::binarize_otsu_into(ds, scratch.bit_matrix, false);
                        otsu_ready = false;
                        if (run_2d_on_matrix(scratch.bit_matrix, 0, opts, list, max_results,
                                             factor)) {
                            found_2d = true;
                            break;
                        }
                        if (enable_inverted) {
                            scratch.bit_matrix.invert_all();
                            if (run_2d_on_matrix(scratch.bit_matrix, 0, opts, list, max_results,
                                                 factor, false, true)) {
                                found_2d = true;
                                break;
                            }
                        }
                    }
                }
            }

            if (!found_2d && enable_adaptive && !reached_max(list, max_results)) {
                barcode::twod::binarize_adaptive_into(work_view, scratch.bit_matrix, false);
                otsu_ready = false;
                found_2d = run_2d_on_matrix(scratch.bit_matrix, 0, opts, list, max_results);
                if (!found_2d && enable_inverted && !reached_max(list, max_results)) {
                    scratch.bit_matrix.invert_all();
                    found_2d = run_2d_on_matrix(scratch.bit_matrix, 0, opts, list, max_results, 1,
                                                false, true);
                }
            }

            if (!found_2d && enable_denoise && !reached_max(list, max_results)) {
                if (!otsu_ready) {
                    barcode::twod::binarize_otsu_into(work_view, scratch.bit_matrix, false);
                }
                barcode::twod::morphological_close_3x3_into(scratch.bit_matrix, scratch.denoise_tmp,
                                                            scratch.denoise_out);
                found_2d = run_2d_on_matrix(scratch.denoise_out, 0, opts, list, max_results, 1,
                                            true, false);
                if (!found_2d && enable_inverted && !reached_max(list, max_results)) {
                    scratch.denoise_out.invert_all();
                    run_2d_on_matrix(scratch.denoise_out, 0, opts, list, max_results, 1, true,
                                     true);
                }
            }
        }
    }

    // Stage 0 & 1: Native 0-deg full view (fast clean -> local adaptive -> median3 -> 4x subpixel)
    // Also run 1D when a GS1 Composite 2D component was decoded so its linear partner is returned.
    bool has_composite_2d = false;
    for (const auto &s : list->storage) {
        if (s.format == BARCODE_FORMAT_GS1_COMPOSITE_CCA ||
            s.format == BARCODE_FORMAT_GS1_COMPOSITE_CCB ||
            s.format == BARCODE_FORMAT_GS1_COMPOSITE_CCC) {
            has_composite_2d = true;
            break;
        }
    }
    if ((list->storage.empty() || has_composite_2d) && !reached_max(list, max_results)) {
        if (is_pure) {
            if (!run_image_decoders(engine, work_view, false, 0, opts, list, max_results)) {
                run_scanline_consensus(engine, work_view, barcode::ScanlineMode::GlobalMidpoint,
                                       false, 16, 0, opts, list, max_results);
            }
        } else if (!try_structured_view(engine, work_view, 0, !enable_adaptive, opts, list,
                                        max_results)) {
            if (has_border && !reached_max(list, max_results)) {
                work_view = stripped;
                try_structured_view(engine, work_view, 0, !enable_adaptive, opts, list,
                                    max_results);
            }
        }
    }

    // Stage 2: 180 / 90 / 270 deg rotations for directional image-based & 180-deg decoders
    if (!is_pure && list->storage.empty() && !reached_max(list, max_results)) {
        int rots[3] = {180, 90, 270};
        if (opts.orientation_hint == 90) {
            rots[0] = 90;
            rots[1] = 180;
            rots[2] = 270;
        } else if (opts.orientation_hint == 270) {
            rots[0] = 270;
            rots[1] = 180;
            rots[2] = 90;
        }
        for (int deg : rots) {
            barcode::GrayImageView rv;
            if (deg == 180) {
                rv = barcode::make_rotated_180(work_view, scratch.rot_buf);
            } else if (deg == 90) {
                rv = barcode::make_rotated_90(work_view, scratch.rot_buf);
            } else {
                rv = barcode::make_rotated_270(work_view, scratch.rot_buf);
            }
            if (!rv.is_valid()) {
                continue;
            }
            if (run_image_decoders(engine, rv, false, deg, opts, list, max_results) ||
                (deg == 180 &&
                 run_scanline_consensus(engine, rv, barcode::ScanlineMode::LocalAdaptive, false, 16,
                                        deg, opts, list, max_results))) {
                break;
            }
        }
    }

    // Stage 3: Small-angle projection deskew fallback (-15..+15 deg); skipped in FAST/pure mode.
    if (!is_pure && !is_fast && list->storage.empty() && !reached_max(list, max_results) &&
        work_view.width >= 20 && work_view.height >= 20) {
        const auto angles = barcode::estimate_skew_angles(work_view);
        for (float ang : angles) {
            barcode::GrayImageView sv =
                barcode::make_rotated_angle(work_view, ang, scratch.skew_buf, 255);
            if (!sv.is_valid()) {
                continue;
            }
            if (run_image_decoders(engine, sv, false, 0, opts, list, max_results, false, true) ||
                run_scanline_consensus(engine, sv, barcode::ScanlineMode::LocalAdaptive, false, 24,
                                       0, opts, list, max_results, false, true) ||
                run_scanline_consensus(engine, sv, barcode::ScanlineMode::Subpixel4xSharpen, false,
                                       24, 0, opts, list, max_results, false, true)) {
                break;
            }
        }
    }

    // Stage 4: Inverted reflectance (light bars on dark background)
    if (!is_pure && list->storage.empty() && enable_inverted && !reached_max(list, max_results)) {
        barcode::GrayImageView iv = barcode::make_inverted(work_view, scratch.inv_buf);
        if (iv.is_valid()) {
            try_structured_view(engine, iv, 0, !enable_adaptive, opts, list, max_results, true);
        }
    }

    // Stage 5: Unchecksummed fallback decoders in strict specificity order
    // (Pharmacode Two-Track -> Pharmacode One-Track -> DAFT)
    if (!is_pure && list->storage.empty() && !reached_max(list, max_results)) {
        auto try_weak_format = [&](barcode_format_t target_fmt, const barcode::GrayImageView &v,
                                   int32_t deg, bool from_inv) -> bool {
            for (const auto &decoder : engine->decoders) {
                if (decoder->format() == target_fmt) {
                    barcode::DecodedSymbol sym;
                    if (decoder->decode_image(v, sym)) {
                        sym.orientation_degrees = (sym.orientation_degrees + deg) % 360;
                        sym.confidence =
                            compute_confidence(sym.format, sym.text, 1, from_inv, false, false);
                        if (add_unique_symbol(list, std::move(sym), opts.min_confidence)) {
                            return true;
                        }
                    }
                }
            }
            return false;
        };

        for (barcode_format_t weak_fmt :
             {BARCODE_FORMAT_PHARMACODE_TWO_TRACK, BARCODE_FORMAT_PHARMACODE_ONE_TRACK,
              BARCODE_FORMAT_DAFT}) {
            if (format_allowed(opts, weak_fmt) && try_weak_format(weak_fmt, work_view, 0, false)) {
                break;
            }
        }
        if (list->storage.empty() && enable_inverted && !reached_max(list, max_results)) {
            barcode::GrayImageView iv = barcode::make_inverted(work_view, scratch.inv_buf);
            if (iv.is_valid()) {
                for (barcode_format_t weak_fmt :
                     {BARCODE_FORMAT_PHARMACODE_TWO_TRACK, BARCODE_FORMAT_PHARMACODE_ONE_TRACK,
                      BARCODE_FORMAT_DAFT}) {
                    if (format_allowed(opts, weak_fmt) && try_weak_format(weak_fmt, iv, 0, true)) {
                        break;
                    }
                }
            }
        }
    }

    if (roi_ox != 0 || roi_oy != 0) {
        for (auto &sym : list->storage) {
            sym.bounding_box.x += roi_ox;
            sym.bounding_box.y += roi_oy;
        }
    }
    finalize_result_list(list, opts);
    *out_results = list;
    return list->items.empty() ? BARCODE_STATUS_NOT_FOUND : BARCODE_STATUS_OK;
}

extern "C" {

const char *barcode_engine_get_version(void) { return BARCODE_VERSION_STRING; }

void barcode_decode_options_init(barcode_decode_options_t *options) {
    if (!options) {
        return;
    }
    *options = make_default_options();
}

barcode_engine_t *barcode_engine_create(void) {
    auto *engine = new (std::nothrow) barcode_engine_t();
    if (engine) {
        engine->decoders.push_back(std::make_unique<barcode::Code128Decoder>());
        engine->decoders.push_back(std::make_unique<barcode::Code39Decoder>());
        engine->decoders.push_back(std::make_unique<barcode::Code93Decoder>());
        engine->decoders.push_back(std::make_unique<barcode::ItfDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::Standard2of5Decoder>());
        engine->decoders.push_back(std::make_unique<barcode::Iata2of5Decoder>());
        engine->decoders.push_back(std::make_unique<barcode::DataLogic2of5Decoder>());
        engine->decoders.push_back(std::make_unique<barcode::CodabarDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::EanUpcDecoder>(BARCODE_FORMAT_EAN_13));
        engine->decoders.push_back(std::make_unique<barcode::EanUpcDecoder>(BARCODE_FORMAT_EAN_8));
        engine->decoders.push_back(std::make_unique<barcode::EanUpcDecoder>(BARCODE_FORMAT_UPC_A));
        engine->decoders.push_back(std::make_unique<barcode::EanUpcDecoder>(BARCODE_FORMAT_UPC_E));
        engine->decoders.push_back(std::make_unique<barcode::MsiDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::Code11Decoder>());
        engine->decoders.push_back(std::make_unique<barcode::TelepenDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::PharmacodeOneTrackDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::DataBarOmniDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::DxFilmEdgeDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::Matrix2of5Decoder>());
        engine->decoders.push_back(std::make_unique<barcode::FimDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::Code32Decoder>());
        engine->decoders.push_back(std::make_unique<barcode::PznDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::DataBarLimitedDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::UkPlesseyDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::ChannelCodeDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::FlattermarkenDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::Bc412Decoder>());
        engine->decoders.push_back(std::make_unique<barcode::PostnetDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::PlanetDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::Rm4sccDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::KixDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::AusPostDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::ImbDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::JapanPostDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::MailmarkDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::CepNetDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::KoreaPostDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::DataBarExpandedDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::DataBarStackedDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::PharmacodeTwoTrackDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::Gs1128Decoder>());
        engine->decoders.push_back(std::make_unique<barcode::Itf14Decoder>());
        engine->decoders.push_back(
            std::make_unique<barcode::EanAddonDecoder>(BARCODE_FORMAT_EAN_2));
        engine->decoders.push_back(
            std::make_unique<barcode::EanAddonDecoder>(BARCODE_FORMAT_EAN_5));
        engine->decoders.push_back(
            std::make_unique<barcode::ItfVariantDecoder>(BARCODE_FORMAT_ITF_6));
        engine->decoders.push_back(
            std::make_unique<barcode::ItfVariantDecoder>(BARCODE_FORMAT_DEUTSCHE_POST_IDENTCODE));
        engine->decoders.push_back(
            std::make_unique<barcode::ItfVariantDecoder>(BARCODE_FORMAT_DEUTSCHE_POST_LEITCODE));
        engine->decoders.push_back(std::make_unique<barcode::Industrial2of5Decoder>());
        engine->decoders.push_back(
            std::make_unique<barcode::DataBarVariantDecoder>(BARCODE_FORMAT_GS1_DATABAR_TRUNCATED));
        engine->decoders.push_back(std::make_unique<barcode::DataBarVariantDecoder>(
            BARCODE_FORMAT_GS1_DATABAR_STACKED_OMNI));
        engine->decoders.push_back(std::make_unique<barcode::DataBarVariantDecoder>(
            BARCODE_FORMAT_GS1_DATABAR_EXPANDED_STACKED));
        engine->decoders.push_back(std::make_unique<barcode::CodablockFDecoder>());
        engine->decoders.push_back(
            std::make_unique<barcode::Stacked1DDecoder>(BARCODE_FORMAT_CODE_16K));
        engine->decoders.push_back(
            std::make_unique<barcode::Stacked1DDecoder>(BARCODE_FORMAT_CODE_49));
        engine->decoders.push_back(std::make_unique<barcode::PatchCodeDecoder>());
        engine->decoders.push_back(
            std::make_unique<barcode::PostalVariantDecoder>(BARCODE_FORMAT_POSTBAR_C10));
        engine->decoders.push_back(
            std::make_unique<barcode::PostalVariantDecoder>(BARCODE_FORMAT_POSTBAR_D22));
        engine->decoders.push_back(
            std::make_unique<barcode::PostalVariantDecoder>(BARCODE_FORMAT_POSTBAR_G12));
        engine->decoders.push_back(
            std::make_unique<barcode::PostalVariantDecoder>(BARCODE_FORMAT_SINGAPORE_POST));
        engine->decoders.push_back(
            std::make_unique<barcode::Code39VariantDecoder>(BARCODE_FORMAT_TRI_OPTIC));
        engine->decoders.push_back(
            std::make_unique<barcode::Code39VariantDecoder>(BARCODE_FORMAT_HIBC_CODE39));
        engine->decoders.push_back(
            std::make_unique<barcode::Code39VariantDecoder>(BARCODE_FORMAT_LOGMARS));
        engine->decoders.push_back(
            std::make_unique<barcode::Code39VariantDecoder>(BARCODE_FORMAT_VIN));
        engine->decoders.push_back(
            std::make_unique<barcode::Code39VariantDecoder>(BARCODE_FORMAT_CODE_39_EXTENDED));
        engine->decoders.push_back(
            std::make_unique<barcode::ExtendedVariantDecoder>(BARCODE_FORMAT_HIBC_CODE128));
        engine->decoders.push_back(
            std::make_unique<barcode::ExtendedVariantDecoder>(BARCODE_FORMAT_CODE_93_EXTENDED));
        engine->decoders.push_back(
            std::make_unique<barcode::ExtendedVariantDecoder>(BARCODE_FORMAT_TELEPEN_NUMERIC));
        engine->decoders.push_back(
            std::make_unique<barcode::Batch9PostalDecoder>(BARCODE_FORMAT_SWISS_POST));
        engine->decoders.push_back(
            std::make_unique<barcode::Batch9PostalDecoder>(BARCODE_FORMAT_CHINA_POST));
        engine->decoders.push_back(
            std::make_unique<barcode::Batch11Decoder>(BARCODE_FORMAT_PLESSEY));
        engine->decoders.push_back(std::make_unique<barcode::Batch11Decoder>(BARCODE_FORMAT_DAFT));
        engine->decoders.push_back(std::make_unique<barcode::Batch11Decoder>(BARCODE_FORMAT_DPD));
        engine->decoders.push_back(
            std::make_unique<barcode::Batch11Decoder>(BARCODE_FORMAT_ISBN_13));
        engine->decoders.push_back(std::make_unique<barcode::Batch11Decoder>(BARCODE_FORMAT_ISSN));
        engine->decoders.push_back(
            std::make_unique<barcode::Batch11Decoder>(BARCODE_FORMAT_JAN_13));
        engine->decoders.push_back(std::make_unique<barcode::Nec2of5Decoder>());
        engine->decoders.push_back(std::make_unique<barcode::UpuIdTagDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::PosiCodeDecoder>());
    }
    return engine;
}

void barcode_engine_destroy(barcode_engine_t *engine) { delete engine; }

barcode_status_t barcode_engine_decode_gray_with_options(barcode_engine_t *engine,
                                                         const uint8_t *gray_pixels, int32_t width,
                                                         int32_t height, int32_t row_stride,
                                                         const barcode_decode_options_t *options,
                                                         barcode_result_list_t **out_results) {
    if (!engine || !gray_pixels || !out_results || width <= 0 || height <= 0 ||
        row_stride < width) {
        return BARCODE_STATUS_INVALID_ARGUMENT;
    }
    barcode_decode_options_t opts;
    if (!resolve_options(options, opts)) {
        return BARCODE_STATUS_INVALID_ARGUMENT;
    }
    const uint64_t total_pixels = static_cast<uint64_t>(width) * static_cast<uint64_t>(height);
    constexpr uint64_t kMaxPixels = 64ull * 1024ull * 1024ull;
    if (total_pixels > kMaxPixels) {
        return BARCODE_STATUS_INVALID_ARGUMENT;
    }
    *out_results = nullptr;

    try {
        barcode::GrayImageView view{gray_pixels, width, height, row_stride};
        return decode_gray_view(engine, view, opts, out_results);
    } catch (const std::bad_alloc &) {
        return BARCODE_STATUS_OUT_OF_MEMORY;
    } catch (...) {
        return BARCODE_STATUS_INTERNAL_ERROR;
    }
}

barcode_status_t barcode_engine_decode_gray(barcode_engine_t *engine, const uint8_t *gray_pixels,
                                            int32_t width, int32_t height, int32_t row_stride,
                                            barcode_result_list_t **out_results) {
    return barcode_engine_decode_gray_with_options(engine, gray_pixels, width, height, row_stride,
                                                   nullptr, out_results);
}

barcode_status_t barcode_engine_decode_image_with_options(barcode_engine_t *engine,
                                                          const uint8_t *pixels, int32_t width,
                                                          int32_t height, int32_t row_stride,
                                                          barcode_pixel_format_t pixel_format,
                                                          const barcode_decode_options_t *options,
                                                          barcode_result_list_t **out_results) {
    if (!engine || !pixels || !out_results || width <= 0 || height <= 0 || row_stride <= 0) {
        return BARCODE_STATUS_INVALID_ARGUMENT;
    }
    barcode_decode_options_t opts;
    if (!resolve_options(options, opts)) {
        return BARCODE_STATUS_INVALID_ARGUMENT;
    }
    *out_results = nullptr;

    try {
        // Color-preserving path for AIM Ultracode & JAB Code (requires original RGB/RGBA/BGR/BGRA).
        // Skip when ROI is active so uncropped color symbols do not bypass ROI bounds.
        const bool has_roi = (opts.roi.width > 0 && opts.roi.height > 0);
        const bool allow_ultracode = format_allowed(opts, BARCODE_FORMAT_ULTRACODE);
        const bool allow_jabcode = format_allowed(opts, BARCODE_FORMAT_JAB_CODE);
        if (!has_roi && (allow_ultracode || allow_jabcode) &&
            (pixel_format == BARCODE_PIXEL_FORMAT_RGB888 ||
             pixel_format == BARCODE_PIXEL_FORMAT_RGBA8888 ||
             pixel_format == BARCODE_PIXEL_FORMAT_BGR888 ||
             pixel_format == BARCODE_PIXEL_FORMAT_BGRA8888)) {
            const int32_t ch = (pixel_format == BARCODE_PIXEL_FORMAT_RGB888 ||
                                pixel_format == BARCODE_PIXEL_FORMAT_BGR888)
                                   ? 3
                                   : 4;
            const uint64_t total_pixels =
                static_cast<uint64_t>(width) * static_cast<uint64_t>(height);
            constexpr uint64_t kMaxPixels = 64ull * 1024ull * 1024ull;
            if (total_pixels > kMaxPixels ||
                static_cast<uint64_t>(row_stride) < static_cast<uint64_t>(width) * ch) {
                return BARCODE_STATUS_INVALID_ARGUMENT;
            }
            std::vector<barcode::DecodedSymbol> color_syms;
            if (allow_ultracode) {
                barcode::twod::decode_ultracode_from_image(pixels, width, height, row_stride,
                                                           pixel_format, color_syms);
            }
            if (color_syms.empty() && allow_jabcode) {
                barcode::twod::decode_jabcode_from_image(pixels, width, height, row_stride,
                                                         pixel_format, color_syms);
            }
            if (!color_syms.empty()) {
                auto list = std::make_unique<barcode_result_list_t>();
                for (auto &sym : color_syms) {
                    if (!format_allowed(opts, sym.format)) {
                        continue;
                    }
                    sym.confidence =
                        compute_confidence(sym.format, sym.text, 1, false, false, false);
                    add_unique_symbol(list.get(), std::move(sym), opts.min_confidence);
                    if (reached_max(list.get(), opts.max_results)) {
                        break;
                    }
                }
                if (!list->storage.empty()) {
                    finalize_result_list(list.get(), opts);
                    *out_results = list.release();
                    return BARCODE_STATUS_OK;
                }
            }
        }

        DecodeScratch &scratch = get_decode_scratch();
        barcode::GrayImageView view;
        if (!barcode::convert_to_gray(pixels, width, height, row_stride, pixel_format,
                                      scratch.gray_storage, view)) {
            return BARCODE_STATUS_INVALID_ARGUMENT;
        }

        return decode_gray_view(engine, view, opts, out_results);
    } catch (const std::bad_alloc &) {
        return BARCODE_STATUS_OUT_OF_MEMORY;
    } catch (...) {
        return BARCODE_STATUS_INTERNAL_ERROR;
    }
}

barcode_status_t barcode_engine_decode_image(barcode_engine_t *engine, const uint8_t *pixels,
                                             int32_t width, int32_t height, int32_t row_stride,
                                             barcode_pixel_format_t pixel_format,
                                             barcode_result_list_t **out_results) {
    return barcode_engine_decode_image_with_options(engine, pixels, width, height, row_stride,
                                                    pixel_format, nullptr, out_results);
}

size_t barcode_engine_get_result_count(const barcode_result_list_t *results) {
    return results ? results->items.size() : 0;
}

barcode_status_t barcode_engine_get_result(const barcode_result_list_t *results, size_t index,
                                           barcode_result_t *out_result) {
    if (!results || !out_result || index >= results->items.size()) {
        return BARCODE_STATUS_INVALID_ARGUMENT;
    }
    *out_result = results->items[index];
    return BARCODE_STATUS_OK;
}

barcode_status_t barcode_engine_get_result_confidence(const barcode_result_list_t *results,
                                                      size_t index, int32_t *out_confidence) {
    if (!results || !out_confidence || index >= results->storage.size()) {
        return BARCODE_STATUS_INVALID_ARGUMENT;
    }
    *out_confidence = results->storage[index].confidence;
    return BARCODE_STATUS_OK;
}

barcode_status_t barcode_engine_get_macro_pdf417_info(const barcode_result_list_t *results,
                                                      size_t index,
                                                      barcode_macro_pdf417_info_t *out_info) {
    if (!results || !out_info || index >= results->storage.size()) {
        return BARCODE_STATUS_INVALID_ARGUMENT;
    }
    const auto &m = results->storage[index].macro_pdf417;
    if (!m.present) {
        return BARCODE_STATUS_NOT_FOUND;
    }
    out_info->segment_index = m.segment_index;
    out_info->segment_count = m.segment_count;
    out_info->is_last_segment = m.is_last_segment ? 1 : 0;
    out_info->file_id = m.file_id.c_str();
    out_info->filename = m.filename.empty() ? nullptr : m.filename.c_str();
    out_info->timestamp = m.timestamp.empty() ? nullptr : m.timestamp.c_str();
    out_info->sender = m.sender.empty() ? nullptr : m.sender.c_str();
    out_info->addressee = m.addressee.empty() ? nullptr : m.addressee.c_str();
    out_info->file_size = m.file_size;
    out_info->checksum = m.checksum;
    return BARCODE_STATUS_OK;
}

void barcode_engine_free_results(barcode_result_list_t *results) { delete results; }

size_t barcode_engine_get_supported_formats(barcode_format_t *out_formats, size_t max_formats) {
    static constexpr barcode_format_t kSupported[] = {
        BARCODE_FORMAT_CODE_128,
        BARCODE_FORMAT_CODE_39,
        BARCODE_FORMAT_CODE_93,
        BARCODE_FORMAT_ITF,
        BARCODE_FORMAT_CODE_2_OF_5_STANDARD,
        BARCODE_FORMAT_CODE_2_OF_5_IATA,
        BARCODE_FORMAT_CODE_2_OF_5_DATA_LOGIC,
        BARCODE_FORMAT_CODABAR,
        BARCODE_FORMAT_EAN_13,
        BARCODE_FORMAT_EAN_8,
        BARCODE_FORMAT_UPC_A,
        BARCODE_FORMAT_UPC_E,
        BARCODE_FORMAT_MSI_PLESSEY,
        BARCODE_FORMAT_CODE_11,
        BARCODE_FORMAT_TELEPEN,
        BARCODE_FORMAT_PHARMACODE_ONE_TRACK,
        BARCODE_FORMAT_GS1_DATABAR_OMNIDIRECTIONAL,
        BARCODE_FORMAT_DX_FILM_EDGE,
        BARCODE_FORMAT_MATRIX_2_OF_5,
        BARCODE_FORMAT_FIM,
        BARCODE_FORMAT_CODE_32,
        BARCODE_FORMAT_PZN,
        BARCODE_FORMAT_GS1_DATABAR_LIMITED,
        BARCODE_FORMAT_UK_PLESSEY,
        BARCODE_FORMAT_CHANNEL_CODE,
        BARCODE_FORMAT_FLATTERMARKEN,
        BARCODE_FORMAT_BC412,
        BARCODE_FORMAT_POSTNET,
        BARCODE_FORMAT_USPS_PLANET,
        BARCODE_FORMAT_ROYAL_MAIL_RM4SCC,
        BARCODE_FORMAT_DUTCH_POST_KIX,
        BARCODE_FORMAT_AUSTRALIA_POST_STANDARD,
        BARCODE_FORMAT_USPS_INTELLIGENT_MAIL,
        BARCODE_FORMAT_JAPAN_POST,
        BARCODE_FORMAT_ROYAL_MAIL_MAILMARK,
        BARCODE_FORMAT_BRAZILIAN_CEPNET,
        BARCODE_FORMAT_KOREA_POST,
        BARCODE_FORMAT_GS1_DATABAR_EXPANDED,
        BARCODE_FORMAT_GS1_DATABAR_STACKED,
        BARCODE_FORMAT_PHARMACODE_TWO_TRACK,
        BARCODE_FORMAT_GS1_128,
        BARCODE_FORMAT_ITF_14,
        BARCODE_FORMAT_EAN_2,
        BARCODE_FORMAT_EAN_5,
        BARCODE_FORMAT_ITF_6,
        BARCODE_FORMAT_GS1_DATABAR_TRUNCATED,
        BARCODE_FORMAT_GS1_DATABAR_STACKED_OMNI,
        BARCODE_FORMAT_GS1_DATABAR_EXPANDED_STACKED,
        BARCODE_FORMAT_DEUTSCHE_POST_IDENTCODE,
        BARCODE_FORMAT_DEUTSCHE_POST_LEITCODE,
        BARCODE_FORMAT_CODE_2_OF_5_INDUSTRIAL,
        BARCODE_FORMAT_CODABLOCK_F,
        BARCODE_FORMAT_CODE_16K,
        BARCODE_FORMAT_CODE_49,
        BARCODE_FORMAT_PATCH_CODE,
        BARCODE_FORMAT_POSTBAR_C10,
        BARCODE_FORMAT_POSTBAR_D22,
        BARCODE_FORMAT_POSTBAR_G12,
        BARCODE_FORMAT_SINGAPORE_POST,
        BARCODE_FORMAT_AUSTRALIA_POST_REPLY_PAID,
        BARCODE_FORMAT_AUSTRALIA_POST_ROUTING,
        BARCODE_FORMAT_AUSTRALIA_POST_REDIRECTION,
        BARCODE_FORMAT_TRI_OPTIC,
        BARCODE_FORMAT_HIBC_CODE39,
        BARCODE_FORMAT_HIBC_CODE128,
        BARCODE_FORMAT_LOGMARS,
        BARCODE_FORMAT_VIN,
        BARCODE_FORMAT_CODE_39_EXTENDED,
        BARCODE_FORMAT_CODE_93_EXTENDED,
        BARCODE_FORMAT_SWISS_POST,
        BARCODE_FORMAT_CHINA_POST,
        BARCODE_FORMAT_TELEPEN_NUMERIC,
        BARCODE_FORMAT_PLESSEY,
        BARCODE_FORMAT_DAFT,
        BARCODE_FORMAT_DPD,
        BARCODE_FORMAT_ISBN_13,
        BARCODE_FORMAT_ISSN,
        BARCODE_FORMAT_JAN_13,
        BARCODE_FORMAT_NEC_2_OF_5,
        BARCODE_FORMAT_UPU_ID_TAG,
        BARCODE_FORMAT_POSICODE,
        BARCODE_FORMAT_QR_CODE,
        BARCODE_FORMAT_MICRO_QR_CODE,
        BARCODE_FORMAT_DATA_MATRIX,
        BARCODE_FORMAT_AZTEC_CODE,
        BARCODE_FORMAT_PDF417,
        BARCODE_FORMAT_COMPACT_PDF417,
        BARCODE_FORMAT_MAXICODE,
        BARCODE_FORMAT_MICRO_PDF417,
        BARCODE_FORMAT_RMQR_CODE,
        BARCODE_FORMAT_DOTCODE,
        BARCODE_FORMAT_HAN_XIN,
        BARCODE_FORMAT_GRID_MATRIX,
        BARCODE_FORMAT_CODE_ONE,
        BARCODE_FORMAT_GS1_COMPOSITE_CCA,
        BARCODE_FORMAT_GS1_COMPOSITE_CCB,
        BARCODE_FORMAT_GS1_COMPOSITE_CCC,
        BARCODE_FORMAT_QR_CODE_MODEL_1,
        BARCODE_FORMAT_ULTRACODE,
        BARCODE_FORMAT_JAB_CODE,
    };
    const size_t count = sizeof(kSupported) / sizeof(kSupported[0]);
    if (out_formats && max_formats > 0) {
        const size_t to_copy = std::min(count, max_formats);
        for (size_t i = 0; i < to_copy; ++i) {
            out_formats[i] = kSupported[i];
        }
    }
    return count;
}

} /* extern "C" */
