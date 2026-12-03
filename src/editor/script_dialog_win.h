#pragma once
// RGSS-/Ruby-Projektscripts. Innerhalb des Editor-Namensraums eingebunden.
// Das Spiel führt nur explizit markierte Startscripts automatisch aus; Code
// wird beim Syntaxprüfen nie ausgeführt. Die Projektdatei ist keine Sandbox.

enum {
    IDSC_LIST = 6001, IDSC_NEW = 6002, IDSC_DEL = 6003,
    IDSC_NAME = 6010, IDSC_CODE = 6011, IDSC_APPLY = 6012,
    IDSC_SAVE = 6013, IDSC_RELOAD = 6014, IDSC_CLOSE = 6015,
    IDSC_STATUS = 6016, IDSC_AUTOLOAD = 6017, IDSC_CHECK = 6018,
    IDSC_GUTTER = 6019, IDSC_CURSOR = 6020, IDSC_LIST_LABEL = 6021,
    IDSC_NAME_LABEL = 6022, IDSC_CODE_LABEL = 6023,
    IDSC_FIND = 6024, IDSC_FIND_NEXT = 6025, IDSC_FIND_LABEL = 6026,
    IDSC_REPLACE = 6027, IDSC_REPLACE_ONE = 6028, IDSC_REPLACE_ALL = 6029,
    IDSC_REPLACE_LABEL = 6030,  // Etappe 36: Suchen/Ersetzen wie XP
    IDSC_FIND_ALL = 6031,       // B6: Suche über alle Scripts (Trefferliste)
    IDSC_COPY = 6032, IDSC_PASTE = 6033, IDSC_DUP = 6034,
    IDSC_UP = 6035, IDSC_DOWN = 6036   // B6: Scriptliste bearbeiten
};

// B6: steht in script_search_win.h (braucht g_sc und sc_jump_to_hit).
void sc_open_search();
// B8: steht in script_backtrace_win.h (braucht g_sc, sc_show_script,
// sc_mark_error_line). Listet alle Frames einer Meldung zur Auswahl.
void sc_open_backtrace(const std::vector<ScriptBacktraceFrame>& frames);
constexpr UINT WM_SCRIPT_SELECT = WM_APP + 54;
constexpr UINT WM_SCRIPT_CURSOR = WM_APP + 55;
constexpr std::size_t SC_TEXT_LIMIT = 8u * 1024u * 1024u;

struct ScriptDlgState {
    HWND win = nullptr, list = nullptr, name = nullptr, code = nullptr, gutter = nullptr;
    HWND status = nullptr, cursor = nullptr, autoload = nullptr;
    HFONT ui_font = nullptr, code_font = nullptr;
    unsigned dpi = 96;
    std::string project, baseline;
    std::uint64_t project_epoch = 0;
    JsonValue root;
    ScriptForm before;
    int sel = -1, last_gutter_width = 0;
    bool loaded = false, baseline_present = false, dirty = false, touched = false;
    bool syncing = false, ready = false, select_queued = false, select_delayed = false;
    bool rich = false;   // B6: Codebereich ist ein RichEdit (Syntaxfarben möglich)
    int error_line = 0;  // B6: markierte Fehlerzeile des aktuellen Scripts (0 = keine)
    // B6: Scriptliste kopieren/einfügen und per Drag umhängen.
    ScriptClipboard clipboard;
    // B9: Undo/Redo für Struktur-Operationen (Neu/Löschen/Einfügen/Duplikat/
    // Verschieben). Tippen im Code bleibt beim nativen Undo des Controls.
    UndoHistory undo;
    // Quelle ist immer die aktuelle Auswahl (nicht eine gemerkte Zeile): nach
    // dem Klick lädt der Editor das Script nach und baut die Liste neu auf.
    bool drag_armed = false, dragging = false;
    int drag_to = -1;
    POINT drag_start{};
};
static ScriptDlgState g_sc;

struct ScriptSyncGuard {
    bool previous;
    ScriptSyncGuard() : previous(g_sc.syncing) { g_sc.syncing = true; }
    ~ScriptSyncGuard() { g_sc.syncing = previous; }
};

void sc_layout();
void sc_cursor_update();
bool sc_apply();
bool sc_save();
bool sc_reconcile_selection();
// B9: Die Undo-Helfer stehen weiter unten bei den Struktur-Operationen, werden
// aber schon von sc_paste/sc_duplicate/sc_move_to benutzt. C++ verlangt die
// Deklaration VOR dem ersten Aufruf - ohne diese beiden Zeilen baut der
// Windows-Editor nicht (kopflos geprüft in tools/editor_linkage_test.cpp).
std::string sc_snapshot();
void sc_push_undo(const std::string& label, const std::string& before);

void sc_status(const std::string& text) {
    if (g_sc.status) ev_set_text(g_sc.status, text);
}

void sc_title() {
    if (!g_sc.win) return;
    std::wstring title = L"RGSS Script-Editor — " + utf8_to_wide(g_sc.project);
    if (g_sc.dirty || g_sc.touched) title += L" *";
    SetWindowTextW(g_sc.win, title.c_str());
}

JsonValue* sc_list(bool create = false) {
    return g_sc.loaded ? script_document_list(g_sc.root, create) : nullptr;
}

JsonValue* sc_item() {
    JsonValue* list = sc_list();
    if (!list || g_sc.sel < 0 || static_cast<size_t>(g_sc.sel) >= list->arr.size()) return nullptr;
    return &list->arr[static_cast<size_t>(g_sc.sel)];
}

bool sc_project_matches() {
    return g_sc.project_epoch == g.project_epoch && g_sc.project == g.project_name && !g_sc.project.empty();
}

// Erst erfolgreich und vollständig einlesen, dann austauschen. Fehlerhafte
// Dateien und ein vorhandener Entwurf bleiben bei fehlgeschlagenem Reload da.
bool sc_load_file() {
    if (!sc_project_matches()) return false;
    DocumentStore store;
    DocumentSnapshot snapshot;
    assets::Result result = store.open(g.root, g_sc.project, false, "scripts.json");
    if (result == assets::Result::Ok) result = store.observe(snapshot);
    if (result != assets::Result::Ok) {
        document_result_notice(g_sc.win, L"Scripts nicht geladen", result, {}, g.project_dir);
        return false;
    }
    JsonValue root;
    if (!snapshot.present) root = JsonValue::make_obj();
    else if (script_document_parse(snapshot.bytes, root) != ScriptDocumentStatus::Ok) {
        data_prompt(g_sc.win, L"scripts.json ist beschädigt, mehrdeutig oder kein gültiges Scriptdokument. "
                              L"Die Datei und ein vorhandener Entwurf bleiben unverändert. Bitte extern prüfen.",
                    L"Scripts nicht geladen", MB_OK | MB_ICONERROR);
        return false;
    }
    g_sc.root = std::move(root);
    g_sc.baseline = std::move(snapshot.bytes);
    g_sc.baseline_present = snapshot.present;
    g_sc.loaded = true;
    g_sc.dirty = false;
    g_sc.touched = false;
    undo_history_clear(g_sc.undo);   // B9: neues Dokument, neuer Verlauf
    const JsonValue* list = sc_list();
    g_sc.sel = list && !list->arr.empty() ? 0 : -1;
    return true;
}

void sc_refresh_list() {
    if (!g_sc.list) return;
    ScriptSyncGuard guard;
    SendMessageW(g_sc.list, LB_RESETCONTENT, 0, 0);
    const JsonValue* list = sc_list();
    if (list) for (size_t i = 0; i < list->arr.size(); ++i) {
        const JsonValue& item = list->arr[i];
        const JsonValue* name = item.is_obj() ? item.find("name") : nullptr;
        std::string label = name && name->is_str() && !name->str.empty()
            ? name->str : "[ungültiger oder namenloser Eintrag]";
        const JsonValue* flag = item.is_obj() ? item.find("autoload") : nullptr;
        if (flag && flag->type == JsonValue::Type::Bool && flag->b) label = "▶ " + label;
        // Etappe 36: XP zeigt die Scriptliste fortlaufend nummeriert.
        label = script_index_label(i) + " " + label;
        const std::wstring wide = utf8_to_wide(label);
        const LRESULT row = SendMessageW(g_sc.list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(wide.c_str()));
        if (row != LB_ERR && row != LB_ERRSPACE)
            SendMessageW(g_sc.list, LB_SETITEMDATA, static_cast<WPARAM>(row), static_cast<LPARAM>(i));
    }
    if (!list || g_sc.sel < 0 || static_cast<size_t>(g_sc.sel) >= list->arr.size()) g_sc.sel = -1;
    listbox_select_data(g_sc.list, static_cast<LPARAM>(g_sc.sel));
    EnableWindow(GetDlgItem(g_sc.win, IDSC_NEW), g_sc.loaded);
    EnableWindow(GetDlgItem(g_sc.win, IDSC_SAVE), g_sc.loaded);
    EnableWindow(GetDlgItem(g_sc.win, IDSC_DEL), g_sc.sel >= 0);
}

// Win32-Multiline erwartet CRLF. Ein alleinstehendes CR oder NUL ist nicht
// zuverlässig editierbar und bleibt daher unverändert geschützt.
bool sc_display_text(HWND control, const std::string& original, bool editable, bool multiline) {
    std::string displayed;
    if (editable && original.size() <= SC_TEXT_LIMIT && original.find('\0') == std::string::npos &&
        editor_valid_utf8(original)) {
        displayed.reserve(original.size());
        for (size_t i = 0; i < original.size(); ++i) {
            if (original[i] == '\r' && (i + 1 == original.size() || original[i + 1] != '\n')) {
                editable = false;
                break;
            }
            if (original[i] == '\n' && (i == 0 || original[i - 1] != '\r')) displayed.push_back('\r');
            displayed.push_back(original[i]);
        }
    } else editable = false;
    if (!multiline && !editor_single_line(original)) editable = false;
    std::string roundtrip;
    if (editable) {
        ev_set_text(control, displayed);
        editable = control_text_strict(control, roundtrip) &&
            (multiline ? script_normalize_lines(roundtrip) == script_normalize_lines(original) : roundtrip == original);
    }
    if (!editable) SetWindowTextW(control, L"[nicht vollständig darstellbar oder mehrdeutig — geschützt]");
    EnableWindow(control, editable);
    return editable;
}

// B6: RichEdit-Klasse laden. Fehlt Msftedit.dll, bleibt der Codebereich ein
// schlichtes Edit: dann gibt es keine Farben, aber der Editor arbeitet normal.
bool sc_richedit_available() {
    static int state = 0;   // 0 = unversucht, 1 = verfügbar, -1 = nicht
    if (state == 0) state = LoadLibraryW(L"Msftedit.dll") ? 1 : -1;
    return state == 1;
}

const wchar_t* sc_code_class() {
    return sc_richedit_available() ? MSFTEDIT_CLASS : L"Edit";
}

// B6: Syntaxfarben setzen. Rein darstellend — der Text wird nicht verändert.
// Bewusst nur beim Laden/Wechseln/Neuladen eines Scripts: das Einfärben erzeugt
// in RichEdit Undo-Schritte, und ein Undo darf nie eine Farbe statt der eigenen
// Eingabe zurücknehmen. Beim Laden ist der Undo-Puffer ohnehin frisch.
void sc_highlight() {
    if (!g_sc.code || !g_sc.rich) return;
    const int length = GetWindowTextLengthW(g_sc.code);
    if (length <= 0) return;
    if (!script_highlight_worthwhile(static_cast<std::size_t>(length) * 3u)) return;
    std::wstring text(static_cast<std::size_t>(length) + 1, L'\0');
    const int copied = GetWindowTextW(g_sc.code, text.data(), length + 1);
    if (copied <= 0) return;
    text.resize(static_cast<std::size_t>(copied));

    // RichEdit zählt UTF-16-Einheiten, der Tokenizer UTF-8-Bytes.
    std::u16string units(text.begin(), text.end());
    const std::string utf8 = wide_to_utf8(text);
    if (!script_highlight_worthwhile(utf8.size())) return;
    const std::vector<ScriptToken> tokens = script_tokens_utf16(units, script_tokenize(utf8));

    DWORD start = 0, end = 0;
    SendMessageW(g_sc.code, EM_GETSEL, reinterpret_cast<WPARAM>(&start), reinterpret_cast<LPARAM>(&end));
    const LRESULT first_line = SendMessageW(g_sc.code, EM_GETFIRSTVISIBLELINE, 0, 0);
    SendMessageW(g_sc.code, WM_SETREDRAW, FALSE, 0);

    // Grundfarbe für alles: schlichte Bereiche brauchen danach keinen eigenen
    // Aufruf mehr — das spart bei grossen Scripts die meisten Nachrichten.
    CHARFORMAT2W base{};
    base.cbSize = sizeof(base);
    base.dwMask = CFM_COLOR | CFM_BOLD | CFM_ITALIC;
    base.dwEffects = 0;
    base.crTextColor = static_cast<COLORREF>(script_colorref(ScriptTokenKind::Plain));
    SendMessageW(g_sc.code, EM_SETCHARFORMAT, SCF_ALL, reinterpret_cast<LPARAM>(&base));

    CHARFORMAT2W fmt{};
    fmt.cbSize = sizeof(fmt);
    fmt.dwMask = CFM_COLOR | CFM_BOLD | CFM_ITALIC;
    for (std::size_t i = 0; i < tokens.size(); ++i) {
        const ScriptToken& token = tokens[i];
        if (token.length == 0 || token.kind == ScriptTokenKind::Plain) continue;
        // Gleichartige, direkt anschliessende Bereiche in einem Rutsch färben.
        std::size_t stop = token.start + token.length;
        while (i + 1 < tokens.size() && tokens[i + 1].kind == token.kind &&
               tokens[i + 1].start == stop) {
            stop = tokens[i + 1].start + tokens[i + 1].length;
            ++i;
        }
        CHARRANGE range{ static_cast<LONG>(token.start), static_cast<LONG>(stop) };
        SendMessageW(g_sc.code, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&range));
        fmt.dwEffects = 0;
        // Fett für Begriffe, die den Code tragen; kursiv für Kommentare.
        // So bleiben Schlüsselwörter auch neben langen grünen Kommentarzeilen
        // sofort erkennbar.
        if (token.kind == ScriptTokenKind::Keyword || token.kind == ScriptTokenKind::Constant)
            fmt.dwEffects |= CFE_BOLD;
        if (token.kind == ScriptTokenKind::Comment)
            fmt.dwEffects |= CFE_ITALIC;
        fmt.crTextColor = static_cast<COLORREF>(script_colorref(token.kind));
        SendMessageW(g_sc.code, EM_SETCHARFORMAT, SCF_SELECTION, reinterpret_cast<LPARAM>(&fmt));
    }
    SendMessageW(g_sc.code, EM_SETSEL, static_cast<WPARAM>(start), static_cast<LPARAM>(end));
    // Die Auswahl wandert beim Färben mit; Ausgangszeile wiederherstellen.
    const LRESULT now_line = SendMessageW(g_sc.code, EM_GETFIRSTVISIBLELINE, 0, 0);
    if (now_line != first_line)
        SendMessageW(g_sc.code, EM_LINESCROLL, 0, static_cast<LPARAM>(first_line - now_line));
    SendMessageW(g_sc.code, EM_EMPTYUNDOBUFFER, 0, 0);
    SendMessageW(g_sc.code, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(g_sc.code, nullptr, TRUE);
}

void sc_refresh_fields() {
    if (!g_sc.name || !g_sc.code) return;
    ScriptSyncGuard guard;
    const JsonValue* item = sc_item();
    const bool valid = item && item->is_obj();
    g_sc.before = valid ? script_form_read(*item) : ScriptForm{};
    if (valid) {
        g_sc.before.name_editable = sc_display_text(g_sc.name, g_sc.before.name, g_sc.before.name_editable, false);
        g_sc.before.code_editable = sc_display_text(g_sc.code, g_sc.before.code, g_sc.before.code_editable, true);
    } else {
        SetWindowTextW(g_sc.name, item ? L"[ungültiger Eintrag — geschützt]" : L"");
        SetWindowTextW(g_sc.code, L"");
        EnableWindow(g_sc.name, FALSE);
        EnableWindow(g_sc.code, FALSE);
    }
    SendMessageW(g_sc.autoload, BM_SETCHECK, g_sc.before.autoload ? BST_CHECKED : BST_UNCHECKED, 0);
    EnableWindow(g_sc.autoload, valid && g_sc.before.autoload_editable);
    EnableWindow(GetDlgItem(g_sc.win, IDSC_APPLY), valid);
    EnableWindow(GetDlgItem(g_sc.win, IDSC_CHECK), valid && g_sc.before.code_editable);
    g_sc.touched = false;
    g_sc.error_line = 0;   // B6: Fehlermarkierung gilt nur für das geladene Script
    sc_title();
    sc_layout();
    sc_cursor_update();
    sc_highlight();   // B6: Farben frisch setzen (Text wurde gerade geladen)
}

bool sc_read_form(ScriptForm& result) {
    result = g_sc.before;
    if (result.name_editable && !control_text_strict(g_sc.name, result.name)) return false;
    if (result.code_editable && !control_text_strict(g_sc.code, result.code)) return false;
    if (result.autoload_editable)
        result.autoload = SendMessageW(g_sc.autoload, BM_GETCHECK, 0, 0) == BST_CHECKED;
    return true;
}

bool sc_has_pending() {
    if (!sc_item() || !sc_item()->is_obj()) return false;
    ScriptForm now;
    if (!sc_read_form(now)) return true;
    return now.name != g_sc.before.name ||
        script_normalize_lines(now.code) != script_normalize_lines(g_sc.before.code) ||
        now.autoload != g_sc.before.autoload;
}

bool sc_apply() {
    JsonValue* item = sc_item();
    if (!item || !item->is_obj()) { g_sc.touched = false; sc_title(); return true; }
    ScriptForm input;
    if (!sc_read_form(input)) {
        data_prompt(g_sc.win, L"Das Eingabefeld enthält ungültiges UTF-16 und wird nicht übernommen.",
                    L"Script nicht übernommen", MB_OK | MB_ICONWARNING);
        return false;
    }
    ScriptEdit edit = script_form_prepare(*item, g_sc.before, input);
    if (!edit.ok) {
        data_prompt(g_sc.win, utf8_to_wide(edit.error).c_str(), L"Script nicht übernommen", MB_OK | MB_ICONWARNING);
        return false;
    }
    if ((input.name != g_sc.before.name || (input.autoload && !g_sc.before.autoload)) &&
        script_name_used(g_sc.root, input.name, static_cast<size_t>(g_sc.sel))) {
        data_prompt(g_sc.win, L"Dieser Scriptname ist bereits belegt. Bitte einen eindeutigen Namen wählen.",
                    L"Script nicht übernommen", MB_OK | MB_ICONWARNING);
        SetFocus(g_sc.name);
        return false;
    }
    if (edit.changed) {
        const bool name_editable = g_sc.before.name_editable, code_editable = g_sc.before.code_editable;
        const bool auto_editable = g_sc.before.autoload_editable;
        *item = std::move(edit.value);
        g_sc.before = script_form_read(*item);
        g_sc.before.name_editable = name_editable;
        g_sc.before.code_editable = code_editable;
        g_sc.before.autoload_editable = auto_editable;
        g_sc.dirty = true;
        sc_refresh_list();
        sc_status("Änderungen übernommen — noch nicht gespeichert");
    }
    g_sc.touched = false;
    sc_title();
    return true;
}

bool sc_reconcile_selection() {
    g_sc.select_queued = false;
    g_sc.select_delayed = false;
    if (!g_sc.list || !g_sc.loaded) return true;
    const LRESULT row = SendMessageW(g_sc.list, LB_GETCURSEL, 0, 0);
    const LRESULT data = row == LB_ERR ? LB_ERR : SendMessageW(g_sc.list, LB_GETITEMDATA, static_cast<WPARAM>(row), 0);
    const int next = data == LB_ERR ? -1 : static_cast<int>(data);
    if (next == g_sc.sel) return true;
    if (!sc_apply()) { listbox_select_data(g_sc.list, static_cast<LPARAM>(g_sc.sel)); return false; }
    const JsonValue* list = sc_list();
    if (next >= 0 && (!list || static_cast<size_t>(next) >= list->arr.size())) return false;
    g_sc.sel = next;
    sc_refresh_list();
    sc_refresh_fields();
    return true;
}

bool sc_flush_selection() {
    return !(g_sc.select_queued || g_sc.select_delayed) || sc_reconcile_selection();
}

// B6: Sprung aus der Trefferliste. Offene Änderungen werden zuerst übernommen
// (wie beim Klick in die Scriptliste), damit nichts verloren geht. Die
// Byte-Position des Treffers wird in die CRLF-Anzeige des Felds umgesetzt.
// Script auswählen und anzeigen; offene Änderungen werden vorher übernommen.
// Gemeinsamer Weg für Trefferliste und Fehlerzeile.
bool sc_show_script(int index) {
    if (!g_sc.win || !g_sc.loaded || !sc_flush_selection()) return false;
    const JsonValue* list = sc_list();
    if (!list || index < 0 || static_cast<std::size_t>(index) >= list->arr.size()) return false;
    if (!list->arr[static_cast<std::size_t>(index)].is_obj()) {
        sc_status("Dieser Eintrag ist kein Script — Sprung nicht möglich");
        return false;
    }
    if (!sc_apply()) return false;
    if (index != g_sc.sel) {
        listbox_select_data(g_sc.list, static_cast<LPARAM>(index));
        g_sc.sel = index;
        sc_refresh_list();
        sc_refresh_fields();
    }
    if (!g_sc.before.code_editable) {
        sc_status("Script ist geschützt — die Fundstelle kann nicht angezeigt werden");
        return false;
    }
    return true;
}

bool sc_jump_to_hit(ScriptSearchHit hit, const std::string& needle) {
    if (hit.script > 0x7FFFFFFFu) return false;
    if (!sc_show_script(static_cast<int>(hit.script))) return false;
    const JsonValue* current = sc_item();
    if (!current) return false;
    const ScriptForm stored = script_form_read(*current);
    if (needle.empty() || !script_search_relocate(stored.code, hit, needle)) {
        sc_status("Der Treffer ist nach zwischenzeitlichen Änderungen verschwunden — neu suchen");
        return false;
    }
    const std::size_t start = script_display_offset(stored.code, hit.offset);
    const std::size_t stop = script_display_offset(stored.code, hit.offset + hit.length);
    SendMessageW(g_sc.code, EM_SETSEL, static_cast<WPARAM>(start), static_cast<LPARAM>(stop));
    SendMessageW(g_sc.code, EM_SCROLLCARET, 0, 0);
    SetFocus(g_sc.code);
    sc_cursor_update();
    sc_status("Zeile " + std::to_string(hit.line) + "  ·  Spalte " + std::to_string(hit.column));
    return true;
}

// B6: Fehlerzeile markieren und anspringen. Gerechnet wird auf dem Text, wie er
// im Feld steht (der Prüfling kann ungespeichert sein), und die Byte-Position
// wird in die UTF-16-Anzeige umgesetzt.
bool sc_mark_error_line(int line, const std::string& why) {
    if (!g_sc.code || line < 1) return false;
    std::string code;
    if (!control_text_strict(g_sc.code, code)) return false;
    std::size_t begin = 0, end = 0;
    if (!script_error_line_span(code, line, begin, end)) {
        g_sc.error_line = 0;
        sc_cursor_update();
        sc_status("Zeile " + std::to_string(line) + " gibt es in diesem Script nicht");
        return false;
    }
    g_sc.error_line = line;
    const std::size_t a = script_display_offset(code, begin);
    const std::size_t b = script_display_offset(code, end);
    SendMessageW(g_sc.code, EM_SETSEL, static_cast<WPARAM>(a), static_cast<LPARAM>(b));
    SendMessageW(g_sc.code, EM_SCROLLCARET, 0, 0);
    SetFocus(g_sc.code);
    sc_cursor_update();
    sc_status(why + "  ·  Zeile " + std::to_string(line));
    return true;
}

// B6: Strg+G — Zeilennummer oder eingefügte Meldung aus dem Script-Fehlerfenster.
void sc_goto_error() {
    if (!g_sc.win || !g_sc.loaded) return;
    if (!sc_flush_selection()) return;
    std::wstring input;
    if (!editor_prompt_text(g_sc.win, L"Zur Fehlerzeile springen",
            L"Zeilennummer oder Meldung aus „Rune3D - Script-Fehler“ einfügen:", input, input))
        return;
    const std::string text = wide_to_utf8(input);
    // B8: ganze Meldung lesen — mehrere Frames öffnen ein Auswahlfenster,
    // eine einzelne Angabe springt direkt (wie bisher).
    const std::vector<ScriptBacktraceFrame> frames = script_error_parse_backtrace(text);
    if (frames.empty()) {
        data_prompt(g_sc.win, L"Die Eingabe enthält keine Zeilennummer.\n\n"
                              L"Erlaubt sind z. B. „12“, „F11:12: …“, "
                              L"„Script 'Name':12:in 'update'“ oder die ganze Meldung.",
                    L"Fehlerzeile", MB_OK | MB_ICONINFORMATION);
        return;
    }
    if (frames.size() > 1) {
        sc_open_backtrace(frames);
        return;
    }
    const ScriptErrorLocation& loc = frames[0].loc;
    const int index = script_error_resolve(g_sc.root, loc, g_sc.sel);
    if (index < 0) {
        const std::string msg = loc.source == ScriptErrorSource::Name
            ? "Ein Script namens „" + loc.name + "“ gibt es in diesem Projekt nicht."
            : "Die Angabe lässt sich keinem Script zuordnen.";
        data_prompt(g_sc.win, utf8_to_wide(msg).c_str(), L"Fehlerzeile", MB_OK | MB_ICONWARNING);
        return;
    }
    if (!sc_show_script(index)) return;
    sc_mark_error_line(loc.line, loc.source == ScriptErrorSource::Name ? loc.name : "Fehlerzeile");
}

// ---- B6: Scriptliste bearbeiten -------------------------------------------
// Jede Änderung übernimmt zuerst offene Änderungen des angezeigten Scripts,
// damit beim Umhängen nichts verloren geht und der Vergleichsstand stimmt.

void sc_copy() {
    if (!g_sc.loaded || !sc_flush_selection() || !sc_apply()) return;
    const JsonValue* item = sc_item();
    if (!item) { sc_status("Kein Script ausgewählt"); return; }
    if (!script_clipboard_copy(g_sc.clipboard, *item)) {
        sc_status("Dieses Script hat keinen Text-Code und kann nicht kopiert werden");
        return;
    }
    sc_status("Script kopiert — „Einfügen“ legt eine Kopie vor der Auswahl an");
}

void sc_paste() {
    if (!g_sc.loaded || !sc_flush_selection() || !sc_apply()) return;
    if (!g_sc.clipboard.has_value()) { sc_status("Die Script-Ablage ist leer — erst kopieren"); return; }
    const std::string undo_before = sc_snapshot();   // B9
    const ScriptListEdit r = script_paste(g_sc.root, g_sc.clipboard.entry, g_sc.sel);
    if (!r.ok) {
        data_prompt(g_sc.win, utf8_to_wide(r.error).c_str(), L"Script nicht eingefügt", MB_OK | MB_ICONWARNING);
        return;
    }
    g_sc.sel = r.index;
    g_sc.dirty = true;
    sc_push_undo("Script eingefügt", undo_before);
    sc_refresh_list();
    sc_refresh_fields();
    sc_status("Kopie eingefügt — sie läuft nicht automatisch (Startscript-Haken setzen); Speichern nicht vergessen");
}

void sc_duplicate() {
    if (!g_sc.loaded || !sc_flush_selection() || !sc_apply()) return;
    const std::string undo_before = sc_snapshot();   // B9
    const ScriptListEdit r = script_duplicate(g_sc.root, g_sc.sel);
    if (!r.ok) {
        data_prompt(g_sc.win, utf8_to_wide(r.error).c_str(), L"Script nicht dupliziert", MB_OK | MB_ICONWARNING);
        return;
    }
    g_sc.sel = r.index;
    g_sc.dirty = true;
    sc_push_undo("Script dupliziert", undo_before);
    sc_refresh_list();
    sc_refresh_fields();
    sc_status("Duplikat angelegt — es läuft nicht automatisch; Speichern nicht vergessen");
}

// Umhängen. Der angezeigte Eintrag bleibt derselbe, nur sein Platz ändert sich:
// darum genügt ein Neuaufbau der Liste (kein Nachladen, keine neue Färbung).
void sc_move_to(int from, int to) {
    const std::string undo_before = sc_snapshot();   // B9
    const ScriptListEdit r = script_move(g_sc.root, from, to);
    if (!r.ok) {
        data_prompt(g_sc.win, utf8_to_wide(r.error).c_str(), L"Script nicht verschoben", MB_OK | MB_ICONWARNING);
        return;
    }
    g_sc.sel = r.index;
    g_sc.dirty = true;
    sc_push_undo("Script verschoben", undo_before);
    sc_refresh_list();
    sc_title();
    sc_status("Script auf Platz " + std::to_string(r.index + 1) + " verschoben — Speichern nicht vergessen");
}

void sc_move_selection(int delta) {
    if (!g_sc.loaded || delta == 0 || !sc_flush_selection() || !sc_apply()) return;
    const JsonValue* list = sc_list();
    if (!list || g_sc.sel < 0) { sc_status("Kein Script ausgewählt"); return; }
    const int to = g_sc.sel + delta;
    if (to < 0 || to >= static_cast<int>(list->arr.size())) { sc_status("Ende der Scriptliste erreicht"); return; }
    sc_move_to(g_sc.sel, to);
}

void sc_queue_selection() {
    if (g_sc.select_queued || !g_sc.win) return;
    g_sc.select_queued = PostMessageW(g_sc.win, WM_SCRIPT_SELECT, 0, 0) != 0;
    if (!g_sc.select_queued) listbox_select_data(g_sc.list, static_cast<LPARAM>(g_sc.sel));
}

void script_requeue_selection() {
    if (!g_sc.win || !g_sc.select_delayed) return;
    g_sc.select_delayed = false;
    sc_queue_selection();
}

// ---- B9: Undo/Redo der Scriptliste --------------------------------------
// Schnappschuss ist scripts.json (document_snapshot.h, ohne Nebenteile).
std::string sc_snapshot() { return document_snapshot_write(g_sc.root); }

void sc_push_undo(const std::string& label, const std::string& before) {
    undo_history_push(g_sc.undo, label, before);
}

void sc_restore_snapshot(const std::string& text) {
    JsonValue root;
    if (!document_snapshot_read(text, root)) {
        sc_status("Rückgängig fehlgeschlagen - Schnappschuss unbrauchbar");
        return;
    }
    g_sc.root = std::move(root);
    const JsonValue* list = sc_list();
    const int anzahl = list && list->is_arr() ? static_cast<int>(list->arr.size()) : 0;
    if (g_sc.sel >= anzahl) g_sc.sel = anzahl - 1;
    if (g_sc.sel < 0 && anzahl > 0) g_sc.sel = 0;
    g_sc.dirty = true;
    sc_refresh_list();
    sc_refresh_fields();   // setzt g_sc.before aus dem wiederhergestellten Baum
}

void sc_undo_action() {
    if (!g_sc.loaded) return;
    // Offene Eingaben des angezeigten Scripts erst übernehmen, sonst würde
    // der Schnappschuss sie stillschweigend verwerfen.
    if (!sc_flush_selection() || !sc_apply()) return;
    if (g_sc.undo.undo.empty()) { sc_status("Nichts rückgängig"); return; }
    std::string text, label;
    if (!undo_history_undo(g_sc.undo, sc_snapshot(), text, label)) return;
    sc_restore_snapshot(text);
    sc_status("Rückgängig: " + label);
}

void sc_redo_action() {
    if (!g_sc.loaded) return;
    if (!sc_flush_selection() || !sc_apply()) return;
    if (g_sc.undo.redo.empty()) { sc_status("Nichts wiederholen"); return; }
    std::string text, label;
    if (!undo_history_redo(g_sc.undo, sc_snapshot(), text, label)) return;
    sc_restore_snapshot(text);
    sc_status("Wiederholt: " + label);
}

void sc_add() {
    if (!g_sc.loaded || !sc_flush_selection() || !sc_apply()) return;
    const std::string undo_before = sc_snapshot();   // B9
    JsonValue* list = sc_list(true);
    if (!list) return;
    std::string name;
    for (int i = 1; ; ++i) {
        name = "script_" + std::to_string(i);
        if (!script_name_used(g_sc.root, name, static_cast<size_t>(-1))) break;
    }
    JsonValue item = JsonValue::make_obj();
    item.set("name", JsonValue::make_str(name));
    item.set("code", JsonValue::make_str("# Ruby / RGSS\n# Als Startscript markieren oder aus einem Event aufrufen.\n"));
    // Etappe 36 (wie RPG Maker XP „Einfügen“): über dem markierten Eintrag;
    // ohne Auswahl über „089 - Main“, damit eigene Scripts vor Main laden.
    const size_t pos = script_insert_position(*list, g_sc.sel);
    list->arr.insert(list->arr.begin() + static_cast<std::ptrdiff_t>(pos), std::move(item));
    g_sc.sel = static_cast<int>(pos);
    g_sc.dirty = true;
    sc_push_undo("Script angelegt", undo_before);
    sc_refresh_list();
    sc_refresh_fields();
    sc_status("Neues Script angelegt — Speichern nicht vergessen");
    SetFocus(g_sc.name);
}

void sc_delete() {
    if (!sc_flush_selection() || !sc_item()) return;
    if (data_prompt(g_sc.win, L"Dieses Script einschließlich seiner Zusatzdaten löschen?\r\n"
                              L"Nach dem Speichern ist die Löschung nicht rückgängig.",
                    L"Script löschen", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return;
    JsonValue* list = sc_list();
    if (!list || g_sc.sel < 0 || static_cast<size_t>(g_sc.sel) >= list->arr.size()) return;
    const std::string undo_before = sc_snapshot();   // B9
    list->arr.erase(list->arr.begin() + g_sc.sel);
    if (g_sc.sel >= static_cast<int>(list->arr.size())) g_sc.sel = static_cast<int>(list->arr.size()) - 1;
    g_sc.dirty = true;
    sc_push_undo("Script gelöscht", undo_before);
    sc_refresh_list();
    sc_refresh_fields();
    sc_status("Script gelöscht — Speichern nicht vergessen");
}

bool sc_save() {
    if (!g_sc.loaded || !sc_project_matches() || !sc_flush_selection() || !sc_apply()) return false;
    if (!g_sc.dirty) { sc_status("Keine ungespeicherten Scriptänderungen"); return true; }
    if (!editor_json_utf8(g_sc.root) || !editor_json_serializable(g_sc.root)) {
        data_prompt(g_sc.win, L"Das Scriptdokument enthält ungültige Daten und wird nicht überschrieben.",
                    L"Scripts nicht gespeichert", MB_OK | MB_ICONERROR);
        return false;
    }
    const std::string output = json_write(g_sc.root);
    DocumentStore store;
    DocumentRecovery recovery;
    assets::Result result = store.open(g.root, g_sc.project, false, "scripts.json");
    if (result == assets::Result::Ok) {
        const DocumentOutcome outcome = document_save_confirmed(store, g_sc.baseline_present, g_sc.baseline,
            output, [] {
                return data_prompt(g_sc.win, L"scripts.json wurde seit dem Laden extern geändert oder entfernt. "
                    L"Den externen Stand ausdrücklich mit dem Editorentwurf überschreiben?",
                    L"Script-Dateikonflikt", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) == IDYES;
            }, recovery);
        if (outcome.cancelled) return false;
        result = outcome.result;
    }
    if (result != assets::Result::Ok) {
        document_result_notice(g_sc.win, L"Scripts nicht gespeichert", result, recovery, g.project_dir);
        return false;
    }
    g_sc.baseline = output;
    g_sc.baseline_present = true;
    g_sc.dirty = false;
    g_sc.touched = false;
    sc_title();
    sc_status("scripts.json gespeichert — F5 im Spiel lädt die Änderungen");
    document_result_notice(g_sc.win, L"Scripts gespeichert", result, recovery, g.project_dir);
    return true;
}

void sc_reload() {
    if (!sc_flush_selection()) return;
    if ((g_sc.dirty || sc_has_pending()) && data_prompt(g_sc.win,
        L"Ungespeicherte Scriptänderungen verwerfen und die Datei neu laden?",
        L"Scripts neu laden", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return;
    if (!sc_load_file()) return;
    sc_refresh_list();
    sc_refresh_fields();
    sc_status("scripts.json vom Datenträger geladen");
}

bool script_request_close() {
    if (!g_sc.win || !IsWindow(g_sc.win)) return true;
    if (g.data_prompt_active || !sc_flush_selection()) return false;
    if (g_sc.dirty || sc_has_pending()) {
        const int answer = data_prompt(g_sc.win,
            L"Ungespeicherte Scriptänderungen speichern?\r\n\r\n"
            L"Ja: speichern   Nein: verwerfen   Abbrechen: zurück",
            L"RGSS Script-Editor", MB_YESNOCANCEL | MB_ICONQUESTION | MB_DEFBUTTON3);
        if (answer == IDYES) { if (!sc_save()) return false; }
        else if (answer != IDNO) return false;
    }
    DestroyWindow(g_sc.win);
    return true;
}

void sc_check_syntax() {
    if (!g_sc.before.code_editable) return;
    std::string code, message;
    if (!control_text_strict(g_sc.code, code)) {
        data_prompt(g_sc.win, L"Der Text enthält ungültiges UTF-16.", L"Ruby-Syntax", MB_OK | MB_ICONWARNING);
        return;
    }
    if (rune::ruby::check_syntax(script_normalize_lines(code), message)) {
        sc_status("Ruby-Syntax gültig — Code wurde nicht ausgeführt");
        data_prompt(g_sc.win, L"Ruby-Syntax gültig. Der Code wurde nur geprüft, nicht ausgeführt.\r\n"
                              L"Dies garantiert keine vollständige RPG-Maker-XP-Kompatibilität.",
                    L"Ruby-Syntax", MB_OK | MB_ICONINFORMATION);
    } else {
        if (message.size() > 12000) message.resize(12000);
        sc_status("Ruby-Syntaxprüfung meldet einen Fehler");
        const std::wstring text = L"Prüfung ohne Ausführung:\r\n\r\n" + utf8_to_wide(message);
        data_prompt(g_sc.win, text.c_str(), L"Ruby-Syntax", MB_OK | MB_ICONWARNING);
        // B6: nach dem Bestätigen zur gemeldeten Zeile springen und sie markieren.
        const ScriptErrorLocation loc = script_error_parse_syntax(message);
        if (loc.ok) sc_mark_error_line(loc.line, "Syntaxfehler");
    }
}

int sc_gutter_width() {
    const int lines = g_sc.code ? std::max(1, static_cast<int>(SendMessageW(g_sc.code, EM_GETLINECOUNT, 0, 0))) : 1;
    int digits = 1;
    for (int n = lines; n >= 10; n /= 10) ++digits;
    HDC dc = g_sc.code ? GetDC(g_sc.code) : nullptr;
    TEXTMETRICW metrics{};
    if (dc) {
        HFONT old = reinterpret_cast<HFONT>(SelectObject(dc, g_sc.code_font ? g_sc.code_font : g.font));
        GetTextMetricsW(dc, &metrics);
        SelectObject(dc, old);
        ReleaseDC(g_sc.code, dc);
    }
    const int digit_width = std::max(main_layout_scale(8, g_sc.dpi), static_cast<int>(metrics.tmAveCharWidth));
    return std::max(main_layout_scale(44, g_sc.dpi), (digits + 2) * digit_width);
}

void sc_cursor_update() {
    if (!g_sc.code || !g_sc.cursor) return;
    DWORD start = 0, end = 0;
    SendMessageW(g_sc.code, EM_GETSEL, reinterpret_cast<WPARAM>(&start), reinterpret_cast<LPARAM>(&end));
    const int line = static_cast<int>(SendMessageW(g_sc.code, EM_LINEFROMCHAR, end, 0));
    const LRESULT index = SendMessageW(g_sc.code, EM_LINEINDEX, static_cast<WPARAM>(line), 0);
    wchar_t text[96];
    std::swprintf(text, 96, L"Zeile %d  ·  Spalte %lu", std::max(0, line) + 1,
                  static_cast<unsigned long>(index < 0 || end < static_cast<DWORD>(index) ? 1 : end - index + 1));
    SetWindowTextW(g_sc.cursor, text);
    if (g_sc.gutter) InvalidateRect(g_sc.gutter, nullptr, FALSE);
}

LRESULT CALLBACK sc_gutter_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_PAINT) {
        PAINTSTRUCT paint{};
        HDC dc = BeginPaint(h, &paint);
        RECT rc{}; GetClientRect(h, &rc);
        HBRUSH background = CreateSolidBrush(RGB(239, 242, 246));
        FillRect(dc, &rc, background ? background : GetSysColorBrush(COLOR_BTNFACE));
        if (background) DeleteObject(background);
        if (g_sc.code) {
            HFONT old = reinterpret_cast<HFONT>(SelectObject(dc, g_sc.code_font ? g_sc.code_font : g.font));
            TEXTMETRICW metrics{}; GetTextMetricsW(dc, &metrics);
            const int height = std::max(1, static_cast<int>(metrics.tmHeight + metrics.tmExternalLeading));
            const int first = std::max(0, static_cast<int>(SendMessageW(g_sc.code, EM_GETFIRSTVISIBLELINE, 0, 0)));
            const int lines = std::max(1, static_cast<int>(SendMessageW(g_sc.code, EM_GETLINECOUNT, 0, 0)));
            DWORD start = 0, end = 0;
            SendMessageW(g_sc.code, EM_GETSEL, reinterpret_cast<WPARAM>(&start), reinterpret_cast<LPARAM>(&end));
            const int active = static_cast<int>(SendMessageW(g_sc.code, EM_LINEFROMCHAR, end, 0));
            SetBkMode(dc, TRANSPARENT);
            for (int line = first; line < lines && line < first + rc.bottom / height + 3; ++line) {
                const LRESULT index = SendMessageW(g_sc.code, EM_LINEINDEX, static_cast<WPARAM>(line), 0);
                int y = main_layout_scale(2, g_sc.dpi) + (line - first) * height;
                // EM_POSFROMCHAR hat zwei verschiedene Signaturen: das schlichte
                // Edit nimmt den Index in wParam und packt x/y ins Ergebnis,
                // RichEdit erwartet einen POINTL-Zeiger in wParam und den Index
                // in lParam. Die Zeilennummern müssen bei beiden mitwandern.
                POINT origin{0, 0};
                bool positioned = false;
                if (index >= 0) {
                    if (g_sc.rich) {
                        POINTL rich{};
                        SendMessageW(g_sc.code, EM_POSFROMCHAR, reinterpret_cast<WPARAM>(&rich),
                                     static_cast<LPARAM>(index));
                        origin.x = rich.x; origin.y = rich.y;
                        positioned = true;
                    } else {
                        const LRESULT pos = SendMessageW(g_sc.code, EM_POSFROMCHAR, static_cast<WPARAM>(index), 0);
                        if (pos != -1) {
                            origin.x = static_cast<short>(LOWORD(pos));
                            origin.y = static_cast<short>(HIWORD(pos));
                            positioned = true;
                        }
                    }
                }
                if (positioned) {
                    // Clientkoordinaten des Codebereichs; die eigene Randspalte
                    // beginnt außerhalb seines Rahmens.
                    MapWindowPoints(g_sc.code, h, &origin, 1);
                    y = origin.y;
                }
                if (y >= rc.bottom) break;
                RECT row{0, y, rc.right - main_layout_scale(7, g_sc.dpi), y + height};
                // B6: die gemeldete Fehlerzeile fällt in der Randspalte auf.
                if (g_sc.error_line > 0 && line + 1 == g_sc.error_line) {
                    HBRUSH mark = CreateSolidBrush(RGB(253, 235, 235));
                    RECT band{0, y, rc.right, y + height};
                    FillRect(dc, &band, mark ? mark : GetSysColorBrush(COLOR_BTNFACE));
                    if (mark) DeleteObject(mark);
                    SetTextColor(dc, RGB(170, 20, 20));
                } else {
                    SetTextColor(dc, line == active ? RGB(42, 77, 120) : RGB(115, 125, 138));
                }
                wchar_t label[32]; std::swprintf(label, 32, L"%d", line + 1);
                DrawTextW(dc, label, -1, &row, DT_RIGHT | DT_SINGLELINE | DT_NOPREFIX | DT_NOCLIP);
            }
            SelectObject(dc, old);
        }
        EndPaint(h, &paint);
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

void sc_indent_selection(bool outdent) {
    if (!g_sc.code || !g_sc.before.code_editable) return;
    const int length = GetWindowTextLengthW(g_sc.code);
    if (length < 0 || static_cast<size_t>(length) > SC_TEXT_LIMIT) return;
    std::wstring text(static_cast<size_t>(length) + 1, L'\0');
    const int copied = GetWindowTextW(g_sc.code, text.data(), length + 1);
    if (copied != length) return;
    text.resize(static_cast<size_t>(length));
    DWORD start = 0, end = 0;
    SendMessageW(g_sc.code, EM_GETSEL, reinterpret_cast<WPARAM>(&start), reinterpret_cast<LPARAM>(&end));
    const ScriptIndent edit = script_indent(text, start, end, outdent);
    if (!edit.changed || text.size() - (edit.end - edit.begin) + edit.replacement.size() > SC_TEXT_LIMIT) return;
    SendMessageW(g_sc.code, EM_SETSEL, static_cast<WPARAM>(edit.begin), static_cast<LPARAM>(edit.end));
    SendMessageW(g_sc.code, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(edit.replacement.c_str()));
    SendMessageW(g_sc.code, EM_SETSEL, static_cast<WPARAM>(edit.selection_begin), static_cast<LPARAM>(edit.selection_end));
    sc_cursor_update();
}

// Etappe 36: nächste Fundstelle im aktuellen Script (ab Cursor, mit Umlauf).
void sc_find_next() {
    if (!g_sc.code) return;
    const HWND find = GetDlgItem(g_sc.win, IDSC_FIND);
    const int nlen = find ? GetWindowTextLengthW(find) : 0;
    if (nlen <= 0) { if (find) SetFocus(find); sc_status("Suchbegriff eingeben (Strg+F)"); return; }
    std::wstring needle(static_cast<size_t>(nlen) + 1, L'\0');
    GetWindowTextW(find, needle.data(), nlen + 1);
    needle.resize(static_cast<size_t>(nlen));
    const int length = GetWindowTextLengthW(g_sc.code);
    if (length < 0 || static_cast<size_t>(length) > SC_TEXT_LIMIT) return;
    std::wstring text(static_cast<size_t>(length) + 1, L'\0');
    GetWindowTextW(g_sc.code, text.data(), length + 1);
    text.resize(static_cast<size_t>(length));
    DWORD start = 0, end = 0;
    SendMessageW(g_sc.code, EM_GETSEL, reinterpret_cast<WPARAM>(&start), reinterpret_cast<LPARAM>(&end));
    const std::size_t pos = script_find_text(text, needle, end);
    if (pos == std::wstring::npos) {
        sc_status("„" + wide_to_utf8(needle) + "“ in diesem Script nicht gefunden");
        return;
    }
    SendMessageW(g_sc.code, EM_SETSEL, static_cast<WPARAM>(pos), static_cast<LPARAM>(pos + needle.size()));
    SendMessageW(g_sc.code, EM_SCROLLCARET, 0, 0);
    sc_cursor_update();
    sc_status(pos < end ? "Gefunden (von vorn weitergesucht) — F3 = weiter" : "Gefunden — F3 = weiter");
}

// Etappe 36: Ersetzen im aktuellen Script. „Alle“ ohne Umlauf; ein Treffer
// ab der Cursorposition. Der Edit-Undo-Pfad bleibt über EM_REPLACESEL erhalten.
void sc_replace(bool all) {
    if (!g_sc.code) return;
    auto edit_text = [](HWND h) {
        std::wstring value;
        if (!h) return value;
        const int n = GetWindowTextLengthW(h);
        if (n <= 0) return value;
        value.resize(static_cast<size_t>(n));
        GetWindowTextW(h, value.data(), n + 1);
        return value;
    };
    const std::wstring needle = edit_text(GetDlgItem(g_sc.win, IDSC_FIND));
    const std::wstring replacement = edit_text(GetDlgItem(g_sc.win, IDSC_REPLACE));
    if (needle.empty()) {
        if (HWND find = GetDlgItem(g_sc.win, IDSC_FIND)) SetFocus(find);
        sc_status("Suchbegriff eingeben (Strg+F)");
        return;
    }
    const int length = GetWindowTextLengthW(g_sc.code);
    if (length < 0 || static_cast<size_t>(length) > SC_TEXT_LIMIT) return;
    std::wstring text(static_cast<size_t>(length) + 1, L'\0');
    GetWindowTextW(g_sc.code, text.data(), length + 1);
    text.resize(static_cast<size_t>(length));
    if (all) {
        std::wstring changed = text;
        const std::size_t count = script_replace_all(changed, needle, replacement);
        if (!count) { sc_status("„" + wide_to_utf8(needle) + "“ nicht gefunden"); return; }
        if (changed.size() > SC_TEXT_LIMIT) {
            sc_status("Ersetzen würde das Script zu groß machen — nichts geändert");
            return;
        }
        SetWindowTextW(g_sc.code, changed.c_str());
        sc_cursor_update();
        sc_status(std::to_string(count) + " Stelle(n) ersetzt — Übernehmen/Speichern nicht vergessen");
        return;
    }
    DWORD start = 0, end = 0;
    SendMessageW(g_sc.code, EM_GETSEL, reinterpret_cast<WPARAM>(&start), reinterpret_cast<LPARAM>(&end));
    const std::size_t pos = script_find_text(text, needle, end);
    if (pos == std::wstring::npos) {
        sc_status("„" + wide_to_utf8(needle) + "“ in diesem Script nicht gefunden");
        return;
    }
    if (text.size() - needle.size() + replacement.size() > SC_TEXT_LIMIT) {
        sc_status("Ersetzen würde das Script zu groß machen — nichts geändert");
        return;
    }
    SendMessageW(g_sc.code, EM_SETSEL, static_cast<WPARAM>(pos),
                 static_cast<LPARAM>(pos + needle.size()));
    SendMessageW(g_sc.code, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(replacement.c_str()));
    const std::size_t after = pos + replacement.size();
    SendMessageW(g_sc.code, EM_SETSEL, static_cast<WPARAM>(after), static_cast<LPARAM>(after));
    SendMessageW(g_sc.code, EM_SCROLLCARET, 0, 0);
    sc_cursor_update();
    sc_status(pos < end ? "Ersetzt (mit Umlauf) — Strg+H = weiter" : "Ersetzt — Strg+H = weiter");
}

// Suchfeld: Enter/F3 = weiter suchen, Strg+Enter = alle ersetzen, Esc = Code.
LRESULT CALLBACK sc_find_subclass(HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR) {
    if (msg == WM_GETDLGCODE && lp) {
        const MSG* m = reinterpret_cast<const MSG*>(lp);
        if (m->message == WM_KEYDOWN && (m->wParam == VK_RETURN || m->wParam == VK_ESCAPE))
            return DLGC_WANTMESSAGE;
    }
    if (msg == WM_KEYDOWN && wp == VK_RETURN && (GetKeyState(VK_CONTROL) & 0x8000)) {
        sc_replace(true); return 0;
    }
    if (msg == WM_KEYDOWN && (wp == VK_RETURN || wp == VK_F3)) { sc_find_next(); return 0; }
    if (msg == WM_KEYDOWN && wp == VK_ESCAPE) { if (g_sc.code) SetFocus(g_sc.code); return 0; }
    if (msg == WM_CHAR && (wp == L'\r' || wp == 27)) return 0;   // kein Warnton
    if (msg == WM_NCDESTROY) RemoveWindowSubclass(h, sc_find_subclass, 2);
    return DefSubclassProc(h, msg, wp, lp);
}

// Ersetzen-Feld: Enter/F3 = nächstes Vorkommen ersetzen, Strg+Enter = alle.
LRESULT CALLBACK sc_replace_subclass(HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR) {
    if (msg == WM_GETDLGCODE && lp) {
        const MSG* m = reinterpret_cast<const MSG*>(lp);
        if (m->message == WM_KEYDOWN && (m->wParam == VK_RETURN || m->wParam == VK_ESCAPE))
            return DLGC_WANTMESSAGE;
    }
    if (msg == WM_KEYDOWN && wp == VK_RETURN && (GetKeyState(VK_CONTROL) & 0x8000)) {
        sc_replace(true); return 0;
    }
    if (msg == WM_KEYDOWN && (wp == VK_RETURN || wp == VK_F3)) { sc_replace(false); return 0; }
    if (msg == WM_KEYDOWN && wp == VK_ESCAPE) { if (g_sc.code) SetFocus(g_sc.code); return 0; }
    if (msg == WM_CHAR && (wp == L'\r' || wp == 27)) return 0;
    if (msg == WM_NCDESTROY) RemoveWindowSubclass(h, sc_replace_subclass, 3);
    return DefSubclassProc(h, msg, wp, lp);
}

// B6: Scriptliste — Tastatur (Strg+C/V/D, Alt+Hoch/Runter) und Drag zum
// Umhängen. Während des Ziehens wird die AUSWAHL nicht verändert: sie bleibt
// die Quellzeile, damit beim Loslassen die offenen Änderungen dem richtigen
// Eintrag zugeordnet werden (die Übernahme läuft erst dann).
LRESULT CALLBACK sc_list_subclass(HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR) {
    if (msg == WM_KEYDOWN) {
        const bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        const bool alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
        if (ctrl && wp == 'C') { sc_copy(); return 0; }
        if (ctrl && wp == 'V') { sc_paste(); return 0; }
        if (ctrl && wp == 'D') { sc_duplicate(); return 0; }
        if (alt && wp == VK_UP) { sc_move_selection(-1); return 0; }
        if (alt && wp == VK_DOWN) { sc_move_selection(1); return 0; }
    }
    if (msg == WM_LBUTTONDOWN) {
        POINT local{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        const LRESULT hit = SendMessageW(h, LB_ITEMFROMPOINT, 0, MAKELPARAM(local.x, local.y));
        g_sc.drag_armed = HIWORD(hit) == 0;
        g_sc.drag_to = -1;
        g_sc.dragging = false;
        g_sc.drag_start = local;
        return DefSubclassProc(h, msg, wp, lp);
    }
    if (msg == WM_MOUSEMOVE && (wp & MK_LBUTTON) && g_sc.drag_armed) {
        POINT local{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        const int dx = local.x - g_sc.drag_start.x, dy = local.y - g_sc.drag_start.y;
        const int limit = std::max(1, main_layout_scale(6, g_sc.dpi));
        if (!g_sc.dragging) {
            if (dx * dx + dy * dy < limit * limit) return DefSubclassProc(h, msg, wp, lp);
            g_sc.dragging = true;
            SetCapture(h);
        }
        const LRESULT hit = SendMessageW(h, LB_ITEMFROMPOINT, 0, MAKELPARAM(local.x, local.y));
        const int count = static_cast<int>(SendMessageW(h, LB_GETCOUNT, 0, 0));
        g_sc.drag_to = script_drop_target(count, static_cast<int>(LOWORD(hit)), HIWORD(hit) == 0);
        if (g_sc.drag_to >= 0)
            sc_status("Auf Platz " + std::to_string(g_sc.drag_to + 1) + " ziehen — Loslassen hängt um");
        else
            sc_status("Außerhalb der Scriptliste — Loslassen bricht ab");
        return 0;   // Auswahl bleibt die Quellzeile
    }
    if (msg == WM_LBUTTONUP) {
        if (!g_sc.dragging) { g_sc.drag_armed = false; return DefSubclassProc(h, msg, wp, lp); }
        const int target = g_sc.drag_to;
        g_sc.dragging = false;
        g_sc.drag_armed = false;
        g_sc.drag_to = -1;
        ReleaseCapture();
        // Erst jetzt übernehmen: sc_reconcile_selection ordnet die offenen
        // Änderungen noch dem alten g_sc.sel zu und lädt dann die Quellzeile.
        if (target >= 0 && sc_flush_selection() && g_sc.sel >= 0 && g_sc.sel != target)
            sc_move_to(g_sc.sel, target);
        else if (target < 0) sc_status("Verschieben abgebrochen");
        return 0;
    }
    if (msg == WM_CAPTURECHANGED) {
        g_sc.dragging = false;
        g_sc.drag_armed = false;
        g_sc.drag_to = -1;
    }
    if (msg == WM_NCDESTROY) RemoveWindowSubclass(h, sc_list_subclass, 4);
    return DefSubclassProc(h, msg, wp, lp);
}

// Strg+Leertaste: Wort vor dem Cursor zu einem Ruby-/RGSS-Begriff ergänzen.
// Nur bei stehendem Cursor (keine Auswahl) — sonst würde eine markierte Zeile
// überschrieben. Die portable Rechnung steht in script_syntax.h.
static void sc_complete_at_caret() {
    HWND code = g_sc.code;
    if (!code) return;
    DWORD start = 0, end = 0;
    SendMessageW(code, EM_GETSEL, reinterpret_cast<WPARAM>(&start), reinterpret_cast<LPARAM>(&end));
    if (start != end) return;
    const int length = GetWindowTextLengthW(code);
    if (length <= 0) return;
    std::wstring text(static_cast<std::size_t>(length) + 1, L'\0');
    const int copied = GetWindowTextW(code, text.data(), length + 1);
    if (copied <= 0) return;
    text.resize(static_cast<std::size_t>(copied));
    const std::size_t caret = std::min<std::size_t>(static_cast<std::size_t>(start), text.size());
    const auto wortzeichen = [](wchar_t c) {
        return (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') ||
               (c >= L'0' && c <= L'9') || c == L'_' || c == L'$' || c == L'@';
    };
    std::size_t first = caret;
    while (first > 0 && wortzeichen(text[first - 1])) --first;
    if (first == caret) return;
    const std::string prefix = wide_to_utf8(std::wstring(text.begin() + first, text.begin() + caret));
    const std::string completion = script_complete(prefix);
    if (completion.empty() || completion == prefix) return;
    const std::wstring wide = utf8_to_wide(completion);
    SendMessageW(code, EM_SETSEL, static_cast<WPARAM>(first), static_cast<LPARAM>(caret));
    SendMessageW(code, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(wide.c_str()));
    g_sc.touched = true;
    sc_title();
    sc_cursor_update();
}

LRESULT CALLBACK sc_code_subclass(HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR) {
    if (msg == WM_GETDLGCODE) return DefSubclassProc(h, msg, wp, lp) | DLGC_WANTTAB | DLGC_WANTALLKEYS;
    // Strg+Leertaste = Vervollständigung (wie in many editors).
    if (msg == WM_KEYDOWN && wp == VK_SPACE && (GetKeyState(VK_CONTROL) & 0x8000)) {
        sc_complete_at_caret();
        return 0;
    }
    // Etappe 36: Strg+F = Suchfeld, F3 = weiter suchen (wie XP-Script-Editor).
    if (msg == WM_KEYDOWN && wp == 'F' && (GetKeyState(VK_CONTROL) & 0x8000)) {
        if (const HWND find = GetDlgItem(g_sc.win, IDSC_FIND)) {
            SetFocus(find);
            SendMessageW(find, EM_SETSEL, 0, -1);
        }
        return 0;
    }
    if (msg == WM_KEYDOWN && wp == 'H' && (GetKeyState(VK_CONTROL) & 0x8000)) {
        if (const HWND replace = GetDlgItem(g_sc.win, IDSC_REPLACE)) {
            SetFocus(replace);
            SendMessageW(replace, EM_SETSEL, 0, -1);
        }
        return 0;
    }
    if (msg == WM_KEYDOWN && wp == VK_F3) { sc_find_next(); return 0; }
    // B6: Strg+G = zur Fehlerzeile (Zeilennummer oder eingefügte Meldung).
    if (msg == WM_KEYDOWN && wp == 'G' && (GetKeyState(VK_CONTROL) & 0x8000)) {
        sc_goto_error();
        return 0;
    }
    // Strg+F/H/G dürfen kein Steuerzeichen in den Code schreiben (6/8/7).
    if (msg == WM_CHAR && (GetKeyState(VK_CONTROL) & 0x8000) &&
        (wp == 6 || wp == 8 || wp == 7 || wp == 32)) return 0;
    if (msg == WM_CHAR && wp == L'\t') {
        sc_indent_selection((GetKeyState(VK_SHIFT) & 0x8000) != 0);
        return 0;
    }
    if (msg == WM_CHAR && wp == 19 && (GetKeyState(VK_CONTROL) & 0x8000)) return 0;
    const LRESULT result = DefSubclassProc(h, msg, wp, lp);
    if ((msg == WM_CHAR || msg == WM_KEYUP || msg == WM_LBUTTONUP || msg == WM_MOUSEWHEEL ||
         msg == WM_VSCROLL || msg == WM_HSCROLL || msg == WM_SIZE || msg == WM_SETTEXT) && g_sc.win)
        PostMessageW(g_sc.win, WM_SCRIPT_CURSOR, 0, 0);
    if (msg == WM_NCDESTROY) RemoveWindowSubclass(h, sc_code_subclass, 1);
    return result;
}

void sc_layout() {
    if (!g_sc.win || !g_sc.ready) return;
    RECT rc{}; GetClientRect(g_sc.win, &rc);
    // B5: die gesamte Rechteck-Rechnung steht portabel in script_layout.h und
    // ist kopflos geprüft (keine abgeschnittenen Controls bei 100..200 % DPI).
    // F11 fliesst um statt zu scrollen — für einen Code-Editor besser.
    g_sc.last_gutter_width = sc_gutter_width();
    const ScriptLayout L = script_layout_compute(
        static_cast<int>(rc.right), static_cast<int>(rc.bottom), g_sc.dpi, g_sc.last_gutter_width);
    const auto move = [](HWND h, const ScriptRect& r) {
        if (h) MoveWindow(h, r.x, r.y, r.w, r.h, TRUE);
    };
    move(GetDlgItem(g_sc.win, IDSC_LIST_LABEL), L.list_label);
    move(g_sc.list, L.list);
    move(GetDlgItem(g_sc.win, IDSC_NEW), L.neu);
    move(GetDlgItem(g_sc.win, IDSC_DEL), L.del);
    move(GetDlgItem(g_sc.win, IDSC_CLOSE), L.close);
    move(GetDlgItem(g_sc.win, IDSC_NAME_LABEL), L.name_label);
    move(g_sc.name, L.name);
    move(g_sc.autoload, L.autoload);
    move(GetDlgItem(g_sc.win, IDSC_CODE_LABEL), L.code_label);
    move(g_sc.gutter, L.gutter);
    move(g_sc.code, L.code);
    // Etappe 36: XP-artige Suche/Ersetzen direkt unter dem Codefenster.
    move(GetDlgItem(g_sc.win, IDSC_FIND_LABEL), L.find_label);
    move(GetDlgItem(g_sc.win, IDSC_FIND), L.find);
    move(GetDlgItem(g_sc.win, IDSC_FIND_NEXT), L.find_next);
    move(GetDlgItem(g_sc.win, IDSC_FIND_ALL), L.find_all);
    move(GetDlgItem(g_sc.win, IDSC_REPLACE_LABEL), L.replace_label);
    move(GetDlgItem(g_sc.win, IDSC_REPLACE), L.replace);
    move(GetDlgItem(g_sc.win, IDSC_REPLACE_ONE), L.replace_one);
    move(GetDlgItem(g_sc.win, IDSC_REPLACE_ALL), L.replace_all);
    move(g_sc.status, L.status);
    move(g_sc.cursor, L.cursor);
    move(GetDlgItem(g_sc.win, IDSC_APPLY), L.apply);
    move(GetDlgItem(g_sc.win, IDSC_CHECK), L.check);
    move(GetDlgItem(g_sc.win, IDSC_SAVE), L.save);
    move(GetDlgItem(g_sc.win, IDSC_RELOAD), L.reload);
    InvalidateRect(g_sc.gutter, nullptr, FALSE);
}

// RichEdit ignoriert WM_SETFONT: die Schrift muss als Zeichenformat gesetzt
// werden. Ohne das stünde der Code in der Standardschrift und die Zeilennummern
// der Randspalte liefen aus dem Takt.
void sc_code_font_apply() {
    if (!g_sc.code || !g_sc.rich) return;
    CHARFORMAT2W fmt{};
    fmt.cbSize = sizeof(fmt);
    fmt.dwMask = CFM_FACE | CFM_SIZE | CFM_CHARSET | CFM_BOLD | CFM_ITALIC;
    fmt.yHeight = std::max(1, main_layout_scale(15, g_sc.dpi)) * 20;   // Twips
    fmt.bCharSet = DEFAULT_CHARSET;
    fmt.bPitchAndFamily = FIXED_PITCH | FF_MODERN;
    fmt.dwEffects = 0;
    std::wcsncpy(fmt.szFaceName, L"Consolas", LF_FACESIZE - 1);
    SendMessageW(g_sc.code, EM_SETCHARFORMAT, SCF_ALL, reinterpret_cast<LPARAM>(&fmt));
}

BOOL CALLBACK sc_update_child_font(HWND child, LPARAM) {
    HFONT font = child == g_sc.code || child == g_sc.gutter ? g_sc.code_font : g_sc.ui_font;
    SendMessageW(child, WM_SETFONT, reinterpret_cast<WPARAM>(font ? font : g.font), TRUE);
    if (child == g_sc.code) sc_code_font_apply();
    return TRUE;
}

void sc_set_fonts(unsigned dpi) {
    g_sc.dpi = dpi ? dpi : 96;
    HFONT old_ui = g_sc.ui_font, old_code = g_sc.code_font;
    g_sc.ui_font = event_view_make_font(g_sc.dpi);
    g_sc.code_font = CreateFontW(-std::max(1, main_layout_scale(15, g_sc.dpi)), 0, 0, 0, FW_NORMAL,
        FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");
    if (g_sc.win) EnumChildWindows(g_sc.win, sc_update_child_font, 0);
    if (old_ui) DeleteObject(old_ui);
    if (old_code) DeleteObject(old_code);
}

HWND sc_control(const wchar_t* cls, const wchar_t* text, DWORD style, int id) {
    HWND control = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style,
        0, 0, 1, 1, g_sc.win, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
        GetModuleHandleW(nullptr), nullptr);
    if (control) SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(g_sc.ui_font ? g_sc.ui_font : g.font), TRUE);
    return control;
}

LRESULT CALLBACK script_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    // B6: während eines Drags wird die Auswahl nicht nachgeführt — sonst lädt
    // ein Neuaufbau der Liste mitten im Ziehen und die Zuordnung geht verloren.
    if (g.data_prompt_active || g_sc.dragging || (g.props_dlg && g.dlg_mode != 1)) {
        if (msg == WM_SCRIPT_SELECT && g_sc.select_queued) {
            g_sc.select_queued = false; g_sc.select_delayed = true; return 0;
        }
        if (msg == WM_CLOSE) return 0;
        if (msg == WM_COMMAND) {
            if (LOWORD(wp) == IDSC_LIST && HIWORD(wp) == LBN_SELCHANGE && g_sc.list)
                listbox_select_data(g_sc.list, static_cast<LPARAM>(g_sc.sel));
            return 0;
        }
    }
    switch (msg) {
        case WM_SCRIPT_SELECT: if (g_sc.select_queued) sc_reconcile_selection(); return 0;
        case WM_SCRIPT_CURSOR: sc_cursor_update(); return 0;
        case WM_SIZE: sc_layout(); return 0;
        case WM_CONTEXTMENU: {
            // Etappe 36: Rechtsklick in der Liste wie XP (Einfügen/Löschen).
            if (reinterpret_cast<HWND>(wp) != g_sc.list || !g_sc.loaded) break;
            POINT screen{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            if (screen.x == -1 && screen.y == -1) {
                RECT rc{}; GetWindowRect(g_sc.list, &rc);
                screen = {rc.left + main_layout_scale(10, g_sc.dpi),
                          rc.top + main_layout_scale(10, g_sc.dpi)};
            }
            POINT local = screen;
            ScreenToClient(g_sc.list, &local);
            const LRESULT hit = SendMessageW(g_sc.list, LB_ITEMFROMPOINT, 0,
                                             MAKELPARAM(local.x, local.y));
            if (HIWORD(hit) == 0) {
                if (!sc_flush_selection()) return 0;
                const int row = static_cast<int>(LOWORD(hit));
                SendMessageW(g_sc.list, LB_SETCURSEL, static_cast<WPARAM>(row), 0);
                g_sc.sel = row;
                sc_refresh_fields();
            }
            if (HMENU menu = CreatePopupMenu()) {
                // „Neu“ heißt hier ausdrücklich neues Script; „Einfügen“ ist
                // das Einfügen aus der Script-Ablage (B6).
                AppendMenuW(menu, MF_STRING, IDSC_NEW, L"Neues Script (vor Auswahl)");
                AppendMenuW(menu, MF_STRING, IDSC_DEL, L"Löschen");
                AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
                AppendMenuW(menu, MF_STRING, IDSC_COPY, L"Kopieren\tStrg+C");
                AppendMenuW(menu, MF_STRING, IDSC_PASTE, L"Einfügen (vor Auswahl)\tStrg+V");
                AppendMenuW(menu, MF_STRING, IDSC_DUP, L"Duplizieren\tStrg+D");
                AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
                AppendMenuW(menu, MF_STRING, IDSC_UP, L"Hoch\tAlt+Hoch");
                AppendMenuW(menu, MF_STRING, IDSC_DOWN, L"Runter\tAlt+Runter");
                const bool has_sel = g_sc.sel >= 0;
                const int count = g_sc.loaded && sc_list() ? static_cast<int>(sc_list()->arr.size()) : 0;
                EnableMenuItem(menu, IDSC_DEL, has_sel ? MF_ENABLED : MF_GRAYED);
                EnableMenuItem(menu, IDSC_COPY, has_sel ? MF_ENABLED : MF_GRAYED);
                EnableMenuItem(menu, IDSC_DUP, has_sel ? MF_ENABLED : MF_GRAYED);
                EnableMenuItem(menu, IDSC_PASTE, g_sc.clipboard.has_value() ? MF_ENABLED : MF_GRAYED);
                EnableMenuItem(menu, IDSC_UP, has_sel && g_sc.sel > 0 ? MF_ENABLED : MF_GRAYED);
                EnableMenuItem(menu, IDSC_DOWN, has_sel && g_sc.sel + 1 < count ? MF_ENABLED : MF_GRAYED);
                TrackPopupMenu(menu, TPM_LEFTALIGN | TPM_RIGHTBUTTON,
                               screen.x, screen.y, 0, h, nullptr);
                DestroyMenu(menu);
            }
            return 0;
        }
        case WM_GETMINMAXINFO: {
            auto* info = reinterpret_cast<MINMAXINFO*>(lp);
            EventLayoutRect work{};
            const int w = main_layout_scale(720, g_sc.dpi), hgt = main_layout_scale(440, g_sc.dpi);
            if (event_view_work_area(h, nullptr, work)) {
                info->ptMinTrackSize.x = std::min(w, work.right - work.left);
                info->ptMinTrackSize.y = std::min(hgt, work.bottom - work.top);
            } else { info->ptMinTrackSize.x = w; info->ptMinTrackSize.y = hgt; }
            return 0;
        }
        case WM_DPICHANGED: {
            sc_set_fonts(LOWORD(wp));
            const RECT* suggested = reinterpret_cast<const RECT*>(lp);
            EventLayoutRect target = event_view_rect(*suggested), work{};
            if (event_view_work_area(h, suggested, work)) target = event_layout_fit(work, target);
            SetWindowPos(h, nullptr, target.left, target.top, target.right - target.left,
                         target.bottom - target.top, SWP_NOZORDER | SWP_NOACTIVATE);
            sc_layout(); sc_cursor_update();
            return 0;
        }
        case WM_COMMAND: {
            if (g_sc.syncing || (g.props_dlg && g.dlg_mode != 1)) return 0;
            const int id = LOWORD(wp), code = HIWORD(wp);
            if (id == IDSC_LIST && code == LBN_SELCHANGE) { sc_queue_selection(); return 0; }
            if ((id == IDSC_NAME || id == IDSC_CODE) && code == EN_CHANGE) {
                g_sc.touched = true; sc_title();
                if (id == IDSC_CODE) {
                    // Nicht bei jedem Tastendruck sämtliche Controls bewegen;
                    // nur ein Ziffernwechsel der Zeilenzahl ändert das Layout.
                    if (sc_gutter_width() != g_sc.last_gutter_width) sc_layout();
                    sc_cursor_update();
                }
                return 0;
            }
            if (id == IDSC_CODE && (code == EN_VSCROLL || code == EN_HSCROLL)) { sc_cursor_update(); return 0; }
            if (id == IDSC_AUTOLOAD && code == BN_CLICKED) { g_sc.touched = true; sc_title(); return 0; }
            if (code != BN_CLICKED) return 0;
            if (id == IDSC_NEW) sc_add();
            else if (id == IDSC_DEL) sc_delete();
            else if (id == IDSC_COPY) sc_copy();
            else if (id == IDSC_PASTE) sc_paste();
            else if (id == IDSC_DUP) sc_duplicate();
            else if (id == IDSC_UP) sc_move_selection(-1);
            else if (id == IDSC_DOWN) sc_move_selection(1);
            else if (id == IDSC_FIND_NEXT) sc_find_next();
            else if (id == IDSC_FIND_ALL) sc_open_search();
            else if (id == IDSC_REPLACE_ONE) sc_replace(false);
            else if (id == IDSC_REPLACE_ALL) sc_replace(true);
            else if (id == IDSC_APPLY) { if (sc_flush_selection()) sc_apply(); }
            else if (id == IDSC_CHECK) { if (sc_flush_selection()) sc_check_syntax(); }
            else if (id == IDSC_SAVE) sc_save();
            else if (id == IDSC_RELOAD) sc_reload();
            else if (id == IDSC_CLOSE || id == IDCANCEL) script_request_close();
            return 0;
        }
        case WM_CLOSE: script_request_close(); return 0;
        case WM_NCDESTROY:
            if (g_sc.win == h) {
                HFONT ui = g_sc.ui_font, code = g_sc.code_font;
                // Die Script-Ablage überlebt das Schließen des Editors, damit
                // Kopieren auch nach einem Neuöffnen noch einfügen kann.
                ScriptClipboard kept = std::move(g_sc.clipboard);
                g_sc = ScriptDlgState{};
                g_sc.clipboard = std::move(kept);
                if (ui) DeleteObject(ui);
                if (code) DeleteObject(code);
            }
            break;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

void open_script_editor() {
    if (g_sc.win && IsWindow(g_sc.win)) {
        event_view_fit_existing(g_sc.win);
        SetForegroundWindow(g_sc.win);
        return;
    }
    if (g.project_name.empty() || g.data_prompt_active || g.props_dlg) return;
    g_sc = ScriptDlgState{};
    g_sc.project = g.project_name;
    g_sc.project_epoch = g.project_epoch;
    g_sc.dpi = GetDpiForWindow(g.main);
    if (!g_sc.dpi) g_sc.dpi = 96;
    g_sc.syncing = true;

    WNDCLASSW wc{};
    wc.lpfnWndProc = script_proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"RuneEditorScriptDlg";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    RegisterClassW(&wc);
    WNDCLASSW gutter{};
    gutter.lpfnWndProc = sc_gutter_proc;
    gutter.hInstance = wc.hInstance;
    gutter.lpszClassName = L"RuneEditorScriptGutter";
    gutter.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassW(&gutter);

    const DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | WS_MAXIMIZEBOX | WS_CLIPCHILDREN;
    const DWORD ex = WS_EX_DLGMODALFRAME;
    RECT frame{0, 0, main_layout_scale(1080, g_sc.dpi), main_layout_scale(700, g_sc.dpi)};
    if (!AdjustWindowRectExForDpi(&frame, style, FALSE, ex, g_sc.dpi)) AdjustWindowRectEx(&frame, style, FALSE, ex);
    EventLayoutRect work{};
    if (!event_view_work_area(g.main, nullptr, work))
        work = {0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
    RECT owner{}; GetWindowRect(g.main, &owner);
    const EventLayoutRect bounds = event_layout_center(work, event_view_rect(owner), frame.right - frame.left, frame.bottom - frame.top);
    g_sc.win = CreateWindowExW(ex, wc.lpszClassName, L"RGSS Script-Editor", style,
        bounds.left, bounds.top, bounds.right - bounds.left, bounds.bottom - bounds.top,
        g.main, nullptr, wc.hInstance, nullptr);
    if (!g_sc.win) { g_sc = ScriptDlgState{}; return; }
    sc_set_fonts(g_sc.dpi);
    sc_control(L"Static", L"PROJEKT-SCRIPTS  ·  ziehen zum Umhängen", 0, IDSC_LIST_LABEL);
    g_sc.list = sc_control(L"ListBox", nullptr, WS_TABSTOP | WS_VSCROLL | WS_BORDER | LBS_NOTIFY | LBS_HASSTRINGS, IDSC_LIST);
    sc_control(L"Button", L"Neu", WS_TABSTOP | BS_PUSHBUTTON, IDSC_NEW);
    sc_control(L"Button", L"Löschen", WS_TABSTOP | BS_PUSHBUTTON, IDSC_DEL);
    sc_control(L"Button", L"Schließen", WS_TABSTOP | BS_PUSHBUTTON, IDSC_CLOSE);
    sc_control(L"Static", L"Name", 0, IDSC_NAME_LABEL);
    g_sc.name = sc_control(L"Edit", nullptr, WS_TABSTOP | WS_BORDER | ES_LEFT | ES_AUTOHSCROLL, IDSC_NAME);
    g_sc.autoload = sc_control(L"Button",
        L"Als RGSS-Startscript ausführen (XP-Defaultscripts und 089 - Main bleiben geschützt)",
        WS_TABSTOP | BS_AUTOCHECKBOX, IDSC_AUTOLOAD);
    sc_control(L"Static", L"Ruby / RGSS   ·   Strg+F: suchen   ·   Strg+H: ersetzen   ·   F3: weiter   ·   Strg+G: Fehlerzeile   ·   Strg+Leer: vervollständigen   ·   Tab: ein-/ausrücken   ·   Strg+S: speichern", 0, IDSC_CODE_LABEL);
    g_sc.gutter = sc_control(gutter.lpszClassName, nullptr, 0, IDSC_GUTTER);
    const wchar_t* code_class = sc_code_class();
    g_sc.rich = sc_richedit_available();
    g_sc.code = sc_control(code_class, nullptr, WS_TABSTOP | WS_BORDER | WS_VSCROLL | WS_HSCROLL |
        ES_LEFT | ES_MULTILINE | ES_AUTOVSCROLL | ES_AUTOHSCROLL | ES_WANTRETURN, IDSC_CODE);
    sc_control(L"Static", L"Suchen", 0, IDSC_FIND_LABEL);
    HWND find_edit = sc_control(L"Edit", nullptr,
        WS_TABSTOP | WS_BORDER | ES_LEFT | ES_AUTOHSCROLL, IDSC_FIND);
    sc_control(L"Button", L"Weiter", WS_TABSTOP | BS_PUSHBUTTON, IDSC_FIND_NEXT);
    sc_control(L"Button", L"Alle Scripts", WS_TABSTOP | BS_PUSHBUTTON, IDSC_FIND_ALL);
    sc_control(L"Static", L"Ersetzen", 0, IDSC_REPLACE_LABEL);
    HWND replace_edit = sc_control(L"Edit", nullptr,
        WS_TABSTOP | WS_BORDER | ES_LEFT | ES_AUTOHSCROLL, IDSC_REPLACE);
    sc_control(L"Button", L"Ersetzen", WS_TABSTOP | BS_PUSHBUTTON, IDSC_REPLACE_ONE);
    sc_control(L"Button", L"Alle", WS_TABSTOP | BS_PUSHBUTTON, IDSC_REPLACE_ALL);
    g_sc.status = sc_control(L"Static", L"", 0, IDSC_STATUS);
    g_sc.cursor = sc_control(L"Static", L"", SS_RIGHT, IDSC_CURSOR);
    sc_control(L"Button", L"Übernehmen", WS_TABSTOP | BS_PUSHBUTTON, IDSC_APPLY);
    sc_control(L"Button", L"Syntax prüfen", WS_TABSTOP | BS_PUSHBUTTON, IDSC_CHECK);
    sc_control(L"Button", L"Speichern", WS_TABSTOP | BS_PUSHBUTTON, IDSC_SAVE);
    sc_control(L"Button", L"Neu laden", WS_TABSTOP | BS_PUSHBUTTON, IDSC_RELOAD);
    if (!g_sc.list || !g_sc.name || !g_sc.code || !g_sc.gutter || !g_sc.status || !g_sc.cursor || !g_sc.autoload ||
        !find_edit || !replace_edit || !SetWindowSubclass(g_sc.code, sc_code_subclass, 1, 0) ||
        !SetWindowSubclass(find_edit, sc_find_subclass, 2, 0) ||
        !SetWindowSubclass(replace_edit, sc_replace_subclass, 3, 0) ||
        !SetWindowSubclass(g_sc.list, sc_list_subclass, 4, 0)) {
        DestroyWindow(g_sc.win);
        data_prompt(g.main, L"Der Script-Editor konnte seine Steuerelemente nicht anlegen.",
                    L"Script-Editor", MB_OK | MB_ICONERROR);
        return;
    }
    SendMessageW(g_sc.name, EM_SETLIMITTEXT, static_cast<WPARAM>(SC_TEXT_LIMIT), 0);
    // RichEdit startet bei 32 KiB — dieselbe Grenze wie das Namensfeld setzen.
    SendMessageW(g_sc.code, g_sc.rich ? EM_EXLIMITTEXT : EM_SETLIMITTEXT,
                 0, static_cast<LPARAM>(SC_TEXT_LIMIT));
    if (g_sc.rich) {
        // Ein Script ist Quelltext: keine automatischen Hyperlinks.
        // Bewusst NICHT TM_PLAINTEXT — das würde die Zeichenformate (Farben)
        // verwerfen. Rich-Text bleibt nötig, der Text selbst bleibt unangetastet.
        SendMessageW(g_sc.code, EM_AUTOURLDETECT, FALSE, 0);
        SendMessageW(g_sc.code, EM_SETTEXTMODE, TM_RICHTEXT | TM_MULTILEVELUNDO, 0);
        SendMessageW(g_sc.code, EM_SETBKGNDCOLOR, 0, static_cast<LPARAM>(RGB(255, 255, 255)));
    }
    SendMessageW(g_sc.code, WM_SETFONT, reinterpret_cast<WPARAM>(g_sc.code_font ? g_sc.code_font : g.font), TRUE);
    sc_code_font_apply();
    g_sc.ready = true;
    const bool loaded = sc_load_file();
    sc_refresh_list();
    sc_refresh_fields();
    g_sc.syncing = false;
    sc_layout();
    sc_status(loaded ? "Projekt-Scripts geladen" : "Datei nicht geladen — nach externer Prüfung neu laden");
    tooltip_attach(g_sc.win);   // B9: kurze Erklärungen am Control
    ShowWindow(g_sc.win, SW_SHOW);
    SetForegroundWindow(g_sc.win);
    if (g_sc.sel >= 0) SetFocus(g_sc.code); else SetFocus(GetDlgItem(g_sc.win, IDSC_NEW));
}

bool script_editor_focused() {
    if (!g_sc.win) return false;
    const HWND foreground = GetForegroundWindow();
    return foreground == g_sc.win || (foreground && IsChild(g_sc.win, foreground));
}
