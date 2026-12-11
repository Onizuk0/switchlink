#pragma once

#include <array>
#include <atomic>
#include <string>
#include <unordered_map>
#include <vector>

namespace switchlink {

enum class FontScript {
    Standard = 0,          // PlSharedFontType_Standard (EN, RU, ES, DE, PT, JA)
    ChineseSimplified = 1, // PlSharedFontType_ChineseSimplified (ZH)
    Korean = 2             // PlSharedFontType_KO (KO)
};

class I18n {
public:
    static constexpr int kLangCount = 8;
    using LangArray = std::array<std::string, kLangCount>;

    I18n();

    // Loads sdmc:/switch/switchlink/lang.json if present (merges over built-in defaults)
    // and writes out the complete lang.json if missing or outdated.
    bool load_or_create(const std::string& json_path);
    bool save(const std::string& json_path) const;

    void set_language(int index);
    int language() const { return lang_index_; }

    const std::string& tr(const std::string& key) const;
    std::string operator()(const std::string& key) const { return tr(key); }

    static const char* language_native_name(int index);
    static const char* language_code(int index);
    static FontScript font_script_for_language(int index);
    FontScript active_font_script() const { return font_script_for_language(lang_index_); }

private:
    void init_defaults();
    bool parse_json(const std::string& content, size_t& out_keys_loaded);
    static std::string escape_json(const std::string& s);

    std::atomic<int> lang_index_ = 1; // Default: Русский (1)
    std::vector<std::string> key_order_;
    std::unordered_map<std::string, LangArray> table_;
};

} // namespace switchlink
