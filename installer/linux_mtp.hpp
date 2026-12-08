#pragma once
#include <libmtp.h>
#include <strings.h>
#include <unistd.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>

namespace sl_mtp {

inline std::mutex g_mtx;

inline int run_host_cmd(const std::string& cmd) {
    const char* orig = std::getenv("SL_ORIG_LD_LIBRARY_PATH");
    std::string full = (orig && *orig)
        ? (std::string("LD_LIBRARY_PATH=\"$SL_ORIG_LD_LIBRARY_PATH\" ") + cmd)
        : ("env -u LD_LIBRARY_PATH " + cmd);
    return std::system(full.c_str());
}

inline void ensure_init() {
    static bool inited = false;
    if (!inited) { LIBMTP_Init(); inited = true; }
}

inline LIBMTP_mtpdevice_t* open_switch(int want_bus, int want_dev) {
    ensure_init();
    for (int attempt = 0; attempt < 2; ++attempt) {
        LIBMTP_raw_device_t* raw = nullptr;
        int num = 0;
        if (LIBMTP_Detect_Raw_Devices(&raw, &num) == LIBMTP_ERROR_NONE && raw && num > 0) {
            int pick = -1;
            for (int i = 0; i < num; ++i) {
                if (raw[i].device_entry.vendor_id == 0x057e) {
                    pick = i;
                    if (static_cast<int>(raw[i].bus_location) == want_bus &&
                        static_cast<int>(raw[i].devnum) == want_dev) break;
                }
            }
            LIBMTP_mtpdevice_t* dev = (pick >= 0) ? LIBMTP_Open_Raw_Device_Uncached(&raw[pick]) : nullptr;
            std::free(raw);
            if (dev) return dev;
        } else if (raw) {
            std::free(raw);
        }
        if (attempt == 0) {
            run_host_cmd("killall -q kiod6 kiod5 kio_mtp gvfsd-mtp >/dev/null 2>&1");
            usleep(250000);
        }
    }
    return nullptr;
}

inline uint32_t find_child(LIBMTP_mtpdevice_t* dev, uint32_t sid, uint32_t parent, const char* name, bool folder, uint64_t* out_sz = nullptr) {
    uint32_t found = 0;
    LIBMTP_file_t* list = LIBMTP_Get_Files_And_Folders(dev, sid, parent);
    while (list) {
        LIBMTP_file_t* next = list->next;
        bool is_dir = (list->filetype == LIBMTP_FILETYPE_FOLDER);
        if (!found && is_dir == folder && list->filename && strcasecmp(list->filename, name) == 0) {
            found = list->item_id;
            if (out_sz) *out_sz = list->filesize;
        }
        LIBMTP_destroy_file_t(list);
        list = next;
    }
    return found;
}

inline bool find_sd_storage(LIBMTP_mtpdevice_t* dev, uint32_t& out_sid, std::string& out_name) {
    if (LIBMTP_Get_Storage(dev, LIBMTP_STORAGE_SORTBY_NOTSORTED) != 0) return false;
    uint32_t fb_sid = 0;
    std::string fb_name;
    for (LIBMTP_devicestorage_t* s = dev->storage; s; s = s->next) {
        std::string desc = s->StorageDescription ? s->StorageDescription : "";
        if (desc.find("install") != std::string::npos || desc.find("Install") != std::string::npos) continue;
        if (find_child(dev, s->id, LIBMTP_FILES_AND_FOLDERS_ROOT, "switch", true) ||
            find_child(dev, s->id, LIBMTP_FILES_AND_FOLDERS_ROOT, "atmosphere", true)) {
            out_sid = s->id; out_name = desc.empty() ? "SD Card" : desc; return true;
        }
        if (!fb_sid && (desc.find("SD Card") != std::string::npos || desc.find("External") != std::string::npos)) {
            fb_sid = s->id; fb_name = desc;
        }
    }
    if (fb_sid) { out_sid = fb_sid; out_name = fb_name; return true; }
    return false;
}

inline void delete_recursive(LIBMTP_mtpdevice_t* dev, uint32_t sid, uint32_t id, bool folder) {
    if (folder) {
        LIBMTP_file_t* list = LIBMTP_Get_Files_And_Folders(dev, sid, id);
        while (list) {
            LIBMTP_file_t* next = list->next;
            delete_recursive(dev, sid, list->item_id, list->filetype == LIBMTP_FILETYPE_FOLDER);
            LIBMTP_destroy_file_t(list);
            list = next;
        }
    }
    LIBMTP_Delete_Object(dev, id);
}

inline bool probe(int bus, int devnum, uint32_t& out_sid, std::string& out_label) {
    std::lock_guard<std::mutex> lk(g_mtx);
    LIBMTP_mtpdevice_t* dev = open_switch(bus, devnum);
    if (!dev) return false;
    std::string sname;
    bool ok = find_sd_storage(dev, out_sid, sname);
    LIBMTP_Release_Device(dev);
    if (ok) out_label = "MTP (DBI): " + sname;
    return ok;
}

inline bool exists_install(int bus, int devnum) {
    std::lock_guard<std::mutex> lk(g_mtx);
    LIBMTP_mtpdevice_t* dev = open_switch(bus, devnum);
    if (!dev) return false;
    uint32_t sid = 0; std::string sn;
    bool found = false;
    if (find_sd_storage(dev, sid, sn)) {
        uint32_t sw = find_child(dev, sid, LIBMTP_FILES_AND_FOLDERS_ROOT, "switch", true);
        if (sw) found = (find_child(dev, sid, sw, "switchlink", true) != 0);
    }
    LIBMTP_Release_Device(dev);
    return found;
}

inline bool install_nro(int bus, int devnum, const unsigned char* data, size_t size, bool clean, std::string& err) {
    std::filesystem::path tmp = "/tmp/switchlink_payload_" + std::to_string(getpid()) + ".nro";
    {
        std::ofstream tf(tmp, std::ios::binary | std::ios::trunc);
        tf.write(reinterpret_cast<const char*>(data), static_cast<std::streamsize>(size));
        if (!tf.good()) { err = "Failed to prepare temporary NRO payload."; return false; }
    }
    std::lock_guard<std::mutex> lk(g_mtx);
    LIBMTP_mtpdevice_t* dev = open_switch(bus, devnum);
    if (!dev) { std::error_code ec; std::filesystem::remove(tmp, ec); err = "Switch disconnected / MTP busy."; return false; }
    uint32_t sid = 0; std::string sn;
    if (!find_sd_storage(dev, sid, sn)) {
        LIBMTP_Release_Device(dev); std::error_code ec; std::filesystem::remove(tmp, ec);
        err = "Switch SD Card storage not found over MTP."; return false;
    }
    uint32_t sw = find_child(dev, sid, LIBMTP_FILES_AND_FOLDERS_ROOT, "switch", true);
    if (!sw) { char n[] = "switch"; sw = LIBMTP_Create_Folder(dev, n, LIBMTP_FILES_AND_FOLDERS_ROOT, sid); }
    uint32_t sl = sw ? find_child(dev, sid, sw, "switchlink", true) : 0;
    if (clean && sl) { delete_recursive(dev, sid, sl, true); sl = 0; }
    if (sw && !sl) { char n[] = "switchlink"; sl = LIBMTP_Create_Folder(dev, n, sw, sid); }
    bool ok = false;
    if (sl) {
        uint32_t old = find_child(dev, sid, sl, "switchlink.nro", false);
        if (old) LIBMTP_Delete_Object(dev, old);
        LIBMTP_file_t* mf = LIBMTP_new_file_t();
        mf->filename = strdup("switchlink.nro");
        mf->filesize = size;
        mf->filetype = LIBMTP_FILETYPE_UNKNOWN;
        mf->parent_id = sl;
        mf->storage_id = sid;
        int rc = LIBMTP_Send_File_From_File(dev, tmp.c_str(), mf, nullptr, nullptr);
        LIBMTP_destroy_file_t(mf);
        uint64_t rsz = 0;
        if (rc == 0 && find_child(dev, sid, sl, "switchlink.nro", false, &rsz) && rsz == size) ok = true;
    }
    LIBMTP_Release_Device(dev);
    std::error_code ec; std::filesystem::remove(tmp, ec);
    if (!ok) err = "MTP transfer failed or Switch disconnected.";
    return ok;
}

} // namespace sl_mtp
