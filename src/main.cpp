#include "ui.h"
App app;
// Windows 10 before 1607 has no GetDpiForWindow.
static int windowDpi(HWND h) {
    using ForWindow = UINT(WINAPI*)(HWND);
    static auto dpi =
        reinterpret_cast<ForWindow>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow"));
    if (dpi && h)
        return (int)dpi(h);
    HDC dc = GetDC(nullptr);
    int value = dc ? GetDeviceCaps(dc, LOGPIXELSY) : 96;
    if (dc)
        ReleaseDC(nullptr, dc);
    return value;
}

void App::action(int id) {
    switch (id) {
    case New:
        if (confirm())
            installText({}, Doc{});
        break;
    case Window:
        spawn({});
        break;
    case Open:
    case OpenAs:
        open({}, id == OpenAs);
        break;
    case Save:
    case SaveAs:
        store(id == SaveAs);
        break;
    case Associations:
        modal(12);
        break;
    case Defaults:
        if ((INT_PTR)ShellExecuteW(win, L"open", L"ms-settings:defaultapps", nullptr, nullptr, SW_SHOW) <= 32)
            fail(ERROR_NO_ASSOCIATION);
        break;
    case Quit:
        SendMessageW(win, WM_CLOSE, 0, 0);
        break;
    case Undo:
        send(EM_UNDO);
        break;
    case Redo:
        send(EM_REDO);
        break;
    case Cut:
        send(WM_CUT);
        break;
    case Copy:
        send(WM_COPY);
        break;
    case Paste:
        send(EM_PASTESPECIAL, CF_UNICODETEXT);
        break;
    case Del:
        send(WM_CLEAR);
        break;
    case All:
        select(0, -1);
        break;
    case Find:
    case Replace:
        findBox(id == Replace);
        break;
    case Next:
    case Prev:
        find(id == Prev);
        break;
    case Jump:
        modal(11);
        break;
    case Date: {
        wchar_t time[128]{}, date[128]{};
        GetTimeFormatEx(nullptr, TIME_NOSECONDS, nullptr, nullptr, time, 128);
        GetDateFormatEx(nullptr, DATE_SHORTDATE, nullptr, nullptr, date, 128, nullptr);
        send(EM_REPLACESEL, TRUE, (LPARAM)(Str(time) + L" " + date).c_str());
        break;
    }
    case Font: {
        LOGFONTW lf{};
        lf.lfHeight = -MulDiv(prefs.pt, dpi, 72);
        lf.lfCharSet = DEFAULT_CHARSET;
        lstrcpynW(lf.lfFaceName, prefs.face, LF_FACESIZE);
        CHOOSEFONTW c{sizeof(c)};
        c.hwndOwner = win;
        c.lpLogFont = &lf;
        c.Flags = CF_SCREENFONTS | CF_INITTOLOGFONTSTRUCT | CF_LIMITSIZE | CF_NOVERTFONTS | CF_NOSTYLESEL;
        c.nSizeMin = 6;
        c.nSizeMax = 144;
        if (ChooseFontW(&c)) {
            prefs.pt = std::clamp(c.iPointSize / 10, 6, 144);
            lstrcpynW(prefs.face, lf.lfFaceName, LF_FACESIZE);
            format(ed);
            position();
        }
        break;
    }
    case Wrap:
        prefs.wrap = !prefs.wrap;
        send(EM_SETTARGETDEVICE, 0, prefs.wrap ? 0 : 1);
        menu();
        layout();
        position();
        break;
    case Status:
        prefs.bar = !prefs.bar;
        menu();
        layout();
        position();
        break;
    case In:
    case Out:
    case Reset:
        zoom = id == Reset ? 100 : std::clamp(zoom + (id == In ? 10 : -10), 20, 500);
        send(EM_SETZOOM, zoom, 100);
        position();
        break;
    case System:
    case Light:
    case Dark:
        prefs.theme = id - System;
        menu();
        theme();
        break;
    case KoreanUI:
    case EnglishUI:
        prefs.lang = id - KoreanUI + 1;
        if (search)
            SendMessageW(search, WM_CLOSE, 0, 0);
        menu();
        position();
        caption();
        break;
    case About:
        modal(13);
        break;
    }
}
LRESULT CALLBACK editProc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR) {
    if (m == WM_MOUSEWHEEL && (LOWORD(w) & MK_CONTROL)) {
        SendMessageW(app.win, WM_COMMAND, GET_WHEEL_DELTA_WPARAM(w) > 0 ? In : Out, 0);
        return 0;
    }
    if (m == WM_DROPFILES || m == WM_CONTEXTMENU)
        return SendMessageW(app.win, m, w, l);
    return DefSubclassProc(h, m, w, l);
}
LRESULT App::handle(UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_CREATE: {
        dpi = windowDpi(win);
        if (!dpi)
            dpi = 96;
        status = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | SS_OWNERDRAW, 0, 0, 0, 0, win, (HMENU)2, inst,
                                 nullptr);
        require(status != nullptr);
        menu();
        theme();
        installText({}, Doc{});
        return 0;
    }
    case WM_SIZE:
        layout();
        return 0;
    case WM_GETMINMAXINFO:
        ((MINMAXINFO*)l)->ptMinTrackSize = {px(372), px(216)};
        return 0;
    case WM_SETFOCUS:
        if (ed)
            SetFocus(ed);
        return 0;
    case WM_DPICHANGED: {
        dpi = HIWORD(w);
        RECT r = *(RECT*)l;
        SetWindowPos(win, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        theme();
        return 0;
    }
    case WM_SETTINGCHANGE:
    case WM_THEMECHANGED:
        theme();
        return 0;
    case WM_ERASEBKGND: {
        RECT r;
        GetClientRect(win, &r);
        auto dc = (HDC)w;
        SetDCBrushColor(dc, contrast ? GetSysColor(COLOR_WINDOW)
                            : dark   ? RGB(24, 24, 24)
                                     : RGB(255, 255, 255));
        FillRect(dc, &r, (HBRUSH)GetStockObject(DC_BRUSH));
        return 1;
    }
    case WM_DRAWITEM:
        if (w == 2) {
            draw((DRAWITEMSTRUCT*)l);
            return TRUE;
        }
        break;
    case WM_TIMER:
        if (w == 1) {
            KillTimer(win, 1);
            position();
            return 0;
        }
        break;
    case WM_NOTIFY:
        if (((NMHDR*)l)->hwndFrom == ed && ((NMHDR*)l)->code == EN_SELCHANGE)
            queuePosition();
        break;
    case WM_DROPFILES:
        drop((HDROP)w);
        return 0;
    case WM_CONTEXTMENU:
        if ((HWND)w == ed) {
            POINT p{(short)LOWORD(l), (short)HIWORD(l)};
            if (l == -1) {
                GetCaretPos(&p);
                ClientToScreen(ed, &p);
            }
            HMENU sub = GetSubMenu(GetMenu(win), 1);
            TrackPopupMenu(sub, TPM_RIGHTBUTTON, p.x, p.y, 0, win, nullptr);
            return 0;
        }
        break;
    case WM_INITMENUPOPUP:
        if ((HMENU)w == GetSubMenu(GetMenu(win), 1)) {
            auto enable = [&](int id, bool on) {
                EnableMenuItem((HMENU)w, id, MF_BYCOMMAND | (on ? MF_ENABLED : MF_GRAYED));
            };
            auto sel = selection();
            enable(Undo, send(EM_CANUNDO) != 0);
            enable(Redo, send(EM_CANREDO) != 0);
            for (int id : {Cut, Copy, Del})
                enable(id, sel.cpMin != sel.cpMax);
            enable(Paste, IsClipboardFormatAvailable(CF_UNICODETEXT) != FALSE);
        }
        return 0;
    case WM_COMMAND:
        if (l) {
            if ((HWND)l == ed && HIWORD(w) == EN_CHANGE) {
                if (!dirty) {
                    dirty = true;
                    caption();
                }
                queuePosition();
            }
            if ((HWND)l == ed && (HIWORD(w) == EN_MAXTEXT || HIWORD(w) == EN_ERRSPACE))
                message(tr(L"입력을 모두 반영하지 못했습니다. 문서 크기와 메모리를 확인하세요.",
                           L"Input was truncated. Check document size and memory."),
                        MB_ICONERROR);
        } else
            action(LOWORD(w));
        return 0;
    case WM_QUERYENDSESSION:
        return confirm();
    case WM_CLOSE:
        if (confirm()) {
            prefs.write(win);
            DestroyWindow(win);
        }
        return 0;
    case WM_DESTROY:
        if (label)
            DeleteObject(label);
        if (heading)
            DeleteObject(heading);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(win, m, w, l);
}
static LRESULT CALLBACK windowProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_NCCREATE)
        app.win = h;
    try {
        return app.handle(m, w, l);
    } catch (const Error& e) {
        app.report(e);
    } catch (...) {
        MessageBoxW(h, L"Insufficient memory.", AppTitle, MB_ICONERROR);
    }
    return m == WM_CREATE ? -1 : 0;
}
static HACCEL shortcuts() {
    constexpr BYTE c = FCONTROL | FVIRTKEY, s = c | FSHIFT;
    ACCEL keys[] = {{c, 'N', New},
                    {s, 'N', Window},
                    {c, 'O', Open},
                    {c, 'S', Save},
                    {s, 'S', SaveAs},
                    {c, 'Z', Undo},
                    {c, 'Y', Redo},
                    {s, 'Z', Redo},
                    {c, 'X', Cut},
                    {c, 'C', Copy},
                    {c, 'V', Paste},
                    {c, 'A', All},
                    {c, 'F', Find},
                    {c, 'H', Replace},
                    {c, 'G', Jump},
                    {FVIRTKEY, VK_F3, Next},
                    {FVIRTKEY | FSHIFT, VK_F3, Prev},
                    {FVIRTKEY, VK_F5, Date},
                    {c, VK_OEM_PLUS, In},
                    {s, VK_OEM_PLUS, In},
                    {c, VK_ADD, In},
                    {c, VK_SUBTRACT, Out},
                    {c, VK_OEM_MINUS, Out},
                    {c, '0', Reset},
                    {c, VK_NUMPAD0, Reset},
                    {c, 'W', Quit}};
    return CreateAcceleratorTableW(keys, (int)std::size(keys));
}
static int run(HINSTANCE inst, int show) {
    app.inst = inst;
    int argc = 0;
    auto argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    require(argv != nullptr);
    if (argc == 2 && !wcscmp(argv[1], L"--unregister")) {
        unregisterApp();
        LocalFree(argv);
        return 0;
    }
    if (argc == 2 && !wcscmp(argv[1], L"--register-txt")) {
        TypeSet selected{types[0]};
        for (PC ext : types)
            if (ext != types[0] && registered(ext))
                selected.push_back(ext);
        associate(selected, contextMenu());
        LocalFree(argv);
        return 0;
    }
    auto& pref = app.prefs;
    pref.read();
    require(LoadLibraryExW(L"msftedit.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32) != nullptr);
    HRSRC font = FindResourceW(inst, MAKEINTRESOURCEW(2), RT_RCDATA);
    DWORD count = 0;
    auto fontHandle = AddFontMemResourceEx(LockResource(LoadResource(inst, font)), SizeofResource(inst, font),
                                           nullptr, &count);
    WNDCLASSEXW wc{sizeof(wc)};
    wc.hInstance = inst;
    wc.lpfnWndProc = windowProc;
    wc.lpszClassName = ClassName;
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    require(RegisterClassExW(&wc) != 0);
    app.dpi = windowDpi(nullptr);
    HWND win = CreateWindowExW(WS_EX_ACCEPTFILES, ClassName, AppTitle, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                               pref.x, pref.y, pref.w ? pref.w : app.px(912), pref.h ? pref.h : app.px(612),
                               nullptr, nullptr, inst, nullptr);
    if (!win)
        return 1;
    ShowWindow(win, show);
    UpdateWindow(win);
    for (int i = argc - 1; i > 0; i--) {
        try {
            Str p = absolute(argv[i]);
            if (i > 1)
                app.spawn(p);
            else
                app.open(p);
        } catch (const Error& e) {
            app.report(e);
        }
    }
    LocalFree(argv);
    HACCEL acc = shortcuts();
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (app.search && IsDialogMessageW(app.search, &msg))
            continue;
        if (!TranslateAcceleratorW(win, acc, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    DestroyAcceleratorTable(acc);
    if (fontHandle)
        RemoveFontMemResourceEx(fontHandle);
    return 0;
}
int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int show) {
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
    HRESULT init = OleInitialize(nullptr);
    int result = 1;
    try {
        result = run(inst, show);
    } catch (const Error& e) {
        app.report(e);
    } catch (...) {
        MessageBoxW(nullptr, L"Startup failed.", AppTitle, MB_ICONERROR);
    }
    if (SUCCEEDED(init))
        OleUninitialize();
    return result;
}
