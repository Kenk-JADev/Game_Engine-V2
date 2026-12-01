#encoding: utf-8
# ============================================================================
#  Kopfloser Test für den 3D-Szenengraph (B3D): hierarchische Transformationen,
#  Mesh-Nodes und Szenen-Picking.
#     ruby -I game/engine tools/node3d_test.rb
#  Die Engine (Rune::Gfx/Physics) wird als Attrappe aufgezeichnet. Exit 0 = grün.
# ============================================================================

$LOAD_PATH.unshift(File.join(File.expand_path('..', __dir__), 'game', 'engine'))

module Rune
  module Gfx
    BOXES = []
    MODELS = []
    def self.box(*a) = BOXES << a
    def self.model(*a) = MODELS << a
  end
  module Physics
    SOLIDS = []
    def self.add_solid(*a) = SOLIDS << a
    def self.clear_solids = SOLIDS.clear
  end
  module Log
    def self.warn(m) = puts("WARN  #{m}")
  end
end

require 'vec3'
require 'node'
require 'scene'
require 'pick'

$fail = 0
def check(name)
  ok = yield
  puts(ok ? "  ok   #{name}" : "  FAIL #{name}")
  $fail += 1 unless ok
rescue StandardError, ScriptError => e
  puts "  FAIL #{name} (#{e.class}: #{e.message})"
  $fail += 1
end

def near(a, b, eps = 1e-6) = (a - b).abs <= eps
def vnear(a, b, eps = 1e-6) = a.zip(b).all? { |x, y| near(x, y, eps) }
H = Math::PI / 2

puts '== Abwärtskompatibilität: flache Szene an identischer Wurzel =='
scene = Scene.new('test')
scene.root.visible = false
flat = scene.add(Node.new(name: 'haus', position: [5.0, 1.0, 3.0], scale: [2, 2, 2]))
Rune::Gfx::BOXES.clear
scene.draw
check('Kind an identischer Wurzel zeichnet in Weltkoordinaten') do
  Rune::Gfx::BOXES.size == 1 && vnear(Rune::Gfx::BOXES[0][0, 3], [5, 1, 3]) &&
    vnear(Rune::Gfx::BOXES[0][3, 3], [2, 2, 2])
end
check('add setzt den Elternknoten') { flat.parent.equal?(scene.root) }
check('Welt-Transformation = lokal bei identischer Wurzel') do
  vnear(flat.world_position, [5, 1, 3])
end

puts '== Hierarchische Transformationen =='
scene = Scene.new('hier')
scene.root.visible = false
parent = scene.add(Node.new(name: 'basis', position: [10, 0, 0], rotation: [0, H, 0]))
child = parent.add(Node.new(name: 'turm', position: [1, 0, 0]))
Rune::Gfx::BOXES.clear
scene.draw
check('Kind-Position erbt Elter-Versatz und -Yaw (x nach -z)') do
  # draw-Reihenfolge: parent, child -> letzter Box ist das Kind
  vnear(Rune::Gfx::BOXES.last[0, 3], [10, 0, -1])
end
check('world_position komponiert korrekt') { vnear(child.world_position, [10, 0, -1]) }
check('Kind-Rotation komponiert mit Elter-Rotation') do
  child.rotation = [H, 0, 0]
  v = [1.0, 2.0, 3.0]
  vnear(Vec3.rotate(v, child.world_rotation),
        Vec3.rotate(Vec3.rotate(v, [H, 0, 0]), [0, H, 0]), 1e-6)
end
check('Elter-Skalierung skaliert Kind-Position und -Größe') do
  scene2 = Scene.new('s'); scene2.root.visible = false
  p = scene2.add(Node.new(position: [0, 0, 0], scale: [2, 2, 2]))
  c = p.add(Node.new(position: [1, 0, 0], scale: [3, 3, 3]))
  vnear(c.world_position, [2, 0, 0]) && vnear(c.world_scale, [6, 6, 6])
end
check('mehrfach verschachtelt (Großelter -> Elter -> Kind)') do
  scene3 = Scene.new('s3'); scene3.root.visible = false
  a = scene3.add(Node.new(position: [10, 0, 0]))
  b = a.add(Node.new(position: [0, 5, 0]))
  c = b.add(Node.new(position: [0, 0, 2]))
  vnear(c.world_position, [10, 5, 2])
end

puts '== Mesh-Nodes =='
scene = Scene.new('mesh'); scene.root.visible = false
m = scene.add(Node.new(name: 'modell', position: [1, 2, 3], mesh: 7, scale: [2, 2, 2]))
Rune::Gfx::BOXES.clear; Rune::Gfx::MODELS.clear
scene.draw
check('Mesh-Node zeichnet über Gfx.model statt box') do
  Rune::Gfx::BOXES.empty? && Rune::Gfx::MODELS.size == 1 &&
    Rune::Gfx::MODELS[0][0] == 7 && vnear(Rune::Gfx::MODELS[0][1, 3], [1, 2, 3])
end
check('Mesh-Node erbt Elter-Transformation') do
  scene2 = Scene.new('m2'); scene2.root.visible = false
  p = scene2.add(Node.new(position: [10, 0, 0], rotation: [0, H, 0]))
  p.add(Node.new(position: [1, 0, 0], mesh: 3))
  Rune::Gfx::MODELS.clear
  scene2.draw
  vnear(Rune::Gfx::MODELS.last[1, 3], [10, 0, -1])
end

puts '== Hindernisse (solid) in Weltkoordinaten =='
scene = Scene.new('solid'); scene.root.visible = false
Rune::Physics::SOLIDS.clear
p = scene.add(Node.new(position: [10, 0, 0], rotation: [0, H, 0]))
p.add(Node.new(position: [1, 0, 0], scale: [2, 2, 2], solid: true))
check('register_solid nutzt Welt-Position/-Größe') do
  Rune::Physics::SOLIDS.size == 1 && vnear(Rune::Physics::SOLIDS[0][0, 3], [10, 0, -1]) &&
    vnear(Rune::Physics::SOLIDS[0][3, 3], [2, 2, 2])
end

puts '== Szenen-Picking (Welt-Transformationen) =='
scene = Scene.new('pick'); scene.root.visible = false
p = scene.add(Node.new(name: 'basis', position: [10, 0, 0], rotation: [0, H, 0]))
p.visible = false   # Elter nicht treffbar machen, damit das Kind isoliert wird
target = p.add(Node.new(name: 'ziel', position: [1, 0, 0], scale: [2, 2, 2]))
# Strahl von [10,0,5] nach -z trifft das Kind bei Welt [10,0,-1] (Box z∈[-2,0],
# Eintritt bei z=0 -> Distanz 5).
hit = scene.pick([10, 0, 5], [0, 0, -1])
check('Picking trifft verschachtelten Node an Welt-Position') do
  hit && hit[0].equal?(target) && near(hit[1], 5.0, 1e-3)
end
check('unsichtbarer Node wird nicht getroffen') do
  target.visible = false
  scene.pick([10, 0, 5], [0, 0, -1]).nil?
end
check('Pick.scene direkt nutzbar') do
  target.visible = true
  r = Pick.scene([10, 0, 5], [0, 0, -1], scene.root)
  r && r[0].equal?(target)
end
check('Pick.closest (Game.pickables-Pfad) trifft verschachtelten Node in Weltmaß') do
  r = Pick.closest([10, 0, 5], [0, 0, -1], [target])
  r && r[0].equal?(target) && near(r[1], 5.0, 1e-3)
end

puts '== Node#remove (Skript-Aufräumen) =='
scene = Scene.new('rm'); scene.root.visible = false
elter = scene.add(Node.new(name: 'basis', position: [10, 0, 0]))
kind = elter.add(Node.new(name: 'kind', position: [1, 0, 0]))
check('remove hängt Knoten aus dem Elter aus') do
  kind.remove
  !elter.children.include?(kind) && kind.parent.nil?
end
check('remove lässt den Kind-Teilbaum intact') do
  enkel = kind.add(Node.new(position: [0, 1, 0]))
  kind.children.include?(enkel) && enkel.parent.equal?(kind)
end
check('remove gibt self zurück (verkettbar)') { kind.remove.equal?(kind) }

puts($fail.zero? ? 'NODE3D-TEST OK (0 Fehler)' : "NODE3D-TEST FEHLGESCHLAGEN (#{$fail} Fehler)")
exit($fail.zero? ? 0 : 1)
