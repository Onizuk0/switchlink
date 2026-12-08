#include "core/platform.hpp"

#include <filesystem>
#include <switch.h>

namespace switchlink {

bool Platform::init() {
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);

    SocketInitConfig cfg = *socketGetDefaultInitConfig();
    cfg.udp_rx_buf_size = 1024U * 1024U;
    if (R_FAILED(socketInitialize(&cfg))) {
        if (R_FAILED(socketInitializeDefault())) {
            return false;
        }
    }
    nifmInitialize(NifmServiceType_User);
    plInitialize(PlServiceType_User);
    romfsInit();
    appletSetWirelessPriorityMode(AppletWirelessPriorityMode_OptimizedForWlan);
    appletSetAutoSleepDisabled(true);
    return true;
}

void Platform::shutdown() {
    appletSetAutoSleepDisabled(false);
    romfsExit();
    plExit();
    nifmExit();
    socketExit();
}

std::string Platform::data_dir() {
    return "sdmc:/switch/switchlink";
}

std::string Platform::config_path() {
    return (std::filesystem::path(data_dir()) / "config.ini").string();
}

std::string Platform::log_path() {
    return (std::filesystem::path(data_dir()) / "switchlink.log").string();
}

std::string Platform::lang_path() {
    return (std::filesystem::path(data_dir()) / "lang.json").string();
}

const char* Platform::name() {
    return "Nintendo Switch";
}

} // namespace switchlink
