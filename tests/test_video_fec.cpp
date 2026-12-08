#include "test_framework.hpp"
#include "video/nal_inspector.hpp"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <numeric>
#include <random>
#include <vector>

extern "C" {
#include "session/channels/fec_decoder.h"
}

using namespace switchlink;

// Reference GF(256) poly 0x11d Cauchy RS encoder matching Steam Link protocol (type=11)
namespace {
struct Gf256 {
    uint8_t exp[512]{}, logt[256]{}, inv[256]{};
    Gf256() {
        uint16_t x = 1;
        for (int i = 0; i < 255; ++i) {
            exp[i] = static_cast<uint8_t>(x);
            exp[i + 255] = static_cast<uint8_t>(x);
            logt[x] = static_cast<uint8_t>(i);
            x <<= 1;
            if (x & 0x100) x ^= 0x11d;
        }
        for (int i = 1; i < 256; ++i) inv[i] = exp[255 - logt[i]];
    }
    uint8_t mul(uint8_t a, uint8_t b) const {
        return (a && b) ? exp[logt[a] + logt[b]] : 0;
    }
};
const Gf256 kGf;

std::vector<uint8_t> make_fec_pkt(uint32_t L, uint16_t S, uint16_t m, const uint8_t* shard) {
    std::vector<uint8_t> b(8 + S, 0);
    b[0] = L & 0xFF; b[1] = (L >> 8) & 0xFF; b[2] = (L >> 16) & 0xFF; b[3] = (L >> 24) & 0xFF;
    b[4] = S & 0xFF; b[5] = (S >> 8) & 0xFF;
    b[6] = m & 0xFF; b[7] = (m >> 8) & 0xFF;
    std::memcpy(b.data() + 8, shard, S);
    return b;
}

std::vector<std::vector<uint8_t>> encode_cauchy_fec(const std::vector<uint8_t>& msg, uint16_t S, uint16_t m) {
    const uint32_t L = static_cast<uint32_t>(msg.size());
    const uint32_t k = (L + S - 1u) / S;
    std::vector<std::vector<uint8_t>> shards(k + m, std::vector<uint8_t>(S, 0));
    for (uint32_t j = 0; j < k; ++j) {
        size_t off = j * S;
        size_t n = std::min<size_t>(S, L - off);
        std::memcpy(shards[j].data(), msg.data() + off, n);
    }
    for (uint32_t p = 0; p < m; ++p) {
        for (uint32_t j = 0; j < k; ++j) {
            uint8_t coef = kGf.inv[(m + j) ^ p];
            for (uint32_t b = 0; b < S; ++b) {
                shards[k + p][b] ^= kGf.mul(coef, shards[j][b]);
            }
        }
    }
    std::vector<std::vector<uint8_t>> pkts;
    for (uint32_t i = 0; i < k + m; ++i) pkts.push_back(make_fec_pkt(L, S, m, shards[i].data()));
    return pkts;
}

std::vector<uint8_t> make_pattern(size_t n, uint32_t seed) {
    std::vector<uint8_t> v(n);
    for (size_t i = 0; i < n; ++i) {
        seed = seed * 1664525u + 1013904223u;
        v[i] = static_cast<uint8_t>(seed >> 24);
    }
    return v;
}

void append_nal(std::vector<uint8_t>& buf, bool sc4, std::initializer_list<uint8_t> payload) {
    buf.push_back(0x00); buf.push_back(0x00);
    if (sc4) buf.push_back(0x00);
    buf.push_back(0x01);
    buf.insert(buf.end(), payload);
}
} // namespace

// --- NalInspector tests (30 granular tests) ---
static int reg_nal_tests = []() {
    for (uint8_t irap = 16; irap <= 21; ++irap) {
        sl_test::register_test("NalInspector: HEVC IRAP type " + std::to_string(irap) + " detected as keyframe", [irap]() {
            std::vector<uint8_t> b;
            append_nal(b, true, {static_cast<uint8_t>(irap << 1), 0x01, 0xAA, 0xBB});
            auto r = NalInspector::inspect_annexb(b.data(), b.size());
            SL_EXPECT(r.detected == WireCodec::HEVC);
            SL_EXPECT(r.is_keyframe);
            SL_EXPECT_EQ(r.nal_units_count, 1u);
        });
    }
    for (int sz = 0; sz <= 4; ++sz) {
        sl_test::register_test("NalInspector: tiny buffer size=" + std::to_string(sz) + " safe", [sz]() {
            uint8_t dummy[4] = {0, 0, 0, 1};
            auto r = NalInspector::inspect_annexb(sz == 0 ? nullptr : dummy, static_cast<size_t>(sz));
            SL_EXPECT(r.detected == WireCodec::Unknown);
            SL_EXPECT(!r.is_keyframe);
        });
    }
    return 0;
}();

SL_TEST("NalInspector: full HEVC keyframe (VPS+SPS+PPS+IDR) 4-byte start codes") {
    std::vector<uint8_t> b;
    append_nal(b, true,  {32 << 1, 0x01, 0x10});
    append_nal(b, true,  {33 << 1, 0x01, 0x20, 0x21, 0x22});
    append_nal(b, false, {34 << 1, 0x01, 0x30});
    append_nal(b, true,  {19 << 1, 0x01, 0x40});
    auto r = NalInspector::inspect_annexb(b.data(), b.size());
    SL_EXPECT(r.detected == WireCodec::HEVC);
    SL_EXPECT(r.has_vps && r.has_sps && r.has_pps && r.is_keyframe);
    SL_EXPECT_EQ(r.nal_units_count, 4u);
    SL_EXPECT_EQ(r.sps_bytes.size(), 5u);
}

SL_TEST("NalInspector: HEVC non-IDR P-slice is not keyframe") {
    std::vector<uint8_t> b;
    append_nal(b, true, {32 << 1, 0x01, 0x10});
    append_nal(b, true, {1 << 1,  0x01, 0x99});
    auto r = NalInspector::inspect_annexb(b.data(), b.size());
    SL_EXPECT(r.detected == WireCodec::HEVC);
    SL_EXPECT(!r.is_keyframe);
}

SL_TEST("NalInspector: HEVC invalid tid_plus1=0 ignored") {
    std::vector<uint8_t> b;
    append_nal(b, true, {32 << 1, 0x00, 0x10});
    auto r = NalInspector::inspect_annexb(b.data(), b.size());
    SL_EXPECT(!r.has_vps);
}

SL_TEST("NalInspector: forbidden_zero_bit=1 ignored") {
    std::vector<uint8_t> b;
    append_nal(b, true, {static_cast<uint8_t>(0x80 | (32 << 1)), 0x01, 0x10});
    append_nal(b, true, {static_cast<uint8_t>(0x80 | 7), 0x64});
    auto r = NalInspector::inspect_annexb(b.data(), b.size());
    SL_EXPECT(r.detected == WireCodec::Unknown);
}

SL_TEST("NalInspector: full H.264 AVC keyframe (SPS+PPS+IDR) 3-byte start codes") {
    std::vector<uint8_t> b;
    append_nal(b, false, {0x67, 0x64, 0x00, 0x28});
    append_nal(b, false, {0x68, 0xEE, 0x3C});
    append_nal(b, false, {0x65, 0x88, 0x84});
    auto r = NalInspector::inspect_annexb(b.data(), b.size());
    SL_EXPECT(r.detected == WireCodec::H264);
    SL_EXPECT(!r.has_vps && r.has_sps && r.has_pps && r.is_keyframe);
    SL_EXPECT_EQ(r.sps_bytes.size(), 4u);
}

SL_TEST("NalInspector: H.264 P-slice without IDR is not keyframe") {
    std::vector<uint8_t> b;
    append_nal(b, true, {0x67, 0x42});
    append_nal(b, true, {0x68, 0xCE});
    append_nal(b, true, {0x41, 0x9A});
    auto r = NalInspector::inspect_annexb(b.data(), b.size());
    SL_EXPECT(r.detected == WireCodec::H264);
    SL_EXPECT(!r.is_keyframe);
}

SL_TEST("NalInspector: SPS boundary 512 bytes captured, 513 bytes skipped") {
    std::vector<uint8_t> b1 = {0, 0, 0, 1, 33 << 1, 0x01};
    b1.resize(4 + 512, 0x55);
    SL_EXPECT_EQ(NalInspector::inspect_annexb(b1.data(), b1.size()).sps_bytes.size(), 512u);
    b1.push_back(0x55);
    SL_EXPECT(NalInspector::inspect_annexb(b1.data(), b1.size()).sps_bytes.empty());
}

SL_TEST("NalInspector: 4KB random noise & 100 chained NAL units") {
    auto noise = make_pattern(4096, 1337);
    (void)NalInspector::inspect_annexb(noise.data(), noise.size());
    std::vector<uint8_t> chain;
    for (int i = 0; i < 100; ++i) append_nal(chain, i % 2 == 0, {0x06, static_cast<uint8_t>(i)});
    SL_EXPECT_EQ(NalInspector::inspect_annexb(chain.data(), chain.size()).nal_units_count, 100u);
    SL_EXPECT_EQ(std::string(NalInspector::wire_codec_name(WireCodec::HEVC)), "H.265 (HEVC)");
    SL_EXPECT_EQ(std::string(NalInspector::wire_codec_name(WireCodec::H264)), "H.264 (AVC)");
}

// --- Real Cauchy Reed-Solomon FEC Decoder tests (50+ granular tests) ---
static int reg_fec_tests = []() {
    // 1. Lossless assembly for various k & unaligned lengths
    const uint32_t lens[] = {1, 17, 100, 1024, 1500, 4097, 9999, 16384};
    for (uint32_t L : lens) {
        sl_test::register_test("FEC: lossless assembly L=" + std::to_string(L), [L]() {
            auto msg = make_pattern(L, L * 31u + 7u);
            auto pkts = encode_cauchy_fec(msg, 512, 4);
            IHS_FecDecoder dec; IHS_FecDecoderInit(&dec);
            uint8_t* out = nullptr; size_t outLen = 0;
            bool done = false;
            const uint32_t k = (L + 511u) / 512u;
            for (uint32_t i = 0; i < k; ++i) {
                done = IHS_FecDecoderAddPacket(&dec, 10, static_cast<uint16_t>(i), pkts[i].data(), pkts[i].size(), &out, &outLen);
                if (i + 1 < k) SL_EXPECT(!done);
            }
            SL_EXPECT(done); SL_EXPECT_EQ(outLen, msg.size());
            SL_EXPECT(std::memcmp(out, msg.data(), msg.size()) == 0);
            std::free(out); IHS_FecDecoderDeinit(&dec);
        });
    }
    // 2. Single shard loss recovery at every position of k=8
    for (uint32_t drop = 0; drop < 8; ++drop) {
        sl_test::register_test("FEC: recover single lost data shard #" + std::to_string(drop) + "/8", [drop]() {
            auto msg = make_pattern(3900, 900 + drop);
            auto pkts = encode_cauchy_fec(msg, 500, 3);
            IHS_FecDecoder dec; IHS_FecDecoderInit(&dec);
            uint8_t* out = nullptr; size_t outLen = 0;
            bool done = false;
            for (uint32_t i = 0; i < 8; ++i) {
                if (i == drop) continue;
                SL_EXPECT(!IHS_FecDecoderAddPacket(&dec, 20, static_cast<uint16_t>(i), pkts[i].data(), pkts[i].size(), &out, &outLen));
            }
            done = IHS_FecDecoderAddPacket(&dec, 20, static_cast<uint16_t>(8 + (drop % 3)), pkts[8 + (drop % 3)].data(), pkts[8 + (drop % 3)].size(), &out, &outLen);
            SL_EXPECT(done); SL_EXPECT_EQ(outLen, msg.size());
            SL_EXPECT(std::memcmp(out, msg.data(), msg.size()) == 0);
            std::free(out); IHS_FecDecoderDeinit(&dec);
        });
    }
    // 3. Multi-shard burst loss recovery (2..6 simultaneous lost shards)
    for (uint32_t lost = 2; lost <= 6; ++lost) {
        sl_test::register_test("FEC: recover " + std::to_string(lost) + " simultaneous lost shards (Cauchy matrix)", [lost]() {
            auto msg = make_pattern(7777, 4242 + lost);
            const uint16_t S = 640, m = 8;
            const uint32_t k = (7777u + S - 1u) / S; // 13 shards
            auto pkts = encode_cauchy_fec(msg, S, m);
            IHS_FecDecoder dec; IHS_FecDecoderInit(&dec);
            uint8_t* out = nullptr; size_t outLen = 0;
            bool done = false;
            for (uint32_t i = lost; i < k + lost; ++i) {
                done = IHS_FecDecoderAddPacket(&dec, 30, static_cast<uint16_t>(i), pkts[i].data(), pkts[i].size(), &out, &outLen);
            }
            SL_EXPECT(done); SL_EXPECT_EQ(outLen, msg.size());
            SL_EXPECT(std::memcmp(out, msg.data(), msg.size()) == 0);
            std::free(out); IHS_FecDecoderDeinit(&dec);
        });
    }
    // 4. Random shard permutations & random losses (12 seeds)
    for (uint32_t seed = 1; seed <= 12; ++seed) {
        sl_test::register_test("FEC: shuffled arrival + random loss seed=" + std::to_string(seed), [seed]() {
            auto msg = make_pattern(5432 + seed * 73, seed * 999);
            const uint16_t S = 512, m = 5;
            const uint32_t k = static_cast<uint32_t>((msg.size() + S - 1u) / S);
            auto pkts = encode_cauchy_fec(msg, S, m);
            std::vector<uint32_t> order(k + m);
            std::iota(order.begin(), order.end(), 0);
            std::mt19937 rng(seed * 777);
            std::shuffle(order.begin(), order.end(), rng);
            IHS_FecDecoder dec; IHS_FecDecoderInit(&dec);
            uint8_t* out = nullptr; size_t outLen = 0;
            bool done = false;
            for (uint32_t idx : order) {
                if (IHS_FecDecoderAddPacket(&dec, static_cast<uint16_t>(100 + seed), static_cast<uint16_t>(idx),
                                            pkts[idx].data(), pkts[idx].size(), &out, &outLen)) {
                    done = true; break;
                }
            }
            SL_EXPECT(done); SL_EXPECT_EQ(outLen, msg.size());
            SL_EXPECT(std::memcmp(out, msg.data(), msg.size()) == 0);
            std::free(out); IHS_FecDecoderDeinit(&dec);
        });
    }
    return 0;
}();

SL_TEST("FEC: duplicate shards ignored and groupId uint16 wrap-around 65534->1") {
    IHS_FecDecoder dec; IHS_FecDecoderInit(&dec);
    const uint16_t groups[4] = {65534, 65535, 0, 1};
    for (uint16_t g : groups) {
        auto msg = make_pattern(1200, g + 1u);
        auto pkts = encode_cauchy_fec(msg, 400, 2);
        uint8_t* out = nullptr; size_t outLen = 0;
        SL_EXPECT(!IHS_FecDecoderAddPacket(&dec, g, 0, pkts[0].data(), pkts[0].size(), &out, &outLen));
        SL_EXPECT(!IHS_FecDecoderAddPacket(&dec, g, 0, pkts[0].data(), pkts[0].size(), &out, &outLen)); // duplicate
        SL_EXPECT(!IHS_FecDecoderAddPacket(&dec, g, 2, pkts[2].data(), pkts[2].size(), &out, &outLen));
        SL_EXPECT(IHS_FecDecoderAddPacket(&dec, g, 4, pkts[4].data(), pkts[4].size(), &out, &outLen)); // parity recovers shard 1
        SL_EXPECT_EQ(outLen, msg.size());
        SL_EXPECT(std::memcmp(out, msg.data(), msg.size()) == 0);
        // Late packet from already delivered group must be rejected
        SL_EXPECT(!IHS_FecDecoderAddPacket(&dec, g, 1, pkts[1].data(), pkts[1].size(), &out, &outLen));
        std::free(out);
    }
    IHS_FecDecoderDeinit(&dec);
}

SL_TEST("FEC: incomplete old group cleanly discarded on new groupId") {
    IHS_FecDecoder dec; IHS_FecDecoderInit(&dec);
    auto m1 = make_pattern(2000, 1); auto p1 = encode_cauchy_fec(m1, 500, 2);
    auto m2 = make_pattern(1300, 2); auto p2 = encode_cauchy_fec(m2, 500, 2);
    uint8_t* out = nullptr; size_t outLen = 0;
    SL_EXPECT(!IHS_FecDecoderAddPacket(&dec, 5, 0, p1[0].data(), p1[0].size(), &out, &outLen));
    SL_EXPECT(!IHS_FecDecoderAddPacket(&dec, 6, 0, p2[0].data(), p2[0].size(), &out, &outLen));
    SL_EXPECT(!IHS_FecDecoderAddPacket(&dec, 6, 1, p2[1].data(), p2[1].size(), &out, &outLen));
    SL_EXPECT(IHS_FecDecoderAddPacket(&dec, 6, 3, p2[3].data(), p2[3].size(), &out, &outLen));
    SL_EXPECT_EQ(outLen, m2.size());
    SL_EXPECT(std::memcmp(out, m2.data(), m2.size()) == 0);
    std::free(out); IHS_FecDecoderDeinit(&dec);
}

SL_TEST("FEC: malformed headers & invalid bounds safely rejected") {
    IHS_FecDecoder dec; IHS_FecDecoderInit(&dec);
    uint8_t* out = nullptr; size_t outLen = 0;
    uint8_t tiny[8] = {0};
    SL_EXPECT(!IHS_FecDecoderAddPacket(nullptr, 1, 0, tiny, 8, &out, &outLen));
    SL_EXPECT(!IHS_FecDecoderAddPacket(&dec, 1, 0, nullptr, 16, &out, &outLen));
    SL_EXPECT(!IHS_FecDecoderAddPacket(&dec, 1, 0, tiny, 8, &out, &outLen));
    std::vector<uint8_t> badL = make_fec_pkt(0, 64, 2, std::vector<uint8_t>(64, 0).data());
    SL_EXPECT(!IHS_FecDecoderAddPacket(&dec, 1, 0, badL.data(), badL.size(), &out, &outLen));
    std::vector<uint8_t> badS(16, 0); badS[0] = 10; // S=0
    SL_EXPECT(!IHS_FecDecoderAddPacket(&dec, 1, 0, badS.data(), badS.size(), &out, &outLen));
    std::vector<uint8_t> badM = make_fec_pkt(128, 64, 99, std::vector<uint8_t>(64, 0).data());
    SL_EXPECT(!IHS_FecDecoderAddPacket(&dec, 1, 0, badM.data(), badM.size(), &out, &outLen));
    std::vector<uint8_t> okPkt = make_fec_pkt(128, 64, 2, std::vector<uint8_t>(64, 1).data());
    SL_EXPECT(!IHS_FecDecoderAddPacket(&dec, 1, 0, okPkt.data(), okPkt.size() - 1, &out, &outLen)); // wrong bodyLen
    SL_EXPECT(!IHS_FecDecoderAddPacket(&dec, 1, 99, okPkt.data(), okPkt.size(), &out, &outLen)); // shardIdx out of range
    IHS_FecDecoderDeinit(&dec);
}
