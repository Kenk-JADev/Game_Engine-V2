#pragma once
// ============================================================================
//  B9: Geführter Erststart.
//
//  Vier Schritte mit Häkchen und je einem Knopf, der direkt zum passenden
//  Dialog führt: Projekt wählen, neue Karte, Event-Editor, Playtest. Der Stand
//  wird aus den echten Daten gelesen (first_run.h), nicht aus Klicks.
//
//  Das Fenster geht beim Start von selbst auf, solange etwas offen ist und
//  "Nicht mehr anzeigen" nicht gesetzt wurde. Es ist moduslos - der Editor
//  bleibt bedienbar, und die Häkchen ziehen nach, sobald etwas erledigt ist.
//
//  Eingebunden in editor_main.cpp INNERHALB von namespace rune::editor.
//  Portabel: first_run.h, first_run_layout.h (beide auf Dateiebene).
// ============================================================================

enum {
    IDFR_TITLE = 8490,   // + Schritt (4 Schritte)
    IDFR_HINT  = 8494,   // + Schritt
    IDFR_GO    = 8498,   // + Schritt
    IDFR_STATUS = 8502,
    IDFR_HIDE  = 8503,
    IDFR_REFRESH = 8504,
    IDFR_CLOSE = 8505,
};

struct FirstRunDlgState {
    HWND win = nullptr;
    HWND status = nullptr;
    HWND hide = nullptr;
    HWND go[FIRST_RUN_STEPS] = {};
    unsigned dpi = 96;
    HFONT font = nullptr;
};
static FirstRunDlgState g_fr;

static HWND fr_control(const wchar_t* cls, const wchar_t* text, DWORD style,
                       int x, int y, int w, int h, int id) {
    HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style,
                             ui_px(x), ui_px(y), ui_px(w), ui_px(h), g_fr.win,
                             reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                             GetModuleHandleW(nullptr), nullptr);
    SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(ui_dialog_font()), TRUE);
    return c;
}

// Der Stand kommt aus dem Editor, nicht aus dem Fenster: Projekt, Karten und
// Events der aktuellen Karte. So bleibt ein Häkchen auch dann richtig, wenn
// der Nutzer den Schritt ohne dieses Fenster erledigt hat.
static FirstRunFacts first_run_facts() {
    FirstRunFacts facts;
    facts.has_project = !g.project_dir.empty();
    facts.map_count = static_cast<int>(g.map_files.size());
    int events = 0;
    if (const JsonValue* arr = g.map_root.find("events"); arr && arr->is_arr())
        events += static_cast<int>(arr->arr.size());
    if (const JsonValue* arr = g.map_root.find("npcs"); arr && arr->is_arr())
        events += static_cast<int>(arr->arr.size());
    facts.event_count = events;
    return facts;
}

// Nicht static: editor_main.cpp deklariert die Funktion vorwärts (Karten laden,
// Kartenbaum, Playtest ziehen die Häkchen nach). Eine static-Definition nach
// einer nicht-statischen Deklaration ist ein Compile-Fehler.
void first_run_refresh() {
    if (!g_fr.win) return;
    const FirstRunFacts facts = first_run_facts();
    const FirstRunState& state = g.settings.first_run;
    const FirstRunStepSpec* specs = first_run_specs();
    const int naechster = first_run_next_step(state, facts);
    for (int i = 0; i < FIRST_RUN_STEPS; ++i) {
        SetWindowTextW(GetDlgItem(g_fr.win, IDFR_TITLE + i),
                       utf8_to_wide(first_run_step_line(i, state, facts)).c_str());
        SetWindowTextW(GetDlgItem(g_fr.win, IDFR_HINT + i),
                       utf8_to_wide(specs[i].hint).c_str());
        // Erledigte Schritte brauchen keinen Knopf; der nächste ist Default.
        const bool offen = !first_run_step_done(i, state, facts);
        EnableWindow(g_fr.go[i], offen);
    }
    if (g_fr.status) {
        std::string text = first_run_summary(state, facts);
        if (naechster >= 0) text += " - nächster Schritt: " + std::string(specs[naechster].title);
        SetWindowTextW(g_fr.status, utf8_to_wide(text).c_str());
    }
    if (g_fr.hide)
        SendMessageW(g_fr.hide, BM_SETCHECK, state.dismissed ? BST_CHECKED : BST_UNCHECKED, 0);
}

// Führt zum passenden Dialog. Ein Schritt ohne Projekt ergibt keinen Sinn -
// der Editor meldet das selbst, hier wird nicht zusätzlich blockiert.
static void fr_go(int step) {
    switch (step) {
        case FirstRunProject:  PostMessageW(g.main, WM_COMMAND, ID_MENU_PROJECT, 0); break;
        case FirstRunMap:      PostMessageW(g.main, WM_COMMAND, ID_MENU_MAPNEW, 0); break;
        case FirstRunEvent:    PostMessageW(g.main, WM_COMMAND, ID_MENU_EVENTS, 0); break;
        case FirstRunPlaytest: PostMessageW(g.main, WM_COMMAND, ID_MENU_PLAYTEST, 0); break;
        default: break;
    }
}

static LRESULT CALLBACK fr_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_COMMAND: {
            const int id = LOWORD(wp), code = HIWORD(wp);
            for (int i = 0; i < FIRST_RUN_STEPS; ++i)
                if (id == IDFR_GO + i && code == BN_CLICKED) { fr_go(i); return 0; }
            if (id == IDFR_HIDE && code == BN_CLICKED) {
                g.settings.first_run.dismissed =
                    SendMessageW(g_fr.hide, BM_GETCHECK, 0, 0) == BST_CHECKED;
                settings_save();
                first_run_refresh();
                return 0;
            }
            if (code != BN_CLICKED) return 0;
            if (id == IDFR_REFRESH) { first_run_refresh(); return 0; }
            if (id == IDFR_CLOSE)   { DestroyWindow(h); return 0; }
            return 0;
        }
        case WM_DPICHANGED:
            dialog_dpi_changed(h, wp, lp, g_fr.dpi, g_fr.font);
            tooltip_update_dpi(h, g_fr.dpi);
            return 0;
        case WM_CLOSE:
            DestroyWindow(h);
            return 0;
        case WM_DESTROY:
            if (g_fr.win == h) {
                if (g_fr.font) DeleteObject(g_fr.font);
                g_fr = FirstRunDlgState{};
            }
            return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

void open_first_run_dialog() {
    if (g_fr.win) {
        first_run_refresh();
        SetForegroundWindow(g_fr.win);
        return;
    }
    WNDCLASSW wc{};
    wc.lpfnWndProc = fr_proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"RuneEditorFirstRunDlg";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    RegisterClassW(&wc);

    RECT mr{};
    GetWindowRect(g.main, &mr);
    g_fr.dpi = ui_dpi();
    const DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU;
    int outer_w = 0, outer_h = 0;
    dialog_client_to_outer(style, WS_EX_DLGMODALFRAME, g_fr.dpi,
                           dialog_scale(FIRST_RUN_CLIENT_WIDTH, g_fr.dpi),
                           dialog_scale(FIRST_RUN_CLIENT_HEIGHT, g_fr.dpi),
                           outer_w, outer_h);
    g_fr.win = CreateWindowExW(WS_EX_DLGMODALFRAME, L"RuneEditorFirstRunDlg",
                               L"Erste Schritte - Rune3D", style,
                               mr.left + ui_px(180), mr.top + ui_px(110),
                               outer_w, outer_h,
                               g.main, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!g_fr.win) return;

    const FirstRunStepSpec* specs = first_run_specs();
    for (int i = 0; i < FIRST_RUN_STEPS; ++i) {
        const int y = FIRST_RUN_ROW_TOP + i * FIRST_RUN_ROW_STEP;
        fr_control(L"Static", L"", 0, 12, y, 470, FIRST_RUN_TITLE_HEIGHT,
                   IDFR_TITLE + i);
        fr_control(L"Static", L"", 0, 28, y + FIRST_RUN_HINT_TOP, 454,
                   FIRST_RUN_HINT_HEIGHT, IDFR_HINT + i);
        g_fr.go[i] = fr_control(L"Button", utf8_to_wide(specs[i].button).c_str(),
                                BS_PUSHBUTTON, 232, y + FIRST_RUN_BUTTON_TOP, 250,
                                FIRST_RUN_BUTTON_HEIGHT, IDFR_GO + i);
    }
    g_fr.status = fr_control(L"Static", L"", 0, 12, FIRST_RUN_STATUS_TOP, 470,
                             FIRST_RUN_STATUS_HEIGHT, IDFR_STATUS);
    fr_control(L"Button", L"Aktualisieren", BS_PUSHBUTTON,
               232, FIRST_RUN_ACTIONS_TOP, 130, FIRST_RUN_ACTION_HEIGHT, IDFR_REFRESH);
    fr_control(L"Button", L"Schließen", BS_PUSHBUTTON,
               372, FIRST_RUN_ACTIONS_TOP, 110, FIRST_RUN_ACTION_HEIGHT, IDFR_CLOSE);
    g_fr.hide = fr_control(L"Button", L"Nicht mehr von selbst anzeigen", BS_AUTOCHECKBOX,
                           12, FIRST_RUN_CHECK_TOP, 300, FIRST_RUN_CHECK_HEIGHT, IDFR_HIDE);

    first_run_refresh();
    tooltip_attach(g_fr.win, g_fr.dpi);   // B9
    ShowWindow(g_fr.win, SW_SHOW);
    SetForegroundWindow(g_fr.win);
}

// Beim Start: nur öffnen, wenn wirklich noch etwas offen ist.
void first_run_auto_open() {
    if (first_run_should_open(g.settings.first_run, first_run_facts()))
        open_first_run_dialog();
}
