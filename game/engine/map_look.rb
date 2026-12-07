#encoding: utf-8
# ============================================================================
#  Karten-Optik (Etappe B-Optik): die 3D-Karte bekommt einen "look"-Block in
#  der Kartendatei, der ohne eigenen Shader-Code das Bild aufwertet:
#
#    "look": {
#      "preset": "lebendig",        # Name aus PRESETS (siehe unten)
#      "bloom": 0.6,                # 0..1  -> bloom_intensity
#      "vignette": 0.5,             # 0..1
#      "saturation": 1.12,          # 0..2
#      "contrast": 1.05,            # 0..2
#      "brightness": 0.02,          # -1..1
#      "temperature": 0.05,         # -1..1 (kühl .. warm)
#      "smaa": true, "ao": true, "outline": false, "dof": 0.0
#    }
#
#  Alles ist opt-in und additiv: ohne "look" bleibt das Bild wie bisher
#  (Post-Kette aus, siehe gfx/post_settings.h). Die Engine rechnet den Block
#  in Rune::Gfx.post um; jedes Feld ist einzeln klemmbar, Unbekanntes und
#  Nicht-Zahlen werden mit einer Warnung übergangen - eine kaputte Optik darf
#  das Spiel nicht aufhalten.
#
#  Presets sind reine Daten (Look.preset('name')), damit Karten/Editor nur
#  einen Namen nennen müssen. "aus"/"keine" schaltet die Kette bewusst ab.
#
#  Kopflos testbar: ruby -I game/engine tools/map_look_test.rb
# ============================================================================

module MapLook
  # Reihenfolge der Schlüssel = Dokumentation im Editor und im Log.
  PRESETS = {
    'natuerlich' => {
      'bloom' => 0.35, 'vignette' => 0.35, 'saturation' => 1.06,
      'contrast' => 1.03, 'smaa' => true
    },
    'lebendig' => {
      'bloom' => 0.55, 'vignette' => 0.45, 'saturation' => 1.18,
      'contrast' => 1.07, 'brightness' => 0.02, 'smaa' => true, 'ao' => true
    },
    'warm' => {
      'bloom' => 0.5, 'vignette' => 0.5, 'saturation' => 1.1,
      'temperature' => 0.22, 'contrast' => 1.04, 'smaa' => true
    },
    'kalt' => {
      'bloom' => 0.4, 'vignette' => 0.55, 'saturation' => 0.98,
      'temperature' => -0.25, 'contrast' => 1.06, 'smaa' => true
    },
    'nacht' => {
      'bloom' => 0.7, 'vignette' => 0.65, 'saturation' => 0.9,
      'brightness' => -0.05, 'temperature' => -0.2, 'contrast' => 1.1,
      'smaa' => true, 'ao' => true
    },
    'traum' => {
      'bloom' => 0.85, 'vignette' => 0.6, 'saturation' => 1.25,
      'dof' => 0.35, 'smaa' => true
    },
    'film' => {
      'bloom' => 0.45, 'vignette' => 0.7, 'contrast' => 1.12,
      'saturation' => 0.94, 'temperature' => 0.08, 'smaa' => true,
      'outline' => false
    }
  }.freeze

  # "Kein Post" - schaltet die ganze Kette ab (bewusst als Name erlaubt).
  AUS = %w[aus keine none off].freeze

  # Grenzen je Feld (Renderer klemmt zusätzlich, aber die Karte soll schon
  # hier nicht unsinnig werden). :schalter = true/false, sonst Zahl.
  FELDER = {
    'bloom' => [:bloom_intensity, 0.0, 2.0],
    'vignette' => [:vignette_intensity, 0.0, 1.0],
    'saturation' => [:saturation, 0.0, 2.0],
    'contrast' => [:contrast, 0.0, 2.0],
    'brightness' => [:brightness, -1.0, 1.0],
    'temperature' => [:temperature, -1.0, 1.0],
    'dof' => [:dof_intensity, 0.0, 1.0]
  }.freeze
  SCHALTER = %w[smaa ao outline].freeze

  module_function

  # Preset-Daten (leerer Hash für unbekannte Namen/Aus).
  def preset(name)
    return {} if off?(name)

    PRESETS[name.to_s].to_h.dup
  end

  def off?(name)
    AUS.include?(name.to_s.strip.downcase)
  end

  def preset_names = PRESETS.keys

  # look-Hash der Karte -> vollständige Post-Einstellung als Hash.
  #   nil/false  -> Post aus (nil)
  #   {}         -> Post aus (Karte ohne Optik bleibt wie bisher)
  #   {"preset" => "nacht", "bloom" => 0.2} -> Preset mit Überschreibungen
  # Liefert [post_hash|nil, warnungen].
  def resolve(look)
    return [nil, []] if look.nil? || look == false
    unless look.is_a?(Hash)
      return [nil, ['look ist kein Objekt; Optik bleibt aus']]
    end

    warnungen = []
    name = look['preset']
    if !name.nil? && !name.to_s.strip.empty? && !PRESETS.key?(name.to_s) && !off?(name)
      warnungen << "unbekanntes look.preset '#{name}'; werte einzeln"
    end
    return [nil, []] if off?(name)

    werte = preset(name).dup
    (look.keys - ['preset']).each do |key|
      wert = look[key]
      k = key.to_s
      if FELDER.key?(k)
        _ziel, lo, hi = FELDER[k]
        if wert.is_a?(Numeric) && wert.to_f.finite?
          werte[k] = wert.to_f.clamp(lo, hi)
        elsif wert == false || wert.nil?
          werte.delete(k)
        else
          warnungen << "look.#{k} ist keine Zahl; Feld bleibt weg"
        end
      elsif SCHALTER.include?(k)
        werte[k] = wert ? true : false
      else
        warnungen << "unbekanntes look-Feld '#{k}'"
      end
    end
    [werte, warnungen]
  end

  # Fertiger Rune::Gfx.post-Hash (nil = Kette aus). Felder, die false sind,
  # entfallen - der Renderer kennt nur "an/aus" als Schlüssel.
  def post_settings(look)
    werte, warnungen = resolve(look)
    @letzte_warnungen = warnungen
    return [nil, warnungen] if werte.nil? || werte.empty?

    post = {}
    FELDER.each do |feld, (ziel, _lo, _hi)|
      post[ziel.to_s] = werte[feld] if werte.key?(feld)
    end
    SCHALTER.each { |s| post[s] = true if werte[s] }
    return [nil, warnungen] if post.empty?

    post['color'] = true
    post['bloom'] = true
    [post, warnungen]
  end

  def letzte_warnungen = @letzte_warnungen || []

  # Menschenlesbare Zusammenfassung fürs Log (deutsch, eine Zeile).
  def beschreibung(look)
    post, = post_settings(look)
    return 'aus' if post.nil?

    teile = []
    teile << 'Bloom' if post['bloom']
    teile << 'Vignette' if post['vignette_intensity']
    teile << 'Farbe' if post['color']
    teile << 'AO' if post['ao']
    teile << 'Kanten' if post['outline']
    teile << 'Tiefe' if post['dof_intensity']
    teile << 'SMAA' if post['smaa']
    teile.empty? ? 'aus' : teile.join(' + ')
  end
end
