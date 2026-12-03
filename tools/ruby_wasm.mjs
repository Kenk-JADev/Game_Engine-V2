// ============================================================================
//  ruby_wasm.mjs - Kopflose Ruby-Tests ohne Ruby-Installation (Entwickler-Werkzeug).
//
//  Die Spiellogik ist CRuby (game/engine). Wer kein Ruby installiert hat -
//  etwa in einer Sandbox nur mit Node - kann die Testsuite trotzdem fahren:
//  ruby.wasm läuft als WASI-Modul im Node, der Dateibaum des Repos wird in
//  den Speicher gelegt. Ergebnis und Exit-Code sind dieselben wie unter CRuby.
//
//  Einrichtung (einmalig, ~30 MB Download von registry.npmjs.org):
//    mkdir -p /tmp/rune-wasm && cd /tmp/rune-wasm
//    curl -sL -o ruby.tgz https://registry.npmjs.org/@ruby/3.2-wasm-wasi/-/3.2-wasm-wasi-2.10.1.tgz
//    curl -sL -o wasm.tgz https://registry.npmjs.org/@ruby/wasm-wasi/-/wasm-wasi-2.10.1.tgz
//    curl -sL -o shim.tgz https://registry.npmjs.org/@bjorn3/browser_wasi_shim/-/browser_wasi_shim-0.4.2.tgz
//    mkdir -p ruby wasm shim
//    tar xzf ruby.tgz -C ruby && tar xzf wasm.tgz -C wasm && tar xzf shim.tgz -C shim
//
//  Aufruf (aus dem Repo-Root):
//    node tools/ruby_wasm.mjs tools/rgss_test.rb tools/party_test.rb
//    node tools/ruby_wasm.mjs --all          alle tools/*_test.rb
//
//  Umgebungsvariablen:
//    RUNE_WASM   Ort der drei Pakete (Standard /tmp/rune-wasm)
//    RUNE_ROOT   Repo-Root (Standard: aktuelles Verzeichnis)
//    RUNE_VERBOSE=1  vollständige Ausgabe statt nur FAIL/Zusammenfassung
//    --raw           nur die Skript-Ausgabe (für Generatoren in einer Pipe)
//
//  Grenzen der WASI-Laufzeit (kein Fehler im Code, sondern in der Umgebung):
//    - IO.popen/Prozesse fehlen  -> prepare_material_live_test.rb
//    - File#flock fehlt          -> project_test.rb (atomares Schreiben)
//    - kleinerer Stack           -> menu/runtime_boot/xp_scenes (tiefe Szenen)
//    - manche Dateirechte fehlen -> xp_manifest_test.rb
//  Diese Tests prüft die CI mit echtem Ruby (Windows- und Linux-Job).
// ============================================================================
import fs from 'node:fs';
import path from 'node:path';

const ROOT = process.env.RUNE_ROOT || process.cwd();
const WASM = process.env.RUNE_WASM || '/tmp/rune-wasm';
const VERBOSE = process.env.RUNE_VERBOSE === '1';

function lade(pfad) {
  if (!fs.existsSync(pfad)) {
    console.error(`Fehlt: ${pfad}\nBitte die Einrichtung im Kopf dieser Datei ausführen.`);
    process.exit(2);
  }
  return pfad;
}

const { WASI, File, OpenFile, ConsoleStdout, PreopenDirectory, Directory } =
  await import(lade(path.join(WASM, 'shim/package/dist/index.js')));
const { RubyVM } = await import(lade(path.join(WASM, 'wasm/package/dist/esm/vm.js')));
const wasmDatei = lade(path.join(WASM, 'ruby/package/dist/ruby+stdlib.wasm'));

// Nur Textquellen in den Speicher legen - Binärdateien brauchen die Tests nicht.
const ERLAUBT = new Set(['.rb', '.json', '.md', '.txt', '.cpp', '.h', '.py', '.csv',
                         '.yml', '.ps1', '.manifest', '.mjs', '.js', '.ini', '.cfg']);
const SKIP = new Set(['.git', 'node_modules', 'build', '.arena', '.cache', 'Unselected files']);

function baue(real) {
  const map = new Map();
  for (const name of fs.readdirSync(real)) {
    if (SKIP.has(name)) continue;
    const p = path.join(real, name);
    let st;
    try { st = fs.statSync(p); } catch { continue; }
    if (st.isDirectory()) map.set(name, baue(p));
    else if (st.isFile() && ERLAUBT.has(path.extname(name)) && st.size < 4_000_000) {
      map.set(name, new File(new Uint8Array(fs.readFileSync(p))));
    }
  }
  return new Directory(map);
}

const inhalt = baue(ROOT).contents;
inhalt.set('tmp', new Directory(new Map()));   // Dir.mktmpdir, save_data, ...
// File::NULL wird von Werkzeugen gebraucht (lint_repo prüft damit git).
inhalt.set('dev', new Directory(new Map([['null', new File([])]])));

let args = process.argv.slice(2);
// --raw: nur die Ausgabe des Skripts (für Generatoren, die in eine Pipe laufen).
const RAW = args.includes('--raw');
args = args.filter((a) => a !== '--raw');
if (args.includes('--all')) {
  args = fs.readdirSync(path.join(ROOT, 'tools'))
    .filter((n) => n.endsWith('_test.rb')).sort().map((n) => `tools/${n}`);
}
if (args.length === 0) {
  console.error('Aufruf: node tools/ruby_wasm.mjs <tools/xyz_test.rb ...> | --all');
  process.exit(2);
}

const modul = await WebAssembly.compile(fs.readFileSync(wasmDatei));
let fehler = 0;
for (const skript of args) {
  const puffer = [];
  const sammle = (zeile) => { puffer.push(zeile); if (VERBOSE || RAW) console.log(zeile); };
  const fds = [
    new OpenFile(new File([])),
    ConsoleStdout.lineBuffered(sammle),
    ConsoleStdout.lineBuffered(sammle),
    new PreopenDirectory('/', inhalt),
  ];
  const wasi = new WASI(['ruby', '/' + skript], [], fds, { debug: false });
  const { vm } = await RubyVM.instantiateModule({ module: modul, wasip1: wasi });
  let code = 0;
  try {
    // load statt require: __dir__ zeigt auf /tools, damit Rune::ROOT = '/' gilt.
    const r = vm.eval(`ENV['TMPDIR'] = '/tmp'
$LOAD_PATH.unshift('/game/engine')
begin
  load '/${skript}'
  0
rescue SystemExit => e
  e.status
rescue Exception => e
  puts "AUSNAHME: #{e.class}: #{e.message}"
  puts e.backtrace.to_a.first(8).join("\\n")
  99
end`);
    code = Number(r.toString());
  } catch (e) {
    code = 99;
    puffer.push('JS-FEHLER: ' + (e && e.message ? e.message : e));
  }
  if (!RAW) {
    const wichtig = puffer.filter((z) => /FAIL|AUSNAHME|JS-FEHLER|Error|error/.test(z));
    const schluss = puffer.slice(-1);
    const zeilen = wichtig.length ? wichtig.concat(schluss) : schluss;
    console.log(`${code === 0 ? 'ok  ' : 'FAIL'} ${skript.padEnd(46)} ${zeilen.join(' | ').slice(0, 300)}`);
  }
  if (code !== 0) fehler++;
}
if (!RAW) console.log(`\n${args.length - fehler} OK, ${fehler} fehlgeschlagen (ruby.wasm, ${args.length} Dateien)`);
process.exit(fehler ? 1 : 0);
