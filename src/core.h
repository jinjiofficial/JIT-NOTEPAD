#pragma once
#include <windows.h>
#include <string>
#include <vector>
#include <algorithm>
#include <utility>
using Str = std::wstring;
using PC = const wchar_t*;
using Bytes = std::string;
constexpr size_t MaxFile = 128u * 1024 * 1024;
enum Enc { Utf8, Bom, LE, BE, Korean, Ansi, Auto };
enum Eol { Win, LF, CR, Mixed };
struct Format {
    Enc enc = Utf8;
    Eol eol = Win;
    bool bom16 = true;
    Bytes breaks;
};
struct Stamp {
    DWORD vol{}, hi{}, lo{}, sizeHi{}, sizeLo{};
    FILETIME time{};
    bool exists{};
    bool operator==(const Stamp& b) const {
        return exists == b.exists &&
               (!exists || (vol == b.vol && hi == b.hi && lo == b.lo && sizeHi == b.sizeHi &&
                            sizeLo == b.sizeLo && !CompareFileTime(&time, &b.time)));
    }
};
struct Doc {
    Str path;
    Stamp stamp;
    Format fmt;
};
struct Error {
    DWORD code;
    Str detail;
};
[[noreturn]] inline void fail(DWORD code = GetLastError(), Str detail = {}) {
    throw Error{code, std::move(detail)};
}
inline void require(bool good) {
    if (!good)
        fail();
}
struct File {
    HANDLE h;
    explicit File(HANDLE f) : h(f) { require(h != INVALID_HANDLE_VALUE); }
    File(const File&) = delete;
    ~File() {
        if (h != INVALID_HANDLE_VALUE)
            CloseHandle(h);
    }
    void close() { require(CloseHandle(std::exchange(h, INVALID_HANDLE_VALUE)) != 0); }
};
Str decode(const Bytes&, Enc, Format&);
Stamp inspect(const Str&);
Str load(Doc&, Enc);
void save(Doc&, const Str&, const Stamp&);
Str executable();
Str absolute(PC path);
Str folder(const Str&);
Str readReg(PC key, PC name);
inline constexpr PC types[] = {L".txt", L".log", L".md",   L".ini", L".cfg",  L".conf", L".env", L".json",
                               L".xml", L".csv", L".yaml", L".yml", L".toml", L".html", L".htm", L".css",
                               L".js",  L".ts",  L".c",    L".cpp", L".h",    L".hpp",  L".py",  L".java",
                               L".rs",  L".cs",  L".go",   L".bat", L".cmd",  L".ps1",  L".sh"};
using TypeSet = std::vector<PC>;
bool registered(PC ext);
bool contextMenu();
void associate(const TypeSet&, bool);
void unregisterApp();
