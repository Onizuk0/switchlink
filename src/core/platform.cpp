#include "core/platform.hpp"

#include <curl/curl.h>
#include <filesystem>
#include <switch.h>

namespace switchlink {

namespace {
bool curl_initialized = false;
bool romfs_initialized = false;
}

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
    curl_initialized = curl_global_init(CURL_GLOBAL_DEFAULT) == CURLE_OK;
    plInitialize(PlServiceType_User);
    romfs_initialized = R_SUCCEEDED(romfsInit());
    appletSetWirelessPriorityMode(AppletWirelessPriorityMode_OptimizedForWlan);
    appletSetAutoSleepDisabled(true);
    return true;
}

void Platform::close_romfs() {
    if (romfs_initialized) {
        romfsExit();
        romfs_initialized = false;
    }
}

void Platform::shutdown() {
    appletSetAutoSleepDisabled(false);
    close_romfs();
    plExit();
    if (curl_initialized) {
        curl_global_cleanup();
        curl_initialized = false;
    }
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
