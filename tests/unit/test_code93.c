#include "barcode/barcode.h"

#include <assert.h>
#include <stdint.h>
#include <string.h>

/* Code 93 for "A1": Start(47), 'A'(10), '1'(1), C=(2*10+1*1)%47=21, K=(3*10+2*1+1*21)%47=6,
 * Stop(47), TermBar(1) */
static void render_code93_a1(uint8_t *buf, int32_t width, int32_t height, int32_t scale,
                             int reverse) {
    const int widths[] = {10, 1, 1, 1, 1, 4, 1, 2, 1, 1, 1, 1, 3, 1, 1, 1, 2, 1, 3, 1,
                          1,  1, 1, 2, 3, 1, 2, 1, 3, 1, 1, 1, 1, 1, 1, 4, 1, 1, 10};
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
        const int32_t w = 80, h = 16;
        uint8_t img[80 * 16];
        render_code93_a1(img, w, h, 1, 0);

        barcode_result_list_t *results = NULL;
        assert(barcode_engine_decode_gray(engine, img, w, h, w, &results) == BARCODE_STATUS_OK);
        assert(barcode_engine_get_result_count(results) == 1);

        barcode_result_t res;
        assert(barcode_engine_get_result(results, 0, &res) == BARCODE_STATUS_OK);
        assert(res.format == BARCODE_FORMAT_CODE_93);
        assert(strcmp(res.text, "A1") == 0);
        assert(res.orientation_degrees == 0);
        barcode_engine_free_results(results);
    }

    {
        const int32_t w = 160, h = 20;
        uint8_t img[160 * 20];
        render_code93_a1(img, w, h, 2, 1);

        barcode_result_list_t *results = NULL;
        assert(barcode_engine_decode_gray(engine, img, w, h, w, &results) == BARCODE_STATUS_OK);
        assert(barcode_engine_get_result_count(results) == 1);

        barcode_result_t res;
        assert(barcode_engine_get_result(results, 0, &res) == BARCODE_STATUS_OK);
        assert(res.format == BARCODE_FORMAT_CODE_93);
        assert(strcmp(res.text, "A1") == 0);
        assert(res.orientation_degrees == 180);
        barcode_engine_free_results(results);
    }

    barcode_engine_destroy(engine);
    return 0;
}
