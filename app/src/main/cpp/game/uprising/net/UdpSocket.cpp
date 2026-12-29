#include "net/UdpSocket.hpp"

#include <arpa/inet.h>
#include <cerrno>
#include <cstdlib>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

namespace Net {

std::optional<Address> ParseAddress(const std::string& text) {
    const size_t colon = text.rfind(':');
    if (colon == std::string::npos) return std::nullopt;

    in_addr ip{};
    if (inet_pton(AF_INET, text.substr(0, colon).c_str(), &ip) != 1) return std::nullopt;

    const std::string port = text.substr(colon + 1);
    if (port.empty() || port.size() > 5 || port.find_first_not_of("0123456789") != std::string::npos)
        return std::nullopt;
    const long number = std::strtol(port.c_str(), nullptr, 10);
    if (number < 1 || number > 65535) return std::nullopt;

    return Address{ntohl(ip.s_addr), static_cast<uint16_t>(number)};
}

std::string ToString(const Address& a) {
    return std::to_string(a.ip >> 24) + "." + std::to_string((a.ip >> 16) & 0xFF) + "." +
           std::to_string((a.ip >> 8) & 0xFF) + "." + std::to_string(a.ip & 0xFF) + ":" +
           std::to_string(a.port);
}

// ============================================================================
// EXERCISE 2: talk to the operating system
//
// These are the same system calls on your laptop and on Android. Read `man 7 udp`, `man 7 ip`,
// `man 2 bind`, `man 2 sendto` and `man 2 recvfrom` as you go.
//
// Open:
//   1. socket(AF_INET, SOCK_DGRAM, 0). A result below 0 is an error.
//   2. Make it non-blocking with fcntl: read the flags (F_GETFL), add O_NONBLOCK, write them
//      back (F_SETFL). Otherwise recvfrom would freeze the whole game until a packet arrives.
//   3. Fill a sockaddr_in: sin_family, sin_port, sin_addr.s_addr = htonl(INADDR_ANY).
//   4. bind() it. This fails if another program has the port.
//   If a later step fails, close the socket. Also decide: what if it's already open?
//
// LocalPort:
//   getsockname() fills in a sockaddr_in. Needed because Open(0) lets the system choose.
//
// SendTo:
//   sendto() with a sockaddr_in made from `to`. Success means it returned exactly `size`.
//   Refuse anything above kMaxPacket.
//
// ReceiveFrom:
//   recvfrom() with a sockaddr_in to learn who sent it. Set the length argument before the call.
//   Below 0 with errno EAGAIN/EWOULDBLOCK is the normal "nothing waiting".
//   Then think about a packet LARGER than `capacity`. By default the system cuts it off and
//   doesn't tell you. Look up MSG_TRUNC in `man 2 recvfrom`. We want such a packet thrown away.
//   When you throw one away, look for the next packet instead of returning "nothing": the
//   caller stops reading when it hears "nothing", and good packets may be queued behind it.
//
// Watch out for:
//   - htons/htonl when filling a sockaddr_in, ntohs/ntohl when reading one. Forgetting is the
//     classic bug: port 4000 silently becomes port 40975.
//
// Test: ./build/uprising/net_tests 2
// ============================================================================

bool UdpSocket::Open(uint16_t port) {
    (void)port;
    return false;  // TODO(exercise 2)
}

void UdpSocket::Close() {
    if (fd_ >= 0) ::close(fd_);
    fd_ = -1;
}

uint16_t UdpSocket::LocalPort() const {
    return 0;  // TODO(exercise 2)
}

bool UdpSocket::SendTo(const Address& to, const uint8_t* data, size_t size) {
    (void)to, (void)data, (void)size;
    return false;  // TODO(exercise 2)
}

std::optional<size_t> UdpSocket::ReceiveFrom(Address& from, uint8_t* buffer, size_t capacity) {
    (void)from, (void)buffer, (void)capacity;
    return std::nullopt;  // TODO(exercise 2)
}

}  // namespace Net
