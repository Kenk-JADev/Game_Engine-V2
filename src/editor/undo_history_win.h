#pragma once
// ============================================================================
//  B9: Sichtbarer Undo-Verlauf (Strg+Umschalt+Z, Ansicht-Menü).
//
//  Zeigt die benannten Schritte aus undo_history.h: oben, was Strg+Z als
//  Nächstes zurücknimmt, darunter die wiederholbaren Schritte. Ein Eintrag
//  lässt sich direkt anspringen - "Bis hierhin rückgängig" führt so viele
//  Schritte aus, wie die Zeile entfernt ist (nicht mehr, nicht weniger).
//
//  Das Fenster ist moduslos. Es wird nach jeder Kartenänderung aufgefrischt
//  (undo_history_refresh), damit es nicht einen alten Stand zeigt.
//
//  Eingebunden in editor_main.cpp INNERHALB von namespace rune::editor, nach
//  undo_action/redo_action und g. Portabel: undo_history.h, help_layout.h.
// ============================================================================

enum {
    IDUH_LIST   = 8470,
    IDUH_JUMP   = 8471,
    IDUH_REFRESH = 8472,
    IDUH_CLOSE  = 8473,
    IDUH_COUNT  = 8474,
};

struct UndoHistoryDlgState {
    HWND win = nullptr;
    HWND list = nullptr;
    HWND count = nullptr;
    HWND hint = nullptr;
    unsigned dpi = 96;
    HFONT font = nullptr;
};
static UndoHistoryDlgState g_uh;

static HWND uh_control(const wchar_t* cls, const wchar_t* text, DWORD style,
                       int x, int y, int w, int h, int id) {
    HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style,
                             ui_px(x), ui_px(y), ui_px(w), ui_px(h), g_uh.win,
                             reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                             GetModuleHandleW(nullptr), nullptr);
    SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(ui_dialog_font()), TRUE);
    return c;
}

void undo_history_refresh() {
    if (!g_uh.win) return;
    const std::vector<UndoHistoryRow> rows = undo_history_rows(g.undo);
    // Auswahl merken: nach einer Änderung soll die Liste nicht zurückspringen.
    const LRESULT vorher = SendMessageW(g_uh.list, LB_GETCURSEL, 0, 0);
    SendMessageW(g_uh.list, LB_RESETCONTENT, 0, 0);
    for (const UndoHistoryRow& row : rows) {
        const std::wstring zeile = utf8_to_wide(undo_history_row_text(row));
        SendMessageW(g_uh.list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(zeile.c_str()));
    }
    if (!rows.empty()) {
        const LRESULT sel = (vorher == LB_ERR || vorher >= static_cast<LRESULT>(rows.size()))
                                ? 0 : vorher;
        SendMessageW(g_uh.list, LB_SETCURSEL, static_cast<WPARAM>(sel), 0);
    }
    if (g_uh.count)
        SetWindowTextW(g_uh.count, utf8_to_wide(undo_history_summary(g.undo)).c_str());
}

// Führt die Schritte einer Zeile aus. undo_action/redo_action prüfen selbst,
// ob offene Eingaben erst übernommen werden müssen - dann wird abgebrochen
// und das Fenster zeigt den echten Stand.
static void uh_jump() {
    const LRESULT sel = SendMessageW(g_uh.list, LB_GETCURSEL, 0, 0);
    if (sel == LB_ERR) { status_mode(L"Verlauf: zuerst eine Zeile wählen"); return; }
    const UndoHistoryPlan plan = undo_history_plan(g.undo, static_cast<int>(sel));
    for (int i = 0; i < plan.undo; ++i) {
        const std::size_t vorher = g.undo.undo.size();
        undo_action();
        if (g.undo.undo.size() >= vorher) break;   // abgebrochen (offene Eingaben)
    }
    for (int i = 0; i < plan.redo; ++i) {
        const std::size_t vorher = g.undo.redo.size();
        redo_action();
        if (g.undo.redo.size() >= vorher) break;
    }
    undo_history_refresh();
}

static LRESULT CALLBACK uh_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_COMMAND: {
            const int id = LOWORD(wp), code = HIWORD(wp);
            if (id == IDUH_LIST && code == LBN_DBLCLK) { uh_jump(); return 0; }
            if (code != BN_CLICKED) return 0;
            if (id == IDUH_JUMP)    { uh_jump(); return 0; }
            if (id == IDUH_REFRESH) { undo_history_refresh(); return 0; }
            if (id == IDUH_CLOSE)   { DestroyWindow(h); return 0; }
            return 0;
        }
        case WM_DPICHANGED:
            dialog_dpi_changed(h, wp, lp, g_uh.dpi, g_uh.font);
            tooltip_update_dpi(h, g_uh.dpi);
            return 0;
        case WM_CLOSE:
            DestroyWindow(h);
            return 0;
        case WM_DESTROY:
            if (g_uh.win == h) {
                if (g_uh.font) DeleteObject(g_uh.font);
                g_uh = UndoHistoryDlgState{};
            }
            return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

void open_undo_history_dialog() {
    if (g_uh.win) {
        undo_history_refresh();
        SetForegroundWindow(g_uh.win);
        return;
    }
    WNDCLASSW wc{};
    wc.lpfnWndProc = uh_proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"RuneEditorUndoHistoryDlg";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    RegisterClassW(&wc);

    RECT mr{};
    GetWindowRect(g.main, &mr);
    g_uh.dpi = ui_dpi();
    const DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU;
    int outer_w = 0, outer_h = 0;
    dialog_client_to_outer(style, WS_EX_DLGMODALFRAME, g_uh.dpi,
                           dialog_scale(UNDO_HISTORY_CLIENT_WIDTH, g_uh.dpi),
                           dialog_scale(UNDO_HISTORY_CLIENT_HEIGHT, g_uh.dpi),
                           outer_w, outer_h);
    g_uh.win = CreateWindowExW(WS_EX_DLGMODALFRAME, L"RuneEditorUndoHistoryDlg",
                               L"Verlauf - Rückgängig/Wiederholen",
                               style,
                               mr.left + ui_px(220), mr.top + ui_px(150),
                               outer_w, outer_h,
                               g.main, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!g_uh.win) return;

    g_uh.count = uh_control(L"Static", L"", 0, 12, 10, 436, 20, IDUH_COUNT);
    g_uh.list = uh_control(L"ListBox", nullptr,
                           WS_BORDER | WS_VSCROLL | LBS_NOTIFY | LBS_HASSTRINGS |
                           LBS_NOINTEGRALHEIGHT, 12, 36, 436, 300, IDUH_LIST);
    uh_control(L"Button", L"Bis hierhin rückgängig", BS_PUSHBUTTON,
               12, 346, 200, DIALOG_BUTTON_HEIGHT, IDUH_JUMP);
    uh_control(L"Button", L"Aktualisieren", BS_PUSHBUTTON,
               220, 346, 110, DIALOG_BUTTON_HEIGHT, IDUH_REFRESH);
    uh_control(L"Button", L"Schließen", BS_PUSHBUTTON,
               338, 346, 110, DIALOG_BUTTON_HEIGHT, IDUH_CLOSE);
    g_uh.hint = uh_control(L"Static",
                           L"-1 = nächster Schritt rückgängig, +1 = wiederholbar. "
                           L"Doppelklick springt bis zur Zeile.",
                           0, 12, 380, 436, 38, 0);
    undo_history_refresh();
    tooltip_attach(g_uh.win, g_uh.dpi);   // B9
    ShowWindow(g_uh.win, SW_SHOW);
    SetForegroundWindow(g_uh.win);
}
