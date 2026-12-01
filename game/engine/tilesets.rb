#encoding: utf-8
# ============================================================================
#  tilesets.rb - das F9-Register "Tilesets" als Boden-Vorlage (B5).
#
#  Rune3D malt Gelände statt Kacheln zu setzen (F7). Ein Tileset ist darum
#  keine Kachelgrafik, sondern eine benannte Bodenvorlage:
#    texture  Boden-Textur          -> Rune::Gfx.terrain_texture
#    tile     Kachelgröße in Metern -> Texturkachelung
#    splats   Weitere Boden-Texturen -> Palette für F7 und für Scripte
#
#  Eine Karte nennt ihre Vorlage in terrain.tileset (Name, Schlüssel oder
#  Nummer). Ohne Namen gilt die erste gepflegte Vorlage als Projektvorgabe.
#  Was die Karte selbst pflegt, hat immer Vorrang - auch ein ungültiger Wert,
#  damit das Binding ihn melden kann statt ihn still zu ersetzen.
#
#  Kopflos testbar: ruby -I game/engine tools/tilesets_test.rb
# ============================================================================

module Tilesets
  STANDARD_TEXTUR = 'gras'.freeze
  STANDARD_KACHEL = 2.0

  module_function

  def liste
    return [] unless defined?(::Database) && ::Database.respond_to?(:database)

    db = ::Database.database
    eintraege = db.is_a?(Hash) ? db['tilesets'] : nil
    eintraege.is_a?(Array) ? eintraege.select { |e| e.is_a?(Hash) } : []
  end

  def defi(schluessel)
    key = schluessel.to_s.strip
    return nil if key.empty? || key == '0'

    sammlung = liste
    if /\A\d+\z/.match?(key)
      treffer = sammlung.find { |e| e['id'].to_s == key }
      return treffer if treffer
    end
    sammlung.find do |e|
      e['name'].to_s.casecmp?(key) || e['key'].to_s.casecmp?(key)
    end
  end

  # Vorlage einer Karte. Ein unbekannter Name fällt NICHT auf die Projekt-
  # vorgabe zurück: sonst sähe eine falsch geschriebene Karte gleich aus wie
  # eine ohne Angabe.
  def fuer(map)
    return nil unless map.is_a?(Hash)

    terrain = map['terrain'].is_a?(Hash) ? map['terrain'] : {}
    key = terrain['tileset'] || map['tileset']
    return defi(key) unless key.nil? || key.to_s.strip.empty?

    liste.first
  end

  # [Textur, Kachelgröße] für den Bodenaufbau. Kartenwert vor Vorlage vor
  # eingebauter Vorgabe; nil bleibt nil, damit das Binding prüfen darf.
  def boden(map)
    terrain = map.is_a?(Hash) && map['terrain'].is_a?(Hash) ? map['terrain'] : {}
    vorlage = fuer(map) || {}
    textur = terrain['texture']
    textur = vorlage['texture'] if textur.nil?
    textur = STANDARD_TEXTUR if textur.nil?
    kachel = terrain['tile']
    kachel = vorlage['tile'] if kachel.nil?
    kachel = STANDARD_KACHEL if kachel.nil?
    [textur, kachel]
  end

  # Die Boden-Texturen der Vorlage: Basistextur zuerst, dann die Zusatzfarben.
  # F7 malt damit; die Karte behält ihre gemalten Flächen in terrain.splats.
  def palette(vorlage)
    return [] unless vorlage.is_a?(Hash)

    ([vorlage['texture']] + Array(vorlage['splats']))
      .map { |name| name.to_s.strip }.reject(&:empty?).uniq
  end
end
