#pragma once

#include <charconv>
#include <compare>
#include <optional>
#include <string>
#include <string_view>

namespace switchlink::updater_detail {

enum class Channel { Alpha, Beta, Stable };

struct Version {
    unsigned major{}, minor{}, patch{};
    Channel channel = Channel::Stable;
    auto operator<=>(const Version&) const = default;

    std::string label() const {
        return "v" + std::to_string(major) + "." + std::to_string(minor) + "." +
               std::to_string(patch) + (channel == Channel::Alpha ? "-alpha" :
                                        channel == Channel::Beta ? "-beta" : "");
    }
};

// Accept the unprefixed numbers used by older NACP versions.
inline bool parse_version(std::string_view text, Version& version) {
    if (text.starts_with('v')) text.remove_prefix(1);
    Version parsed;
    for (unsigned* part : {&parsed.major, &parsed.minor, &parsed.patch}) {
        if (text.empty()) return false;
        const auto result = std::from_chars(text.data(), text.data() + text.size(), *part);
        if (result.ec != std::errc{} || result.ptr - text.data() > 4) return false;
        text.remove_prefix(result.ptr - text.data());
        if (part != &parsed.patch) {
            if (!text.starts_with('.')) return false;
            text.remove_prefix(1);
        }
    }
    if (text == "-alpha") parsed.channel = Channel::Alpha;
    else if (text == "-beta") parsed.channel = Channel::Beta;
    else if (!text.empty()) return false;
    version = parsed;
    return true;
}

struct Release {
    Version version;
    std::string tag;
    bool needs_confirmation() const { return version.channel != Channel::Stable; }
};

// Read only top-level release metadata and asset names. Keep strings as views
// into the bounded response, so release notes cannot masquerade as fields.
class ReleaseList {
public:
    explicit ReleaseList(std::string_view json) : input_(json) {}

    std::optional<Release> latest() {
        std::optional<Release> best;
        if (!array([&] { return release(best); })) return {};
        whitespace();
        return input_.empty() ? best : std::nullopt;
    }

private:
    std::string_view input_;

    void whitespace() {
        while (!input_.empty() && std::string_view(" \t\r\n").find(input_.front()) != input_.npos)
            input_.remove_prefix(1);
    }
    bool take(char c) {
        whitespace();
        if (!input_.starts_with(c)) return false;
        input_.remove_prefix(1);
        return true;
    }
    bool string(std::string_view& value) {
        if (!take('"')) return false;
        for (size_t i = 0; i < input_.size(); ++i) {
            if (input_[i] == '\\') { ++i; continue; }
            if (input_[i] != '"') continue;
            value = input_.substr(0, i);
            input_.remove_prefix(i + 1);
            return true;
        }
        return false;
    }
    bool boolean(bool& value) {
        whitespace();
        if (input_.starts_with("true")) value = true;
        else if (input_.starts_with("false")) value = false;
        else return false;
        input_.remove_prefix(value ? 4 : 5);
        return true;
    }
    template<class Read>
    bool array(Read read) {
        if (!take('[')) return false;
        if (take(']')) return true;
        do {
            if (!read()) return false;
        } while (take(','));
        return take(']');
    }
    template<class Read>
    bool object(Read read) {
        if (!take('{')) return false;
        if (take('}')) return true;
        do {
            std::string_view key;
            if (!string(key) || !take(':') || !read(key)) return false;
        } while (take(','));
        return take('}');
    }
    bool skip(unsigned depth = 0) {
        whitespace();
        if (input_.empty() || depth > 16) return false;
        if (input_.front() == '{') return object([&](auto) { return skip(depth + 1); });
        if (input_.front() == '[') return array([&] { return skip(depth + 1); });
        std::string_view ignored;
        if (input_.front() == '"') return string(ignored);
        const auto end = input_.find_first_of(",]} \r\n\t");
        if (!end || end == input_.npos) return false;
        input_.remove_prefix(end);
        return true;
    }
    bool release(std::optional<Release>& best) {
        std::string_view tag, title;
        bool draft = true, preview = false, has_nro = false;
        if (!object([&](std::string_view key) {
            if (key == "tag_name") return string(tag);
            if (key == "draft") return boolean(draft);
            if (key == "prerelease") return boolean(preview);
            if (key == "name") {
                whitespace();
                return input_.starts_with('"') ? string(title) : skip();
            }
            if (key != "assets") return skip();
            return array([&] {
                std::string_view name, state;
                if (!object([&](std::string_view field) {
                    if (field == "name") return string(name);
                    if (field == "state") return string(state);
                    return skip();
                })) return false;
                if (name == "switchlink.nro" && state == "uploaded") has_nro = true;
                return true;
            });
        })) return false;

        Version version;
        if (draft || !has_nro || !parse_version(tag, version)) return true;
        // Also support a numeric tag with a channel in the release title.
        if (version.channel == Channel::Stable) {
            if (title.starts_with("SwitchLink ")) title.remove_prefix(11);
            Version named;
            if (parse_version(title, named) && named.major == version.major &&
                named.minor == version.minor && named.patch == version.patch)
                version.channel = named.channel;
            if (preview && version.channel == Channel::Stable) return true;
        }
        if (!best || version > best->version) best = Release{version, std::string(tag)};
        return true;
    }
};

} // namespace switchlink::updater_detail
