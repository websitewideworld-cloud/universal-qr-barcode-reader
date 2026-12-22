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
    assert(barcode_engine_get_supported_formats(NULL, 0) >= 72);

    /* Swiss Post 18-digit domestic Code 128 Set C: "994212345612345678" */
    {
        const int widths[] = {10, 2, 1, 1, 2, 3, 2, 1, 1, 3, 1, 4, 1, 1, 1, 2, 1, 3, 3,
                              1,  1, 2, 2, 3, 2, 1, 3, 1, 1, 2, 3, 3, 3, 1, 1, 2, 1, 1,
                              1,  2, 2, 3, 2, 1, 3, 1, 1, 2, 3, 3, 3, 1, 1, 2, 1, 2, 4,
                              1,  1, 1, 2, 1, 3, 2, 1, 1, 3, 2, 3, 3, 1, 1, 1, 2, 10};
        uint8_t img[180 * 20];
        render_runs(img, 180, 20, widths, (int)(sizeof(widths) / sizeof(widths[0])));
        barcode_result_list_t *results = NULL;
        assert(barcode_engine_decode_gray(engine, img, 180, 20, 180, &results) ==
               BARCODE_STATUS_OK);
        size_t cnt = barcode_engine_get_result_count(results);
        assert(cnt >= 1);
        int found_swiss = 0;
        for (size_t i = 0; i < cnt; ++i) {
            barcode_result_t res;
            assert(barcode_engine_get_result(results, i, &res) == BARCODE_STATUS_OK);
            if (res.format == BARCODE_FORMAT_SWISS_POST) {
                assert(strcmp(res.text, "994212345612345678") == 0);
                found_swiss = 1;
            }
        }
        assert(found_swiss == 1);
        barcode_engine_free_results(results);
    }

    /* Negative: synthetic 40-bar noise must not falsely trigger Swiss Post */
    {
        const char *bars = "FADTFADTFADTFADTFADTFADTFADTFADTFADTFADT";
        uint8_t img[170 * 30];
        render_postal(img, 170, 30, bars);
        barcode_result_list_t *results = NULL;
        assert(barcode_engine_decode_gray(engine, img, 170, 30, 170, &results) ==
               BARCODE_STATUS_OK);
        size_t cnt = barcode_engine_get_result_count(results);
        for (size_t i = 0; i < cnt; ++i) {
            barcode_result_t res;
            assert(barcode_engine_get_result(results, i, &res) == BARCODE_STATUS_OK);
            assert(res.format != BARCODE_FORMAT_SWISS_POST);
        }
        barcode_engine_free_results(results);
    }

    barcode_engine_destroy(engine);
    return 0;
}
