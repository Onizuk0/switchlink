#pragma once
#include <string>

namespace switchlink {

enum class ShortcutResult {
    Added,
    AlreadyExists,
    NroMissing,
    Failed
};

class ShortcutInstaller {
public:
    static constexpr uint64_t kProgramId = 0x010053574c4b2000ULL;
    static constexpr const char* kTargetNroPath = "sdmc:/switch/switchlink/switchlink.nro";

    static void init_source_path(int argc, char** argv);
    static bool is_installed();
    static ShortcutResult install(std::string& out_detail);
};

} // namespace switchlink
