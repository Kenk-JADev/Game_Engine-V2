#pragma once
// ============================================================================
//  B8: Ringpuffer der letzten Logzeilen für die Editor-Logansicht.
//
//  Reine C++-Logik ohne Win32, damit CI sie kopflos prüfen kann
//  (`tools/log_buffer_test.cpp`). `core/log.cpp` speist den Puffer bei jeder
//  Logzeile; die Editor-Logansicht liest ihn mit einem Schwere-Filter
//  (0 = alle, 1 = Warnungen + Fehler, 2 = nur Fehler). Der Puffer ist
//  thread-sicher (Logzeilen dürfen aus beliebigen Threads kommen) und begrenzt:
//  die ältesten Zeilen fallen heraus, sobald die Kapazität überschritten wird.
// ============================================================================

#include <cstddef>
#include <mutex>
#include <string>
#include <vector>

namespace rune::core {

class LogBuffer {
public:
    explicit LogBuffer(std::size_t kapazitaet = 500)
        : kapazitaet_(kapazitaet == 0 ? 1 : kapazitaet) {}

    // Eine Zeile ablegen. Die Schwere wird auf 0..2 geklemmt (INFO/WARN/ERROR).
    void push(int schwere, const std::string& zeile) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (schwere < 0) schwere = 0;
        if (schwere > 2) schwere = 2;
        eintraege_.push_back({schwere, zeile});
        if (eintraege_.size() > kapazitaet_)
            eintraege_.erase(eintraege_.begin(),
                             eintraege_.begin() + static_cast<std::ptrdiff_t>(eintraege_.size() - kapazitaet_));
    }

    // Zeilen mit Schwere >= min_schwere, in Eingangsreihenfolge (älteste zuerst).
    std::vector<std::string> zeilen(int min_schwere = 0) const {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<std::string> out;
        for (const Eintrag& e : eintraege_)
            if (e.schwere >= min_schwere) out.push_back(e.zeile);
        return out;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return eintraege_.size();
    }

    void clear() {
        std::lock_guard<std::mutex> lock(mutex_);
        eintraege_.clear();
    }

private:
    struct Eintrag { int schwere; std::string zeile; };
    std::size_t kapazitaet_;
    std::vector<Eintrag> eintraege_;
    mutable std::mutex mutex_;
};

} // namespace rune::core
