// Everything from exercises 1-5 together: two programs keeping a connection alive.
//
//   Terminal 1:  ./build/uprising/net_demo host 4000
//   Terminal 2:  ./build/uprising/net_demo join 127.0.0.1:4000 10 50
//                                               loss in % --^  ^-- lag in ms
// Loss and lag are optional, work for both sides, and affect what that side SENDS.

#include "net/Acks.hpp"
#include "net/BadNetwork.hpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>

using namespace Net;

static double Now() {
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

int main(int argc, char** argv) {
    const std::string mode = argc > 2 ? argv[1] : "";
    if (mode != "host" && mode != "join") {
        std::puts("net_demo host <port> [loss %] [lag ms]\nnet_demo join <ip:port> [loss %] [lag ms]");
        return 1;
    }

    std::optional<Address> peer;
    int port = 0;
    if (mode == "join") {
        peer = ParseAddress(argv[2]);
        if (!peer) return std::puts("That isn't an address like 192.168.1.20:4000"), 1;
    } else {
        port = std::atoi(argv[2]);
        if (port < 1 || port > 65535) return std::puts("The port must be 1-65535"), 1;
    }

    UdpSocket socket;
    if (!socket.Open(static_cast<uint16_t>(port)))
        return std::puts("Couldn't open the socket. Is exercise 2 done, and the port free?"), 1;

    BadNetwork::Settings bad;
    bad.loss = argc > 3 ? std::atof(argv[3]) / 100 : 0;
    bad.lag = argc > 4 ? std::atof(argv[4]) / 1000 : 0;
    bad.jitter = bad.lag / 4;
    BadNetwork network(bad);

    ReceivedHistory received;
    SentHistory sent;
    uint16_t next = 0;
    int sentCount = 0, arrived = 0, got = 0;
    double sendAt = Now(), printAt = sendAt + 1;
    std::printf("Listening on port %d\n", socket.LocalPort());

    while (true) {
        const double now = Now();

        Address from;
        uint8_t buffer[kMaxPacket];
        while (auto size = socket.ReceiveFrom(from, buffer, sizeof buffer)) {
            ByteReader reader(buffer, *size);
            PacketHeader header;
            if (!ReadHeader(reader, header)) continue;
            if (!peer) {
                peer = from;
                std::printf("%s joined\n", ToString(from).c_str());
            }
            if (from != *peer) continue;
            if (received.OnReceived(header.sequence)) got++;
            if (header.hasAck) arrived += static_cast<int>(sent.OnAck(header.ack, header.ackBits, now).size());
        }

        if (peer && now >= sendAt) {
            sendAt = now + 1.0 / 20;
            PacketHeader header;
            header.sequence = next++;
            header.hasAck = received.Any();
            header.ack = received.Ack();
            header.ackBits = received.AckBits();
            uint8_t out[kMaxPacket];
            ByteWriter writer(out, sizeof out);
            WriteHeader(writer, header);
            sent.OnSent(header.sequence, now);
            network.Send(*peer, out, writer.Size(), now);
            sentCount++;
        }
        network.Update(socket, now);

        if (now >= printAt) {
            printAt = now + 1;
            std::printf("rtt %5.1f ms | sent %d, arrived %d, lost %d | received %d\n", sent.Rtt() * 1000,
                        sentCount, arrived, sent.Lost(), got);
            std::fflush(stdout);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
}
