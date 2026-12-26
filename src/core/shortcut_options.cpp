#include "core/shortcut_options.hpp"
#include <algorithm>
#include <cstdio>

namespace switchlink::shortcut {
namespace {
struct Range { uint32_t first, last; };
#include "shortcut_characters.inc"

template<size_t N>
bool contains(const Range (&ranges)[N], uint32_t cp) {
    const auto it = std::lower_bound(std::begin(ranges), std::end(ranges), cp,
        [](const Range& r, uint32_t c) { return r.last < c; });
    return it != std::end(ranges) && it->first <= cp;
}

// Consume one scalar. Reject truncated sequences, overlong forms and surrogates.
uint32_t next(std::string_view& input) {
    const auto head = uint8_t(input.front());
    input.remove_prefix(1);
    if (head < 128) return head;
    if (head < 0xc2 || head > 0xf4) return 0;
    const int count = head < 0xe0 ? 1 : head < 0xf0 ? 2 : 3;
    uint32_t value = head & (0x3f >> count);
    for (int i = 0; i < count; ++i) {
        if (input.empty() || (uint8_t(input.front()) & 0xc0) != 0x80) return 0;
        value = (value << 6) | (uint8_t(input.front()) & 63);
        input.remove_prefix(1);
    }
    if ((count == 2 && value < 0x800) || (count == 3 && value < 0x10000) ||
        (value >= 0xd800 && value <= 0xdfff) || value > 0x10ffff) return 0;
    return value;
}

std::string clean(std::string_view input) {
    std::string out;
    bool has_text = false, can_combine = false;
    int count = 0;
    while (!input.empty() && count < title_limit) {
        const auto before = input;
        const auto cp = next(input);
        const bool letter = contains(title_letters, cp);
        const bool mark = can_combine && contains(title_marks, cp);
        const bool punctuation = cp < 128 && std::string_view(" !\"#$%&'()+,-./:;=?@[]_~").find(char(cp)) != std::string_view::npos;
        const bool typographic = (cp >= 0x2010 && cp <= 0x2015) || (cp >= 0x2018 && cp <= 0x201f) ||
            cp == 0x2026 || cp == 0xb7 || cp == 0x2122 || cp == 0xae || cp == 0xa9 ||
            cp == 0x3001 || cp == 0x3002 || cp == 0x30fb || cp == 0xff01 || cp == 0xff1a || cp == 0xff1f;
        if (!letter && !mark && !punctuation && !typographic) continue;
        if (cp == ' ' && out.empty()) continue;
        can_combine = letter || mark;
        has_text |= letter;
        out.append(before.substr(0, before.size() - input.size()));
        ++count;
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return has_text ? out : std::string{};
}
} // namespace

bool valid_title(std::string_view text) {
    return !text.empty() && text.size() <= title_limit * 4 && clean(text) == text;
}

std::string default_title(const RecentGame& game) {
    auto title = clean(game.title);
    return title.empty() ? "Steam " + std::to_string(game.game_id) : title;
}

std::optional<IconBackground> parse_hex(std::string_view text) {
    if (text.starts_with('#')) text.remove_prefix(1);
    if (text.size() != 6) return {};
    uint32_t value = 0;
    for (char c : text) {
        value <<= 4;
        if (c >= '0' && c <= '9') value |= c - '0';
        else if (c >= 'A' && c <= 'F') value |= c - 'A' + 10;
        else if (c >= 'a' && c <= 'f') value |= c - 'a' + 10;
        else return {};
    }
    return IconBackground(value);
}

std::string hex(IconBackground color) {
    char buf[8];
    std::snprintf(buf, sizeof(buf), "#%06X", unsigned(color) & 0xffffffu);
    return buf;
}

bool image_path(std::string_view path) {
    if (!path.starts_with("sdmc:/") || path.size() > 768 || path.find("/../") != path.npos ||
        path.find_first_of("\r\n\\:", 6) != path.npos || path.find('\0') != path.npos) return false;
    const auto dot = path.rfind('.');
    if (dot == path.npos || path.size() - dot > 5) return false;
    std::string ext(path.substr(dot));
    for (auto& c : ext) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    return ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".ico";
}
} // namespace switchlink::shortcut
