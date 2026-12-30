#ifndef BARCODE_TYPES_H
#define BARCODE_TYPES_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct barcode_engine barcode_engine_t;
typedef struct barcode_result_list barcode_result_list_t;

typedef enum barcode_status {
    BARCODE_STATUS_OK = 0,
    BARCODE_STATUS_INVALID_ARGUMENT = -1,
    BARCODE_STATUS_OUT_OF_MEMORY = -2,
    BARCODE_STATUS_NOT_FOUND = -3,
    BARCODE_STATUS_UNSUPPORTED_FORMAT = -4,
    BARCODE_STATUS_INTERNAL_ERROR = -5
} barcode_status_t;

typedef enum barcode_pixel_format {
    BARCODE_PIXEL_FORMAT_GRAY8 = 0,
    BARCODE_PIXEL_FORMAT_RGB888 = 1,
    BARCODE_PIXEL_FORMAT_RGBA8888 = 2,
    BARCODE_PIXEL_FORMAT_BGR888 = 3,
    BARCODE_PIXEL_FORMAT_BGRA8888 = 4
} barcode_pixel_format_t;

typedef enum barcode_format {
    BARCODE_FORMAT_UNKNOWN = 0,
    BARCODE_FORMAT_CODE_11 = 1,
    BARCODE_FORMAT_CODE_2_OF_5_STANDARD = 2,
    BARCODE_FORMAT_CODE_2_OF_5_IATA = 3,
    BARCODE_FORMAT_CODE_2_OF_5_DATA_LOGIC = 4,
    BARCODE_FORMAT_CODE_2_OF_5_INDUSTRIAL = 5,
    BARCODE_FORMAT_MSI_PLESSEY = 6,
    BARCODE_FORMAT_UK_PLESSEY = 7,
    BARCODE_FORMAT_CHANNEL_CODE = 8,
    BARCODE_FORMAT_FLATTERMARKEN = 9,
    BARCODE_FORMAT_BC412 = 10,
    BARCODE_FORMAT_PHARMACODE_ONE_TRACK = 11,
    BARCODE_FORMAT_PHARMACODE_TWO_TRACK = 12,
    BARCODE_FORMAT_AUSTRALIA_POST_STANDARD = 13,
    BARCODE_FORMAT_AUSTRALIA_POST_REPLY_PAID = 14,
    BARCODE_FORMAT_AUSTRALIA_POST_ROUTING = 15,
    BARCODE_FORMAT_AUSTRALIA_POST_REDIRECTION = 16,
    BARCODE_FORMAT_DUTCH_POST_KIX = 17,
    BARCODE_FORMAT_JAPAN_POST = 18,
    BARCODE_FORMAT_KOREA_POST = 19,
    BARCODE_FORMAT_USPS_PLANET = 20,
    BARCODE_FORMAT_USPS_INTELLIGENT_MAIL = 21,
    BARCODE_FORMAT_ROYAL_MAIL_MAILMARK = 22,
    BARCODE_FORMAT_BRAZILIAN_CEPNET = 23,
    BARCODE_FORMAT_FIM = 24,
    BARCODE_FORMAT_CODE_128 = 25,
    BARCODE_FORMAT_CODE_39 = 26,
    BARCODE_FORMAT_CODE_93 = 27,
    BARCODE_FORMAT_EAN_13 = 28,
    BARCODE_FORMAT_EAN_8 = 29,
    BARCODE_FORMAT_UPC_A = 30,
    BARCODE_FORMAT_UPC_E = 31,
    BARCODE_FORMAT_ITF = 32,
    BARCODE_FORMAT_CODABAR = 33,
    BARCODE_FORMAT_TELEPEN = 34,
    BARCODE_FORMAT_GS1_DATABAR_OMNIDIRECTIONAL = 35,
    BARCODE_FORMAT_DX_FILM_EDGE = 36,
    BARCODE_FORMAT_GS1_DATABAR_LIMITED = 37,
    BARCODE_FORMAT_CODE_32 = 38,
    BARCODE_FORMAT_PZN = 39,
    BARCODE_FORMAT_MATRIX_2_OF_5 = 40,
    BARCODE_FORMAT_ROYAL_MAIL_RM4SCC = 41,
    BARCODE_FORMAT_POSTNET = 42,
    BARCODE_FORMAT_GS1_DATABAR_EXPANDED = 43,
    BARCODE_FORMAT_GS1_DATABAR_STACKED = 44,
    BARCODE_FORMAT_GS1_128 = 45,
    BARCODE_FORMAT_ITF_14 = 46,
    BARCODE_FORMAT_EAN_2 = 47,
    BARCODE_FORMAT_EAN_5 = 48,
    BARCODE_FORMAT_ITF_6 = 49,
    BARCODE_FORMAT_GS1_DATABAR_TRUNCATED = 50,
    BARCODE_FORMAT_GS1_DATABAR_STACKED_OMNI = 51,
    BARCODE_FORMAT_GS1_DATABAR_EXPANDED_STACKED = 52,
    BARCODE_FORMAT_DEUTSCHE_POST_IDENTCODE = 53,
    BARCODE_FORMAT_DEUTSCHE_POST_LEITCODE = 54,
    BARCODE_FORMAT_CODABLOCK_F = 55,
    BARCODE_FORMAT_CODE_16K = 56,
    BARCODE_FORMAT_CODE_49 = 57,
    BARCODE_FORMAT_PATCH_CODE = 58,
    BARCODE_FORMAT_POSTBAR_C10 = 59,
    BARCODE_FORMAT_POSTBAR_D22 = 60,
    BARCODE_FORMAT_POSTBAR_G12 = 61,
    BARCODE_FORMAT_SINGAPORE_POST = 62,
    BARCODE_FORMAT_TRI_OPTIC = 63,
    BARCODE_FORMAT_HIBC_CODE39 = 64,
    BARCODE_FORMAT_HIBC_CODE128 = 65,
    BARCODE_FORMAT_LOGMARS = 66,
    BARCODE_FORMAT_VIN = 67,
    BARCODE_FORMAT_CODE_39_EXTENDED = 68,
    BARCODE_FORMAT_CODE_93_EXTENDED = 69,
    BARCODE_FORMAT_SWISS_POST = 70,
    BARCODE_FORMAT_CHINA_POST = 71,
    BARCODE_FORMAT_TELEPEN_NUMERIC = 72,
    BARCODE_FORMAT_PLESSEY = 73,
    BARCODE_FORMAT_DAFT = 74,
    BARCODE_FORMAT_DPD = 75,
    BARCODE_FORMAT_ISBN_13 = 76,
    BARCODE_FORMAT_ISSN = 77,
    BARCODE_FORMAT_JAN_13 = 78,
    BARCODE_FORMAT_NEC_2_OF_5 = 79,
    BARCODE_FORMAT_UPU_ID_TAG = 80,
    BARCODE_FORMAT_POSICODE = 81,
    BARCODE_FORMAT_QR_CODE = 82,
    BARCODE_FORMAT_MICRO_QR_CODE = 83,
    BARCODE_FORMAT_DATA_MATRIX = 84,
    BARCODE_FORMAT_AZTEC_CODE = 85,
    BARCODE_FORMAT_PDF417 = 86,
    BARCODE_FORMAT_COMPACT_PDF417 = 87,
    BARCODE_FORMAT_MAXICODE = 88,
    BARCODE_FORMAT_MICRO_PDF417 = 89,
    BARCODE_FORMAT_RMQR_CODE = 90,
    BARCODE_FORMAT_DOTCODE = 91,
    BARCODE_FORMAT_HAN_XIN = 92,
    BARCODE_FORMAT_GRID_MATRIX = 93,
    BARCODE_FORMAT_CODE_ONE = 94,
    BARCODE_FORMAT_GS1_COMPOSITE_CCA = 95,
    BARCODE_FORMAT_GS1_COMPOSITE_CCB = 96,
    BARCODE_FORMAT_GS1_COMPOSITE_CCC = 97,
    BARCODE_FORMAT_QR_CODE_MODEL_1 = 98,
    BARCODE_FORMAT_ULTRACODE = 99,
    BARCODE_FORMAT_JAB_CODE = 100
} barcode_format_t;

typedef struct barcode_rect {
    int32_t x;
    int32_t y;
    int32_t width;
    int32_t height;
} barcode_rect_t;

typedef struct barcode_result {
    barcode_format_t format;
    const uint8_t *payload;
    size_t payload_length;
    const char *text;
    int32_t orientation_degrees;
    barcode_rect_t bounding_box;
    const char *decoder_id;
} barcode_result_t;

/**
 * @brief Backward-compatible Macro PDF417 metadata (ISO/IEC 15438 §5.4.4).
 * Strings point into the owning barcode_result_list_t and remain valid until
 * barcode_engine_free_results() is called.
 */
typedef struct barcode_macro_pdf417_info {
    int32_t segment_index;
    int32_t segment_count; /* -1 if not present */
    int32_t is_last_segment;
    const char *file_id;
    const char *filename;  /* NULL if not present */
    const char *timestamp; /* NULL if not present */
    const char *sender;    /* NULL if not present */
    const char *addressee; /* NULL if not present */
    int64_t file_size;     /* -1 if not present */
    int32_t checksum;      /* -1 if not present */
} barcode_macro_pdf417_info_t;

typedef enum barcode_scan_mode {
    BARCODE_SCAN_MODE_DEFAULT = 0,
    BARCODE_SCAN_MODE_FAST = 1,
    BARCODE_SCAN_MODE_BALANCED = 2,
    BARCODE_SCAN_MODE_ROBUST = 3
} barcode_scan_mode_t;

typedef enum barcode_text_mode {
    BARCODE_TEXT_MODE_PLAIN = 0,
    BARCODE_TEXT_MODE_ESCAPED = 1,
    BARCODE_TEXT_MODE_HEX = 2,
    BARCODE_TEXT_MODE_HRI = 3,
    BARCODE_TEXT_MODE_ECI = 4
} barcode_text_mode_t;

typedef enum barcode_charset {
    BARCODE_CHARSET_AUTO = 0,
    BARCODE_CHARSET_UTF8 = 1,
    BARCODE_CHARSET_ISO_8859_1 = 2,
    BARCODE_CHARSET_ASCII = 3,
    BARCODE_CHARSET_BINARY = 4
} barcode_charset_t;

/**
 * @brief ABI-compatible decode options. Always initialize with
 *        barcode_decode_options_init() before overriding fields.
 */
typedef struct barcode_decode_options {
    uint32_t struct_size;     /* Must be set to sizeof(barcode_decode_options_t) */
    int32_t max_results;      /* 0 = unlimited; >0 = stop early once reached */
    int32_t enable_inverted;  /* Non-zero to scan inverted reflectance (default 1) */
    int32_t enable_downscale; /* Non-zero to try 2x/3x/4x downscale for large frames (default 1) */
    int32_t enable_adaptive;  /* Non-zero to run adaptive threshold fallback (default 1) */
    int32_t min_contrast_range; /* Early-reject frames with (max - min) <= value (default 10; 0
                                   disables) */
    int32_t orientation_hint;   /* 0 = auto; 90/180/270 = prioritize that rotation */
    int32_t flags;              /* Reserved for future use; must be 0 */
    int32_t scan_mode;          /* barcode_scan_mode_t (default 0 = DEFAULT/BALANCED) */
    barcode_rect_t roi; /* {0,0,0,0} = full frame; positive w/h crops zero-copy & remaps bboxes */
    const barcode_format_t *allowed_formats; /* NULL = all formats allowed */
    size_t allowed_format_count;             /* 0 = all formats allowed */
    int32_t enable_denoise; /* Non-zero to run 3x3 morphological closing denoise fallback on 2D */
    int32_t is_pure;        /* Non-zero for pure single-barcode fast path (skips fallbacks) */
    int32_t text_mode;      /* barcode_text_mode_t (default 0 = PLAIN) */
    int32_t character_set;  /* barcode_charset_t (default 0 = AUTO) */
    int32_t min_confidence; /* 0..100; drop symbols below threshold (default 0) */
} barcode_decode_options_t;

#ifdef __cplusplus
}
#endif

#endif /* BARCODE_TYPES_H */
