#pragma once
// ============================================================================
//  A8 / Stufe S5: Graphics.freeze/transition — portable Zustandsmaschine.
//
//  RGSS-Vertrag: freeze friert das zuletzt gezeigte Bild ein; transition
//  blendet es über `frames` Frames hinweg zum neuen Bild aus. Die zeitliche
//  Logik (Frame-Zähler, Overlay-Deckkraft) liegt hier portabel und ist kopflos
//  geprüft (tools/json_test.cpp). Das eigentliche Einfrieren (Frame-Snapshot)
//  und das Mischen erledigt der Renderer (D3D11); ohne Renderer sind die
//  Ruby-Aufrufe stille Zustandsmerker.
// ============================================================================

namespace rune::gfx {

struct FrameTransition {
    int total = 0;       // Gesamtdauer in Frames (0 = keine Überblendung)
    int remaining = 0;   // verbleibende Frames
    bool frozen = false; // freeze angefordert, noch keine transition

    // Deckkraft des eingefrorenen Overlays in diesem Frame: 1 = ganz das alte
    // Bild, gegen 0 = das neue Bild scheint durch. Außerhalb einer transition 0.
    float overlay_alpha() const {
        if (total <= 0 || remaining <= 0) return 0.0f;
        const float a = static_cast<float>(remaining) / static_cast<float>(total);
        return a < 0.0f ? 0.0f : (a > 1.0f ? 1.0f : a);
    }

    bool active() const { return total > 0 && remaining > 0; }

    // freeze: das nächste Bild wird eingefroren (Snapshot übernimmt der Renderer).
    void freeze() { frozen = true; }

    // transition: Überblendung über `frames` Frames starten. <= 0 sofort fertig.
    // Liefert die tatsächlich gesetzte Dauer (RGSS gibt die Frames zurück).
    int transition(int frames) {
        frozen = false;
        total = frames > 0 ? frames : 0;
        remaining = total;
        return total;
    }

    // Ein Frame vergeht: die Deckkraft sinkt, bis die Überblendung endet.
    void advance() {
        if (remaining > 0) --remaining;
        if (remaining <= 0) { total = 0; remaining = 0; }
    }

    void reset() { total = 0; remaining = 0; frozen = false; }
};

} // namespace rune::gfx
