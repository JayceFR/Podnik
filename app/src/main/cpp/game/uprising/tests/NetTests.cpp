// Tests for the exercises. `net_tests 3` runs exercise 3, `net_tests` runs all.

#include "net/Acks.hpp"
#include "net/UdpSocket.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>

using namespace Net;

static int failures = 0;

#define CHECK(condition, why)                                             \
    do {                                                                  \
        if (!(condition)) {                                               \
            failures++;                                                   \
            std::printf("  FAIL line %d: %s\n       %s\n", __LINE__, why, #condition); \
        }                                                                 \
    } while (0)

static void Exercise1() {
    uint8_t b[16] = {};
    ByteWriter w(b, sizeof b);
    w.U8(0x01);
    w.U16(0x1234);
    w.U32(0xAABBCCDD);
    const uint8_t expected[] = {0x01, 0x12, 0x34, 0xAA, 0xBB, 0xCC, 0xDD};
    CHECK(w.Ok() && w.Size() == 7, "1 + 2 + 4 bytes should have been written");
    CHECK(std::memcmp(b, expected, 7) == 0, "most significant byte goes first");

    ByteReader r(expected, sizeof expected);
    CHECK(r.U8() == 0x01, "U8 reads back");
    CHECK(r.U16() == 0x1234, "U16 reads back");
    CHECK(r.U32() == 0xAABBCCDD, "U32 reads back");
    CHECK(r.Ok() && r.Remaining() == 0, "everything was read, with no error");

    uint8_t small[4] = {9, 9, 9, 9};
    ByteWriter full(small, 3);
    full.U32(0x01020304);
    CHECK(!full.Ok() && full.Size() == 0, "a U32 doesn't fit in 3 bytes");
    CHECK(small[0] == 9 && small[3] == 9, "a write that doesn't fit writes nothing");
    full.U16(1);
    CHECK(full.Size() == 0 && small[0] == 9, "after a failed write, later ones are ignored");

    ByteWriter one(small, 1);
    one.U16(0x0102);
    CHECK(!one.Ok() && small[0] == 9, "a U16 doesn't fit in 1 byte");

    const uint8_t three[] = {1, 2, 3};
    ByteReader shortRead(three, 3);
    CHECK(shortRead.U32() == 0 && !shortRead.Ok(), "a U32 can't be read from 3 bytes");
    CHECK(shortRead.U16() == 0 && shortRead.U8() == 0, "after a failed read, later ones return 0");
    ByteReader shortRead16(three, 1);
    CHECK(shortRead16.U16() == 0 && !shortRead16.Ok(), "a U16 can't be read from 1 byte");
}

// Loopback is quick but not instant, so try for up to half a second.
static std::optional<size_t> Wait(UdpSocket& s, Address& from, uint8_t* b, size_t capacity) {
    for (int i = 0; i < 100; i++) {
        if (auto size = s.ReceiveFrom(from, b, capacity)) return size;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return std::nullopt;
}

static void Exercise2() {
    UdpSocket a, b;
    CHECK(a.Open(0) && b.Open(0), "port 0 should always open");
    if (!a.IsOpen() || !b.IsOpen()) return;
    CHECK(a.LocalPort() != 0 && a.LocalPort() != b.LocalPort(), "each socket gets its own port");

    UdpSocket taken;
    CHECK(!taken.Open(a.LocalPort()) && !taken.IsOpen(), "a port in use can't be opened");

    Address from;
    uint8_t in[64] = {};
    // If the program hangs here, the socket is still blocking.
    CHECK(!a.ReceiveFrom(from, in, sizeof in), "nothing waiting: return empty at once");

    const uint32_t loopback = 0x7F000001;  // 127.0.0.1
    const Address toB{loopback, b.LocalPort()};
    const uint8_t hello[] = {1, 2, 3, 4, 5};
    CHECK(a.SendTo(toB, hello, sizeof hello), "sending should work (check htons and htonl)");
    auto size = Wait(b, from, in, sizeof in);
    CHECK(size && *size == 5 && std::memcmp(in, hello, 5) == 0, "the same bytes should arrive");
    CHECK((from == Address{loopback, a.LocalPort()}), "`from` should be the sender, in host order");

    CHECK(a.SendTo(toB, hello, 0), "an empty packet is allowed");
    size = Wait(b, from, in, sizeof in);
    CHECK(size && *size == 0, "an empty packet isn't the same as nothing");

    uint8_t big[100] = {};
    a.SendTo(toB, big, sizeof big);
    a.SendTo(toB, hello, sizeof hello);
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    size = b.ReceiveFrom(from, in, sizeof in);
    CHECK(size && *size == 5, "skip a packet that was too big, and return the good one behind it");

    static uint8_t huge[kMaxPacket + 1] = {};
    CHECK(!a.SendTo(toB, huge, sizeof huge), "refuse to send more than kMaxPacket");

    const uint16_t port = a.LocalPort();
    a.Close();
    CHECK(a.LocalPort() == 0, "a closed socket has no port");
    CHECK(taken.Open(port), "closing should free the port");
}

static void Exercise3() {
    CHECK(SequenceDistance(5, 3) == 2, "5 is 2 ahead of 3");
    CHECK(SequenceDistance(3, 5) == -2, "3 is 2 behind 5");
    CHECK(SequenceDistance(7, 7) == 0, "the same number");
    CHECK(SequenceDistance(2, 65533) == 5, "2 is 5 ahead of 65533, across the wrap");
    CHECK(SequenceDistance(65533, 2) == -5, "and the other way round");
    CHECK(SequenceNewer(0, 65535) && !SequenceNewer(65535, 0), "0 comes after 65535");

    PacketHeader h;
    h.sequence = 0x1122;
    h.hasAck = true;
    h.ack = 0x3344;
    h.ackBits = 0x55667788;
    uint8_t b[32] = {};
    ByteWriter w(b, sizeof b);
    WriteHeader(w, h);
    const uint8_t expected[] = {0x50, 0x4F, 0x44, 0x01, 0x01, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88};
    CHECK(w.Size() == kHeaderSize && std::memcmp(b, expected, kHeaderSize) == 0, "layout as in Packet.hpp");

    PacketHeader back;
    ByteReader r(expected, sizeof expected);
    CHECK(ReadHeader(r, back), "a good header is accepted");
    CHECK(back.sequence == 0x1122 && back.hasAck && back.ack == 0x3344 && back.ackBits == 0x55667788,
          "every field reads back");

    for (size_t size = 0; size < kHeaderSize; size++) {
        PacketHeader untouched;
        untouched.sequence = 42;
        ByteReader cut(expected, size);
        CHECK(!ReadHeader(cut, untouched) && untouched.sequence == 42, "too short: refuse, header untouched");
    }
    uint8_t bad[kHeaderSize];
    std::memcpy(bad, expected, sizeof bad);
    bad[3] = 0x02;
    ByteReader otherVersion(bad, sizeof bad);
    CHECK(!ReadHeader(otherVersion, back), "another version: refuse");
    bad[3] = 0x01;
    bad[4] = 0x81;
    ByteReader unknownFlag(bad, sizeof bad);
    CHECK(!ReadHeader(unknownFlag, back), "unknown flags: refuse");
}

static void Exercise4() {
    ReceivedHistory h;
    CHECK(!h.Any(), "nothing yet");
    CHECK(h.OnReceived(10), "the first packet is new");
    CHECK(h.Any() && h.Ack() == 10 && h.AckBits() == 0, "only 10 so far");
    CHECK(h.OnReceived(11) && h.OnReceived(13), "newer packets are new");
    CHECK(h.Ack() == 13 && h.AckBits() == 0b110, "the example in Acks.cpp: 12 is missing");
    CHECK(!h.OnReceived(13) && !h.OnReceived(11), "duplicates are refused");
    CHECK(h.OnReceived(12), "12 is late, but new");
    CHECK(h.Ack() == 13 && h.AckBits() == 0b111, "newest is still 13, and 12 is filled in");

    ReceivedHistory edge;
    edge.OnReceived(100);
    edge.OnReceived(132);
    CHECK(edge.AckBits() == 0x80000000u, "32 behind still fits in the last bit");
    CHECK(!edge.OnReceived(100), "and is known to be a duplicate");
    CHECK(!edge.OnReceived(99), "33 behind is too old");
    CHECK(edge.OnReceived(133) && edge.AckBits() == 1, "100 falls off, 132 moves in");
    CHECK(edge.OnReceived(633) && edge.Ack() == 633 && edge.AckBits() == 0, "after a long gap: start clean");

    ReceivedHistory wrap;
    wrap.OnReceived(65534);
    wrap.OnReceived(1);
    CHECK(wrap.Ack() == 1 && wrap.AckBits() == 0b100, "1 is 3 after 65534");
    CHECK(wrap.OnReceived(65535) && wrap.AckBits() == 0b110, "a late one from before the wrap");
}

static bool Near(double a, double b) { return std::fabs(a - b) < 1e-9; }

static void Exercise5() {
    SentHistory s;
    CHECK(s.OnAck(5, 0xFFFFFFFF, 1).empty() && s.Lost() == 0 && s.Rtt() == 0, "acks for packets never sent do nothing");
    for (uint16_t i = 0; i < 4; i++) s.OnSent(i, i * 0.05);

    auto got = s.OnAck(2, 0b10, 0.2);  // 2 and 0 arrived, 1 hasn't
    std::sort(got.begin(), got.end());
    CHECK((got == std::vector<uint16_t>{0, 2}), "2 from the ack, 0 from the bits");
    CHECK(Near(s.Rtt(), 0.1), "the first sample is from packet 2 only: 0.2 - 0.1");
    CHECK(s.OnAck(2, 0b10, 5).empty() && Near(s.Rtt(), 0.1), "the same ack again brings nothing new");

    got = s.OnAck(3, 0b101, 0.35);
    CHECK((got == std::vector<uint16_t>{3}), "3 is new, 2 and 0 were already reported");
    CHECK(Near(s.Rtt(), 0.11), "the sample is 0.2, so move 10% from 0.1 towards it");
    CHECK((s.OnAck(2, 0b11, 9) == std::vector<uint16_t>{1}), "an old ack can still bring news");
    CHECK(Near(s.Rtt(), 0.11), "no samples from the bits");
    CHECK(s.Lost() == 0, "nothing is lost");

    SentHistory l;
    for (uint16_t i = 0; i <= 40; i++) l.OnSent(i, 0);
    l.OnAck(32, 0, 0.1);
    CHECK(l.Lost() == 0, "0 is 32 behind, so it could still be acked");
    l.OnAck(33, 0, 0.1);
    CHECK(l.Lost() == 1, "0 is now 33 behind: lost");
    l.OnAck(33, 0, 0.1);
    CHECK(l.Lost() == 1, "count each loss once");
    CHECK(l.OnAck(0, 0, 0.1).empty() && l.Lost() == 1, "lost stays lost");

    SentHistory wrap;
    wrap.OnSent(65535, 0);
    wrap.OnSent(0, 0);
    got = wrap.OnAck(0, 0b1, 0.1);
    CHECK(got.size() == 2 && wrap.Lost() == 0, "0 and 65535 both arrived");

    SentHistory reuse;
    reuse.OnSent(1, 0);
    reuse.OnSent(257, 1);  // the same slot
    CHECK(reuse.OnAck(1, 0, 2).empty(), "slot 1 now holds 257, so an ack for 1 does nothing");
}

int main(int argc, char** argv) {
    struct { const char* name; void (*run)(); } exercises[] = {
        {"bytes on the wire", Exercise1},     {"UDP socket", Exercise2},
        {"sequences and header", Exercise3},  {"remember what arrived", Exercise4},
        {"work out what was lost", Exercise5},
    };
    const int count = 5;
    const int only = argc > 1 ? std::atoi(argv[1]) : 0;
    if (argc > 1 && (only < 1 || only > count)) return std::puts("net_tests [1-5]"), 1;

    for (int i = 1; i <= count; i++) {
        if (only && i != only) continue;
        const int before = failures;
        std::printf("Exercise %d: %s\n", i, exercises[i - 1].name);
        exercises[i - 1].run();
        if (failures == before) std::puts("  passed");
    }
    return failures ? 1 : 0;
}
