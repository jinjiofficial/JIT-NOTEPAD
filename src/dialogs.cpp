#include "ui.h"

namespace {
Str value(HWND h, int id) {
    Str s(4097, 0);
    s.resize(GetDlgItemTextW(h, id, s.data(), (int)s.size()));
    return s;
}
Str licenseText(int id) {
    HRSRC resource = FindResourceW(app.inst, MAKEINTRESOURCEW(id), RT_RCDATA);
    PCSTR data = (PCSTR)LockResource(LoadResource(app.inst, resource));
    int size = SizeofResource(app.inst, resource);
    Str text(size, 0);
    text.resize(MultiByteToWideChar(CP_UTF8, 0, data, size, text.data(), size));
    Str lines;
    for (auto c : text) {
        if (c == L'\r')
            continue;
        if (c == L'\n')
            lines += L'\r';
        lines += c;
    }
    return lines;
}
} // namespace
INT_PTR CALLBACK dialogProc(HWND h, UINT msg, WPARAM w, LPARAM) {
    try {
        return app.handleDialog(h, msg, w);
    } catch (const Error& e) {
        app.report(e);
    } catch (...) {
        app.report({ERROR_NOT_ENOUGH_MEMORY, {}});
    }
    return TRUE;
}
INT_PTR App::modal(int id) {
    dialog = id;
    auto result = DialogBoxW(inst, MAKEINTRESOURCEW(id), win, dialogProc);
    dialog = 0;
    if (result == -1)
        fail();
    return result;
}
INT_PTR App::handleDialog(HWND h, UINT msg, WPARAM w) {
    int id = h == search ? 14 : dialog;
    auto set = [&](int i, PC ko, PC en) { SetDlgItemTextW(h, i, tr(ko, en)); };
    auto control = [&](int i, UINT m, WPARAM a = 0, LPARAM b = 0) {
        return SendDlgItemMessageW(h, i, m, a, b);
    };
    if (msg == WM_INITDIALOG) {
        set(IDOK, L"확인", L"OK");
        set(IDCANCEL, L"취소", L"Cancel");
        if (id == 10) {
            bool opening = encoding == Auto;
            SetWindowTextW(h,
                           opening ? tr(L"열기 옵션", L"Open options") : tr(L"저장 옵션", L"Save options"));
            set(100, L"인코딩(&E)", L"&Encoding");
            set(102, L"줄바꿈(&L)", L"&Line endings");
            for (PC s : encNames)
                control(101, CB_ADDSTRING, 0, (LPARAM)s);
            control(101, CB_SETCURSEL, opening ? Korean : encoding);
            for (int i = 0; i < (ending == Mixed ? 4 : 3); i++)
                control(103, CB_ADDSTRING, 0, (LPARAM)eolNames[i]);
            control(103, CB_SETCURSEL, ending);
            if (opening) {
                SetDlgItemTextW(h, 102, L"");
                ShowWindow(GetDlgItem(h, 103), SW_HIDE);
            }
        } else if (id == 11) {
            SetWindowTextW(h, tr(L"줄 이동", L"Go to line"));
            set(100, L"줄 번호(&L)", L"&Line number");
            SetDlgItemInt(h, 101, line, FALSE);
            control(101, EM_SETSEL, 0, -1);
        } else if (id == 12) {
            SetWindowTextW(h, tr(L"연결 프로그램 등록", L"Register file types"));
            set(100, L"목록에 표시할 확장자를 선택하세요. 기본 앱은 Windows 설정에서 직접 지정합니다.",
                L"Choose types to show in Open with. Set defaults separately in Windows Settings.");
            RECT r{};
            GetClientRect(GetDlgItem(h, 101), &r);
            control(101, LB_SETCOLUMNWIDTH, (r.right - 6) / 3);
            for (PC ext : types) {
                auto index = control(101, LB_ADDSTRING, 0, (LPARAM)ext);
                control(101, LB_SETSEL, registered(ext), index);
            }
            set(102, L"탐색기 우클릭 메뉴에 추가(&M)", L"Add to Explorer context &menu");
            CheckDlgButton(h, 102, contextMenu() ? BST_CHECKED : BST_UNCHECKED);
            set(104, L"등록 해제(&U)", L"&Unregister");
        } else if (id == 13) {
            SendDlgItemMessageW(h, 100, WM_SETFONT, (WPARAM)heading, TRUE);
            SendDlgItemMessageW(h, 101, WM_SETFONT, (WPARAM)label, TRUE);
            SetDlgItemTextW(h, 103, (licenseText(4) + L"\r\nJIT SANS\r\n" + licenseText(3)).c_str());
            control(103, EM_SETSEL, 0, 0);
            SetFocus(GetDlgItem(h, IDOK));
            return FALSE;
        } else if (id == 14) {
            search = h;
            SetWindowTextW(h, replacing ? tr(L"바꾸기", L"Replace") : tr(L"찾기", L"Find"));
            set(100, L"찾을 내용(&F)", L"&Find what");
            set(102, L"바꿀 내용(&P)", L"Re&place with");
            set(104, L"대/소문자 구분(&C)", L"Match &case");
            set(105, L"단어 단위(&W)", L"&Whole word");
            set(IDOK, L"다음 찾기(&N)", L"Find &next");
            set(106, L"바꾸기(&R)", L"&Replace");
            set(107, L"모두 바꾸기(&A)", L"Replace &all");
            set(IDCANCEL, L"닫기", L"Close");
            for (int i : {101, 103})
                control(i, EM_SETLIMITTEXT, 4096);
            SetDlgItemTextW(h, 101, needle.c_str());
            SetDlgItemTextW(h, 103, replacement.c_str());
            CheckDlgButton(h, 104, match);
            CheckDlgButton(h, 105, whole);
            if (!replacing)
                for (int i : {102, 103, 106, 107})
                    ShowWindow(GetDlgItem(h, i), SW_HIDE);
            control(101, EM_SETSEL, 0, -1);
        }
        return TRUE;
    }
    if (msg == WM_CLOSE || (msg == WM_COMMAND && LOWORD(w) == IDCANCEL)) {
        if (id == 14) {
            DestroyWindow(h);
            search = nullptr;
            SetFocus(ed);
        } else
            EndDialog(h, IDCANCEL);
        return TRUE;
    }
    if (msg != WM_COMMAND)
        return FALSE;
    int button = LOWORD(w);
    if (id == 14 && (button == IDOK || button == 106 || button == 107)) {
        needle = value(h, 101);
        replacement = value(h, 103);
        match = IsDlgButtonChecked(h, 104) != 0;
        whole = IsDlgButtonChecked(h, 105) != 0;
        if (!needle.empty())
            find(false, button == 106, button == 107);
        return TRUE;
    }
    if (id == 12 && button == 104) {
        unregisterApp();
        EndDialog(h, IDOK);
        return TRUE;
    }
    if (button != IDOK)
        return FALSE;
    if (id == 10) {
        encoding = (Enc)control(101, CB_GETCURSEL);
        ending = (Eol)control(103, CB_GETCURSEL);
    } else if (id == 11) {
        BOOL valid = FALSE;
        UINT n = GetDlgItemInt(h, 101, &valid, FALSE);
        if (!valid || n == 0 || n > MaxFile) {
            MessageBeep(MB_ICONWARNING);
            return TRUE;
        }
        go(n);
    } else if (id == 12) {
        TypeSet chosen;
        for (size_t i = 0; i < std::size(types); i++)
            if (control(101, LB_GETSEL, i) > 0)
                chosen.push_back(types[i]);
        bool menu = IsDlgButtonChecked(h, 102) == BST_CHECKED;
        if (chosen.empty() && !menu)
            unregisterApp();
        else
            associate(chosen, menu);
    }
    EndDialog(h, IDOK);
    return TRUE;
}
void App::findBox(bool replace) {
    if (search) {
        DestroyWindow(search);
        search = nullptr;
    }
    auto sel = selection();
    if (sel.cpMax > sel.cpMin && sel.cpMax - sel.cpMin <= 4096) {
        Str s(sel.cpMax - sel.cpMin + 1, 0);
        TEXTRANGEW range{sel, s.data()};
        auto n = send(EM_GETTEXTRANGE, 0, (LPARAM)&range);
        if (n > 0 && (size_t)n < s.size())
            s.resize(n);
        else
            s.clear();
        if (s.find(L'\r') == Str::npos)
            needle = std::move(s);
    }
    dialog = 14;
    replacing = replace;
    HWND h = CreateDialogW(inst, MAKEINTRESOURCEW(14), win, dialogProc);
    dialog = 0;
    if (!h)
        fail();
    ShowWindow(h, SW_SHOW);
    SetFocus(GetDlgItem(h, 101));
}
void App::find(bool reverse, bool replace, bool all) {
    if (needle.empty()) {
        findBox(false);
        return;
    }
    DWORD options = (match ? FR_MATCHCASE : 0) | (whole ? FR_WHOLEWORD : 0);
    auto lookup = [&](long a, long b, bool up = false) {
        FINDTEXTEXW ft{{a, b}, needle.c_str(), {-1, -1}};
        if (send(EM_FINDTEXTEXW, options | (up ? 0 : FR_DOWN), (LPARAM)&ft) < 0)
            return CHARRANGE{-1, -1};
        return ft.chrgText;
    };
    if (all) {
        Str s = contents(), out;
        long i = 0, count = 0;
        for (;;) {
            auto hit = lookup(i, -1);
            if (hit.cpMin < i || hit.cpMax <= hit.cpMin)
                break;
            if (out.size() + (hit.cpMin - i) + replacement.size() > MaxFile)
                fail(ERROR_FILE_TOO_LARGE);
            out.append(s, i, hit.cpMin - i);
            out += replacement;
            i = hit.cpMax;
            count++;
        }
        if (count) {
            if (out.size() + s.size() - i > MaxFile)
                fail(ERROR_FILE_TOO_LARGE);
            out.append(s, i, Str::npos);
            if (s != out) {
                select(0, -1);
                send(EM_REPLACESEL, TRUE, (LPARAM)out.c_str());
                select(0, 0);
            }
        }
        message(std::to_wstring(count) + tr(L"개 바꿈", L" replacements"));
        return;
    }
    auto sel = selection();
    if (replace && sel.cpMin != sel.cpMax) {
        auto hit = lookup(sel.cpMin, sel.cpMax);
        if (hit.cpMin == sel.cpMin && hit.cpMax == sel.cpMax) {
            send(EM_REPLACESEL, TRUE, (LPARAM)replacement.c_str());
            sel = selection();
        }
    }
    auto hit = reverse ? lookup(sel.cpMin, 0, true) : lookup(sel.cpMax, -1);
    if (hit.cpMin < 0) {
        GETTEXTLENGTHEX info{GTL_NUMCHARS | GTL_PRECISE, 1200};
        long n = (long)send(EM_GETTEXTLENGTHEX, (WPARAM)&info);
        hit = reverse ? lookup(n, 0, true) : lookup(0, -1);
    }
    if (hit.cpMin < 0)
        message(tr(L"찾는 내용이 없습니다.", L"No matches found."));
    else
        select(hit.cpMin, hit.cpMax);
}
