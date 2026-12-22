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

int main(void) {
    barcode_engine_t *engine = barcode_engine_create();
    assert(engine != NULL);

    /* EAN-8: "40170725" (L: 4,0,1,7; R: 0,7,2,5) */
    {
        const int widths[] = {10, 1, 1, 1, 1, 1, 3, 2, 3, 2, 1, 1, 2, 2, 2, 1, 1, 3, 1, 2, 1, 1, 1,
                              1,  1, 3, 2, 1, 1, 1, 3, 1, 2, 2, 1, 2, 2, 1, 2, 3, 1, 1, 1, 1, 10};
        uint8_t img[120 * 16];
        render_runs(img, 120, 16, widths, (int)(sizeof(widths) / sizeof(widths[0])));
        barcode_result_list_t *results = NULL;
        assert(barcode_engine_decode_gray(engine, img, 120, 16, 120, &results) ==
               BARCODE_STATUS_OK);
        assert(barcode_engine_get_result_count(results) == 1);
        barcode_result_t res;
        assert(barcode_engine_get_result(results, 0, &res) == BARCODE_STATUS_OK);
        assert(res.format == BARCODE_FORMAT_EAN_8);
        assert(strcmp(res.text, "40170725") == 0);
        barcode_engine_free_results(results);
    }

    /* UPC-E: "01234565" (ns=0, check=5 -> parity 100110 -> G,L,L,G,G,L for 1,2,3,4,5,6) */
    {
        const int widths[] = {10, 1, 1, 1, 1, 2, 2, 2, 2, 1, 2, 2, 1, 4, 1, 1, 2, 3,
                              1,  1, 1, 3, 2, 1, 1, 1, 1, 4, 1, 1, 1, 1, 1, 1, 10};
        uint8_t img[100 * 16];
        render_runs(img, 100, 16, widths, (int)(sizeof(widths) / sizeof(widths[0])));
        barcode_result_list_t *results = NULL;
        assert(barcode_engine_decode_gray(engine, img, 100, 16, 100, &results) ==
               BARCODE_STATUS_OK);
        assert(barcode_engine_get_result_count(results) == 1);
        barcode_result_t res;
        assert(barcode_engine_get_result(results, 0, &res) == BARCODE_STATUS_OK);
        assert(res.format == BARCODE_FORMAT_UPC_E);
        assert(strcmp(res.text, "01234565") == 0);
        barcode_engine_free_results(results);
    }

    barcode_engine_destroy(engine);
    return 0;
}
