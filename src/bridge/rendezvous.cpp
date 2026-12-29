#include "bridge/rendezvous.hpp"
#include <algorithm>
#include <arpa/inet.h>
#include <cerrno>
#include <cstring>
#include <ctime>
#include <curl/curl.h>
#include <memory>
#include <netdb.h>
#include <poll.h>
#include <sys/socket.h>
#include <thread>

namespace switchlink::bridge {
namespace {
using namespace std::chrono;
using Clock = steady_clock;
using detail::HttpResult;
using std::to_string;

Endpoint mapped_address(int fd, const std::atomic<bool>& cancel, const Trace& trace) {
    struct Server { const char* name; uint16_t port; };
    constexpr Server servers[] = {{"stun.cloudflare.com", 3478}, {"stun.l.google.com", 19302}};
    for (const auto& [name, port] : servers) {
        if (cancel.load()) break;
        const auto stage = std::string("STUN ") + name;
        addrinfo hints{}, *list = nullptr;
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_DGRAM;
        const int dns = getaddrinfo(name, nullptr, &hints, &list);
        if (dns != 0 || !list) {
            trace(stage + " DNS error=" + to_string(dns));
            continue;
        }
        sockaddr_in server = *reinterpret_cast<sockaddr_in*>(list->ai_addr);
        freeaddrinfo(list);
        server.sin_port = htons(port);
        Nonce tx{};
        random_bytes(tx);
        uint8_t request[20] = {0,1,0,0,0x21,0x12,0xa4,0x42};
        std::memcpy(request+8, tx.data(), tx.size());
        for (int attempt = 1; attempt <= 2 && !cancel.load(); ++attempt) {
            trace(stage + " attempt=" + to_string(attempt));
            if (sendto(fd, request, sizeof(request), 0,
                    reinterpret_cast<sockaddr*>(&server), sizeof(server)) != sizeof(request)) {
                trace.socket_error("STUN sendto", errno);
                continue;
            }
            const auto until = Clock::now() + milliseconds(450);
            int rejected = 0;
            while (Clock::now() < until && !cancel.load()) {
                pollfd p{fd, POLLIN, 0};
                int rc = poll(&p, 1, 40);
                if (rc < 0 && errno != EINTR) {
                    trace.socket_error("STUN poll", errno);
                    break;
                }
                if (rc <= 0) continue;
                uint8_t msg[1024];
                sockaddr_in from{};
                socklen_t len = sizeof(from);
                const int n = recvfrom(fd, msg, sizeof(msg), 0, reinterpret_cast<sockaddr*>(&from), &len);
                if (n < 0) {
                    if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) continue;
                    trace.socket_error("STUN recvfrom", errno);
                    break;
                }
                Endpoint result;
                if (n > 0 && from.sin_addr.s_addr == server.sin_addr.s_addr && from.sin_port == server.sin_port &&
                    parse_stun({msg, size_t(n)}, tx, result)) {
                    trace(stage + " mapped IPv4 OK port=" + to_string(result.port));
                    return result;
                }
                ++rejected;
            }
            if (!cancel.load() && Clock::now() >= until)
                trace(stage + " timeout rejected=" + to_string(rejected));
        }
    }
    return {}; // A publicly reachable Bridge can still accept a client with no candidate.
}

HttpResult request(CURL* curl, const std::string& path, const std::string& body, std::string& result,
                   long timeout_ms, const std::atomic<bool>& cancel, const Trace& trace) {
    if (cancel.load()) return HttpResult::Fatal;
    curl_easy_reset(curl);
    const auto url = "https://ntfy.sh/" + path;
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT_MS, std::min(2500L,timeout_ms));
    curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, timeout_ms);
    curl_easy_setopt(curl, CURLOPT_FAILONERROR, 1L);
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &cancel);
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION,
        +[](void* state, curl_off_t, curl_off_t, curl_off_t, curl_off_t) -> int {
            return static_cast<const std::atomic<bool>*>(state)->load();
        });
    result.clear();
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &result);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION,
        +[](char* s, size_t a, size_t b, void* p) -> size_t {
            auto& text = *static_cast<std::string*>(p);
            if (!a || b > (4096-text.size())/a) return 0;
            text.append(s, a*b);
            return a*b;
        });
    curl_slist* headers = nullptr;
    if (!body.empty()) {
        for (auto line : {"X-Cache: no", "X-Firebase: no", "Content-Type: text/plain"}) {
            auto* next = curl_slist_append(headers, line);
            if (!next) {
                curl_slist_free_all(headers);
                trace("ntfy header allocation failed");
                return HttpResult::Fatal;
            }
            headers = next;
        }
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.c_str());
    }
    const auto rc = curl_easy_perform(curl);
    long status = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    curl_slist_free_all(headers);
    trace(std::string(body.empty() ? "ntfy GET" : "ntfy POST") + " HTTP=" + to_string(status) +
          " curl=" + to_string(rc) + " (" + curl_easy_strerror(rc) + ") bytes=" + to_string(result.size()));
    if (rc == CURLE_OK && status == 200) return HttpResult::Ok;
    if (status == 408 || status >= 500 || rc == CURLE_OPERATION_TIMEDOUT || rc == CURLE_RECV_ERROR ||
        rc == CURLE_SEND_ERROR || rc == CURLE_GOT_NOTHING || rc == CURLE_COULDNT_RESOLVE_HOST ||
        rc == CURLE_COULDNT_CONNECT || rc == CURLE_PARTIAL_FILE || rc == CURLE_HTTP2 ||
        rc == CURLE_HTTP2_STREAM || rc == CURLE_SSL_CONNECT_ERROR) return HttpResult::Retry;
    return HttpResult::Fatal;
}
} // namespace

bool detail::exchange_signal(const Exchange& exchange, const Pause& pause, const std::atomic<bool>& cancel,
                             const Key& reply_key, const Nonce& request_nonce, Endpoint& remote, const Trace& trace) {
    // Bridge waits 13 s for ClientHello. Allow time for its 3.2 s address search and HTTPS POST.
    const auto deadline = Clock::now() + seconds(10);
    std::string result;
    auto remaining = [&] { return duration_cast<milliseconds>(deadline - Clock::now()); };
    auto perform = [&](bool post) {
        auto left = remaining().count();
        if (cancel.load() || left <= 0) return HttpResult::Fatal;
        return exchange(post, std::min<long>(post ? 3000 : 2000, left), result);
    };
    auto status = perform(true);
    if (status == HttpResult::Retry) {
        // An ambiguous send may have arrived. Bridge deduplicates by nonce.
        trace("ntfy retry POST with same request");
        pause(std::min(milliseconds(250), remaining()));
        status = perform(true);
    }
    if (status == HttpResult::Fatal) return false;
    if (status == HttpResult::Retry) trace("ntfy delivery uncertain, checking reply");
    for (int delay : {200,350,500,650,800,900,1000,1100,1200,1300}) {
        if (cancel.load() || Clock::now() >= deadline) break;
        pause(std::min(milliseconds(delay), remaining()));
        if (cancel.load() || remaining().count() <= 0) break;
        status = perform(false);
        if (status == HttpResult::Fatal) return false;
        if (status == HttpResult::Retry) continue;
        std::string_view lines(result);
        int rejected = 0;
        while (!lines.empty()) {
            auto pos = lines.find('\n');
            auto line = lines.substr(0,pos);
            if (line.ends_with('\r')) line.remove_suffix(1);
            if (!line.empty()) {
                std::array<uint8_t,6> addr{};
                if (open(reply_key, line, addr, request_nonce)) {
                    Endpoint ep;
                    std::copy_n(addr.begin(), 4, ep.ip.begin());
                    ep.port = (uint16_t(addr[4]) << 8) | addr[5];
                    if (ep.usable()) {
                        trace("ntfy decrypt OK, public endpoint port=" + to_string(ep.port));
                        remote = ep;
                        return true;
                    }
                    trace("ntfy decrypt OK, endpoint rejected");
                } else ++rejected;
            }
            if (pos == lines.npos) break;
            lines.remove_prefix(pos+1);
        }
        if (rejected) trace("ntfy malformed or unauthenticated replies=" + to_string(rejected));
    }
    trace(cancel.load() ? "ntfy cancelled" : "ntfy reply timeout");
    return false;
}

bool rendezvous(int fd, const Key& key, const std::atomic<bool>& cancel, Endpoint& remote, const Trace& trace) {
    Signal signal;
    if (!signal.init(key)) { trace("ntfy key setup failed"); return false; }
    const auto mapped = mapped_address(fd, cancel, trace);
    if (cancel.load()) return false;
    if (!mapped.port) trace("STUN unavailable, requesting reachable Bridge without client mapping");
    std::array<uint8_t,14> plain{};
    store64(plain.data(), std::time(nullptr));
    std::copy(mapped.ip.begin(), mapped.ip.end(), plain.begin()+8);
    plain[12] = mapped.port >> 8;
    plain[13] = mapped.port;
    Nonce nonce{};
    random_bytes(nonce);
    const auto encrypted = seal(signal.request, nonce, plain, {});
    if (encrypted.empty()) { trace("ntfy encryption failed"); return false; }
    const auto reply = "slb1-" + hex(nonce) + "/raw?poll=1";
    std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> curl(curl_easy_init(), curl_easy_cleanup);
    if (!curl) { trace("curl init failed"); return false; }
    auto exchange = [&](bool post, long timeout, std::string& result) {
        return request(curl.get(), post ? signal.topic : reply, post ? encrypted : std::string{},
                       result, timeout, cancel, trace);
    };
    auto pause = [&](milliseconds delay) {
        const auto until = Clock::now() + delay;
        while (Clock::now() < until && !cancel.load())
            std::this_thread::sleep_until(std::min(until, Clock::now() + milliseconds(50)));
    };
    if (!detail::exchange_signal(exchange, pause, cancel, signal.reply, nonce, remote, trace) ||
        cancel.load()) return false;
    trace(!mapped.port ? "same_public_ip=unknown" :
          mapped.ip == remote.ip ? "same_public_ip=yes" : "same_public_ip=no");

    // Clear stale STUN replies and count queued probes before the connected socket is used for DTLS.
    // Only the authenticated reply selects the peer, never a datagram's source address.
    sockaddr_in peer{};
    peer.sin_family = AF_INET;
    std::memcpy(&peer.sin_addr, remote.ip.data(), 4);
    peer.sin_port = htons(remote.port);
    int probes = 0, other = 0;
    for (int i=0; i<64 && !cancel.load(); ++i) {
        uint8_t data[1024];
        sockaddr_in from{};
        socklen_t len = sizeof(from);
        int n = recvfrom(fd, data, sizeof(data), 0, reinterpret_cast<sockaddr*>(&from), &len);
        if (n < 0) {
            if (errno != EAGAIN && errno != EWOULDBLOCK) trace.socket_error("UDP drain", errno);
            break;
        }
        if (!n && from.sin_addr.s_addr == peer.sin_addr.s_addr && from.sin_port == peer.sin_port) ++probes;
        else ++other;
    }
    trace("UDP queued peer probes=" + to_string(probes) + " other=" + to_string(other));
    if (cancel.load()) return false;
    // Start the outbound NAT mapping on the same socket. ClientHello and its retransmissions follow.
    if (sendto(fd, "", 0, 0, reinterpret_cast<sockaddr*>(&peer), sizeof(peer)) < 0)
        trace.socket_error("UDP probe sendto", errno);
    else trace("UDP probe sent");
    return true;
}
} // namespace switchlink::bridge
