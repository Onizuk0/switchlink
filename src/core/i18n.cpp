#include "core/i18n.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace switchlink {

I18n::I18n() {
    init_defaults();
}

const char* I18n::language_native_name(int index) {
    static const char* const kNames[kLangCount] = {
        "English",
        "Русский",
        "Español",
        "Deutsch",
        "Português",
        "中文 (简体)",
        "日本語",
        "한국어"
    };
    if (index < 0 || index >= kLangCount) return kNames[0];
    return kNames[index];
}

const char* I18n::language_code(int index) {
    static const char* const kCodes[kLangCount] = {
        "en", "ru", "es", "de", "pt", "zh", "ja", "ko"
    };
    if (index < 0 || index >= kLangCount) return kCodes[0];
    return kCodes[index];
}

FontScript I18n::font_script_for_language(int index) {
    if (index == 5) return FontScript::ChineseSimplified;
    if (index == 7) return FontScript::Korean;
    return FontScript::Standard;
}

void I18n::set_language(int index) {
    lang_index_ = std::clamp(index, 0, kLangCount - 1);
}

const std::string& I18n::tr(const std::string& key) const {
    auto it = table_.find(key);
    if (it == table_.end()) {
        static const std::string kEmpty;
        return kEmpty;
    }
    const std::string& val = it->second[static_cast<size_t>(lang_index_)];
    if (!val.empty()) return val;
    return it->second[0];
}

std::string I18n::escape_json(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (char c : s) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': break;
            case '\t': out += "\\t"; break;
            default:   out += c; break;
        }
    }
    return out;
}

bool I18n::save(const std::string& json_path) const {
    std::filesystem::path p(json_path);
    if (p.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(p.parent_path(), ec);
    }
    const std::string tmp_path = json_path + ".tmp";
    std::ofstream out(tmp_path, std::ios::trunc);
    if (!out.is_open()) return false;

    out << "{\n";
    for (size_t k = 0; k < key_order_.size(); ++k) {
        const std::string& key = key_order_[k];
        auto it = table_.find(key);
        if (it == table_.end()) continue;
        out << "  \"" << escape_json(key) << "\": [";
        for (int i = 0; i < kLangCount; ++i) {
            if (i > 0) out << ", ";
            out << "\"" << escape_json(it->second[static_cast<size_t>(i)]) << "\"";
        }
        out << "]" << (k + 1 < key_order_.size() ? "," : "") << "\n";
    }
    out << "}\n";
    out.flush();
    const bool ok = out.good();
    out.close();
    if (!ok) {
        std::error_code ec;
        std::filesystem::remove(tmp_path, ec);
        return false;
    }
    std::error_code ec;
    std::filesystem::rename(tmp_path, json_path, ec);
    if (ec) {
        ec.clear();
        std::filesystem::remove(json_path, ec);
        ec.clear();
        std::filesystem::rename(tmp_path, json_path, ec);
        if (ec) {
            std::filesystem::remove(tmp_path, ec);
            return false;
        }
    }
    return true;
}

bool I18n::parse_json(const std::string& content, size_t& out_keys_loaded) {
    out_keys_loaded = 0;
    size_t pos = 0;
    const size_t n = content.size();

    auto skip_ws = [&]() {
        while (pos < n && (content[pos] == ' ' || content[pos] == '\t' ||
                           content[pos] == '\n' || content[pos] == '\r')) {
            ++pos;
        }
    };

    auto read_string = [&](std::string& out) -> bool {
        skip_ws();
        if (pos >= n || content[pos] != '"') return false;
        ++pos;
        out.clear();
        while (pos < n) {
            char c = content[pos++];
            if (c == '"') return true;
            if (c == '\\' && pos < n) {
                char esc = content[pos++];
                switch (esc) {
                    case '"':  out += '"'; break;
                    case '\\': out += '\\'; break;
                    case 'n':  out += '\n'; break;
                    case 't':  out += '\t'; break;
                    default:   out += esc; break;
                }
            } else {
                out += c;
            }
        }
        return false;
    };

    skip_ws();
    if (pos >= n || content[pos] != '{') return false;
    ++pos;

    while (pos < n) {
        skip_ws();
        if (pos < n && content[pos] == '}') return true;

        std::string key;
        if (!read_string(key)) return false;

        skip_ws();
        if (pos >= n || content[pos] != ':') return false;
        ++pos;
        skip_ws();
        if (pos >= n || content[pos] != '[') return false;
        ++pos;

        LangArray arr{};
        if (table_.count(key)) {
            arr = table_[key];
        } else {
            key_order_.push_back(key);
        }

        int idx = 0;
        while (pos < n) {
            skip_ws();
            if (pos < n && content[pos] == ']') {
                ++pos;
                break;
            }
            std::string val;
            if (!read_string(val)) return false;
            if (idx < kLangCount && !val.empty()) {
                arr[static_cast<size_t>(idx)] = val;
            }
            ++idx;
            skip_ws();
            if (pos < n && content[pos] == ',') ++pos;
        }

        table_[key] = std::move(arr);
        ++out_keys_loaded;

        skip_ws();
        if (pos < n && content[pos] == ',') ++pos;
    }
    return true;
}

bool I18n::load_or_create(const std::string& json_path) {
    const size_t builtin_count = table_.size();
    std::ifstream in(json_path);
    if (in.is_open()) {
        std::ostringstream ss;
        ss << in.rdbuf();
        in.close();
        const auto fps_description = table_.at("desc_fps");
        const auto bitrate_description = table_.at("desc_bitrate");
        const auto ping_label = table_.at("net_rtt_ping");
        const auto app_shortcut_label = table_.at("app_shortcut_tile");
        const auto shortcut_edit_ru = table_.at("shortcut_edit")[1];
        size_t loaded_keys = 0;
        const bool parsed = parse_json(ss.str(), loaded_keys);
        bool migrated = false;
        auto users_it = table_.find("tab_main_users");
        if (users_it != table_.end() && users_it->second[0] == "Computers" &&
            users_it->second[1] == "Пользователи") {
            users_it->second[1] = "Компьютеры";
            migrated = true;
        }
        if (table_.at("shortcut_edit")[1] == "Изменить название на HOME") {
            table_.at("shortcut_edit")[1] = shortcut_edit_ru;
            migrated = true;
        }
        // Upgrade only the shipped strings, preserving per-language user edits.
        auto upgrade = [&](const char* key, const LangArray& previous, const LangArray& current) {
            auto& translations = table_.at(key);
            for (size_t i = 0; i < translations.size(); ++i) {
                if (translations[i] == previous[i]) {
                    translations[i] = current[i];
                    migrated = true;
                }
            }
        };
#include "core/i18n_legacy.inc"
        if (parsed && loaded_keys >= builtin_count && !migrated) {
            return true;
        }
    }
    return save(json_path);
}

void I18n::init_defaults() {
    auto add = [this](const char* key, LangArray arr) {
        key_order_.emplace_back(key);
        table_[key] = std::move(arr);
    };
#include "core/i18n_defaults.inc"
}

} // namespace switchlink
