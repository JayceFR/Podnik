#pragma once
// A non-blocking IPv4 UDP socket.
//
// UDP gives you exactly this: "here are some bytes, try to get them to that address". Packets
// can vanish, arrive twice, or arrive in the wrong order. What it does promise is that a packet
// arrives whole or not at all, and that a lost one never holds up the next one. That last part
// is why games use it: an old position is useless once a newer one exists.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace Net {

// Biggest packet we ever send. Most links carry 1500 bytes including IP and UDP headers. Larger
// packets get split up, and losing one piece loses them all, so stay comfortably below.
constexpr size_t kMaxPacket = 1200;

// Both fields are in normal (host) byte order. Only UdpSocket.cpp deals with network order.
struct Address {
    uint32_t ip = 0;
    uint16_t port = 0;

    bool operator==(const Address& o) const { return ip == o.ip && port == o.port; }
    bool operator!=(const Address& o) const { return !(*this == o); }
};

std::optional<Address> ParseAddress(const std::string& text);  // "192.168.1.20:4000"
std::string ToString(const Address& address);

class UdpSocket {
public:
    UdpSocket() = default;
    ~UdpSocket() { Close(); }
    UdpSocket(const UdpSocket&) = delete;  // two owners would close the same socket twice
    UdpSocket& operator=(const UdpSocket&) = delete;

    // Port 0 lets the system pick a free one. Returns false, and stays closed, on failure.
    bool Open(uint16_t port);
    void Close();
    bool IsOpen() const { return fd_ >= 0; }

    // The port we actually got, or 0 if closed.
    uint16_t LocalPort() const;

    // True means "handed to the system", NOT "arrived".
    bool SendTo(const Address& to, const uint8_t* data, size_t size);

    // Takes one waiting packet and returns its size. Empty means nothing is waiting. Size 0 is a
    // real, empty packet, which is why this isn't a plain number. Never waits.
    std::optional<size_t> ReceiveFrom(Address& from, uint8_t* buffer, size_t capacity);

private:
    int fd_ = -1;
};

}  // namespace Net
