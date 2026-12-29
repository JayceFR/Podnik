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

bool UdpSocket::Open(uint16_t port) {
    Close();

    // Tmp file descriptor
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) return false;

    auto fail = [fd](){
        close(fd);
        return false;
    };

    // Set the flag to non blocking
    int flags = fcntl(fd, F_GETFL);
    if (flags < 0) return fail();
    if (fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0) return fail();

    // Prepare the address
    sockaddr_in address{};
    address.sin_addr.s_addr = htonl(INADDR_ANY); // Listen on WIFI, loopback everything
    address.sin_family = AF_INET;
    address.sin_port = htons(port);

    // Bind it
    if (bind(fd, reinterpret_cast<sockaddr*>(&address), sizeof address) < 0) return fail();

    fd_ = fd;
    return true;
}

void UdpSocket::Close() {
    if (fd_ >= 0) ::close(fd_);
    fd_ = -1;
}

uint16_t UdpSocket::LocalPort() const {
    sockaddr_in address{};
    socklen_t len = sizeof address;
    if (getsockname(fd_, reinterpret_cast<sockaddr*>(&address), &len) < 0) return 0;
    return ntohs(address.sin_port);
}

bool UdpSocket::SendTo(const Address& to, const uint8_t* data, size_t size) {
    if (size > kMaxPacket){
        return false;
    }
    sockaddr_in address{};
    address.sin_port = htons(to.port);
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(to.ip);

    ssize_t sent = sendto(fd_, data, size, 0, reinterpret_cast<sockaddr*>(&address), sizeof address);
    return sent >= 0 && static_cast<size_t>(sent) == size;
}

std::optional<size_t> UdpSocket::ReceiveFrom(Address& from, uint8_t* buffer, size_t capacity) {
    while (true){
        sockaddr_in address{};
        socklen_t length = sizeof address;
        ssize_t got = recvfrom(fd_, buffer, capacity, MSG_TRUNC, reinterpret_cast<sockaddr*>(&address), &length);
        if (got < 0) break;
        if (static_cast<size_t>(got) > capacity) continue;
        from.ip = ntohl(address.sin_addr.s_addr);
        from.port = ntohs(address.sin_port);
        return static_cast<size_t>(got);
    }
    return std::nullopt;
}

}  // namespace Net
