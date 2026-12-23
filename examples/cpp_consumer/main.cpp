#include <barcode/barcode.h>

#include <iostream>
#include <vector>

int main() {
    std::cout << "Universal QR Barcode Reader v" << barcode_engine_get_version() << "\n";
    const size_t count = barcode_engine_get_supported_formats(nullptr, 0);
    std::cout << "Supported formats: " << count << "\n";

    barcode_engine_t *engine = barcode_engine_create();
    if (!engine) {
        return 1;
    }

    std::vector<uint8_t> rgba(64u * 16u * 4u, 255u);
    barcode_result_list_t *results = nullptr;
    const barcode_status_t st = barcode_engine_decode_image(
        engine, rgba.data(), 64, 16, 64 * 4, BARCODE_PIXEL_FORMAT_RGBA8888, &results);
    barcode_engine_free_results(results);
    barcode_engine_destroy(engine);

    return (count == 100 && st == BARCODE_STATUS_NOT_FOUND) ? 0 : 1;
}
