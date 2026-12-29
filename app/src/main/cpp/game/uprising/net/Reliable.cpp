#include "net/Reliable.hpp"

#include <utility>

namespace Net {

bool ReliableSender::Queue(Message message) {
    if (message.size() > kMaxMessage || waiting_.size() >= kMaxWaiting) return false;
    waiting_.push_back({nextId_++, std::move(message)});
    return true;
}

void ReliableSender::Write(ByteWriter& writer, uint16_t packet) {
    size_t count = 0, bytes = 0;
    while (count < waiting_.size()) {
        bytes += 3 + waiting_[count].bytes.size();
        if (bytes > kMaxReliableBytes) break;
        count++;
    }

    writer.U8(static_cast<uint8_t>(count));
    for (size_t i = 0; i < count; i++) {
        writer.U16(waiting_[i].id);
        writer.U8(static_cast<uint8_t>(waiting_[i].bytes.size()));
        for (uint8_t b : waiting_[i].bytes) writer.U8(b);
    }

    Carried& c = carried_[packet % carried_.size()];
    c.any = count > 0;
    c.packet = packet;
    if (c.any) c.lastId = waiting_[count - 1].id;
}

void ReliableSender::OnPacketArrived(uint16_t packet) {
    const Carried& c = carried_[packet % carried_.size()];
    if (!c.any || c.packet != packet) return;
    while (!waiting_.empty() && SequenceDistance(waiting_.front().id, c.lastId) <= 0) waiting_.pop_front();
}

bool ReliableReceiver::Read(ByteReader& reader, std::vector<Message>& out) {
    uint16_t next = nextId_;
    std::vector<Message> fresh;

    const int count = reader.U8();
    for (int i = 0; i < count; i++) {
        const uint16_t id = reader.U16();
        const size_t length = reader.U8();
        if (!reader.Ok() || length > kMaxMessage || length > reader.Remaining()) return false;

        Message message(length);
        for (uint8_t& b : message) b = reader.U8();

        const int d = SequenceDistance(id, next);
        if (d > 0) return false;  // a gap. Can't happen: the oldest unacked one is always included
        if (d == 0) {
            fresh.push_back(std::move(message));
            next++;
        }
    }
    if (!reader.Ok()) return false;

    nextId_ = next;
    for (Message& m : fresh) out.push_back(std::move(m));
    return true;
}

}  // namespace Net
