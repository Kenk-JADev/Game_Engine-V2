#pragma once
// ============================================================================
//  B9: Schnappschuss eines Editor-Dokuments mit Nebenständen.
//
//  Undo/Redo in F9 und F11 braucht mehr als "das JSON": die Datenbank hält die
//  999 Schalter- und Variablen-Namen in eigenen Registern, die erst beim
//  Speichern ins JSON wandern. Ein Schnappschuss nur der Wurzel würde beim
//  Rückgängig die Namen verlieren.
//
//  Dieser Kern packt Hauptdokument + benannte Nebenteile in EINEN Text und
//  liest ihn wieder auseinander. Das Hauptdokument bleibt dabei unverändert
//  (die Nebenteile werden nicht hineingemischt) - sonst würde ein Undo Felder
//  ergänzen, die der Nutzer nie angelegt hat.
//
//  Format (bewusst einfach und versioniert):
//    {"rune_undo":1,"main":{...},"parts":{"switches":[...],"variables":[...]}}
//
//  Kopflos geprüft in tools/document_snapshot_test.cpp.
// ============================================================================

#include <string>
#include <utility>
#include <vector>

#include "editor/json.h"

namespace rune::editor {

constexpr int DOCUMENT_SNAPSHOT_VERSION = 1;
constexpr const char* DOCUMENT_SNAPSHOT_KEY = "rune_undo";

struct DocumentPart {
    std::string key;
    JsonValue value;
};

inline std::string document_snapshot_write(const JsonValue& main,
                                           const std::vector<DocumentPart>& parts) {
    JsonValue wrapper = JsonValue::make_obj();
    wrapper.set(DOCUMENT_SNAPSHOT_KEY, JsonValue::make_num(DOCUMENT_SNAPSHOT_VERSION, true));
    wrapper.set("main", main);
    JsonValue teile = JsonValue::make_obj();
    for (const DocumentPart& part : parts) teile.set(part.key, part.value);
    wrapper.set("parts", std::move(teile));
    return json_write(wrapper);
}

// `parts` gibt die Reihenfolge vor, in der die Nebenteile zurückkommen.
// Ein fehlender Teil wird als null geliefert (der Aufrufer entscheidet, was
// das für ihn bedeutet - meist "leer"). Falsches Format => false, nichts wird
// überschrieben.
inline bool document_snapshot_read(const std::string& text, JsonValue& main,
                                   const std::vector<std::string>& keys,
                                   std::vector<JsonValue>& parts) {
    JsonValue wrapper;
    try {
        wrapper = json_parse(text);
    } catch (const std::exception&) {
        return false;
    }
    if (!wrapper.is_obj()) return false;
    const JsonValue* version = wrapper.find(DOCUMENT_SNAPSHOT_KEY);
    if (!version || !version->is_num() ||
        version->number() != static_cast<double>(DOCUMENT_SNAPSHOT_VERSION)) return false;
    const JsonValue* haupt = wrapper.find("main");
    if (!haupt || !haupt->is_obj()) return false;
    const JsonValue* teile = wrapper.find("parts");
    std::vector<JsonValue> gelesen;
    gelesen.reserve(keys.size());
    for (const std::string& key : keys) {
        const JsonValue* teil = teile && teile->is_obj() ? teile->find(key) : nullptr;
        gelesen.push_back(teil ? *teil : JsonValue{});
    }
    main = *haupt;
    parts = std::move(gelesen);
    return true;
}

// Bequeme Variante ohne Nebenteile (F11: nur scripts.json).
inline std::string document_snapshot_write(const JsonValue& main) {
    return document_snapshot_write(main, {});
}

inline bool document_snapshot_read(const std::string& text, JsonValue& main) {
    std::vector<JsonValue> teile;
    return document_snapshot_read(text, main, {}, teile);
}

} // namespace rune::editor
