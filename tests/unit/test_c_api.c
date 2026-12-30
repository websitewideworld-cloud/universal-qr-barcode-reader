#include "barcode/barcode.h"

#include <assert.h>
#include <stdint.h>
#include <string.h>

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
    assert(strcmp(barcode_engine_get_version(), BARCODE_VERSION_STRING) == 0);

    /* Safe no-op on NULL */
    barcode_decode_options_init(NULL);

    barcode_engine_t *engine = barcode_engine_create();
    assert(engine != NULL);

    barcode_result_list_t *results = NULL;
    assert(barcode_engine_decode_gray(engine, NULL, 16, 16, 16, &results) ==
           BARCODE_STATUS_INVALID_ARGUMENT);
    assert(results == NULL);

    uint8_t blank[16 * 16] = {0};
    assert(barcode_engine_decode_gray(engine, blank, 16, 16, 16, &results) ==
           BARCODE_STATUS_NOT_FOUND);
    assert(results != NULL);
    assert(barcode_engine_get_result_count(results) == 0);

    barcode_engine_free_results(results);

    /* Uniform / low-contrast early rejection with ABI-compatible options */
    barcode_decode_options_t opts;
    barcode_decode_options_init(&opts);
    assert(opts.struct_size == sizeof(barcode_decode_options_t));
    assert(opts.min_contrast_range == 10);

    uint8_t low_contrast[64 * 64];
    for (size_t i = 0; i < sizeof(low_contrast); ++i) {
        low_contrast[i] = (uint8_t)(120 + (i % 8)); /* range = 7 <= 10 */
    }
    assert(barcode_engine_decode_gray_with_options(engine, low_contrast, 64, 64, 64, &opts,
                                                   &results) == BARCODE_STATUS_NOT_FOUND);
    assert(results != NULL);
    assert(barcode_engine_get_result_count(results) == 0);
    barcode_engine_free_results(results);

    /* min_contrast_range = 0 disables early rejection and still returns NOT_FOUND on blank */
    {
        barcode_decode_options_t no_contrast_opts = opts;
        no_contrast_opts.min_contrast_range = 0;
        assert(barcode_engine_decode_gray_with_options(engine, blank, 16, 16, 16, &no_contrast_opts,
                                                       &results) == BARCODE_STATUS_NOT_FOUND);
        assert(results != NULL);
        assert(barcode_engine_get_result_count(results) == 0);
        barcode_engine_free_results(results);
    }

    /* Code 39 "*A1*" options coverage */
    {
        const int32_t w = 96, h = 16;
        uint8_t img[96 * 16];
        render_code39_a1(img, w, h, 1, 0);

        /* Default options */
        assert(barcode_engine_decode_gray_with_options(engine, img, w, h, w, &opts, &results) ==
               BARCODE_STATUS_OK);
        assert(barcode_engine_get_result_count(results) == 1);
        barcode_result_t res;
        assert(barcode_engine_get_result(results, 0, &res) == BARCODE_STATUS_OK);
        assert(res.format == BARCODE_FORMAT_CODE_39);
        assert(strcmp(res.text, "A1") == 0);
        barcode_engine_free_results(results);

        /* max_results = 1 */
        barcode_decode_options_t max1_opts = opts;
        max1_opts.max_results = 1;
        assert(barcode_engine_decode_gray_with_options(engine, img, w, h, w, &max1_opts,
                                                       &results) == BARCODE_STATUS_OK);
        assert(barcode_engine_get_result_count(results) == 1);
        barcode_engine_free_results(results);

        /* enable_adaptive = 0 (fast mode) still decodes clean Code 39 */
        barcode_decode_options_t fast_opts = opts;
        fast_opts.enable_adaptive = 0;
        assert(barcode_engine_decode_gray_with_options(engine, img, w, h, w, &fast_opts,
                                                       &results) == BARCODE_STATUS_OK);
        assert(barcode_engine_get_result_count(results) == 1);
        assert(barcode_engine_get_result(results, 0, &res) == BARCODE_STATUS_OK);
        assert(strcmp(res.text, "A1") == 0);
        barcode_engine_free_results(results);

        /* Partial struct_size (backward-compatible older caller) applies defaults */
        barcode_decode_options_t partial_opts;
        memset(&partial_opts, 0, sizeof(partial_opts));
        partial_opts.struct_size = (uint32_t)sizeof(uint32_t);
        assert(barcode_engine_decode_gray_with_options(engine, img, w, h, w, &partial_opts,
                                                       &results) == BARCODE_STATUS_OK);
        assert(barcode_engine_get_result_count(results) == 1);
        barcode_engine_free_results(results);

        /* RGBA8888 decode_image_with_options */
        uint8_t rgba[96 * 16 * 4];
        for (int32_t i = 0; i < w * h; ++i) {
            rgba[i * 4 + 0] = img[i];
            rgba[i * 4 + 1] = img[i];
            rgba[i * 4 + 2] = img[i];
            rgba[i * 4 + 3] = 255;
        }
        barcode_status_t img_status = barcode_engine_decode_image_with_options(
            engine, rgba, w, h, w * 4, BARCODE_PIXEL_FORMAT_RGBA8888, &opts, &results);
        assert(img_status == BARCODE_STATUS_OK);
        assert(barcode_engine_get_result_count(results) == 1);
        assert(barcode_engine_get_result(results, 0, &res) == BARCODE_STATUS_OK);
        assert(res.format == BARCODE_FORMAT_CODE_39);
        assert(strcmp(res.text, "A1") == 0);
        barcode_engine_free_results(results);

        /* Inverted Code 39: enable_inverted = 0 vs enable_inverted = 1 */
        uint8_t inv_img[96 * 16];
        render_code39_a1(inv_img, w, h, 1, 1);

        barcode_decode_options_t no_inv_opts = opts;
        no_inv_opts.enable_inverted = 0;
        assert(barcode_engine_decode_gray_with_options(engine, inv_img, w, h, w, &no_inv_opts,
                                                       &results) == BARCODE_STATUS_NOT_FOUND);
        assert(barcode_engine_get_result_count(results) == 0);
        barcode_engine_free_results(results);

        barcode_decode_options_t inv_opts = opts;
        inv_opts.enable_inverted = 1;
        assert(barcode_engine_decode_gray_with_options(engine, inv_img, w, h, w, &inv_opts,
                                                       &results) == BARCODE_STATUS_OK);
        assert(barcode_engine_get_result_count(results) == 1);
        assert(barcode_engine_get_result(results, 0, &res) == BARCODE_STATUS_OK);
        assert(res.format == BARCODE_FORMAT_CODE_39);
        assert(strcmp(res.text, "A1") == 0);
        barcode_engine_free_results(results);
    }

    /* Invalid options checks */
    barcode_decode_options_t bad_opts = opts;
    bad_opts.struct_size = 0;
    assert(barcode_engine_decode_gray_with_options(engine, blank, 16, 16, 16, &bad_opts,
                                                   &results) == BARCODE_STATUS_INVALID_ARGUMENT);
    bad_opts = opts;
    bad_opts.max_results = -1;
    assert(barcode_engine_decode_gray_with_options(engine, blank, 16, 16, 16, &bad_opts,
                                                   &results) == BARCODE_STATUS_INVALID_ARGUMENT);
    bad_opts = opts;
    bad_opts.orientation_hint = 45;
    assert(barcode_engine_decode_gray_with_options(engine, blank, 16, 16, 16, &bad_opts,
                                                   &results) == BARCODE_STATUS_INVALID_ARGUMENT);

    assert(barcode_engine_get_supported_formats(NULL, 0) >= 1);
    barcode_engine_destroy(engine);
    return 0;
}
