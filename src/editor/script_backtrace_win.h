#pragma once
// ============================================================================
//  B8: Backtrace-Fenster für RGSS-Fehler (F11) — Win32-Fenster.
//
//  Wird NACH script_dialog_win.h eingebunden und braucht dessen g_sc sowie
//  sc_show_script()/sc_mark_error_line()/sc_status(). Der portable Mehrframe-
//  Parser steht in script_error.h (script_error_parse_backtrace); hier steht
//  nur die Umsetzung: eine Liste aller Frames, Doppelklick oder „Springen"
//  wählt das Script und markiert die Zeile.
//
//  Das Fenster gehört dem Script-Editor (owner) und schließt mit ihm. Es ist
//  moduslos: man kann im Code arbeiten und einen anderen Frame wählen.
// ============================================================================

enum { IDBT_LIST = 6151, IDBT_JUMP = 6152, IDBT_CLOSE = 6153, IDBT_LABEL = 6154 };

struct ScriptBacktraceState {
    HWND win = nullptr, list = nullptr, label = nullptr;
    std::vector<ScriptBacktraceFrame> frames;
};
static ScriptBacktraceState g_scbt;

// Eine Listenzeile: Script/Section/Zeile plus Methode (falls genannt).
static std::wstring scbt_label(const ScriptBacktraceFrame& f) {
    std::string s;
    if (f.loc.source == ScriptErrorSource::Name)
        s = "Script '" + f.loc.name + "':" + std::to_string(f.loc.line);
    else if (f.loc.source == ScriptErrorSource::Section)
        s = "Section" + std::to_string(f.loc.section) + ":" + std::to_string(f.loc.line);
    else
        s = "Zeile " + std::to_string(f.loc.line);
    if (!f.method.empty()) s += "  \xC2\xB7  " + f.method;   // · (UTF-8)
    return utf8_to_wide(s);
}

// Gemeinsamer Sprung: Angabe auflösen, Script zeigen, Zeile markieren.
static bool scbt_jump(int row) {
    if (row < 0 || static_cast<std::size_t>(row) >= g_scbt.frames.size()) return false;
    const ScriptErrorLocation& loc = g_scbt.frames[static_cast<std::size_t>(row)].loc;
    const int index = script_error_resolve(g_sc.root, loc, g_sc.sel);
    if (index < 0) {
        sc_status(loc.source == ScriptErrorSource::Name
            ? "Ein Script namens \xE2\x80\x9E" + loc.name + "\xE2\x80\x9C gibt es in diesem Projekt nicht"
            : "Die Angabe l\xC3\xA4sst sich keinem Script zuordnen");
        return false;
    }
    if (!sc_show_script(index)) return false;
    return sc_mark_error_line(loc.line,
        loc.source == ScriptErrorSource::Name ? loc.name : std::string("Fehlerzeile"));
}

static int scbt_selected_row() {
    if (!g_scbt.list) return -1;
    const LRESULT row = SendMessageW(g_scbt.list, LB_GETCURSEL, 0, 0);
    return row == LB_ERR ? -1 : static_cast<int>(row);
}

LRESULT CALLBACK script_backtrace_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_COMMAND: {
            const int id = LOWORD(wp);
            if (id == IDBT_CLOSE) { DestroyWindow(h); return 0; }
            if (id == IDBT_JUMP) { scbt_jump(scbt_selected_row()); return 0; }
            if (id == IDBT_LIST && HIWORD(wp) == LBN_DBLCLK) {
                scbt_jump(scbt_selected_row());
                return 0;
            }
            return 0;
        }
        case WM_CLOSE:
            DestroyWindow(h);
            return 0;
        case WM_DESTROY:
            if (g_scbt.win == h) { g_scbt.win = nullptr; g_scbt.list = nullptr; }
            return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

void sc_open_backtrace(const std::vector<ScriptBacktraceFrame>& frames) {
    if (!g_sc.win || frames.empty()) return;
    g_scbt.frames = frames;
    if (g_scbt.win) {
        // Bereits offen: Liste neu füllen und nach vorn holen.
        SendMessageW(g_scbt.list, LB_RESETCONTENT, 0, 0);
        for (const ScriptBacktraceFrame& f : g_scbt.frames)
            SendMessageW(g_scbt.list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(scbt_label(f).c_str()));
        SendMessageW(g_scbt.list, LB_SETCURSEL, 0, 0);
        SetForegroundWindow(g_scbt.win);
        return;
    }
    static bool registered = false;
    if (!registered) {
        WNDCLASSW wc{};
        wc.lpfnWndProc = script_backtrace_proc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.lpszClassName = L"RuneEditorScriptBacktrace";
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
        if (!RegisterClassW(&wc)) return;
        registered = true;
    }
    RECT mr{}; GetWindowRect(g_sc.win, &mr);
    g_scbt.win = CreateWindowExW(WS_EX_DLGMODALFRAME, L"RuneEditorScriptBacktrace",
                                 L"Backtrace – Fehlerzeile wählen",
                                 WS_POPUP | WS_CAPTION | WS_SYSMENU,
                                 mr.left + ui_px(80), mr.top + ui_px(80), ui_px(620), ui_px(400),
                                 g_sc.win, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!g_scbt.win) return;
    const auto bt = [&](const wchar_t* cls, const wchar_t* text, DWORD style,
                        int x, int y, int w, int hh, int id) {
        HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style,
                                 ui_px(x), ui_px(y), ui_px(w), ui_px(hh), g_scbt.win,
                                 reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                 GetModuleHandleW(nullptr), nullptr);
        SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(ui_dialog_font()), TRUE);
        return c;
    };
    g_scbt.label = bt(L"Static",
                      L"Doppelklick oder 'Springen' öffnet das Script und markiert die Zeile.",
                      0, 12, 10, 596, 20, IDBT_LABEL);
    g_scbt.list = bt(L"ListBox", nullptr,
                     WS_VSCROLL | WS_BORDER | LBS_NOTIFY | LBS_HASSTRINGS,
                     12, 36, 596, 300, IDBT_LIST);
    for (const ScriptBacktraceFrame& f : g_scbt.frames)
        SendMessageW(g_scbt.list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(scbt_label(f).c_str()));
    SendMessageW(g_scbt.list, LB_SETCURSEL, 0, 0);
    bt(L"Button", L"Springen", BS_DEFPUSHBUTTON, 12, 344, 140, 28, IDBT_JUMP);
    bt(L"Button", L"Schließen", BS_PUSHBUTTON, 468, 344, 140, 28, IDBT_CLOSE);
    ShowWindow(g_scbt.win, SW_SHOW);
    tooltip_attach(g_scbt.win);   // B9
    SetForegroundWindow(g_scbt.win);
}
