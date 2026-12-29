#include "test_framework.hpp"
#include "core/config.hpp"
#include "core/release_updater.hpp"
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>
#include <vector>

namespace fs = std::filesystem;

static std::vector<uint8_t> read_bytes(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    return std::vector<uint8_t>((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

static std::string read_text(const fs::path& p) {
    std::ifstream in(p);
    std::ostringstream ss; ss << in.rdbuf();
    return ss.str();
}

static uint64_t read_le(const uint8_t* p, int n) {
    uint64_t v = 0;
    for (int i = n - 1; i >= 0; --i) v = (v << 8) | p[i];
    return v;
}

static size_t count_subseq(const std::vector<uint8_t>& hay, const std::vector<uint8_t>& needle) {
    if (needle.empty() || hay.size() < needle.size()) return 0;
    size_t cnt = 0;
    for (size_t i = 0; i + needle.size() <= hay.size(); ++i) {
        if (std::memcmp(hay.data() + i, needle.data(), needle.size()) == 0) {
            ++cnt; i += needle.size() - 1;
        }
    }
    return cnt;
}

// Register individual validation test for EVERY .rgba asset in build-switch/romfs/
static int reg_romfs_tests = []() {
    const char* cats[] = {"buttons", "flags", "icons", "qr"};
    for (const char* cat : cats) {
        fs::path dir = fs::path("build-switch/romfs") / cat;
        if (!fs::exists(dir)) continue;
        std::vector<fs::path> files;
        for (const auto& e : fs::directory_iterator(dir)) {
            if (e.path().extension() == ".rgba") files.push_back(e.path());
        }
        std::sort(files.begin(), files.end());
        for (const auto& fp : files) {
            std::string label = "RomFS RGBA integrity: " + std::string(cat) + "/" + fp.filename().string();
            sl_test::register_test(label, [fp, cat]() {
                auto b = read_bytes(fp);
                SL_EXPECT(b.size() > 8u);
                uint32_t w = static_cast<uint32_t>(read_le(b.data(), 4));
                uint32_t h = static_cast<uint32_t>(read_le(b.data() + 4, 4));
                SL_EXPECT(w >= 32 && w <= 512 && h >= 32 && h <= 512);
                SL_EXPECT_EQ(b.size(), 8u + static_cast<size_t>(w) * h * 4u);
                if (std::string(cat) == "buttons") { SL_EXPECT_EQ(w, 64u); SL_EXPECT_EQ(h, 64u); }
                else if (std::string(cat) == "qr") {
                    SL_EXPECT_EQ(w, 328u);
                    SL_EXPECT_EQ(h, 328u);
                    for (unsigned y = 0; y < h; ++y) {
                        for (unsigned x = 0; x < w; ++x) {
                            const auto offset = 8 + 4 * (y * w + x);
                            const auto gray = b[offset];
                            SL_EXPECT((gray == 0 || gray == 255) && b[offset + 1] == gray &&
                                      b[offset + 2] == gray && b[offset + 3] == 255);
                            if (x < 32 || y < 32 || x >= w - 32 || y >= h - 32)
                                SL_EXPECT(gray == 255);
                        }
                    }
                    SL_EXPECT(b[8 + 4 * (32 * w + 32)] == 0);
                }
                else { SL_EXPECT_EQ(w, 256u); SL_EXPECT_EQ(h, 256u); }
                bool any_visible = false;
                for (size_t i = 8 + 3; i < b.size(); i += 4) { if (b[i] > 16) { any_visible = true; break; } }
                SL_EXPECT(any_visible);
            });
        }
    }
    // Parameterized tests for all 10 preset x operation mode pairs
    using namespace switchlink;
    const ProfilePreset presets[5] = {ProfilePreset::Low, ProfilePreset::Medium, ProfilePreset::High, ProfilePreset::VeryHigh, ProfilePreset::Custom};
    for (int dock = 0; dock <= 1; ++dock) {
        for (int p = 0; p < 5; ++p) {
            sl_test::register_test(std::string("Config: preset matrix ") + (dock ? "docked/" : "handheld/") + AppConfig::preset_to_string(presets[p]), [dock, pres = presets[p]]() {
                StreamProfile sp;
                sp.apply_preset(pres, dock != 0);
                sp.clamp(dock != 0);
                SL_EXPECT(sp.fps == 30 || sp.fps == 60);
                SL_EXPECT(sp.bitrate_kbps == -1 || (sp.bitrate_kbps >= 2000 && sp.bitrate_kbps <= 50000));
                if (dock) SL_EXPECT(sp.height() >= 1080);
                else SL_EXPECT(sp.height() <= 1080);
            });
        }
    }
    return 0;
}();

SL_TEST("Assets: every draw_icon(\"cat\",\"name\") in app_ui.cpp exists in RomFS") {
    std::string ui = read_text("src/ui/app_ui.cpp");
    std::regex re(R"re(draw_icon\("(buttons|flags|icons)",\s*"([a-zA-Z0-9_-]+)")re");
    int checked = 0;
    for (std::sregex_iterator it(ui.begin(), ui.end(), re), end; it != end; ++it) {
        ++checked;
        fs::path p = fs::path("build-switch/romfs") / (*it)[1].str() / ((*it)[2].str() + ".rgba");
        if (!fs::exists(p)) throw sl_test::Failure("Missing RomFS icon: " + p.string());
    }
    SL_EXPECT(checked >= 15);
    SL_EXPECT(fs::exists("build-switch/romfs/qr/github_issues.rgba"));
    SL_EXPECT(fs::exists("build-switch/romfs/qr/tg.rgba"));
    const char* extra_icons[] = {
        "display-settings", "hd", "full-hd", "high-quality", "30fps", "60fps", "auto",
        "network-check", "stars", "panorama", "hevc", "desktop", "fix", "off", "sound",
        "overlay", "flash", "touch", "delete", "add", "check", "error", "info", "wifi-4-bar",
        "update", "cast", "cast-pause", "feedback", "reconnect", "clock-loader", "wifi-3-bar",
        "check-box", "controller", "box"
    };
    for (const char* name : extra_icons) {
        fs::path p = fs::path("build-switch/romfs/icons") / (std::string(name) + ".rgba");
        if (!fs::exists(p)) throw sl_test::Failure("Missing expected icon: " + p.string());
    }
}

SL_TEST("Assets: RomFS bg.jpg is valid JPEG") {
    auto b = read_bytes("build-switch/romfs/bg.jpg");
    SL_EXPECT(b.size() > 4096u);
    SL_EXPECT(b[0] == 0xFF && b[1] == 0xD8);
    SL_EXPECT(b[b.size() - 2] == 0xFF && b[b.size() - 1] == 0xD9);
}

SL_TEST("Icon: build-switch/icon_256.jpg is Switch-compliant 256x256 Baseline TrueColor RGB (<100KB)") {
    auto b = read_bytes("build-switch/icon_256.jpg");
    SL_EXPECT(b.size() > 512u && b.size() < 100u * 1024u);
    SL_EXPECT(b[0] == 0xFF && b[1] == 0xD8);
    bool found_sof0 = false;
    int w = 0, h = 0, comps = 0;
    for (size_t i = 2; i + 9 < b.size(); ) {
        if (b[i] != 0xFF) { ++i; continue; }
        uint8_t marker = b[i + 1];
        if (marker == 0xD9 || marker == 0xDA) break;
        if (marker == 0xC2) throw sl_test::Failure("Progressive JPEG (SOF2) is rejected by Switch HOME Menu!");
        uint16_t seg_len = static_cast<uint16_t>((b[i + 2] << 8) | b[i + 3]);
        if (marker == 0xC0) {
            found_sof0 = true;
            h = (b[i + 5] << 8) | b[i + 6];
            w = (b[i + 7] << 8) | b[i + 8];
            comps = b[i + 9];
            break;
        }
        i += 2 + seg_len;
    }
    SL_EXPECT(found_sof0);
    SL_EXPECT_EQ(w, 256); SL_EXPECT_EQ(h, 256);
    SL_EXPECT_EQ(comps, 3); // Must be 3-component RGB, never 1-component Grayscale!
}

SL_TEST("Shortcut: shortcut_template.c valid NSLFWD01, 3x NCA3, TitleID 0x010053574c4b2000 & exact icon") {
    std::string c = read_text("src/core/shortcut_template.c");
    SL_EXPECT(!c.empty());
    size_t s0 = c.find('{'), s1 = c.find('}', s0);
    SL_EXPECT(s0 != std::string::npos && s1 != std::string::npos);
    std::vector<uint8_t> blob;
    blob.reserve(180000);
    const char* p = c.c_str() + s0 + 1;
    const char* end = c.c_str() + s1;
    while (p < end) {
        while (p < end && (*p < '0' || *p > '9')) ++p;
        if (p >= end) break;
        unsigned v = 0;
        while (p < end && *p >= '0' && *p <= '9') { v = v * 10u + static_cast<unsigned>(*p - '0'); ++p; }
        blob.push_back(static_cast<uint8_t>(v));
    }
    SL_EXPECT(blob.size() > 65536u);
    SL_EXPECT(std::memcmp(blob.data(), "NSLFWD01", 8) == 0);
    const int types[3] = {0, 2, 1};
    size_t pos = 20;
    for (int i = 0; i < 3; ++i) {
        size_t sz = static_cast<size_t>(read_le(blob.data() + 8 + 4 * i, 4));
        SL_EXPECT(sz >= 0xc00 && pos + sz <= blob.size());
        SL_EXPECT(std::memcmp(blob.data() + pos + 0x200, "NCA3", 4) == 0);
        SL_EXPECT_EQ(static_cast<int>(blob[pos + 0x205]), types[i]);
        SL_EXPECT_EQ(read_le(blob.data() + pos + 0x210, 8), 0x010053574c4b2000ULL);
        pos += sz;
    }
    auto jpg = read_bytes("build-switch/icon_256.jpg");
    SL_EXPECT_EQ(count_subseq(blob, jpg), 1u);
}

SL_TEST("Binary: switchlink.nro valid NRO0 + ASET + 2x icon_256.jpg (hbmenu & HOME forwarder)") {
    auto nro = read_bytes("build-switch/switchlink.nro");
    SL_EXPECT(nro.size() > 1024u * 1024u);
    SL_EXPECT(std::memcmp(nro.data() + 0x10, "NRO0", 4) == 0);
    auto jpg = read_bytes("build-switch/icon_256.jpg");
    SL_EXPECT_EQ(count_subseq(nro, jpg), 2u);
}

SL_TEST("Shaders: quad_vert.dksh & quad_frag.dksh valid DKSH + AMD CAS & TPDF dithering") {
    auto vs = read_bytes("build-switch/quad_vert.dksh");
    auto fs = read_bytes("build-switch/quad_frag.dksh");
    SL_EXPECT(vs.size() > 256u && std::memcmp(vs.data(), "DKSH", 4) == 0);
    SL_EXPECT(fs.size() > 512u && std::memcmp(fs.data(), "DKSH", 4) == 0);
    std::string fsrc = read_text("src/ui/shaders/quad.frag");
    SL_EXPECT(fsrc.find("lanczos2") != std::string::npos);
    SL_EXPECT(fsrc.find("wCas") != std::string::npos);
    SL_EXPECT(fsrc.find("yuv_to_dithered_rgb") != std::string::npos);
}

SL_TEST("Contracts: DekoRenderer batch limits >= 2048 quads / 256 descriptors & trilinear premultiplied icon mips") {
    std::string h = read_text("src/ui/deko_renderer.hpp");
    SL_EXPECT(h.find("kMaxQuads = 2048;") != std::string::npos);
    SL_EXPECT(h.find("kMaxDescriptors = 256;") != std::string::npos);
    SL_EXPECT(h.find("kDataBytes = 540672;") != std::string::npos);
    SL_EXPECT(h.find("kMaxMips = 6;") != std::string::npos);
    std::string fsrc = read_text("src/ui/shaders/quad.frag");
    SL_EXPECT(fsrc.find("mix(s0, s1, p.options.z)") != std::string::npos);
    std::string ui = read_text("src/ui/app_ui.cpp");
    SL_EXPECT(ui.find("{i18n_.tr(\"row_bitrate\"),     bitrate_display_name(prof.bitrate_kbps), \"icons\", \"wifi-3-bar\",       \"desc_bitrate\"}") != std::string::npos);
    SL_EXPECT(ui.find("{i18n_.tr(\"row_update\"), update_val, \"icons\", \"update\", \"desc_update\"}") != std::string::npos);
}

SL_TEST("Contracts: Audio crackle-free 960 Opus period & UiSounds suspend/resume lifecycle") {
    std::string sc = read_text("src/stream/steam_client.cpp");
    SL_EXPECT(sc.find("want.samples = 960;") != std::string::npos);
    SL_EXPECT(sc.find("65u : 125u") != std::string::npos);
    std::string ui = read_text("src/ui/app_ui.cpp");
    SL_EXPECT(ui.find("sounds_.suspend();") != std::string::npos);
    SL_EXPECT(ui.find("sounds_.resume();") != std::string::npos);
}

SL_TEST("Contracts: NetTest avoids bufferbloat jitter poisoning & packet type 11 FEC present") {
    std::string sc = read_text("src/stream/steam_client.cpp");
    SL_EXPECT(sc.find("overload_streak == 0") != std::string::npos);
    std::string ph = read_text("third_party/ihslib/src/session/packet.h");
    SL_EXPECT(ph.find("IHS_SessionPacketTypeUnreliableFEC = 11") != std::string::npos);
}

SL_TEST("Contracts: ShortcutInstaller cleans legacy 0x010053574c4b1000 & guards self-overwrite") {
    std::string si = read_text("src/core/shortcut_installer.cpp");
    SL_EXPECT(si.find("0x010053574c4b1000ULL") != std::string::npos);
    SL_EXPECT(si.find("if (cur_pid == kProgramId) return ShortcutResult::AlreadyExists;") != std::string::npos);
}


SL_TEST("Protocol: launch request and session negotiation accept 90/120 FPS") {
    const auto launch = read_text("third_party/ihslib/src/client/streaming.c");
    const auto negotiation = read_text("third_party/ihslib/src/session/channels/ch_control_negotiation.c");
    const auto patch = read_text("third_party/ihslib-switchlink.patch");
    for (const int fps : {90, 120}) {
        const std::string launch_check = "request.maxFps == " + std::to_string(fps);
        const std::string session_check = "ihsConf.maxFps == " + std::to_string(fps);
        SL_EXPECT(launch.find(launch_check) != std::string::npos);
        SL_EXPECT(negotiation.find(session_check) != std::string::npos);
        SL_EXPECT(patch.find(launch_check) != std::string::npos);
        SL_EXPECT(patch.find(session_check) != std::string::npos);
    }
}

SL_TEST("Contracts: AppUI closes RomFS immediately after loading textures so NRO can be updated in-app") {
    const auto ui = read_text("src/ui/app_ui.cpp");
    const auto load_pos = ui.find("load_romfs_assets();");
    const auto close_pos = ui.find("Platform::close_romfs();");
    SL_EXPECT(load_pos != std::string::npos && close_pos != std::string::npos);
    SL_EXPECT(close_pos > load_pos && (close_pos - load_pos) < 80u);
    const auto plat = read_text("src/core/platform.cpp");
    SL_EXPECT(plat.find("void Platform::close_romfs()") != std::string::npos);
    SL_EXPECT(plat.find("romfsExit();") != std::string::npos);
}

SL_TEST("Updater: parse_version and matches_release validate built switchlink.nro") {
    using switchlink::updater_detail::Version;
    using switchlink::updater_detail::matches_release;
    using switchlink::updater_detail::parse_version;

    Version v{};
    SL_EXPECT(parse_version("v1.5.0", v) && (v == Version{1, 5, 0}));
    SL_EXPECT(parse_version("1.4.2", v) && (v == Version{1, 4, 2}));
    SL_EXPECT(!parse_version("v1.5", v));
    SL_EXPECT(!parse_version("v1.5.0.1", v));
    SL_EXPECT(!parse_version("v12345.0.0", v));
    SL_EXPECT(!parse_version("v1.x.0", v));

    const auto cmake = read_text("CMakeLists.txt");
    std::smatch m;
    SL_EXPECT(std::regex_search(cmake, m, std::regex(R"(project\(switchlink VERSION ([0-9]+\.[0-9]+\.[0-9]+))")));
    Version built_ver{};
    std::string label = "v" + m[1].str();
    SL_EXPECT(std::regex_search(cmake, m, std::regex(R"re(set\(SWITCHLINK_CHANNEL "(alpha|beta)?")re")));
    if (m[1].matched) label += "-" + m[1].str();
    SL_EXPECT(parse_version(label, built_ver));

    const fs::path nro_path = "build-switch/switchlink.nro";
    const size_t nro_size = fs::file_size(nro_path);
    SL_EXPECT(matches_release(nro_path, nro_size, built_ver));
    SL_EXPECT(!matches_release(nro_path, nro_size - 1, built_ver));
    Version wrong_ver = built_ver;
    wrong_ver.channel = built_ver.channel == switchlink::updater_detail::Channel::Stable
        ? switchlink::updater_detail::Channel::Alpha : switchlink::updater_detail::Channel::Stable;
    SL_EXPECT(!matches_release(nro_path, nro_size, wrong_ver));
    wrong_ver = built_ver;
    wrong_ver.patch += 1;
    SL_EXPECT(!matches_release(nro_path, nro_size, wrong_ver));
}

SL_TEST("Updater: compute_download_percent ignores 302 redirect bodies and tracks 0..100%") {
    using switchlink::updater_detail::compute_download_percent;
    // Before WRITEFUNCTION writes 200 OK body bytes, even a completed 302 redirect body stays at 0%
    SL_EXPECT_EQ(compute_download_percent(0, 0, 0), 0);
    SL_EXPECT_EQ(compute_download_percent(0, 9, 9), 0);
    // Missing Content-Length after body bytes start reports -1 (indeterminate slider)
    SL_EXPECT_EQ(compute_download_percent(16384, 0, 16384), -1);
    SL_EXPECT_EQ(compute_download_percent(16384, -1, 16384), -1);
    // Normal 33.5 MB GitHub release download
    constexpr int64_t total = 33484595;
    SL_EXPECT_EQ(compute_download_percent(334845, total, 334845), 0);
    SL_EXPECT_EQ(compute_download_percent(334846, total, 334846), 1);
    SL_EXPECT_EQ(compute_download_percent((total + 1) / 2, total, (total + 1) / 2), 50);
    SL_EXPECT_EQ(compute_download_percent(static_cast<size_t>(total), total, total), 100);
    SL_EXPECT_EQ(compute_download_percent(static_cast<size_t>(total + 1024), total, total + 1024), 100);
}

SL_TEST("Updater: replace_installed_nro backs up, overwrites old backup, and rolls back on error") {
    using switchlink::updater_detail::replace_installed_nro;
    const fs::path dir = "/tmp/sl_test_updater_replace";
    fs::remove_all(dir);
    fs::create_directories(dir);
    const fs::path installed = dir / "switchlink.nro";
    const fs::path backup = dir / "switchlink.nro.previous";
    const fs::path incoming = dir / ".update-download.nro";

    // 1. Initial update (no .previous exists yet)
    { std::ofstream(installed) << "NRO_V140"; }
    { std::ofstream(incoming) << "NRO_V150"; }
    std::string err;
    SL_EXPECT(replace_installed_nro(installed, incoming, err));
    SL_EXPECT(err.empty());
    SL_EXPECT_EQ(read_text(installed), "NRO_V150");
    SL_EXPECT_EQ(read_text(backup), "NRO_V140");
    SL_EXPECT(!fs::exists(incoming));

    // 2. Second update (existing .previous must be replaced cleanly)
    { std::ofstream(incoming) << "NRO_V160"; }
    SL_EXPECT(replace_installed_nro(installed, incoming, err));
    SL_EXPECT_EQ(read_text(installed), "NRO_V160");
    SL_EXPECT_EQ(read_text(backup), "NRO_V150");

    // 3. Rollback if downloaded file is missing when rename occurs
    err.clear();
    SL_EXPECT(!replace_installed_nro(installed, dir / "missing.nro", err));
    SL_EXPECT(err.find("restored previous NRO") != std::string::npos);
    SL_EXPECT_EQ(read_text(installed), "NRO_V160");

    fs::remove_all(dir);
}
