#include "barcode/barcode.h"

#include <assert.h>
#include <stdint.h>
#include <string.h>

int main(void) {
    assert(strcmp(barcode_engine_get_version(), BARCODE_VERSION_STRING) == 0);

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
