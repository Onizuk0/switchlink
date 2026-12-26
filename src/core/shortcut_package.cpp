#include "core/shortcut_package.hpp"
#include "core/shortcut_installer.hpp"
#include "core/shortcut_options.hpp"

#include <cstdio>
#include <cstring>
#ifdef __SWITCH__
#include <switch.h>
#else
#include <mbedtls/sha256.h>
#endif

extern "C" {
extern const unsigned char sl_shortcut_template[];
extern const size_t sl_shortcut_template_size;
}

namespace switchlink::shortcut {
namespace {
uint64_t read_le(const unsigned char* p, int n) {
    uint64_t v = 0;
    for (int i = n - 1; i >= 0; --i) v = (v << 8) | p[i];
    return v;
}

void write_le(unsigned char* p, uint64_t v, int n) {
    for (int i = 0; i < n; ++i) { p[i] = static_cast<unsigned char>(v); v >>= 8; }
}

void digest(uint8_t* dest, const uint8_t* src, size_t len) {
#ifdef __SWITCH__
    sha256CalculateHash(dest, src, len);
#else
    mbedtls_sha256(src, len, dest, 0);
#endif
}

// Only the embedded NSLFWD01 layout is supported. Both PFS sections have
// a single data block, followed by a hash of their 32-byte hash table.
bool finish_pfs(Bytes& content) {
    auto* h = content.data();
    auto* sb = h + 0x408;
    const auto size = read_le(sb + 0x40, 8);
    if (read_le(h + 0x240, 4) != 6 || read_le(sb + 0x28, 8) ||
        read_le(sb + 0x30, 8) != 32 || read_le(sb + 0x38, 8) != 512 ||
        size > content.size() - 0xe00 || size > read_le(sb + 0x20, 4) ||
        std::memcmp(h + 0xe00, "PFS0", 4)) return false;
    digest(h + 0xc00, h + 0xe00, size);
    digest(sb, h + 0xc00, 32);
    digest(h + 0x280, h + 0x400, 512);
    return true;
}

bool customize(Package& pkg, const GameShortcut& game, std::span<const uint8_t> icon) {
    const uint64_t id = game.program_id;
    if (!GameShortcut::valid_id(id) || !valid_title(game.game.title) || icon.size() > 0x20000) return false;
    auto& program = pkg.content[0];
    auto& control = pkg.content[1];
    auto* meta = pkg.content[2].data();
    if (std::memcmp(program.data() + 0x1190, "ACI0", 4) ||
        std::memcmp(program.data() + 0x10e0, "ACID", 4) ||
        std::memcmp(control.data() + 0x408, "IVFC", 4) ||
        std::memcmp(control.data() + 0x1ac98, "icon_AmericanEnglish.dat", 24) ||
        read_le(meta + 0xe68, 8) != ShortcutInstaller::kProgramId) return false;
    for (auto& content : pkg.content) write_le(content.data() + 0x210, id, 8);
    // NPDM minimum, maximum and actual program IDs.
    for (auto offset : {0x10f0, 0x10f8, 0x11a0}) write_le(program.data() + offset, id, 8);
    if (!finish_pfs(program)) return false;

    char hex[17];
    std::snprintf(hex, sizeof(hex), "%016llx", static_cast<unsigned long long>(id));
    std::memcpy(meta + 0xe34, hex, 16);
    write_le(meta + 0xe68, id, 8);
    write_le(meta + 0xe88, id + 0x800, 8);

    // Last RomFS file is the icon. Move the existing directory/hash tables
    // past the new file rather than fitting every JPEG into the original 7 KB.
    constexpr size_t rom = 0x14c00, nacp = rom + 0x200, image = nacp + 0x4000;
    constexpr size_t block = 0x4000;
    if (!icon.empty()) {
        const size_t tables = (image + icon.size() + 3) & ~size_t(3);
        const size_t end = tables + 0x94;
        const Bytes saved(control.begin() + 0x1ac1c, control.begin() + 0x1acb0);
        control.resize(image);
        control.resize((end + block - 1 - 0xc00) / block * block + 0xc00);
        std::memcpy(control.data() + image, icon.data(), icon.size());
        std::memcpy(control.data() + tables, saved.data(), saved.size());
        write_le(control.data() + tables + 0x6c, icon.size(), 8);
        for (int k : {8, 24, 40, 56}) {
            auto* ptr = control.data() + rom + k;
            write_le(ptr, read_le(ptr, 8) - 0x601c + tables - rom, 8);
        }
        write_le(control.data() + 0x418 + 5 * 24 + 8, end - rom, 8);
        write_le(control.data() + 0x208, control.size(), 8);
        write_le(control.data() + 0x244, control.size() / 512, 4);
    }
    auto* h = control.data();
    auto* data = h + nacp;
    const auto& name = game.game.title;
    size_t length = std::min<size_t>(name.size(), 0x1ff);
    while (length < name.size() && (static_cast<unsigned char>(name[length]) & 0xc0) == 0x80) --length;
    for (int lang = 0; lang < 16; ++lang) {
        auto* title = data + lang * 0x300;
        std::memset(title, 0, 0x200);
        std::memcpy(title, name.data(), length);
    }
    write_le(data + 0x3038, id, 8);
    write_le(data + 0x3070, id + 0x1000, 8);
    write_le(data + 0x3078, id, 8);
    for (int i = 0; i < 8; ++i) write_le(data + 0x30b0 + i * 8, id, 8);
    // A forwarder keeps its state on the SD card, no per-game user save.
    std::memset(data + 0x3080, 0, 16);
    for (size_t level = rom; level > 0xc00; level -= block) {
        size_t size = level == rom ? control.size() - rom : block;
        auto* parent = h + level - block;
        std::memset(parent, 0, block);
        for (size_t off = 0; off < size; off += block)
            digest(parent + 32 * (off / block), h + level + off, block);
    }
    digest(h + 0x4c8, h + 0xc00, block);
    digest(h + 0x280, h + 0x400, 512);
    return true;
}
} // namespace

bool build_package(Package& p, const GameShortcut* game, std::span<const uint8_t> jpeg,
                   Seal seal, void* context) {
    const auto* blob = sl_shortcut_template;
    const size_t total = sl_shortcut_template_size;
    if (total < 20 || std::memcmp(blob, "NSLFWD01", 8)) return false;
    size_t pos = 20;
    constexpr int types[] = {0, 2, 1};
    constexpr size_t sizes[] = {0xae00, 0x1cc00, 0x1000};
    for (int i = 0; i < 3; ++i) {
        const size_t n = read_le(blob + 8 + 4 * i, 4);
        if (n != sizes[i] || n > total - pos) return false;
        const auto* h = blob + pos;
        if (std::memcmp(h + 0x200, "NCA3", 4) || h[0x205] != types[i] ||
            read_le(h + 0x210, 8) != ShortcutInstaller::kProgramId) return false;
        p.content[i].assign(h, h + n);
        pos += n;
    }
    if (game && !customize(p, *game, jpeg)) return false;
    auto* cnmt = p.content[2].data() + 0xe68;
    constexpr int content_types[] = {1, 3, 0};
    for (int i = 0; i < 3; ++i) {
        auto& content = p.content[i];
        if (i == 2) {
            digest(cnmt + 160, cnmt, 160);
            if (!finish_pfs(content)) return false;
        }
        seal(context, content.data());
        digest(p.hashes[i], content.data(), content.size());
        if (i < 2) {
            auto* rec = cnmt + 48 + 56 * i;
            std::memcpy(rec, p.hashes[i], 32);
            std::memcpy(rec + 32, p.hashes[i], 16);
            write_le(rec + 48, content.size(), 6);
            rec[54] = content_types[i];
            rec[55] = 0;
        }
    }
    std::memcpy(p.database + 8, cnmt + 32, 16);
    write_le(p.database, 16, 2);
    write_le(p.database + 2, 3, 2);
    for (int i = 0; i < 3; ++i) {
        int index = (i + 2) % 3;
        unsigned char* info = p.database + 24 + i * 24;
        std::memcpy(info, p.hashes[index], 16);
        write_le(info + 16, p.content[index].size(), 6);
        info[22] = content_types[index];
    }
    return true;
}
} // namespace switchlink::shortcut
