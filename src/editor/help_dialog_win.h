#pragma once
// ============================================================================
//  B9: Hilfe-Fenster (F1) mit drei Reitern.
//
//  Bisher war F1 eine MessageBox: langer Text, kein Scrollen, keine Suche, und
//  die Kürzel standen nur teilweise darin. Jetzt:
//
//    Reiter 1 "Bedienung"    - der bisherige Text, scrollbar (help_text.h)
//    Reiter 2 "Tastenkürzel" - die vollständige Liste aus shortcut_catalog.h
//                              mit Suchfeld (Kürzel, Wirkung oder Kontext)
//    Reiter 3 "Dialoge"      - je Fenster ein Abschnitt (help_context.h)
//
//  Umschalt+F1 öffnet direkt den zweiten Reiter. F1 in einem Dialog öffnet den
//  dritten Reiter auf dem passenden Abschnitt (help_context_for_window).
//  Das Fenster ist moduslos wie die Log-Ansicht: man kann daneben weiterarbeiten.
//
//  Eingebunden in editor_main.cpp INNERHALB von namespace rune::editor, nach
//  ui_px/ui_dialog_font/utf8_to_wide/control_text/g. Die portablen Header
//  (help_text.h, shortcut_catalog.h, help_layout.h) liegen auf Dateiebene.
// ============================================================================

enum {
    IDHELP_TABS   = 8460,
    IDHELP_USAGE  = 8461,
    IDHELP_LIST   = 8462,
    IDHELP_SEARCH = 8463,
    IDHELP_COUNT  = 8464,
    IDHELP_CLOSE  = 8465,
    IDHELP_CTX_LIST = 8466,   // B9: Fensterliste im Reiter "Dialoge"
    IDHELP_CTX_TEXT = 8467,   // B9: Erklärung zum gewählten Fenster
};

struct HelpDlgState {
    HWND win = nullptr;
    HWND tabs = nullptr;
    HWND usage = nullptr;
    HWND list = nullptr;
    HWND search = nullptr;
    HWND count = nullptr;
    HWND ctx_list = nullptr;
    HWND ctx_text = nullptr;
    HWND hint = nullptr;
    HWND close = nullptr;
    unsigned dpi = 96;
    HFONT font = nullptr;
    int page = 0;
    int context = 0;   // gewählter Abschnitt im Reiter "Dialoge"
};
static HelpDlgState g_help;

static HWND help_control(const wchar_t* cls, const wchar_t* text, DWORD style,
                         int x, int y, int w, int h, int id) {
    HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style,
                             ui_px(x), ui_px(y), ui_px(w), ui_px(h), g_help.win,
                             reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                             GetModuleHandleW(nullptr), nullptr);
    SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(ui_dialog_font()), TRUE);
    return c;
}

// Edit-Control braucht CRLF; die portablen Texte nutzen LF.
static std::wstring help_crlf(const std::string& text) {
    std::wstring wide = utf8_to_wide(text);
    std::wstring out;
    out.reserve(wide.size() + 32);
    for (wchar_t c : wide) {
        if (c == L'\n') out += L'\r';
        out += c;
    }
    return out;
}

static void help_fill_shortcuts() {
    if (!g_help.list) return;
    const std::string needle = control_text(g_help.search);
    SendMessageW(g_help.list, LB_RESETCONTENT, 0, 0);
    // Gruppenüberschriften und Einträge in Katalogreihenfolge; die ListBox
    // sortiert nicht (kein LBS_SORT), sonst stünde alles alphabetisch.
    for (const std::string& gruppe : shortcut_groups()) {
        std::vector<const ShortcutEntry*> treffer;
        for (const ShortcutEntry& e : shortcut_catalog())
            if (gruppe == e.group && shortcut_matches(e, needle)) treffer.push_back(&e);
        if (treffer.empty()) continue;
        const std::wstring titel = utf8_to_wide(gruppe);
        SendMessageW(g_help.list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(titel.c_str()));
        for (const ShortcutEntry* e : treffer) {
            const std::wstring zeile = utf8_to_wide(shortcut_row_text(*e));
            SendMessageW(g_help.list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(zeile.c_str()));
        }
        const wchar_t leer[] = L"";
        SendMessageW(g_help.list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(leer));
    }
    if (g_help.count) {
        const std::wstring text = std::to_wstring(shortcut_count(needle)) + L" von " +
                                  std::to_wstring(shortcut_count()) + L" Kürzel";
        SetWindowTextW(g_help.count, text.c_str());
    }
}

// B9: Liste der Fenster aufbauen und einen Abschnitt zeigen.
static void help_show_context(int index) {
    if (!help_context_index_valid(index)) index = 0;
    g_help.context = index;
    if (g_help.ctx_list &&
        SendMessageW(g_help.ctx_list, LB_GETCURSEL, 0, 0) != static_cast<LRESULT>(index))
        SendMessageW(g_help.ctx_list, LB_SETCURSEL, static_cast<WPARAM>(index), 0);
    if (g_help.ctx_text)
        SetWindowTextW(g_help.ctx_text, help_crlf(help_context_page_text(index)).c_str());
}

static void help_fill_contexts() {
    if (!g_help.ctx_list) return;
    SendMessageW(g_help.ctx_list, LB_RESETCONTENT, 0, 0);
    for (const std::string& titel : help_context_titles()) {
        const std::wstring zeile = utf8_to_wide(titel);
        SendMessageW(g_help.ctx_list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(zeile.c_str()));
    }
    help_show_context(g_help.context);
}

static void help_show_page(int page) {
    if (page < 0 || page >= HELP_PAGE_COUNT) page = 0;
    g_help.page = page;
    const bool kurzel = page == 1, dialoge = page == 2;
    ShowWindow(g_help.usage, page == 0 ? SW_SHOW : SW_HIDE);
    ShowWindow(g_help.list, kurzel ? SW_SHOW : SW_HIDE);
    ShowWindow(g_help.search, kurzel ? SW_SHOW : SW_HIDE);
    ShowWindow(g_help.count, kurzel ? SW_SHOW : SW_HIDE);
    ShowWindow(g_help.ctx_list, dialoge ? SW_SHOW : SW_HIDE);
    ShowWindow(g_help.ctx_text, dialoge ? SW_SHOW : SW_HIDE);
    if (g_help.tabs && TabCtrl_GetCurSel(g_help.tabs) != page)
        TabCtrl_SetCurSel(g_help.tabs, page);
    if (kurzel) { help_fill_shortcuts(); SetFocus(g_help.search); }
    else if (dialoge) { help_fill_contexts(); SetFocus(g_help.ctx_list); }
    else SetFocus(g_help.usage);
}

// B9: F1 in einem Dialog. Unbekannte Fenster (und das Hauptfenster) bleiben
// beim allgemeinen Text - dort ist der Überblick hilfreicher als ein Abschnitt.
int help_context_for_window(HWND window) {
    if (!window) return -1;
    wchar_t name[128] = {};
    const int laenge = GetClassNameW(window, name, 127);
    if (laenge <= 0) return -1;
    const int index = help_context_index_for_class(wide_to_utf8(std::wstring(name)));
    return index > 0 ? index : -1;   // Platz 0 = Hauptfenster -> Reiter "Bedienung"
}

// B9: F1 in einem modalen Dialog. Diese Fenster haben eine eigene
// Nachrichtenschleife - die F-Tasten-Abfrage der Hauptschleife läuft dort
// nicht, darum fragen sie diese Funktion. true = Taste ist behandelt.
bool help_context_handle_f1(const MSG& msg) {
    if (msg.message != WM_KEYDOWN || msg.wParam != VK_F1) return false;
    if (GetKeyState(VK_SHIFT) & 0x8000) { open_help_dialog(1); return true; }
    const int index = help_context_for_window(GetAncestor(msg.hwnd, GA_ROOT));
    if (index >= 0) open_help_context(index);
    else open_help_dialog(0);
    return true;
}

// P1 3.1: Das Fenster hat WS_THICKFRAME. Bei WM_SIZE werden alle Flächen aus
// dem portablen Entwurf (help_layout.h) neu gesetzt, damit Ziehen am Rand den
// Inhalt mitnimmt. Clientgröße -> 96-DPI-Einheiten -> Layout -> ui_px.
static void help_layout_apply(HWND h) {
    if (!g_help.win || !g_help.tabs) return;
    RECT rc{};
    GetClientRect(h, &rc);
    if (rc.right <= rc.left || rc.bottom <= rc.top) return;
    const unsigned dpi = g_help.dpi ? g_help.dpi : ui_dpi();
    const HelpLayout l = help_layout(event_layout_rescale(rc.right - rc.left, dpi, 96),
                                     event_layout_rescale(rc.bottom - rc.top, dpi, 96));
    const auto setze = [dpi](HWND c, const HelpLayoutRect& r) {
        if (c) MoveWindow(c, dialog_scale(r.x, dpi), dialog_scale(r.y, dpi),
                          dialog_scale(r.w, dpi), dialog_scale(r.h, dpi), TRUE);
    };
    setze(g_help.tabs, l.tabs);
    setze(g_help.usage, l.usage);
    setze(g_help.search, l.search);
    setze(g_help.count, l.count);
    setze(g_help.list, l.list);
    setze(g_help.ctx_list, l.ctx_list);
    setze(g_help.ctx_text, l.ctx_text);
    setze(g_help.hint, l.hint);
    setze(g_help.close, l.close);
}

static LRESULT CALLBACK help_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_SIZE:
            if (wp != SIZE_MINIMIZED) help_layout_apply(h);
            return 0;
        case WM_GETMINMAXINFO: {
            if (!lp) return 0;
            auto* info = reinterpret_cast<MINMAXINFO*>(lp);
            const DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME;
            const unsigned dpi = g_help.dpi ? g_help.dpi : ui_dpi();
            RECT frame{0, 0, dialog_scale(HELP_MIN_WIDTH, dpi),
                       dialog_scale(HELP_MIN_HEIGHT, dpi)};
            if (!AdjustWindowRectExForDpi(&frame, style, FALSE, WS_EX_DLGMODALFRAME, dpi))
                AdjustWindowRectEx(&frame, style, FALSE, WS_EX_DLGMODALFRAME);
            info->ptMinTrackSize.x = frame.right - frame.left;
            info->ptMinTrackSize.y = frame.bottom - frame.top;
            return 0;
        }
        case WM_DPICHANGED: {
            const unsigned next = main_layout_dpi(LOWORD(wp));
            dialog_set_fonts(h, next, g_help.font);
            g_help.dpi = next;
            tooltip_update_dpi(h, next);
            dialog_apply_suggested(h, lp);
            help_layout_apply(h);
            return 0;
        }
        case WM_NOTIFY: {
            const NMHDR* nm = reinterpret_cast<const NMHDR*>(lp);
            if (nm && nm->idFrom == IDHELP_TABS && nm->code == TCN_SELCHANGE && g_help.tabs) {
                help_show_page(TabCtrl_GetCurSel(g_help.tabs));
                return 0;
            }
            return 0;
        }
        case WM_COMMAND: {
            const int id = LOWORD(wp), code = HIWORD(wp);
            if (id == IDHELP_SEARCH && code == EN_CHANGE) { help_fill_shortcuts(); return 0; }
            if (id == IDHELP_CTX_LIST && code == LBN_SELCHANGE) {
                const LRESULT sel = SendMessageW(g_help.ctx_list, LB_GETCURSEL, 0, 0);
                if (sel != LB_ERR) help_show_context(static_cast<int>(sel));
                return 0;
            }
            if (id == IDHELP_CLOSE && code == BN_CLICKED) { DestroyWindow(h); return 0; }
            return 0;
        }
        case WM_CLOSE:
            DestroyWindow(h);
            return 0;
        case WM_DESTROY:
            if (g_help.win == h) {
                if (g_help.font) DeleteObject(g_help.font);
                g_help = HelpDlgState{};
            }
            return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

// page 0 = Bedienung, 1 = Tastenkürzel.
void open_help_dialog(int page) {
    if (g_help.win) {
        help_show_page(page);
        SetForegroundWindow(g_help.win);
        return;
    }
    WNDCLASSW wc{};
    wc.lpfnWndProc = help_proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"RuneEditorHelpDlg";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    RegisterClassW(&wc);

    RECT mr{};
    GetWindowRect(g.main, &mr);
    g_help.dpi = ui_dpi();
    // CreateWindowExW erwartet die Außenmaße. Der Entwurf nennt die
    // Clientgröße, sonst fehlt unten die Knopfreihe um Rahmen und Titel.
    const DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME;
    int outer_w = 0, outer_h = 0;
    dialog_client_to_outer(style, WS_EX_DLGMODALFRAME, g_help.dpi,
                           dialog_scale(HELP_CLIENT_WIDTH, g_help.dpi),
                           dialog_scale(HELP_CLIENT_HEIGHT, g_help.dpi),
                           outer_w, outer_h);
    g_help.win = CreateWindowExW(WS_EX_DLGMODALFRAME, L"RuneEditorHelpDlg",
                                 L"RuneEditor - Hilfe", style,
                                 mr.left + ui_px(160), mr.top + ui_px(90),
                                 outer_w, outer_h,
                                 g.main, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!g_help.win) return;

    g_help.tabs = help_control(WC_TABCONTROLW, nullptr, WS_CLIPSIBLINGS | TCS_FOCUSNEVER,
                               12, 10, 696, 462, IDHELP_TABS);
    const wchar_t* titel[] = { L"Bedienung", L"Tastenkürzel", L"Dialoge" };
    for (int i = 0; i < HELP_PAGE_COUNT; ++i) {
        TCITEMW item{};
        item.mask = TCIF_TEXT;
        item.pszText = const_cast<wchar_t*>(titel[i]);
        TabCtrl_InsertItem(g_help.tabs, i, &item);
    }

    g_help.usage = help_control(L"Edit", nullptr,
                                WS_BORDER | WS_VSCROLL | ES_MULTILINE | ES_READONLY |
                                ES_AUTOVSCROLL, 20, 42, 676, 420, IDHELP_USAGE);
    SetWindowTextW(g_help.usage, help_crlf(help_usage_text()).c_str());

    g_help.search = help_control(L"Edit", nullptr, WS_BORDER | ES_AUTOHSCROLL,
                                 20, 42, 300, 24, IDHELP_SEARCH);
    g_help.count = help_control(L"Static", L"", 0, 332, 46, 364, 20, IDHELP_COUNT);
    g_help.list = help_control(L"ListBox", nullptr,
                               WS_BORDER | WS_VSCROLL | LBS_NOTIFY | LBS_HASSTRINGS |
                               LBS_NOINTEGRALHEIGHT, 20, 74, 676, 388, IDHELP_LIST);
    // B9: Reiter "Dialoge" - links die Fenster, rechts die Erklärung.
    g_help.ctx_list = help_control(L"ListBox", nullptr,
                                   WS_BORDER | WS_VSCROLL | WS_HSCROLL | LBS_NOTIFY |
                                   LBS_HASSTRINGS | LBS_NOINTEGRALHEIGHT,
                                   HELP_CTX_LIST_X, HELP_CTX_LIST_Y,
                                   HELP_CTX_LIST_W, HELP_CTX_LIST_H, IDHELP_CTX_LIST);
    g_help.ctx_text = help_control(L"Edit", nullptr,
                                   WS_BORDER | WS_VSCROLL | ES_MULTILINE | ES_READONLY |
                                   ES_AUTOVSCROLL,
                                   HELP_CTX_TEXT_X, HELP_CTX_TEXT_Y,
                                   HELP_CTX_TEXT_W, HELP_CTX_TEXT_H, IDHELP_CTX_TEXT);

    g_help.hint = help_control(L"Static",
                               L"Suche: Kürzel, Wirkung oder Kontext (z. B. \"Strg\", \"malen\", \"F11\")",
                               0, 12, 484, 560, 20, 0);
    g_help.close = help_control(L"Button", L"Schließen", BS_PUSHBUTTON,
                                596, 480, 112, HELP_BUTTON_HEIGHT, IDHELP_CLOSE);

    help_layout_apply(g_help.win);
    help_show_page(page);
    tooltip_attach(g_help.win, g_help.dpi);   // B9
    ShowWindow(g_help.win, SW_SHOW);
    SetForegroundWindow(g_help.win);
}

// B9: F1 aus einem Dialog heraus - Reiter "Dialoge" auf dem passenden Abschnitt.
void open_help_context(int index) {
    if (!help_context_index_valid(index)) index = 0;
    g_help.context = index;      // vor dem Öffnen merken: das Fenster baut sich damit auf
    open_help_dialog(2);
    help_show_context(index);
}
