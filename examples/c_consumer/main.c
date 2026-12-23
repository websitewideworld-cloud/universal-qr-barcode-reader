#include <barcode/barcode.h>
#include <stdio.h>

int main(void) {
    printf("Universal QR Barcode Reader v%s\n", barcode_engine_get_version());
    size_t count = barcode_engine_get_supported_formats(NULL, 0);
    printf("Supported formats: %zu\n", count);

    barcode_engine_t *engine = barcode_engine_create();
    if (!engine) {
        fprintf(stderr, "Failed to create engine\n");
        return 1;
    }

    uint8_t blank[64 * 16];
    for (size_t i = 0; i < sizeof(blank); ++i) {
        blank[i] = 255;
    }
    barcode_result_list_t *results = NULL;
    barcode_status_t st = barcode_engine_decode_gray(engine, blank, 64, 16, 64, &results);
    barcode_engine_free_results(results);
    barcode_engine_destroy(engine);

    return (count == 100 && st == BARCODE_STATUS_NOT_FOUND) ? 0 : 1;
}
