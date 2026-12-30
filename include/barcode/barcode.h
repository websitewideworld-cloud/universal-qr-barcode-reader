#ifndef BARCODE_H
#define BARCODE_H

#include "barcode_types.h"
#include "barcode_version.h"

#ifdef __cplusplus
extern "C" {
#endif

barcode_engine_t *barcode_engine_create(void);
void barcode_engine_destroy(barcode_engine_t *engine);

/**
 * @brief Initializes a barcode_decode_options_t structure with default values.
 */
void barcode_decode_options_init(barcode_decode_options_t *options);

barcode_status_t barcode_engine_decode_gray(barcode_engine_t *engine, const uint8_t *gray_pixels,
                                            int32_t width, int32_t height, int32_t row_stride,
                                            barcode_result_list_t **out_results);

/**
 * @brief Decodes a grayscale buffer using ABI-compatible options (passing NULL uses defaults).
 */
barcode_status_t barcode_engine_decode_gray_with_options(barcode_engine_t *engine,
                                                         const uint8_t *gray_pixels, int32_t width,
                                                         int32_t height, int32_t row_stride,
                                                         const barcode_decode_options_t *options,
                                                         barcode_result_list_t **out_results);

barcode_status_t barcode_engine_decode_image(barcode_engine_t *engine, const uint8_t *pixels,
                                             int32_t width, int32_t height, int32_t row_stride,
                                             barcode_pixel_format_t pixel_format,
                                             barcode_result_list_t **out_results);

/**
 * @brief Decodes a pixel buffer using ABI-compatible options (passing NULL uses defaults).
 */
barcode_status_t barcode_engine_decode_image_with_options(barcode_engine_t *engine,
                                                          const uint8_t *pixels, int32_t width,
                                                          int32_t height, int32_t row_stride,
                                                          barcode_pixel_format_t pixel_format,
                                                          const barcode_decode_options_t *options,
                                                          barcode_result_list_t **out_results);

size_t barcode_engine_get_result_count(const barcode_result_list_t *results);

barcode_status_t barcode_engine_get_result(const barcode_result_list_t *results, size_t index,
                                           barcode_result_t *out_result);

/**
 * @brief Retrieves the heuristic confidence score (0..100) for result `index`.
 */
barcode_status_t barcode_engine_get_result_confidence(const barcode_result_list_t *results,
                                                      size_t index, int32_t *out_confidence);

/**
 * @brief Retrieves Macro PDF417 segment metadata for result `index`, if present.
 * Returns BARCODE_STATUS_OK when metadata exists, BARCODE_STATUS_NOT_FOUND otherwise.
 */
barcode_status_t barcode_engine_get_macro_pdf417_info(const barcode_result_list_t *results,
                                                      size_t index,
                                                      barcode_macro_pdf417_info_t *out_info);

void barcode_engine_free_results(barcode_result_list_t *results);

size_t barcode_engine_get_supported_formats(barcode_format_t *out_formats, size_t max_formats);

#ifdef __cplusplus
}
#endif

#endif /* BARCODE_H */
