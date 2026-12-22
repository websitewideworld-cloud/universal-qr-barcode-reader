#include "barcode/barcode.h"

#include <assert.h>
#include <stdint.h>
#include <string.h>

/* Standard 2 of 5 for "1" (Start: 3,1,3,1,1; space 1; '1'=3,1,1,1,1,1,1,1,3; space 1; Stop:
 * 3,1,1,1,3) */
static void render_std2of5_1(uint8_t *buf, int32_t width, int32_t height, int32_t scale,
                             int reverse) {
    const int widths[] = {10, 3, 1, 3, 1, 1, 1, 3, 1, 1, 1, 1, 1, 1, 1, 3, 1, 3, 1, 1, 1, 3, 10};
    const int n = (int)(sizeof(widths) / sizeof(widths[0]));
    memset(buf, 255, (size_t)(width * height));

    int x = 0;
    for (int i = 0; i < n; ++i) {
        int idx = reverse ? (n - 1 - i) : i;
        int is_bar = (idx % 2 == 1);
        int w = widths[idx] * scale;
        for (int dx = 0; dx < w && x < width; ++dx, ++x) {
            if (is_bar) {
                for (int y = 0; y < height; ++y) {
                    buf[y * width + x] = 0;
                }
            }
        }
    }
}

int main(void) {
    barcode_engine_t *engine = barcode_engine_create();
    assert(engine != NULL);

    {
        const int32_t w = 64, h = 16;
        uint8_t img[64 * 16];
        render_std2of5_1(img, w, h, 1, 0);

        barcode_result_list_t *results = NULL;
        assert(barcode_engine_decode_gray(engine, img, w, h, w, &results) == BARCODE_STATUS_OK);
        assert(barcode_engine_get_result_count(results) == 1);

        barcode_result_t res;
        assert(barcode_engine_get_result(results, 0, &res) == BARCODE_STATUS_OK);
        assert(res.format == BARCODE_FORMAT_CODE_2_OF_5_STANDARD);
        assert(strcmp(res.text, "1") == 0);
        assert(res.orientation_degrees == 0);
        barcode_engine_free_results(results);
    }

    {
        const int32_t w = 128, h = 20;
        uint8_t img[128 * 20];
        render_std2of5_1(img, w, h, 2, 1);

        barcode_result_list_t *results = NULL;
        assert(barcode_engine_decode_gray(engine, img, w, h, w, &results) == BARCODE_STATUS_OK);
        assert(barcode_engine_get_result_count(results) == 1);

        barcode_result_t res;
        assert(barcode_engine_get_result(results, 0, &res) == BARCODE_STATUS_OK);
        assert(res.format == BARCODE_FORMAT_CODE_2_OF_5_STANDARD);
        assert(strcmp(res.text, "1") == 0);
        assert(res.orientation_degrees == 180);
        barcode_engine_free_results(results);
    }

    barcode_engine_destroy(engine);
    return 0;
}
