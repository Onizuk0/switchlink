#include "bridge/protocol.hpp"

#include <algorithm>
#include <cstring>
#include <mbedtls/gcm.h>
#include <mbedtls/hkdf.h>
#include <mbedtls/platform_util.h>
#ifdef __SWITCH__
#include <switch.h>
#else
#include <random>
#endif

namespace switchlink::bridge {
namespace {
uint16_t load16(const uint8_t* p) { return (p[0] << 8) | p[1]; }
void store16(uint8_t* p, uint16_t x) { p[0] = x >> 8; p[1] = x; }
constexpr std::array<uint8_t,4> cookie{0x21,0x12,0xa4,0x42};
}

void random_bytes(Buffer out) {
#ifdef __SWITCH__
    randomGet(out.data(), out.size());
#else
    std::random_device rd;
    for (auto& b : out) b = static_cast<uint8_t>(rd());
#endif
}

bool Endpoint::usable() const {
    // Signaling may only select Internet endpoints. LAN pairing uses a separate path.
    const auto a = ip[0], b = ip[1], c = ip[2];
    return port >= 1024 && a && a != 10 && a != 127 && a < 224 &&
           !(a == 100 && b >= 64 && b <= 127) && !(a == 169 && b == 254) &&
           !(a == 172 && b >= 16 && b <= 31) && !(a == 192 && b == 168) &&
           !(a == 192 && ((b == 0 && (c == 0 || c == 2)) || (b == 88 && c == 99))) &&
           !(a == 198 && (b == 18 || b == 19 || (b == 51 && c == 100))) &&
           !(a == 203 && b == 0 && c == 113) && ip[3] != 255;
}

void store64(uint8_t* out, uint64_t x) {
    for (int i = 7; i >= 0; --i, x >>= 8) out[i] = static_cast<uint8_t>(x);
}

std::string hex(Bytes bytes) {
    constexpr char alphabet[] = "0123456789abcdef";
    std::string out;
    out.reserve(2 * bytes.size());
    for (auto b : bytes) {
        out += alphabet[b >> 4];
        out += alphabet[b & 15];
    }
    return out;
}

bool unhex(std::string_view text, Buffer out) {
    if (text.size() != out.size()*2) return false;
    auto digit = [](char c) {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    for (size_t i = 0; i < out.size(); ++i) {
        int a = digit(text[i*2]), b = digit(text[i*2+1]);
        if (a < 0 || b < 0) return false;
        out[i] = (a << 4) | b;
    }
    return true;
}

bool derive(Bytes secret, std::string_view label, Key& out) {
    return mbedtls_hkdf(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), nullptr, 0,
        secret.data(), secret.size(), reinterpret_cast<const uint8_t*>(label.data()),
        label.size(), out.data(), out.size()) == 0;
}

bool pairing_key(std::string_view code, uint64_t host, Key& out) {
    std::array<uint8_t,16> token{};
    const bool ok = host && unhex(code, token) &&
        derive(token, "SLB1/host/" + std::to_string(host), out);
    mbedtls_platform_zeroize(token.data(), token.size());
    return ok;
}

bool Signal::init(const Key& key) {
    Key id{};
    if (!derive(key, "SLB1/topic", id) || !derive(key, "SLB1/request", request) ||
        !derive(key, "SLB1/reply", reply)) return false;
    topic = "slb1-" + hex(Bytes(id).first(16));
    return true;
}

Signal::~Signal() {
    mbedtls_platform_zeroize(request.data(), request.size());
    mbedtls_platform_zeroize(reply.data(), reply.size());
}

std::string seal(const Key& key, const Nonce& nonce, Bytes plaintext, Bytes aad) {
    std::array<uint8_t,64> msg{};
    if (plaintext.size() > msg.size()-28) return {};
    std::copy(nonce.begin(), nonce.end(), msg.begin());
    mbedtls_gcm_context gcm;
    mbedtls_gcm_init(&gcm);
    const bool ok = mbedtls_gcm_setkey(&gcm, MBEDTLS_CIPHER_ID_AES, key.data(), 256) == 0 &&
        mbedtls_gcm_crypt_and_tag(&gcm, MBEDTLS_GCM_ENCRYPT, plaintext.size(), nonce.data(), nonce.size(),
          aad.data(), aad.size(), plaintext.data(), msg.data()+12, 16, msg.data()+12+plaintext.size()) == 0;
    mbedtls_gcm_free(&gcm);
    return ok ? hex(Bytes(msg).first(28 + plaintext.size())) : std::string{};
}

bool open(const Key& key, std::string_view line, Buffer plaintext, Bytes aad) {
    std::array<uint8_t,64> msg{};
    if (plaintext.size() > msg.size()-28 || !unhex(line, Buffer(msg).first(28+plaintext.size()))) return false;
    mbedtls_gcm_context gcm;
    mbedtls_gcm_init(&gcm);
    bool ok = mbedtls_gcm_setkey(&gcm, MBEDTLS_CIPHER_ID_AES, key.data(), 256) == 0 &&
        mbedtls_gcm_auth_decrypt(&gcm, plaintext.size(), msg.data(), 12, aad.data(), aad.size(),
            msg.data()+12+plaintext.size(), 16, msg.data()+12, plaintext.data()) == 0;
    mbedtls_gcm_free(&gcm);
    return ok;
}

bool parse_stun(Bytes msg, const Nonce& tx, Endpoint& endpoint) {
    if (msg.size() < 20 || load16(msg.data()) != 0x101 || load16(msg.data()+2) != msg.size()-20 ||
        !std::equal(cookie.begin(), cookie.end(), msg.begin()+4) ||
        !std::equal(tx.begin(), tx.end(), msg.begin()+8)) return false;
    msg = msg.subspan(20);
    Endpoint found{};
    while (!msg.empty()) {
        if (msg.size() < 4) return false;
        const auto type = load16(msg.data()), len = load16(msg.data()+2);
        size_t padded = (len + 3u) & ~3u;
        if (msg.size() < padded+4) return false;
        if ((type == 0x20 || type == 1) && len == 8 && msg[5] == 1) {
            Endpoint candidate;
            const bool encoded = type == 0x20;
            candidate.port = load16(msg.data()+6) ^ (encoded ? 0x2112 : 0);
            for (int i = 0; i < 4; ++i) candidate.ip[i] = msg[8+i] ^ (encoded ? cookie[i] : 0);
            if (candidate.usable() && (encoded || !found.port)) found = candidate;
        }
        msg = msg.subspan(padded+4);
    }
    if (!found.usable()) return false;
    endpoint = found;
    return true;
}

size_t fragment(Buffer out, uint8_t channel, uint16_t port, uint32_t seq, Bytes packet, unsigned part) {
    if (part > 1 || packet.size() > kDatagram || packet.size() <= part*kChunk) return 0;
    size_t size = std::min(kChunk, packet.size() - part*kChunk);
    if (out.size() < kHeader + size) return 0;
    out[0] = channel;
    out[1] = part;
    store16(out.data()+2, port);
    store16(out.data()+4, seq >> 16);
    store16(out.data()+6, seq);
    store16(out.data()+8, packet.size());
    std::memcpy(out.data()+kHeader, packet.data()+part*kChunk, size);
    return kHeader+size;
}

size_t Reassembly::accept(Bytes record, uint8_t channel, uint16_t port, uint64_t now, Buffer result) {
    if (record.size() <= kHeader || record[0] != channel || record[1] > 1 ||
        load16(record.data()+2) != port) return 0;
    const size_t offset = record[1]*kChunk;
    const size_t total = load16(record.data()+8);
    if (total > result.size() || total > kDatagram || offset >= total ||
        record.size()-kHeader != std::min(kChunk, total-offset)) return 0;
    if (total <= kChunk) {
        std::memcpy(result.data(), record.data()+kHeader, total);
        return total;
    }
    const uint32_t seq = (uint32_t(load16(record.data()+4)) << 16) | load16(record.data()+6);
    auto& slot = slots_[seq % slots_.size()];
    if (!slot.mask || slot.seq != seq || slot.channel != channel || slot.port != port || now-slot.at >= 100) {
        slot.seq = seq;
        slot.channel = channel;
        slot.port = port;
        slot.size = total;
        slot.at = now;
        slot.mask = 0;
    }
    if (slot.size != total || (slot.mask & (1u << record[1]))) return 0;
    std::memcpy(slot.data.data()+offset, record.data()+kHeader, record.size()-kHeader);
    slot.mask |= 1u << record[1];
    if (slot.mask != 3) return 0;
    std::memcpy(result.data(), slot.data.data(), total);
    slot.mask = 0;
    return total;
}
} // namespace switchlink::bridge
