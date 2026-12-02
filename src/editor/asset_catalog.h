#pragma once
// ============================================================================
//  B7: Grafik-Asset-Browser - Sammlungen, Ordnerstruktur und Importregeln.
//
//  Reine Logik ohne Win32 (CI: tools/tileset_test.cpp). Der Browser erweitert
//  event_asset_browser_win.h: statt einer flachen Dateiliste zeigt er die
//  XP-Grafikordner mit Unterordnern, eine Vorschau und nimmt Dateien per
//  Drag&Drop an. Die Regeln dafür stehen hier, damit sie kopflos prüfbar sind.
//
//  Wichtig: Ein Asset-Schlüssel ist immer relativ zum Projekt und benutzt
//  Slash (wie XP/Engine). Der Import kopiert in den Projektordner, damit das
//  Projekt in sich geschlossen bleibt - nie ein absoluter Pfad in den Daten.
// ============================================================================

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

namespace rune::editor {

// Die XP-Grafiksammlungen in Menü-Reihenfolge. `sub` ist der Projektordner
// mit Slash; die Win32-Schicht wandelt ihn für das Dateisystem.
struct AssetCollection {
    const char* key;      // Schlüssel wie in ec_asset_subdir (RGSS-Namen)
    const char* label;    // Anzeigename im Browser
    const char* sub;      // Projektordner mit Slash
};

inline const std::vector<AssetCollection>& asset_collections() {
    static const std::vector<AssetCollection> liste = {
        { "tilesets",    "Tilesets",     "pictures/tilesets" },
        { "characters",  "Charaktere",   "pictures/characters" },
        { "faces",       "Gesichter",    "pictures/faces" },
        { "pictures",    "Bilder",       "pictures" },
        { "animations",  "Animationen",  "pictures/animations" },
        { "battlers",    "Battler",      "pictures/battlers" },
        { "windowskins", "Fenster",      "pictures/windowskins" },
        { "transitions", "Übergänge",    "pictures/transitions" },
        { "panoramas",   "Panoramen",    "pictures/panoramas" },
        { "fogs",        "Nebel",        "pictures/fogs" },
        { "battlebacks", "Kampfhintergründe", "pictures/battlebacks" },
    };
    return liste;
}

inline const AssetCollection* asset_collection(const std::string& key) {
    for (const AssetCollection& c : asset_collections())
        if (key == c.key) return &c;
    return nullptr;
}

// Bildendungen, die der Browser annimmt (klein geschrieben, ohne Punkt).
inline bool asset_image_extension(const std::string& ext) {
    return ext == "png" || ext == "jpg" || ext == "jpeg" || ext == "bmp" ||
           ext == "tga" || ext == "webp";
}

inline std::string asset_lower(const std::string& text) {
    std::string out = text;
    for (char& c : out)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return out;
}

inline std::string asset_extension(const std::string& filename) {
    const std::size_t dot = filename.find_last_of('.');
    if (dot == std::string::npos || dot + 1 >= filename.size()) return std::string();
    return asset_lower(filename.substr(dot + 1));
}

// Nimmt der Browser diese Datei an? Nur Bilder, keine Ordner, keine
// versteckten Dateien (führender Punkt) und keine Pfadanteile im Namen.
inline bool asset_accepts_file(const std::string& filename) {
    if (filename.empty() || filename.front() == '.') return false;
    if (filename.find('/') != std::string::npos || filename.find('\\') != std::string::npos) return false;
    if (filename.find("..") != std::string::npos) return false;
    return asset_image_extension(asset_extension(filename));
}

// Ein Unterordner-Pfad relativ zum Sammlungsordner: nur einfache Namen,
// getrennt durch Slash. Leer = der Sammlungsordner selbst. Verboten sind
// absolute Pfade, Laufwerke, ".." und leere Segmente - ein Import darf nie
// aus dem Projektordner herauszeigen.
inline bool asset_subpath_valid(const std::string& sub) {
    if (sub.empty()) return true;
    if (sub.front() == '/' || sub.back() == '/') return false;
    if (sub.find('\\') != std::string::npos || sub.find(':') != std::string::npos) return false;
    std::size_t start = 0;
    while (start <= sub.size()) {
        const std::size_t slash = sub.find('/', start);
        const std::string teil = sub.substr(start, slash == std::string::npos ? std::string::npos : slash - start);
        if (teil.empty() || teil == "." || teil == "..") return false;
        if (slash == std::string::npos) break;
        start = slash + 1;
    }
    return true;
}

// Relativer Asset-Schlüssel aus Sammlung, Unterordner und Dateiname.
// Ungültige Eingaben liefern einen leeren Schlüssel (der Aufrufer bricht ab).
inline std::string asset_key(const std::string& collection, const std::string& sub,
                             const std::string& filename) {
    const AssetCollection* c = asset_collection(collection);
    if (!c || !asset_subpath_valid(sub) || !asset_accepts_file(filename)) return std::string();
    std::string key = c->sub;
    if (!sub.empty()) key += "/" + sub;
    return key + "/" + filename;
}

// Dateiname aus einem Schlüssel (für die Liste).
inline std::string asset_filename(const std::string& key) {
    const std::size_t slash = key.find_last_of('/');
    return slash == std::string::npos ? key : key.substr(slash + 1);
}

// Unterordner aus einem Schlüssel relativ zur Sammlung ("" = direkt darin).
inline std::string asset_subdir_of(const std::string& collection, const std::string& key) {
    const AssetCollection* c = asset_collection(collection);
    if (!c) return std::string();
    const std::string prefix = std::string(c->sub) + "/";
    if (key.compare(0, prefix.size(), prefix) != 0) return std::string();
    const std::string rest = key.substr(prefix.size());
    const std::size_t slash = rest.find_last_of('/');
    return slash == std::string::npos ? std::string() : rest.substr(0, slash);
}

// ---- Drag&Drop-Import ------------------------------------------------------

struct AssetImport {
    std::string source;    // vollständiger Quellpfad (nur zur Anzeige/Kopie)
    std::string filename;  // Dateiname ohne Pfad
    std::string key;       // Zielschlüssel im Projekt
    bool accepted = false;
    std::string reason;    // Ablehnungsgrund für die Statuszeile
};

// Eine fallengelassene Datei prüfen. `name` ist der Dateiname (ohne Pfad),
// `sub` der Ziel-Unterordner im Browser. Abgelehnt wird alles, was kein Bild
// ist oder aus dem Projektordner herauszeigen würde.
inline AssetImport asset_import_check(const std::string& collection, const std::string& sub,
                                      const std::string& source, const std::string& name) {
    AssetImport imp;
    imp.source = source;
    imp.filename = name;
    if (!asset_collection(collection)) {
        imp.reason = "Unbekannte Sammlung";
        return imp;
    }
    if (!asset_subpath_valid(sub)) {
        imp.reason = "Ungültiger Unterordner";
        return imp;
    }
    if (!asset_accepts_file(name)) {
        imp.reason = "Nur Bilddateien (png, jpg, jpeg, bmp, tga, webp)";
        return imp;
    }
    imp.key = asset_key(collection, sub, name);
    imp.accepted = !imp.key.empty();
    if (!imp.accepted) imp.reason = "Ziel nicht bestimmbar";
    return imp;
}

// Kollisionsregel beim Import: eine vorhandene Datei wird NIE überschrieben.
// Der Browser schlägt stattdessen einen freien Namen vor (name_2, name_3...).
inline std::string asset_free_name(const std::string& name, const std::vector<std::string>& vorhanden) {
    if (std::find(vorhanden.begin(), vorhanden.end(), name) == vorhanden.end()) return name;
    const std::size_t dot = name.find_last_of('.');
    const std::string basis = dot == std::string::npos ? name : name.substr(0, dot);
    const std::string ext = dot == std::string::npos ? std::string() : name.substr(dot);
    for (int n = 2; n < 10000; ++n) {
        const std::string want = basis + "_" + std::to_string(n) + ext;
        if (std::find(vorhanden.begin(), vorhanden.end(), want) == vorhanden.end()) return want;
    }
    return std::string();
}

// ---- Listenmodell ----------------------------------------------------------

// Eine Ebene höher im Unterordner ("" = Sammlungsordner).
inline std::string asset_parent_subdir(const std::string& sub) {
    const std::size_t slash = sub.find_last_of('/');
    return slash == std::string::npos ? std::string() : sub.substr(0, slash);
}


struct AssetEntry {
    std::string name;      // Dateiname oder Ordnername
    std::string key;       // relativer Schlüssel (bei Ordnern: Unterordnerpfad)
    bool folder = false;
};

// Eine Browserliste: erst die Unterordner (alphabetisch), dann die Bilder
// (alphabetisch, ohne Groß-/Kleinschätzung). ".." steht oben, wenn der Browser
// nicht im Sammlungsordner selbst steht - wie im Dateimanager.
inline std::vector<AssetEntry> asset_list_model(const std::vector<std::string>& folders,
                                                const std::vector<std::string>& files,
                                                const std::string& collection,
                                                const std::string& sub) {
    std::vector<AssetEntry> out;
    if (!sub.empty()) out.push_back(AssetEntry{ "..", asset_parent_subdir(sub), true });
    std::vector<std::string> ordner;
    for (const std::string& f : folders)
        if (!f.empty() && f.front() != '.' && f != "..") ordner.push_back(f);
    std::sort(ordner.begin(), ordner.end(),
              [](const std::string& a, const std::string& b) { return asset_lower(a) < asset_lower(b); });
    for (const std::string& f : ordner)
        out.push_back(AssetEntry{ f, sub.empty() ? f : sub + "/" + f, true });
    std::vector<std::string> bilder;
    for (const std::string& f : files)
        if (asset_accepts_file(f)) bilder.push_back(f);
    std::sort(bilder.begin(), bilder.end(),
              [](const std::string& a, const std::string& b) { return asset_lower(a) < asset_lower(b); });
    for (const std::string& f : bilder)
        out.push_back(AssetEntry{ f, asset_key(collection, sub, f), false });
    return out;
}

// Vorschau-Seite: ein Bild wird passend in die Fläche skaliert, ohne es zu
// verzerren. Ergebnis ist die Kantenlänge in Pixeln (mindestens 1).
inline int asset_preview_size(int image_w, int image_h, int view_w, int view_h) {
    if (image_w <= 0 || image_h <= 0 || view_w <= 0 || view_h <= 0) return 0;
    // Ganzzahlige Verkleinerung bevorzugen, damit Kacheln knackig bleiben.
    int scale = 1;
    while (image_w * (scale + 1) <= view_w && image_h * (scale + 1) <= view_h) ++scale;
    if (image_w * scale <= view_w && image_h * scale <= view_h) return scale;
    return 0;   // passt nicht einmal unskaliert: die Schicht verkleinert selbst
}

} // namespace rune::editor
