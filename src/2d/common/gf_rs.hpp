#ifndef BARCODE_2D_GF_RS_HPP
#define BARCODE_2D_GF_RS_HPP

#include <cstdint>
#include <vector>

namespace barcode::twod {

/**
 * @brief Binary Galois Field GF(2^m) for m <= 12 (QR, Micro QR, Data Matrix, Aztec).
 */
class GfField {
  public:
    GfField(uint32_t primitive, int size, int generator_base);

    int size() const { return size_; }
    int generator_base() const { return generator_base_; }

    int exp(int a) const { return exp_table_[static_cast<size_t>(a)]; }
    int log(int a) const { return log_table_[static_cast<size_t>(a)]; }

    int mul(int a, int b) const {
        if (a == 0 || b == 0) {
            return 0;
        }
        return exp_table_[static_cast<size_t>(
            (log_table_[static_cast<size_t>(a)] + log_table_[static_cast<size_t>(b)]) %
            (size_ - 1))];
    }

    int inv(int a) const {
        if (a == 0) {
            return 0;
        }
        return exp_table_[static_cast<size_t>(size_ - 1 - log_table_[static_cast<size_t>(a)])];
    }

    static const GfField &qr_256();         // x^8 + x^4 + x^3 + x^2 + 1 (0x11D), base 0
    static const GfField &datamatrix_256(); // x^8 + x^5 + x^3 + x^2 + 1 (0x12D), base 1
    static const GfField &aztec_16();       // x^4 + x + 1 (0x13), base 1
    static const GfField &aztec_64();       // x^6 + x + 1 (0x43), base 1
    static const GfField &aztec_256();      // x^8 + x^5 + x^3 + x^2 + 1 (0x12D), base 1
    static const GfField &aztec_1024();     // x^10 + x^3 + 1 (0x409), base 1
    static const GfField &aztec_4096();     // x^12 + x^6 + x^4 + x + 1 (0x1069), base 1

  private:
    int size_ = 0;
    int generator_base_ = 0;
    std::vector<int> exp_table_;
    std::vector<int> log_table_;
};

/**
 * @brief Decodes Reed-Solomon codeword vector (MSB / highest-degree first) in place
 *        over GF(2^m) with `ec_count` parity symbols. Verifies zero syndromes on return.
 */
bool rs_decode_gf2m(const GfField &field, std::vector<int> &codewords, int ec_count);

/**
 * @brief Decodes PDF417 Reed-Solomon codewords over prime field GF(929).
 *        `codewords` includes data + `ec_count` error-correction codewords.
 *        Optional `erasures` lists indices (from 0 = start of data) known to be erased.
 */
bool rs_decode_mod929(std::vector<int> &codewords, int ec_count,
                      const std::vector<int> &erasures = {});

/**
 * @brief Decodes DotCode Reed-Solomon codewords over prime field GF(113)
 *        (generator roots 3^1..3^ec_count). Supports optional known erasure indices.
 */
bool rs_decode_mod113(std::vector<int> &codewords, int ec_count,
                      const std::vector<int> &erasures = {});

} // namespace barcode::twod

#endif // BARCODE_2D_GF_RS_HPP
