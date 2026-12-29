#pragma once
// Messages that must arrive, once and in order: "I started hacking", "you picked this upgrade".
//
// Every packet carries ALL messages that haven't been acked yet, oldest first, until one of those
// packets is acked. No timers. It costs a few repeated bytes, and a lost message is only one
// packet (50 ms) late.
//
// On the wire: count (U8), then for each message: id (U16), length (U8), bytes.

#include "net/Packet.hpp"

#include <array>
#include <deque>
#include <vector>

namespace Net {

using Message = std::vector<uint8_t>;

constexpr size_t kMaxMessage = 200;         // bytes in one message
constexpr size_t kMaxReliableBytes = 300;   // messages in one packet. The rest wait their turn
constexpr size_t kMaxWaiting = 256;         // unacked messages

class ReliableSender {
public:
    // False if the message is too long, or too many are waiting (the other side is likely gone).
    bool Queue(Message message);

    // Puts the waiting messages into packet number `packet`.
    void Write(ByteWriter& writer, uint16_t packet);

    // Call for every packet SentHistory::OnAck reports.
    void OnPacketArrived(uint16_t packet);

    size_t Waiting() const { return waiting_.size(); }

private:
    struct Queued {
        uint16_t id;
        Message bytes;
    };
    // Packets carry messages oldest first, so "everything up to lastId" describes one fully.
    struct Carried {
        bool any = false;
        uint16_t packet = 0;
        uint16_t lastId = 0;
    };

    std::deque<Queued> waiting_;
    uint16_t nextId_ = 0;
    std::array<Carried, 256> carried_{};
};

class ReliableReceiver {
public:
    // Adds the new messages to `out`. False if the data is broken; `out` is then untouched.
    bool Read(ByteReader& reader, std::vector<Message>& out);

private:
    uint16_t nextId_ = 0;  // the message we're waiting for. Anything older is a repeat
};

}  // namespace Net
