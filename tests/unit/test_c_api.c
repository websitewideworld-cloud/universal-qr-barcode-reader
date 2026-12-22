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
    assert(barcode_engine_get_supported_formats(NULL, 0) >= 1);
    barcode_engine_destroy(engine);
    return 0;
}
