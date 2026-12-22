#ifndef BARCODE_2D_BIT_READER_HPP
#define BARCODE_2D_BIT_READER_HPP

#include <cstddef>
#include <cstdint>
#include <vector>

namespace barcode::twod {

class BitReader {
  public:
    explicit BitReader(const std::vector<uint8_t> &bytes)
        : data_(bytes.data()), size_bytes_(bytes.size()) {}

    BitReader(const uint8_t *data, size_t size_bytes) : data_(data), size_bytes_(size_bytes) {}

    size_t available() const {
        const size_t total = size_bytes_ * 8u;
        const size_t used = byte_offset_ * 8u + static_cast<size_t>(bit_offset_);
        return used < total ? (total - used) : 0u;
    }

    size_t bit_position() const { return byte_offset_ * 8u + static_cast<size_t>(bit_offset_); }

    bool read_bits(int num_bits, uint32_t &out_val) {
        if (num_bits < 0 || num_bits > 32 || available() < static_cast<size_t>(num_bits)) {
            return false;
        }
        uint32_t result = 0;
        int remaining = num_bits;
        while (remaining > 0) {
            const int bits_in_byte = 8 - bit_offset_;
            const int take = remaining < bits_in_byte ? remaining : bits_in_byte;
            const int shift = bits_in_byte - take;
            const uint32_t mask = (1u << take) - 1u;
            result =
                (result << take) | ((static_cast<uint32_t>(data_[byte_offset_]) >> shift) & mask);
            bit_offset_ += take;
            if (bit_offset_ == 8) {
                bit_offset_ = 0;
                ++byte_offset_;
            }
            remaining -= take;
        }
        out_val = result;
        return true;
    }

    bool read_bit(bool &out_bit) {
        uint32_t v = 0;
        if (!read_bits(1, v)) {
            return false;
        }
        out_bit = (v != 0);
        return true;
    }

    bool skip_bits(size_t count) {
        if (available() < count) {
            return false;
        }
        const size_t pos = bit_position() + count;
        byte_offset_ = pos / 8u;
        bit_offset_ = static_cast<int>(pos % 8u);
        return true;
    }

    void align_byte() {
        if (bit_offset_ != 0) {
            bit_offset_ = 0;
            ++byte_offset_;
        }
    }

    bool is_eof() const { return available() == 0; }

  private:
    const uint8_t *data_ = nullptr;
    size_t size_bytes_ = 0;
    size_t byte_offset_ = 0;
    int bit_offset_ = 0;
};

} // namespace barcode::twod

#endif // BARCODE_2D_BIT_READER_HPP
