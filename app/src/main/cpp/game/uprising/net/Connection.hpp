#pragma once
// What the game uses: a Host on one phone, a Client on each of the others.
//
// Two ways to send:
//   SendMessage  arrives once and in order, but maybe late. For things that happen once.
//   SendPacket   may get lost. For things that are soon out of date, like positions.
//
// Messages travel inside packets, so call SendPacket about 20 times a second even with nothing
// to say. That also keeps the connection alive.
//
// `now` is in seconds, from a clock that never goes backwards.

#include "net/Acks.hpp"
#include "net/BadNetwork.hpp"
#include "net/Players.hpp"
#include "net/Reliable.hpp"

#include <array>
#include <memory>
#include <random>
#include <vector>

namespace Net {

constexpr size_t kMaxPayload = kMaxPacket - kHeaderSize - 1 - kMaxReliableBytes;

// One end of a connection.
class Link {
public:
    bool Queue(Message message) { return reliable_.Queue(std::move(message)); }

    // A whole packet, ready to send. Empty if `payload` is above kMaxPayload.
    std::vector<uint8_t> Write(const std::vector<uint8_t>& payload, double now);

    // False if the packet isn't ours, is broken, or came before.
    bool Read(const uint8_t* data, size_t size, double now, std::vector<Message>& messages,
              std::vector<uint8_t>& payload);

    double Rtt() const { return sent_.Rtt(); }
    int Lost() const { return sent_.Lost(); }

private:
    uint16_t next_ = 0;
    ReceivedHistory received_;
    SentHistory sent_;
    ReliableSender reliable_;
    ReliableReceiver messages_;
};

struct HostEvent {
    enum class Type { Joined, Rejoined, Dropped, Left, Message, Packet } type;
    int slot;                    // 1-3
    std::vector<uint8_t> bytes;  // Message and Packet only
};

class Host {
public:
    ~Host() { Close(); }

    bool Open(uint16_t port);
    void Close();  // tells everyone the game is over
    uint16_t Port() const { return socket_.LocalPort(); }
    void Simulate(BadNetwork::Settings bad) { network_ = BadNetwork(bad); }

    // Call every frame.
    std::vector<HostEvent> Update(double now);

    bool Connected(int slot) const { return players_.Connected(slot); }
    bool SendMessage(int slot, Message message);
    bool SendPacket(int slot, const std::vector<uint8_t>& payload, double now);
    const Link& LinkOf(int slot) const { return links_[slot]; }

private:
    void OnJoinPacket(const Address& from, ByteReader& reader, double now, std::vector<HostEvent>& events);
    void Send(const Address& to, const std::vector<uint8_t>& bytes, double now);

    UdpSocket socket_;
    BadNetwork network_{{}};
    Players players_;
    std::array<Link, kMaxPlayers> links_{};
    uint32_t id_ = std::random_device{}();  // tells games apart when looking for one
};

struct ClientEvent {
    // Dropped: trying to get back in. Ended: it's over (host closed, game full, or no answer).
    enum class Type { Connected, Dropped, Ended, Message, Packet } type;
    std::vector<uint8_t> bytes;  // Message and Packet only
};

class Client {
public:
    enum class State { Closed, Connecting, Connected };

    ~Client() { Close(); }

    bool Open(const Address& host, double now);
    void Close();  // tells the host we left for good
    void Simulate(BadNetwork::Settings bad) { bad_ = bad, network_ = BadNetwork(bad); }

    // Call every frame.
    std::vector<ClientEvent> Update(double now);

    State GetState() const { return state_; }
    int Slot() const { return slot_; }  // which player we are, 1-3
    bool SendMessage(Message message);
    bool SendPacket(const std::vector<uint8_t>& payload, double now);
    const Link& GetLink() const { return link_; }

private:
    bool StartConnecting(double now);
    void Send(const std::vector<uint8_t>& bytes, double now);

    Address host_;
    UdpSocket socket_;
    BadNetwork::Settings bad_{};
    BadNetwork network_{{}};
    State state_ = State::Closed;
    Link link_;
    int slot_ = 0;
    uint32_t salt_ = 0;
    uint32_t token_ = 0;
    double heard_ = 0;    // when the host last said anything
    double started_ = 0;  // when we began connecting
    double askAt_ = 0;
};

}  // namespace Net
