#include "barcode/barcode.h"

#include <stdint.h>
#include <stdio.h>

int main(void) {
    printf("Universal QR Barcode Reader version: %s\n", barcode_engine_get_version());

    barcode_engine_t *engine = barcode_engine_create();
    if (!engine) {
        fprintf(stderr, "Failed to create barcode engine\n");
        return 1;
    }

    uint8_t blank_gray[16 * 16] = {0};
    barcode_result_list_t *results = NULL;
    barcode_status_t status = barcode_engine_decode_gray(engine, blank_gray, 16, 16, 16, &results);
    printf("Decode status on blank buffer: %d (count=%zu)\n", (int)status,
           barcode_engine_get_result_count(results));

    barcode_engine_free_results(results);
    barcode_engine_destroy(engine);
    return 0;
}
