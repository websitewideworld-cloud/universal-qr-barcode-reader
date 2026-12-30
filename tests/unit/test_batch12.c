#include "barcode/barcode.h"

#include <assert.h>
#include <stdint.h>
#include <string.h>

static void render_runs(uint8_t *buf, int32_t width, int32_t height, const int *widths, int n) {
    memset(buf, 255, (size_t)(width * height));
    int x = 0;
    for (int i = 0; i < n; ++i) {
        int is_bar = (i % 2 == 1);
        for (int dx = 0; dx < widths[i] && x < width; ++dx, ++x) {
            if (is_bar) {
                for (int y = 0; y < height; ++y) {
                    buf[y * width + x] = 0;
                }
            }
        }
    }
}

static void render_postal(uint8_t *buf, int32_t width, int32_t height, const char *states) {
    memset(buf, 255, (size_t)(width * height));
    int32_t x = 4;
    for (size_t i = 0; states[i] != '\0'; ++i) {
        int32_t y0 = (states[i] == 'F' || states[i] == 'A') ? 2 : (height / 3);
        int32_t y1 = (states[i] == 'F' || states[i] == 'D') ? (height - 2) : (2 * height / 3);
        for (int32_t y = y0; y < y1; ++y) {
            for (int32_t dx = 0; dx < 2 && x + dx < width; ++dx) {
                buf[y * width + x + dx] = 0;
            }
        }
        x += 4;
    }
}

int main(void) {
    barcode_engine_t *engine = barcode_engine_create();
    assert(engine != NULL);
    assert(barcode_engine_get_supported_formats(NULL, 0) >= 100);

    /* NEC 2 of 5 "0": Start(3,1,1), space(1), '0'(3,3,1,1,1), space(1), Stop(1,1,3) */
    {
        const int widths[] = {10, 3, 1, 1, 1, 3, 3, 1, 1, 1, 1, 1, 1, 3, 10};
        uint8_t img[64 * 16];
        render_runs(img, 64, 16, widths, (int)(sizeof(widths) / sizeof(widths[0])));
        barcode_result_list_t *results = NULL;
        assert(barcode_engine_decode_gray(engine, img, 64, 16, 64, &results) == BARCODE_STATUS_OK);
        assert(barcode_engine_get_result_count(results) == 1);
        barcode_result_t res;
        assert(barcode_engine_get_result(results, 0, &res) == BARCODE_STATUS_OK);
        assert(res.format == BARCODE_FORMAT_NEC_2_OF_5);
        assert(strcmp(res.text, "0") == 0);
        barcode_engine_free_results(results);
    }

    /* Verify UPU_ID_TAG is registered in public API and arbitrary 30-bar noise is rejected */
    {
        barcode_format_t formats[128];
        size_t n = barcode_engine_get_supported_formats(formats, 128);
        assert(n >= 100 && n <= 128);
        int found_upu = 0;
        for (size_t i = 0; i < n; ++i) {
            if (formats[i] == BARCODE_FORMAT_UPU_ID_TAG) {
                found_upu = 1;
            }
        }
        assert(found_upu == 1);

        const char *bars = "FADTFADTFADTFADTFADTFADTFADTFA";
        uint8_t img[130 * 30];
        render_postal(img, 130, 30, bars);
        barcode_result_list_t *results = NULL;
        assert(barcode_engine_decode_gray(engine, img, 130, 30, 130, &results) ==
               BARCODE_STATUS_OK);
        size_t cnt = barcode_engine_get_result_count(results);
        for (size_t i = 0; i < cnt; ++i) {
            barcode_result_t res;
            assert(barcode_engine_get_result(results, i, &res) == BARCODE_STATUS_OK);
            assert(res.format != BARCODE_FORMAT_UPU_ID_TAG);
        }
        barcode_engine_free_results(results);
    }

    barcode_engine_destroy(engine);
    return 0;
}
