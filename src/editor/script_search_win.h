#pragma once
// ============================================================================
//  B6: Trefferliste der Suche über alle Scripts (F11) — Win32-Fenster.
//
//  Wird NACH script_dialog_win.h eingebunden und braucht dessen g_sc sowie
//  sc_jump_to_hit(). Die gesamte Suche und die Rechteck-Rechnung stehen portabel
//  in script_search.h / script_layout.h; hier steht nur die Umsetzung.
//
//  Das Fenster gehört dem Script-Editor (owner), wird also mit ihm geschlossen.
//  Es ist moduslos: man kann weitersuchen und im Code arbeiten. Doppelklick oder
//  „Springen“ wählt das Script aus und markiert die Fundstelle.
// ============================================================================

enum {
    IDSR_LIST = 6101, IDSR_SUMMARY = 6102, IDSR_JUMP = 6103, IDSR_CLOSE = 6104,
    IDSR_REPLACE = 6105,  // B6: Ersetzen über alle Scripts (mit Rückfrage)
    IDSR_CASE = 6106      // B6: Groß/klein beachten — gilt für Suche und Ersetzen
};

struct ScriptSearchState {
    HWND win = nullptr, list = nullptr, summary = nullptr;
    HFONT font = nullptr;
    unsigned dpi = 96;
    // Vorgabe ist exakte Schreibweise: groß/klein-ignoriertes Ersetzen
    // würde die Original-Schreibweise in den Defaultscripts überschreiben.
    bool match_case = true;
    std::string needle;
    ScriptSearchResult result;
};
static ScriptSearchState g_srch;

void srch_layout() {
    if (!g_srch.win) return;
    RECT rc{}; GetClientRect(g_srch.win, &rc);
    const ScriptSearchLayout L = script_search_layout_compute(rc.right, rc.bottom, g_srch.dpi);
    const auto move = [](HWND h, const ScriptRect& r) {
        if (h) MoveWindow(h, r.x, r.y, r.w, r.h, TRUE);
    };
    move(g_srch.summary, L.summary);
    move(GetDlgItem(g_srch.win, IDSR_CASE), L.match_case);
    move(g_srch.list, L.list);
    move(GetDlgItem(g_srch.win, IDSR_JUMP), L.jump);
    move(GetDlgItem(g_srch.win, IDSR_REPLACE), L.replace);
    move(GetDlgItem(g_srch.win, IDSR_CLOSE), L.close);
}

void srch_set_fonts(unsigned dpi) {
    g_srch.dpi = dpi ? dpi : 96;
    HFONT old = g_srch.font;
    g_srch.font = event_view_make_font(g_srch.dpi);
    if (g_srch.win) {
        const auto apply = [](HWND h) {
            if (h) SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(g_srch.font), TRUE);
        };
        apply(g_srch.summary);
        apply(GetDlgItem(g_srch.win, IDSR_CASE));
        apply(g_srch.list);
        apply(GetDlgItem(g_srch.win, IDSR_JUMP));
        apply(GetDlgItem(g_srch.win, IDSR_REPLACE));
        apply(GetDlgItem(g_srch.win, IDSR_CLOSE));
    }
    if (old) DeleteObject(old);
}

// Trefferliste füllen. LB_ITEMDATA trägt den Index in result.hits, damit die
// Reihenfolge der Anzeige nichts über die Zuordnung aussagen muss.
void srch_fill() {
    if (!g_srch.list) return;
    SendMessageW(g_srch.list, LB_RESETCONTENT, 0, 0);
    const JsonValue* list = sc_list();
    for (std::size_t i = 0; i < g_srch.result.hits.size(); ++i) {
        const ScriptSearchHit& hit = g_srch.result.hits[i];
        std::string name;
        if (list && hit.script < list->arr.size()) {
            const ScriptForm form = script_form_read(list->arr[hit.script]);
            name = form.name;
        }
        const std::wstring wide = utf8_to_wide(script_search_label(hit, name));
        const LRESULT row = SendMessageW(g_srch.list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(wide.c_str()));
        if (row != LB_ERR && row != LB_ERRSPACE)
            SendMessageW(g_srch.list, LB_SETITEMDATA, static_cast<WPARAM>(row), static_cast<LPARAM>(i));
    }
    if (!g_srch.result.hits.empty()) SendMessageW(g_srch.list, LB_SETCURSEL, 0, 0);
    EnableWindow(GetDlgItem(g_srch.win, IDSR_JUMP), !g_srch.result.hits.empty());

    std::string summary;
    if (g_srch.result.total == 0) {
        summary = "Kein Treffer für „" + g_srch.needle + "“ in " +
                  std::to_string(g_srch.result.scripts) + " Script(s).";
    } else {
        summary = std::to_string(g_srch.result.total) + " Treffer in " +
                  std::to_string(g_srch.result.scripts) + " Script(s) durchsucht";
        if (g_srch.result.truncated)
            summary += " — angezeigt werden die ersten " + std::to_string(g_srch.result.hits.size());
        summary += ". Doppelklick springt zur Fundstelle.";
    }
    summary += g_srch.match_case ? "  [exakte Schreibweise]" : "  [Groß/klein egal]";
    if (g_srch.summary) ev_set_text(g_srch.summary, summary);
    if (g_srch.win) SetWindowTextW(g_srch.win, L"Suche in allen Scripts");
}

void srch_jump() {
    if (!g_srch.list) return;
    const LRESULT row = SendMessageW(g_srch.list, LB_GETCURSEL, 0, 0);
    if (row == LB_ERR) return;
    const LRESULT data = SendMessageW(g_srch.list, LB_GETITEMDATA, static_cast<WPARAM>(row), 0);
    if (data == LB_ERR || data < 0 || static_cast<std::size_t>(data) >= g_srch.result.hits.size()) return;
    sc_jump_to_hit(g_srch.result.hits[static_cast<std::size_t>(data)], g_srch.needle);
}

// B6: Ersetzen über alle Scripts. Erst Vorschau + Rückfrage, dann schreiben.
// Die XP-Defaultscripts tragen das Spiel, deshalb nennt die Rückfrage die
// betroffenen Scripts beim Namen und sagt ausdrücklich, dass erst Speichern
// die Datei ändert.
void srch_replace_all() {
    if (!g_srch.win || !g_sc.win || !g_sc.loaded) return;
    const HWND find = GetDlgItem(g_sc.win, IDSC_FIND);
    const HWND replace = GetDlgItem(g_sc.win, IDSC_REPLACE);
    std::string needle, replacement;
    if (!control_text_strict(find, needle) || !control_text_strict(replace, replacement)) {
        data_prompt(g_srch.win, L"Suchfeld oder Ersetzen-Feld enthält ungültiges Unicode.",
                    L"Nicht ersetzt", MB_OK | MB_ICONWARNING);
        return;
    }
    if (needle.empty()) {
        if (find) SetFocus(find);
        sc_status("Suchbegriff eingeben (Strg+F), dann „Alle Scripts“");
        return;
    }
    if (needle == replacement) {
        sc_status("Suchtext und Ersatz sind gleich — nichts zu tun");
        return;
    }
    // Offene Änderungen zuerst übernehmen, damit Vorschau und Dokument passen.
    if (!sc_flush_selection() || !sc_apply()) return;

    const ScriptReplacePlan plan = script_replace_plan(g_sc.root, needle, replacement, SC_TEXT_LIMIT, g_srch.match_case);
    if (plan.affected.empty()) {
        std::string msg = "„" + needle + "“ wurde in keinem änderbaren Script gefunden.";
        if (plan.protected_hits)
            msg += "\n" + std::to_string(plan.protected_hits) + " Treffer liegen in geschützten Scripts.";
        if (plan.oversized_hits)
            msg += "\n" + std::to_string(plan.oversized_hits) + " Treffer würden das Script zu groß machen.";
        data_prompt(g_srch.win, utf8_to_wide(msg).c_str(), L"Nichts ersetzt", MB_OK | MB_ICONINFORMATION);
        return;
    }

    std::string msg = std::to_string(plan.replacements) + " Ersetzung(en) in " +
        std::to_string(plan.affected.size()) + " Script(s):\n\n";
    const std::size_t shown = std::min<std::size_t>(plan.affected.size(), 8);
    for (std::size_t i = 0; i < shown; ++i) {
        const ScriptReplaceEntry& e = plan.affected[i];
        msg += "  " + script_index_label(e.script) + " " + (e.name.empty() ? "[namenlos]" : e.name) +
               "  (" + std::to_string(e.count) + ")\n";
    }
    if (plan.affected.size() > shown)
        msg += "  … und " + std::to_string(plan.affected.size() - shown) + " weitere\n";
    msg += "\n„" + needle + "“  →  ";
    msg += replacement.empty() ? std::string("[leer — die Treffer werden gelöscht]") : "„" + replacement + "“";
    msg += "\n";
    if (plan.protected_hits)
        msg += "\n" + std::to_string(plan.protected_hits) + " Treffer in geschützten Scripts bleiben unverändert.";
    if (plan.oversized_hits)
        msg += "\n" + std::to_string(plan.oversized_hits) + " Treffer würden das Script zu groß machen und bleiben unverändert.";
    msg += g_srch.match_case
        ? "\nErsetzt wird nur die exakte Schreibweise — die Großschreibung bleibt erhalten."
        : "\nAchtung: Groß/klein wird ignoriert, die Original-Schreibweise wird überschrieben.";
    msg += "\n\nAuch die XP-Defaultscripts sind betroffen, soweit sie änderbar sind."
           "\nErst Speichern schreibt scripts.json — „Neu laden“ verwirft alles."
           "\n\nWirklich in allen Scripts ersetzen?";
    if (data_prompt(g_srch.win, utf8_to_wide(msg).c_str(), L"Über alle Scripts ersetzen",
                    MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) {
        sc_status("Ersetzen abgebrochen — nichts geändert");
        return;
    }

    const ScriptReplaceOutcome done = script_replace_apply(g_sc.root, needle, replacement, SC_TEXT_LIMIT, g_srch.match_case);
    if (!done.ok) {
        data_prompt(g_srch.win, utf8_to_wide(done.error).c_str(), L"Nicht ersetzt", MB_OK | MB_ICONERROR);
        return;
    }
    g_sc.dirty = true;
    // Anzeige und Vergleichsstand neu aus dem Dokument lesen, damit ein späteres
    // Übernehmen den alten Text nicht zurückschreibt.
    sc_refresh_list();
    sc_refresh_fields();
    sc_title();
    g_srch.needle = needle;
    g_srch.result = script_search_all(g_sc.root, needle, SCRIPT_SEARCH_MAX_HITS, g_srch.match_case);
    srch_fill();
    const std::string info = std::to_string(done.replacements) + " Ersetzung(en) in " +
        std::to_string(done.scripts) + " Script(s) — Speichern nicht vergessen";
    sc_status(info);
    if (g_srch.summary) ev_set_text(g_srch.summary, info);
}

LRESULT CALLBACK script_search_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_SIZE: srch_layout(); return 0;
        case WM_GETMINMAXINFO: {
            auto* info = reinterpret_cast<MINMAXINFO*>(lp);
            const int w = main_layout_scale(SCRIPT_SEARCH_MIN_WIDTH, g_srch.dpi);
            const int hgt = main_layout_scale(SCRIPT_SEARCH_MIN_HEIGHT, g_srch.dpi);
            EventLayoutRect work{};
            if (event_view_work_area(h, nullptr, work)) {
                info->ptMinTrackSize.x = std::min(w, work.right - work.left);
                info->ptMinTrackSize.y = std::min(hgt, work.bottom - work.top);
            } else { info->ptMinTrackSize.x = w; info->ptMinTrackSize.y = hgt; }
            return 0;
        }
        case WM_DPICHANGED: {
            srch_set_fonts(LOWORD(wp));
            const RECT* suggested = reinterpret_cast<const RECT*>(lp);
            EventLayoutRect target = event_view_rect(*suggested), work{};
            if (event_view_work_area(h, suggested, work)) target = event_layout_fit(work, target);
            SetWindowPos(h, nullptr, target.left, target.top, target.right - target.left,
                         target.bottom - target.top, SWP_NOZORDER | SWP_NOACTIVATE);
            srch_layout();
            return 0;
        }
        case WM_COMMAND: {
            const int id = LOWORD(wp), code = HIWORD(wp);
            if (id == IDSR_CLOSE) { DestroyWindow(h); return 0; }
            if (id == IDSR_JUMP) { srch_jump(); return 0; }
            if (id == IDSR_REPLACE) { srch_replace_all(); return 0; }
            if (id == IDSR_CASE && code == BN_CLICKED) {
                // Ein Schalter für beides: die Trefferliste wird sofort neu
                // bestimmt, damit sie immer zum Ersetzungsplan passt.
                g_srch.match_case = SendMessageW(GetDlgItem(h, IDSR_CASE), BM_GETCHECK, 0, 0) == BST_CHECKED;
                if (!g_srch.needle.empty()) {
                    g_srch.result = script_search_all(g_sc.root, g_srch.needle,
                                                      SCRIPT_SEARCH_MAX_HITS, g_srch.match_case);
                    srch_fill();
                }
                return 0;
            }
            if (id == IDSR_LIST && code == LBN_DBLCLK) { srch_jump(); return 0; }
            return 0;
        }
        case WM_CLOSE: DestroyWindow(h); return 0;
        case WM_DESTROY:
            g_srch.list = nullptr;
            g_srch.summary = nullptr;
            return 0;
        case WM_NCDESTROY:
            if (g_srch.font) { DeleteObject(g_srch.font); g_srch.font = nullptr; }
            g_srch.win = nullptr;
            return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

// Wird aus dem Script-Editor gerufen („Alle Scripts“). Ein schon offenes Fenster
// wird wiederverwendet und nur mit dem neuen Suchbegriff gefüllt.
void sc_open_search() {
    if (!g_sc.win || !g_sc.loaded) return;
    const HWND find = GetDlgItem(g_sc.win, IDSC_FIND);
    const std::string needle = control_text(find);
    if (needle.empty()) {
        if (find) SetFocus(find);
        sc_status("Suchbegriff eingeben (Strg+F), dann „Alle Scripts“");
        return;
    }
    // Offene Änderungen zuerst übernehmen, damit die Treffer zum Dokument passen.
    if (!sc_flush_selection() || !sc_apply()) return;

    if (!g_srch.win) {
        static bool registered = false;
        if (!registered) {
            WNDCLASSW wc{};
            wc.lpfnWndProc = script_search_proc;
            wc.hInstance = GetModuleHandleW(nullptr);
            wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
            wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
            wc.lpszClassName = L"RuneEditorScriptSearch";
            if (!RegisterClassW(&wc)) {
                sc_status("Das Trefferfenster konnte nicht registriert werden");
                return;
            }
            registered = true;
        }
        g_srch.dpi = g_sc.dpi;
        srch_set_fonts(g_srch.dpi);
        EventLayoutRect work{};
        RECT owner{}; GetWindowRect(g_sc.win, &owner);
        int width = main_layout_scale(SCRIPT_SEARCH_MIN_WIDTH, g_srch.dpi);
        int height = main_layout_scale(SCRIPT_SEARCH_MIN_HEIGHT, g_srch.dpi);
        int x = owner.left + main_layout_scale(60, g_srch.dpi);
        int y = owner.top + main_layout_scale(60, g_srch.dpi);
        if (event_view_work_area(g_sc.win, &owner, work)) {
            const EventLayoutRect fitted = event_layout_fit(work, { x, y, x + width, y + height });
            x = fitted.left; y = fitted.top;
            width = fitted.right - fitted.left; height = fitted.bottom - fitted.top;
        }
        // Owner ist der Script-Editor: das Trefferfenster schließt mit ihm.
        g_srch.win = CreateWindowExW(0, L"RuneEditorScriptSearch", L"Suche in allen Scripts",
            WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | WS_MAXIMIZEBOX,
            x, y, width, height, g_sc.win, nullptr, GetModuleHandleW(nullptr), nullptr);
        if (!g_srch.win) {
            sc_status("Das Trefferfenster konnte nicht geöffnet werden");
            return;
        }
        g_srch.summary = CreateWindowExW(0, L"Static", L"", WS_CHILD | WS_VISIBLE | SS_LEFT,
            0, 0, 10, 10, g_srch.win, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDSR_SUMMARY)), GetModuleHandleW(nullptr), nullptr);
        CreateWindowExW(0, L"Button", L"Groß/klein beachten",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
            0, 0, 10, 10, g_srch.win, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDSR_CASE)),
            GetModuleHandleW(nullptr), nullptr);
        SendMessageW(GetDlgItem(g_srch.win, IDSR_CASE), BM_SETCHECK,
                     g_srch.match_case ? BST_CHECKED : BST_UNCHECKED, 0);
        g_srch.list = CreateWindowExW(0, L"ListBox", nullptr,
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_BORDER | WS_VSCROLL | WS_HSCROLL |
            LBS_NOTIFY | LBS_HASSTRINGS | LBS_NOINTEGRALHEIGHT,
            0, 0, 10, 10, g_srch.win, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDSR_LIST)), GetModuleHandleW(nullptr), nullptr);
        CreateWindowExW(0, L"Button", L"Springen", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
            0, 0, 10, 10, g_srch.win, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDSR_JUMP)), GetModuleHandleW(nullptr), nullptr);
        CreateWindowExW(0, L"Button", L"Alle ersetzen…", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
            0, 0, 10, 10, g_srch.win, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDSR_REPLACE)), GetModuleHandleW(nullptr), nullptr);
        CreateWindowExW(0, L"Button", L"Schließen", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
            0, 0, 10, 10, g_srch.win, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDSR_CLOSE)), GetModuleHandleW(nullptr), nullptr);
        if (!g_srch.summary || !g_srch.list) {
            DestroyWindow(g_srch.win);
            sc_status("Das Trefferfenster konnte seine Steuerelemente nicht anlegen");
            return;
        }
        // Lange Trefferzeilen sollen waagerecht scrollbar bleiben.
        SendMessageW(g_srch.list, LB_SETHORIZONTALEXTENT, static_cast<WPARAM>(main_layout_scale(1600, g_srch.dpi)), 0);
        srch_set_fonts(g_srch.dpi);
        srch_layout();
        ShowWindow(g_srch.win, SW_SHOW);
    }
    g_srch.needle = needle;
    g_srch.result = script_search_all(g_sc.root, needle, SCRIPT_SEARCH_MAX_HITS, g_srch.match_case);
    srch_fill();
    tooltip_attach(g_srch.win);   // B9
    SetForegroundWindow(g_srch.win);
    if (g_srch.list) SetFocus(g_srch.list);
    sc_status(std::to_string(g_srch.result.total) + " Treffer in allen Scripts");
}
