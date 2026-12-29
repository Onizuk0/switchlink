#include "test_framework.hpp"
#include "bridge/connector.hpp"
#include "core/routes.hpp"

#include <arpa/inet.h>
#include <mbedtls/ssl.h>
#include <mbedtls/timing.h>
#include <sys/socket.h>
#include <unistd.h>
#include <thread>

using namespace switchlink;
using namespace switchlink::bridge;

namespace {
constexpr auto code = "000102030405060708090a0b0c0d0e0f";
constexpr auto sample = "88e7fffdefd80662dfb913021dae3e1fbae74c3f5329219048123cb92fe81005";
}

SL_TEST("Bridge: cached pairing remains distinct from recent LAN presence") {
    Routes routes;
    routes.link(42,true);
    SL_EXPECT(routes.get(42).recent() == Route::Unknown);
    routes.observed(42, Route::Lan);
    auto state = routes.get(42);
    SL_EXPECT(state.linked && state.recent() == Route::Lan);
    SL_EXPECT(state.recent(state.seen + std::chrono::seconds(6)) == Route::Unknown);
    SL_EXPECT(!routes.get(43).linked);
    routes.link(42,false);
    SL_EXPECT(!routes.get(42).linked && routes.get(42).recent() == Route::Lan);
}

SL_TEST("Bridge: Steam and Bridge credentials are scoped by host, device and purpose") {
    auto dir = std::filesystem::temp_directory_path()/("sl_bridge_"+std::to_string(getpid()));
    Connector c(dir);
    uint8_t steam[32]{1}, key[32]{2}, read[32]{};
    SL_EXPECT(write_host_key(dir, 42, 99, steam));
    SL_EXPECT(!c.linked(42,99));
    SL_EXPECT(write_host_key(dir/"bridge", 42, 99, key));
    SL_EXPECT(c.linked(42,99) && !c.linked(42,98) && !c.linked(41,99));
    SL_EXPECT(c.forget(42) && !c.linked(42,99));
    SL_EXPECT(read_host_key(dir,42,99,read) && !std::memcmp(steam,read,32));
    std::filesystem::remove_all(dir);
}

SL_TEST("Bridge: HKDF, encrypted signal and response match independent test vectors") {
    Key key{};
    SL_EXPECT(!pairing_key("1234",42,key) && !pairing_key(code,0,key));
    SL_EXPECT(pairing_key(code,42,key) && hex(key) == sample);
    Signal signal;
    SL_EXPECT(signal.init(key));
    SL_EXPECT_EQ(signal.topic, "slb1-435ed5ba6d5c97acd6910ec10e7b0a3c");
    Nonce nonce{0,1,2,3,4,5,6,7,8,9,10,11};
    std::array<uint8_t,14> plain{};
    SL_EXPECT(unhex("000000006553f100c00002019c40",plain));
    SL_EXPECT_EQ(seal(signal.request, nonce, plain, {}),
        "000102030405060708090a0bbc6925f5f08dafb06a101334a822ad7bed233d285ae2b8244b90d9b48dd1");
    std::string msg = "000102030405060708090a0b15a7e2eb3c07baf07eacc81bcc796564499c4d83712f";
    std::array<uint8_t,6> address{};
    SL_EXPECT(open(signal.reply, msg, address, nonce));
    SL_EXPECT_EQ(hex(address),"cb007109b26e");
    SL_EXPECT(!open(signal.request, msg, address, nonce));
    nonce[0]++;
    SL_EXPECT(!open(signal.reply, msg, address, nonce));
    nonce[0]--;
    msg[31] = '0';
    SL_EXPECT(!open(signal.reply, msg, address, nonce));
    SL_EXPECT(!open(signal.reply, "1234", address, nonce));
}

SL_TEST("Bridge: STUN transaction, cookie, padding and IPv4 XOR-MAPPED-ADDRESS") {
    Nonce tx{};
    Endpoint ep;
    uint8_t response[] = {1,1,0,20, 0x21,0x12,0xa4,0x42, 0,0,0,0,0,0,0,0,0,0,0,0,
        0x80,0x22,0,1, 'X',0,0,0, 0,32,0,8, 0,1,0xbd,0x52,0x29,0x1a,0xac,0x4a};
    SL_EXPECT(parse_stun(response,tx,ep));
    SL_EXPECT_EQ(ep.port,40000);
    SL_EXPECT_EQ(hex(ep.ip),"08080808");
    for (auto blocked : {Endpoint{{192,168,1,42},27048}, Endpoint{{10,12,1,1},27048},
                         Endpoint{{100,64,1,1},27048}, Endpoint{{172,30,0,1},27048},
                         Endpoint{{127,0,0,1},27048}, Endpoint{{224,0,0,1},27048},
                         Endpoint{{8,8,8,8},80}, Endpoint{{192,0,2,1},27049},
                         Endpoint{{198,51,100,8},27049}, Endpoint{{203,0,113,9},27049},
                         Endpoint{{192,0,0,1},27049}, Endpoint{{192,88,99,1},27049}}) SL_EXPECT(!blocked.usable());
    for (size_t n=0; n<sizeof(response); ++n) SL_EXPECT(!parse_stun({response,n},tx,ep));
    tx[1]++;
    SL_EXPECT(!parse_stun(response,tx,ep));
    tx[1]--;
    response[23] = 45;
    SL_EXPECT(!parse_stun(response,tx,ep));
}

SL_TEST("Bridge: public STUN MAPPED-ADDRESS is a fallback for XOR-MAPPED-ADDRESS") {
    Nonce tx{};
    Endpoint ep;
    uint8_t response[] = {1,1,0,12, 0x21,0x12,0xa4,0x42, 0,0,0,0,0,0,0,0,0,0,0,0,
        0,1,0,8, 0,1,0x9c,0x40,8,8,8,8, 0,32,0,8, 0,1,0xbd,0x53,0x20,0x13,0xa5,0x43};
    SL_EXPECT(parse_stun(Bytes(response).first(32), tx, ep));
    SL_EXPECT_EQ(ep.port,40000);
    response[3] = 24;
    SL_EXPECT(parse_stun(response, tx, ep));
    SL_EXPECT_EQ(ep.port,40001);
    SL_EXPECT_EQ(hex(ep.ip),"01010101");
    response[28] = 10;
    SL_EXPECT(parse_stun(response, tx, ep));
    response[3] = 12;
    SL_EXPECT(!parse_stun(Bytes(response).first(32), tx, ep));
}

SL_TEST("Bridge: polling survives transient HTTPS errors and authenticates separate reply nonces") {
    using detail::HttpResult;
    std::atomic<bool> cancel{false};
    Endpoint endpoint{};
    Key key{};
    Signal signal;
    SL_EXPECT(pairing_key(code,42,key) && signal.init(key));
    Nonce request{1,2,3}, reply{4,5,6};
    std::array<uint8_t,6> address{8,8,8,8,0x69,0xa9};
    const auto valid = seal(signal.reply, reply, address, request);
    const auto wrong_aad = seal(signal.reply, Nonce{7}, address, reply);
    const auto local = seal(signal.reply, Nonce{8}, std::array<uint8_t,6>{192,168,0,1,0x69,0xa9}, request);
    int posts = 0, gets = 0;
    std::string log;
    auto exchange = [&](bool post, long timeout, std::string& text) {
        SL_EXPECT(timeout > 0 && timeout <= 3000);
        if (post) return ++posts == 1 ? HttpResult::Retry : HttpResult::Ok;
        ++gets;
        if (gets == 1) return HttpResult::Retry;
        text = gets == 2 ? wrong_aad + "\n" + local : "\r\nmalformed\n" + valid + "\r\n";
        return HttpResult::Ok;
    };
    SL_EXPECT(detail::exchange_signal(exchange, [](auto){}, cancel, signal.reply, request, endpoint,
                                     Trace{[&](const std::string& line){ log += line; }}));
    SL_EXPECT_EQ(posts,2);
    SL_EXPECT_EQ(gets,3);
    SL_EXPECT_EQ(endpoint.port,27049);
    SL_EXPECT_EQ(hex(endpoint.ip),"08080808");
    SL_EXPECT(log.find("decrypt OK") != log.npos);
    for (const auto& secret : {std::string(code),hex(key),signal.topic,hex(request),hex(reply),valid,wrong_aad,
                               std::string("8.8.8.8")}) SL_EXPECT(log.find(secret)==log.npos);
}

SL_TEST("Bridge: ntfy cancellation, fatal errors and missing replies have bounded retries") {
    using detail::HttpResult;
    std::atomic<bool> cancel{false};
    Endpoint endpoint{};
    int calls = 0;
    auto exchange = [&](bool, long, std::string&) { ++calls; return HttpResult::Retry; };
    SL_EXPECT(!detail::exchange_signal(exchange, [&](auto){cancel = true;}, cancel, {}, {}, endpoint, {}));
    SL_EXPECT_EQ(calls,1);
    cancel = false;
    calls = 0;
    SL_EXPECT(!detail::exchange_signal(exchange, [](auto){}, cancel, {}, {}, endpoint, {}));
    SL_EXPECT_EQ(calls,12);
    calls = 0;
    SL_EXPECT(!detail::exchange_signal([&](bool, long, std::string&){++calls; return HttpResult::Fatal;},
                                      [](auto){}, cancel, {}, {}, endpoint, {}));
    SL_EXPECT_EQ(calls,1);
    SL_EXPECT(!endpoint.port);
}

SL_TEST("Bridge: LAN diagnostics require a distinct unicast peer on the current subnet") {
    constexpr uint32_t local = 0xc0a80168, mask = 0xffffff00;
    SL_EXPECT(lan_test_peer(local,mask,0xc0a80164));
    for (uint32_t peer : {local,0xc0a80100u,0xc0a801ffu,0xc0a80264u,0x7f000001u,0x08080808u})
        SL_EXPECT(!lan_test_peer(local,mask,peer));
    SL_EXPECT(!lan_test_peer(local,0,0xc0a80164));
    SL_EXPECT(via_bridge(Route::BridgeLanTest) && via_bridge(Route::Bridge) && !via_bridge(Route::Lan));
}

SL_TEST("Bridge: partial packets cannot cross the discovery to session handoff") {
    Reassembly r;
    uint8_t bytes[2048]{},a[1200]{},b[1200]{};
    auto na=fragment(a,kDiscovery,kSteamPort,21,bytes,0);
    auto nb=fragment(b,kSession,40000,21,bytes,1);
    SL_EXPECT(!r.accept({a,na},kDiscovery,kSteamPort,100,bytes));
    SL_EXPECT(!r.accept({b,nb},kSession,40000,101,bytes));
    na=fragment(a,kSession,40000,21,bytes,0);
    SL_EXPECT_EQ(r.accept({a,na},kSession,40000,102,bytes),2048u);
}

SL_TEST("Bridge: reordered DTLS fragments, MTU limits and channel separation") {
    Reassembly r;
    std::array<uint8_t,2049> input{};
    std::array<uint8_t,2048> output{};
    std::array<uint8_t,1200> a{},b{};
    for (size_t i=0;i<input.size();++i) input[i]=i%233;
    SL_EXPECT(!fragment(a, kSession, 4711, 1, input, 0));
    for (uint32_t i=1;i<=2048;++i) {
        const auto data = Bytes(input).first(i);
        size_t na = fragment(a,kSession,4711,i,data,0);
        size_t nb = fragment(b,kSession,4711,i,data,1);
        SL_EXPECT(na <= 1130 && nb <= 1130);
        if (nb) SL_EXPECT(!r.accept({b.data(),nb},kSession,4711,50,output));
        SL_EXPECT(!r.accept({a.data(),na},kDiscovery,4711,50,output));
        SL_EXPECT(!r.accept({a.data(),na},kSession,4712,50,output));
        SL_EXPECT(!r.accept({a.data(),na-1},kSession,4711,50,output));
        SL_EXPECT(r.accept({a.data(),na},kSession,4711,50,output) == i);
        SL_EXPECT(!std::memcmp(input.data(),output.data(),i));
    }
}

SL_TEST("Bridge: expired partial datagrams are dropped without delaying the next packet") {
    Reassembly r;
    uint8_t bytes[2048]{},a[1200]{},b[1200]{};
    size_t na=fragment(a,kSession,1,100,bytes,0), nb=fragment(b,kSession,1,100,bytes,1);
    SL_EXPECT(!r.accept({a,na},kSession,1,100,bytes));
    SL_EXPECT(!r.accept({b,nb},kSession,1,202,bytes));
    na=fragment(a,kSession,1,101,Bytes(bytes).first(11),0);
    SL_EXPECT_EQ(r.accept({a,na},kSession,1,203,bytes),11u);
}

namespace {
// A loopback test peer only. No Steam implementation, routing or Internet access.
uint16_t test_port;
bool local_resolver(int, const Key&, const std::atomic<bool>&, Endpoint& out) {
    out = {{127,0,0,1},test_port};
    return true;
}

struct EchoPeer {
    int fd = -1;
    mbedtls_ssl_context ssl;
    mbedtls_ssl_config cfg;
    mbedtls_timing_delay_context timer{};
    EchoPeer() {
        mbedtls_ssl_init(&ssl);
        mbedtls_ssl_config_init(&cfg);
        fd = socket(AF_INET, SOCK_DGRAM, 0);
        timeval tv{2,0};
        setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&tv,sizeof(tv));
    }
    ~EchoPeer() {
        close(fd);
        mbedtls_ssl_free(&ssl);
        mbedtls_ssl_config_free(&cfg);
    }
    bool listen(uint16_t port = 0) {
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(port);
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        socklen_t n = sizeof(addr);
        if (bind(fd,reinterpret_cast<sockaddr*>(&addr),n) ||
            getsockname(fd,reinterpret_cast<sockaddr*>(&addr),&n)) return false;
        test_port = ntohs(addr.sin_port);
        return true;
    }
    bool run(bool pair = false, bool wrong_host = false, bool delayed = false) {
        uint8_t buf[2048];
        sockaddr_in client{};
        socklen_t len=sizeof(client);
        if (recvfrom(fd,buf,sizeof(buf),MSG_PEEK,reinterpret_cast<sockaddr*>(&client),&len) < 1 ||
            connect(fd,reinterpret_cast<sockaddr*>(&client),len)) return false;
        if (mbedtls_ssl_config_defaults(&cfg,MBEDTLS_SSL_IS_SERVER,MBEDTLS_SSL_TRANSPORT_DATAGRAM,
                MBEDTLS_SSL_PRESET_DEFAULT)) return false;
        mbedtls_ssl_conf_dtls_cookies(&cfg,nullptr,nullptr,nullptr);
        mbedtls_ssl_conf_rng(&cfg,[](void*,uint8_t* b,size_t n) {
            random_bytes({b,n}); return 0;
        },nullptr);
        Key psk{};
        const std::string id=std::string(pair ? "pair-" : "play-")+"b2a9751ccd79241488ab33b35d8f44d4";
        if (!unhex(pair ? "9a203f1ff6c8fda8c7cf7484041f7d322f97325893597ed940a6203bb17d35dc" :
                   "5f6944d4b110ac8cc8a6015076e1eb9616dd14af06d1089e07a62e26d19d649e",psk) ||
            mbedtls_ssl_conf_psk(&cfg,psk.data(),psk.size(),reinterpret_cast<const uint8_t*>(id.data()),id.size()) ||
            mbedtls_ssl_setup(&ssl,&cfg)) return false;
        mbedtls_ssl_set_timer_cb(&ssl,&timer,mbedtls_timing_set_delay,mbedtls_timing_get_delay);
        mbedtls_ssl_set_bio(&ssl,&fd,
            [](void* f,const uint8_t* b,size_t n)->int { return send(*static_cast<int*>(f),b,n,0); },
            [](void* f,uint8_t* b,size_t n)->int { return recv(*static_cast<int*>(f),b,n,0); }, nullptr);
        if (delayed && send(fd,"",0,0) != 0) return false;
        if (mbedtls_ssl_handshake(&ssl)) return false;
        if (mbedtls_ssl_read(&ssl,buf,sizeof(buf)) != 25 || buf[0]!=(pair ? 3 : 4) || buf[8]!=42 || buf[16]!=99) return false;
        if (delayed) {
            uint8_t retry[25];
            if (mbedtls_ssl_read(&ssl,retry,sizeof(retry)) != 25 || std::memcmp(buf,retry,17) ||
                !std::memcmp(buf+17,retry+17,8)) return false;
        }
        buf[0]=5;
        if (wrong_host) ++buf[8];
        if (mbedtls_ssl_write(&ssl,buf,25)!=25) return false;
        if (pair || wrong_host || delayed) return true;
        for (uint8_t channel : {1,2,2}) {
            int n=mbedtls_ssl_read(&ssl,buf,sizeof(buf));
            if (n<11 || buf[0]!=channel || mbedtls_ssl_write(&ssl,buf,n)!=n) return false;
        }
        return true;
    }
};
}

SL_TEST("Bridge: live DTLS loopback keeps one socket for discovery and a different media port") {
    EchoPeer peer;
    SL_EXPECT(peer.listen());
    bool echoed = false;
    std::jthread echo([&] { echoed = peer.run(); });
    Tunnel t(local_resolver);
    Key key{};
    SL_EXPECT(pairing_key(code,42,key));
    std::atomic<bool> cancel{false};
    IHS_IPAddress ip{};
    SL_EXPECT(IHS_IPAddressFromString(&ip,"192.168.1.8"));
    SL_EXPECT(t.connect(key,42,99,ip,false,cancel));
    const auto* a = t.adapter();
    IHS_SocketAddress dest{ip,27047},source{};
    uint8_t packet[1472]{},out[2048]{};
    random_bytes(packet);
    SL_EXPECT(!a->send(a->context,true,&dest,packet,20));
    for (bool discovery : {true,false}) {
        dest.port=discovery ? 27036 : 43788;
        if (!discovery) t.set_session_port(dest.port);
        int n=discovery ? 28 : 1472;
        SL_EXPECT(a->send(a->context,discovery,&dest,packet,n));
        int got=0;
        for (int i=0;i<100 && !got;++i) got=a->receive(a->context,discovery,&source,out,sizeof(out));
        SL_EXPECT_EQ(got,n);
        SL_EXPECT_EQ(source.port,dest.port);
        SL_EXPECT(!IHS_IPAddressCompare(&source.ip,&ip));
        SL_EXPECT(!std::memcmp(out,packet,n));
    }
    echo.join();
    SL_EXPECT(echoed);
}

SL_TEST("Bridge: pairing accepts only the bound host and saves after an authenticated READY") {
    const auto dir = std::filesystem::temp_directory_path()/("sl_pair_"+std::to_string(getpid()));
    Connector connector(dir);
    for (bool wrong_host : {true,false}) {
        EchoPeer peer;
        SL_EXPECT(peer.listen(kPairPort));
        bool echoed = false;
        std::jthread echo([&] { echoed = peer.run(true,wrong_host); });
        SL_EXPECT(connector.begin(42,99,"127.0.0.1",code));
        SL_EXPECT(!connector.linked(42,99));
        SL_EXPECT(bool(connector.finish()) == !wrong_host);
        echo.join();
        SL_EXPECT(echoed);
        SL_EXPECT(connector.linked(42,99) == !wrong_host);
    }
    SL_EXPECT(!std::filesystem::exists(host_key_path(dir,42)));
    std::filesystem::remove_all(dir);
}

SL_TEST("Bridge: LAN test uses play credentials, ignores UDP probes and accepts delayed READY") {
    const auto dir = std::filesystem::temp_directory_path()/("sl_diag_"+std::to_string(getpid()));
    std::string log;
    Connector connector(dir, [&](const std::string& line){ log += line; });
    Key key{};
    uint8_t saved[32]{};
    SL_EXPECT(pairing_key(code,42,key));
    std::copy(key.begin(),key.end(),saved);
    SL_EXPECT(write_host_key(dir/"bridge",42,99,saved));
    SL_EXPECT(!connector.begin(42,99,"127.0.0.1",code,true));
    EchoPeer peer;
    SL_EXPECT(peer.listen(kPlayPort));
    bool echoed = false;
    std::jthread echo([&] { echoed = peer.run(false,false,true); });
    SL_EXPECT(connector.begin(42,99,"127.0.0.1",{},true));
    auto connected = connector.finish();
    SL_EXPECT(connected && connected->initial_rtt() >= 600);
    echo.join();
    SL_EXPECT(echoed);
    SL_EXPECT(log.find("UDP empty probe received") != log.npos);
    SL_EXPECT(log.find("OPEN sent attempt=2") != log.npos);
    SL_EXPECT(log.find("READY verified attempt=1") != log.npos);
    SL_EXPECT(log.find("port=27049") != log.npos);
    for (auto secret : {code,sample,"play-","pair-","slb1-","ntfy POST","ntfy GET"})
        SL_EXPECT(log.find(secret) == log.npos);
    SL_EXPECT(connector.linked(42,99));
    std::filesystem::remove_all(dir);
}
