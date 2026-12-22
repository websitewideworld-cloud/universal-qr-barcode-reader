#include "barcode/barcode.h"

#include <atomic>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <limits>
#include <thread>
#include <vector>

namespace {

std::vector<uint8_t> render_codabar_gray(int32_t width, int32_t height, int32_t pad_left) {
    // Codabar "A1234B"
    const int32_t runs[] = {
        2, 2, 6, 6, 2, 6, 2, 2, /* A + gap */
        2, 2, 2, 2, 6, 6, 2, 2, /* 1 + gap */
        2, 2, 2, 6, 2, 2, 6, 2, /* 2 + gap */
        6, 6, 2, 2, 2, 2, 2, 2, /* 3 + gap */
        2, 2, 6, 2, 2, 6, 2, 2, /* 4 + gap */
        2, 6, 2, 6, 2, 2, 6     /* B */
    };
    std::vector<uint8_t> img(static_cast<size_t>(width) * static_cast<size_t>(height), 255);
    int32_t x = pad_left;
    int bar = 1;
    for (int32_t w : runs) {
        for (int32_t dx = 0; dx < w && x < width; ++dx, ++x) {
            if (bar) {
                for (int32_t y = 0; y < height; ++y) {
                    img[static_cast<size_t>(y) * static_cast<size_t>(width) +
                        static_cast<size_t>(x)] = 0;
                }
            }
        }
        bar = !bar;
    }
    return img;
}

bool has_codabar_1234(const barcode_result_list_t *list) {
    size_t n = barcode_engine_get_result_count(list);
    for (size_t i = 0; i < n; ++i) {
        barcode_result_t r{};
        if (barcode_engine_get_result(list, i, &r) == BARCODE_STATUS_OK &&
            r.format == BARCODE_FORMAT_CODABAR && r.text && std::strcmp(r.text, "1234") == 0) {
            return true;
        }
    }
    return false;
}

void test_invalid_inputs_and_overflows(barcode_engine_t *engine) {
    uint8_t buf[64]{};
    barcode_result_list_t *res = nullptr;

    // Null arguments
    assert(barcode_engine_decode_gray(nullptr, buf, 8, 8, 8, &res) ==
           BARCODE_STATUS_INVALID_ARGUMENT);
    assert(barcode_engine_decode_gray(engine, nullptr, 8, 8, 8, &res) ==
           BARCODE_STATUS_INVALID_ARGUMENT);
    assert(barcode_engine_decode_gray(engine, buf, 8, 8, 8, nullptr) ==
           BARCODE_STATUS_INVALID_ARGUMENT);
    assert(barcode_engine_decode_image(nullptr, buf, 8, 8, 8, BARCODE_PIXEL_FORMAT_GRAY8, &res) ==
           BARCODE_STATUS_INVALID_ARGUMENT);
    assert(barcode_engine_decode_image(engine, nullptr, 8, 8, 8, BARCODE_PIXEL_FORMAT_RGB888,
                                       &res) == BARCODE_STATUS_INVALID_ARGUMENT);
    assert(barcode_engine_decode_image(engine, buf, 8, 8, 8, BARCODE_PIXEL_FORMAT_RGB888,
                                       nullptr) == BARCODE_STATUS_INVALID_ARGUMENT);

    // Zero / negative dimensions and invalid stride
    assert(barcode_engine_decode_gray(engine, buf, 0, 8, 8, &res) ==
           BARCODE_STATUS_INVALID_ARGUMENT);
    assert(barcode_engine_decode_gray(engine, buf, 8, 0, 8, &res) ==
           BARCODE_STATUS_INVALID_ARGUMENT);
    assert(barcode_engine_decode_gray(engine, buf, -4, 8, 8, &res) ==
           BARCODE_STATUS_INVALID_ARGUMENT);
    assert(barcode_engine_decode_gray(engine, buf, 8, -4, 8, &res) ==
           BARCODE_STATUS_INVALID_ARGUMENT);
    assert(barcode_engine_decode_gray(engine, buf, 8, 8, 7, &res) ==
           BARCODE_STATUS_INVALID_ARGUMENT);

    // Unsupported pixel format enum
    assert(barcode_engine_decode_image(engine, buf, 4, 4, 16,
                                       static_cast<barcode_pixel_format_t>(99),
                                       &res) == BARCODE_STATUS_INVALID_ARGUMENT);

    // Signed 32-bit overflow & absurd dimension boundaries
    const int32_t max_i32 = std::numeric_limits<int32_t>::max();
    assert(barcode_engine_decode_gray(engine, buf, 100000, 100000, 100000, &res) ==
           BARCODE_STATUS_INVALID_ARGUMENT);
    assert(barcode_engine_decode_image(engine, buf, max_i32 / 2, 2, max_i32,
                                       BARCODE_PIXEL_FORMAT_RGBA8888,
                                       &res) == BARCODE_STATUS_INVALID_ARGUMENT);
    assert(barcode_engine_decode_image(engine, buf, 100000, 100000, 400000,
                                       BARCODE_PIXEL_FORMAT_RGBA8888,
                                       &res) == BARCODE_STATUS_INVALID_ARGUMENT);

    // Safe null handling on getters/destructors
    assert(barcode_engine_get_result_count(nullptr) == 0);
    barcode_result_t item{};
    assert(barcode_engine_get_result(nullptr, 0, &item) == BARCODE_STATUS_INVALID_ARGUMENT);
    barcode_engine_free_results(nullptr);
    barcode_engine_destroy(nullptr);
}

void test_pixel_formats_with_stride(barcode_engine_t *engine) {
    const int32_t w = 190;
    const int32_t h = 40;
    const std::vector<uint8_t> gray = render_codabar_gray(w, h, 20);

    const barcode_pixel_format_t formats[] = {
        BARCODE_PIXEL_FORMAT_GRAY8, BARCODE_PIXEL_FORMAT_RGB888, BARCODE_PIXEL_FORMAT_RGBA8888,
        BARCODE_PIXEL_FORMAT_BGR888, BARCODE_PIXEL_FORMAT_BGRA8888};
    const int32_t bpps[] = {1, 3, 4, 3, 4};

    for (size_t fi = 0; fi < 5; ++fi) {
        const int32_t bpp = bpps[fi];
        const int32_t stride = w * bpp + 13; // intentional unaligned row padding
        std::vector<uint8_t> buf(static_cast<size_t>(stride) * static_cast<size_t>(h), 123);
        for (int32_t y = 0; y < h; ++y) {
            for (int32_t x = 0; x < w; ++x) {
                uint8_t g =
                    gray[static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)];
                uint8_t *px = buf.data() + static_cast<size_t>(y) * static_cast<size_t>(stride) +
                              static_cast<size_t>(x) * static_cast<size_t>(bpp);
                for (int32_t c = 0; c < bpp; ++c) {
                    px[c] = (c == 3) ? 255 : g;
                }
            }
        }
        barcode_result_list_t *res = nullptr;
        barcode_status_t st =
            barcode_engine_decode_image(engine, buf.data(), w, h, stride, formats[fi], &res);
        assert(st == BARCODE_STATUS_OK);
        (void)st;
        assert(has_codabar_1234(res));
        barcode_engine_free_results(res);
    }
}

void test_deterministic_fuzz(barcode_engine_t *engine) {
    uint32_t rng = 0xC0FFEE42u;
    auto next_u32 = [&]() {
        rng = rng * 1664525u + 1013904223u;
        return rng;
    };

    for (int iter = 0; iter < 250; ++iter) {
        int32_t w = 1 + static_cast<int32_t>(next_u32() % 240u);
        int32_t h = 1 + static_cast<int32_t>(next_u32() % 64u);
        int32_t pad = static_cast<int32_t>(next_u32() % 17u);
        int32_t stride = w + pad;
        std::vector<uint8_t> buf(static_cast<size_t>(stride) * static_cast<size_t>(h));
        uint32_t mode = next_u32() % 4u;
        for (size_t i = 0; i < buf.size(); ++i) {
            if (mode == 0) {
                buf[i] = static_cast<uint8_t>(next_u32() >> 24);
            } else if (mode == 1) {
                buf[i] = (next_u32() & 1u) ? 255 : 0;
            } else if (mode == 2) {
                buf[i] = static_cast<uint8_t>(i & 0xFFu);
            } else {
                buf[i] = static_cast<uint8_t>((i / static_cast<size_t>(stride)) * 4u);
            }
        }
        barcode_result_list_t *res = nullptr;
        barcode_status_t st = barcode_engine_decode_gray(engine, buf.data(), w, h, stride, &res);
        assert(st == BARCODE_STATUS_OK || st == BARCODE_STATUS_NOT_FOUND);
        (void)st;
        barcode_engine_free_results(res);
    }
}

void test_concurrent_decode() {
    const int32_t w = 190;
    const int32_t h = 40;
    const std::vector<uint8_t> gray = render_codabar_gray(w, h, 20);
    std::atomic<int> failures{0};

    // 1. Shared engine across 4 threads
    barcode_engine_t *shared = barcode_engine_create();
    assert(shared != nullptr);
    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t) {
        threads.emplace_back([&]() {
            for (int i = 0; i < 20; ++i) {
                barcode_result_list_t *res = nullptr;
                barcode_status_t st =
                    barcode_engine_decode_gray(shared, gray.data(), w, h, w, &res);
                if (st != BARCODE_STATUS_OK || !has_codabar_1234(res)) {
                    failures.fetch_add(1);
                }
                barcode_engine_free_results(res);
            }
        });
    }
    for (auto &th : threads) {
        th.join();
    }
    barcode_engine_destroy(shared);
    assert(failures.load() == 0);

    // 2. Independent engine per thread
    threads.clear();
    for (int t = 0; t < 4; ++t) {
        threads.emplace_back([&]() {
            barcode_engine_t *eng = barcode_engine_create();
            if (!eng) {
                failures.fetch_add(1);
                return;
            }
            for (int i = 0; i < 20; ++i) {
                barcode_result_list_t *res = nullptr;
                barcode_status_t st = barcode_engine_decode_gray(eng, gray.data(), w, h, w, &res);
                if (st != BARCODE_STATUS_OK || !has_codabar_1234(res)) {
                    failures.fetch_add(1);
                }
                barcode_engine_free_results(res);
            }
            barcode_engine_destroy(eng);
        });
    }
    for (auto &th : threads) {
        th.join();
    }
    assert(failures.load() == 0);
}

} // namespace

int main() {
    barcode_engine_t *engine = barcode_engine_create();
    assert(engine != nullptr);

    test_invalid_inputs_and_overflows(engine);
    test_pixel_formats_with_stride(engine);
    test_deterministic_fuzz(engine);
    barcode_engine_destroy(engine);

    test_concurrent_decode();
    return 0;
}
