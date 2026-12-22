#include "barcode/barcode.h"

#include <assert.h>
#include <stdint.h>
#include <string.h>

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
    assert(barcode_engine_get_supported_formats(NULL, 0) >= 42);

    /* Pharmacode Two-Track: "DF" -> 1*3 + 3*1 = 6 */
    {
        uint8_t img[32 * 24];
        render_postal(img, 32, 24, "DF");
        barcode_result_list_t *results = NULL;
        assert(barcode_engine_decode_gray(engine, img, 32, 24, 32, &results) == BARCODE_STATUS_OK);
        assert(barcode_engine_get_result_count(results) == 1);
        barcode_result_t res;
        assert(barcode_engine_get_result(results, 0, &res) == BARCODE_STATUS_OK);
        assert(res.format == BARCODE_FORMAT_PHARMACODE_TWO_TRACK);
        assert(strcmp(res.text, "6") == 0);
        barcode_engine_free_results(results);
    }

    barcode_engine_destroy(engine);
    return 0;
}
