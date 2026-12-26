#pragma once
#include "core/config.hpp"
#include <string_view>

namespace switchlink::shortcut {
inline constexpr int title_limit = 35;
// Strict validation for keyboard input. The Steam title can be longer, or contain
// unsupported characters, so the quick action builds a safe default separately.
bool valid_title(std::string_view text);
std::string default_title(const RecentGame& game);
std::optional<IconBackground> parse_hex(std::string_view text);
std::string hex(IconBackground color);
bool image_path(std::string_view path);
} // namespace switchlink::shortcut
