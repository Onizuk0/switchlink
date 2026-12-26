#include "core/shortcut_installer.hpp"
#include "core/shortcut_package.hpp"
#include <switch.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstddef>
#include <memory>
#include <sys/stat.h>
#include <unistd.h>

extern "C" {
extern u32 __nx_applet_exit_mode;
}

namespace switchlink {
namespace {

char g_source_path[1024]{};

void wipe_mem(void* ptr, size_t size) {
    volatile unsigned char* p = static_cast<volatile unsigned char*>(ptr);
    while (size--) *p++ = 0;
}

void seal_header(void* key, unsigned char* header) {
    Aes128XtsContext ctx;
    aes128XtsContextCreate(&ctx, key, static_cast<unsigned char*>(key) + 16, true);
    for (unsigned i = 0; i < 6; ++i) {
        aes128XtsContextResetSector(&ctx, i, true);
        aes128XtsEncrypt(&ctx, header + 512 * i, header + 512 * i, 512);
    }
    wipe_mem(&ctx, sizeof(ctx));
}

Result derive_header_key(unsigned char key[32]) {
    static const unsigned char source[16] = {
        0x1f, 0x12, 0x91, 0x3a, 0x4a, 0xcb, 0xf0, 0x0d,
        0x4c, 0xde, 0x3a, 0xf6, 0xd5, 0x23, 0x88, 0x2a
    };
    static const unsigned char wrapped[32] = {
        0x5a, 0x3e, 0xd8, 0x4f, 0xde, 0xc0, 0xd8, 0x26,
        0x31, 0xf7, 0xe2, 0x5d, 0x19, 0x7b, 0xf5, 0xd0,
        0x1c, 0x9b, 0x7b, 0xfa, 0xf6, 0x28, 0x18, 0x3d,
        0x71, 0xf6, 0x4d, 0x73, 0xf1, 0x50, 0xb9, 0xd2
    };
    unsigned char kek[16]{};
    Result rc = splCryptoInitialize();
    if (R_FAILED(rc)) return rc;
    rc = splCryptoGenerateAesKek(source, 0, 0, kek);
    if (R_SUCCEEDED(rc)) rc = splCryptoGenerateAesKey(kek, wrapped, key);
    if (R_SUCCEEDED(rc)) rc = splCryptoGenerateAesKey(kek, wrapped + 16, key + 16);
    wipe_mem(kek, sizeof(kek));
    splCryptoExit();
    return rc;
}

bool ensure_target_nro() {
    struct stat st{};
    if (stat(ShortcutInstaller::kTargetNroPath, &st) == 0 && st.st_size > 128) return true;
    if (!g_source_path[0]) return false;
    FILE* in = std::fopen(g_source_path, "rb");
    if (!in) return false;
    mkdir("sdmc:/switch", 0777);
    mkdir("sdmc:/switch/switchlink", 0777);
    FILE* out = std::fopen(ShortcutInstaller::kTargetNroPath, "wb");
    if (!out) { std::fclose(in); return false; }
    unsigned char buf[65536];
    size_t n = 0;
    bool ok = true;
    while ((n = std::fread(buf, 1, sizeof(buf), in)) > 0) {
        if (std::fwrite(buf, 1, n, out) != n) { ok = false; break; }
    }
    std::fclose(in);
    std::fclose(out);
    return ok;
}

} // namespace

void ShortcutInstaller::init_source_path(int argc, char** argv) {
    const auto pid = running_id();
    if (pid == kProgramId || GameShortcut::valid_id(pid)) {
        __nx_applet_exit_mode = 1;
    }
    if (argc > 0 && argv && argv[0] && std::strncmp(argv[0], "sdmc:/", 6) == 0 &&
        std::strlen(argv[0]) < sizeof(g_source_path)) {
        std::strcpy(g_source_path, argv[0]);
    } else {
        std::strcpy(g_source_path, kTargetNroPath);
    }
}

uint64_t ShortcutInstaller::running_id() {
    u64 id = 0;
    return R_SUCCEEDED(svcGetInfo(&id, InfoType_ProgramId, CUR_PROCESS_HANDLE, 0)) ? id : 0;
}

uint64_t ShortcutInstaller::free_id(const AppConfig& config, const RecentGame& game) {
    if (!game.host_client_id || !game.game_id || R_FAILED(nsInitialize())) return 0;
    uint64_t value = game.host_client_id;
    value ^= game.game_id + (value << 6) + (value >> 2);
    value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9ULL;
    value = (value ^ (value >> 27)) * 0x94d049bb133111ebULL;
    uint64_t result = 0;
    for (unsigned i = 0; i < 256; ++i) {
        const uint64_t candidate = GameShortcut::prefix | (((value + i) << 13) & GameShortcut::slots);
        if (config.shortcut_by_id(candidate)) continue;
        bool exists = true;
        if (R_FAILED(nsIsAnyApplicationEntityInstalled(candidate, &exists))) break;
        if (!exists && candidate != running_id()) { result = candidate; break; }
    }
    nsExit();
    return result;
}

bool ShortcutInstaller::is_installed(uint64_t id) {
    if (R_FAILED(nsInitialize())) return false;
    bool exists = false;
    nsIsAnyApplicationEntityInstalled(id, &exists);
    nsExit();
    return exists;
}

// Check the control image on the SD card separately from the system's cached copy.
static std::string check_control_icon(uint64_t id, NsApplicationControlSource source,
                                      std::span<const uint8_t> jpeg) {
    auto control = std::make_unique<NsApplicationControlData>();
    u64 size = 0;
    const Result rc = nsGetApplicationControlData(source, id, control.get(), sizeof(*control), &size);
    if (R_FAILED(rc)) return "error:" + std::to_string(rc);
    if (size < offsetof(NsApplicationControlData, icon) + jpeg.size() ||
        jpeg.size() > sizeof(control->icon)) return "wrong-size:" + std::to_string(size);
    return std::equal(jpeg.begin(), jpeg.end(), control->icon) ? "match" : "different";
}

static void refresh_control_cache(Service& manager, uint64_t id, std::span<const uint8_t> jpeg,
                                  std::string& detail, bool invalidate_before = false) {
    if (invalidate_before) {
        detail += " cacheBefore=" + std::to_string(serviceDispatchIn(&manager, 404, id));
        return;
    }
    // A deleted HOME entry can leave cached control data behind for the same ID.
    const Result invalidated = serviceDispatchIn(&manager, 404, id);
    detail += " cacheInvalidate=" + std::to_string(invalidated);
    if (jpeg.empty()) return;
    detail += " storageIcon=" + check_control_icon(id, NsApplicationControlSource_StorageOnly, jpeg);
    detail += " homeIcon=" + check_control_icon(id, NsApplicationControlSource_Storage, jpeg);
}

ShortcutResult ShortcutInstaller::refresh_icon_cache(uint64_t id, std::string& detail) {
    if (!GameShortcut::valid_id(id) || R_FAILED(nsInitialize())) return ShortcutResult::Failed;
    Service manager{};
    const Result rc = nsGetApplicationManagerInterface(&manager);
    if (R_SUCCEEDED(rc)) refresh_control_cache(manager, id, {}, detail);
    serviceClose(&manager);
    nsExit();
    return R_SUCCEEDED(rc) ? ShortcutResult::AlreadyExists : ShortcutResult::Failed;
}

static ShortcutResult register_package(const GameShortcut* game, std::span<const uint8_t> jpeg,
                                       bool refresh, std::string& out_detail) {
    const uint64_t id = game ? game->program_id : ShortcutInstaller::kProgramId;
    unsigned char secret[32]{};
    Result rc = derive_header_key(secret);
    if (R_FAILED(rc)) { out_detail = "SPL key error"; return ShortcutResult::Failed; }

    shortcut::Package pkg;
    const bool mat_ok = shortcut::build_package(pkg, game, jpeg, seal_header, secret);
    wipe_mem(secret, sizeof(secret));
    if (!mat_ok) { out_detail = "Package error"; return ShortcutResult::Failed; }

    if (R_FAILED(ncmInitialize())) return ShortcutResult::Failed;
    if (R_FAILED(nsInitialize())) { ncmExit(); return ShortcutResult::Failed; }

    NcmContentStorage storage{};
    NcmContentMetaDatabase db{};
    Service manager{};
    ShortcutResult res = ShortcutResult::Failed;

    if (R_SUCCEEDED(ncmOpenContentStorage(&storage, NcmStorageId_SdCard)) &&
        R_SUCCEEDED(ncmOpenContentMetaDatabase(&db, NcmStorageId_SdCard)) &&
        R_SUCCEEDED(nsGetApplicationManagerInterface(&manager))) {
        NcmContentMetaKey key{id, 0, NcmContentMetaType_Application, 0, {0}};
        bool existing = false, installed = false;
        bool ok = R_SUCCEEDED(ncmContentMetaDatabaseHas(&db, &existing, &key)) &&
                  R_SUCCEEDED(nsIsAnyApplicationEntityInstalled(id, &installed));
        u8 previous[sizeof(pkg.database)]{};
        u64 previous_size = 0;
        if (game && (refresh != installed || refresh != existing)) ok = false;
        if (ok && existing) {
            // Only update this forwarder's exact program. Never uninstall a title to refresh art.
            ok = R_SUCCEEDED(ncmContentMetaDatabaseGet(&db, &key, &previous_size, previous, sizeof(previous))) &&
                 previous_size == sizeof(previous) &&
                 std::memcmp(previous + 48, pkg.hashes[0], 16) == 0;
        }
        if (!ok) out_detail = "Missing or conflicting HOME entry";
        // Compare the full control record too: a title-only edit keeps the JPEG identical.
        if (ok && game && refresh && !jpeg.empty() &&
            std::memcmp(previous + 72, pkg.hashes[1], 16) == 0 &&
            check_control_icon(id, NsApplicationControlSource_StorageOnly, jpeg) == "match") {
            refresh_control_cache(manager, id, jpeg, out_detail);
            res = ShortcutResult::AlreadyExists;
            ok = false; // Do not rewrite identical control content.
        }
        bool created[3]{};
        for (int i = 0; i < 3 && ok; ++i) {
            NcmContentId cid{};
            std::memcpy(&cid, pkg.hashes[i], 16);
            NcmPlaceHolderId ph{};
            bool present = false;
            if (R_FAILED(ncmContentStorageHas(&storage, &present, &cid))) { ok = false; break; }
            if (present) continue;
            if (R_FAILED(ncmContentStorageGeneratePlaceHolderId(&storage, &ph)) ||
                R_FAILED(ncmContentStorageCreatePlaceHolder(&storage, &cid, &ph, pkg.content[i].size()))) {
                ok = false; break;
            }
            for (size_t off = 0; off < pkg.content[i].size(); off += 0x10000) {
                size_t chunk = std::min<size_t>(0x10000, pkg.content[i].size() - off);
                if (R_FAILED(ncmContentStorageWritePlaceHolder(&storage, &ph, off, pkg.content[i].data() + off, chunk))) {
                    ok = false; break;
                }
            }
            if (ok && R_FAILED(ncmContentStorageRegister(&storage, &cid, &ph))) ok = false;
            created[i] = ok;
            if (!ok) ncmContentStorageDeletePlaceHolder(&storage, &ph);
        }

        if (ok && R_SUCCEEDED(ncmContentMetaDatabaseSet(&db, &key, pkg.database, sizeof(pkg.database))) &&
            R_SUCCEEDED(ncmContentMetaDatabaseCommit(&db))) {
            struct { NcmContentMetaKey k; u8 storage; u8 pad[7]; } rec = {key, NcmStorageId_SdCard, {0}};
            struct { u8 ev; u8 pad[7]; u64 id; } in = {3, {0}, id};
            refresh_control_cache(manager, id, {}, out_detail, true);
            rc = serviceDispatchIn(&manager, 16, in,
                .buffer_attrs = {SfBufferAttr_HipcMapAlias | SfBufferAttr_In},
                .buffers = {{&rec, sizeof(rec)}});
            if (R_SUCCEEDED(rc)) {
                refresh_control_cache(manager, id, jpeg, out_detail);
                res = ShortcutResult::Added;
            } else {
                out_detail = "HOME registration: " + std::to_string(rc);
            }
        }
        if (res == ShortcutResult::Added && existing) {
            // Only old control and metadata can have changed. Program stays in place.
            for (int offset : {24, 72}) {
                NcmContentId old{};
                std::memcpy(&old, previous + offset, 16);
                if (std::memcmp(previous + offset, pkg.database + offset, 16))
                    ncmContentStorageDelete(&storage, &old);
            }
        } else if (res != ShortcutResult::Added && res != ShortcutResult::AlreadyExists) {
            bool restored = !ok;
            if (ok) {
                const Result undo = existing ? ncmContentMetaDatabaseSet(&db, &key, previous, sizeof(previous))
                                             : ncmContentMetaDatabaseRemove(&db, &key);
                restored = R_SUCCEEDED(undo) && R_SUCCEEDED(ncmContentMetaDatabaseCommit(&db));
            }
            if (restored) for (int i = 0; i < 3; ++i) {
                if (!created[i]) continue;
                NcmContentId cid{};
                std::memcpy(&cid, pkg.hashes[i], 16);
                ncmContentStorageDelete(&storage, &cid);
            }
        }
    }
    serviceClose(&manager);
    ncmContentMetaDatabaseClose(&db);
    ncmContentStorageClose(&storage);
    nsExit();
    ncmExit();
    return res;
}

ShortcutResult ShortcutInstaller::install_game(const GameShortcut& game, std::span<const uint8_t> jpeg,
                                                bool refresh, std::string& detail) {
    if (!GameShortcut::valid_id(game.program_id) || !game.game.game_id || !game.game.host_client_id)
        return ShortcutResult::Failed;
    if (!ensure_target_nro()) return ShortcutResult::NroMissing;
    return register_package(&game, jpeg, refresh, detail);
}

ShortcutResult ShortcutInstaller::install(std::string& out_detail) {
    out_detail.clear();
    // Refresh an existing entry in place, just like a game shortcut.
    if (!ensure_target_nro()) return ShortcutResult::NroMissing;
    u64 cur_pid = 0;
    svcGetInfo(&cur_pid, InfoType_ProgramId, CUR_PROCESS_HANDLE, 0);
    if (cur_pid == kProgramId) return ShortcutResult::AlreadyExists;
    if (cur_pid != 0x010053574c4b1000ULL && R_SUCCEEDED(nsInitialize())) {
        nsDeleteApplicationCompletely(0x010053574c4b1000ULL);
        nsExit();
    }
    return register_package(nullptr, {}, false, out_detail);
}

} // namespace switchlink
