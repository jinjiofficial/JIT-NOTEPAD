#include "core.h"
#include <cstring>

namespace {
Stamp statHandle(HANDLE h) {
    BY_HANDLE_FILE_INFORMATION i{};
    require(GetFileInformationByHandle(h, &i) != 0);
    if (i.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
        fail(ERROR_DIRECTORY);
    return {i.dwVolumeSerialNumber,
            i.nFileIndexHigh,
            i.nFileIndexLow,
            i.nFileSizeHigh,
            i.nFileSizeLow,
            i.ftLastWriteTime,
            true};
}
UINT page(Enc e) {
    return e == Korean ? 949 : e == Ansi ? GetACP() : CP_UTF8;
}
Str wide(PCSTR p, int n, UINT cp) {
    if (!n)
        return {};
    int m = MultiByteToWideChar(cp, MB_ERR_INVALID_CHARS, p, n, nullptr, 0);
    require(m > 0);
    Str out(m, 0);
    require(MultiByteToWideChar(cp, MB_ERR_INVALID_CHARS, p, n, out.data(), m) == m);
    return out;
}
Bytes narrow(PC p, int n, UINT cp) {
    if (!n)
        return {};
    bool unicode = cp == CP_UTF8 || cp == 54936;
    DWORD flags = unicode ? WC_ERR_INVALID_CHARS : WC_NO_BEST_FIT_CHARS;
    BOOL bad = FALSE;
    auto convert = [&](char* buf, int len) {
        int r = WideCharToMultiByte(cp, flags, p, n, buf, len, nullptr, unicode ? nullptr : &bad);
        require(r > 0);
        if (bad)
            fail(ERROR_NO_UNICODE_TRANSLATION);
        return r;
    };
    Bytes out(convert(nullptr, 0), 0);
    convert(out.data(), (int)out.size());
    if (!unicode && wide(out.data(), (int)out.size(), cp).compare(0, Str::npos, p, n) != 0)
        fail(ERROR_NO_UNICODE_TRANSLATION);
    return out;
}
void validate(PC p, size_t n) {
    for (size_t i = 0; i < n; i++) {
        auto c = p[i];
        if (!c)
            fail(ERROR_INVALID_DATA);
        if (IS_HIGH_SURROGATE(c)) {
            if (++i == n || !IS_LOW_SURROGATE(p[i]))
                fail(ERROR_NO_UNICODE_TRANSLATION);
        } else if (IS_LOW_SURROGATE(c))
            fail(ERROR_NO_UNICODE_TRANSLATION);
    }
}
void writeAll(HANDLE h, const void* buf, DWORD len) {
    DWORD done = 0;
    require(WriteFile(h, buf, len, &done, nullptr) != 0);
    if (done != len)
        fail(ERROR_DISK_FULL);
}
void encode(HANDLE h, const Str& s, const Format& f) {
    if (f.enc == Bom)
        writeAll(h, "\xef\xbb\xbf", 3);
    bool utf16 = f.enc == LE || f.enc == BE;
    if (utf16 && f.bom16)
        writeAll(h, f.enc == BE ? "\xfe\xff" : "\xff\xfe", 2);
    Str chunk;
    chunk.reserve(32770);
    size_t lines = 0;
    auto flush = [&] {
        if (chunk.empty())
            return;
        validate(chunk.data(), chunk.size());
        if (utf16) {
            if (f.enc == BE)
                for (auto& c : chunk)
                    c = (wchar_t)((c >> 8) | (c << 8));
            writeAll(h, chunk.data(), (DWORD)chunk.size() * 2);
        } else {
            Bytes bytes = narrow(chunk.data(), (int)chunk.size(), page(f.enc));
            writeAll(h, bytes.data(), (DWORD)bytes.size());
        }
        chunk.clear();
    };
    for (wchar_t c : s) {
        if (c == L'\r') {
            Eol e = f.eol;
            if (e == Mixed) {
                if (lines >= f.breaks.size())
                    fail(ERROR_INVALID_PARAMETER);
                e = (Eol)f.breaks[lines++];
            }
            if (e != LF)
                chunk += L'\r';
            if (e != CR)
                chunk += L'\n';
        } else
            chunk += c;
        if (chunk.size() >= 32768 && !IS_HIGH_SURROGATE(c))
            flush();
    }
    flush();
    if (f.eol == Mixed && lines != f.breaks.size())
        fail(ERROR_INVALID_PARAMETER);
    if (GetFileSize(h, nullptr) > MaxFile)
        fail(ERROR_FILE_TOO_LARGE);
}
} // namespace
Str decode(const Bytes& raw, Enc e, Format& f) {
    f = Format{};
    if (raw.size() > MaxFile)
        fail(ERROR_FILE_TOO_LARGE);
    int n = (int)raw.size();
    PCSTR p = raw.data();
    Enc sig = n >= 3 && !memcmp(p, "\xef\xbb\xbf", 3) ? Bom
              : n >= 2 && !memcmp(p, "\xff\xfe", 2)   ? LE
              : n >= 2 && !memcmp(p, "\xfe\xff", 2)   ? BE
                                                      : Auto;
    if (e == Auto)
        e = sig == Auto ? Utf8 : sig;
    if (e == Utf8 && sig == Bom)
        e = Bom;
    if (e == sig) {
        int skip = e == Bom ? 3 : 2;
        p += skip;
        n -= skip;
    } else if (e == Bom)
        fail(ERROR_NO_UNICODE_TRANSLATION);
    f.enc = e;
    Str s;
    if (e == LE || e == BE) {
        f.bom16 = e == sig;
        if (n % 2)
            fail(ERROR_NO_UNICODE_TRANSLATION);
        s.resize(n / 2);
        if (n)
            memcpy(s.data(), p, n);
        if (e == BE)
            for (auto& c : s)
                c = (wchar_t)((c >> 8) | (c << 8));
    } else {
        s = wide(p, n, page(e));
        if ((e == Korean || e == Ansi) && narrow(s.data(), (int)s.size(), page(e)) != raw)
            fail(ERROR_NO_UNICODE_TRANSLATION);
    }
    validate(s.data(), s.size());
    size_t write = 0, count = 0;
    for (size_t i = 0; i < s.size(); i++) {
        wchar_t c = s[i];
        if (c == L'\r' || c == L'\n') {
            Eol kind = c == L'\n' ? LF : CR;
            if (kind == CR && i + 1 < s.size() && s[i + 1] == L'\n') {
                i++;
                kind = Win;
            }
            if (!count)
                f.eol = kind;
            if (f.eol != kind && f.eol != Mixed) {
                f.breaks.assign(count, (char)f.eol);
                f.eol = Mixed;
            }
            if (f.eol == Mixed)
                f.breaks += (char)kind;
            count++;
            c = L'\r';
        }
        s[write++] = c;
    }
    s.resize(write);
    return s;
}
Stamp inspect(const Str& path) {
    HANDLE h = CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES,
                           FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                           FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (h == INVALID_HANDLE_VALUE && GetLastError() == ERROR_FILE_NOT_FOUND)
        return {};
    File file(h);
    return statHandle(h);
}
Str load(Doc& d, Enc e) {
    File file(CreateFileW(d.path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                          FILE_FLAG_SEQUENTIAL_SCAN, nullptr));
    if (GetFileType(file.h) != FILE_TYPE_DISK)
        fail(ERROR_INVALID_NAME);
    d.stamp = statHandle(file.h);
    if (d.stamp.sizeHi || d.stamp.sizeLo > MaxFile)
        fail(ERROR_FILE_TOO_LARGE);
    Bytes bytes(d.stamp.sizeLo, 0);
    DWORD done = 0;
    require(ReadFile(file.h, bytes.data(), d.stamp.sizeLo, &done, nullptr) != 0);
    if (done != d.stamp.sizeLo)
        fail(ERROR_READ_FAULT);
    return decode(bytes, e, d.fmt);
}
void save(Doc& d, const Str& s, const Stamp& expected) {
    PC path = d.path.c_str();
    if (expected.exists) {
        DWORD attrs = GetFileAttributesW(path);
        require(attrs != INVALID_FILE_ATTRIBUTES);
        if (attrs & (FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY))
            fail(ERROR_ACCESS_DENIED);
    }
    Str temp;
    HANDLE h = INVALID_HANDLE_VALUE;
    for (unsigned i = 0; i < 64; i++) {
        temp = folder(d.path) + L".jit-" + std::to_wstring(GetCurrentProcessId()) + L"-" +
               std::to_wstring(GetTickCount64() + i) + L".tmp";
        h = CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h != INVALID_HANDLE_VALUE || GetLastError() != ERROR_FILE_EXISTS)
            break;
    }
    try {
        File file(h);
        encode(h, s, d.fmt);
        require(FlushFileBuffers(h) != 0);
        file.close();
        if (!(inspect(d.path) == expected))
            fail(ERROR_REVISION_MISMATCH);
        if (expected.exists) {
            Str backup = temp + L".bak";
            if (GetFileAttributesW(backup.c_str()) != INVALID_FILE_ATTRIBUTES)
                fail(ERROR_ALREADY_EXISTS);
            if (!ReplaceFileW(path, temp.c_str(), backup.c_str(), 0, nullptr, nullptr)) {
                DWORD err = GetLastError();
                if (GetFileAttributesW(backup.c_str()) != INVALID_FILE_ATTRIBUTES &&
                    !MoveFileW(backup.c_str(), path))
                    fail(err, backup);
                fail(err);
            }
            DeleteFileW(backup.c_str());
        } else
            require(MoveFileW(temp.c_str(), path) != 0);
    } catch (...) {
        if (h != INVALID_HANDLE_VALUE)
            DeleteFileW(temp.c_str());
        throw;
    }
    d.stamp = inspect(d.path);
}
