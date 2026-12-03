// ============================================================================
//  B9: Dokument-Schnappschuss mit Nebenteilen (editor/document_snapshot.h).
//
//  Kopflos:
//    g++ -std=c++20 -O1 -Wall -Wextra -Werror -Wno-unused-parameter
//        -Isrc src/editor/json.cpp tools/document_snapshot_test.cpp -o ds_test
//    ./ds_test
//  Exit-Code 0 = alles grün.
// ============================================================================

#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "editor/document_snapshot.h"
#include "editor/undo_history.h"

using namespace rune::editor;

static int checks = 0, failures = 0;
static void check(const char* name, bool ok) {
    ++checks;
    if (!ok) ++failures;
    std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", name);
}

static JsonValue obj(const char* text) { return json_parse(text); }

// json_write formatiert mit Einrückung - Vergleiche laufen deshalb über den
// wieder gelesenen Baum, nicht über Rohtext.
static bool same(const JsonValue& wert, const char* erwartet) {
    return json_write(wert) == json_write(obj(erwartet));
}

static std::string read_text(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return std::string();
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

// Rumpf einer Funktion bis zur nächsten Definition auf Spalte 0. Grob, aber
// für den Vertrag genug: wir prüfen, ob der Aufruf überhaupt vorkommt.
static std::string function_body(const std::string& source, const std::string& kopf) {
    const std::size_t start = source.find(kopf);
    if (start == std::string::npos) return std::string();
    const std::size_t next = source.find("\n}\n", start);
    return next == std::string::npos ? source.substr(start) : source.substr(start, next - start);
}

int main(int argc, char** argv) {
    const std::string root = argc > 1 ? argv[1] : ".";
    std::printf("== Packen und Lesen ==\n");
    check("Hauptdokument kommt unverändert zurück",
          [] {
              const JsonValue main = obj(R"({"name":"Welt","gold":100})");
              JsonValue back;
              const bool ok = document_snapshot_read(document_snapshot_write(main), back);
              return ok && json_write(back) == json_write(main);
          }());
    check("Nebenteile kommen in der verlangten Reihenfolge zurück",
          [] {
              const JsonValue main = obj(R"({"gold":100})");
              std::vector<DocumentPart> parts;
              parts.push_back({"switches", obj(R"(["","Tür auf"])")});
              parts.push_back({"variables", obj(R"(["","Gold"])")});
              JsonValue back;
              std::vector<JsonValue> gelesen;
              const bool ok = document_snapshot_read(document_snapshot_write(main, parts), back,
                                                     {"variables", "switches"}, gelesen);
              return ok && gelesen.size() == 2 &&
                     same(gelesen[0], R"(["","Gold"])") &&
                     same(gelesen[1], R"(["","Tür auf"])");
          }());
    check("Nebenteile werden NICHT ins Hauptdokument gemischt",
          [] {
              const JsonValue main = obj(R"({"gold":100})");
              std::vector<DocumentPart> parts;
              parts.push_back({"switches", obj(R"(["","Tür auf"])")});
              JsonValue back;
              std::vector<JsonValue> gelesen;
              document_snapshot_read(document_snapshot_write(main, parts), back,
                                     {"switches"}, gelesen);
              return back.find("switches") == nullptr && back.find("gold") != nullptr &&
                     gelesen.size() == 1 && same(gelesen[0], R"(["","Tür auf"])");
          }());
    check("fehlender Nebenteil wird null, nicht erfunden",
          [] {
              const JsonValue main = obj(R"({"gold":1})");
              JsonValue back;
              std::vector<JsonValue> gelesen;
              const bool ok = document_snapshot_read(document_snapshot_write(main), back,
                                                     {"switches"}, gelesen);
              return ok && gelesen.size() == 1 && gelesen[0].is_null();
          }());
    check("leere Nebenteilliste ist erlaubt",
          [] {
              const JsonValue main = obj(R"({})");
              JsonValue back;
              std::vector<JsonValue> gelesen;
              return document_snapshot_read(document_snapshot_write(main), back, {}, gelesen) &&
                     gelesen.empty();
          }());

    std::printf("== Ungültiges wird abgewiesen ==\n");
    check("kaputtes JSON, FremdfORMAT und falsche Version schlagen fehl",
          [] {
              JsonValue back = obj(R"({"bleibt":1})");
              std::vector<JsonValue> gelesen;
              const bool a = !document_snapshot_read("{kaputt", back, {}, gelesen);
              const bool b = !document_snapshot_read(R"({"main":{}})", back, {}, gelesen);
              const bool c = !document_snapshot_read(
                  R"({"rune_undo":2,"main":{}})", back, {}, gelesen);
              const bool d = !document_snapshot_read(R"({"rune_undo":1,"main":5})", back, {}, gelesen);
              // Nichts wurde überschrieben.
              return a && b && c && d && back.find("bleibt") != nullptr;
          }());
    check("ein Wrapper ohne main ist ungültig",
          [] {
              JsonValue back;
              return !document_snapshot_read(R"({"rune_undo":1,"parts":{}})", back);
          }());
    check("Text statt Objekt ist ungültig",
          [] {
              JsonValue back;
              std::vector<JsonValue> gelesen;
              return !document_snapshot_read(R"("nur Text")", back, {}, gelesen) &&
                     !document_snapshot_read("[]", back, {}, gelesen);
          }());

    std::printf("== Zusammenspiel mit dem Verlauf ==\n");
    check("Schnappschuss mit Nebenteilen übersteht Undo und Redo",
          [] {
              const JsonValue alt = obj(R"({"gold":100})");
              const JsonValue neu = obj(R"({"gold":250})");
              std::vector<DocumentPart> alt_teile;
              alt_teile.push_back({"switches", obj(R"(["","Tür auf"])")});
              std::vector<DocumentPart> neu_teile;
              neu_teile.push_back({"switches", obj(R"(["","Tür zu"])")});

              UndoHistory verlauf;
              undo_history_push(verlauf, "Startgold geändert",
                                document_snapshot_write(alt, alt_teile));
              std::string text, label;
              if (!undo_history_undo(verlauf, document_snapshot_write(neu, neu_teile), text, label))
                  return false;
              JsonValue zurueck;
              std::vector<JsonValue> teile;
              if (!document_snapshot_read(text, zurueck, {"switches"}, teile)) return false;
              const bool hin = label == "Startgold geändert" &&
                               zurueck.find("gold")->number() == 100.0 &&
                               same(teile[0], R"(["","Tür auf"])");
              if (!undo_history_redo(verlauf, text, text, label)) return false;
              JsonValue wieder;
              std::vector<JsonValue> wieder_teile;
              if (!document_snapshot_read(text, wieder, {"switches"}, wieder_teile)) return false;
              return hin && wieder.find("gold")->number() == 250.0 &&
                     same(wieder_teile[0], R"(["","Tür zu"])");
          }());
    check("zwei gleiche Schnappschüsse erzeugen keinen Schritt",
          [] {
              const JsonValue main = obj(R"({"gold":1})");
              UndoHistory verlauf;
              undo_history_push(verlauf, "Eins", document_snapshot_write(main));
              return !undo_history_push(verlauf, "Zwei", document_snapshot_write(main)) &&
                     verlauf.undo.size() == 1;
          }());
    check("Unicode und Leerzeichen bleiben exakt",
          [] {
              const JsonValue main = obj(R"({"name":"Böse  Wölfe","ort":" Höhle "})");
              JsonValue back;
              return document_snapshot_read(document_snapshot_write(main), back) &&
                     back.find("name")->str == "Böse  Wölfe" &&
                     back.find("ort")->str == " Höhle ";
          }());

    std::printf("== Vertrag: F9 und F11 sichern wirklich jeden Eingriff ==\n");
    const std::string editor = read_text(root + "/src/editor/editor_main.cpp");
    const std::string scripts = read_text(root + "/src/editor/script_dialog_win.h");
    check("Quellen wurden gelesen", editor.size() > 100000 && scripts.size() > 10000);
    check("Datenbank: jede ändernde Funktion legt einen Schnappschuss ab",
          [&] {
              const char* koepfe[] = {"bool db_apply(", "void db_add()", "void db_delete()",
                                      "void db_copy()", "void db_change_maximum()"};
              for (const char* kopf : koepfe) {
                  const std::string rumpf = function_body(editor, kopf);
                  if (rumpf.empty() || rumpf.find("db_push_undo(") == std::string::npos) {
                      std::printf("      ohne Schnappschuss: %s\n", kopf);
                      return false;
                  }
              }
              return true;
          }());
    check("Datenbank: der Schnappschuss hält Schalter und Variablen",
          editor.find("parts.push_back({\"switches\", g_db.switches.to_json()})") != std::string::npos &&
          editor.find("parts.push_back({\"variables\", g_db.variables.to_json()})") != std::string::npos);
    check("Datenbank: Strg+Z/Y ist in der Nachrichtenschleife verdrahtet",
          editor.find("db_undo_action()") != std::string::npos &&
          editor.find("db_redo_action()") != std::string::npos);
    check("Datenbank: Laden leert den Verlauf",
          function_body(editor, "bool db_load(").find("undo_history_clear(g_db.undo)") != std::string::npos ||
          editor.find("undo_history_clear(g_db.undo)") != std::string::npos);
    check("Scripts: jede Listen-Operation legt einen Schnappschuss ab",
          [&] {
              const char* koepfe[] = {"void sc_add()", "void sc_delete()", "void sc_paste()",
                                      "void sc_duplicate()", "void sc_move_to("};
              for (const char* kopf : koepfe) {
                  const std::string rumpf = function_body(scripts, kopf);
                  if (rumpf.empty() || rumpf.find("sc_push_undo(") == std::string::npos) {
                      std::printf("      ohne Schnappschuss: %s\n", kopf);
                      return false;
                  }
              }
              return true;
          }());
    check("Scripts: Strg+Z/Y ist verdrahtet und schont das Codefeld",
          editor.find("sc_undo_action()") != std::string::npos &&
          editor.find("sc_redo_action()") != std::string::npos &&
          editor.find("msg.hwnd != g_sc.code") != std::string::npos);
    check("Scripts: Laden leert den Verlauf",
          scripts.find("undo_history_clear(g_sc.undo)") != std::string::npos);

    std::printf("DOKUMENT-SCHNAPPSCHUSS: %d Prüfungen, %d Fehler\n", checks, failures);
    return failures ? 1 : 0;
}
