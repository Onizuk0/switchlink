#pragma once
#include "core/config.hpp"
#include <span>

namespace switchlink {

enum class ShortcutResult {
    Added,
    AlreadyExists,
    NroMissing,
    IconUnavailable,
    Failed
};

class ShortcutInstaller {
public:
    static constexpr uint64_t kProgramId = 0x010053574c4b2000ULL;
    static constexpr const char* kTargetNroPath = "sdmc:/switch/switchlink/switchlink.nro";

    static void init_source_path(int argc, char** argv);
    static uint64_t running_id();
    static bool is_installed(uint64_t id = kProgramId);
    static uint64_t free_id(const AppConfig& config, const RecentGame& game);
    static ShortcutResult refresh_icon_cache(uint64_t id, std::string& detail);
    static ShortcutResult install_game(const GameShortcut& game, std::span<const uint8_t> jpeg,
                                       bool refresh, std::string& detail);
    static ShortcutResult install(std::string& out_detail);
};

} // namespace switchlink
