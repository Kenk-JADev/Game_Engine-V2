#pragma once
// Etappe 49: Playtest-Wächter (portabel, ohne Win32).
//
// Solange ein Playtest-Prozess (Rune3D.exe) läuft, ist der Editor gesperrt:
// ein eigenes Fenster zeigt "Playtest läuft", und erst wenn der Prozess endet
// (oder der Nutzer "Playtest beenden" drückt) wird der Editor wieder frei.
// Dieser Header hält die reine Zustands-/Textlogik, damit sie kopflos testbar
// ist; die Fenster- und Prozessführung liegt in editor_main.cpp.
#include <string>

namespace rune::editor {

// Ein laufender Playtest sperrt den Editor und weist jeden weiteren Start ab,
// bis finish() den Lauf beendet hat. So kann F4 nicht zwei Spiele öffnen.
class PlaytestGuard {
public:
    bool start() {
        if (running_) return false;
        running_ = true;
        return true;
    }
    void finish() { running_ = false; }
    bool running() const { return running_; }
    // Der Editor darf nur bedient werden, wenn kein Playtest läuft.
    bool editor_locked() const { return running_; }

private:
    bool running_ = false;
};

// Laufzeit als m:ss - Minuten ohne Obergrenze, Sekunden immer zweistellig.
// Negative Werte (sollte nicht vorkommen) werden als 0 angezeigt.
inline std::string playtest_elapsed_text(long long seconds) {
    if (seconds < 0) seconds = 0;
    const long long minutes = seconds / 60;
    const long long secs = seconds % 60;
    std::string out = std::to_string(minutes);
    out += ':';
    if (secs < 10) out += '0';
    out += std::to_string(secs);
    return out;
}

// Eine leere Karten-ID bedeutet: keine Karte gewählt, Projekt-Start verwenden
// (wie beim Start ohne Auswahl). Das Fenster benennt das ausdrücklich.
inline std::string playtest_map_label(const std::string& map) {
    return map.empty() ? "Projekt-Startkarte" : map;
}

} // namespace rune::editor
