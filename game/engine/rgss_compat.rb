#encoding: utf-8
# ============================================================================
#  RGSS1-/Ruby-1.8-Kompatibilität für Fremdscripts (ROADMAP A8 / Auftrag 3.9).
#
#  RPG Maker XP fuhr Ruby 1.8. Wer ein XP-Projekt mit eigenen Scripts (nicht
#  nur die mitgelieferten Defaults) nach Rune3D bringt, benutzt oft die alten
#  Idiome, die es in Ruby 3.x nicht mehr gibt. Diese Schicht stellt sie wieder
#  her, damit solche Scripts laufen - genau wie der freie Player mkxp-z.
#
#  Vorbild (Verhalten nachgebildet, KEIN Code kopiert):
#    - mkxp-z scripts/preload/ruby_classic_wrap.rb (CC0, WaywardHeart 2023):
#      TRUE/FALSE/NIL, Object#id/#type, Hash#index, nil.id/true.id.
#    - mkxp-z binding/binding-mri.cpp: print/p werden für RGSS1/2 auf ein
#      Meldungsfenster gesetzt (print = to_s ohne Trenner, p = inspect mit
#      Zeilenumbruch), Rückgabe nil. RGSS_VERSION setzt mkxp-z erst ab RGSS3.
#  mkxp-z selbst ist GPL-2.0+; nur die CC0-Preload-Skripte sind Public Domain.
#  Wir übernehmen ausschließlich das Verhalten, keine Quellzeilen.
#
#  Bewusste Entscheidungen (3D-Engine, siehe docs/XP_VERGLEICH.md):
#    - print/p sind wie in XP ein Meldungsfenster, kein stdout. Das Backend
#      zeigt eine modale Box (Rune::App.msgbox, C++); ohne Bindung (kopflose
#      Tests, nacktes game/) landet die Meldung im Log (F10) und im Merker
#      RGSSCompat.messages. So bleibt der Engine-Fallback startbar.
#    - RGSS_VERSION wird NICHT definiert: echtes XP (RGSS1) kennt die Konstante
#      nicht, sie ist ein RGSS3-Marker. Ein Test verhindert das Versehen.
#    - nil.id == 4, true.id == 2, false.id == 0 sind die Ruby-1.8-Sofortwerte
#      (64-bit-Ruby vergibt sonst 8/20/0). Object#id bleibt object_id.
#
#  Initialisierung: RGSSCompat.install! läuft einmal in RGSS.setup, BEVOR die
#  XP-Defaultscripts und die Projekt-Scripts geladen werden. Idempotent.
#
#  Kopflos testbar: ruby -I game/engine tools/rgss_compat_test.rb
# ============================================================================

module RGSSCompat
  @installed = false
  @messages  = []

  module_function

  def installed? = @installed

  # Die letzten Meldungsfenster-Texte (für Diagnose und kopflose Tests).
  def messages = @messages.dup
  def clear_messages! = (@messages.clear; nil)

  # Meldungsfenster wie XP (RGSS1 print/p). Eine modale Box, wenn das Backend
  # eine anbietet (Rune::App.msgbox); sonst Log + Merker, damit die Meldung
  # sichtbar bleibt und der Engine-Fallback ohne Bindung nicht bricht.
  def msgbox(text)
    text = text.to_s
    @messages << text
    if defined?(Rune::Log) && Rune::Log.respond_to?(:info)
      Rune::Log.info("[RGSS] #{text}")
    end
    if defined?(Rune::App) && Rune::App.respond_to?(:msgbox)
      Rune::App.msgbox(text)
    end
    nil
  end

  # Einmaliges Einspielen der Kompatibilität. Idempotent: ein zweiter Aufruf
  # (F5/Neustart) ändert nichts und warnt nicht (alle Schritte sind bewacht).
  def install!
    return true if @installed

    install_ruby18!
    install_print!
    @installed = true
  end

  # Ruby-1.8-Idiome, die Ruby 3.x entfernt hat. Jeder Schritt ist bewacht,
  # damit ein bereits vorhandener Name (eigenes Script, neuere Runtime) nicht
  # überschrieben wird - genau wie im mkxp-z-Vorbild.
  def install_ruby18!
    Hash.alias_method(:index, :key) unless Hash.method_defined?(:index)

    Object.class_eval do
      const_set(:TRUE, true)   unless const_defined?(:TRUE)
      const_set(:FALSE, false) unless const_defined?(:FALSE)
      const_set(:NIL, nil)     unless const_defined?(:NIL)
      alias_method :id, :object_id unless method_defined?(:id)
      alias_method :type, :class   unless method_defined?(:type)
    end

    # Sofortwerte wie Ruby 1.8 (Object#id gilt hier nicht mehr für sie).
    NilClass.class_eval   { def id; 4; end }
    TrueClass.class_eval  { def id; 2; end }
    FalseClass.class_eval { def id; 0; end }
  end

  # print/p als Meldungsfenster (RGSS1/2). Semantik wie mkxp-z' printP:
  #   print: to_s jedes Arguments, ohne Trenner verbunden.
  #   p:     inspect jedes Arguments, je mit Zeilenumbruch abgeschlossen.
  # Beide liefern nil (XP), nicht die Argumente wie Ruby-Standard-p.
  def install_print!
    Kernel.module_eval do
      define_method(:print) { |*args| RGSSCompat.msgbox(args.map { |a| a.to_s }.join) }
      define_method(:p)     { |*args| RGSSCompat.msgbox(args.map { |a| a.inspect + "\n" }.join) }
      module_function :print, :p
    end
  end
end
