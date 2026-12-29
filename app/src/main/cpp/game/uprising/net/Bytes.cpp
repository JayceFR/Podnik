#include "net/Bytes.hpp"

namespace Net {

void ByteWriter::U8(uint8_t value) {
    if (!ok_ || capacity_ - used_ < 1) {
        ok_ = false;
        return;
    }
    buffer_[used_++] = value;
}

void ByteWriter::U16(uint16_t value) {
    if (!ok_ || capacity_ - used_ < 2){
        ok_ = false;
        return;
    }
    uint8_t hi = (value >> 8) & 0xff;
    uint8_t lo = value & 0xff;
    buffer_[used_++] = hi;
    buffer_[used_++] = lo;
}

void ByteWriter::U32(uint32_t value) {
    if (!ok_ || capacity_ - used_ < 4){
        ok_ = false;
        return;
    }
    for (int shift = 24; shift >= 0; shift -= 8){
        uint8_t val = value >> shift;
        buffer_[used_++] = val;
    }
}

uint8_t ByteReader::U8() {
    if (!ok_ || size_ - at_ < 1) {
        ok_ = false;
        return 0;
    }
    return data_[at_++];
}

uint16_t ByteReader::U16() {
    if (!ok_ || size_ - at_ < 2) {
        ok_ = false;
        return 0;
    }
    uint8_t hi = data_[at_++];
    uint8_t lo = data_[at_++];
    uint16_t ret = (hi << 8) + lo;
    return ret;
}

uint32_t ByteReader::U32() {
    if (!ok_ || size_ - at_ < 4) {
        ok_ = false;
        return 0;
    }
    uint32_t res = 0x0;

    for (int shift = 24; shift >= 0; shift -= 8){
        uint8_t dat = data_[at_++];
        res += dat << shift;
    }

    return res;
}

}  // namespace Net
