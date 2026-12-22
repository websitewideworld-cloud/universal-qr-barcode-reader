#include "barcode/barcode.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const int *code128_pattern(int code) {
    switch (code) {
    case 12: {
        static const int pattern[] = {1, 1, 2, 2, 3, 2};
        return pattern;
    }
    case 20: {
        static const int pattern[] = {2, 2, 1, 2, 3, 1};
        return pattern;
    }
    case 21: {
        static const int pattern[] = {2, 1, 3, 2, 1, 2};
        return pattern;
    }
    case 22: {
        static const int pattern[] = {2, 2, 3, 1, 1, 2};
        return pattern;
    }
    case 33: {
        static const int pattern[] = {1, 1, 1, 3, 2, 3};
        return pattern;
    }
    case 34: {
        static const int pattern[] = {1, 3, 1, 1, 2, 3};
        return pattern;
    }
    case 40: {
        static const int pattern[] = {2, 3, 1, 1, 1, 3};
        return pattern;
    }
    case 41: {
        static const int pattern[] = {2, 3, 1, 3, 1, 1};
        return pattern;
    }
    case 52: {
        static const int pattern[] = {2, 1, 3, 3, 1, 1};
        return pattern;
    }
    case 44: {
        static const int pattern[] = {1, 3, 2, 1, 3, 1};
        return pattern;
    }
    case 56: {
        static const int pattern[] = {3, 3, 1, 1, 2, 1};
        return pattern;
    }
    case 65: {
        static const int pattern[] = {1, 2, 1, 1, 2, 4};
        return pattern;
    }
    case 85: {
        static const int pattern[] = {1, 2, 4, 2, 1, 1};
        return pattern;
    }
    case 98: {
        static const int pattern[] = {4, 1, 1, 3, 1, 1};
        return pattern;
    }
    case 99: {
        static const int pattern[] = {1, 1, 3, 1, 4, 1};
        return pattern;
    }
    case 103: {
        static const int pattern[] = {2, 1, 1, 4, 1, 2};
        return pattern;
    }
    case 104: {
        static const int pattern[] = {2, 1, 1, 2, 1, 4};
        return pattern;
    }
    case 105: {
        static const int pattern[] = {2, 1, 1, 2, 3, 2};
        return pattern;
    }
    default:
        return NULL;
    }
}

static void render_codes(uint8_t *buf, int32_t width, int32_t height, int32_t scale,
                         const int *codes, int code_count, int reverse) {
    memset(buf, 255, (size_t)(width * height));

    int x = 10 * scale;
    int bar = 1;
    for (int i = 0; i < code_count; ++i) {
        const int *pattern = code128_pattern(codes[i]);
        assert(pattern != NULL);
        for (int j = 0; j < 6; ++j) {
            int run_width = pattern[j] * scale;
            if (bar) {
                for (int dx = 0; dx < run_width && x < width; ++dx, ++x) {
                    for (int y = 0; y < height; ++y) {
                        buf[(size_t)y * (size_t)width + (size_t)x] = 0;
                    }
                }
            } else {
                x += run_width;
            }
            bar = 1 - bar;
        }
    }

    const int stop[] = {2, 3, 3, 1, 1, 1, 2};
    for (int j = 0; j < 7; ++j) {
        int run_width = stop[j] * scale;
        if (bar) {
            for (int dx = 0; dx < run_width && x < width; ++dx, ++x) {
                for (int y = 0; y < height; ++y) {
                    buf[(size_t)y * (size_t)width + (size_t)x] = 0;
                }
            }
        } else {
            x += run_width;
        }
        bar = 1 - bar;
    }

    if (reverse) {
        for (int y = 0; y < height; ++y) {
            for (int left = 0, right = width - 1; left < right; ++left, --right) {
                uint8_t temp = buf[(size_t)y * (size_t)width + (size_t)left];
                buf[(size_t)y * (size_t)width + (size_t)left] =
                    buf[(size_t)y * (size_t)width + (size_t)right];
                buf[(size_t)y * (size_t)width + (size_t)right] = temp;
            }
        }
    }
}

static void rotate_90(const uint8_t *src, uint8_t *dst, int32_t width, int32_t height) {
    for (int32_t y = 0; y < height; ++y) {
        for (int32_t x = 0; x < width; ++x) {
            dst[(size_t)x * (size_t)height + (size_t)(height - 1 - y)] =
                src[(size_t)y * (size_t)width + (size_t)x];
        }
    }
}

static void add_noise(uint8_t *buf, int32_t width, int32_t height) {
    for (int32_t y = 0; y < height; y += 7) {
        for (int32_t x = (y % 11); x < width; x += 13) {
            buf[(size_t)y * (size_t)width + (size_t)x] =
                buf[(size_t)y * (size_t)width + (size_t)x] < 128 ? 255 : 0;
        }
    }
}

static int load_pgm(const char *path, uint8_t **pixels, int32_t *width, int32_t *height) {
    FILE *file = fopen(path, "rb");
    if (!file) {
        return 0;
    }

    char magic[3] = {0};
    int max_value = 0;
    if (fscanf(file, "%2s", magic) != 1 || strcmp(magic, "P5") != 0) {
        fclose(file);
        return 0;
    }
    int vals[3] = {0, 0, 0};
    for (int i = 0; i < 3; ++i) {
        int c;
        while ((c = fgetc(file)) != EOF) {
            if (c == '#') {
                while ((c = fgetc(file)) != EOF && c != '\n') {
                }
            } else if (c != ' ' && c != '\t' && c != '\r' && c != '\n') {
                ungetc(c, file);
                break;
            }
        }
        if (fscanf(file, "%d", &vals[i]) != 1) {
            fclose(file);
            return 0;
        }
    }
    *width = vals[0];
    *height = vals[1];
    max_value = vals[2];
    if (max_value != 255 || *width <= 0 || *height <= 0) {
        fclose(file);
        return 0;
    }

    int ch = fgetc(file);
    if (ch == '\r') {
        int next = fgetc(file);
        if (next != '\n' && next != EOF) {
            ungetc(next, file);
        }
    } else if (ch != '\n' && ch != ' ' && ch != '\t') {
        fclose(file);
        return 0;
    }

    size_t size = (size_t)(*width) * (size_t)(*height);
    *pixels = (uint8_t *)malloc(size);
    if (!*pixels || fread(*pixels, 1, size, file) != size) {
        free(*pixels);
        *pixels = NULL;
        fclose(file);
        return 0;
    }

    fclose(file);
    return 1;
}

static void assert_text(barcode_engine_t *engine, const uint8_t *pixels, int32_t width,
                        int32_t height, int32_t stride, barcode_pixel_format_t format,
                        const char *expected, int32_t expected_orientation) {
    barcode_result_list_t *results = NULL;
    barcode_status_t status =
        barcode_engine_decode_image(engine, pixels, width, height, stride, format, &results);
    if (status != BARCODE_STATUS_OK) {
        fprintf(stderr, "Code128 decode failed: status=%d expected=%s orientation=%d\n",
                (int)status, expected, (int)expected_orientation);
    }
    assert(status == BARCODE_STATUS_OK);
    if (barcode_engine_get_result_count(results) != 1) {
        size_t cnt = barcode_engine_get_result_count(results);
        fprintf(stderr, "Code128 count=%zu (expected 1) for %s\n", cnt, expected);
        for (size_t i = 0; i < cnt; ++i) {
            barcode_result_t r;
            barcode_engine_get_result(results, i, &r);
            fprintf(stderr, "  [%zu] format=%d text=%s\n", i, (int)r.format, r.text);
        }
    }
    assert(barcode_engine_get_result_count(results) == 1);

    barcode_result_t result;
    assert(barcode_engine_get_result(results, 0, &result) == BARCODE_STATUS_OK);
    assert(result.format == BARCODE_FORMAT_CODE_128);
    assert(strcmp(result.text, expected) == 0);
    assert(result.orientation_degrees == expected_orientation);
    barcode_engine_free_results(results);
}

int main(int argc, char **argv) {
    barcode_engine_t *engine = barcode_engine_create();
    assert(engine != NULL);

    {
        enum { w = 120, h = 24 };
        uint8_t img[w * h];
        const int hi[] = {104, 40, 41, 20};
        render_codes(img, w, h, 1, hi, 4, 0);
        assert_text(engine, img, w, h, w, BARCODE_PIXEL_FORMAT_GRAY8, "HI", 0);

        uint8_t rgb[w * h * 3];
        for (int i = 0; i < w * h; ++i) {
            rgb[i * 3] = img[i];
            rgb[i * 3 + 1] = img[i];
            rgb[i * 3 + 2] = img[i];
        }
        assert_text(engine, rgb, w, h, w * 3, BARCODE_PIXEL_FORMAT_RGB888, "HI", 0);

        add_noise(img, w, h);
        assert_text(engine, img, w, h, w, BARCODE_PIXEL_FORMAT_GRAY8, "HI", 0);

        uint8_t rotated[h * w];
        rotate_90(img, rotated, w, h);
        assert_text(engine, rotated, h, w, h, BARCODE_PIXEL_FORMAT_GRAY8, "HI", 90);
    }

    {
        enum { w = 160, h = 20 };
        uint8_t img[w * h];
        const int hi[] = {104, 40, 41, 20};
        render_codes(img, w, h, 2, hi, 4, 1);
        assert_text(engine, img, w, h, w, BARCODE_PIXEL_FORMAT_GRAY8, "HI", 180);
    }

    {
        enum { w = 140, h = 24 };
        uint8_t img[w * h];
        const int codes[] = {103, 33, 33};
        render_codes(img, w, h, 1, codes, 3, 0);
        assert_text(engine, img, w, h, w, BARCODE_PIXEL_FORMAT_GRAY8, "A", 0);
    }

    {
        enum { w = 180, h = 24 };
        uint8_t img[w * h];
        const int codes[] = {105, 12, 34, 56, 44};
        render_codes(img, w, h, 1, codes, 5, 0);
        assert_text(engine, img, w, h, w, BARCODE_PIXEL_FORMAT_GRAY8, "123456", 0);
    }

    {
        enum { w = 220, h = 24 };
        uint8_t img[w * h];
        const int codes[] = {104, 40, 41, 99, 12, 34, 20};
        render_codes(img, w, h, 1, codes, 7, 0);
        assert_text(engine, img, w, h, w, BARCODE_PIXEL_FORMAT_GRAY8, "HI1234", 0);
    }

    {
        enum { w = 180, h = 24 };
        uint8_t img[w * h];
        const int codes[] = {104, 65, 98, 33, 52};
        render_codes(img, w, h, 1, codes, 5, 0);
        assert_text(engine, img, w, h, w, BARCODE_PIXEL_FORMAT_GRAY8, "aA", 0);
    }

    {
        enum { w = 120, h = 24 };
        uint8_t img[w * h];
        const int invalid[] = {104, 40, 41, 21};
        render_codes(img, w, h, 1, invalid, 4, 0);
        barcode_result_list_t *results = NULL;
        assert(barcode_engine_decode_gray(engine, img, w, h, w, &results) ==
               BARCODE_STATUS_NOT_FOUND);
        barcode_engine_free_results(results);
    }

    if (argc > 1) {
        const char *pgm_names[] = {"code128_168901.pgm", "code128_code128.pgm",
                                   "code128_digits.pgm"};
        const char *payloads[] = {"168901", "Code 128", "102030405060708090"};
        for (size_t i = 0; i < 3; ++i) {
            char path[512];
            snprintf(path, sizeof(path), "%s/code128/zxing_java/%s", argv[1], pgm_names[i]);
            uint8_t *pixels = NULL;
            int32_t width = 0, height = 0;
            if (!load_pgm(path, &pixels, &width, &height)) {
                fprintf(stderr, "load_pgm failed for: %s\n", path);
                assert(0 && "load_pgm failed");
            }
            assert_text(engine, pixels, width, height, width, BARCODE_PIXEL_FORMAT_GRAY8,
                        payloads[i], 0);
            free(pixels);
        }
    }

    barcode_engine_destroy(engine);
    return 0;
}
