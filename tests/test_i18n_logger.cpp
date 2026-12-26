#include "test_framework.hpp"
#include "core/i18n.hpp"
#include "core/logger.hpp"
#include "core/telemetry.hpp"
#include <filesystem>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>
#include <thread>

using namespace switchlink;

static std::string read_file_str(const std::string& p) {
    std::ifstream in(p);
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

static std::set<std::string> extract_keys_from_inc() {
    std::string txt = read_file_str("src/core/i18n_defaults.inc");
    std::regex re(R"re(add\("([a-zA-Z0-9_]+)")re");
    std::set<std::string> keys;
    for (std::sregex_iterator it(txt.begin(), txt.end(), re), end; it != end; ++it) {
        keys.insert((*it)[1].str());
    }
    return keys;
}

static int reg_i18n_per_lang = []() {
    const auto keys = extract_keys_from_inc();
    for (int l = 0; l < I18n::kLangCount; ++l) {
        sl_test::register_test("I18n: all keys non-empty for lang " + std::string(I18n::language_code(l)), [l, keys]() {
            SL_EXPECT(keys.size() >= 60u);
            I18n dict;
            dict.set_language(l);
            for (const auto& k : keys) {
                SL_EXPECT(!dict.tr(k).empty());
            }
        });
        sl_test::register_test("I18n: metadata & FontScript valid for lang #" + std::to_string(l), [l]() {
            SL_EXPECT(std::string(I18n::language_native_name(l)).size() >= 2u);
            SL_EXPECT_EQ(std::string(I18n::language_code(l)).size(), 2u);
            FontScript fs = I18n::font_script_for_language(l);
            if (l == 5) SL_EXPECT(fs == FontScript::ChineseSimplified);
            else if (l == 7) SL_EXPECT(fs == FontScript::Korean);
            else SL_EXPECT(fs == FontScript::Standard);
        });
    }
    const char* src_files[3] = {"src/ui/app_ui.cpp", "src/stream/steam_client.cpp", "src/main.cpp"};
    for (const char* sf : src_files) {
        sl_test::register_test(std::string("I18n: every tr(\"key\") used in ") + sf + " exists", [sf]() {
            I18n dict;
            std::string code = read_file_str(sf);
            SL_EXPECT(!code.empty());
            std::regex re(R"re(i18n_?\.tr\("([a-zA-Z0-9_]+)"\))re");
            int found = 0;
            for (std::sregex_iterator it(code.begin(), code.end(), re), end; it != end; ++it) {
                ++found;
                const std::string k = (*it)[1].str();
                if (dict.tr(k).empty()) throw sl_test::Failure("Missing i18n key: " + k);
            }
            SL_EXPECT(found > 0);
        });
    }
    return 0;
}();

SL_TEST("I18n: unknown key returns empty string safely") {
    I18n d;
    SL_EXPECT(d.tr("non_existent_key_xyz").empty());
    d.set_language(-10); SL_EXPECT_EQ(d.language(), 0);
    d.set_language(999); SL_EXPECT_EQ(d.language(), I18n::kLangCount - 1);
}

SL_TEST("I18n: save and load_or_create round-trip") {
    const std::string p = "/tmp/sl_test_lang_rt.json";
    std::filesystem::remove(p);
    I18n d1;
    SL_EXPECT(d1.load_or_create(p));
    SL_EXPECT(std::filesystem::exists(p));
    I18n d2;
    SL_EXPECT(d2.load_or_create(p));
    d2.set_language(1);
    SL_EXPECT_EQ(d2.tr("act_change"), "Изменить");
    SL_EXPECT_EQ(d2.tr("row_ui_volume"), "Громкость звуков UI");
    std::filesystem::remove(p);
}

SL_TEST("I18n: old FPS description migrates and explains experimental modes") {
    const std::string p = "/tmp/sl_test_lang_high_fps.json";
    { std::ofstream f(p); f << R"({"desc_fps":["60 FPS gives maximum smoothness. 30 FPS lowers Wi-Fi load and saves battery on weak connections."]})"; }
    I18n d;
    SL_EXPECT(d.load_or_create(p));
    for (int lang = 0; lang < I18n::kLangCount; ++lang) {
        d.set_language(lang);
        SL_EXPECT(d.tr("desc_fps").find("90/120") != std::string::npos);
        SL_EXPECT(!d.tr("ov_skipped").empty());
    }
    SL_EXPECT(read_file_str(p).find("90/120") != std::string::npos);
    std::filesystem::remove(p);
}

SL_TEST("I18n: outdated lang.json with fewer keys auto-regenerates") {
    const std::string p = "/tmp/sl_test_lang_old.json";
    { std::ofstream f(p); f << "{\"act_back\": [\"Back\", \"Назад\"], \"tab_main_users\": [\"Computers\", \"Пользователи\"]}\n"; }
    I18n d;
    SL_EXPECT(d.load_or_create(p));
    d.set_language(1);
    SL_EXPECT_EQ(d.tr("tab_main_users"), "Компьютеры");
    std::string saved = read_file_str(p);
    SL_EXPECT(saved.find("row_ui_volume") != std::string::npos);
    SL_EXPECT(saved.find("host_pin_prompt") != std::string::npos);
    SL_EXPECT(saved.find("Пользователи") == std::string::npos);
    std::filesystem::remove(p);
}

SL_TEST("I18n: corrupt json triggers clean fallback save") {
    const std::string p = "/tmp/sl_test_lang_bad.json";
    { std::ofstream f(p); f << "{broken json [[[ \"unterminated"; }
    I18n d;
    SL_EXPECT(d.load_or_create(p));
    SL_EXPECT(!d.tr("settings_title").empty());
    std::filesystem::remove(p);
}

SL_TEST("Logger: creates epoch header and writes Info/Warn/Error") {
    const std::string p = "/tmp/sl_test_log1.log";
    std::filesystem::remove(p);
    std::time_t now = 1700000000;
    {
        Logger lg;
        SL_EXPECT(lg.init(p, [&]() { return now; }));
        SL_EXPECT_EQ(lg.start_epoch(), now);
        lg.info("hello info");
        lg.warn("hello warn");
        lg.error("hello err");
    }
    std::string txt = read_file_str(p);
    std::filesystem::remove(p);
    SL_EXPECT(txt.find("# LOG_START_EPOCH=1700000000") != std::string::npos);
    SL_EXPECT(txt.find("hello info") != std::string::npos);
    SL_EXPECT(txt.find("[WARN] hello warn") != std::string::npos);
    SL_EXPECT(txt.find("[ERROR] hello err") != std::string::npos);
}

SL_TEST("Logger: rotates after 24 hours and on clock rollback") {
    const std::string p = "/tmp/sl_test_log_rot.log";
    std::filesystem::remove(p);
    std::time_t now = 1700000000;
    Logger lg;
    SL_EXPECT(lg.init(p, [&]() { return now; }));
    lg.info("day1_msg");
    now += Logger::kRotationPeriodSec + 5;
    lg.info("day2_msg");
    lg.flush();
    std::string txt = read_file_str(p);
    SL_EXPECT(txt.find("day1_msg") == std::string::npos);
    SL_EXPECT(txt.find("day2_msg") != std::string::npos);
    now -= 10000;
    lg.info("rollback_msg");
    lg.flush();
    txt = read_file_str(p);
    std::filesystem::remove(p);
    SL_EXPECT(txt.find("day2_msg") == std::string::npos);
    SL_EXPECT(txt.find("rollback_msg") != std::string::npos);
}

SL_TEST("Logger: preserves existing log within 24h on re-init") {
    const std::string p = "/tmp/sl_test_log_keep.log";
    std::filesystem::remove(p);
    std::time_t now = 1700000000;
    { Logger lg; lg.init(p, [&]() { return now; }); lg.info("first_session"); }
    now += 3600;
    { Logger lg; lg.init(p, [&]() { return now; }); lg.info("second_session"); }
    std::string txt = read_file_str(p);
    std::filesystem::remove(p);
    SL_EXPECT(txt.find("first_session") != std::string::npos);
    SL_EXPECT(txt.find("second_session") != std::string::npos);
}

SL_TEST("Logger: clear() wipes old lines and keeps header") {
    const std::string p = "/tmp/sl_test_log_clr.log";
    std::filesystem::remove(p);
    Logger lg;
    SL_EXPECT(lg.init(p, []() { return static_cast<std::time_t>(1700000000); }));
    lg.info("secret_line_before_clear");
    SL_EXPECT(lg.clear());
    std::string txt = read_file_str(p);
    std::filesystem::remove(p);
    SL_EXPECT(txt.find("secret_line_before_clear") == std::string::npos);
    SL_EXPECT(txt.find("# LOG_START_EPOCH=") != std::string::npos);
}

SL_TEST("Logger: trims oldest 75% when exceeding 256 KiB") {
    const std::string p = "/tmp/sl_test_log_trim.log";
    std::filesystem::remove(p);
    Logger lg;
    SL_EXPECT(lg.init(p, []() { return static_cast<std::time_t>(1700000000); }));
    std::string pad(1500, 'X');
    for (int i = 0; i < 210; ++i) lg.info("L" + std::to_string(i) + "_" + pad);
    lg.flush();
    const auto sz = std::filesystem::file_size(p);
    std::string txt = read_file_str(p);
    std::filesystem::remove(p);
    SL_EXPECT(sz < Logger::kMaxLogBytes);
    SL_EXPECT(txt.find("L0_") == std::string::npos);
    SL_EXPECT(txt.find("L209_") != std::string::npos);
}

SL_TEST("Logger: thread-safe concurrent logging (8 threads x 50 msgs)") {
    const std::string p = "/tmp/sl_test_log_mt.log";
    std::filesystem::remove(p);
    {
        Logger lg;
        SL_EXPECT(lg.init(p, []() { return static_cast<std::time_t>(1700000000); }));
        std::vector<std::thread> th;
        for (int t = 0; t < 8; ++t) {
            th.emplace_back([&lg, t]() {
                for (int i = 0; i < 50; ++i) lg.info("T" + std::to_string(t) + "_" + std::to_string(i));
            });
        }
        for (auto& t : th) t.join();
    }
    std::ifstream in(p);
    int lines = 0;
    std::string line;
    while (std::getline(in, line)) ++lines;
    std::filesystem::remove(p);
    SL_EXPECT_EQ(lines, 1 + 8 * 50);
}

SL_TEST("TelemetryStore: concurrent read/write safety") {
    TelemetryStore ts;
    std::vector<std::thread> th;
    for (int t = 0; t < 4; ++t) {
        th.emplace_back([&ts, t]() {
            for (int i = 0; i < 150; ++i) {
                ts.modify([&](StreamStats& s) { s.frames_decoded = static_cast<uint64_t>(t * 1000 + i); s.fps = 60.0; });
                ts.modify_net_test([&](NetTestStats& n) { n.sustained_mbps = 48.8; n.buckets_filled = 20; });
                auto snap = ts.snapshot();
                auto nsnap = ts.net_test_snapshot();
                SL_EXPECT(snap.fps == 60.0 || snap.fps == 0.0);
                SL_EXPECT(nsnap.sustained_mbps == 48.8 || nsnap.sustained_mbps == 0.0);
            }
        });
    }
    for (auto& t : th) t.join();
}

static int reg_critical_ui_keys = []() {
    const char* critical[17] = {
        "welcome_title", "tab_main_games", "tab_main_users", "tile_add_pc", "tile_connect_pc",
        "settings_title", "tab_handheld", "tab_docked", "tab_network", "tab_app",
        "row_ui_volume", "act_change", "applet_warn_title", "applet_warn_body",
        "net_title_done", "side_title", "side_end_game"
    };
    for (const char* k : critical) {
        sl_test::register_test(std::string("I18n: critical UI key [") + k + "] distinct in EN vs RU", [k]() {
            I18n d;
            d.set_language(0); std::string en = d.tr(k);
            d.set_language(1); std::string ru = d.tr(k);
            SL_EXPECT(!en.empty() && !ru.empty());
            SL_EXPECT(en != ru);
        });
    }
    return 0;
}();

SL_TEST("I18n: 1.4.2 help upgrades without overwriting a custom translation") {
    const std::string path = "/tmp/sl_test_lang_150.json";
    {
        std::ofstream file(path);
        file << R"({"desc_fps":["30/60 FPS for normal streaming. Experimental 90/120 FPS may reduce latency on a 60 Hz screen but require more decoding and network capacity.", "Мой текст"],"desc_bitrate":["Higher bitrate reduces compression artifacts, but requires stable 5 GHz Wi-Fi (15-30 Mbps recommended)."]})";
    }
    I18n dict, shipped;
    SL_EXPECT(dict.load_or_create(path));
    std::filesystem::remove(path);
    for (int lang = 0; lang < I18n::kLangCount; ++lang) {
        dict.set_language(lang);
        shipped.set_language(lang);
        SL_EXPECT_EQ(dict.tr("desc_fps"), lang == 1 ? "Мой текст" : shipped.tr("desc_fps"));
        SL_EXPECT_EQ(dict.tr("desc_bitrate"), shipped.tr("desc_bitrate"));
        for (const char* key : {"warn_resolution", "warn_bitrate", "warn_fps", "warn_fps_1440"}) {
            SL_EXPECT(!dict.tr(key).empty());
        }
    }
}

SL_TEST("I18n: update the shipped HOME tile label without changing custom labels") {
    const std::string path = "/tmp/sl_test_lang_home.json";
    {
        std::ofstream file(path);
        file << R"({"app_shortcut_tile":["My shortcut", "Ярлык SwitchLink на HOME", "Añadir SwitchLink a HOME", "SwitchLink zum HOME-Menü hinzufügen", "Adicionar SwitchLink ao HOME", "将 SwitchLink 添加到主菜单", "SwitchLink を HOME に追加", "HOME에 SwitchLink 추가"]})";
    }
    I18n dict, saved, defaults;
    SL_EXPECT(dict.load_or_create(path));
    SL_EXPECT(saved.load_or_create(path));
    std::filesystem::remove(path);
    for (int lang = 0; lang < I18n::kLangCount; ++lang) {
        saved.set_language(lang);
        defaults.set_language(lang);
        SL_EXPECT_EQ(saved.tr("app_shortcut_tile"), lang == 0 ? "My shortcut" : defaults.tr("app_shortcut_tile"));
    }
}

SL_TEST("I18n: migrate the Russian shortcut name action and keep custom text") {
    const std::string path = "/tmp/sl_test_lang_shortcut_edit.json";
    for (const bool custom : {false, true}) {
        const auto label = custom ? "Мой текст" : "Изменить название на HOME";
        std::ofstream(path) << R"({"shortcut_edit":["Custom",")" << label << R"("]})";
        I18n dict, saved;
        SL_EXPECT(dict.load_or_create(path));
        SL_EXPECT(saved.load_or_create(path));
        saved.set_language(0);
        SL_EXPECT_EQ(saved.tr("shortcut_edit"), "Custom");
        saved.set_language(1);
        SL_EXPECT_EQ(saved.tr("shortcut_edit"), custom ? label : "Изменить название на главном экране");
        SL_EXPECT_EQ(saved.tr("shortcut_badge"), "Показывать логотип SwitchLink");
    }
    std::filesystem::remove(path);
}

SL_TEST("I18n: migrate the benchmark to one average ping label and preserve user edits") {
    const std::string path = "/tmp/sl_test_lang_ping.json";
    {
        std::ofstream file(path);
        file << R"({"net_rtt_ping":["My RTT", "Задержка (Ping мин/ср/макс):", "Latencia (Ping mín/med/máx):", "Latenz (Ping min/mittel/max):", "Latência (Ping mín/méd/máx):", "网络延迟 (最小/平均/最大):", "遅延 (Ping 最小/平均/最大):", "지연 시간 (최소/평균/최대):"]})";
    }
    I18n migrated, saved, defaults;
    SL_EXPECT(migrated.load_or_create(path));
    SL_EXPECT(saved.load_or_create(path));
    std::filesystem::remove(path);
    for (int lang = 0; lang < I18n::kLangCount; ++lang) {
        saved.set_language(lang);
        defaults.set_language(lang);
        SL_EXPECT(defaults.tr("net_rtt_ping").find('/') == std::string::npos);
        SL_EXPECT_EQ(saved.tr("net_rtt_ping"), lang == 0 ? "My RTT" : defaults.tr("net_rtt_ping"));
    }
    saved.set_language(1);
    SL_EXPECT_EQ(saved.tr("net_rtt_ping"), "Средний пинг:");
}
