#include "core.h"
#include <shlobj.h>

Str executable() {
    Str s(32768, 0);
    DWORD n = GetModuleFileNameW(nullptr, s.data(), (DWORD)s.size());
    if (!n || n == s.size())
        fail(ERROR_FILENAME_EXCED_RANGE);
    s.resize(n);
    return s;
}
Str folder(const Str& file) {
    return file.substr(0, file.find_last_of(L"\\/") + 1);
}
Str absolute(PC path) {
    Str s(32768, 0);
    DWORD n = GetFullPathNameW(path, (DWORD)s.size(), s.data(), nullptr);
    if (!n || n >= s.size())
        fail(ERROR_INVALID_NAME);
    s.resize(n);
    if (s.size() < 3 || s.back() == L'\\' || s.find(L':', 2) != Str::npos || s.rfind(L"\\\\.\\", 0) == 0 ||
        s.rfind(L"\\\\?\\", 0) == 0 || s.find(L'"') != Str::npos ||
        (GetFileAttributesW(s.c_str()) == INVALID_FILE_ATTRIBUTES && GetLastError() == ERROR_INVALID_NAME))
        fail(ERROR_INVALID_NAME);
    return s;
}
Str readReg(PC key, PC name) {
    DWORD cb = 0;
    if (RegGetValueW(HKEY_CURRENT_USER, key, name, RRF_RT_REG_SZ, nullptr, nullptr, &cb) || cb > 131072)
        return {};
    Str s(cb / 2 + 1, 0);
    if (RegGetValueW(HKEY_CURRENT_USER, key, name, RRF_RT_REG_SZ, nullptr, s.data(), &cb))
        return {};
    s.resize(wcslen(s.c_str()));
    return s;
}
namespace {
const Str cls = L"Software\\Classes\\", id = L"JITNotepad.Text", prog = cls + id,
          app = cls + L"Applications\\JITNotepad.exe",
          caps = L"Software\\JIT STUDIO\\JITNotepad\\Capabilities", ctx = cls + L"*\\shell\\JITNotepad",
          apps = L"Software\\RegisteredApplications", cmd = L"\\shell\\open\\command",
          supported = app + L"\\SupportedTypes", assoc = caps + L"\\FileAssociations";
PC title = L"JIT NOTEPAD";
Str command() {
    return L"\"" + executable() + L"\" \"%1\"";
}
void put(const Str& k, PC name, const Str& value) {
    LSTATUS r = RegSetKeyValueW(HKEY_CURRENT_USER, k.c_str(), name, REG_SZ, value.c_str(),
                                (DWORD)(value.size() + 1) * 2);
    if (r)
        fail(r);
}
void removeValue(const Str& k, PC name, const Str& expected) {
    if (readReg(k.c_str(), name) != expected)
        return;
    LSTATUS r = RegDeleteKeyValueW(HKEY_CURRENT_USER, k.c_str(), name);
    if (r && r != ERROR_FILE_NOT_FOUND && r != ERROR_PATH_NOT_FOUND)
        fail(r);
}
void prune(const Str& k) {
    HKEY key;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, k.c_str(), 0, KEY_READ, &key))
        return;
    DWORD children = 0, values = 0;
    auto r = RegQueryInfoKeyW(key, nullptr, nullptr, nullptr, &children, nullptr, nullptr, &values, nullptr,
                              nullptr, nullptr, nullptr);
    RegCloseKey(key);
    if (!r && !children && !values)
        RegDeleteKeyW(HKEY_CURRENT_USER, k.c_str());
}
void clearContext() {
    if (readReg((ctx + L"\\command").c_str(), nullptr) != command())
        return;
    removeValue(ctx + L"\\command", nullptr, command());
    removeValue(ctx, L"Icon", executable());
    removeValue(ctx, nullptr, L"Open with JIT NOTEPAD");
    prune(ctx + L"\\command");
    prune(ctx);
}
void unset(PC ext) {
    Str key = cls + ext + L"\\OpenWithProgids";
    removeValue(key, id.c_str(), L"");
    prune(key);
    prune(cls + ext);
    removeValue(supported, ext, L"");
    removeValue(assoc, ext, id);
}
void notify() {
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
}
} // namespace
bool registered(PC ext) {
    return readReg(assoc.c_str(), ext) == id;
}
bool contextMenu() {
    return readReg((ctx + L"\\command").c_str(), nullptr) == command();
}
void associate(const TypeSet& chosen, bool menu) {
    Str icon = L"\"" + executable() + L"\",0";
    put(app + cmd, nullptr, command());
    put(prog + cmd, nullptr, command());
    put(prog, nullptr, L"JIT NOTEPAD Text");
    put(prog + L"\\DefaultIcon", nullptr, icon);
    put(app, L"FriendlyAppName", title);
    put(caps, L"ApplicationName", title);
    put(caps, L"ApplicationIcon", icon);
    put(caps, L"ApplicationDescription", L"JUST TEXT. NOTHING ELSE.");
    put(apps, title, caps);
    for (PC ext : types) {
        if (std::find_if(chosen.begin(), chosen.end(), [ext](PC e) { return !wcscmp(e, ext); }) !=
            chosen.end()) {
            put(assoc, ext, id);
            put(supported, ext, L"");
            put(cls + ext + L"\\OpenWithProgids", id.c_str(), L"");
        } else if (registered(ext))
            unset(ext);
    }
    if (menu) {
        put(ctx, nullptr, L"Open with JIT NOTEPAD");
        put(ctx, L"Icon", executable());
        put(ctx + L"\\command", nullptr, command());
    } else
        clearContext();
    notify();
}
void unregisterApp() {
    clearContext();
    if (readReg((prog + cmd).c_str(), nullptr) != command())
        return;
    for (PC ext : types)
        if (registered(ext))
            unset(ext);
    Str icon = L"\"" + executable() + L"\",0";
    removeValue(apps, title, caps);
    removeValue(prog, nullptr, L"JIT NOTEPAD Text");
    removeValue(prog + L"\\DefaultIcon", nullptr, icon);
    removeValue(app, L"FriendlyAppName", title);
    removeValue(caps, L"ApplicationName", title);
    removeValue(caps, L"ApplicationIcon", icon);
    removeValue(caps, L"ApplicationDescription", L"JUST TEXT. NOTHING ELSE.");
    prune(supported);
    prune(assoc);
    prune(caps);
    prune(prog + L"\\DefaultIcon");
    for (const Str& key : {app, prog}) {
        removeValue(key + cmd, nullptr, command());
        for (PC tail : {L"\\shell\\open\\command", L"\\shell\\open", L"\\shell", L""})
            prune(key + tail);
    }
    prune(L"Software\\JIT STUDIO\\JITNotepad");
    prune(L"Software\\JIT STUDIO");
    notify();
}
