#pragma once
// ============================================================================
//  B7: Grafik-Browser mit Vorschau, Ordnern und Drag&Drop.
//
//  Ergänzt event_asset_browser_win.h, ersetzt es NICHT: der bestehende
//  ec_browse_asset bleibt für Audio (bgm/bse/me/se) und alle anderen
//  Sammlungen unverändert zuständig. Nur Bildsammlungen bekommen diesen
//  reicheren Dialog:
//
//    * Sammlungs-Umschalter (Tilesets, Charaktere, Gesichter, ...).
//    * Ordnerstruktur: Unterordner betreten, ".." / "Hoch" eine Ebene zurück,
//      "Neuer Ordner" legt einen an.
//    * Echte Bildvorschau rechts (WIC-Decode, Schachbrett für Transparenz,
//      Bildmaße als Text - so ist die Kachelgröße sofort erkennbar).
//    * Drag&Drop aus dem Explorer: Bilder werden in den aktuellen Ordner
//      kopiert. Vorhandenes wird NIE überschrieben, sondern bekommt eine
//      Nummer (asset_free_name).
//
//  Die Regeln dazu stehen portabel in editor/asset_catalog.h und werden von
//  tools/tileset_test.cpp geprüft. Eingebunden in editor_main.cpp innerhalb
//  namespace rune::editor, nachdem ui_px/utf8_to_wide/file_path_to_wide/g und
//  decode_image_wic definiert sind (wie event_asset_browser_win.h).
// ============================================================================

// WICHTIG: Diese Datei wird INNERHALB von namespace rune::editor eingebunden.
// asset_catalog.h und texture_preview.h öffnen selbst einen Namespace und
// müssen deshalb schon auf Dateiebene eingebunden sein (editor_main.cpp tut
// das oben bei den übrigen portabeln Headern). Hier stehen sie nur als
// Erinnerung/Dokumentation - #pragma once macht den zweiten Include zum No-Op.
#include "editor/asset_catalog.h"
#include "editor/texture_preview.h"

// Ebenso: shellapi.h/commdlg.h sind System-Header und gehören auf Dateiebene
// (editor_main.cpp bindet sie ganz oben ein).
#include <shellapi.h>
#include <commdlg.h>

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

enum {
    IDGB_LIST       = 8420,
    IDGB_COLLECTION = 8421,
    IDGB_PREVIEW    = 8422,
    IDGB_PATH       = 8423,
    IDGB_STATUS     = 8424,
    IDGB_UP         = 8425,
    IDGB_NEWFOLDER  = 8426,
    IDGB_IMPORT     = 8427,
    IDGB_OK         = 8428,
    IDGB_CANCEL     = 8429,
};

struct GraphicBrowseState {
    HWND win = nullptr, list = nullptr, collection = nullptr, preview = nullptr, status = nullptr;
    std::string collection_key;   // aktuelle Sammlung (Schlüssel wie ec_asset_subdir)
    std::string sub;              // Unterordner innerhalb der Sammlung
    std::vector<AssetEntry> entries;
    std::string result;
    std::vector<std::uint8_t> px; // BGRA, oben links
    int px_w = 0, px_h = 0;
    bool done = false, ok = false;
};
static GraphicBrowseState g_gb;

// Ist die Sammlung eine Bildsammlung? Audio bleibt beim alten Browser.
// Die Audio-Entscheidung kommt aus ec_asset_is_audio, damit beide Schichten
// dieselben Sammlungsnamen benutzen (bgms/bgss/ses).
static bool gb_is_graphic_collection(const char* collection) {
    if (!collection || ec_asset_is_audio(collection)) return false;
    return asset_collection(collection) != nullptr;
}

static HWND gb_control(const wchar_t* cls, const wchar_t* text, DWORD style,
                       int x, int y, int w, int h, int id) {
    HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style,
                             ui_px(x), ui_px(y), ui_px(w), ui_px(h), g_gb.win,
                             reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                             GetModuleHandleW(nullptr), nullptr);
    SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(ui_dialog_font()), TRUE);
    return c;
}

static void gb_status(const std::string& text) {
    if (g_gb.status) SetWindowTextW(g_gb.status, utf8_to_wide(text).c_str());
}

// Projektordner der Sammlung inkl. Unterordner, mit Backslash.
static std::string gb_dir() {
    const AssetCollection* c = asset_collection(g_gb.collection_key);
    if (!c) return std::string();
    std::string sub = c->sub;
    if (!g_gb.sub.empty()) sub += "/" + g_gb.sub;
    std::replace(sub.begin(), sub.end(), '/', '\\');
    return g.project_dir + "\\" + sub;
}

static void gb_ensure_dir() {
    const AssetCollection* c = asset_collection(g_gb.collection_key);
    if (!c) return;
    // pictures zuerst, dann pictures/<sammlung>, dann die Unterordner.
    core::win_path::create_directory(g.project_dir + "\\pictures");
    std::string basis = c->sub;
    std::replace(basis.begin(), basis.end(), '/', '\\');
    core::win_path::create_directory(g.project_dir + "\\" + basis);
    if (g_gb.sub.empty()) return;
    // Ebene für Ebene, damit auch "welt1/dorf" in einem Rutsch entsteht.
    std::string teilsam;
    std::size_t start = 0;
    while (start <= g_gb.sub.size()) {
        const std::size_t slash = g_gb.sub.find('/', start);
        const std::string teil = g_gb.sub.substr(start, slash == std::string::npos
                                                          ? std::string::npos : slash - start);
        if (teil.empty()) break;
        teilsam = teilsam.empty() ? teil : teilsam + "\\" + teil;
        core::win_path::create_directory(g.project_dir + "\\" + basis + "\\" + teilsam);
        if (slash == std::string::npos) break;
        start = slash + 1;
    }
}

static std::vector<std::string> gb_existing() {
    std::vector<std::string> out;
    std::wstring pattern;
    if (!file_path_to_wide(gb_dir() + "\\*.*", pattern)) return out;
    WIN32_FIND_DATAW fd{};
    HANDLE find = FindFirstFileW(pattern.c_str(), &fd);
    if (find == INVALID_HANDLE_VALUE) return out;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        std::string name;
        if (core::win_path::to_utf8(fd.cFileName, name)) out.push_back(name);
    } while (FindNextFileW(find, &fd));
    FindClose(find);
    return out;
}

static void gb_load_preview(const std::string& key) {
    g_gb.px.clear();
    g_gb.px_w = g_gb.px_h = 0;
    if (key.empty()) return;
    std::string rel = key;
    std::replace(rel.begin(), rel.end(), '/', '\\');
    int w = 0, h = 0;
    std::vector<std::uint8_t> rgba;
    if (!decode_image_wic(g.project_dir + "\\" + rel, w, h, rgba)) return;
    if (w <= 0 || h <= 0 || rgba.size() < static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 4)
        return;
    std::vector<std::uint8_t> bgra(rgba.size());
    texture_rgba_to_bgra(rgba.data(), bgra.data(),
                         static_cast<std::size_t>(w) * static_cast<std::size_t>(h));
    g_gb.px = std::move(bgra);
    g_gb.px_w = w;
    g_gb.px_h = h;
}

static void gb_select_key(const std::string& key) {
    for (std::size_t i = 0; i < g_gb.entries.size(); ++i) {
        if (g_gb.entries[i].key != key) continue;
        SendMessageW(g_gb.list, LB_SETCURSEL, i, 0);
        gb_load_preview(key);
        if (g_gb.preview) InvalidateRect(g_gb.preview, nullptr, TRUE);
        return;
    }
}

static void gb_relist() {
    if (!g_gb.list) return;
    const int vorher_sel = static_cast<int>(SendMessageW(g_gb.list, LB_GETCURSEL, 0, 0));
    const std::string vorher = vorher_sel >= 0 && vorher_sel < static_cast<int>(g_gb.entries.size())
                                   ? g_gb.entries[static_cast<std::size_t>(vorher_sel)].key
                                   : std::string();
    SendMessageW(g_gb.list, LB_RESETCONTENT, 0, 0);
    gb_ensure_dir();
    std::vector<std::string> ordner, dateien;
    std::wstring pattern;
    if (file_path_to_wide(gb_dir() + "\\*.*", pattern)) {
        WIN32_FIND_DATAW fd{};
        HANDLE find = FindFirstFileW(pattern.c_str(), &fd);
        if (find != INVALID_HANDLE_VALUE) {
            do {
                std::string name;
                if (!core::win_path::to_utf8(fd.cFileName, name) || name == "." || name == "..") continue;
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ordner.push_back(name);
                else dateien.push_back(name);
            } while (FindNextFileW(find, &fd));
            FindClose(find);
        }
    }
    g_gb.entries = asset_list_model(ordner, dateien, g_gb.collection_key, g_gb.sub);
    for (const AssetEntry& e : g_gb.entries) {
        const std::string zeile = e.folder ? ("[" + e.name + "]") : e.name;
        SendMessageW(g_gb.list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(utf8_to_wide(zeile).c_str()));
    }
    const AssetCollection* c = asset_collection(g_gb.collection_key);
    std::string pfad = c ? c->sub : std::string();
    if (!g_gb.sub.empty()) pfad += "/" + g_gb.sub;
    HWND path = GetDlgItem(g_gb.win, IDGB_PATH);
    if (path) SetWindowTextW(path, utf8_to_wide(pfad).c_str());
    if (!vorher.empty()) {
        gb_select_key(vorher);
    } else {
        for (std::size_t i = 0; i < g_gb.entries.size(); ++i)
            if (!g_gb.entries[i].folder) { gb_select_key(g_gb.entries[i].key); break; }
    }
    const int sel = static_cast<int>(SendMessageW(g_gb.list, LB_GETCURSEL, 0, 0));
    if (sel < 0) {
        gb_load_preview(std::string());
        if (g_gb.preview) InvalidateRect(g_gb.preview, nullptr, TRUE);
    }
    gb_status(std::to_string(g_gb.entries.size()) + " Eintraege - Bilder hierher ziehen zum Importieren");
}

static const AssetEntry* gb_selected() {
    const int sel = g_gb.list ? static_cast<int>(SendMessageW(g_gb.list, LB_GETCURSEL, 0, 0)) : -1;
    if (sel < 0 || sel >= static_cast<int>(g_gb.entries.size())) return nullptr;
    return &g_gb.entries[static_cast<std::size_t>(sel)];
}

static void gb_enter(const AssetEntry& e) {
    if (!e.folder) return;
    if (e.name == "..") g_gb.sub = asset_parent_subdir(g_gb.sub);
    else if (asset_subpath_valid(e.key)) g_gb.sub = e.key;
    else return;
    gb_relist();
}

static void gb_accept() {
    const AssetEntry* e = gb_selected();
    if (!e) { gb_status("Bitte eine Grafik auswaehlen."); return; }
    if (e->folder) { gb_enter(*e); return; }
    g_gb.result = e->key;
    g_gb.ok = true;
    g_gb.done = true;
}

// Eine externe Datei in den aktuellen Ordner kopieren (nie überschreiben).
static std::string gb_copy_in(const std::string& quelle, const std::string& name, std::string& meldung) {
    const AssetImport imp = asset_import_check(g_gb.collection_key, g_gb.sub, quelle, name);
    if (!imp.accepted) { meldung = imp.reason; return std::string(); }
    gb_ensure_dir();
    const std::string frei = asset_free_name(name, gb_existing());
    if (frei.empty()) { meldung = "Kein freier Name gefunden."; return std::string(); }
    const std::string key = asset_key(g_gb.collection_key, g_gb.sub, frei);
    std::string rel = key;
    std::replace(rel.begin(), rel.end(), '/', '\\');
    std::wstring wquelle, wziel;
    if (!file_path_to_wide(quelle, wquelle) ||
        !file_path_to_wide(g.project_dir + "\\" + rel, wziel)) {
        meldung = "Pfad nicht lesbar.";
        return std::string();
    }
    // Quelle und Ziel identisch (Datei liegt schon dort): nichts kopieren.
    wchar_t src_full[MAX_PATH * 2] = {}, dst_full[MAX_PATH * 2] = {};
    GetFullPathNameW(wquelle.c_str(), static_cast<DWORD>(std::size(src_full)), src_full, nullptr);
    GetFullPathNameW(wziel.c_str(), static_cast<DWORD>(std::size(dst_full)), dst_full, nullptr);
    if (_wcsicmp(src_full, dst_full) == 0) {
        meldung = "Bereits im Projekt: " + frei;
        return key;
    }
    if (!CopyFileW(wquelle.c_str(), wziel.c_str(), TRUE)) {
        meldung = "Kopieren fehlgeschlagen (Rechte oder Datei in Benutzung).";
        return std::string();
    }
    meldung = frei == name ? ("Importiert: " + frei)
                           : ("Importiert als " + frei + " (Original blieb erhalten)");
    return key;
}

static void gb_import() {
    wchar_t filename[MAX_PATH * 2] = {};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_gb.win;
    ofn.lpstrFile = filename;
    ofn.nMaxFile = static_cast<DWORD>(std::size(filename));
    ofn.lpstrFilter = L"Bilder\0*.png;*.jpg;*.jpeg;*.bmp\0Alle Dateien\0*.*\0";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_EXPLORER;
    if (!GetOpenFileNameW(&ofn)) return;
    std::string quelle;
    if (!core::win_path::to_utf8(filename, quelle)) return;
    const std::size_t slash = quelle.find_last_of("\\/");
    const std::string name = slash == std::string::npos ? quelle : quelle.substr(slash + 1);
    std::string meldung;
    const std::string key = gb_copy_in(quelle, name, meldung);
    gb_relist();
    if (!key.empty()) gb_select_key(key);
    gb_status(meldung);
}

static void gb_drop(HDROP drop) {
    const UINT anzahl = DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0);
    int gelungen = 0;
    std::string letzter_key, meldung;
    for (UINT i = 0; i < anzahl; ++i) {
        wchar_t pfad[MAX_PATH * 2] = {};
        if (!DragQueryFileW(drop, i, pfad, static_cast<UINT>(std::size(pfad)))) continue;
        std::string quelle;
        if (!core::win_path::to_utf8(pfad, quelle)) continue;
        const std::size_t slash = quelle.find_last_of("\\/");
        const std::string name = slash == std::string::npos ? quelle : quelle.substr(slash + 1);
        const std::string key = gb_copy_in(quelle, name, meldung);
        if (!key.empty()) { ++gelungen; letzter_key = key; }
    }
    DragFinish(drop);
    gb_relist();
    if (!letzter_key.empty()) gb_select_key(letzter_key);
    if (anzahl > 1)
        meldung = std::to_string(gelungen) + " von " + std::to_string(anzahl) + " Dateien importiert";
    gb_status(meldung.empty() ? "Keine Datei importiert." : meldung);
}

static void gb_new_folder() {
    std::wstring wide;
    if (!editor_prompt_text(g_gb.win, L"Neuer Ordner", L"Name des Unterordners:", L"", wide)) return;
    std::string name;
    if (!core::win_path::to_utf8(wide.c_str(), name)) return;
    if (!asset_subpath_valid(name) || name.empty()) {
        gb_status("Ungueltiger Ordnername (keine Slash, kein .., nicht leer).");
        return;
    }
    const std::string ziel = g_gb.sub.empty() ? name : g_gb.sub + "/" + name;
    const std::string vorher = g_gb.sub;
    g_gb.sub = ziel;
    gb_ensure_dir();
    gb_relist();
    // Wenn der Ordner nicht entstand, zurück auf die alte Ebene.
    std::wstring probe;
    if (!file_path_to_wide(gb_dir(), probe) ||
        GetFileAttributesW(probe.c_str()) == INVALID_FILE_ATTRIBUTES) {
        g_gb.sub = vorher;
        gb_relist();
        gb_status("Ordner konnte nicht angelegt werden.");
    }
}

static void gb_paint_preview(HWND control) {
    PAINTSTRUCT ps{};
    HDC hdc = BeginPaint(control, &ps);
    RECT rc{};
    GetClientRect(control, &rc);
    const int w = static_cast<int>(rc.right - rc.left), h = static_cast<int>(rc.bottom - rc.top);
    if (w <= 0 || h <= 0) { EndPaint(control, &ps); return; }
    HBRUSH dunkel = CreateSolidBrush(RGB(28, 31, 38));
    FillRect(hdc, &rc, dunkel);
    DeleteObject(dunkel);
    SetBkMode(hdc, TRANSPARENT);
    if (g_gb.px.empty() || g_gb.px_w <= 0 || g_gb.px_h <= 0) {
        SetTextColor(hdc, RGB(130, 136, 148));
        RECT text = rc;
        DrawTextW(hdc, L"Keine Vorschau", -1, &text, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        EndPaint(control, &ps);
        return;
    }
    // Schachbrett, damit transparente Pixel sichtbar bleiben.
    const int kachel = ui_px(8) > 0 ? ui_px(8) : 8;
    HBRUSH hell = CreateSolidBrush(RGB(58, 62, 72));
    for (int y = 0; y < h; y += kachel)
        for (int x = ((y / kachel) % 2) * kachel; x < w; x += kachel * 2) {
            RECT feld{ x, y, std::min(x + kachel, w), std::min(y + kachel, h) };
            FillRect(hdc, &feld, hell);
        }
    DeleteObject(hell);

    int ziel_w = g_gb.px_w, ziel_h = g_gb.px_h;
    const int faktor = asset_preview_size(g_gb.px_w, g_gb.px_h, w, h);
    if (faktor > 1) { ziel_w *= faktor; ziel_h *= faktor; }
    else if (ziel_w > w || ziel_h > h) {
        const double k = std::min(static_cast<double>(w) / ziel_w, static_cast<double>(h) / ziel_h);
        ziel_w = std::max(1, static_cast<int>(ziel_w * k));
        ziel_h = std::max(1, static_cast<int>(ziel_h * k));
    }
    const int ox = (w - ziel_w) / 2, oy = (h - ziel_h) / 2;
    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = g_gb.px_w;
    bmi.bmiHeader.biHeight = -g_gb.px_h;   // oben links
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    SetStretchBltMode(hdc, COLORONCOLOR);
    StretchDIBits(hdc, ox, oy, ziel_w, ziel_h, 0, 0, g_gb.px_w, g_gb.px_h,
                  g_gb.px.data(), &bmi, DIB_RGB_COLORS, SRCCOPY);
    wchar_t info[96];
    std::swprintf(info, 96, L"%d x %d px", g_gb.px_w, g_gb.px_h);
    SetTextColor(hdc, RGB(215, 221, 233));
    RECT fuss{ ui_px(4), h - ui_px(20), w - ui_px(4), h - ui_px(2) };
    DrawTextW(hdc, info, -1, &fuss, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    EndPaint(control, &ps);
}

static LRESULT CALLBACK gb_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_DRAWITEM: {
            const DRAWITEMSTRUCT* d = reinterpret_cast<const DRAWITEMSTRUCT*>(lp);
            if (d && d->CtlID == IDGB_PREVIEW) { gb_paint_preview(d->hwndItem); return TRUE; }
            break;
        }
        case WM_DROPFILES:
            gb_drop(reinterpret_cast<HDROP>(wp));
            return 0;
        case WM_COMMAND: {
            const int id = LOWORD(wp), code = HIWORD(wp);
            if (id == IDGB_COLLECTION && code == CBN_SELCHANGE) {
                const int sel = static_cast<int>(SendMessageW(g_gb.collection, CB_GETCURSEL, 0, 0));
                const auto& sammlungen = asset_collections();
                if (sel >= 0 && sel < static_cast<int>(sammlungen.size())) {
                    g_gb.collection_key = sammlungen[static_cast<std::size_t>(sel)].key;
                    g_gb.sub.clear();
                    gb_relist();
                }
                return 0;
            }
            if (id == IDGB_LIST && code == LBN_SELCHANGE) {
                const AssetEntry* e = gb_selected();
                gb_load_preview(e && !e->folder ? e->key : std::string());
                if (g_gb.preview) InvalidateRect(g_gb.preview, nullptr, TRUE);
                return 0;
            }
            if (id == IDGB_LIST && code == LBN_DBLCLK) { gb_accept(); return 0; }
            if (code != BN_CLICKED) return 0;
            if (id == IDGB_UP) {
                g_gb.sub = asset_parent_subdir(g_gb.sub);
                gb_relist();
                return 0;
            }
            if (id == IDGB_NEWFOLDER) { gb_new_folder(); return 0; }
            if (id == IDGB_IMPORT)    { gb_import(); return 0; }
            if (id == IDGB_OK)        { gb_accept(); return 0; }
            if (id == IDGB_CANCEL)    { g_gb.done = true; return 0; }
            return 0;
        }
        case WM_CLOSE:
            g_gb.done = true;
            return 0;
        case WM_DESTROY:
            if (g_gb.win == h) g_gb.win = nullptr;
            return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

// Grafik-Browser für eine Bildsammlung. Liefert true und den relativen
// Asset-Schlüssel. Für Audio ungeeignet - dafür bleibt ec_browse_asset.
static bool gb_browse_graphic(HWND owner, const char* collection, std::string& out_key) {
    if (!gb_is_graphic_collection(collection)) return false;
    WNDCLASSW wc{};
    wc.lpfnWndProc = gb_proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"RuneEditorGraphicDlg";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    RegisterClassW(&wc);

    g_gb = GraphicBrowseState{};
    g_gb.collection_key = collection;
    g_gb.win = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_ACCEPTFILES, L"RuneEditorGraphicDlg",
        L"Grafik waehlen - Rune3D", WS_POPUP | WS_CAPTION | WS_SYSMENU,
        CW_USEDEFAULT, CW_USEDEFAULT, ui_px(636), ui_px(468),
        owner, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!g_gb.win) return false;

    g_gb.collection = gb_control(L"ComboBox", nullptr, CBS_DROPDOWNLIST | WS_VSCROLL,
                                 12, 8, 210, 220, IDGB_COLLECTION);
    for (const AssetCollection& c : asset_collections())
        SendMessageW(g_gb.collection, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(utf8_to_wide(c.label).c_str()));
    int index = 0;
    const auto& sammlungen = asset_collections();
    for (std::size_t i = 0; i < sammlungen.size(); ++i)
        if (g_gb.collection_key == sammlungen[i].key) { index = static_cast<int>(i); break; }
    SendMessageW(g_gb.collection, CB_SETCURSEL, index, 0);
    gb_control(L"Button", L"Hoch", BS_PUSHBUTTON, 230, 8, 62, 24, IDGB_UP);
    gb_control(L"Button", L"Neuer Ordner", BS_PUSHBUTTON, 298, 8, 104, 24, IDGB_NEWFOLDER);
    gb_control(L"Static", nullptr, 0, 12, 36, 600, 18, IDGB_PATH);
    g_gb.list = gb_control(L"ListBox", nullptr, WS_BORDER | WS_VSCROLL | LBS_NOTIFY | LBS_HASSTRINGS,
                           12, 58, 292, 306, IDGB_LIST);
    g_gb.preview = gb_control(L"Static", nullptr, SS_OWNERDRAW, 314, 58, 298, 306, IDGB_PREVIEW);
    gb_control(L"Button", L"Importieren...", BS_PUSHBUTTON, 12, 372, 112, 26, IDGB_IMPORT);
    gb_control(L"Button", L"Uebernehmen", BS_PUSHBUTTON, 402, 372, 100, 26, IDGB_OK);
    gb_control(L"Button", L"Abbrechen", BS_PUSHBUTTON, 510, 372, 100, 26, IDGB_CANCEL);
    g_gb.status = gb_control(L"Static", nullptr, 0, 12, 404, 600, 18, IDGB_STATUS);
    DragAcceptFiles(g_gb.win, TRUE);
    gb_relist();

    EnableWindow(owner, FALSE);
    ShowWindow(g_gb.win, SW_SHOW);
    tooltip_attach(g_gb.win);   // B9
    SetForegroundWindow(g_gb.win);
    MSG m{};
    while (!g_gb.done && GetMessageW(&m, nullptr, 0, 0) > 0) {
        if (help_context_handle_f1(m)) continue;   // B9: eigene Schleife, eigenes F1
        if (!g_gb.win || !IsDialogMessageW(g_gb.win, &m)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }
    if (g_gb.win) DestroyWindow(g_gb.win);
    EnableWindow(owner, TRUE);
    SetForegroundWindow(owner);
    if (g_gb.ok) out_key = g_gb.result;
    return g_gb.ok;
}

// Gemeinsamer Einstieg: Bildsammlungen bekommen den neuen Browser, alles
// andere (Audio) bleibt beim bisherigen ec_browse_asset.
static bool ec_browse_asset_rich(HWND owner, const char* collection, std::string& out_key) {
    if (gb_is_graphic_collection(collection)) return gb_browse_graphic(owner, collection, out_key);
    return ec_browse_asset(owner, collection, out_key);
}
