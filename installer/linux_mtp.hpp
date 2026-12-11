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
#include <memory>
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

inline bool verify_nro(LIBMTP_mtpdevice_t* dev, uint32_t id, const unsigned char* data, size_t size) {
    struct Verification {
        const unsigned char* data;
        size_t remaining;
    } verification{data, size};
    auto compare = [](void*, void* context, uint32_t length, unsigned char* bytes, uint32_t* consumed) -> uint16_t {
        auto& check = *static_cast<Verification*>(context);
        *consumed = 0;
        if (length > check.remaining || std::memcmp(bytes, check.data, length) != 0) {
            return LIBMTP_HANDLER_RETURN_ERROR;
        }
        check.data += length;
        check.remaining -= length;
        *consumed = length;
        return LIBMTP_HANDLER_RETURN_OK;
    };
    return LIBMTP_Get_File_To_Handler(dev, id, compare, &verification, nullptr, nullptr) == 0 &&
           verification.remaining == 0;
}

inline bool install_nro(int bus, int devnum, const unsigned char* data, size_t size, bool clean, std::string& err) {
    auto close_payload = [](FILE* file) { std::fclose(file); };
    std::unique_ptr<FILE, decltype(close_payload)> payload(std::tmpfile(), close_payload);
    if (!payload || std::fwrite(data, 1, size, payload.get()) != size || std::fflush(payload.get()) != 0 ||
        lseek(fileno(payload.get()), 0, SEEK_SET) < 0) {
        err = "Failed to prepare temporary NRO payload.";
        return false;
    }
    std::lock_guard<std::mutex> lk(g_mtx);
    LIBMTP_mtpdevice_t* dev = open_switch(bus, devnum);
    if (!dev) { err = "Switch disconnected / MTP busy."; return false; }
    uint32_t sid = 0; std::string sn;
    if (!find_sd_storage(dev, sid, sn)) {
        LIBMTP_Release_Device(dev);
        err = "Switch SD Card storage not found over MTP.";
        return false;
    }
    uint32_t sw = find_child(dev, sid, LIBMTP_FILES_AND_FOLDERS_ROOT, "switch", true);
    if (!sw) { char n[] = "switch"; sw = LIBMTP_Create_Folder(dev, n, LIBMTP_FILES_AND_FOLDERS_ROOT, sid); }
    uint32_t sl = sw ? find_child(dev, sid, sw, "switchlink", true) : 0;
    if (sw && !sl) { char n[] = "switchlink"; sl = LIBMTP_Create_Folder(dev, n, sw, sid); }
    bool ok = false;
    if (sl) {
        constexpr char name[] = "switchlink.nro";
        auto upload = [&]() {
            LIBMTP_file_t* mf = LIBMTP_new_file_t();
            if (!mf) return false;
            mf->filename = strdup(name);
            mf->filesize = size;
            mf->filetype = LIBMTP_FILETYPE_UNKNOWN;
            mf->parent_id = sl;
            mf->storage_id = sid;
            const int rc = mf->filename ? LIBMTP_Send_File_From_File_Descriptor(
                dev, fileno(payload.get()), mf, nullptr, nullptr) : -1;
            LIBMTP_destroy_file_t(mf);
            return rc == 0;
        };
        LIBMTP_Clear_Errorstack(dev);
        LIBMTP_file_t* old_files = LIBMTP_Get_Files_And_Folders(dev, sid, sl);
        bool removed = LIBMTP_Get_Errorstack(dev) == nullptr;
        while (old_files) {
            LIBMTP_file_t* next = old_files->next;
            const char* filename = old_files->filename;
            if (removed && old_files->filetype != LIBMTP_FILETYPE_FOLDER && filename &&
                (strcasecmp(filename, name) == 0 || strcasecmp(filename, "switchlink.nro.incoming") == 0 ||
                 strcasecmp(filename, "switchlink.nro.previous") == 0)) {
                removed = LIBMTP_Delete_Object(dev, old_files->item_id) == 0;
            }
            LIBMTP_destroy_file_t(old_files);
            old_files = next;
        }
        uint32_t installed = 0;
        if (!removed) {
            err = "Could not remove the previous SwitchLink file over MTP.";
        } else if (!upload()) {
            err = "Could not transfer switchlink.nro over MTP.";
        } else {
            uint64_t actual_size = 0;
            installed = find_child(dev, sid, sl, name, false, &actual_size);
            ok = installed && actual_size == size && verify_nro(dev, installed, data, size);
            if (!ok) err = "The SwitchLink file on the Switch did not pass verification. Retry the install.";
        }
        if (ok && clean) {
            if (installed) {
                LIBMTP_file_t* list = LIBMTP_Get_Files_And_Folders(dev, sid, sl);
                while (list) {
                    LIBMTP_file_t* next = list->next;
                    if (list->item_id != installed) {
                        delete_recursive(dev, sid, list->item_id, list->filetype == LIBMTP_FILETYPE_FOLDER);
                    }
                    LIBMTP_destroy_file_t(list);
                    list = next;
                }
            }
        }
    }
    LIBMTP_Release_Device(dev);
    if (!ok && err.empty()) err = "MTP update failed. Reconnect the Switch or update using the SD card directly.";
    return ok;
}

} // namespace sl_mtp
