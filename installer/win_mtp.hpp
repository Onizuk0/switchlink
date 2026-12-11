#pragma once
#ifndef UNICODE
#define UNICODE
#endif
#include <windows.h>
#include <objbase.h>
#include <portabledeviceapi.h>
#include <portabledevice.h>
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <cwctype>
#include <filesystem>
#include <string>
#include <vector>

namespace win_mtp {

struct Target {
    bool found = false;
    bool is_mtp = false;
    std::wstring label;
    std::wstring fs_root;
    std::wstring device_id;
    std::wstring storage_id;
};

inline std::wstring to_lower(std::wstring s) {
    for (auto& c : s) c = static_cast<wchar_t>(std::towlower(c));
    return s;
}

inline bool ieq(const std::wstring& a, const std::wstring& b) { return to_lower(a) == to_lower(b); }

inline bool dir_exists(const std::wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

inline bool file_exists(const std::wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

inline bool delete_dir_fs(const std::wstring& dir) {
    WIN32_FIND_DATAW fd{};
    HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
            std::wstring sub = dir + L"\\" + fd.cFileName;
            SetFileAttributesW(sub.c_str(), FILE_ATTRIBUTE_NORMAL);
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) delete_dir_fs(sub);
            else DeleteFileW(sub.c_str());
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    SetFileAttributesW(dir.c_str(), FILE_ATTRIBUTE_NORMAL);
    return RemoveDirectoryW(dir.c_str()) != 0;
}

inline Target detect_fs() {
    DWORD mask = GetLogicalDrives();
    for (int i = 0; i < 26; ++i) {
        if (!(mask & (1u << i))) continue;
        std::wstring root = {static_cast<wchar_t>(L'A' + i), L':', L'\\'};
        UINT dt = GetDriveTypeW(root.c_str());
        if (dt != DRIVE_REMOVABLE && dt != DRIVE_FIXED) continue;
        bool has_atmo = dir_exists(root + L"atmosphere") || file_exists(root + L"hbmenu.nro");
        bool has_sw = dir_exists(root + L"switch");
        if (has_atmo || (dt == DRIVE_REMOVABLE && has_sw)) {
            return {true, false, L"SD Card (" + root + L")", root, L"", L""};
        }
    }
    return {};
}

inline IPortableDevice* open_device(const std::wstring& dev_id) {
    IPortableDeviceValues* info = nullptr;
    if (FAILED(CoCreateInstance(CLSID_PortableDeviceValues, nullptr, CLSCTX_INPROC_SERVER,
                                IID_IPortableDeviceValues, reinterpret_cast<void**>(&info)))) return nullptr;
    info->SetStringValue(WPD_CLIENT_NAME, L"SwitchLink");
    info->SetUnsignedIntegerValue(WPD_CLIENT_MAJOR_VERSION, 1);
    info->SetUnsignedIntegerValue(WPD_CLIENT_MINOR_VERSION, 0);
    info->SetUnsignedIntegerValue(WPD_CLIENT_REVISION, 0);

    IPortableDevice* dev = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_PortableDevice, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_IPortableDevice, reinterpret_cast<void**>(&dev));
    if (SUCCEEDED(hr) && dev) {
        hr = dev->Open(dev_id.c_str(), info);
        if (FAILED(hr)) { dev->Release(); dev = nullptr; }
    }
    info->Release();
    return dev;
}

struct ObjInfo { std::wstring id, name; bool is_folder = false; uint64_t size = 0; };

inline bool get_obj_info(IPortableDeviceProperties* props, const std::wstring& id, ObjInfo& out) {
    out = {}; out.id = id;
    IPortableDeviceKeyCollection* keys = nullptr;
    if (FAILED(CoCreateInstance(CLSID_PortableDeviceKeyCollection, nullptr, CLSCTX_INPROC_SERVER,
                                IID_IPortableDeviceKeyCollection, reinterpret_cast<void**>(&keys)))) return false;
    keys->Add(WPD_OBJECT_NAME);
    keys->Add(WPD_OBJECT_ORIGINAL_FILE_NAME);
    keys->Add(WPD_OBJECT_CONTENT_TYPE);
    keys->Add(WPD_OBJECT_SIZE);
    IPortableDeviceValues* vals = nullptr;
    HRESULT hr = props->GetValues(id.c_str(), keys, &vals);
    keys->Release();
    if (FAILED(hr) || !vals) return false;
    LPWSTR s = nullptr;
    if (SUCCEEDED(vals->GetStringValue(WPD_OBJECT_ORIGINAL_FILE_NAME, &s)) && s && *s) { out.name = s; CoTaskMemFree(s); }
    else { if (s) CoTaskMemFree(s); s = nullptr;
           if (SUCCEEDED(vals->GetStringValue(WPD_OBJECT_NAME, &s)) && s) { out.name = s; CoTaskMemFree(s); } }
    GUID ct{};
    if (SUCCEEDED(vals->GetGuidValue(WPD_OBJECT_CONTENT_TYPE, &ct))) out.is_folder = IsEqualGUID(ct, WPD_CONTENT_TYPE_FOLDER) != 0;
    ULONGLONG sz = 0;
    if (SUCCEEDED(vals->GetUnsignedLargeIntegerValue(WPD_OBJECT_SIZE, &sz))) out.size = sz;
    vals->Release();
    return true;
}

inline std::vector<ObjInfo> list_children(IPortableDeviceContent* content, IPortableDeviceProperties* props,
                                         const std::wstring& parent, bool* complete = nullptr) {
    std::vector<ObjInfo> res;
    if (complete) *complete = false;
    IEnumPortableDeviceObjectIDs* en = nullptr;
    if (FAILED(content->EnumObjects(0, parent.c_str(), nullptr, &en)) || !en) return res;
    LPWSTR ids[32]{};
    DWORD fetched = 0;
    HRESULT status;
    bool all_properties_read = true;
    while (SUCCEEDED(status = en->Next(32, ids, &fetched)) && fetched > 0) {
        for (DWORD i = 0; i < fetched; ++i) {
            ObjInfo oi;
            if (get_obj_info(props, ids[i], oi)) res.push_back(std::move(oi));
            else all_properties_read = false;
            CoTaskMemFree(ids[i]);
        }
        fetched = 0;
    }
    en->Release();
    if (complete) *complete = SUCCEEDED(status) && all_properties_read;
    return res;
}

inline bool find_child(IPortableDeviceContent* content, IPortableDeviceProperties* props,
                       const std::wstring& parent, const std::wstring& name, bool folder, ObjInfo& out) {
    for (auto& c : list_children(content, props, parent)) {
        if (c.is_folder == folder && ieq(c.name, name)) { out = c; return true; }
    }
    return false;
}

inline bool find_sd_storage(IPortableDeviceContent* content, IPortableDeviceProperties* props,
                            std::wstring& out_sid, std::wstring& out_name) {
    std::wstring fb_id, fb_name;
    for (auto& s : list_children(content, props, WPD_DEVICE_OBJECT_ID)) {
        std::wstring lo = to_lower(s.name);
        if (lo.find(L"install") != std::wstring::npos) continue;
        ObjInfo dummy;
        if (find_child(content, props, s.id, L"switch", true, dummy) ||
            find_child(content, props, s.id, L"atmosphere", true, dummy)) {
            out_sid = s.id; out_name = s.name; return true;
        }
        if (fb_id.empty() && (lo.find(L"sd") != std::wstring::npos || lo.find(L"external") != std::wstring::npos)) {
            fb_id = s.id; fb_name = s.name;
        }
    }
    if (!fb_id.empty()) { out_sid = fb_id; out_name = fb_name; return true; }
    return false;
}

inline std::vector<std::wstring> list_wpd_switch_ids() {
    std::vector<std::wstring> out;
    IPortableDeviceManager* mgr = nullptr;
    if (FAILED(CoCreateInstance(CLSID_PortableDeviceManager, nullptr, CLSCTX_INPROC_SERVER,
                                IID_IPortableDeviceManager, reinterpret_cast<void**>(&mgr))) || !mgr) return out;
    mgr->RefreshDeviceList();
    DWORD cnt = 0;
    if (SUCCEEDED(mgr->GetDevices(nullptr, &cnt)) && cnt > 0) {
        std::vector<LPWSTR> ids(cnt, nullptr);
        if (SUCCEEDED(mgr->GetDevices(ids.data(), &cnt))) {
            for (DWORD i = 0; i < cnt; ++i) {
                if (!ids[i]) continue;
                std::wstring id(ids[i]), lo_id = to_lower(id);
                DWORD flen = 0; std::wstring fname;
                if (SUCCEEDED(mgr->GetDeviceFriendlyName(ids[i], nullptr, &flen)) && flen > 0) {
                    fname.resize(flen);
                    if (SUCCEEDED(mgr->GetDeviceFriendlyName(ids[i], fname.data(), &flen))) {
                        while (!fname.empty() && fname.back() == L'\0') fname.pop_back();
                    }
                }
                std::wstring lo_fn = to_lower(fname);
                if (lo_id.find(L"vid_057e") != std::wstring::npos ||
                    lo_fn.find(L"switch") != std::wstring::npos ||
                    lo_fn.find(L"nintendo") != std::wstring::npos ||
                    lo_fn.find(L"dbi") != std::wstring::npos) {
                    out.push_back(id);
                }
                CoTaskMemFree(ids[i]);
            }
        }
    }
    mgr->Release();
    return out;
}

inline Target probe_mtp(const std::wstring& dev_id) {
    IPortableDevice* dev = open_device(dev_id);
    if (!dev) return {};
    IPortableDeviceContent* content = nullptr;
    IPortableDeviceProperties* props = nullptr;
    Target t{};
    if (SUCCEEDED(dev->Content(&content)) && content && SUCCEEDED(content->Properties(&props)) && props) {
        std::wstring sid, sname;
        if (find_sd_storage(content, props, sid, sname)) {
            t = {true, true, L"MTP (DBI): " + sname, L"", dev_id, sid};
        }
    }
    if (props) props->Release();
    if (content) content->Release();
    dev->Close(); dev->Release();
    return t;
}

inline bool delete_wpd_obj(IPortableDeviceContent* content, const std::wstring& id) {
    IPortableDevicePropVariantCollection* coll = nullptr;
    if (FAILED(CoCreateInstance(CLSID_PortableDevicePropVariantCollection, nullptr, CLSCTX_INPROC_SERVER,
                                IID_IPortableDevicePropVariantCollection, reinterpret_cast<void**>(&coll))) || !coll) return false;
    PROPVARIANT pv{}; pv.vt = VT_LPWSTR; pv.pwszVal = const_cast<LPWSTR>(id.c_str());
    const bool deleted = SUCCEEDED(coll->Add(&pv)) &&
                         content->Delete(PORTABLE_DEVICE_DELETE_NO_RECURSION, coll, nullptr) == S_OK;
    coll->Release();
    return deleted;
}

inline void delete_wpd_recursive(IPortableDeviceContent* content, IPortableDeviceProperties* props, const std::wstring& id, bool folder) {
    if (folder) {
        for (auto& c : list_children(content, props, id)) delete_wpd_recursive(content, props, c.id, c.is_folder);
    }
    delete_wpd_obj(content, id);
}

inline std::wstring create_wpd_folder(IPortableDeviceContent* content, const std::wstring& parent, const std::wstring& name) {
    IPortableDeviceValues* vals = nullptr;
    if (FAILED(CoCreateInstance(CLSID_PortableDeviceValues, nullptr, CLSCTX_INPROC_SERVER,
                                IID_IPortableDeviceValues, reinterpret_cast<void**>(&vals))) || !vals) return L"";
    vals->SetStringValue(WPD_OBJECT_PARENT_ID, parent.c_str());
    vals->SetStringValue(WPD_OBJECT_NAME, name.c_str());
    vals->SetStringValue(WPD_OBJECT_ORIGINAL_FILE_NAME, name.c_str());
    vals->SetGuidValue(WPD_OBJECT_CONTENT_TYPE, WPD_CONTENT_TYPE_FOLDER);
    LPWSTR new_id = nullptr;
    HRESULT hr = content->CreateObjectWithPropertiesOnly(vals, &new_id);
    vals->Release();
    std::wstring res;
    if (SUCCEEDED(hr) && new_id) { res = new_id; CoTaskMemFree(new_id); }
    return res;
}

inline bool exists_install(const Target& t) {
    if (!t.is_mtp) return dir_exists(t.fs_root + L"switch\\switchlink");
    IPortableDevice* dev = open_device(t.device_id);
    if (!dev) return false;
    IPortableDeviceContent* content = nullptr; IPortableDeviceProperties* props = nullptr;
    bool found = false;
    if (SUCCEEDED(dev->Content(&content)) && content && SUCCEEDED(content->Properties(&props)) && props) {
        std::wstring sid, sn;
        if (find_sd_storage(content, props, sid, sn)) {
            ObjInfo sw, sl;
            if (find_child(content, props, sid, L"switch", true, sw) &&
                find_child(content, props, sw.id, L"switchlink", true, sl)) found = true;
        }
    }
    if (props) props->Release();
    if (content) content->Release();
    dev->Close(); dev->Release();
    return found;
}

inline bool verify_nro(IPortableDeviceContent* content, const ObjInfo& object,
                       const unsigned char* data, size_t size) {
    IPortableDeviceResources* resources = nullptr;
    if (FAILED(content->Transfer(&resources)) || !resources) return false;
    IStream* stream = nullptr;
    DWORD optimal = 0;
    const HRESULT opened = resources->GetStream(object.id.c_str(), WPD_RESOURCE_DEFAULT, STGM_READ, &optimal, &stream);
    resources->Release();
    if (FAILED(opened) || !stream) return false;

    std::array<unsigned char, 65536> buffer;
    size_t offset = 0;
    bool matches = true;
    while (offset < size) {
        const ULONG chunk = static_cast<ULONG>(std::min(buffer.size(), size - offset));
        ULONG read = 0;
        if (FAILED(stream->Read(buffer.data(), chunk, &read)) || read == 0 || read > chunk ||
            std::memcmp(buffer.data(), data + offset, read) != 0) {
            matches = false;
            break;
        }
        offset += read;
    }
    stream->Release();
    return matches;
}

inline bool install_nro(const Target& t, const unsigned char* data, size_t size, bool clean, std::wstring& err) {
    if (!t.is_mtp) {
        if (!dir_exists(t.fs_root)) { err = L"Switch SD card disconnected."; return false; }
        std::wstring sw_dir = t.fs_root + L"switch", app_dir = sw_dir + L"\\switchlink";
        CreateDirectoryW(sw_dir.c_str(), nullptr);
        CreateDirectoryW(app_dir.c_str(), nullptr);
        std::wstring dst = app_dir + L"\\switchlink.nro";
        if (!DeleteFileW(dst.c_str()) && GetLastError() != ERROR_FILE_NOT_FOUND) {
            err = L"Could not remove the previous switchlink.nro from the SD card.";
            return false;
        }
        HANDLE h = CreateFileW(dst.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h == INVALID_HANDLE_VALUE) { err = L"Failed to create switchlink.nro on SD card."; return false; }
        size_t off = 0; bool ok = true;
        while (off < size) {
            DWORD chunk = static_cast<DWORD>(std::min<size_t>(262144, size - off)), wr = 0;
            if (!WriteFile(h, data + off, chunk, &wr, nullptr) || wr != chunk) { ok = false; break; }
            off += wr;
        }
        if (ok) ok = (FlushFileBuffers(h) != 0);
        if (!CloseHandle(h)) ok = false;
        if (!ok) {
            DeleteFileW(dst.c_str());
            err = L"Could not complete the update on the SD card.";
            return false;
        }
        if (clean) {
            namespace fs = std::filesystem;
            std::error_code ec;
            for (fs::directory_iterator it(app_dir, ec), end; !ec && it != end; it.increment(ec)) {
                if (!ieq(it->path().filename().wstring(), L"switchlink.nro")) fs::remove_all(it->path(), ec);
            }
            if (ec) { err = L"SwitchLink installed, but old data could not be removed."; return false; }
        }
        return true;
    }

    IPortableDevice* dev = open_device(t.device_id);
    if (!dev) { err = L"Switch disconnected or MTP busy."; return false; }
    IPortableDeviceContent* content = nullptr; IPortableDeviceProperties* props = nullptr;
    bool ok = false;
    if (SUCCEEDED(dev->Content(&content)) && content && SUCCEEDED(content->Properties(&props)) && props) {
        std::wstring sid, sn;
        if (find_sd_storage(content, props, sid, sn)) {
            ObjInfo sw, sl;
            const std::wstring sw_id = find_child(content, props, sid, L"switch", true, sw)
                ? sw.id : create_wpd_folder(content, sid, L"switch");
            std::wstring sl_id;
            if (!sw_id.empty()) {
                sl_id = find_child(content, props, sw_id, L"switchlink", true, sl)
                    ? sl.id : create_wpd_folder(content, sw_id, L"switchlink");
            }
            if (!sl_id.empty()) {
                constexpr wchar_t name[] = L"switchlink.nro";
                auto upload = [&]() {
                    IPortableDeviceValues* values = nullptr;
                    if (FAILED(CoCreateInstance(CLSID_PortableDeviceValues, nullptr, CLSCTX_INPROC_SERVER,
                                                IID_IPortableDeviceValues, reinterpret_cast<void**>(&values))) || !values) {
                        return false;
                    }
                    values->SetStringValue(WPD_OBJECT_PARENT_ID, sl_id.c_str());
                    values->SetStringValue(WPD_OBJECT_NAME, name);
                    values->SetStringValue(WPD_OBJECT_ORIGINAL_FILE_NAME, name);
                    values->SetGuidValue(WPD_OBJECT_CONTENT_TYPE, WPD_CONTENT_TYPE_GENERIC_FILE);
                    values->SetUnsignedLargeIntegerValue(WPD_OBJECT_SIZE, static_cast<ULONGLONG>(size));
                    IStream* stream = nullptr;
                    DWORD optimal = 262144;
                    const HRESULT create = content->CreateObjectWithPropertiesAndData(values, &stream, &optimal, nullptr);
                    values->Release();
                    if (FAILED(create) || !stream) return false;
                    if (optimal == 0 || optimal > 262144) optimal = 262144;
                    size_t offset = 0;
                    while (offset < size) {
                        const ULONG chunk = static_cast<ULONG>(std::min<size_t>(optimal, size - offset));
                        ULONG written = 0;
                        if (FAILED(stream->Write(data + offset, chunk, &written)) || written != chunk) break;
                        offset += written;
                    }
                    const bool committed = offset == size && SUCCEEDED(stream->Commit(STGC_DEFAULT));
                    stream->Release();
                    return committed;
                };
                bool removed = false;
                for (const auto& object : list_children(content, props, sl_id, &removed)) {
                    if (removed && !object.is_folder &&
                        (ieq(object.name, name) || ieq(object.name, L"switchlink.nro.incoming") ||
                         ieq(object.name, L"switchlink.nro.previous"))) {
                        removed = delete_wpd_obj(content, object.id);
                    }
                }
                ObjInfo installed;
                if (!removed) {
                    err = L"Could not remove the previous SwitchLink file over MTP.";
                } else if (!upload()) {
                    err = L"Could not transfer switchlink.nro over MTP.";
                } else {
                    ok = find_child(content, props, sl_id, name, false, installed) &&
                         installed.size == size && verify_nro(content, installed, data, size);
                    if (!ok) err = L"The SwitchLink file on the Switch did not pass verification. Retry the install.";
                }
                if (ok && clean) {
                    for (const auto& object : list_children(content, props, sl_id)) {
                        if (object.id != installed.id) delete_wpd_recursive(content, props, object.id, object.is_folder);
                    }
                }
            }
        } else { err = L"Switch SD Card storage not found over MTP."; }
    }
    if (props) props->Release();
    if (content) content->Release();
    dev->Close(); dev->Release();
    if (!ok && err.empty()) err = L"MTP update failed. Reconnect the Switch or update using the SD card directly.";
    return ok;
}

} // namespace win_mtp
