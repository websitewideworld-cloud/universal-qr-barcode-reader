#ifndef BARCODE_VERSION_H
#define BARCODE_VERSION_H

#define BARCODE_VERSION_MAJOR 0
#define BARCODE_VERSION_MINOR 1
#define BARCODE_VERSION_PATCH 0
#define BARCODE_VERSION_STRING "0.1.0"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Returns the library version string (e.g. "0.1.0").
 */
const char *barcode_engine_get_version(void);

#ifdef __cplusplus
}
#endif

#endif /* BARCODE_VERSION_H */
