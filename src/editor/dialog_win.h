#pragma once
// ============================================================================
//  Win32-Dünnschicht für die B8/B9-Dialoge.
//
//  Die portablen Maße/Formeln stehen in dialog_layout.h. Hier liegt nur, was
//  echte Fenster braucht: Außenmaße aus Clientmaßen, proportionale Skalierung
//  der direkten Kinder beim DPI-Wechsel und der Fonttausch.
//
//  Eingebunden in editor_main.cpp INNERHALB von namespace rune::editor, nach
//  ui_px/ui_dialog_font und dem Include von dialog_layout.h auf Dateiebene.
//  Öffnet selbst keinen Namespace und bindet keinen System-Header ein.
// ============================================================================

static void dialog_client_to_outer(DWORD style, DWORD ex_style, unsigned dpi,
                                   int client_width, int client_height,
                                   int& outer_width, int& outer_height) {
    dpi = main_layout_dpi(dpi);
    RECT frame{0, 0, 0, 0};
    if (!AdjustWindowRectExForDpi(&frame, style, FALSE, ex_style, dpi))
        AdjustWindowRectEx(&frame, style, FALSE, ex_style);
    const DialogOuterSize size = dialog_outer_size(
        client_width, client_height,
        static_cast<int>(frame.right - frame.left),
        static_cast<int>(frame.bottom - frame.top));
    outer_width = size.width;
    outer_height = size.height;
}

struct DialogFontCtx {
    HFONT font = nullptr;
    int row_height = 0;
};

static bool dialog_is_listbox(HWND child) {
    wchar_t name[32] = {};
    if (GetClassNameW(child, name, 31) != 7) return false;
    const wchar_t want[] = L"ListBox";
    for (int i = 0; i < 7; ++i)
        if (name[i] != want[i]) return false;
    return name[7] == L'\0';
}

static BOOL CALLBACK dialog_font_child_proc(HWND child, LPARAM param) {
    const DialogFontCtx* ctx = reinterpret_cast<const DialogFontCtx*>(param);
    if (!ctx) return TRUE;
    SendMessageW(child, WM_SETFONT, reinterpret_cast<WPARAM>(ctx->font), TRUE);
    // WM_SETFONT ändert nicht die Zeilenhöhe einer ListBox: ohne Nachsetzen
    // werden die Labels bei höherer DPI oben abgeschnitten.
    if (ctx->row_height > 0 && dialog_is_listbox(child))
        SendMessageW(child, LB_SETITEMHEIGHT, 0, static_cast<LPARAM>(ctx->row_height));
    return TRUE;
}

// Tauscht den Dialogfont. `slot` gehört dem Dialog und wird beim Schließen
// freigegeben; der globale ui_dialog_font() bleibt unberührt.
static void dialog_set_fonts(HWND parent, unsigned dpi, HFONT& slot) {
    if (!parent) return;
    dpi = main_layout_dpi(dpi);
    if (HFONT next = event_view_make_font(dpi)) {
        int row_height = dialog_scale(20, dpi);
        if (HDC dc = GetDC(parent)) {
            HGDIOBJ old_font = SelectObject(dc, next);
            TEXTMETRICW metric{};
            if (GetTextMetricsW(dc, &metric) && metric.tmHeight > 0)
                row_height = static_cast<int>(metric.tmHeight) + dialog_scale(2, dpi);
            if (old_font) SelectObject(dc, old_font);
            ReleaseDC(parent, dc);
        }
        DialogFontCtx ctx{next, row_height};
        const HFONT old = slot;
        slot = next;
        EnumChildWindows(parent, dialog_font_child_proc, reinterpret_cast<LPARAM>(&ctx));
        if (old) DeleteObject(old);
    }
}

// Skaliert die direkten Kinder proportional vom alten auf den neuen DPI-Wert.
// Nur direkte Kinder: Combo-Boxen legen interne Edit-/Listenfenster an, die
// nicht mitbewegt werden dürfen.
static void dialog_rescale_children(HWND parent, unsigned old_dpi, unsigned new_dpi) {
    if (!parent) return;
    old_dpi = main_layout_dpi(old_dpi);
    new_dpi = main_layout_dpi(new_dpi);
    if (old_dpi == new_dpi) return;
    std::vector<HWND> children;
    for (HWND child = GetWindow(parent, GW_CHILD); child;
         child = GetWindow(child, GW_HWNDNEXT))
        children.push_back(child);
    for (HWND child : children) {
        RECT rc{};
        if (!GetWindowRect(child, &rc)) continue;
        POINT origin{rc.left, rc.top};
        if (!ScreenToClient(parent, &origin)) continue;
        const DialogRect target = dialog_rect_scale(
            DialogRect{origin.x, origin.y,
                       static_cast<int>(rc.right - rc.left),
                       static_cast<int>(rc.bottom - rc.top)},
            old_dpi, new_dpi);
        MoveWindow(child, target.x, target.y, target.w, target.h, TRUE);
    }
}

// Übernimmt das von Windows vorgeschlagene Fensterrechteck, begrenzt auf die
// Arbeitsfläche. So bleibt der Dialog nach einem Monitorwechsel sichtbar.
static void dialog_apply_suggested(HWND h, LPARAM lp) {
    if (!h || !lp) return;
    const RECT* suggested = reinterpret_cast<const RECT*>(lp);
    EventLayoutRect target = event_view_rect(*suggested), work{};
    if (event_view_work_area(h, suggested, work))
        target = event_layout_fit(work, target);
    SetWindowPos(h, nullptr, target.left, target.top,
                 target.right - target.left, target.bottom - target.top,
                 SWP_NOZORDER | SWP_NOACTIVATE);
}

// Gemeinsamer Ablauf der festen Dialoge: Kinder skalieren, Font tauschen,
// vorgeschlagenes Fensterrechteck übernehmen.
static void dialog_dpi_changed(HWND h, WPARAM wp, LPARAM lp,
                               unsigned& dpi, HFONT& font) {
    const unsigned next = main_layout_dpi(LOWORD(wp));
    dialog_rescale_children(h, dpi, next);
    dpi = next;
    dialog_set_fonts(h, next, font);
    dialog_apply_suggested(h, lp);
}
