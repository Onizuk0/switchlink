#pragma once

#include <string>

namespace switchlink {

class Platform {
public:
    static bool init();
    static void close_romfs();
    static void shutdown();

    static std::string data_dir();
    static std::string config_path();
    static std::string log_path();
    static std::string lang_path();
    static const char* name();
};

} // namespace switchlink
