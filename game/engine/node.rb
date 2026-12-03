#encoding: utf-8

require 'vec3'   # B3D: hierarchische Transformationen in Engine-Konvention

# Ein Knoten im Szenengraph. Alles was gezeichnet wird ist ein Node mit einer Box
# (oder einem Mesh, siehe `mesh`). Position/Rotation (Radiant)/Skalierung als
# [x, y, z]-Arrays — seit B3D RELATIV zum Elternknoten. Die Welt-Transformation
# ergibt sich aus der Komposition aller Vorfahren (Vec3.compose). Eine identische
# Wurzel (Scene#root) lässt Kinder damit unverändert in Weltkoordinaten zeichnen,
# verschachtelte Knoten erben aber Versatz/Drehung/Skalierung ihres Elters.
#
# solid: true  -> der Knoten wird zum Hindernis für den Spieler (Haus, Zaun, Pfosten).
# mesh:  nil   -> Box; sonst eine Mesh-ID aus Rune::Gfx.parse_model (OBJ), die
#                 statt der Box gezeichnet wird (Rune::Gfx.model).
class Node
  attr_accessor :name, :position, :rotation, :scale, :color, :visible, :solid
  attr_accessor :texture, :tile   # Texturname ('gras', 'holz', ...) + Kachel in Metern
  attr_accessor :mesh             # B3D: Mesh-ID (Rune::Gfx.parse_model) statt Box
  attr_accessor :parent           # B3D: vom Szenengraph gesetzt (add)
  attr_reader   :children

  def initialize(name: 'node', position: [0.0, 0.0, 0.0], rotation: [0.0, 0.0, 0.0],
                 scale: [1.0, 1.0, 1.0], color: 0xFFFFFF, solid: false,
                 texture: nil, tile: 0.0, mesh: nil)
    @name     = name
    @position = position
    @rotation = rotation
    @scale    = scale
    @color    = color
    @solid    = solid
    @texture  = texture
    @tile     = tile
    @mesh     = mesh
    @visible  = true
    @parent   = nil
    @children = []
    @on_update = nil
    @on_draw   = nil
  end

  # B3D: Welt-Transformation [pos, rot, scale] durch Komposition der Vorfahren.
  # Ohne Eltern ist die lokale Transformation bereits die Welt-Transformation.
  def world_transform
    return [@position, @rotation, @scale] unless @parent

    pp, pr, ps = @parent.world_transform
    Vec3.compose(pp, pr, ps, @position, @rotation, @scale)
  end

  def world_position = world_transform[0]
  def world_rotation = world_transform[1]
  def world_scale    = world_transform[2]

  # Überträgt die Box dieses Knotens als Hindernis an die Engine (Weltmaß).
  def register_solid
    return unless @solid
    pos, _rot, scale = world_transform
    Rune::Physics.add_solid(pos[0], pos[1], pos[2], scale[0], scale[1], scale[2])
  end

  # Block wird jeden Frame mit (node, dt) aufgerufen.
  def on_update(&block)
    @on_update = block
    self
  end

  # Block wird vor dem Zeichnen mit (node) aufgerufen - für Sonderfälle.
  def on_draw(&block)
    @on_draw = block
    self
  end

  def add(child)
    child.parent = self if child.respond_to?(:parent=)   # B3D: Eltern setzen
    @children << child
    child.register_solid if child.respond_to?(:register_solid)
    child
  end
  alias << add

  def move_to(x, y, z)
    @position[0] = x
    @position[1] = y
    @position[2] = z
    self
  end

  # B3D: hängt diesen Knoten aus seinem Elter aus (Aufräumhilfe für Skripte).
  # Der Kind-Teilbaum bleibt am Knoten hängen; Hindernisse danach ggf. mit
  # Scene#refresh_solids neu melden. Gibt self zurück.
  def remove
    @parent.children.delete(self) if @parent
    @parent = nil
    self
  end

  def update(dt)
    @on_update&.call(self, dt)
    @children.each { |c| c.update(dt) }
  end

  def draw
    @on_draw&.call(self)

    if @visible
      pos, rot, scale = world_transform
      if @mesh
        # B3D: Mesh-Instanz statt Box (selbe Transformations-Konvention).
        Rune::Gfx.model(@mesh, pos[0], pos[1], pos[2],
                        scale[0], scale[1], scale[2], @color,
                        rot[0], rot[1], rot[2], @texture, @tile)
      else
        Rune::Gfx.box(pos[0], pos[1], pos[2],
                      scale[0], scale[1], scale[2], @color,
                      rot[0], rot[1], rot[2], @texture, @tile)
      end
    end

    @children.each(&:draw)
  end
end
