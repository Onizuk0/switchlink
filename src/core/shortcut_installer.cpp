#include "core/shortcut_installer.hpp"
#include <switch.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>

extern "C" {
extern const unsigned char sl_shortcut_template[];
extern const size_t sl_shortcut_template_size;
extern u32 __nx_applet_exit_mode;
}

namespace switchlink {
namespace {

char g_source_path[1024]{};

uint64_t read_le(const unsigned char* p, int n) {
    uint64_t v = 0;
    for (int i = n - 1; i >= 0; --i) v = (v << 8) | p[i];
    return v;
}

void write_le(unsigned char* p, uint64_t v, int n) {
    for (int i = 0; i < n; ++i) { p[i] = static_cast<unsigned char>(v); v >>= 8; }
}

void wipe_mem(void* ptr, size_t size) {
    volatile unsigned char* p = static_cast<volatile unsigned char*>(ptr);
    while (size--) *p++ = 0;
}

bool seal_header(void* key, unsigned char* header) {
    Aes128XtsContext ctx;
    aes128XtsContextCreate(&ctx, key, static_cast<unsigned char*>(key) + 16, true);
    for (unsigned i = 0; i < 6; ++i) {
        aes128XtsContextResetSector(&ctx, i, true);
        aes128XtsEncrypt(&ctx, header + 512 * i, header + 512 * i, 512);
    }
    wipe_mem(&ctx, sizeof(ctx));
    return true;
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

struct PackageData {
    unsigned char* alloc = nullptr;
    unsigned char* data[3]{};
    size_t size[3]{};
    unsigned char hashes[3][32]{};
    unsigned char database[96]{};
    ~PackageData() { std::free(alloc); }
};

bool materialize_package(PackageData& p, unsigned char secret[32]) {
    const unsigned char* blob = sl_shortcut_template;
    const size_t total = sl_shortcut_template_size;
    if (total < 20 || std::memcmp(blob, "NSLFWD01", 8) != 0) return false;
    size_t pos = 20;
    const int types[3] = {0, 2, 1};
    for (int i = 0; i < 3; ++i) {
        size_t n = read_le(blob + 8 + 4 * i, 4);
        if (n < 0xc00 || pos + n > total) return false;
        const unsigned char* h = blob + pos;
        if (std::memcmp(h + 0x200, "NCA3", 4) != 0 || h[0x205] != types[i] ||
            read_le(h + 0x210, 8) != ShortcutInstaller::kProgramId) return false;
        p.size[i] = n;
        pos += n;
    }
    p.alloc = static_cast<unsigned char*>(std::malloc(total));
    if (!p.alloc) return false;
    std::memcpy(p.alloc, blob, total);
    pos = 20;
    for (int i = 0; i < 3; ++i) { p.data[i] = p.alloc + pos; pos += p.size[i]; }

    unsigned char* meta = p.data[2];
    unsigned char* fs = meta + 0x400;
    unsigned char* sb = fs + 8;
    uint64_t section = read_le(meta + 0x240, 4) * 512;
    uint64_t table = read_le(sb + 0x28, 8), table_size = read_le(sb + 0x30, 8);
    uint64_t offset = read_le(sb + 0x38, 8), length = read_le(sb + 0x40, 8);
    uint64_t block = read_le(sb + 0x20, 4);
    unsigned char* pfs = meta + section + offset;
    uint64_t d_off = 40 + read_le(pfs + 8, 4) + read_le(pfs + 16, 8);
    unsigned char* cnmt = pfs + d_off;

    const int content_types[3] = {1, 3, 0};
    for (int i = 0; i < 2; ++i) {
        seal_header(secret, p.data[i]);
        sha256CalculateHash(p.hashes[i], p.data[i], p.size[i]);
        unsigned char* rec = cnmt + 48 + 56 * i;
        std::memcpy(rec, p.hashes[i], 32);
        std::memcpy(rec + 32, p.hashes[i], 16);
        write_le(rec + 48, p.size[i], 6);
        rec[54] = content_types[i];
        rec[55] = 0;
    }
    sha256CalculateHash(cnmt + 160, cnmt, 160);
    for (uint64_t off = 0, i = 0; off < length; off += block, ++i) {
        sha256CalculateHash(meta + section + table + i * 32, pfs + off,
                            (length - off < block) ? (length - off) : block);
    }
    sha256CalculateHash(sb, meta + section + table, table_size);
    sha256CalculateHash(meta + 0x280, fs, 512);
    std::memcpy(p.database + 8, cnmt + 32, 16);
    seal_header(secret, meta);
    sha256CalculateHash(p.hashes[2], meta, p.size[2]);
    write_le(p.database, 16, 2);
    write_le(p.database + 2, 3, 2);
    for (int i = 0; i < 3; ++i) {
        int index = (i + 2) % 3;
        unsigned char* info = p.database + 24 + i * 24;
        std::memcpy(info, p.hashes[index], 16);
        write_le(info + 16, p.size[index], 6);
        info[22] = content_types[index];
    }
    return true;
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
    u64 pid = 0;
    if (R_SUCCEEDED(svcGetInfo(&pid, InfoType_ProgramId, CUR_PROCESS_HANDLE, 0)) && pid == kProgramId) {
        __nx_applet_exit_mode = 1;
    }
    if (argc > 0 && argv && argv[0] && std::strncmp(argv[0], "sdmc:/", 6) == 0 &&
        std::strlen(argv[0]) < sizeof(g_source_path)) {
        std::strcpy(g_source_path, argv[0]);
    } else {
        std::strcpy(g_source_path, kTargetNroPath);
    }
}

bool ShortcutInstaller::is_installed() {
    if (R_FAILED(nsInitialize())) return false;
    bool exists = false;
    nsIsAnyApplicationEntityInstalled(kProgramId, &exists);
    nsExit();
    return exists;
}

ShortcutResult ShortcutInstaller::install(std::string& out_detail) {
    out_detail.clear();
    // Always overwrite NCA records so pressing [-] refreshes the HOME Menu icon
    if (!ensure_target_nro()) return ShortcutResult::NroMissing;
    u64 cur_pid = 0;
    svcGetInfo(&cur_pid, InfoType_ProgramId, CUR_PROCESS_HANDLE, 0);
    if (cur_pid == kProgramId) return ShortcutResult::AlreadyExists;
    if (cur_pid != 0x010053574c4b1000ULL && R_SUCCEEDED(nsInitialize())) {
        nsDeleteApplicationCompletely(0x010053574c4b1000ULL);
        nsExit();
    }
    if (cur_pid != kProgramId && is_installed() && R_SUCCEEDED(nsInitialize())) {
        nsDeleteApplicationCompletely(kProgramId);
        nsExit();
    }

    unsigned char secret[32]{};
    Result rc = derive_header_key(secret);
    if (R_FAILED(rc)) { out_detail = "SPL key error"; return ShortcutResult::Failed; }

    PackageData pkg;
    const bool mat_ok = materialize_package(pkg, secret);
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
        bool ok = true;
        for (int i = 0; i < 3 && ok; ++i) {
            NcmContentId cid{};
            std::memcpy(&cid, pkg.hashes[i], 16);
            NcmPlaceHolderId ph{};
            ncmContentStorageDelete(&storage, &cid);
            if (R_FAILED(ncmContentStorageGeneratePlaceHolderId(&storage, &ph)) ||
                R_FAILED(ncmContentStorageCreatePlaceHolder(&storage, &cid, &ph, pkg.size[i]))) {
                ok = false; break;
            }
            for (size_t off = 0; off < pkg.size[i]; off += 0x10000) {
                size_t chunk = std::min<size_t>(0x10000, pkg.size[i] - off);
                if (R_FAILED(ncmContentStorageWritePlaceHolder(&storage, &ph, off, pkg.data[i] + off, chunk))) {
                    ok = false; break;
                }
            }
            if (ok && R_FAILED(ncmContentStorageRegister(&storage, &cid, &ph))) ok = false;
            if (!ok) ncmContentStorageDeletePlaceHolder(&storage, &ph);
        }
        NcmContentMetaKey key{kProgramId, 0, NcmContentMetaType_Application, 0, {0}};
        if (ok && R_SUCCEEDED(ncmContentMetaDatabaseSet(&db, &key, pkg.database, sizeof(pkg.database))) &&
            R_SUCCEEDED(ncmContentMetaDatabaseCommit(&db))) {
            struct { NcmContentMetaKey k; u8 storage; u8 pad[7]; } rec = {key, NcmStorageId_SdCard, {0}};
            struct { u8 ev; u8 pad[7]; u64 id; } in = {3, {0}, kProgramId};
            rc = serviceDispatchIn(&manager, 16, in,
                .buffer_attrs = {SfBufferAttr_HipcMapAlias | SfBufferAttr_In},
                .buffers = {{&rec, sizeof(rec)}});
            if (R_SUCCEEDED(rc)) res = ShortcutResult::Added;
        }
    }
    serviceClose(&manager);
    ncmContentMetaDatabaseClose(&db);
    ncmContentStorageClose(&storage);
    nsExit();
    ncmExit();
    return res;
}

} // namespace switchlink
