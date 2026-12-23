#include "barcode/barcode.h"

#include "2d/common/gf_rs.hpp"
#include "2d/common/perspective_transform.hpp"
#include "2d/gs1_composite/gs1_composite_decoder.hpp"
#include "2d/pdf417/pdf417_decoder.hpp"
#include "2d/qr/qr_decoder.hpp"

#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {

void test_format_registry() {
    const size_t n = barcode_engine_get_supported_formats(nullptr, 0);
    assert(n == 100);
    std::vector<barcode_format_t> fmts(n);
    assert(barcode_engine_get_supported_formats(fmts.data(), n) == 100);
    bool has_qr = false, has_mqr = false, has_dm = false, has_az = false, has_pdf = false;
    bool has_cpdf = false, has_maxi = false, has_mpdf = false, has_rmqr = false, has_dc = false;
    bool has_hx = false, has_gm = false, has_c1 = false;
    bool has_cca = false, has_ccb = false, has_ccc = false, has_qrm1 = false, has_ultra = false,
         has_jab = false;
    for (auto f : fmts) {
        if (f == BARCODE_FORMAT_QR_CODE) {
            has_qr = true;
        } else if (f == BARCODE_FORMAT_MICRO_QR_CODE) {
            has_mqr = true;
        } else if (f == BARCODE_FORMAT_DATA_MATRIX) {
            has_dm = true;
        } else if (f == BARCODE_FORMAT_AZTEC_CODE) {
            has_az = true;
        } else if (f == BARCODE_FORMAT_PDF417) {
            has_pdf = true;
        } else if (f == BARCODE_FORMAT_COMPACT_PDF417) {
            has_cpdf = true;
        } else if (f == BARCODE_FORMAT_MAXICODE) {
            has_maxi = true;
        } else if (f == BARCODE_FORMAT_MICRO_PDF417) {
            has_mpdf = true;
        } else if (f == BARCODE_FORMAT_RMQR_CODE) {
            has_rmqr = true;
        } else if (f == BARCODE_FORMAT_DOTCODE) {
            has_dc = true;
        } else if (f == BARCODE_FORMAT_HAN_XIN) {
            has_hx = true;
        } else if (f == BARCODE_FORMAT_GRID_MATRIX) {
            has_gm = true;
        } else if (f == BARCODE_FORMAT_CODE_ONE) {
            has_c1 = true;
        } else if (f == BARCODE_FORMAT_GS1_COMPOSITE_CCA) {
            has_cca = true;
        } else if (f == BARCODE_FORMAT_GS1_COMPOSITE_CCB) {
            has_ccb = true;
        } else if (f == BARCODE_FORMAT_GS1_COMPOSITE_CCC) {
            has_ccc = true;
        } else if (f == BARCODE_FORMAT_QR_CODE_MODEL_1) {
            has_qrm1 = true;
        } else if (f == BARCODE_FORMAT_ULTRACODE) {
            has_ultra = true;
        } else if (f == BARCODE_FORMAT_JAB_CODE) {
            has_jab = true;
        }
    }
    assert(has_qr && has_mqr && has_dm && has_az && has_pdf && has_cpdf && has_maxi && has_mpdf &&
           has_rmqr && has_dc && has_hx && has_gm && has_c1 && has_cca && has_ccb && has_ccc &&
           has_qrm1 && has_ultra && has_jab);
}

void rs_encode_gf2m(const barcode::twod::GfField &f, const std::vector<int> &data, int ec_count,
                    std::vector<int> &out_cw) {
    // Build generator polynomial g(x) = prod_{i=0}^{ec_count-1} (x - alpha^(i + base))
    std::vector<int> gen = {1};
    for (int i = 0; i < ec_count; ++i) {
        const int root = f.exp(i + f.generator_base());
        std::vector<int> next(gen.size() + 1u, 0);
        for (size_t j = 0; j < gen.size(); ++j) {
            next[j] ^= gen[j];
            next[j + 1] ^= f.mul(gen[j], root);
        }
        gen = std::move(next);
    }
    out_cw = data;
    out_cw.resize(data.size() + static_cast<size_t>(ec_count), 0);
    for (size_t i = 0; i < data.size(); ++i) {
        const int coef = out_cw[i];
        if (coef == 0) {
            continue;
        }
        for (size_t j = 0; j < gen.size(); ++j) {
            out_cw[i + j] ^= f.mul(coef, gen[j]);
        }
    }
    for (size_t i = 0; i < data.size(); ++i) {
        out_cw[i] = data[i];
    }
}

void test_rs_roundtrip() {
    // QR GF(256, 0x11D, fcr=0)
    {
        const auto &gf = barcode::twod::GfField::qr_256();
        std::vector<int> data = {0x40, 0x52, 0x48, 0x65, 0x6C, 0x6C, 0x6F, 0xEC, 0x11};
        std::vector<int> cw;
        rs_encode_gf2m(gf, data, 10, cw);
        std::vector<int> corrupted = cw;
        corrupted[0] ^= 0x3A;
        corrupted[4] ^= 0xFF;
        corrupted[12] ^= 0x11;
        corrupted[17] ^= 0x05;
        assert(barcode::twod::rs_decode_gf2m(gf, corrupted, 10));
        assert(corrupted == cw);
        // Unrecoverable (6 errors > 10/2)
        corrupted[0] ^= 0x01;
        corrupted[1] ^= 0x02;
        corrupted[2] ^= 0x03;
        corrupted[3] ^= 0x04;
        corrupted[4] ^= 0x05;
        corrupted[5] ^= 0x06;
        assert(!barcode::twod::rs_decode_gf2m(gf, corrupted, 10));
    }

    // Data Matrix GF(256, 0x12D, fcr=1)
    {
        const auto &gf = barcode::twod::GfField::datamatrix_256();
        std::vector<int> data = {73, 66, 68, 129, 42, 99, 10, 20};
        std::vector<int> cw;
        rs_encode_gf2m(gf, data, 7, cw);
        std::vector<int> corrupted = cw;
        corrupted[1] ^= 0xAA;
        corrupted[5] ^= 0x55;
        corrupted[13] ^= 0x0F;
        assert(barcode::twod::rs_decode_gf2m(gf, corrupted, 7));
        assert(corrupted == cw);
    }

    // Aztec GF(64, 0x43, fcr=1) & GF(16, 0x13, fcr=1)
    {
        const auto &gf16 = barcode::twod::GfField::aztec_16();
        std::vector<int> data = {0x5, 0xA};
        std::vector<int> cw;
        rs_encode_gf2m(gf16, data, 5, cw);
        std::vector<int> corrupted = cw;
        corrupted[0] ^= 0x3;
        corrupted[4] ^= 0x9;
        assert(barcode::twod::rs_decode_gf2m(gf16, corrupted, 5));
        assert(corrupted == cw);
    }
    {
        const auto &gf64 = barcode::twod::GfField::aztec_64();
        std::vector<int> data = {1, 20, 33, 44, 55, 60};
        std::vector<int> cw;
        rs_encode_gf2m(gf64, data, 6, cw);
        std::vector<int> corrupted = cw;
        corrupted[2] ^= 0x1F;
        corrupted[9] ^= 0x07;
        assert(barcode::twod::rs_decode_gf2m(gf64, corrupted, 6));
        assert(corrupted == cw);
    }
}

void test_perspective_transform() {
    const auto t = barcode::twod::PerspectiveTransform::quad_to_quad(
        {0.0f, 0.0f}, {10.0f, 0.0f}, {10.0f, 10.0f}, {0.0f, 10.0f}, {2.0f, 3.0f}, {22.0f, 3.0f},
        {24.0f, 25.0f}, {0.0f, 23.0f});
    assert(t.valid);
    const auto p0 = t.transform(0.0f, 0.0f);
    const auto p2 = t.transform(10.0f, 10.0f);
    assert(std::fabs(p0.x - 2.0f) < 0.01f && std::fabs(p0.y - 3.0f) < 0.01f);
    assert(std::fabs(p2.x - 24.0f) < 0.01f && std::fabs(p2.y - 25.0f) < 0.01f);
}

void test_rs_mod929_erasures() {
    auto mod929 = [](int x) {
        int r = x % 929;
        return r < 0 ? r + 929 : r;
    };
    auto mul929 = [&](int a, int b) { return mod929(a * b); };
    // Generator g(x) = prod_{i=1}^{ec_count} (x - 3^i) mod 929
    const int ec_count = 8;
    std::vector<int> exp3(16, 1);
    for (int i = 1; i < 16; ++i) {
        exp3[static_cast<size_t>(i)] = mul929(exp3[static_cast<size_t>(i - 1)], 3);
    }
    std::vector<int> gen = {1};
    for (int i = 1; i <= ec_count; ++i) {
        const int root = exp3[static_cast<size_t>(i)];
        std::vector<int> next(gen.size() + 1u, 0);
        for (size_t j = 0; j < gen.size(); ++j) {
            next[j] = mod929(next[j] + gen[j]);
            next[j + 1] = mod929(next[j + 1] - mul929(gen[j], root));
        }
        gen = std::move(next);
    }
    const std::vector<int> data = {9, 27, 79, 261, 147, 30, 512, 423, 149};
    std::vector<int> cw = data;
    cw.resize(data.size() + static_cast<size_t>(ec_count), 0);
    for (size_t i = 0; i < data.size(); ++i) {
        const int coef = cw[i];
        if (coef == 0) {
            continue;
        }
        for (size_t j = 0; j < gen.size(); ++j) {
            cw[i + j] = mod929(cw[i + j] - mul929(coef, gen[j]));
        }
    }
    for (size_t i = 0; i < data.size(); ++i) {
        cw[i] = data[i];
    }
    for (size_t i = data.size(); i < cw.size(); ++i) {
        cw[i] = mod929(-cw[i]);
    }

    // 3 erasures (cut-top)
    {
        std::vector<int> corrupted = cw;
        const std::vector<int> erasures = {0, 1, 2};
        for (int idx : erasures) {
            corrupted[static_cast<size_t>(idx)] = 0;
        }
        assert(barcode::twod::rs_decode_mod929(corrupted, ec_count, erasures));
        assert(corrupted == cw);
    }
    // 3 erasures (cut-bot)
    {
        std::vector<int> corrupted = cw;
        const std::vector<int> erasures = {14, 15, 16};
        for (int idx : erasures) {
            corrupted[static_cast<size_t>(idx)] = 0;
        }
        assert(barcode::twod::rs_decode_mod929(corrupted, ec_count, erasures));
        assert(corrupted == cw);
    }
    // Unrecoverable: 9 erasures > ec_count (8) must fail safely
    {
        std::vector<int> corrupted = cw;
        const std::vector<int> erasures = {0, 1, 2, 3, 4, 5, 6, 7, 8};
        assert(!barcode::twod::rs_decode_mod929(corrupted, ec_count, erasures));
    }
}

void test_rs_mod113_roundtrip() {
    auto mod113 = [](int x) {
        int r = x % 113;
        return r < 0 ? r + 113 : r;
    };
    auto mul113 = [&](int a, int b) { return mod113(a * b); };
    const int ec_count = 6;
    std::vector<int> exp3(16, 1);
    for (int i = 1; i < 16; ++i) {
        exp3[static_cast<size_t>(i)] = mul113(exp3[static_cast<size_t>(i - 1)], 3);
    }
    std::vector<int> gen = {1};
    for (int i = 1; i <= ec_count; ++i) {
        const int root = exp3[static_cast<size_t>(i)];
        std::vector<int> next(gen.size() + 1u, 0);
        for (size_t j = 0; j < gen.size(); ++j) {
            next[j] = mod113(next[j] + gen[j]);
            next[j + 1] = mod113(next[j + 1] - mul113(gen[j], root));
        }
        gen = std::move(next);
    }
    const std::vector<int> data = {0, 106, 40, 37, 44, 44, 47};
    std::vector<int> cw = data;
    cw.resize(data.size() + static_cast<size_t>(ec_count), 0);
    for (size_t i = 0; i < data.size(); ++i) {
        const int coef = cw[i];
        if (coef == 0) {
            continue;
        }
        for (size_t j = 0; j < gen.size(); ++j) {
            cw[i + j] = mod113(cw[i + j] - mul113(coef, gen[j]));
        }
    }
    for (size_t i = 0; i < data.size(); ++i) {
        cw[i] = data[i];
    }
    for (size_t i = data.size(); i < cw.size(); ++i) {
        cw[i] = mod113(-cw[i]);
    }
    // 2 unknown errors (<= ec_count/2 = 3)
    {
        std::vector<int> corrupted = cw;
        corrupted[1] = mod113(corrupted[1] + 17);
        corrupted[9] = mod113(corrupted[9] + 55);
        assert(barcode::twod::rs_decode_mod113(corrupted, ec_count));
        assert(corrupted == cw);
    }
    // 2 erasures + 1 error
    {
        std::vector<int> corrupted = cw;
        corrupted[0] = 0;
        corrupted[3] = 0;
        corrupted[8] = mod113(corrupted[8] + 29);
        assert(barcode::twod::rs_decode_mod113(corrupted, ec_count, {0, 3}));
        assert(corrupted == cw);
    }
    // Unrecoverable: 7 erasures > 6
    {
        std::vector<int> corrupted = cw;
        assert(!barcode::twod::rs_decode_mod113(corrupted, ec_count, {0, 1, 2, 3, 4, 5, 6}));
    }
}

void test_macro_pdf417() {
    // Exact ISO/IEC 15438 §5.4.4 encoding matching Zint --structapp="1,2,001002":
    // Text: "MACRO" (360, 77, 449)
    // Macro control block 928: segment_index = base900(111, 100) -> 0, file_id = 001002 (1, 2)
    // Optional field 923, designator 1: segment_count = base900(111, 102) -> 2
    // Terminator 922 (is_last_segment = true)
    const std::vector<int> cw = {14, 360, 77, 449, 928, 111, 100, 1, 2, 923, 1, 111, 102, 922};
    std::vector<uint8_t> payload;
    std::string text;
    barcode::MacroPdf417Info macro;
    assert(barcode::twod::decode_pdf417_stream_with_macro(cw, payload, text, macro));
    assert(text == "MACRO");
    assert(macro.present);
    assert(macro.segment_index == 0);
    assert(macro.file_id == "001002");
    assert(macro.segment_count == 2);
    assert(macro.is_last_segment);
    assert(macro.filename.empty());
}

void test_gs1_composite() {
    std::string out;
    // Exact Zint CC-A vector for "[10]ABC123"
    assert(barcode::twod::decode_gs1_composite_bitstring(
        "101100001000001000011000100011000111010000010000100001000010000100001000010000", out));
    assert(out == "10ABC123");
    // Exact Zint CC-B vector for "[10]LOTB99[17]270630" (exercises 3-bit ALPHA->NUM latch 000)
    assert(barcode::twod::decode_gs1_composite_bitstring(
        "101100001010111011101100111000010001110100111011110101111010101100110100100100000001000010"
        "000100",
        out));
    assert(out == std::string("10LOTB99\x1D") + "17270630");
}

void test_sqrc_public_payload() {
    // Public Byte("PUB") [0100 00000011 'P' 'U' 'B'] + Terminator [0000] followed by simulated
    // SQRC encrypted private-segment bytes (non-0xEC/0x11) must cleanly recover public data.
    const std::vector<uint8_t> sqrc_stream = {0x40, 0x35, 0x05, 0x54, 0x20, 0xA7, 0x9B, 0x3C};
    std::vector<uint8_t> payload;
    std::string text;
    assert(barcode::twod::decode_qr_payload_stream(sqrc_stream, 1, payload, text));
    assert(text == "PUB");

    // Unsupported/invalid mode (0xB) without terminator must be rejected cleanly.
    const std::vector<uint8_t> invalid_stream = {0xB1, 0x23, 0x45, 0x67};
    assert(!barcode::twod::decode_qr_payload_stream(invalid_stream, 1, payload, text));
}

void test_negative_noise() {
    barcode_engine_t *engine = barcode_engine_create();
    assert(engine != nullptr);
    std::vector<uint8_t> noise(128u * 128u);
    uint32_t state = 0x12345678u;
    for (auto &px : noise) {
        state = state * 1664525u + 1013904223u;
        px = static_cast<uint8_t>(state >> 24);
    }
    barcode_result_list_t *results = nullptr;
    const auto st = barcode_engine_decode_gray(engine, noise.data(), 128, 128, 128, &results);
    assert(st == BARCODE_STATUS_NOT_FOUND);
    assert(barcode_engine_get_result_count(results) == 0);
    barcode_engine_free_results(results);
    barcode_engine_destroy(engine);
}

} // namespace

int main() {
    test_format_registry();
    test_rs_roundtrip();
    test_rs_mod929_erasures();
    test_rs_mod113_roundtrip();
    test_macro_pdf417();
    test_gs1_composite();
    test_sqrc_public_payload();
    test_perspective_transform();
    test_negative_noise();
    std::printf("test_2d_decoders: PASS\n");
    return 0;
}
