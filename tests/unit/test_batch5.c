#include "barcode/barcode.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* Renders 4-state postal bars: 'T'=Tracker, 'A'=Ascender, 'D'=Descender, 'F'=Full */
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

    /* Verify >= 32 supported formats registered */
    assert(barcode_engine_get_supported_formats(NULL, 0) >= 32);

    /* POSTNET 5-digit "12345" -> check digit 5 -> "123455" (32 bars) */
    {
        /* 1=00011, 2=00101, 3=00110, 4=01001, 5=01010, 5=01010 */
        const char *bars = "F"
                           "TTTFF"
                           "TTFTF"
                           "TTFFT"
                           "TFTTF"
                           "TFTFT"
                           "TFTFT"
                           "F";
        uint8_t img[140 * 30];
        render_postal(img, 140, 30, bars);
        barcode_result_list_t *results = NULL;
        assert(barcode_engine_decode_gray(engine, img, 140, 30, 140, &results) ==
               BARCODE_STATUS_OK);
        if (barcode_engine_get_result_count(results) != 1) {
            size_t cnt = barcode_engine_get_result_count(results);
            fprintf(stderr, "Batch5 POSTNET count=%zu (expected 1)\n", cnt);
            for (size_t i = 0; i < cnt; ++i) {
                barcode_result_t r;
                barcode_engine_get_result(results, i, &r);
                fprintf(stderr, "  [%zu] format=%d text=%s\n", i, (int)r.format, r.text);
            }
        }
        assert(barcode_engine_get_result_count(results) == 1);
        barcode_result_t res;
        assert(barcode_engine_get_result(results, 0, &res) == BARCODE_STATUS_OK);
        assert(res.format == BARCODE_FORMAT_POSTNET);
        assert(strcmp(res.text, "12345") == 0);
        barcode_engine_free_results(results);
    }

    /* Australia Post 37-bar: FCC 11 + DPID "12345678" with GF(64) RS parity */
    {
        const char *bars = "ATFAFAFAFDAFAAADDFDADDTADDDTFAFTFTTAT";
        uint8_t img[160 * 24];
        render_postal(img, 160, 24, bars);
        barcode_result_list_t *results = NULL;
        assert(barcode_engine_decode_gray(engine, img, 160, 24, 160, &results) ==
               BARCODE_STATUS_OK);
        assert(barcode_engine_get_result_count(results) == 1);
        barcode_result_t res;
        assert(barcode_engine_get_result(results, 0, &res) == BARCODE_STATUS_OK);
        assert(res.format == BARCODE_FORMAT_AUSTRALIA_POST_STANDARD);
        assert(strcmp(res.text, "12345678") == 0);
        barcode_engine_free_results(results);
    }

    barcode_engine_destroy(engine);
    return 0;
}
