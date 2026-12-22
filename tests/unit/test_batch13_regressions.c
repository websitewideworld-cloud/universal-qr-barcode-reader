#include "barcode/barcode.h"

#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct BandRow {
    int32_t height;
    int starts_with_bar;
    size_t count;
    const int32_t *runs;
} BandRow;

static void render_padded_runs(uint8_t *buf, int32_t width, int32_t height, int pad_left,
                               int starts_bar, const int32_t *runs, size_t n) {
    memset(buf, 255, (size_t)(width * height));
    int32_t x = pad_left;
    int bar = starts_bar;
    for (size_t i = 0; i < n; ++i) {
        for (int32_t dx = 0; dx < runs[i] && x < width; ++dx, ++x) {
            if (bar) {
                for (int32_t y = 0; y < height; ++y) {
                    buf[y * width + x] = 0;
                }
            }
        }
        bar = !bar;
    }
}

static void render_postal_bars(uint8_t *buf, int32_t width, int32_t height, const char *states) {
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

static void render_bands(uint8_t *buf, int32_t width, const BandRow *bands, size_t band_count) {
    int32_t y = 0;
    for (size_t b = 0; b < band_count; ++b) {
        for (int32_t dy = 0; dy < bands[b].height; ++dy, ++y) {
            int32_t x = 0;
            int bar = bands[b].starts_with_bar;
            for (size_t i = 0; i < bands[b].count; ++i) {
                uint8_t val = bar ? 0 : 255;
                int32_t w = bands[b].runs[i];
                for (int32_t dx = 0; dx < w && x < width; ++dx, ++x) {
                    buf[y * width + x] = val;
                }
                bar = !bar;
            }
        }
    }
}

static int has_format_text(barcode_result_list_t *list, barcode_format_t fmt, const char *text) {
    size_t n = barcode_engine_get_result_count(list);
    for (size_t i = 0; i < n; ++i) {
        barcode_result_t r;
        if (barcode_engine_get_result(list, i, &r) == BARCODE_STATUS_OK && r.format == fmt &&
            r.text && strcmp(r.text, text) == 0) {
            return 1;
        }
    }
    return 0;
}

static int has_format(barcode_result_list_t *list, barcode_format_t fmt) {
    size_t n = barcode_engine_get_result_count(list);
    for (size_t i = 0; i < n; ++i) {
        barcode_result_t r;
        if (barcode_engine_get_result(list, i, &r) == BARCODE_STATUS_OK && r.format == fmt) {
            return 1;
        }
    }
    return 0;
}

int main(void) {
    barcode_engine_t *engine = barcode_engine_create();
    assert(engine != NULL);

    /* 1. Channel Code "123" + DAFT non-interference negative */
    {
        const int32_t runs[] = {1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 1, 1, 3, 3, 1, 1, 2};
        uint8_t img[80 * 24];
        render_padded_runs(img, 80, 24, 10, 1, runs, sizeof(runs) / sizeof(runs[0]));
        barcode_result_list_t *res = NULL;
        barcode_status_t st = barcode_engine_decode_gray(engine, img, 80, 24, 80, &res);
        assert(st == BARCODE_STATUS_OK);
        (void)st;
        assert(has_format_text(res, BARCODE_FORMAT_CHANNEL_CODE, "123"));
        barcode_engine_free_results(res);

        /* Uniform 1X bars cannot falsely match Channel Code */
        const char *daft = "DAFTDAFT";
        uint8_t dimg[64 * 24];
        render_postal_bars(dimg, 64, 24, daft);
        st = barcode_engine_decode_gray(engine, dimg, 64, 24, 64, &res);
        assert(st == BARCODE_STATUS_OK);
        (void)st;
        assert(has_format_text(res, BARCODE_FORMAT_DAFT, "DAFTDAFT"));
        assert(!has_format(res, BARCODE_FORMAT_CHANNEL_CODE));
        barcode_engine_free_results(res);
    }

    /* 2. BC412 "BC41207" */
    {
        const int32_t runs[] = {1, 2, 1, 1, 1, 3, 1, 3, 1, 1, 1, 3, 1, 2, 1, 2, 1, 1,
                                1, 1, 1, 4, 1, 1, 1, 2, 1, 1, 1, 1, 1, 5, 1, 1, 1, 1,
                                1, 1, 1, 2, 1, 4, 1, 1, 1, 1, 1, 3, 1, 3, 1, 1, 1, 1,
                                1, 1, 1, 5, 1, 1, 1, 2, 1, 3, 1, 2, 1, 1, 1};
        uint8_t img[140 * 20];
        render_padded_runs(img, 140, 20, 10, 1, runs, sizeof(runs) / sizeof(runs[0]));
        barcode_result_list_t *res = NULL;
        barcode_status_t st = barcode_engine_decode_gray(engine, img, 140, 20, 140, &res);
        assert(st == BARCODE_STATUS_OK);
        (void)st;
        assert(has_format_text(res, BARCODE_FORMAT_BC412, "BC41207"));
        barcode_engine_free_results(res);
    }

    /* 3. Code 11 2-check (C+K) "12345678901" + corrupted check rejection */
    {
        const int32_t runs[] = {1, 1, 2, 2, 1, 1, 2, 1, 1, 1, 2, 1, 1, 2, 1, 1, 2, 1, 2, 2, 1, 1, 1,
                                1, 1, 1, 2, 1, 2, 1, 2, 1, 2, 1, 1, 1, 1, 2, 2, 1, 1, 1, 1, 1, 1, 2,
                                2, 1, 2, 1, 1, 2, 1, 1, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 1, 2, 1, 1,
                                1, 2, 1, 1, 1, 2, 1, 2, 1, 1, 1, 2, 1, 1, 1, 1, 1, 2, 2, 1};
        uint8_t img[160 * 20];
        render_padded_runs(img, 160, 20, 12, 1, runs, sizeof(runs) / sizeof(runs[0]));
        barcode_result_list_t *res = NULL;
        barcode_status_t st = barcode_engine_decode_gray(engine, img, 160, 20, 160, &res);
        assert(st == BARCODE_STATUS_OK);
        (void)st;
        assert(has_format_text(res, BARCODE_FORMAT_CODE_11, "12345678901"));
        barcode_engine_free_results(res);

        /* Mutate check character run */
        int32_t bad[89];
        memcpy(bad, runs, sizeof(runs));
        bad[79] = 2;
        bad[81] = 1;
        render_padded_runs(img, 160, 20, 12, 1, bad, sizeof(bad) / sizeof(bad[0]));
        barcode_engine_decode_gray(engine, img, 160, 20, 160, &res);
        assert(!has_format(res, BARCODE_FORMAT_CODE_11));
        barcode_engine_free_results(res);
    }

    /* 4. MSI Plessey IBM Mod-11 "987654" + corrupted check rejection */
    {
        const int32_t runs[] = {2, 1, 2, 1, 1, 2, 1, 2, 2, 1, 2, 1, 1, 2, 1, 2, 1, 2, 1, 2, 2,
                                1, 2, 1, 2, 1, 1, 2, 2, 1, 2, 1, 1, 2, 1, 2, 2, 1, 1, 2, 2, 1,
                                1, 2, 2, 1, 1, 2, 1, 2, 1, 2, 2, 1, 1, 2, 2, 1, 1, 2, 1};
        uint8_t img[140 * 20];
        render_padded_runs(img, 140, 20, 12, 1, runs, sizeof(runs) / sizeof(runs[0]));
        barcode_result_list_t *res = NULL;
        barcode_status_t st = barcode_engine_decode_gray(engine, img, 140, 20, 140, &res);
        assert(st == BARCODE_STATUS_OK);
        (void)st;
        assert(has_format_text(res, BARCODE_FORMAT_MSI_PLESSEY, "987654"));
        barcode_engine_free_results(res);

        int32_t bad[61];
        memcpy(bad, runs, sizeof(runs));
        bad[54] = 2;
        bad[55] = 1;
        render_padded_runs(img, 140, 20, 12, 1, bad, sizeof(bad) / sizeof(bad[0]));
        barcode_engine_decode_gray(engine, img, 140, 20, 140, &res);
        assert(!has_format(res, BARCODE_FORMAT_MSI_PLESSEY));
        barcode_engine_free_results(res);
    }

    /* 5. UK Plessey "123456" CRC-8 verified + corrupted CRC rejection */
    {
        const int32_t runs[] = {3, 1, 3, 1, 1, 3, 3, 1, 3, 1, 1, 3, 1, 3, 1, 3, 1, 3, 3, 1, 1,
                                3, 1, 3, 3, 1, 3, 1, 1, 3, 1, 3, 1, 3, 1, 3, 3, 1, 1, 3, 3, 1,
                                1, 3, 3, 1, 1, 3, 1, 3, 3, 1, 3, 1, 1, 3, 1, 3, 3, 1, 3, 1, 3,
                                1, 1, 3, 1, 3, 1, 3, 1, 3, 3, 3, 1, 3, 1, 1, 3, 1, 3};
        uint8_t img[200 * 20];
        render_padded_runs(img, 200, 20, 12, 1, runs, sizeof(runs) / sizeof(runs[0]));
        barcode_result_list_t *res = NULL;
        barcode_status_t st = barcode_engine_decode_gray(engine, img, 200, 20, 200, &res);
        assert(st == BARCODE_STATUS_OK);
        (void)st;
        assert(has_format_text(res, BARCODE_FORMAT_UK_PLESSEY, "123456"));
        assert(has_format_text(res, BARCODE_FORMAT_PLESSEY, "123456"));
        barcode_engine_free_results(res);

        int32_t bad[81];
        memcpy(bad, runs, sizeof(runs));
        bad[56] = 3;
        bad[57] = 1;
        render_padded_runs(img, 200, 20, 12, 1, bad, sizeof(bad) / sizeof(bad[0]));
        barcode_engine_decode_gray(engine, img, 200, 20, 200, &res);
        assert(!has_format(res, BARCODE_FORMAT_UK_PLESSEY));
        barcode_engine_free_results(res);
    }

    /* 6. Flattermarken "123456" */
    {
        const int32_t runs[] = {1, 9, 1, 9, 1, 9, 1, 9, 1, 9, 1, 3};
        uint8_t img[64 * 24];
        render_padded_runs(img, 64, 24, 0, 1, runs, sizeof(runs) / sizeof(runs[0]));
        barcode_result_list_t *res = NULL;
        barcode_status_t st = barcode_engine_decode_gray(engine, img, 64, 24, 64, &res);
        assert(st == BARCODE_STATUS_OK);
        (void)st;
        assert(has_format_text(res, BARCODE_FORMAT_FLATTERMARKEN, "123456"));
        barcode_engine_free_results(res);
    }

    /* 7. Korea Post "123456" + corrupted check slot rejection */
    {
        const int slots[28] = {0,  1,  4,  5,  6,  8,  10, 11, 13, 14, 16, 17, 18, 21,
                               22, 23, 25, 27, 28, 29, 32, 33, 34, 35, 36, 37, 39, 41};
        uint8_t img[200 * 24];
        memset(img, 255, sizeof(img));
        for (int i = 0; i < 28; ++i) {
            int32_t x0 = 10 + slots[i] * 4;
            for (int32_t y = 2; y < 22; ++y) {
                img[y * 200 + x0] = 0;
            }
        }
        barcode_result_list_t *res = NULL;
        barcode_status_t st = barcode_engine_decode_gray(engine, img, 200, 24, 200, &res);
        assert(st == BARCODE_STATUS_OK);
        (void)st;
        assert(has_format_text(res, BARCODE_FORMAT_KOREA_POST, "123456"));
        barcode_engine_free_results(res);

        memset(img, 255, sizeof(img));
        for (int i = 0; i < 28; ++i) {
            int s = (i == 26) ? 40 : slots[i];
            int32_t x0 = 10 + s * 4;
            for (int32_t y = 2; y < 22; ++y) {
                img[y * 200 + x0] = 0;
            }
        }
        barcode_engine_decode_gray(engine, img, 200, 24, 200, &res);
        assert(!has_format(res, BARCODE_FORMAT_KOREA_POST));
        barcode_engine_free_results(res);
    }

    /* 8. Japan Post "1000001", RM4SCC "BX11LT1A", Singapore Post "569933", Mailmark, IMb + negative
     * RS/CRC */
    {
        barcode_result_list_t *res = NULL;
        const char *jp = "FDFFTFTTFTTFTTFTTFTTFFTTDATDATDATDATDATDATDATDATDATDATDATDATDADAFDF";
        uint8_t jp_img[290 * 24];
        render_postal_bars(jp_img, 290, 24, jp);
        barcode_status_t st = barcode_engine_decode_gray(engine, jp_img, 290, 24, 290, &res);
        assert(st == BARCODE_STATUS_OK);
        (void)st;
        assert(has_format_text(res, BARCODE_FORMAT_JAPAN_POST, "1000001"));
        barcode_engine_free_results(res);

        const char *rm = "ADFTAFATDTDAFTDAFFTTFFDATTDAFDADAATDFF";
        uint8_t rm_img[170 * 24];
        render_postal_bars(rm_img, 170, 24, rm);
        st = barcode_engine_decode_gray(engine, rm_img, 170, 24, 170, &res);
        assert(st == BARCODE_STATUS_OK);
        assert(has_format_text(res, BARCODE_FORMAT_ROYAL_MAIL_RM4SCC, "BX11LT1A"));
        assert(!has_format(res, BARCODE_FORMAT_SINGAPORE_POST));
        barcode_engine_free_results(res);

        /* Mutate RM4SCC check char */
        char rm_bad[40];
        strcpy(rm_bad, rm);
        rm_bad[34] = (rm_bad[34] == 'T') ? 'F' : 'T';
        render_postal_bars(rm_img, 170, 24, rm_bad);
        barcode_engine_decode_gray(engine, rm_img, 170, 24, 170, &res);
        assert(!has_format(res, BARCODE_FORMAT_ROYAL_MAIL_RM4SCC));
        barcode_engine_free_results(res);

        const char *sg = "ADDAATADFDATFDATFDTAFDTAFDAFTF";
        uint8_t sg_img[140 * 24];
        render_postal_bars(sg_img, 140, 24, sg);
        st = barcode_engine_decode_gray(engine, sg_img, 140, 24, 140, &res);
        assert(st == BARCODE_STATUS_OK);
        assert(has_format_text(res, BARCODE_FORMAT_SINGAPORE_POST, "569933"));
        barcode_engine_free_results(res);

        const char *mm = "TDFAAATATTDDFATFTTADAATDTDFDTFTTADAFTTADTAFTFAFTAATDATATFTTFAADDFF";
        uint8_t mm_img[280 * 24];
        render_postal_bars(mm_img, 280, 24, mm);
        st = barcode_engine_decode_gray(engine, mm_img, 280, 24, 280, &res);
        assert(st == BARCODE_STATUS_OK);
        assert(has_format_text(res, BARCODE_FORMAT_ROYAL_MAIL_MAILMARK, "0110012345678EC1A1BB1A"));
        barcode_engine_free_results(res);

        char mm_bad[70];
        strcpy(mm_bad, mm);
        mm_bad[10] = (mm_bad[10] == 'F') ? 'A' : 'F';
        render_postal_bars(mm_img, 280, 24, mm_bad);
        barcode_engine_decode_gray(engine, mm_img, 280, 24, 280, &res);
        assert(!has_format(res, BARCODE_FORMAT_ROYAL_MAIL_MAILMARK));
        barcode_engine_free_results(res);

        const char *imb = "AADTFFDFTDADTAADAATFDTDDAAADDTDTTDAFADADDDTFFFDDTTTADFAAADFTDAADA";
        uint8_t imb_img[280 * 24];
        render_postal_bars(imb_img, 280, 24, imb);
        st = barcode_engine_decode_gray(engine, imb_img, 280, 24, 280, &res);
        assert(st == BARCODE_STATUS_OK);
        assert(has_format_text(res, BARCODE_FORMAT_USPS_INTELLIGENT_MAIL,
                               "01234567094987654321-01234567891"));
        barcode_engine_free_results(res);

        char imb_bad[70];
        strcpy(imb_bad, imb);
        imb_bad[5] = (imb_bad[5] == 'F') ? 'T' : 'F';
        render_postal_bars(imb_img, 280, 24, imb_bad);
        barcode_engine_decode_gray(engine, imb_img, 280, 24, 280, &res);
        assert(!has_format(res, BARCODE_FORMAT_USPS_INTELLIGENT_MAIL));
        barcode_engine_free_results(res);

        /* AusPost GF(64) RS corruption check */
        const char *aus_bad = "ATFAFAFAFDAFAAADDTDADDTADDDTFAFTFTTAT";
        uint8_t aus_img[170 * 24];
        render_postal_bars(aus_img, 170, 24, aus_bad);
        barcode_engine_decode_gray(engine, aus_img, 170, 24, 170, &res);
        assert(!has_format(res, BARCODE_FORMAT_AUSTRALIA_POST_STANDARD));
        barcode_engine_free_results(res);
    }

    /* 9. Stacked 1D decoders: Codablock F ("CODABLOCKF"), Code 16K ("CODE16KTEST"), Code 49
     * ("CODE49TEST") */
    {
        const int32_t sep_cb_full[] = {20, 202, 20};
        const int32_t sep_cb_mid[] = {20, 4, 2, 2, 8, 2, 4, 158, 6, 6, 2, 2, 2, 4, 20};
        const int32_t cb_r0[] = {20, 4, 2, 2, 8, 2, 4, 2, 2, 8, 2, 6, 2, 2, 4, 2, 2, 4, 8,
                                 2,  6, 2, 6, 4, 2, 2, 6, 6, 2, 4, 2, 2, 2, 4, 6, 2, 6, 2,
                                 2,  2, 6, 4, 6, 8, 2, 6, 2, 2, 2, 4, 6, 6, 2, 2, 2, 4, 20};
        const int32_t cb_r1[] = {20, 4, 2, 2, 8, 2, 4, 2, 2, 8, 2, 6, 2, 4, 6, 2, 4, 2, 4,
                                 2,  6, 2, 2, 4, 6, 2, 6, 4, 2, 6, 2, 2, 6, 6, 2, 4, 2, 2,
                                 6,  2, 6, 4, 2, 4, 2, 6, 4, 2, 4, 4, 6, 6, 2, 2, 2, 4, 20};
        const int32_t cb_r2[] = {20, 4, 2, 2, 8, 2, 4, 2, 2, 8, 2, 6, 2, 2, 2, 4, 4, 6, 4,
                                 2,  2, 4, 6, 6, 2, 2, 6, 4, 6, 2, 2, 2, 6, 6, 2, 4, 2, 2,
                                 4,  4, 2, 6, 4, 2, 2, 8, 2, 6, 2, 4, 6, 6, 2, 2, 2, 4, 20};
        const BandRow cb_bands[] = {
            {2, 0, 3, sep_cb_full}, {19, 0, 57, cb_r0}, {2, 0, 15, sep_cb_mid}, {18, 0, 57, cb_r1},
            {2, 0, 15, sep_cb_mid}, {19, 0, 57, cb_r2}, {2, 0, 3, sep_cb_full},
        };
        uint8_t *cb_img = (uint8_t *)malloc(242 * 64);
        assert(cb_img != NULL);
        render_bands(cb_img, 242, cb_bands, 7);
        barcode_result_list_t *res = NULL;
        barcode_status_t st = barcode_engine_decode_gray(engine, cb_img, 242, 64, 242, &res);
        assert(st == BARCODE_STATUS_OK);
        (void)st;
        assert(has_format_text(res, BARCODE_FORMAT_CODABLOCK_F, "CODABLOCKF"));
        barcode_engine_free_results(res);
        free(cb_img);

        const int32_t sep_16_edge[] = {162};
        const int32_t sep_16_mid[] = {20, 140, 2};
        const int32_t k16_r0[] = {20, 6, 4, 2, 2, 2, 2, 6, 4, 4, 2, 4, 2, 6, 2, 6, 4, 2, 2, 6, 6,
                                  2,  4, 2, 2, 2, 4, 6, 2, 6, 2, 6, 4, 2, 2, 6, 6, 4, 2, 2, 2};
        const int32_t k16_r1[] = {20, 4, 4, 4, 2, 2, 2, 4, 6, 4, 4, 2, 4, 4, 6, 2, 2, 4, 2, 2, 4,
                                  6,  6, 2, 4, 2, 6, 6, 2, 2, 2, 6, 4, 2, 2, 6, 4, 4, 4, 2, 2};
        const int32_t k16_r2[] = {20, 4, 2, 4, 4, 2, 4, 2, 6, 2, 2, 6, 4, 2, 6, 6, 2, 2, 4, 2, 2,
                                  8,  2, 4, 4, 2, 6, 4, 2, 4, 2, 2, 8, 6, 2, 2, 4, 2, 4, 4, 2};
        const BandRow k16_bands[] = {
            {2, 1, 1, sep_16_edge}, {19, 0, 41, k16_r0},   {2, 0, 3, sep_16_mid},
            {18, 0, 41, k16_r1},    {2, 0, 3, sep_16_mid}, {19, 0, 41, k16_r2},
            {2, 1, 1, sep_16_edge},
        };
        uint8_t *k16_img = (uint8_t *)malloc(162 * 64);
        assert(k16_img != NULL);
        render_bands(k16_img, 162, k16_bands, 7);
        st = barcode_engine_decode_gray(engine, k16_img, 162, 64, 162, &res);
        assert(st == BARCODE_STATUS_OK);
        assert(has_format_text(res, BARCODE_FORMAT_CODE_16K, "CODE16KTEST"));
        barcode_engine_free_results(res);
        free(k16_img);

        const int32_t k49_r0[] = {20, 2, 2, 2, 4, 2, 6, 2, 2, 4, 10, 2, 2, 4, 4, 4, 8, 2, 6,
                                  4,  4, 2, 8, 2, 4, 4, 4, 2, 2, 6,  8, 2, 4, 4, 4, 8, 2};
        const int32_t k49_r1[] = {20, 2, 2, 6, 2, 2, 8, 2, 4, 6, 2, 2, 2, 8, 2, 8, 4, 4, 2,
                                  4,  4, 8, 4, 2, 2, 6, 2, 4, 4, 2, 2, 4, 6, 8, 2, 8, 2};
        const int32_t k49_r2[] = {20, 2, 2, 4, 4, 8, 4, 2, 2,  6, 2, 2, 6, 2, 10, 2, 2, 2, 6,
                                  4,  4, 2, 6, 4, 4, 2, 6, 12, 2, 2, 2, 2, 6, 4,  2, 8, 2};
        const BandRow k49_bands[] = {
            {2, 1, 1, sep_16_edge}, {19, 0, 37, k49_r0},   {2, 0, 3, sep_16_mid},
            {18, 0, 37, k49_r1},    {2, 0, 3, sep_16_mid}, {19, 0, 37, k49_r2},
            {2, 1, 1, sep_16_edge},
        };
        uint8_t *k49_img = (uint8_t *)malloc(162 * 64);
        assert(k49_img != NULL);
        render_bands(k49_img, 162, k49_bands, 7);
        st = barcode_engine_decode_gray(engine, k49_img, 162, 64, 162, &res);
        assert(st == BARCODE_STATUS_OK);
        assert(has_format_text(res, BARCODE_FORMAT_CODE_49, "CODE49TEST"));
        barcode_engine_free_results(res);
        free(k49_img);
    }

    /* 9b. Canada Post PostBar C10/G12/D22 + RS negative, PosiCode "123456" + CRC negative, COOP
     * 2of5 */
    {
        barcode_result_list_t *res = NULL;
        const char *pb_c10 = "ATDDAAAFFAFFDFFFAFFADDTATTTDDDTTTTFAAFFFTDDAATDDTFFADTAT";
        uint8_t pb_img[340 * 24];
        render_postal_bars(pb_img, 340, 24, pb_c10);
        barcode_status_t st = barcode_engine_decode_gray(engine, pb_img, 340, 24, 340, &res);
        assert(st == BARCODE_STATUS_OK);
        (void)st;
        assert(has_format_text(res, BARCODE_FORMAT_POSTBAR_C10, "ZK1A0B10123"));
        barcode_engine_free_results(res);

        char pb_bad[90];
        strcpy(pb_bad, pb_c10);
        pb_bad[10] = (pb_bad[10] == 'F') ? 'A' : 'F';
        render_postal_bars(pb_img, 340, 24, pb_bad);
        barcode_engine_decode_gray(engine, pb_img, 340, 24, 340, &res);
        assert(!has_format(res, BARCODE_FORMAT_POSTBAR_C10));
        barcode_engine_free_results(res);

        const char *pb_g12 = "ATTFFDDAAFFADFAADDFFDFAFFAFFFADDTFFTAAAFAFTFTFFAT";
        render_postal_bars(pb_img, 340, 24, pb_g12);
        st = barcode_engine_decode_gray(engine, pb_img, 340, 24, 340, &res);
        assert(st == BARCODE_STATUS_OK);
        assert(has_format_text(res, BARCODE_FORMAT_POSTBAR_G12, "1840POSTBAR1"));
        barcode_engine_free_results(res);

        const char *pb_d22 =
            "ATFFFAAFFAFFDFFFAFFADFAFAADFFDFATFFTFATFDTAFTAATADTDFTDATDDDDDTFFFFFTDDFDTDADAT";
        render_postal_bars(pb_img, 340, 24, pb_d22);
        st = barcode_engine_decode_gray(engine, pb_img, 340, 24, 340, &res);
        assert(st == BARCODE_STATUS_OK);
        assert(has_format_text(res, BARCODE_FORMAT_POSTBAR_D22, "AK1A0B1TEST12345678901"));
        barcode_engine_free_results(res);

        /* PosiCode A "123456" + CRC negative */
        const int32_t posi_runs[] = {1, 12, 1, 1, 1, 1, 1, 2, 1, 3, 1, 2, 1, 2, 1,  2, 1,
                                     3, 1,  2, 1, 1, 1, 4, 1, 2, 1, 3, 1, 1, 1, 3,  1, 2,
                                     1, 2,  1, 3, 1, 1, 1, 3, 1, 3, 1, 2, 1, 4, 1,  1, 1,
                                     1, 1,  3, 1, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 11, 1};
        /* Note: scale PosiCode runs by 2x for clean edge sampling */
        int32_t posi_scaled[67];
        for (size_t i = 0; i < 67; ++i) {
            posi_scaled[i] = posi_runs[i] * 2;
        }
        uint8_t posi_img[400 * 24];
        render_padded_runs(posi_img, 400, 24, 20, 1, posi_scaled, 67);
        st = barcode_engine_decode_gray(engine, posi_img, 400, 24, 400, &res);
        assert(st == BARCODE_STATUS_OK);
        assert(has_format_text(res, BARCODE_FORMAT_POSICODE, "123456"));
        barcode_engine_free_results(res);

        posi_scaled[45] += 2;
        posi_scaled[47] -= 2;
        render_padded_runs(posi_img, 400, 24, 20, 1, posi_scaled, 67);
        barcode_engine_decode_gray(engine, posi_img, 400, 24, 400, &res);
        assert(!has_format(res, BARCODE_FORMAT_POSICODE));
        barcode_engine_free_results(res);

        /* COOP 2 of 5 (NEC 2 of 5 variant) "123456" */
        const int32_t coop_runs[] = {3, 1, 3, 1, 1, 1, 1, 3, 3, 1, 1, 1, 3, 1, 3,
                                     1, 1, 1, 3, 3, 1, 1, 1, 3, 1, 1, 3, 1, 1, 3,
                                     1, 3, 1, 1, 1, 3, 3, 1, 1, 1, 1, 3, 3};
        int32_t coop_scaled[43];
        for (size_t i = 0; i < 43; ++i) {
            coop_scaled[i] = coop_runs[i] * 2;
        }
        uint8_t coop_img[220 * 24];
        render_padded_runs(coop_img, 220, 24, 16, 1, coop_scaled, 43);
        st = barcode_engine_decode_gray(engine, coop_img, 220, 24, 220, &res);
        assert(st == BARCODE_STATUS_OK);
        assert(has_format_text(res, BARCODE_FORMAT_NEC_2_OF_5, "123456"));
        barcode_engine_free_results(res);

        /* UPU S18d 57-bar "J18CUSA8E6N062315014880T" & 75-bar "J18DUSA8E6N000000123456T" + RS neg
         */
        const char *s18_57 = "FDFDFFAADATFADFTDADFATFDDTDDTDDADFDFDFFDFTFTAFDFFATATTFAD";
        uint8_t s18_img[340 * 24];
        render_postal_bars(s18_img, 340, 24, s18_57);
        st = barcode_engine_decode_gray(engine, s18_img, 340, 24, 340, &res);
        assert(st == BARCODE_STATUS_OK);
        assert(has_format_text(res, BARCODE_FORMAT_UPU_ID_TAG, "J18CUSA8E6N062315014880T"));
        barcode_engine_free_results(res);

        const char *s18_75 =
            "FTFDFFAADATFADFTDADFFFFFFFATDFDADFDAFFFFFFDAFAFTTAFDTFDADDTFADTADFFTTDATTFF";
        render_postal_bars(s18_img, 340, 24, s18_75);
        st = barcode_engine_decode_gray(engine, s18_img, 340, 24, 340, &res);
        assert(st == BARCODE_STATUS_OK);
        assert(has_format_text(res, BARCODE_FORMAT_UPU_ID_TAG, "J18DUSA8E6N000000123456T"));
        barcode_engine_free_results(res);

        char s18_bad[80];
        strcpy(s18_bad, s18_57);
        s18_bad[10] = (s18_bad[10] == 'F') ? 'A' : 'F';
        render_postal_bars(s18_img, 340, 24, s18_bad);
        barcode_engine_decode_gray(engine, s18_img, 340, 24, 340, &res);
        assert(!has_format(res, BARCODE_FORMAT_UPU_ID_TAG));
        barcode_engine_free_results(res);

        /* Kodak CAT 845 9380 4-bar Patch Code ("1" = N,N,W,W; "T" = W,N,W,N) */
        const int32_t patch1_runs[] = {2, 2, 2, 2, 5, 2, 5};
        uint8_t patch_img[80 * 24];
        render_padded_runs(patch_img, 80, 24, 16, 1, patch1_runs, 7);
        st = barcode_engine_decode_gray(engine, patch_img, 80, 24, 80, &res);
        assert(st == BARCODE_STATUS_OK);
        assert(has_format_text(res, BARCODE_FORMAT_PATCH_CODE, "1"));
        barcode_engine_free_results(res);

        const int32_t patcht_runs[] = {5, 2, 2, 2, 5, 2, 2};
        render_padded_runs(patch_img, 80, 24, 16, 1, patcht_runs, 7);
        st = barcode_engine_decode_gray(engine, patch_img, 80, 24, 80, &res);
        assert(st == BARCODE_STATUS_OK);
        assert(has_format_text(res, BARCODE_FORMAT_PATCH_CODE, "T"));
        barcode_engine_free_results(res);
    }

    /* 10. Negative buffer checks: all-white, all-black, checkerboard must produce 0 results */
    {
        uint8_t buf[128 * 32];
        barcode_result_list_t *res = NULL;

        memset(buf, 255, sizeof(buf));
        barcode_status_t st = barcode_engine_decode_gray(engine, buf, 128, 32, 128, &res);
        assert(st == BARCODE_STATUS_NOT_FOUND);
        (void)st;
        assert(barcode_engine_get_result_count(res) == 0);
        barcode_engine_free_results(res);

        memset(buf, 0, sizeof(buf));
        st = barcode_engine_decode_gray(engine, buf, 128, 32, 128, &res);
        assert(st == BARCODE_STATUS_NOT_FOUND);
        assert(barcode_engine_get_result_count(res) == 0);
        barcode_engine_free_results(res);

        for (size_t i = 0; i < sizeof(buf); ++i) {
            buf[i] = (uint8_t)((i * 73 + (i / 128) * 19) & 1 ? 255 : 0);
        }
        barcode_engine_decode_gray(engine, buf, 128, 32, 128, &res);
        assert(barcode_engine_get_result_count(res) == 0);
        barcode_engine_free_results(res);
    }

    /* 11. Zero-trailing-quiet-zone stop boundary checks (Code 11 & Codabar) */
    {
        /* Code 11 "12" (C check = 4): ends exactly at stop bar (pos + 5 == runs.size()) */
        const int32_t c11_runs[] = {
            2, 2, 6, 6, 2, 2, /* * + gap */
            6, 2, 2, 2, 6, 2, /* 1 + gap */
            2, 6, 2, 2, 6, 2, /* 2 + gap */
            2, 2, 6, 2, 6, 2, /* 4 + gap */
            2, 2, 6, 6, 2     /* * (no trailing white run) */
        };
        uint8_t c11_img[98 * 16];
        render_padded_runs(c11_img, 98, 16, 0, 1, c11_runs, sizeof(c11_runs) / sizeof(c11_runs[0]));
        barcode_result_list_t *res = NULL;
        barcode_status_t st = barcode_engine_decode_gray(engine, c11_img, 98, 16, 98, &res);
        assert(st == BARCODE_STATUS_OK);
        (void)st;
        assert(has_format_text(res, BARCODE_FORMAT_CODE_11, "12"));
        barcode_engine_free_results(res);

        /* Codabar "A1B": ends exactly at stop bar (pos + 7 == runs.size()) */
        const int32_t codabar_runs[] = {
            2, 2, 6, 6, 2, 6, 2, 2, /* A + gap (28px) */
            2, 2, 2, 2, 6, 6, 2, 2, /* 1 + gap (24px) */
            2, 6, 2, 6, 2, 2, 6     /* B (26px, total 78px, no trailing white run) */
        };
        uint8_t cb_img[78 * 16];
        render_padded_runs(cb_img, 78, 16, 0, 1, codabar_runs,
                           sizeof(codabar_runs) / sizeof(codabar_runs[0]));
        st = barcode_engine_decode_gray(engine, cb_img, 78, 16, 78, &res);
        assert(st == BARCODE_STATUS_OK);
        assert(has_format_text(res, BARCODE_FORMAT_CODABAR, "1"));
        barcode_engine_free_results(res);
    }

    /* 12. Real-world robustness regressions: shadow gradient, inverted, border frame, noise */
    {
        /* Codabar "A1234B" */
        const int32_t codabar_runs[] = {
            2, 2, 6, 6, 2, 6, 2, 2, /* A + gap (28px) */
            2, 2, 2, 2, 6, 6, 2, 2, /* 1 + gap (24px) */
            2, 2, 2, 6, 2, 2, 6, 2, /* 2 + gap (24px) */
            6, 6, 2, 2, 2, 2, 2, 2, /* 3 + gap (24px) */
            2, 2, 6, 2, 2, 6, 2, 2, /* 4 + gap (24px) */
            2, 6, 2, 6, 2, 2, 6     /* B (26px) => total 150px */
        };
        const int32_t w = 190;
        const int32_t h = 40;
        uint8_t img[190 * 40];
        barcode_result_list_t *res = NULL;

        /* 12a. Strong horizontal shadow gradient */
        render_padded_runs(img, w, h, 20, 1, codabar_runs,
                           sizeof(codabar_runs) / sizeof(codabar_runs[0]));
        for (int32_t y = 0; y < h; ++y) {
            for (int32_t x = 0; x < w; ++x) {
                float factor = 0.28f + 0.72f * ((float)x / (float)(w - 1));
                img[y * w + x] = (uint8_t)((float)img[y * w + x] * factor);
            }
        }
        barcode_status_t st = barcode_engine_decode_gray(engine, img, w, h, w, &res);
        assert(st == BARCODE_STATUS_OK);
        (void)st;
        assert(has_format_text(res, BARCODE_FORMAT_CODABAR, "1234"));
        barcode_engine_free_results(res);

        /* 12b. Inverted reflectance (white bars on black background) */
        render_padded_runs(img, w, h, 20, 1, codabar_runs,
                           sizeof(codabar_runs) / sizeof(codabar_runs[0]));
        for (size_t i = 0; i < sizeof(img); ++i) {
            img[i] = (uint8_t)(255 - img[i]);
        }
        st = barcode_engine_decode_gray(engine, img, w, h, w, &res);
        assert(st == BARCODE_STATUS_OK);
        assert(has_format_text(res, BARCODE_FORMAT_CODABAR, "1234"));
        barcode_engine_free_results(res);

        /* 12c. Solid outer border frame around barcode */
        render_padded_runs(img, w, h, 20, 1, codabar_runs,
                           sizeof(codabar_runs) / sizeof(codabar_runs[0]));
        for (int32_t x = 0; x < w; ++x) {
            img[x] = 0;
            img[w + x] = 0;
            img[(h - 2) * w + x] = 0;
            img[(h - 1) * w + x] = 0;
        }
        for (int32_t y = 0; y < h; ++y) {
            img[y * w] = 0;
            img[y * w + 1] = 0;
            img[y * w + (w - 2)] = 0;
            img[y * w + (w - 1)] = 0;
        }
        st = barcode_engine_decode_gray(engine, img, w, h, w, &res);
        assert(st == BARCODE_STATUS_OK);
        assert(has_format_text(res, BARCODE_FORMAT_CODABAR, "1234"));
        barcode_engine_free_results(res);

        /* 12d. Deterministic pseudo-random noise image must yield 0 false positives */
        uint32_t rng = 0x12345678u;
        for (size_t i = 0; i < sizeof(img); ++i) {
            rng = rng * 1664525u + 1013904223u;
            img[i] = (uint8_t)(rng >> 24);
        }
        barcode_engine_decode_gray(engine, img, w, h, w, &res);
        assert(barcode_engine_get_result_count(res) == 0);
        barcode_engine_free_results(res);
    }

    barcode_engine_destroy(engine);
    return 0;
}
