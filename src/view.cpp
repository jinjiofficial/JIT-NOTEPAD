#include "ui.h"

void Prefs::read() {
    auto dir = folder(executable());
    if (GetFileAttributesW((dir + L"installed.flag").c_str()) != INVALID_FILE_ATTRIBUTES) {
        wchar_t local[MAX_PATH]{};
        if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, local))) {
            dir = Str(local) + L"\\JIT STUDIO\\JIT NOTEPAD\\";
            SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr);
        }
    }
    path = dir + L"JITNotepad.ini";
    auto get = [&](PC k, int fallback) {
        return (int)GetPrivateProfileIntW(L"Editor", k, fallback, path.c_str());
    };
    lang = get(L"Language", PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_KOREAN ? 1 : 2) == 1 ? 1 : 2;
    theme = std::clamp(get(L"Theme", 0), 0, 2);
    wrap = get(L"Wrap", 0) != 0;
    bar = get(L"Status", 1) != 0;
    pt = std::clamp(get(L"Points", 12), 6, 144);
    GetPrivateProfileStringW(L"Editor", L"Font", L"Consolas", face, LF_FACESIZE, path.c_str());
    x = get(L"X", CW_USEDEFAULT);
    y = get(L"Y", CW_USEDEFAULT);
    w = get(L"Width", 0);
    h = get(L"Height", 0);
    if (w < 320 || h < 180 || w > 32768 || h > 32768 || x < -100000 || x > 100000 || y < -100000 ||
        y > 100000 || !MonitorFromPoint({x + 96, y + 18}, MONITOR_DEFAULTTONULL)) {
        x = y = CW_USEDEFAULT;
        w = h = 0;
    }
}
void Prefs::write(HWND win) {
    WINDOWPLACEMENT p{sizeof(p)};
    if (!GetWindowPlacement(win, &p))
        return;
    auto r = p.rcNormalPosition;
    HANDLE f =
        CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f != INVALID_HANDLE_VALUE) {
        DWORD n;
        WriteFile(f, "\xff\xfe", 2, &n, nullptr);
        CloseHandle(f);
    }
    auto put = [&](PC k, int v) {
        WritePrivateProfileStringW(L"Editor", k, std::to_wstring(v).c_str(), path.c_str());
    };
    put(L"X", r.left);
    put(L"Y", r.top);
    put(L"Width", r.right - r.left);
    put(L"Height", r.bottom - r.top);
    put(L"Language", lang);
    put(L"Theme", theme);
    put(L"Wrap", wrap);
    put(L"Status", bar);
    put(L"Points", pt);
    WritePrivateProfileStringW(L"Editor", L"Font", face, path.c_str());
}
void App::menu() {
    HMENU m = CreateMenu(), sub{};
    auto top = [&](PC ko, PC en) {
        sub = CreatePopupMenu();
        AppendMenuW(m, MF_POPUP, (UINT_PTR)sub, tr(ko, en));
    };
    auto item = [&](int id, PC ko, PC en, bool check = false) {
        AppendMenuW(sub, MF_STRING | (check ? MF_CHECKED : 0), id, tr(ko, en));
    };
    auto sep = [&] { AppendMenuW(sub, MF_SEPARATOR, 0, nullptr); };
    top(L"파일(&F)", L"&File");
    item(New, L"새 문서(&N)\tCtrl+N", L"&New\tCtrl+N");
    item(Window, L"새 창(&W)\tCtrl+Shift+N", L"New &window\tCtrl+Shift+N");
    item(Open, L"열기(&O)…\tCtrl+O", L"&Open…\tCtrl+O");
    item(OpenAs, L"인코딩 지정 열기(&E)…", L"Open with &encoding…");
    item(Save, L"저장(&S)\tCtrl+S", L"&Save\tCtrl+S");
    item(SaveAs, L"다른 이름으로 저장(&A)…\tCtrl+Shift+S", L"Save &as…\tCtrl+Shift+S");
    sep();
    item(Associations, L"연결 프로그램 등록(&R)…", L"&Register file types…");
    item(Defaults, L"Windows 기본 앱 설정(&D)", L"Windows &default apps");
    sep();
    item(Quit, L"끝내기(&X)\tAlt+F4", L"E&xit\tAlt+F4");
    top(L"편집(&E)", L"&Edit");
    item(Undo, L"실행 취소(&U)\tCtrl+Z", L"&Undo\tCtrl+Z");
    item(Redo, L"다시 실행(&R)\tCtrl+Y", L"&Redo\tCtrl+Y");
    sep();
    item(Cut, L"잘라내기(&T)\tCtrl+X", L"Cu&t\tCtrl+X");
    item(Copy, L"복사(&C)\tCtrl+C", L"&Copy\tCtrl+C");
    item(Paste, L"붙여넣기(&P)\tCtrl+V", L"&Paste\tCtrl+V");
    item(Del, L"삭제(&D)\tDel", L"&Delete\tDel");
    item(All, L"모두 선택(&A)\tCtrl+A", L"Select &all\tCtrl+A");
    sep();
    item(Find, L"찾기(&F)…\tCtrl+F", L"&Find…\tCtrl+F");
    item(Next, L"다음 찾기(&N)\tF3", L"Find &next\tF3");
    item(Prev, L"이전 찾기(&V)\tShift+F3", L"Find pre&vious\tShift+F3");
    item(Replace, L"바꾸기(&H)…\tCtrl+H", L"Re&place…\tCtrl+H");
    item(Jump, L"줄 이동(&G)…\tCtrl+G", L"&Go to…\tCtrl+G");
    sep();
    item(Date, L"시간/날짜(&I)\tF5", L"Time/&date\tF5");
    top(L"보기(&V)", L"&View");
    item(Wrap, L"자동 줄바꿈(&W)", L"&Word wrap", prefs.wrap);
    item(Status, L"상태 표시줄(&S)", L"&Status bar", prefs.bar);
    item(Font, L"글꼴(&F)…", L"&Font…");
    sep();
    item(In, L"확대(&I)\tCtrl++", L"Zoom &in\tCtrl++");
    item(Out, L"축소(&O)\tCtrl+-", L"Zoom &out\tCtrl+-");
    item(Reset, L"기본 배율(&R)\tCtrl+0", L"&Reset zoom\tCtrl+0");
    sep();
    item(System, L"시스템 테마(&T)", L"System &theme", prefs.theme == 0);
    item(Light, L"라이트(&L)", L"&Light", prefs.theme == 1);
    item(Dark, L"다크(&D)", L"&Dark", prefs.theme == 2);
    sep();
    item(KoreanUI, L"한국어(&K)", L"한국어 (&K)", prefs.lang == 1);
    item(EnglishUI, L"&English", L"&English", prefs.lang == 2);
    top(L"도움말(&H)", L"&Help");
    item(About, L"JIT NOTEPAD 정보(&A)…", L"&About JIT NOTEPAD…");
    HMENU old = GetMenu(win);
    SetMenu(win, m);
    if (old)
        DestroyMenu(old);
    DrawMenuBar(win);
}
void App::caption() {
    Str name =
        doc.path.empty() ? tr(L"제목 없음", L"Untitled") : doc.path.substr(doc.path.find_last_of(L'\\') + 1);
    SetWindowTextW(win, ((dirty ? L"*" : L"") + name + L" - JIT NOTEPAD").c_str());
}
void App::layout() {
    if (!ed || IsIconic(win))
        return;
    RECT r;
    GetClientRect(win, &r);
    int sh = prefs.bar ? px(30) : 0;
    MoveWindow(status, 0, r.bottom - sh, r.right, sh, TRUE);
    ShowWindow(status, prefs.bar ? SW_SHOWNA : SW_HIDE);
    int pad = px(12);
    MoveWindow(ed, pad, pad, std::max(1L, r.right - 2 * pad), std::max(1L, r.bottom - sh - 2 * pad), TRUE);
    InvalidateRect(win, nullptr, TRUE);
}
void App::format(HWND target) {
    BOOL modified = (BOOL)SendMessageW(target, EM_GETMODIFY, 0, 0);
    COLORREF bg = contrast ? GetSysColor(COLOR_WINDOW) : dark ? RGB(24, 24, 24) : RGB(255, 255, 255);
    SendMessageW(target, EM_SETBKGNDCOLOR, 0, bg);
    CHARFORMAT2W cf{};
    cf.cbSize = sizeof(cf);
    cf.dwMask = CFM_FACE | CFM_SIZE | CFM_COLOR | CFM_CHARSET;
    cf.bCharSet = DEFAULT_CHARSET;
    cf.yHeight = prefs.pt * 20;
    cf.crTextColor = contrast ? GetSysColor(COLOR_WINDOWTEXT) : dark ? RGB(245, 245, 245) : RGB(24, 24, 24);
    lstrcpynW(cf.szFaceName, prefs.face, LF_FACESIZE);
    SendMessageW(target, EM_SETCHARFORMAT, SCF_ALL, (LPARAM)&cf);
    SendMessageW(target, EM_SETCHARFORMAT, SCF_DEFAULT, (LPARAM)&cf);
    SendMessageW(target, EM_SETZOOM, zoom, 100);
    SendMessageW(target, EM_SETMODIFY, modified, 0);
}
void App::theme() {
    HIGHCONTRASTW hc{sizeof(hc)};
    SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0);
    contrast = (hc.dwFlags & HCF_HIGHCONTRASTON) != 0;
    DWORD light = 1, n = sizeof(light);
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                 L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &light, &n);
    dark = !contrast && (prefs.theme == 2 || (!prefs.theme && !light));
    BOOL use = dark;
    DwmSetWindowAttribute(win, 20, &use, sizeof(use));
    if (label)
        DeleteObject(label);
    if (heading)
        DeleteObject(heading);
    auto font = [&](int size) {
        return CreateFontW(-px(size), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY,
                           0, L"JIT Sans");
    };
    label = font(14);
    heading = font(20);
    if (ed) {
        format(ed);
        layout();
        position();
    }
}
void App::draw(DRAWITEMSTRUCT* d) {
    HDC dc = d->hDC;
    auto rect = d->rcItem;
    auto fill = [&](RECT r, COLORREF c) {
        SetDCBrushColor(dc, c);
        FillRect(dc, &r, (HBRUSH)GetStockObject(DC_BRUSH));
    };
    fill(rect, contrast ? GetSysColor(COLOR_WINDOW) : dark ? RGB(8, 8, 8) : RGB(245, 245, 245));
    fill({0, 0, rect.right, 1}, contrast ? GetSysColor(COLOR_WINDOWTEXT)
                                : dark   ? RGB(54, 54, 54)
                                         : RGB(216, 216, 216));
    if (!contrast)
        fill({px(12), px(9), px(15), px(21)}, RGB(6, 182, 212));
    auto old = SelectObject(dc, label);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, contrast ? GetSysColor(COLOR_WINDOWTEXT) : dark ? RGB(216, 216, 216) : RGB(54, 54, 54));
    int end = rect.right - px(12);
    auto right = [&](const Str& t) {
        SIZE sz{};
        GetTextExtentPoint32W(dc, t.c_str(), (int)t.size(), &sz);
        RECT box{end - sz.cx, 0, end, rect.bottom};
        DrawTextW(dc, t.c_str(), -1, &box, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
        end -= sz.cx + px(24);
    };
    right(std::to_wstring(zoom) + L"%");
    right(eolNames[doc.fmt.eol]);
    right(encNames[doc.fmt.enc]);
    Str loc = tr(L"줄 ", L"Ln ") + std::to_wstring(line) + tr(L"   열 ", L"   Col ") + std::to_wstring(col);
    RECT left{px(24), 0, end, rect.bottom};
    DrawTextW(dc, loc.c_str(), -1, &left, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
    SelectObject(dc, old);
}
// TOM paragraphs stay stable across soft wraps.
static ITextRange* range(HWND ed, long pos) {
    IUnknown* ole = nullptr;
    ITextDocument* doc = nullptr;
    ITextRange* r = nullptr;
    const IID iid = {0x8cc497c0, 0xa1df, 0x11ce, {0x80, 0x98, 0x00, 0xaa, 0x00, 0x47, 0xbe, 0x5d}};
    if (SendMessageW(ed, EM_GETOLEINTERFACE, 0, (LPARAM)&ole) && ole) {
        if (SUCCEEDED(ole->QueryInterface(iid, (void**)&doc))) {
            doc->Range(pos, pos, &r);
            doc->Release();
        }
        ole->Release();
    }
    return r;
}
void App::queuePosition() {
    if (!ed || !prefs.bar)
        return;
    // Avoid an O(document) TOM paragraph query for every keystroke of a wrapped file.
    if (prefs.wrap && selection().cpMax > 65536 && SetTimer(win, 1, 60, nullptr))
        return;
    position();
}
void App::position() {
    if (!ed || !prefs.bar)
        return;
    auto pos = selection().cpMax;
    long row = 0, base = 0;
    if (prefs.wrap) {
        if (auto r = range(ed, pos)) {
            r->GetIndex(tomParagraph, &row);
            r->StartOf(tomParagraph, tomMove, nullptr);
            r->GetStart(&base);
            r->Release();
        }
    }
    if (row <= 0) {
        row = (long)send(EM_EXLINEFROMCHAR, 0, pos) + 1;
        base = (long)send(EM_LINEINDEX, row - 1);
    }
    line = row;
    col = pos - base + 1;
    Str text = tr(L"줄 ", L"Ln ") + std::to_wstring(line) + tr(L" 열 ", L" Col ") + std::to_wstring(col) +
               L"   " + encNames[doc.fmt.enc] + L"   " + eolNames[doc.fmt.eol] + L"   " +
               std::to_wstring(zoom) + L"%";
    SetWindowTextW(status, text.c_str());
    InvalidateRect(status, nullptr, FALSE);
}
void App::go(long n) {
    if (auto r = range(ed, 0)) {
        long got = 0, pos = 0;
        if (n > 0 && SUCCEEDED(r->SetIndex(tomParagraph, n, tomMove))) {
            r->GetIndex(tomParagraph, &got);
            r->GetStart(&pos);
        }
        r->Release();
        if (got == n && n > 0) {
            select(pos, pos);
            return;
        }
    }
    message(tr(L"해당 줄이 없습니다.", L"Line number out of range."), MB_ICONWARNING);
}
