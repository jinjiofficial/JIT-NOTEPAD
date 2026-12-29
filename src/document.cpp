#include "ui.h"
void App::report(const Error& e) {
    wchar_t buf[1024]{};
    FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, e.code, 0, buf, 1024,
                   nullptr);
    PC text = buf;
    if (e.code == ERROR_NO_UNICODE_TRANSLATION)
        text = tr(L"이 인코딩으로 문자를 정확히 변환할 수 없습니다. 다른 인코딩을 선택하세요.",
                  L"Lossless conversion failed. Choose another encoding.");
    if (e.code == ERROR_INVALID_DATA)
        text = tr(L"지원하지 않는 문자 또는 NUL이 포함되어 있습니다.",
                  L"The file contains NUL or unsupported text.");
    if (e.code == ERROR_FILE_TOO_LARGE)
        text = tr(L"파일 한도는 128 MiB입니다.", L"The file limit is 128 MiB.");
    if (e.code == ERROR_REVISION_MISMATCH)
        text = tr(L"저장 중 파일이 변경되었습니다. 다시 확인하세요.",
                  L"File changed during save. Check the file and retry.");
    message(Str(text) + L"\n" + e.detail + L" (" + std::to_wstring(e.code) + L")", MB_ICONERROR);
}
static Str extract(HWND h) {
    GETTEXTLENGTHEX length{GTL_NUMCHARS | GTL_PRECISE, 1200};
    LRESULT n = SendMessageW(h, EM_GETTEXTLENGTHEX, (WPARAM)&length, 0);
    if (n < 0 || (size_t)n > MaxFile)
        fail(ERROR_FILE_TOO_LARGE);
    Str s(n + 1, 0);
    GETTEXTEX get{(DWORD)(s.size() * 2), GT_DEFAULT, 1200, nullptr, nullptr};
    if (SendMessageW(h, EM_GETTEXTEX, (WPARAM)&get, (LPARAM)s.data()) != n)
        fail(ERROR_INVALID_DATA);
    s.resize(n);
    return s;
}
Str App::contents() {
    return extract(ed);
}
void App::select(long a, long b) {
    CHARRANGE sel{a, b};
    send(EM_EXSETSEL, 0, (LPARAM)&sel);
    send(EM_SCROLLCARET);
}
CHARRANGE App::selection() {
    CHARRANGE sel{};
    send(EM_EXGETSEL, 0, (LPARAM)&sel);
    return sel;
}
struct Verify {
    const Str* source;
    size_t offset = 0;
    bool afterCR = false;
};
// Linear validation without a second document-sized allocation. SF_TEXT exposes CRLF.
static DWORD CALLBACK verifyStream(DWORD_PTR cookie, LPBYTE bytes, LONG size, LONG* read) {
    auto& v = *reinterpret_cast<Verify*>(cookie);
    if (size % 2)
        return ERROR_INVALID_DATA;
    for (LONG i = 0; i < size; i += 2) {
        wchar_t c;
        memcpy(&c, bytes + i, 2);
        if (v.afterCR && c == L'\n') {
            v.afterCR = false;
            continue;
        }
        v.afterCR = c == L'\r';
        if (v.offset >= v.source->size() || (*v.source)[v.offset++] != c)
            return ERROR_INVALID_DATA;
    }
    *read = size;
    return 0;
}
static DWORD CALLBACK inputStream(DWORD_PTR cookie, LPBYTE bytes, LONG size, LONG* read) {
    auto& v = *reinterpret_cast<Verify*>(cookie);
    size_t units = std::min((size_t)size / 2, v.source->size() - v.offset);
    if (units && IS_HIGH_SURROGATE((*v.source)[v.offset + units - 1]))
        --units;
    *read = (LONG)units * 2;
    memcpy(bytes, v.source->data() + v.offset, *read);
    v.offset += units;
    return 0;
}
void App::installText(const Str& s, Doc&& next) {
    // Stage in a separate control. A failed import must leave the old undo stack intact.
    HWND h = CreateWindowExW(WS_EX_ACCEPTFILES, MSFTEDIT_CLASS, L"",
                             WS_CHILD | WS_TABSTOP | ES_MULTILINE | ES_NOHIDESEL | ES_AUTOVSCROLL |
                                 ES_AUTOHSCROLL | ES_NOOLEDRAGDROP | WS_VSCROLL | WS_HSCROLL,
                             0, 0, px(720), px(480), win, (HMENU)1, inst, nullptr);
    require(h != nullptr);
    try {
        if (SendMessageW(h, EM_SETTEXTMODE, TM_PLAINTEXT | TM_MULTILEVELUNDO | TM_MULTICODEPAGE, 0))
            fail(ERROR_INVALID_DATA);
        SendMessageW(h, EM_EXLIMITTEXT, 0, MaxFile);
        SendMessageW(h, EM_SETTARGETDEVICE, 0, prefs.wrap ? 0 : 1);
        SendMessageW(h, EM_SETUNDOLIMIT, 100, 0);
        format(h);
        if (!s.empty()) {
            Verify input{&s};
            EDITSTREAM reader{(DWORD_PTR)&input, 0, inputStream};
            SendMessageW(h, WM_SETREDRAW, FALSE, 0);
            SendMessageW(h, EM_STREAMIN, SF_TEXT | SF_UNICODE, (LPARAM)&reader);
            if (reader.dwError || input.offset != s.size())
                fail(ERROR_INVALID_DATA);
            SendMessageW(h, WM_SETREDRAW, TRUE, 0);
            // Verify the native control accepted every UTF-16 unit before swapping.
            Verify verify{&s};
            EDITSTREAM stream{(DWORD_PTR)&verify, 0, verifyStream};
            SendMessageW(h, EM_STREAMOUT, SF_TEXT | SF_UNICODE, (LPARAM)&stream);
            if (stream.dwError || verify.offset != s.size())
                fail(ERROR_INVALID_DATA);
        }
        require(SetWindowSubclass(h, editProc, 1, 0) != 0);
    } catch (...) {
        DestroyWindow(h);
        throw;
    }
    if (ed)
        DestroyWindow(ed);
    ed = h;
    doc = std::move(next);
    send(EM_EMPTYUNDOBUFFER);
    send(EM_SETMODIFY, 0);
    send(EM_SETEVENTMASK, 0, ENM_CHANGE | ENM_SELCHANGE);
    dirty = false;
    caption();
    layout();
    ShowWindow(ed, SW_SHOW);
    select(0, 0);
    SetFocus(ed);
    position();
}
static Str choose(HWND owner, bool save, const Str& current, bool ko) {
    Str buf(32768, 0);
    if (save)
        lstrcpynW(buf.data(), current.c_str(), (int)buf.size());
    OPENFILENAMEW o{sizeof(o)};
    o.hwndOwner = owner;
    o.lpstrFile = buf.data();
    o.nMaxFile = (DWORD)buf.size();
    o.lpstrFilter = ko ? L"텍스트 문서 (*.txt)\0*.txt\0모든 파일 (*.*)\0*.*\0"
                       : L"Text files (*.txt)\0*.txt\0All files (*.*)\0*.*\0";
    o.nFilterIndex = save && current.empty() ? 1 : 2;
    o.lpstrDefExt = save && current.empty() ? L"txt" : nullptr;
    o.Flags = OFN_EXPLORER | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_DONTADDTORECENT | OFN_HIDEREADONLY |
              (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
    if (!(save ? GetSaveFileNameW(&o) : GetOpenFileNameW(&o))) {
        if (auto err = CommDlgExtendedError())
            fail(err);
        return {};
    }
    buf.resize(wcslen(buf.c_str()));
    return absolute(buf.c_str());
}
void App::open(Str path, bool force) {
    if (path.empty())
        path = choose(win, false, {}, prefs.lang == 1);
    if (path.empty() || !confirm())
        return;
    Doc next;
    next.path = std::move(path);
    auto info = inspect(next.path);
    if (!info.exists)
        fail(ERROR_FILE_NOT_FOUND, next.path);
    if (info.sizeHi || info.sizeLo > MaxFile)
        fail(ERROR_FILE_TOO_LARGE);
    if (info.sizeLo > 16 * 1024 * 1024 &&
        message(tr(L"큰 파일은 여는 데 시간이 걸릴 수 있습니다. 계속할까요?",
                   L"Large files may take time to load. Continue?"),
                MB_OKCANCEL | MB_ICONWARNING) != IDOK)
        return;
    Str text;
    for (;;) {
        encoding = Auto;
        ending = Win;
        if (force && modal(10) != IDOK)
            return;
        try {
            text = load(next, encoding);
            break;
        } catch (const Error& e) {
            if (e.code != ERROR_NO_UNICODE_TRANSLATION && e.code != ERROR_INVALID_DATA)
                throw;
            if (message(tr(L"텍스트를 정확히 읽을 수 없습니다. 인코딩을 직접 지정할까요?",
                           L"Cannot decode this text. Choose the encoding manually?"),
                        MB_YESNO | MB_ICONWARNING) != IDYES)
                return;
            force = true;
        }
    }
    installText(text, std::move(next));
}
bool App::store(bool as) {
    as = as || doc.path.empty();
    Doc next;
    next.path = as ? choose(win, true, doc.path, prefs.lang == 1) : doc.path;
    if (next.path.empty())
        return false;
    auto current = inspect(next.path);
    if (!_wcsicmp(next.path.c_str(), doc.path.c_str()) && !(current == doc.stamp)) {
        if (message(tr(L"파일이 외부에서 변경되었거나 삭제되었습니다. 현재 내용으로 덮어쓸까요?",
                       L"The file changed outside JIT NOTEPAD or was deleted. Overwrite it?"),
                    MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING) != IDYES)
            return false;
    }
    Str text = contents();
    encoding = doc.fmt.enc;
    ending = doc.fmt.eol;
    if (ending == Mixed && (size_t)std::count(text.begin(), text.end(), L'\r') != doc.fmt.breaks.size()) {
        if (message(tr(L"혼합 줄바꿈의 개수가 변경되었습니다. 저장할 줄바꿈 형식을 선택하세요.",
                       L"The number of mixed line breaks changed. Choose a line ending before saving."),
                    MB_OKCANCEL) != IDOK)
            return false;
        ending = Win;
        as = true;
    }
    if (as && modal(10) != IDOK)
        return false;
    next.fmt.enc = encoding;
    next.fmt.eol = ending;
    next.fmt.bom16 = encoding != doc.fmt.enc || doc.fmt.bom16;
    if (ending == Mixed)
        next.fmt.breaks = doc.fmt.breaks;
    save(next, text, current);
    doc = std::move(next);
    dirty = false;
    send(EM_SETMODIFY, 0);
    caption();
    position();
    return true;
}
bool App::confirm() {
    if (!dirty)
        return true;
    if (doc.path.empty() && !send(WM_GETTEXTLENGTH))
        return true;
    if (!doc.path.empty()) {
        try {
            Doc disk;
            disk.path = doc.path;
            if (inspect(doc.path) == doc.stamp && load(disk, doc.fmt.enc) == contents())
                return true;
        } catch (...) { /* Ask the user if the disk comparison was unavailable. */
        }
    }
    Str name = doc.path.empty() ? tr(L"제목 없음", L"Untitled") : doc.path;
    int choice =
        message(name + tr(L"\n변경 내용을 저장할까요?", L"\nSave changes?"), MB_YESNOCANCEL | MB_ICONWARNING);
    return choice == IDNO || (choice == IDYES && store(false));
}
void App::spawn(const Str& path) {
    Str exe = executable(), cmd = L"\"" + exe + L"\"";
    if (!path.empty())
        cmd += L" \"" + path + L"\"";
    PROCESS_INFORMATION pi{};
    STARTUPINFOW si{sizeof(si)};
    require(CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi) !=
            0);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
}
void App::drop(HDROP h) {
    std::vector<Str> files;
    try {
        UINT count = DragQueryFileW(h, 0xffffffff, nullptr, 0);
        for (UINT i = 0; i < count; i++) {
            Str path(DragQueryFileW(h, i, nullptr, 0) + 1, 0);
            if (DragQueryFileW(h, i, path.data(), (UINT)path.size()))
                files.push_back(absolute(path.c_str()));
        }
    } catch (...) {
        DragFinish(h);
        throw;
    }
    DragFinish(h);
    if (files.empty())
        return;
    for (size_t i = 1; i < files.size(); i++)
        spawn(files[i]);
    open(files[0]);
}
