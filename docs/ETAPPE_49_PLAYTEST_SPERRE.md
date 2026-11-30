# Etappe 49: Playtest-Sperre — Editorfenster „Playtest läuft"

**Auftrag:** Beim Playtest soll ein Editorfenster erscheinen, das „Playtest
läuft" anzeigt, und der Editor darf nicht bedienbar sein, solange der Playtest
läuft.

**Vorher:** `start_playtest()` (F4 / Werkzeugleiste) hat die Karte gespeichert,
`Rune3D.exe` als eigenen Prozess gestartet und die Prozess-Handles sofort
geschlossen. Der Editor blieb voll bedienbar — man konnte weiterspeichern,
während das Spiel lief, und es gab keine Anzeige, dass ein Playtest läuft.

**Jetzt:** Solange der Spielprozess läuft, zeigt ein eigenes Fenster
**„Playtest läuft"** den Stand, und der Editor ist gesperrt. Erst wenn der
Prozess endet — oder der Nutzer **„Playtest beenden"** drückt — wird der Editor
wieder freigegeben.

## Umsetzung

### Portable Zustandslogik (`src/editor/playtest_guard.h`)
- `PlaytestGuard`: `start()` weist einen Doppelstart ab, `finish()` gibt den
  Lauf frei, `running()` / `editor_locked()` bilden die Sperre ab.
- `playtest_elapsed_text(sekunden)` → `m:ss` (Minuten ohne Obergrenze).
- `playtest_map_label(map)` → leere Karten-ID wird als „Projekt-Startkarte"
  benannt (wie beim Start ohne Auswahl).
- Kopflos getestet: `tools/playtest_guard_test.cpp` (**27 Prüfungen, 0 Fehler**).

### Fenster- und Prozessführung (`src/editor/editor_main.cpp`)
- `open_playtest_window(process, projekt, map)` übernimmt das Prozess-Handle,
  sperrt das Hauptfenster **und alle offenen moduslosen Editorfenster** (gleiche
  Fenster-Sammelroutine wie die Daten-Rückfrage) und erzeugt das Sperrfenster
  `RuneEditorPlaytestDlg` mit Titel „Playtest läuft": Hinweis, Projekt, Karte,
  Laufzeit, Sperr-Hinweis und Schaltfläche „Playtest beenden".
- Ein Timer (250 ms) beobachtet den Prozess (`WaitForSingleObject(..., 0)`) und
  aktualisiert die Laufzeit. Endet der Prozess, räumt `playtest_finish()` auf:
  Handle schließen, Fenster zerstören, alle zuvor aktiven Fenster entsperren,
  Hauptfenster nach vorn holen, Exit-Code ins Log.
- „Playtest beenden" (`playtest_stop`) beendet den Spielprozess hart
  (`TerminateProcess`) und gibt den Editor sofort frei. Schließen (X) wirkt wie
  „Beenden", damit der Editor nicht gesperrt bleibt.
- `start_playtest()` startet keinen zweiten Playtest: läuft bereits einer, wird
  nur dessen Fenster nach vorn geholt. Schlägt die Fenster-Erzeugung fehl,
  bleibt der Editor bedienbar und das Spiel läuft unbetreut weiter (Handle wird
  geschlossen).
- Kamera (`update_camera`) und Tastenkürzel (`handle_shortcuts`) sind während
  des Playtests zusätzlich abgeschaltet. `WM_CLOSE`/`WM_DESTROY` des
  Hauptfensters beenden einen laufenden Playtest, damit kein Spielprozess ohne
  betreuenden Editor zurückbleibt.

## Tests

- **Kopflos:** `playtest_guard_test` 27/0 (Sperre, Doppelstart, Laufzeit,
  Karten-Label). Bestehend grün: json 1121/0, catalog 32/0, settings 29/0,
  prepare48 65/0, editor_workflow 67/0.
- **Windows-UI-Smoke** (`tools/editor_ui_smoke.cpp`, echter Editor + WARP in
  isolierter Kopie): neuer Ablauf `test_playtest_lock` — F4 startet das Spiel,
  das Fenster „Playtest läuft" erscheint, das Hauptfenster ist gesperrt,
  „Playtest beenden" ist vorhanden; nach dem Klick schließt das Fenster, der
  Editor ist wieder bedienbar und der `Rune3D.exe`-Kindprozess ist beendet
  (Toolhelp-Prüfung). Läuft im Windows-CI-Job via `windows_runtime_smoke.ps1
  -RequireUiTest`.
- **Cross-Compile:** `editor_main.cpp` und `editor_ui_smoke.cpp` mit
  `zig c++ -target x86_64-windows-gnu` EXIT 0 (nur die bekannte Alt-Warnung).
- **CI:** neuer cpp-logik-Schritt „Playtest-Wächter portabel prüfen (Etappe 49)".
  **CI grün:** Lauf
  [46377476554](https://github.com/Kenk-JADev/Game_Engine-V2/actions/runs/46377476554)
  (`d80a47a`), alle vier Jobs (Hygiene, C++-Logik, Windows-Build inkl. UI-Smoke,
  Ruby-Engine 62 OK/0/1).

**Grenze:** CI-Grün ersetzt keinen interaktiven Windows-/DPI-/Hardware-GPU-Test.
Der UI-Smoke prüft synthetische Win32-Nachrichten, keine physische Maus.
