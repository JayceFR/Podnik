#include "net/Connection.hpp"

#include <random>
#include <utility>

namespace Net {

namespace {

// Joining and leaving happen outside a connection, so these packets have their own id and no acks.
// Layout: id (U32), kind (U8), then
//   Ask     salt (U32), token (U32, 0 if new)
//   Accept  salt (U32), token (U32), slot (U8)
//   Refuse  salt (U32)
//   Leave   token (U32)
constexpr uint32_t kJoinId = 0x504F4A01;  // "POJ", version 1
enum Kind : uint8_t { Ask = 1, Accept = 2, Refuse = 3, Leave = 4 };

constexpr double kAskEvery = 0.25;
constexpr double kGiveUpNew = 10;  // seconds. When rejoining it's kRejoinSeconds

struct JoinPacket {
    uint8_t kind = 0;
    uint32_t salt = 0;
    uint32_t token = 0;
    uint8_t slot = 0;
};

std::vector<uint8_t> Pack(const JoinPacket& p) {
    std::vector<uint8_t> bytes(16);
    ByteWriter w(bytes.data(), bytes.size());
    w.U32(kJoinId);
    w.U8(p.kind);
    if (p.kind != Leave) w.U32(p.salt);
    if (p.kind != Refuse) w.U32(p.token);
    if (p.kind == Accept) w.U8(p.slot);
    bytes.resize(w.Size());
    return bytes;
}

// Call after the id has been read.
bool Unpack(ByteReader& r, JoinPacket& p) {
    p.kind = r.U8();
    if (p.kind < Ask || p.kind > Leave) return false;
    if (p.kind != Leave) p.salt = r.U32();
    if (p.kind != Refuse) p.token = r.U32();
    if (p.kind == Accept) p.slot = r.U8();
    return r.Ok() && r.Remaining() == 0;
}

bool IsJoinPacket(ByteReader r) { return r.U32() == kJoinId && r.Ok(); }  // reads from a copy

// Nobody acks a goodbye, so say it a few times. If all are lost, the other side times out.
void SendLeave(UdpSocket& socket, const Address& to, uint32_t token) {
    JoinPacket p;
    p.kind = Leave;
    p.token = token;
    const auto bytes = Pack(p);
    for (int i = 0; i < 3; i++) socket.SendTo(to, bytes.data(), bytes.size());
}

}  // namespace

// ---- Link ----

std::vector<uint8_t> Link::Write(const std::vector<uint8_t>& payload, double now) {
    if (payload.size() > kMaxPayload) return {};
    std::vector<uint8_t> bytes(kMaxPacket);
    ByteWriter w(bytes.data(), bytes.size());

    PacketHeader header;
    header.sequence = next_++;
    header.hasAck = received_.Any();
    header.ack = received_.Ack();
    header.ackBits = received_.AckBits();
    WriteHeader(w, header);
    reliable_.Write(w, header.sequence);
    for (uint8_t b : payload) w.U8(b);

    sent_.OnSent(header.sequence, now);
    bytes.resize(w.Size());
    return bytes;
}

bool Link::Read(const uint8_t* data, size_t size, double now, std::vector<Message>& messages,
                std::vector<uint8_t>& payload) {
    ByteReader r(data, size);
    PacketHeader header;
    if (!ReadHeader(r, header) || !received_.OnReceived(header.sequence)) return false;
    if (header.hasAck)
        for (uint16_t packet : sent_.OnAck(header.ack, header.ackBits, now)) reliable_.OnPacketArrived(packet);
    if (!messages_.Read(r, messages)) return false;
    payload.assign(data + (size - r.Remaining()), data + size);
    return true;
}

// ---- Host ----

bool Host::Open(uint16_t port) {
    Close();
    return socket_.Open(port);
}

void Host::Close() {
    if (!socket_.IsOpen()) return;
    for (int slot = 1; slot < kMaxPlayers; slot++) {
        if (players_.Connected(slot)) SendLeave(socket_, players_.AddressOf(slot), players_.TokenOf(slot));
        players_.Leave(players_.TokenOf(slot));
    }
    socket_.Close();
}

std::vector<HostEvent> Host::Update(double now) {
    using Type = HostEvent::Type;
    std::vector<HostEvent> events;
    if (!socket_.IsOpen()) return events;

    Address from;
    uint8_t buffer[kMaxPacket];
    while (auto size = socket_.ReceiveFrom(from, buffer, sizeof buffer)) {
        ByteReader reader(buffer, *size);
        if (IsJoinPacket(reader)) {
            OnJoinPacket(from, reader, now, events);
            continue;
        }
        PacketHeader header;
        if (!ReadHeader(reader, header)) continue;
        const int slot = players_.Heard(from, now);
        if (slot < 0) continue;

        std::vector<Message> messages;
        std::vector<uint8_t> payload;
        if (!links_[slot].Read(buffer, *size, now, messages, payload)) continue;
        for (Message& m : messages) events.push_back({Type::Message, slot, std::move(m)});
        events.push_back({Type::Packet, slot, std::move(payload)});
    }

    for (const auto& change : players_.Update(now))
        events.push_back({change.left ? Type::Left : Type::Dropped, change.slot, {}});
    network_.Update(socket_, now);
    return events;
}

void Host::OnJoinPacket(const Address& from, ByteReader& reader, double now, std::vector<HostEvent>& events) {
    reader.U32();
    JoinPacket in;
    if (!Unpack(reader, in)) return;

    if (in.kind == Leave) {
        const int slot = players_.Leave(in.token);
        if (slot > 0) events.push_back({HostEvent::Type::Left, slot, {}});
        return;
    }
    if (in.kind != Ask) return;

    const auto result = players_.Join(from, in.salt, in.token, now);
    if (result.fresh) {
        links_[result.slot] = Link{};
        events.push_back({result.rejoined ? HostEvent::Type::Rejoined : HostEvent::Type::Joined, result.slot, {}});
    }
    JoinPacket out;
    out.kind = result.accepted ? Accept : Refuse;
    out.salt = in.salt;
    out.token = result.token;
    out.slot = static_cast<uint8_t>(result.slot);
    Send(from, Pack(out), now);
}

bool Host::SendMessage(int slot, Message message) {
    return players_.Connected(slot) && links_[slot].Queue(std::move(message));
}

bool Host::SendPacket(int slot, const std::vector<uint8_t>& payload, double now) {
    if (!players_.Connected(slot)) return false;
    const auto bytes = links_[slot].Write(payload, now);
    if (bytes.empty()) return false;
    Send(players_.AddressOf(slot), bytes, now);
    return true;
}

void Host::Send(const Address& to, const std::vector<uint8_t>& bytes, double now) {
    network_.Send(to, bytes.data(), bytes.size(), now);
    network_.Update(socket_, now);
}

// ---- Client ----

bool Client::Open(const Address& host, double now) {
    Close();
    host_ = host;
    token_ = 0;
    return StartConnecting(now);
}

// A new socket gets a new port, so packets still on their way from the old connection can't be
// mistaken for part of the new one.
bool Client::StartConnecting(double now) {
    network_ = BadNetwork(bad_);
    link_ = Link{};
    salt_ = std::random_device{}();
    started_ = askAt_ = now;
    state_ = socket_.Open(0) ? State::Connecting : State::Closed;
    return state_ == State::Connecting;
}

void Client::Close() {
    if (state_ != State::Closed && token_ != 0) SendLeave(socket_, host_, token_);
    socket_.Close();
    state_ = State::Closed;
    token_ = 0;
}

std::vector<ClientEvent> Client::Update(double now) {
    using Type = ClientEvent::Type;
    std::vector<ClientEvent> events;
    const auto end = [&] {
        socket_.Close();
        state_ = State::Closed;
        token_ = 0;
        events.push_back({Type::Ended, {}});
    };
    if (state_ == State::Closed) return events;

    // Before reading: after the app was in the background, what's queued up is old news.
    if (state_ == State::Connected && now - heard_ > kSilence) {
        events.push_back({Type::Dropped, {}});
        if (!StartConnecting(now)) {
            end();
            return events;
        }
    }

    Address from;
    uint8_t buffer[kMaxPacket];
    while (auto size = socket_.ReceiveFrom(from, buffer, sizeof buffer)) {
        if (from != host_) continue;
        ByteReader reader(buffer, *size);

        if (IsJoinPacket(reader)) {
            reader.U32();
            JoinPacket in;
            if (!Unpack(reader, in)) continue;
            if (in.kind == Leave && token_ != 0 && in.token == token_) {
                end();
                return events;
            }
            if (state_ != State::Connecting || in.salt != salt_) continue;
            if (in.kind == Refuse) {
                end();
                return events;
            }
            if (in.kind == Accept && in.token != 0 && in.slot > 0 && in.slot < kMaxPlayers) {
                state_ = State::Connected;
                slot_ = in.slot;
                token_ = in.token;
                heard_ = now;
                events.push_back({Type::Connected, {}});
            }
            continue;
        }

        // Anything before the Accept is ignored, so not acked, so its messages come again.
        if (state_ != State::Connected) continue;
        std::vector<Message> messages;
        std::vector<uint8_t> payload;
        if (!link_.Read(buffer, *size, now, messages, payload)) continue;
        heard_ = now;
        for (Message& m : messages) events.push_back({Type::Message, std::move(m)});
        events.push_back({Type::Packet, std::move(payload)});
    }

    if (state_ == State::Connecting) {
        if (now - started_ > (token_ != 0 ? kRejoinSeconds : kGiveUpNew)) {
            end();
            return events;
        }
        if (now >= askAt_) {
            askAt_ = now + kAskEvery;
            JoinPacket ask;
            ask.kind = Ask;
            ask.salt = salt_;
            ask.token = token_;
            Send(Pack(ask), now);
        }
    }
    network_.Update(socket_, now);
    return events;
}

bool Client::SendMessage(Message message) {
    return state_ == State::Connected && link_.Queue(std::move(message));
}

bool Client::SendPacket(const std::vector<uint8_t>& payload, double now) {
    if (state_ != State::Connected) return false;
    const auto bytes = link_.Write(payload, now);
    if (bytes.empty()) return false;
    Send(bytes, now);
    return true;
}

void Client::Send(const std::vector<uint8_t>& bytes, double now) {
    network_.Send(host_, bytes.data(), bytes.size(), now);
    network_.Update(socket_, now);
}

}  // namespace Net
