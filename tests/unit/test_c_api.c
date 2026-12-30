#include "barcode/barcode.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define REQUIRE(cond)                                                                              \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                        \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

/* Renders Code 39 "*A1*" with narrow=1, wide=3, inter-char space=1 */
static void render_code39_a1(uint8_t *buf, int32_t width, int32_t height, int32_t scale,
                             int invert) {
    const int widths[] = {10, 1, 3, 1, 1, 3, 1, 3, 1, 1, 1, 3, 1, 1, 1, 1, 3, 1, 1, 3, 1,
                          3,  1, 1, 3, 1, 1, 1, 1, 3, 1, 1, 3, 1, 1, 3, 1, 3, 1, 1, 10};
    const int n = (int)(sizeof(widths) / sizeof(widths[0]));
    const uint8_t bg = invert ? 0 : 255;
    const uint8_t fg = invert ? 255 : 0;
    memset(buf, bg, (size_t)(width * height));

    int x = 0;
    for (int i = 0; i < n; ++i) {
        int is_bar = (i % 2 == 1);
        int w = widths[i] * scale;
        for (int dx = 0; dx < w && x < width; ++dx, ++x) {
            if (is_bar) {
                for (int y = 0; y < height; ++y) {
                    buf[y * width + x] = fg;
                }
            }
        }
    }
}

int main(void) {
    REQUIRE(strcmp(barcode_engine_get_version(), BARCODE_VERSION_STRING) == 0);

    /* Safe no-op on NULL */
    barcode_decode_options_init(NULL);

    barcode_engine_t *engine = barcode_engine_create();
    REQUIRE(engine != NULL);

    barcode_result_list_t *results = NULL;
    barcode_status_t st = barcode_engine_decode_gray(engine, NULL, 16, 16, 16, &results);
    REQUIRE(st == BARCODE_STATUS_INVALID_ARGUMENT);
    REQUIRE(results == NULL);

    uint8_t blank[16 * 16] = {0};
    st = barcode_engine_decode_gray(engine, blank, 16, 16, 16, &results);
    REQUIRE(st == BARCODE_STATUS_NOT_FOUND);
    REQUIRE(results != NULL);
    REQUIRE(barcode_engine_get_result_count(results) == 0);

    barcode_engine_free_results(results);
    results = NULL;

    /* Uniform / low-contrast early rejection with ABI-compatible options */
    barcode_decode_options_t opts;
    barcode_decode_options_init(&opts);
    REQUIRE(opts.struct_size == sizeof(barcode_decode_options_t));
    REQUIRE(opts.min_contrast_range == 10);

    uint8_t low_contrast[64 * 64];
    for (size_t i = 0; i < sizeof(low_contrast); ++i) {
        low_contrast[i] = (uint8_t)(120 + (i % 8)); /* range = 7 <= 10 */
    }
    st = barcode_engine_decode_gray_with_options(engine, low_contrast, 64, 64, 64, &opts, &results);
    REQUIRE(st == BARCODE_STATUS_NOT_FOUND);
    REQUIRE(results != NULL);
    REQUIRE(barcode_engine_get_result_count(results) == 0);
    barcode_engine_free_results(results);
    results = NULL;

    /* min_contrast_range = 0 disables early rejection and still returns NOT_FOUND on blank */
    {
        barcode_decode_options_t no_contrast_opts = opts;
        no_contrast_opts.min_contrast_range = 0;
        st = barcode_engine_decode_gray_with_options(engine, blank, 16, 16, 16, &no_contrast_opts,
                                                     &results);
        REQUIRE(st == BARCODE_STATUS_NOT_FOUND);
        REQUIRE(results != NULL);
        REQUIRE(barcode_engine_get_result_count(results) == 0);
        barcode_engine_free_results(results);
        results = NULL;
    }

    /* Code 39 "*A1*" options coverage */
    {
        const int32_t w = 96, h = 16;
        uint8_t img[96 * 16];
        render_code39_a1(img, w, h, 1, 0);

        /* Default options */
        st = barcode_engine_decode_gray_with_options(engine, img, w, h, w, &opts, &results);
        REQUIRE(st == BARCODE_STATUS_OK);
        REQUIRE(barcode_engine_get_result_count(results) == 1);
        barcode_result_t res;
        st = barcode_engine_get_result(results, 0, &res);
        REQUIRE(st == BARCODE_STATUS_OK);
        REQUIRE(res.format == BARCODE_FORMAT_CODE_39);
        REQUIRE(strcmp(res.text, "A1") == 0);
        barcode_engine_free_results(results);
        results = NULL;

        /* max_results = 1 */
        barcode_decode_options_t max1_opts = opts;
        max1_opts.max_results = 1;
        st = barcode_engine_decode_gray_with_options(engine, img, w, h, w, &max1_opts, &results);
        REQUIRE(st == BARCODE_STATUS_OK);
        REQUIRE(barcode_engine_get_result_count(results) == 1);
        barcode_engine_free_results(results);
        results = NULL;

        /* enable_adaptive = 0 (fast mode) still decodes clean Code 39 */
        barcode_decode_options_t fast_opts = opts;
        fast_opts.enable_adaptive = 0;
        st = barcode_engine_decode_gray_with_options(engine, img, w, h, w, &fast_opts, &results);
        REQUIRE(st == BARCODE_STATUS_OK);
        REQUIRE(barcode_engine_get_result_count(results) == 1);
        st = barcode_engine_get_result(results, 0, &res);
        REQUIRE(st == BARCODE_STATUS_OK);
        REQUIRE(strcmp(res.text, "A1") == 0);
        barcode_engine_free_results(results);
        results = NULL;

        /* Partial struct_size (backward-compatible older caller) applies defaults */
        barcode_decode_options_t partial_opts;
        memset(&partial_opts, 0, sizeof(partial_opts));
        partial_opts.struct_size = (uint32_t)sizeof(uint32_t);
        st = barcode_engine_decode_gray_with_options(engine, img, w, h, w, &partial_opts, &results);
        REQUIRE(st == BARCODE_STATUS_OK);
        REQUIRE(barcode_engine_get_result_count(results) == 1);
        barcode_engine_free_results(results);
        results = NULL;

        /* RGBA8888 decode_image_with_options */
        uint8_t rgba[96 * 16 * 4];
        for (int32_t i = 0; i < w * h; ++i) {
            rgba[i * 4 + 0] = img[i];
            rgba[i * 4 + 1] = img[i];
            rgba[i * 4 + 2] = img[i];
            rgba[i * 4 + 3] = 255;
        }
        st = barcode_engine_decode_image_with_options(
            engine, rgba, w, h, w * 4, BARCODE_PIXEL_FORMAT_RGBA8888, &opts, &results);
        REQUIRE(st == BARCODE_STATUS_OK);
        REQUIRE(barcode_engine_get_result_count(results) == 1);
        st = barcode_engine_get_result(results, 0, &res);
        REQUIRE(st == BARCODE_STATUS_OK);
        REQUIRE(res.format == BARCODE_FORMAT_CODE_39);
        REQUIRE(strcmp(res.text, "A1") == 0);
        barcode_engine_free_results(results);
        results = NULL;

        /* Inverted Code 39: enable_inverted = 0 vs enable_inverted = 1 */
        uint8_t inv_img[96 * 16];
        render_code39_a1(inv_img, w, h, 1, 1);

        barcode_decode_options_t no_inv_opts = opts;
        no_inv_opts.enable_inverted = 0;
        st = barcode_engine_decode_gray_with_options(engine, inv_img, w, h, w, &no_inv_opts,
                                                     &results);
        REQUIRE(st == BARCODE_STATUS_NOT_FOUND);
        REQUIRE(barcode_engine_get_result_count(results) == 0);
        barcode_engine_free_results(results);
        results = NULL;

        barcode_decode_options_t inv_opts = opts;
        inv_opts.enable_inverted = 1;
        st = barcode_engine_decode_gray_with_options(engine, inv_img, w, h, w, &inv_opts, &results);
        REQUIRE(st == BARCODE_STATUS_OK);
        REQUIRE(barcode_engine_get_result_count(results) == 1);
        st = barcode_engine_get_result(results, 0, &res);
        REQUIRE(st == BARCODE_STATUS_OK);
        REQUIRE(res.format == BARCODE_FORMAT_CODE_39);
        REQUIRE(strcmp(res.text, "A1") == 0);
        barcode_engine_free_results(results);
        results = NULL;

        /* scan_mode coverage: FAST, BALANCED, ROBUST, and invalid */
        const barcode_scan_mode_t modes[] = {BARCODE_SCAN_MODE_FAST, BARCODE_SCAN_MODE_BALANCED,
                                             BARCODE_SCAN_MODE_ROBUST};
        for (size_t i = 0; i < sizeof(modes) / sizeof(modes[0]); ++i) {
            barcode_decode_options_t mode_opts = opts;
            mode_opts.scan_mode = (int32_t)modes[i];
            st = barcode_engine_decode_gray_with_options(engine, img, w, h, w, &mode_opts,
                                                         &results);
            REQUIRE(st == BARCODE_STATUS_OK);
            REQUIRE(barcode_engine_get_result_count(results) == 1);
            st = barcode_engine_get_result(results, 0, &res);
            REQUIRE(st == BARCODE_STATUS_OK);
            REQUIRE(strcmp(res.text, "A1") == 0);
            barcode_engine_free_results(results);
            results = NULL;
        }
        barcode_decode_options_t bad_mode_opts = opts;
        bad_mode_opts.scan_mode = 99;
        st = barcode_engine_decode_gray_with_options(engine, img, w, h, w, &bad_mode_opts,
                                                     &results);
        REQUIRE(st == BARCODE_STATUS_INVALID_ARGUMENT);

        /* allowed_formats filtering */
        const barcode_format_t only_c39[] = {BARCODE_FORMAT_CODE_39};
        barcode_decode_options_t fmt_opts = opts;
        fmt_opts.allowed_formats = only_c39;
        fmt_opts.allowed_format_count = 1;
        st = barcode_engine_decode_gray_with_options(engine, img, w, h, w, &fmt_opts, &results);
        REQUIRE(st == BARCODE_STATUS_OK);
        REQUIRE(barcode_engine_get_result_count(results) == 1);
        st = barcode_engine_get_result(results, 0, &res);
        REQUIRE(st == BARCODE_STATUS_OK);
        REQUIRE(res.format == BARCODE_FORMAT_CODE_39);
        REQUIRE(strcmp(res.text, "A1") == 0);
        barcode_engine_free_results(results);
        results = NULL;

        const barcode_format_t only_qr[] = {BARCODE_FORMAT_QR_CODE};
        fmt_opts = opts;
        fmt_opts.allowed_formats = only_qr;
        fmt_opts.allowed_format_count = 1;
        st = barcode_engine_decode_gray_with_options(engine, img, w, h, w, &fmt_opts, &results);
        REQUIRE(st == BARCODE_STATUS_NOT_FOUND);
        REQUIRE(barcode_engine_get_result_count(results) == 0);
        barcode_engine_free_results(results);
        results = NULL;

        fmt_opts = opts;
        fmt_opts.allowed_formats = NULL;
        fmt_opts.allowed_format_count = 1;
        st = barcode_engine_decode_gray_with_options(engine, img, w, h, w, &fmt_opts, &results);
        REQUIRE(st == BARCODE_STATUS_INVALID_ARGUMENT);

        /* Legacy 32-byte ABI struct_size backward compatibility */
        barcode_decode_options_t legacy_opts;
        memset(&legacy_opts, 0, sizeof(legacy_opts));
        legacy_opts.struct_size = 32;
        legacy_opts.enable_inverted = 1;
        legacy_opts.enable_downscale = 1;
        legacy_opts.enable_adaptive = 1;
        legacy_opts.min_contrast_range = 10;
        st = barcode_engine_decode_gray_with_options(engine, img, w, h, w, &legacy_opts, &results);
        REQUIRE(st == BARCODE_STATUS_OK);
        REQUIRE(barcode_engine_get_result_count(results) == 1);
        st = barcode_engine_get_result(results, 0, &res);
        REQUIRE(st == BARCODE_STATUS_OK);
        REQUIRE(strcmp(res.text, "A1") == 0);
        barcode_engine_free_results(results);
        results = NULL;

        /* Partial struct_size ending after allowed_format_count (pre-extension ABI) */
        {
            barcode_decode_options_t pre_ext_opts;
            memset(&pre_ext_opts, 0, sizeof(pre_ext_opts));
            pre_ext_opts.struct_size =
                (uint32_t)offsetof(barcode_decode_options_t, enable_denoise);
            pre_ext_opts.enable_inverted = 1;
            pre_ext_opts.enable_downscale = 1;
            pre_ext_opts.enable_adaptive = 1;
            pre_ext_opts.min_contrast_range = 10;
            st = barcode_engine_decode_gray_with_options(engine, img, w, h, w, &pre_ext_opts,
                                                         &results);
            REQUIRE(st == BARCODE_STATUS_OK);
            REQUIRE(barcode_engine_get_result_count(results) == 1);
            st = barcode_engine_get_result(results, 0, &res);
            REQUIRE(st == BARCODE_STATUS_OK);
            REQUIRE(res.format == BARCODE_FORMAT_CODE_39);
            REQUIRE(strcmp(res.text, "A1") == 0);
            barcode_engine_free_results(results);
            results = NULL;
        }

        /* Inverted Code 39 without allowed_formats (regression for matrix_2of5 hijack) */
        {
            static uint8_t big_inv[640 * 240];
            render_code39_a1(big_inv, 640, 240, 4, 1);
            st = barcode_engine_decode_gray_with_options(engine, big_inv, 640, 240, 640, &opts,
                                                         &results);
            REQUIRE(st == BARCODE_STATUS_OK);
            REQUIRE(barcode_engine_get_result_count(results) == 1);
            st = barcode_engine_get_result(results, 0, &res);
            REQUIRE(st == BARCODE_STATUS_OK);
            REQUIRE(res.format == BARCODE_FORMAT_CODE_39);
            REQUIRE(strcmp(res.text, "A1") == 0);
            barcode_engine_free_results(results);
            results = NULL;
        }

        /* Confidence scoring, min_confidence filtering, and invalid arguments */
        {
            int32_t conf = 0;
            REQUIRE(barcode_engine_get_result_confidence(NULL, 0, &conf) ==
                    BARCODE_STATUS_INVALID_ARGUMENT);

            st = barcode_engine_decode_gray_with_options(engine, img, w, h, w, &opts, &results);
            REQUIRE(st == BARCODE_STATUS_OK);
            REQUIRE(barcode_engine_get_result_count(results) == 1);
            REQUIRE(barcode_engine_get_result_confidence(results, 0, &conf) == BARCODE_STATUS_OK);
            REQUIRE(conf >= 1 && conf <= 100);
            REQUIRE(barcode_engine_get_result_confidence(results, 1, &conf) ==
                    BARCODE_STATUS_INVALID_ARGUMENT);
            barcode_engine_free_results(results);
            results = NULL;

            barcode_decode_options_t conf_opts = opts;
            conf_opts.min_confidence = 100;
            st =
                barcode_engine_decode_gray_with_options(engine, img, w, h, w, &conf_opts, &results);
            REQUIRE(st == BARCODE_STATUS_NOT_FOUND);
            REQUIRE(barcode_engine_get_result_count(results) == 0);
            barcode_engine_free_results(results);
            results = NULL;

            conf_opts.min_confidence = 101;
            st =
                barcode_engine_decode_gray_with_options(engine, img, w, h, w, &conf_opts, &results);
            REQUIRE(st == BARCODE_STATUS_INVALID_ARGUMENT);

            conf_opts.min_confidence = -1;
            st =
                barcode_engine_decode_gray_with_options(engine, img, w, h, w, &conf_opts, &results);
            REQUIRE(st == BARCODE_STATUS_INVALID_ARGUMENT);
        }

        /* is_pure = 1: clean succeeds, inverted skips fallback and returns NOT_FOUND */
        {
            barcode_decode_options_t pure_opts = opts;
            pure_opts.is_pure = 1;
            st =
                barcode_engine_decode_gray_with_options(engine, img, w, h, w, &pure_opts, &results);
            REQUIRE(st == BARCODE_STATUS_OK);
            REQUIRE(barcode_engine_get_result_count(results) == 1);
            st = barcode_engine_get_result(results, 0, &res);
            REQUIRE(st == BARCODE_STATUS_OK);
            REQUIRE(res.format == BARCODE_FORMAT_CODE_39);
            REQUIRE(strcmp(res.text, "A1") == 0);
            barcode_engine_free_results(results);
            results = NULL;

            st = barcode_engine_decode_gray_with_options(engine, inv_img, w, h, w, &pure_opts,
                                                         &results);
            REQUIRE(st == BARCODE_STATUS_NOT_FOUND);
            REQUIRE(barcode_engine_get_result_count(results) == 0);
            barcode_engine_free_results(results);
            results = NULL;
        }

        /* enable_denoise = 1: accepted cleanly and decodes clean Code 39 */
        {
            barcode_decode_options_t denoise_opts = opts;
            denoise_opts.enable_denoise = 1;
            st = barcode_engine_decode_gray_with_options(engine, img, w, h, w, &denoise_opts,
                                                         &results);
            REQUIRE(st == BARCODE_STATUS_OK);
            REQUIRE(barcode_engine_get_result_count(results) == 1);
            st = barcode_engine_get_result(results, 0, &res);
            REQUIRE(st == BARCODE_STATUS_OK);
            REQUIRE(strcmp(res.text, "A1") == 0);
            barcode_engine_free_results(results);
            results = NULL;
        }

        /* text_mode: HEX, ESCAPED, HRI, ECI, and invalid */
        {
            barcode_decode_options_t tm_opts = opts;
            tm_opts.text_mode = BARCODE_TEXT_MODE_HEX;
            st = barcode_engine_decode_gray_with_options(engine, img, w, h, w, &tm_opts, &results);
            REQUIRE(st == BARCODE_STATUS_OK);
            REQUIRE(barcode_engine_get_result_count(results) == 1);
            st = barcode_engine_get_result(results, 0, &res);
            REQUIRE(st == BARCODE_STATUS_OK);
            REQUIRE(strcmp(res.text, "41 31") == 0);
            REQUIRE(res.payload_length == 2);
            REQUIRE(memcmp(res.payload, "A1", 2) == 0);
            barcode_engine_free_results(results);
            results = NULL;

            const int32_t text_modes[] = {BARCODE_TEXT_MODE_ESCAPED, BARCODE_TEXT_MODE_HRI,
                                          BARCODE_TEXT_MODE_ECI};
            for (size_t i = 0; i < sizeof(text_modes) / sizeof(text_modes[0]); ++i) {
                tm_opts.text_mode = text_modes[i];
                st = barcode_engine_decode_gray_with_options(engine, img, w, h, w, &tm_opts,
                                                             &results);
                REQUIRE(st == BARCODE_STATUS_OK);
                REQUIRE(barcode_engine_get_result_count(results) == 1);
                st = barcode_engine_get_result(results, 0, &res);
                REQUIRE(st == BARCODE_STATUS_OK);
                REQUIRE(strcmp(res.text, "A1") == 0);
                barcode_engine_free_results(results);
                results = NULL;
            }

            tm_opts.text_mode = 99;
            st = barcode_engine_decode_gray_with_options(engine, img, w, h, w, &tm_opts, &results);
            REQUIRE(st == BARCODE_STATUS_INVALID_ARGUMENT);
        }

        /* character_set: AUTO, UTF8, ISO_8859_1, ASCII, BINARY, and invalid */
        {
            const int32_t charsets[] = {BARCODE_CHARSET_AUTO, BARCODE_CHARSET_UTF8,
                                        BARCODE_CHARSET_ISO_8859_1, BARCODE_CHARSET_ASCII,
                                        BARCODE_CHARSET_BINARY};
            barcode_decode_options_t cs_opts = opts;
            for (size_t i = 0; i < sizeof(charsets) / sizeof(charsets[0]); ++i) {
                cs_opts.character_set = charsets[i];
                st = barcode_engine_decode_gray_with_options(engine, img, w, h, w, &cs_opts,
                                                             &results);
                REQUIRE(st == BARCODE_STATUS_OK);
                REQUIRE(barcode_engine_get_result_count(results) == 1);
                st = barcode_engine_get_result(results, 0, &res);
                REQUIRE(st == BARCODE_STATUS_OK);
                REQUIRE(strcmp(res.text, "A1") == 0);
                barcode_engine_free_results(results);
                results = NULL;
            }

            cs_opts.character_set = 99;
            st = barcode_engine_decode_gray_with_options(engine, img, w, h, w, &cs_opts, &results);
            REQUIRE(st == BARCODE_STATUS_INVALID_ARGUMENT);
        }
    }

    /* Zero-copy ROI cropping and bounding-box remapping */
    {
        const int32_t cw = 200, ch = 80;
        const int32_t bw = 96, bh = 16;
        uint8_t canvas[200 * 80];
        uint8_t bar[96 * 16];
        memset(canvas, 255, sizeof(canvas));
        render_code39_a1(bar, bw, bh, 1, 0);
        for (int32_t y = 0; y < bh; ++y) {
            memcpy(&canvas[(32 + y) * cw + 60], &bar[y * bw], (size_t)bw);
        }

        barcode_decode_options_t roi_opts = opts;
        roi_opts.roi.x = 50;
        roi_opts.roi.y = 20;
        roi_opts.roi.width = 120;
        roi_opts.roi.height = 40;
        st = barcode_engine_decode_gray_with_options(engine, canvas, cw, ch, cw, &roi_opts,
                                                     &results);
        REQUIRE(st == BARCODE_STATUS_OK);
        REQUIRE(barcode_engine_get_result_count(results) == 1);
        barcode_result_t res;
        st = barcode_engine_get_result(results, 0, &res);
        REQUIRE(st == BARCODE_STATUS_OK);
        REQUIRE(res.format == BARCODE_FORMAT_CODE_39);
        REQUIRE(strcmp(res.text, "A1") == 0);
        REQUIRE(res.bounding_box.x >= 50 && res.bounding_box.y >= 20);
        barcode_engine_free_results(results);
        results = NULL;

        roi_opts.roi.x = 0;
        roi_opts.roi.y = 0;
        roi_opts.roi.width = 40;
        roi_opts.roi.height = 20;
        st = barcode_engine_decode_gray_with_options(engine, canvas, cw, ch, cw, &roi_opts,
                                                     &results);
        REQUIRE(st == BARCODE_STATUS_NOT_FOUND);
        REQUIRE(barcode_engine_get_result_count(results) == 0);
        barcode_engine_free_results(results);
        results = NULL;

        roi_opts.roi.x = 250;
        roi_opts.roi.y = 0;
        roi_opts.roi.width = 20;
        roi_opts.roi.height = 20;
        st = barcode_engine_decode_gray_with_options(engine, canvas, cw, ch, cw, &roi_opts,
                                                     &results);
        REQUIRE(st == BARCODE_STATUS_INVALID_ARGUMENT);

        roi_opts.roi.x = -1;
        roi_opts.roi.y = 0;
        roi_opts.roi.width = 20;
        roi_opts.roi.height = 20;
        st = barcode_engine_decode_gray_with_options(engine, canvas, cw, ch, cw, &roi_opts,
                                                     &results);
        REQUIRE(st == BARCODE_STATUS_INVALID_ARGUMENT);
    }

    /* Invalid options checks */
    barcode_decode_options_t bad_opts = opts;
    bad_opts.struct_size = 0;
    st = barcode_engine_decode_gray_with_options(engine, blank, 16, 16, 16, &bad_opts, &results);
    REQUIRE(st == BARCODE_STATUS_INVALID_ARGUMENT);
    bad_opts = opts;
    bad_opts.max_results = -1;
    st = barcode_engine_decode_gray_with_options(engine, blank, 16, 16, 16, &bad_opts, &results);
    REQUIRE(st == BARCODE_STATUS_INVALID_ARGUMENT);
    bad_opts = opts;
    bad_opts.orientation_hint = 45;
    st = barcode_engine_decode_gray_with_options(engine, blank, 16, 16, 16, &bad_opts, &results);
    REQUIRE(st == BARCODE_STATUS_INVALID_ARGUMENT);

    REQUIRE(barcode_engine_get_supported_formats(NULL, 0) >= 1);
    barcode_engine_destroy(engine);
    return 0;
}
