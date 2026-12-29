#pragma once
#include "core.h"
#include <ole2.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <richedit.h>
#include <tom.h>
#include <dwmapi.h>
#include <iterator>
#include <memory>
enum Action {
    New = 200,
    Window,
    Open,
    OpenAs,
    Save,
    SaveAs,
    Associations,
    Defaults,
    Quit,
    Undo,
    Redo,
    Cut,
    Copy,
    Paste,
    Del,
    All,
    Find,
    Next,
    Prev,
    Replace,
    Jump,
    Date,
    Wrap,
    Status,
    Font,
    In,
    Out,
    Reset,
    System,
    Light,
    Dark,
    KoreanUI,
    EnglishUI,
    About
};
inline constexpr PC AppTitle = L"JIT NOTEPAD";
inline constexpr PC ClassName = L"JITNotepad.Main";
struct Prefs {
    int lang = 0, theme = 0, pt = 12, x = CW_USEDEFAULT, y = CW_USEDEFAULT, w = 0, h = 0;
    bool wrap = false, bar = true;
    wchar_t face[LF_FACESIZE] = L"Consolas";
    Str path;
    void read();
    void write(HWND);
};
struct App {
    HINSTANCE inst{};
    HWND win{}, ed{}, status{}, search{};
    HFONT label{}, heading{};
    Prefs prefs;
    int dpi = 96, zoom = 100, dialog = 0;
    bool dark = false, contrast = false, dirty = false, match = false, whole = false, replacing = false;
    DWORD line = 1, col = 1;
    Enc encoding = Auto;
    Eol ending = Win;
    Str needle, replacement;
    Doc doc;
    PC tr(PC ko, PC en) const { return prefs.lang == 1 ? ko : en; }
    int px(int n) const { return MulDiv(n, dpi, 96); }
    LRESULT send(UINT msg, WPARAM w = 0, LPARAM l = 0) const { return SendMessageW(ed, msg, w, l); }
    int message(const Str& s, UINT flags = MB_ICONINFORMATION) const {
        return MessageBoxW(win, s.c_str(), AppTitle, flags);
    }
    void report(const Error&);
    void menu();
    void caption();
    void layout();
    void theme();
    void format(HWND);
    void position();
    void queuePosition();
    void draw(DRAWITEMSTRUCT*);
    void installText(const Str&, Doc&&);
    Str contents();
    void open(Str path, bool force = false);
    bool store(bool as);
    bool confirm();
    void action(int);
    void spawn(const Str&);
    void drop(HDROP);
    void select(long a, long b);
    CHARRANGE selection();
    void find(bool reverse = false, bool replace = false, bool all = false);
    void findBox(bool);
    void go(long);
    INT_PTR modal(int);
    INT_PTR handleDialog(HWND, UINT, WPARAM);
    LRESULT handle(UINT, WPARAM, LPARAM);
};
extern App app;
INT_PTR CALLBACK dialogProc(HWND, UINT, WPARAM, LPARAM);
LRESULT CALLBACK editProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
inline PC encNames[] = {L"UTF-8", L"UTF-8 BOM", L"UTF-16 LE", L"UTF-16 BE", L"CP949", L"ANSI"};
inline PC eolNames[] = {L"CRLF", L"LF", L"CR", L"Mixed"};
