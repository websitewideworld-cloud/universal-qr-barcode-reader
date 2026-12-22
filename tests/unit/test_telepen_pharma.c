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

    /* Pharmacode One-Track: value 5 = narrow(1), wide(2) -> 2*1 + 1*2 = 4? No: 1(right)=1,
     * 2(left)=4 -> 1+4=5 */
    {
        const int widths[] = {10, 2, 1, 1, 10};
        uint8_t img[48 * 16];
        render_runs(img, 48, 16, widths, (int)(sizeof(widths) / sizeof(widths[0])));
        barcode_result_list_t *results = NULL;
        assert(barcode_engine_decode_gray(engine, img, 48, 16, 48, &results) == BARCODE_STATUS_OK);
        assert(barcode_engine_get_result_count(results) == 1);
        barcode_result_t res;
        assert(barcode_engine_get_result(results, 0, &res) == BARCODE_STATUS_OK);
        assert(res.format == BARCODE_FORMAT_PHARMACODE_ONE_TRACK);
        assert(strcmp(res.text, "5") == 0);
        barcode_engine_free_results(results);
    }

    barcode_engine_destroy(engine);
    return 0;
}
