#pragma once
// Turns numbers into bytes and back.
//
// Why not just send a struct with memcpy? Compilers add padding, CPUs may order bytes
// differently, and a packet from the network can be any length and contain anything.
// Everything we send goes through these two classes instead.

#include <cstddef>
#include <cstdint>

namespace Net {

// Writes into a buffer owned by the caller. If something doesn't fit, nothing of it is
// written, Ok() becomes false, and every later write is ignored.
class ByteWriter {
public:
    ByteWriter(uint8_t* buffer, size_t capacity) : buffer_(buffer), capacity_(capacity) {}

    void U8(uint8_t value);
    void U16(uint16_t value);
    void U32(uint32_t value);

    bool Ok() const { return ok_; }
    size_t Size() const { return used_; }

private:
    uint8_t* buffer_;
    size_t capacity_;
    size_t used_ = 0;
    bool ok_ = true;
};

// Reads the same values back. Reading past the end returns 0, makes Ok() false, and every
// later read also returns 0. Callers read everything first, then check Ok() once.
class ByteReader {
public:
    ByteReader(const uint8_t* data, size_t size) : data_(data), size_(size) {}

    uint8_t U8();
    uint16_t U16();
    uint32_t U32();

    bool Ok() const { return ok_; }
    size_t Remaining() const { return size_ - at_; }

private:
    const uint8_t* data_;
    size_t size_;
    size_t at_ = 0;
    bool ok_ = true;
};

}  // namespace Net
