#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace switchlink::bridge {

using Bytes = std::span<const uint8_t>;
using Buffer = std::span<uint8_t>;
using Nonce = std::array<uint8_t, 12>;
using Key = std::array<uint8_t, 32>;

constexpr uint16_t kPairPort = 27048;
constexpr uint16_t kPlayPort = 27049;
constexpr uint16_t kSteamPort = 27036;
constexpr size_t kDatagram = 2048;
constexpr size_t kChunk = 1120;
constexpr size_t kHeader = 10;
constexpr uint8_t kDiscovery = 1, kSession = 2;
constexpr uint8_t kPair = 3, kOpen = 4, kReady = 5;

struct Endpoint {
    std::array<uint8_t, 4> ip{};
    uint16_t port{};
    bool usable() const;
    bool operator==(const Endpoint&) const = default;
};

void random_bytes(Buffer out);
void store64(uint8_t* out, uint64_t value);
std::string hex(Bytes bytes);
bool unhex(std::string_view text, Buffer out);
bool derive(Bytes secret, std::string_view label, Key& out);
bool pairing_key(std::string_view code, uint64_t host, Key& out);

// The signaling service sees only opaque topics and encrypted messages.
struct Signal {
    Key request{}, reply{};
    std::string topic;
    bool init(const Key& key);
    ~Signal();
};
std::string seal(const Key& key, const Nonce& nonce, Bytes plaintext, Bytes aad);
bool open(const Key& key, std::string_view line, Buffer plaintext, Bytes aad);
bool parse_stun(Bytes reply, const Nonce& transaction, Endpoint& endpoint);

// One or two independent DTLS records per IHS datagram. No ordered queue.
size_t fragment(Buffer out, uint8_t channel, uint16_t port, uint32_t seq, Bytes packet, unsigned part);
class Reassembly {
public:
    size_t accept(Bytes record, uint8_t channel, uint16_t port, uint64_t now_ms, Buffer result);
private:
    struct Partial {
        std::array<uint8_t, kDatagram> data{};
        uint64_t at{};
        uint32_t seq{};
        uint16_t size{}, port{};
        uint8_t channel{};
        uint8_t mask{};
    };
    std::array<Partial, 32> slots_{};
};
} // namespace switchlink::bridge
