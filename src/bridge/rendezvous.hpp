#pragma once
#include "bridge/protocol.hpp"
#include "bridge/trace.hpp"
#include <atomic>
#include <chrono>

namespace switchlink::bridge {
// Both STUN and the DTLS handshake must use this exact same bound UDP socket.
bool rendezvous(int fd, const Key& key, const std::atomic<bool>& cancel, Endpoint& remote,
                const Trace& trace);

namespace detail {
enum class HttpResult { Ok, Retry, Fatal };
using Exchange = std::function<HttpResult(bool post, long timeout_ms, std::string& response)>;
using Pause = std::function<void(std::chrono::milliseconds)>;

// Retries always reuse the same encrypted request and reply topic.
bool exchange_signal(const Exchange& exchange, const Pause& pause, const std::atomic<bool>& cancel,
                     const Key& reply_key, const Nonce& request_nonce, Endpoint& remote, const Trace& trace);
} // namespace detail
} // namespace switchlink::bridge
