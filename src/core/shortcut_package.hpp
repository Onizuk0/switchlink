#pragma once

#include "core/config.hpp"
#include <span>

namespace switchlink::shortcut {
using Bytes = std::vector<uint8_t>;

struct Package {
    Bytes content[3]; // program, control, metadata
    unsigned char hashes[3][32]{};
    unsigned char database[96]{};
};

using Seal = void (*)(void*, unsigned char*);
bool build_package(Package& package, const GameShortcut* game, std::span<const uint8_t> jpeg,
                   Seal seal, void* context);
} // namespace switchlink::shortcut
