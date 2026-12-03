#encoding: utf-8
# ============================================================================
#  Kopfloser Test für die RGSS1-/Ruby-1.8-Kompatibilität (ROADMAP A8 / 3.9).
#     ruby -I game/engine tools/rgss_compat_test.rb
#  Exit-Code 0 = alles grün.
#
#  Geprüft wird game/engine/rgss_compat.rb:
#    - Ruby-1.8-Idiome: TRUE/FALSE/NIL, Object#id/#type, Hash#index,
#      nil.id == 4 / true.id == 2 / false.id == 0.
#    - print/p als Meldungsfenster (to_s ohne Trenner / inspect mit Umbruch),
#      Rückgabe nil, native Rune::App.msgbox-Anbindung und Log-Fallback.
#    - RGSS_VERSION bleibt undefiniert (RGSS3-Marker, kein XP).
#    - install! ist idempotent.
#
#  Sabotage-Gegenproben (müssen rot werden, dann zurückbauen):
#    - RGSSCompat.install_print! entfernen  -> print/p-Prüfungen rot.
#    - NilClass#id auf object_id statt 4    -> "nil.id == 4" rot.
#    - RGSS_VERSION definieren              -> "RGSS_VERSION undefiniert" rot.
#    - Object#type-Alias entfernen          -> "Object#type == class" rot.
# ============================================================================

module Rune
  ROOT = File.expand_path('..', __dir__)
  module Log
    def self.info(_m) = nil
    def self.warn(m) = puts("WARN  #{m}")
    def self.error(m) = puts("ERROR #{m}")
  end
end

$LOAD_PATH.unshift(File.join(Rune::ROOT, 'game', 'engine'))
require 'rgss_compat'

$fail = 0
def check(name)
  ok = yield
  puts(ok ? "  ok   #{name}" : "  FAIL #{name}")
  $fail += 1 unless ok
rescue StandardError => e
  puts "  FAIL #{name} (#{e.class}: #{e.message})"
  $fail += 1
end

def raises?(klass)
  yield
  false
rescue StandardError => e
  e.is_a?(klass)
end

puts '== RGSS-Kompatibilität (3.9): Ruby 1.8 + print/p =='

# --- Vor dem Einspielen: Ruby-3.x-Standard, nichts überschrieben -----------
check('vor install! nicht aktiv') { !RGSSCompat.installed? }
check('nil.id fehlt vor install! (Ruby 3.x)') { raises?(NoMethodError) { nil.id } }
check('TRUE vor install! undefiniert') { !Object.const_defined?(:TRUE) }
check('Hash#index vor install! undefiniert') { !Hash.method_defined?(:index) }
check('Object#id vor install! undefiniert') { !Object.method_defined?(:id) }

# --- Einspielen ------------------------------------------------------------
check('install! liefert true') { RGSSCompat.install! == true }
check('danach aktiv') { RGSSCompat.installed? }

# --- Ruby-1.8-Konstanten ---------------------------------------------------
check('TRUE == true') { Object.const_get(:TRUE) == true }
check('FALSE == false') { Object.const_get(:FALSE) == false }
check('NIL ist nil') { Object.const_get(:NIL).nil? }
check('TRUE/FALSE/NIL auch top-level sichtbar') { TRUE == true && FALSE == false && NIL.nil? }

# --- Object#id / #type, Hash#index -----------------------------------------
check('Object#id == object_id') { o = Object.new; o.id == o.object_id }
check('Object#type == class') { Object.new.type == Object }
check('Hash#index findet den Schlüssel zum Wert') { { a: 1, b: 2 }.index(2) == :b }
check('Hash#index liefert nil ohne Treffer') { { a: 1 }.index(9).nil? }

# --- Sofortwerte wie Ruby 1.8 ----------------------------------------------
check('nil.id == 4') { nil.id == 4 }
check('true.id == 2') { true.id == 2 }
check('false.id == 0') { false.id == 0 }

# --- RGSS_VERSION bleibt weg (XP kennt sie nicht) --------------------------
check('RGSS_VERSION undefiniert') { !Object.const_defined?(:RGSS_VERSION) }

# --- print/p als Meldungsfenster -------------------------------------------
RGSSCompat.clear_messages!
check('print verbindet to_s ohne Trenner') do
  ret = print('Hallo', ' ', 42)
  ret.nil? && RGSSCompat.messages.last == 'Hallo 42'
end
check('print(1, nil, true) -> "1true"') do
  print(1, nil, true)
  RGSSCompat.messages.last == '1true'
end
check('print ohne Argument -> leerer Text') do
  print
  RGSSCompat.messages.last == ''
end
check('p verbindet inspect mit Zeilenumbruch') do
  ret = p('a', 'b')
  ret.nil? && RGSSCompat.messages.last == "\"a\"\n\"b\"\n"
end
check('p(1, :sym) -> "1\\n:sym\\n"') do
  p(1, :sym)
  RGSSCompat.messages.last == "1\n:sym\n"
end
check('p ohne Argument -> leerer Text') do
  p
  RGSSCompat.messages.last == ''
end
check('print/p sind wie Kernel privat (ohne Empfänger nutzbar)') do
  Object.private_method_defined?(:print) && Object.private_method_defined?(:p)
end

# --- Native Anbindung: Rune::App.msgbox wird gerufen -----------------------
module Rune
  module App
    BOX = []
    def self.msgbox(text) = (BOX << text)
  end
end
RGSSCompat.clear_messages!
check('print ruft die native Rune::App.msgbox') do
  print('Box')
  Rune::App::BOX.last == 'Box' && RGSSCompat.messages.last == 'Box'
end
check('p ruft die native Rune::App.msgbox mit inspect') do
  p(:x)
  Rune::App::BOX.last == ":x\n"
end

# --- Idempotenz: zweites install! ändert nichts, warnt nicht ---------------
check('zweites install! liefert true (idempotent)') { RGSSCompat.install! == true }
check('Sofortwerte bleiben nach erneutem install!') { nil.id == 4 && true.id == 2 && false.id == 0 }

puts
puts($fail.zero? ? "RGSS-COMPAT-TEST OK (#{$fail} Fehler)" : "RGSS-COMPAT-TEST FEHLGESCHLAGEN (#{$fail} Fehler)")
exit($fail.zero? ? 0 : 1)
