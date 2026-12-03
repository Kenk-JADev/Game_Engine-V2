#pragma once
// ============================================================================
//  B8: Playtest-Optionen (Umschalt+F4).
//
//  F4 startet weiter sofort mit den gespeicherten Optionen — der schnelle
//  Ablauf bleibt also ein Tastendruck. Dieser Dialog stellt die Optionen ein:
//
//    * Karte: aktuelle Editor-Karte (Standard), Projekt-Startkarte oder eine
//      feste Karte aus dem Projekt.
//    * Startposition X/Z und Blickrichtung (leer/aus = Start der Karte).
//    * Titelbild zeigen: Weg über Scene_Title (Neues Spiel/Laden).
//    * Debug-Modus: setzt $DEBUG für eigene Skripte.
//    * Kampf testen: Truppe aus database.json (oder frei eingetippt).
//
//  "Starten" übernimmt UND startet, "Nur speichern" übernimmt ohne Start.
//  Die Rechnung/Prüfung/Persistenz steht portabel in playtest_options.h.
//
//  Die Fensterklasse heißt bewusst ...OptionsDlg: "RuneEditorPlaytestDlg"
//  gehört dem Statusfenster aus open_playtest_window (andere WndProc).
//
//  Eingebunden in editor_main.cpp INNERHALB von namespace rune::editor, nach
//  ui_px/utf8_to_wide/control_text/g/editor_prompt_text. Die portablen Header
//  (playtest_options.h, playtest_layout.h) sind bereits auf Dateiebene
//  eingebunden — hier bewusst nicht erneut, siehe tools/lint_repo.rb.
// ============================================================================

enum {
    IDPT_MAP      = 8440,
    IDPT_POS      = 8441,   // Häkchen "Startposition setzen"
    IDPT_X        = 8442,
    IDPT_Z        = 8443,
    IDPT_YAW_ON   = 8444,
    IDPT_YAW      = 8445,
    IDPT_TITLE    = 8446,
    IDPT_DEBUG    = 8447,
    IDPT_BATTLE   = 8448,
    IDPT_TROOP    = 8449,
    IDPT_START    = 8450,
    IDPT_SAVE     = 8451,
    IDPT_CANCEL   = 8452,
    IDPT_STATUS   = 8453,
};

struct PlaytestDlgState {
    HWND win = nullptr;
    HWND map = nullptr, troop = nullptr, status = nullptr;
    unsigned dpi = 96;
    HFONT font = nullptr;
    std::vector<std::string> map_ids;    // zur Combo-Reihenfolge (ohne Titelzeilen)
    std::string current_map;             // Karten-ID der aktuellen Editor-Karte
    PlaytestOptions result;
    bool done = false;
    bool accepted = false;   // übernehmen (Starten oder Nur speichern)
    bool start = false;      // zusätzlich starten
};
static PlaytestDlgState g_pt;

static HWND pt_control(const wchar_t* cls, const wchar_t* text, DWORD style,
                       int x, int y, int w, int h, int id) {
    HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style,
                             ui_px(x), ui_px(y), ui_px(w), ui_px(h), g_pt.win,
                             reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                             GetModuleHandleW(nullptr), nullptr);
    SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(ui_dialog_font()), TRUE);
    return c;
}

static void pt_status(const std::string& text) {
    if (g_pt.status) SetWindowTextW(g_pt.status, utf8_to_wide(text).c_str());
}

static std::string pt_text(int id) {
    return control_text(GetDlgItem(g_pt.win, id));
}

static bool pt_checked(int id) {
    HWND control = GetDlgItem(g_pt.win, id);
    return control && SendMessageW(control, BM_GETCHECK, 0, 0) == BST_CHECKED;
}

static void pt_set_checked(int id, bool checked) {
    HWND control = GetDlgItem(g_pt.win, id);
    if (control) SendMessageW(control, BM_SETCHECK, checked ? BST_CHECKED : BST_UNCHECKED, 0);
}

// Truppen aus database.json für die Auswahlliste. Ein fehlendes oder kaputtes
// Register ist kein Fehler: das Feld bleibt frei beschreibbar.
static std::vector<std::string> pt_troop_choices() {
    std::vector<std::string> out;
    std::string text;
    if (g.project_dir.empty() || !read_file(g.project_dir + "\\database.json", text)) return out;
    try {
        const JsonValue db = json_parse(text);
        const JsonValue* troops = db.is_obj() ? db.find("troops") : nullptr;
        if (!troops || !troops->is_arr()) return out;
        for (const JsonValue& troop : troops->arr) {
            if (!troop.is_obj()) continue;
            const JsonValue* id = troop.find("id");
            const JsonValue* name = troop.find("name");
            std::string label;
            if (id && id->is_num()) label = std::to_string(static_cast<int>(id->number()));
            else if (id && id->is_str()) label = id->str;
            if (label.empty()) continue;
            if (name && name->is_str() && !name->str.empty()) label += " - " + name->str;
            out.push_back(label);
        }
    } catch (const std::exception&) {
        return {};
    }
    return out;
}

// Aus "1 - Schleim" wird die ID "1"; ein frei getippter Name bleibt stehen.
static std::string pt_troop_value(const std::string& label) {
    const std::size_t trenner = label.find(" - ");
    if (trenner == std::string::npos) return label;
    const std::string kopf = label.substr(0, trenner);
    if (kopf.empty()) return label;
    for (char c : kopf) if (c < '0' || c > '9') return label;
    return kopf;
}

// Eingaben einsammeln und prüfen. Ungültiges wird gemeldet, nicht ersetzt.
static bool pt_collect(PlaytestOptions& out) {
    out = PlaytestOptions{};
    const int sel = static_cast<int>(SendMessageW(g_pt.map, CB_GETCURSEL, 0, 0));
    if (sel <= 0) {
        out.map_choice = sel == 0 ? PlaytestMapChoice::CurrentMap : PlaytestMapChoice::ProjectStart;
    } else {
        const std::size_t index = static_cast<std::size_t>(sel - 2);
        if (index >= g_pt.map_ids.size()) {
            pt_status("Bitte eine Karte wählen.");
            return false;
        }
        out.map_choice = PlaytestMapChoice::Named;
        out.map = g_pt.map_ids[index];
    }
    out.use_position = pt_checked(IDPT_POS);
    if (out.use_position) {
        if (!map_props_number(pt_text(IDPT_X), out.x) || !map_props_number(pt_text(IDPT_Z), out.z)) {
            pt_status("Startposition: X und Z müssen Zahlen sein.");
            return false;
        }
    }
    out.use_yaw = pt_checked(IDPT_YAW_ON);
    if (out.use_yaw && !map_props_number(pt_text(IDPT_YAW), out.yaw)) {
        pt_status("Blickrichtung muss eine Zahl in Grad sein.");
        return false;
    }
    out.show_title = pt_checked(IDPT_TITLE);
    out.debug = pt_checked(IDPT_DEBUG);
    out.battle_test = pt_checked(IDPT_BATTLE);
    if (out.battle_test) out.troop = pt_troop_value(pt_text(IDPT_TROOP));
    const PlaytestCheck check = playtest_options_check(out);
    if (!check.ok) {
        pt_status(check.error);
        return false;
    }
    return true;
}

static void pt_accept(bool start) {
    PlaytestOptions options;
    if (!pt_collect(options)) return;
    g_pt.result = options;
    g_pt.accepted = true;
    g_pt.start = start;
    g_pt.done = true;
}

// Häkchen steuern die Zugehörigkeit der Felder - ausgegraut ist klarer als
// ein Feld, dessen Inhalt still ignoriert wird.
static void pt_sync_enabled() {
    const bool position = pt_checked(IDPT_POS);
    EnableWindow(GetDlgItem(g_pt.win, IDPT_X), position);
    EnableWindow(GetDlgItem(g_pt.win, IDPT_Z), position);
    const bool yaw = pt_checked(IDPT_YAW_ON);
    EnableWindow(GetDlgItem(g_pt.win, IDPT_YAW), yaw);
    const bool battle = pt_checked(IDPT_BATTLE);
    EnableWindow(g_pt.troop, battle);
    // Ein Kampf braucht ein laufendes Spiel: Titelbild ist dann nicht möglich.
    HWND title = GetDlgItem(g_pt.win, IDPT_TITLE);
    if (battle && pt_checked(IDPT_TITLE)) SendMessageW(title, BM_SETCHECK, BST_UNCHECKED, 0);
    EnableWindow(title, !battle);
}

static LRESULT CALLBACK pt_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_COMMAND: {
            const int id = LOWORD(wp), code = HIWORD(wp);
            if (id == IDPT_POS || id == IDPT_YAW_ON || id == IDPT_BATTLE || id == IDPT_TITLE) {
                if (code == BN_CLICKED) pt_sync_enabled();
                return 0;
            }
            if (code != BN_CLICKED) return 0;
            if (id == IDPT_START)  { pt_accept(true); return 0; }
            if (id == IDPT_SAVE)   { pt_accept(false); return 0; }
            if (id == IDPT_CANCEL) { g_pt.done = true; return 0; }
            return 0;
        }
        case WM_DPICHANGED:
            dialog_dpi_changed(h, wp, lp, g_pt.dpi, g_pt.font);
            tooltip_update_dpi(h, g_pt.dpi);
            return 0;
        case WM_CLOSE:
            g_pt.done = true;
            return 0;
        case WM_DESTROY:
            if (g_pt.win == h) {
                if (g_pt.font) { DeleteObject(g_pt.font); g_pt.font = nullptr; }
                g_pt.win = nullptr;
            }
            return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

// Öffnet den Dialog. true = Optionen übernommen; `start` sagt, ob zusätzlich
// gestartet werden soll. Die Kartenliste kommt aus dem Editor (map_files).
static bool open_playtest_options_dialog(PlaytestOptions& options, bool& start,
                                         const std::string& current_map) {
    start = false;
    WNDCLASSW wc{};
    wc.lpfnWndProc = pt_proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"RuneEditorPlaytestOptionsDlg";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    RegisterClassW(&wc);

    g_pt = PlaytestDlgState{};
    g_pt.current_map = current_map;
    g_pt.dpi = ui_dpi();
    RECT owner_rc{};
    GetWindowRect(g.main, &owner_rc);
    const DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU;
    // CreateWindowExW erwartet Außenmaße; der Entwurf nennt die Clientgröße.
    int outer_w = 0, outer_h = 0;
    dialog_client_to_outer(style, WS_EX_DLGMODALFRAME, g_pt.dpi,
                           dialog_scale(PLAYTEST_CLIENT_WIDTH, g_pt.dpi),
                           dialog_scale(PLAYTEST_CLIENT_HEIGHT, g_pt.dpi),
                           outer_w, outer_h);
    const int x = owner_rc.left + ((owner_rc.right - owner_rc.left) - outer_w) / 2;
    const int y = owner_rc.top + ((owner_rc.bottom - owner_rc.top) - outer_h) / 2;
    g_pt.win = CreateWindowExW(WS_EX_DLGMODALFRAME, L"RuneEditorPlaytestOptionsDlg",
        L"Playtest-Optionen - Rune3D", style,
        x, y, outer_w, outer_h, g.main, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!g_pt.win) return false;

    pt_control(L"Static", L"Startkarte:", 0, 12, 14, 90, 20, 0);
    g_pt.map = pt_control(L"ComboBox", nullptr, CBS_DROPDOWNLIST | WS_VSCROLL,
                          104, 10, 332, 300, IDPT_MAP);
    const std::wstring aktuell = current_map.empty()
        ? std::wstring(L"Aktuelle Editor-Karte")
        : (L"Aktuelle Editor-Karte (" + utf8_to_wide(current_map) + L")");
    SendMessageW(g_pt.map, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(aktuell.c_str()));
    SendMessageW(g_pt.map, CB_ADDSTRING, 0,
                 reinterpret_cast<LPARAM>(L"Projekt-Startkarte (system.json)"));
    for (const std::string& file : g.map_files) {
        std::string id;
        if (!playtest_map_id(file, id)) continue;
        g_pt.map_ids.push_back(id);
        const int index = static_cast<int>(g_pt.map_ids.size()) - 1;
        std::wstring label = utf8_to_wide(id);
        if (index < static_cast<int>(g.map_names.size()) && !g.map_names[index].empty())
            label += L" - " + utf8_to_wide(g.map_names[index]);
        SendMessageW(g_pt.map, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label.c_str()));
    }
    int map_sel = 0;
    if (options.map_choice == PlaytestMapChoice::ProjectStart) map_sel = 1;
    else if (options.map_choice == PlaytestMapChoice::Named) {
        for (std::size_t i = 0; i < g_pt.map_ids.size(); ++i)
            if (g_pt.map_ids[i] == options.map) { map_sel = static_cast<int>(i) + 2; break; }
    }
    SendMessageW(g_pt.map, CB_SETCURSEL, map_sel, 0);

    pt_control(L"Button", L"Startposition setzen (m):", BS_AUTOCHECKBOX,
               12, 46, 170, 22, IDPT_POS);
    pt_control(L"Static", L"X:", 0, 190, 48, 16, 20, 0);
    pt_control(L"Edit", nullptr, WS_BORDER | ES_LEFT, 208, 44, 60, 24, IDPT_X);
    pt_control(L"Static", L"Z:", 0, 278, 48, 16, 20, 0);
    pt_control(L"Edit", nullptr, WS_BORDER | ES_LEFT, 296, 44, 60, 24, IDPT_Z);
    pt_control(L"Button", L"Blickrichtung setzen:", BS_AUTOCHECKBOX,
               12, 78, 170, 22, IDPT_YAW_ON);
    pt_control(L"Edit", nullptr, WS_BORDER | ES_LEFT, 208, 76, 60, 24, IDPT_YAW);
    pt_control(L"Static", L"Grad (0 = Norden)", 0, 278, 78, 158, 20, 0);

    pt_control(L"Button", L"Titelbild zeigen (Neues Spiel / Laden)", BS_AUTOCHECKBOX,
               12, 112, 424, 22, IDPT_TITLE);
    pt_control(L"Button", L"Debug-Modus ($DEBUG für eigene Skripte)", BS_AUTOCHECKBOX,
               12, 140, 424, 22, IDPT_DEBUG);
    pt_control(L"Button", L"Kampf testen mit Truppe:", BS_AUTOCHECKBOX,
               12, 168, 210, 22, IDPT_BATTLE);
    g_pt.troop = pt_control(L"ComboBox", nullptr, CBS_DROPDOWN | WS_VSCROLL,
                            236, 166, 200, 300, IDPT_TROOP);
    for (const std::string& wahl : pt_troop_choices())
        SendMessageW(g_pt.troop, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(utf8_to_wide(wahl).c_str()));
    pt_control(L"Static", L"ID oder Name - leer lassen für Zufallskämpfe der Karte",
               0, 12, 196, 424, 20, 0);

    pt_control(L"Static",
               L"Ohne Häkchen gilt der Start der Karte bzw. der Projektstart. "
               L"F4 startet sofort mit diesen Einstellungen.",
               0, 12, 226, 424, 34, 0);
    pt_control(L"Static", L"Kurz:", 0, 12, 268, 40, 20, 0);
    HWND kurzfassung = pt_control(L"Static", nullptr, 0, 54, 266, 382, 34, 0);
    SetWindowTextW(kurzfassung, utf8_to_wide(playtest_options_summary(options, current_map)).c_str());

    pt_control(L"Button", L"Starten", BS_DEFPUSHBUTTON,
               12, 330, 110, DIALOG_BUTTON_HEIGHT, IDPT_START);
    pt_control(L"Button", L"Nur speichern", BS_PUSHBUTTON,
               130, 330, 120, DIALOG_BUTTON_HEIGHT, IDPT_SAVE);
    pt_control(L"Button", L"Abbrechen", BS_PUSHBUTTON,
               342, 330, 110, DIALOG_BUTTON_HEIGHT, IDPT_CANCEL);
    g_pt.status = pt_control(L"Static", nullptr, 0, 12, 366, 440, 18, IDPT_STATUS);

    // Gespeicherte Werte in die Felder schreiben.
    pt_set_checked(IDPT_POS, options.use_position);
    SetWindowTextW(GetDlgItem(g_pt.win, IDPT_X),
                   utf8_to_wide(playtest_number_text(options.x)).c_str());
    SetWindowTextW(GetDlgItem(g_pt.win, IDPT_Z),
                   utf8_to_wide(playtest_number_text(options.z)).c_str());
    pt_set_checked(IDPT_YAW_ON, options.use_yaw);
    SetWindowTextW(GetDlgItem(g_pt.win, IDPT_YAW),
                   utf8_to_wide(playtest_number_text(options.yaw)).c_str());
    pt_set_checked(IDPT_TITLE, options.show_title);
    pt_set_checked(IDPT_DEBUG, options.debug);
    pt_set_checked(IDPT_BATTLE, options.battle_test);
    if (!options.troop.empty())
        SetWindowTextW(g_pt.troop, utf8_to_wide(options.troop).c_str());
    pt_sync_enabled();
    pt_status("Umschalt+F4 öffnet diesen Dialog; F4 startet direkt.");

    EnableWindow(g.main, FALSE);
    tooltip_attach(g_pt.win, g_pt.dpi);   // B9
    ShowWindow(g_pt.win, SW_SHOW);
    SetForegroundWindow(g_pt.win);
    MSG m{};
    while (!g_pt.done && GetMessageW(&m, nullptr, 0, 0) > 0) {
        if (help_context_handle_f1(m)) continue;   // B9: eigene Schleife, eigenes F1
        if (!g_pt.win || !IsDialogMessageW(g_pt.win, &m)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }
    if (g_pt.win) DestroyWindow(g_pt.win);
    EnableWindow(g.main, TRUE);
    SetForegroundWindow(g.main);
    if (!g_pt.accepted) return false;
    options = g_pt.result;
    start = g_pt.start;
    return true;
}
