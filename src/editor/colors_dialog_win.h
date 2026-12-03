#pragma once
// ============================================================================
//  B9: Farben der 3D-Marker (Ansicht -> "Farben...").
//
//  Links die Liste der 14 Farben, rechts Muster, Hex-Feld und der Windows-
//  Farbwähler. Das Fenster ist moduslos: die 3D-Ansicht läuft weiter, jede
//  Übernahme ist also sofort im Bild zu sehen (Live-Vorschau).
//
//  "Speichern" schreibt editor_settings.json; ohne Speichern gilt die Änderung
//  nur für diese Sitzung. Zurücksetzen gibt es je Farbe und für alle.
//
//  Eingebunden in editor_main.cpp INNERHALB von namespace rune::editor.
//  Portabel: editor_colors.h, colors_layout.h (beide auf Dateiebene).
// ============================================================================

enum {
    IDCLR_LIST    = 8480,
    IDCLR_SWATCH  = 8481,
    IDCLR_HEX     = 8482,
    IDCLR_PICK    = 8483,
    IDCLR_APPLY   = 8484,
    IDCLR_RESET   = 8485,
    IDCLR_RESETALL = 8486,
    IDCLR_SAVE    = 8487,
    IDCLR_CLOSE   = 8488,
    IDCLR_STATUS  = 8489,
};

struct ColorsDlgState {
    HWND win = nullptr;
    HWND list = nullptr;
    HWND swatch = nullptr;
    HWND hex = nullptr;
    HWND status = nullptr;
    HBRUSH brush = nullptr;
    unsigned dpi = 96;
    HFONT font = nullptr;
    std::uint32_t shown = 0xFFFFFF;
    int slot = 0;
};
static ColorsDlgState g_clr;

static HWND clr_control(const wchar_t* cls, const wchar_t* text, DWORD style,
                        int x, int y, int w, int h, int id) {
    HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style,
                             ui_px(x), ui_px(y), ui_px(w), ui_px(h), g_clr.win,
                             reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                             GetModuleHandleW(nullptr), nullptr);
    SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(ui_dialog_font()), TRUE);
    return c;
}

static void clr_status(const std::string& text) {
    if (g_clr.status) SetWindowTextW(g_clr.status, utf8_to_wide(text).c_str());
}

static void clr_swatch(std::uint32_t color) {
    g_clr.shown = color;
    if (g_clr.brush) { DeleteObject(g_clr.brush); g_clr.brush = nullptr; }
    g_clr.brush = CreateSolidBrush(editor_color_bgr(color));
    if (g_clr.swatch) InvalidateRect(g_clr.swatch, nullptr, TRUE);
}

static void clr_fill_list() {
    if (!g_clr.list) return;
    const EditorColorSpec* specs = editor_color_specs();
    const LRESULT vorher = SendMessageW(g_clr.list, LB_GETCURSEL, 0, 0);
    SendMessageW(g_clr.list, LB_RESETCONTENT, 0, 0);
    for (int i = 0; i < EDITOR_COLOR_COUNT; ++i) {
        const std::string zeile = std::string(specs[i].label) + "  " +
                                  editor_color_hex(g.settings.colors.value[i]);
        const std::wstring w = utf8_to_wide(zeile);
        SendMessageW(g_clr.list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(w.c_str()));
    }
    const int sel = vorher == LB_ERR ? g_clr.slot : static_cast<int>(vorher);
    SendMessageW(g_clr.list, LB_SETCURSEL, static_cast<WPARAM>(
        editor_color_slot_valid(sel) ? sel : 0), 0);
}

static void clr_show_slot(int slot) {
    if (!editor_color_slot_valid(slot)) return;
    g_clr.slot = slot;
    const std::uint32_t wert = g.settings.colors.value[slot];
    SetWindowTextW(g_clr.hex, utf8_to_wide(editor_color_hex(wert)).c_str());
    clr_swatch(wert);
}

// Übernimmt das Hex-Feld. Ungültiges wird gemeldet, nicht ersetzt.
static bool clr_apply_hex() {
    std::uint32_t wert = 0;
    if (!editor_color_parse_hex(control_text(g_clr.hex), wert)) {
        clr_status("Bitte sechs Hex-Ziffern eingeben, z. B. #C49A6C.");
        return false;
    }
    g.settings.colors.value[g_clr.slot] = wert;
    clr_fill_list();
    clr_show_slot(g_clr.slot);
    clr_status(editor_colors_summary(g.settings.colors) + " - sofort sichtbar, noch nicht gespeichert");
    return true;
}

static void clr_pick() {
    CHOOSECOLORW wahl{};
    static COLORREF eigene[16] = {};
    wahl.lStructSize = sizeof(wahl);
    wahl.hwndOwner = g_clr.win;
    wahl.lpCustColors = eigene;
    wahl.rgbResult = editor_color_bgr(g.settings.colors.value[g_clr.slot]);
    wahl.Flags = CC_FULLOPEN | CC_RGBINIT;
    if (!ChooseColorW(&wahl)) return;
    const std::uint32_t wert = editor_color_from_bgr(wahl.rgbResult);
    g.settings.colors.value[g_clr.slot] = wert;
    clr_fill_list();
    clr_show_slot(g_clr.slot);
    clr_status(editor_colors_summary(g.settings.colors) + " - sofort sichtbar, noch nicht gespeichert");
}

static LRESULT CALLBACK clr_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CTLCOLORSTATIC: {
            HWND control = reinterpret_cast<HWND>(lp);
            if (control && control == g_clr.swatch && g_clr.brush) {
                SetBkMode(reinterpret_cast<HDC>(wp), OPAQUE);
                return reinterpret_cast<LRESULT>(g_clr.brush);
            }
            break;
        }
        case WM_COMMAND: {
            const int id = LOWORD(wp), code = HIWORD(wp);
            if (id == IDCLR_LIST && code == LBN_SELCHANGE) {
                const LRESULT sel = SendMessageW(g_clr.list, LB_GETCURSEL, 0, 0);
                if (sel != LB_ERR) clr_show_slot(static_cast<int>(sel));
                return 0;
            }
            if (code != BN_CLICKED) return 0;
            if (id == IDCLR_APPLY) { clr_apply_hex(); return 0; }
            if (id == IDCLR_PICK)  { clr_pick(); return 0; }
            if (id == IDCLR_RESET) {
                g.settings.colors.value[g_clr.slot] = editor_color_specs()[g_clr.slot].def;
                clr_fill_list();
                clr_show_slot(g_clr.slot);
                clr_status("Diese Farbe steht wieder auf Standard.");
                return 0;
            }
            if (id == IDCLR_RESETALL) {
                g.settings.colors = EditorColors{};
                clr_fill_list();
                clr_show_slot(g_clr.slot);
                clr_status("Alle Farben stehen wieder auf Standard.");
                return 0;
            }
            if (id == IDCLR_SAVE) {
                settings_save();
                clr_status("Gespeichert: " + editor_colors_summary(g.settings.colors));
                return 0;
            }
            if (id == IDCLR_CLOSE) { DestroyWindow(h); return 0; }
            return 0;
        }
        case WM_DPICHANGED:
            dialog_dpi_changed(h, wp, lp, g_clr.dpi, g_clr.font);
            tooltip_update_dpi(h, g_clr.dpi);
            return 0;
        case WM_CLOSE:
            DestroyWindow(h);
            return 0;
        case WM_DESTROY:
            if (g_clr.win == h) {
                if (g_clr.brush) { DeleteObject(g_clr.brush); g_clr.brush = nullptr; }
                if (g_clr.font) DeleteObject(g_clr.font);
                g_clr = ColorsDlgState{};
            }
            return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

void open_colors_dialog() {
    if (g_clr.win) {
        clr_fill_list();
        SetForegroundWindow(g_clr.win);
        return;
    }
    WNDCLASSW wc{};
    wc.lpfnWndProc = clr_proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"RuneEditorColorsDlg";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    RegisterClassW(&wc);

    RECT mr{};
    GetWindowRect(g.main, &mr);
    g_clr.dpi = ui_dpi();
    const DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU;
    int outer_w = 0, outer_h = 0;
    dialog_client_to_outer(style, WS_EX_DLGMODALFRAME, g_clr.dpi,
                           dialog_scale(COLORS_CLIENT_WIDTH, g_clr.dpi),
                           dialog_scale(COLORS_CLIENT_HEIGHT, g_clr.dpi),
                           outer_w, outer_h);
    g_clr.win = CreateWindowExW(WS_EX_DLGMODALFRAME, L"RuneEditorColorsDlg",
                                L"Farben der 3D-Marker", style,
                                mr.left + ui_px(240), mr.top + ui_px(130),
                                outer_w, outer_h,
                                g.main, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!g_clr.win) return;

    clr_control(L"Static", L"Farbe für:", 0, 12, 10, 200, 18, 0);
    g_clr.list = clr_control(L"ListBox", nullptr,
                             WS_BORDER | WS_VSCROLL | LBS_NOTIFY | LBS_HASSTRINGS |
                             LBS_NOINTEGRALHEIGHT, 12, 32, 240, 300, IDCLR_LIST);
    g_clr.swatch = clr_control(L"Static", nullptr, SS_NOTIFY | WS_BORDER,
                               268, 32, 232, 60, IDCLR_SWATCH);
    clr_control(L"Static", L"Hex:", 0, 268, 104, 50, 20, 0);
    g_clr.hex = clr_control(L"Edit", nullptr, WS_BORDER | ES_AUTOHSCROLL,
                            330, 100, 170, 24, IDCLR_HEX);
    clr_control(L"Button", L"Farbe wählen...", BS_PUSHBUTTON,
                268, 132, 232, DIALOG_BUTTON_HEIGHT, IDCLR_PICK);
    clr_control(L"Button", L"Hex übernehmen", BS_PUSHBUTTON,
                268, 166, 232, DIALOG_BUTTON_HEIGHT, IDCLR_APPLY);
    clr_control(L"Button", L"Diese Farbe zurücksetzen", BS_PUSHBUTTON,
                268, 200, 232, DIALOG_BUTTON_HEIGHT, IDCLR_RESET);
    g_clr.status = clr_control(L"Static", L"", 0, 268, 240, 232, 70, IDCLR_STATUS);
    clr_control(L"Button", L"Alle zurücksetzen", BS_PUSHBUTTON,
                12, 346, 180, DIALOG_BUTTON_HEIGHT, IDCLR_RESETALL);
    clr_control(L"Button", L"Speichern", BS_PUSHBUTTON,
                200, 346, 120, DIALOG_BUTTON_HEIGHT, IDCLR_SAVE);
    clr_control(L"Button", L"Schließen", BS_PUSHBUTTON,
                390, 346, 118, DIALOG_BUTTON_HEIGHT, IDCLR_CLOSE);
    clr_control(L"Static",
                L"Änderungen sind sofort in der 3D-Ansicht zu sehen. "
                L"„Speichern“ merkt sie für die nächste Sitzung.",
                0, 12, 382, 496, 38, 0);

    clr_fill_list();
    clr_show_slot(0);
    clr_status(editor_colors_summary(g.settings.colors));
    tooltip_attach(g_clr.win, g_clr.dpi);   // B9
    ShowWindow(g_clr.win, SW_SHOW);
    SetForegroundWindow(g_clr.win);
}
