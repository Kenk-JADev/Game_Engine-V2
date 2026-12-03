#pragma once
// ============================================================================
//  B9: Tooltips an den Controls des Editors.
//
//  Die Werkzeugleiste brachte ihre Texte schon mit (TBSTYLE_TOOLTIPS). Für die
//  übrigen Fenster fehlte das: wer nicht wusste, was "Anzahl ändern" oder
//  "Terrain-Tag" tut, musste raten oder die Hilfe durchsuchen.
//
//  Ein Tooltip-Control je Fenster, Texte aus tooltip_catalog.h. TTF_SUBCLASS
//  heißt: das Control meldet seine Mausnachrichten selbst weiter - keine der
//  vielen Nachrichtenschleifen muss dafür etwas tun.
//
//  Eingebunden in editor_main.cpp INNERHALB von namespace rune::editor, nach
//  ui_px/utf8_to_wide. Portabel: tooltip_catalog.h (Dateiebene).
// ============================================================================

static void tooltip_apply_dpi(HWND tip, unsigned dpi) {
    if (!tip) return;
    dpi = main_layout_dpi(dpi ? dpi : ui_dpi());
    SendMessageW(tip, TTM_SETMAXTIPWIDTH, 0,
                 static_cast<LPARAM>(dialog_scale(TOOLTIP_MAX_WIDTH, dpi)));
}

static HWND tooltip_host_create(HWND parent, unsigned dpi) {
    HWND tip = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, nullptr,
                               WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX,
                               CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,
                               parent, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!tip) return nullptr;
    // Umbruch statt einer endlos langen Zeile; Breite folgt der DPI.
    tooltip_apply_dpi(tip, dpi);
    SendMessageW(tip, TTM_SETDELAYTIME, TTDT_INITIAL, TOOLTIP_INITIAL_MS);
    SendMessageW(tip, TTM_SETDELAYTIME, TTDT_AUTOPOP, TOOLTIP_AUTOPOP_MS);
    SendMessageW(tip, TTM_SETDELAYTIME, TTDT_RESHOW, TOOLTIP_RESHOW_MS);
    SetWindowPos(tip, HWND_TOPMOST, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    SetPropW(GetAncestor(parent, GA_ROOT) ? GetAncestor(parent, GA_ROOT) : parent,
             L"RuneEditorTooltip", reinterpret_cast<HANDLE>(tip));
    return tip;
}

static void tooltip_update_dpi(HWND win, unsigned dpi) {
    if (!win) return;
    HWND root = GetAncestor(win, GA_ROOT);
    if (!root) root = win;
    HWND tip = reinterpret_cast<HWND>(GetPropW(root, L"RuneEditorTooltip"));
    if (tip && IsWindow(tip)) tooltip_apply_dpi(tip, dpi);
}

// Das Tooltip-Control kopiert den Text (kein LPSTR_TEXTCALLBACK) - der
// lokale Puffer darf danach verschwinden.
static void tooltip_add(HWND tip, HWND control, const char* text) {
    if (!tip || !control || !text || !*text) return;
    const std::wstring wide = utf8_to_wide(text);
    TOOLINFOW info{};
    info.cbSize = sizeof(info);
    info.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
    info.hwnd = control;
    info.uId = reinterpret_cast<UINT_PTR>(control);
    info.lpszText = const_cast<wchar_t*>(wide.c_str());
    SendMessageW(tip, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&info));
}

struct TooltipAttach {
    HWND tip = nullptr;
    unsigned dpi = 96;
    std::string window_class;   // Kennungen gelten nur in diesem Fenster
};

static BOOL CALLBACK tooltip_attach_child(HWND child, LPARAM param) {
    TooltipAttach* ctx = reinterpret_cast<TooltipAttach*>(param);
    if (!ctx || !child) return TRUE;
    const char* text = tooltip_text(ctx->window_class,
                                    static_cast<int>(GetDlgCtrlID(child)));
    if (!text) return TRUE;                       // unbekannt: kein Ratespiel
    if (!ctx->tip) ctx->tip = tooltip_host_create(GetAncestor(child, GA_ROOT), ctx->dpi);
    if (!ctx->tip) return FALSE;                  // kein Speicher: nichts tun
    tooltip_add(ctx->tip, child, text);
    return TRUE;
}

// Hängt die bekannten Texte an alle Nachkommen des Fensters - auch an die in
// den Scroll-Panels, darum EnumChildWindows statt nur direkte Kinder.
// Einmal je Fenster aufrufen, nachdem die Controls stehen. Die Klasse des
// Fensters entscheidet, welche Texte gelten (8401 heißt im Platzier-Dialog
// etwas anderes als im Asset-Browser).
static void tooltip_attach(HWND win, unsigned dpi = 0) {
    if (!win) return;
    wchar_t name[128] = {};
    if (GetClassNameW(win, name, 127) <= 0) return;
    TooltipAttach ctx;
    ctx.dpi = main_layout_dpi(dpi ? dpi : ui_dpi());
    ctx.window_class = wide_to_utf8(std::wstring(name));
    EnumChildWindows(win, tooltip_attach_child, reinterpret_cast<LPARAM>(&ctx));
}
