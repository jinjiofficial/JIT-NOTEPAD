#include "../src/core.h"
#include <cstdio>
#include <iterator>

static int checks = 0;
#define CHECK(x)                                                                                             \
    do {                                                                                                     \
        ++checks;                                                                                            \
        if (!(x)) {                                                                                          \
            printf("FAILED line %d: %s\n", __LINE__, #x);                                                    \
            fail(ERROR_ASSERTION_FAILURE);                                                                   \
        }                                                                                                    \
    } while (0)
template <typename Fn> void reject(Fn fn, DWORD code = 0) {
    try {
        fn();
    } catch (const Error& e) {
        CHECK(!code || code == e.code);
        return;
    }
    CHECK(false);
}
static Bytes raw(const Str& path) {
    File f(CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr));
    Bytes b(GetFileSize(f.h, nullptr), 0);
    DWORD done;
    require(ReadFile(f.h, b.data(), (DWORD)b.size(), &done, nullptr) != 0);
    return b;
}
static void files(const Str& path) {
    Doc d;
    d.path = path;
    Format f;
    CHECK(decode({}, Auto, f).empty());
    reject([&] { decode("\xc0\xae", Auto, f); });
    reject([&] { decode("\xff\xfe\x10", Auto, f); });
    reject([&] { decode("\xfe\xff\xd8\x01", Auto, f); });
    reject([&] { decode(Bytes("a\0b", 3), Auto, f); });
    CHECK(decode("\xc7\xd1\xb1\xdb", Korean, f) == L"한글");
    for (Enc e : {Utf8, Bom, LE, BE, Korean, Ansi}) {
        for (Eol end : {Win, LF, CR}) {
            Str s = e == Korean ? L"한글\r테스트\r"
                    : e == Ansi ? L"ANSI\rtest\r"
                                : L"한글\r漢字 日本語 😁 e\u0301\r";
            d.fmt = {e, end};
            save(d, s, d.stamp);
            Bytes before = raw(path);
            Doc read;
            read.path = path;
            CHECK(load(read, e == Korean || e == Ansi ? e : Auto) == s);
            CHECK(read.fmt.enc == e && read.fmt.eol == end);
            save(read, s, read.stamp);
            CHECK(raw(path) == before);
            d = read;
        }
    }
    for (Enc e : {LE, BE}) {
        d.fmt = {e, LF, false};
        save(d, L"ABC\r한글", d.stamp);
        CHECK(load(d, e) == L"ABC\r한글" && !d.fmt.bom16);
        CHECK(raw(path).size() == 12);
    }
    Bytes mixed = "a\r\nb\nc\rd\r\n";
    Str s = decode(mixed, Auto, d.fmt);
    CHECK(s == L"a\rb\rc\rd\r" && d.fmt.eol == Mixed);
    save(d, s, d.stamp);
    CHECK(raw(path) == mixed);
    reject([&] { save(d, s + L"\r", d.stamp); });
    d.fmt = {Korean, Win};
    reject([&] { save(d, L"😄", d.stamp); }, ERROR_NO_UNICODE_TRANSLATION);
    CHECK(raw(path) == mixed);
    auto old = d.stamp;
    save(d, L"new", old);
    reject([&] { save(d, L"wrong", old); }, ERROR_REVISION_MISMATCH);
    CHECK(raw(path) == "new");
    require(SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_READONLY) != 0);
    reject([&] { save(d, L"wrong", d.stamp); }, ERROR_ACCESS_DENIED);
    require(SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_NORMAL) != 0);
    {
        File lock(CreateFileW(path.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr));
        reject([&] { load(d, Auto); });
        reject([&] { save(d, L"wrong", d.stamp); });
    }
    CHECK(raw(path) == "new");
    d.fmt = {Utf8, LF};
    Str large(16 * 1024 * 1024, L'A');
    large[32767] = 0xd83d;
    large[32768] = 0xde00;
    save(d, large, d.stamp);
    CHECK(load(d, Auto) == large);
    CHECK(DeleteFileW(path.c_str()));
    reject([&] { load(d, Auto); }, ERROR_FILE_NOT_FOUND);
}
static void registry() {
    Str path = L"Software\\JITNotepad.Test." + std::to_wstring(GetCurrentProcessId());
    HKEY isolated{};
    CHECK(!RegCreateKeyExW(HKEY_CURRENT_USER, path.c_str(), 0, nullptr, REG_OPTION_NON_VOLATILE,
                           KEY_ALL_ACCESS, nullptr, &isolated, nullptr));
    CHECK(!RegOverridePredefKey(HKEY_CURRENT_USER, isolated));
    try {
        CHECK(!RegSetKeyValueW(HKEY_CURRENT_USER, L"Software\\Classes\\.txt\\OpenWithProgids", L"Other.App",
                               REG_SZ, L"keep", 10));
        associate({types[0], types[1]}, true);
        CHECK(registered(L".txt") && registered(L".log") && !registered(L".bat") && contextMenu());
        CHECK(readReg(L"Software\\Classes\\Applications\\JITNotepad.exe\\shell\\open\\command", nullptr) ==
              L"\"" + executable() + L"\" \"%1\"");
        associate({types[0]}, false);
        CHECK(registered(L".txt") && !registered(L".log") && !contextMenu());
        unregisterApp();
        CHECK(!registered(L".txt"));
        CHECK(readReg(L"Software\\Classes\\.txt\\OpenWithProgids", L"Other.App") == L"keep");
    } catch (...) {
        RegOverridePredefKey(HKEY_CURRENT_USER, nullptr);
        RegCloseKey(isolated);
        RegDeleteTreeW(HKEY_CURRENT_USER, path.c_str());
        throw;
    }
    RegOverridePredefKey(HKEY_CURRENT_USER, nullptr);
    RegCloseKey(isolated);
    RegDeleteTreeW(HKEY_CURRENT_USER, path.c_str());
}
int wmain() {
    try {
        wchar_t dir[MAX_PATH]{};
        require(GetTempPathW(MAX_PATH, dir) != 0);
        Str path = Str(dir) + L"JIT 한글 테스트 " + std::to_wstring(GetCurrentProcessId()) + L".txt";
        files(path);
        registry();
        printf("Passed %d checks. ACP %u\n", checks, GetACP());
        return 0;
    } catch (const Error& e) {
        printf("Win32 error %lu after %d checks\n", e.code, checks);
        return 1;
    }
}
