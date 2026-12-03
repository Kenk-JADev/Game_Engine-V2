#encoding: utf-8
# ============================================================================
#  Kopfloser Test für Vec3 (3D-Mathematik in der Engine-Konvention).
#     ruby -I game/engine tools/vec3_test.rb
#  Prüft Vektorrechnung, Rotationen (Zeilenvektor v*R wie Engine/Pick),
#  Matrizen-Komposition/Euler-Zerlegung (Roundtrip) und hierarchische
#  Transformationen. Exit-Code 0 = alles grün.
# ============================================================================

$LOAD_PATH.unshift(File.join(File.expand_path('..', __dir__), 'game', 'engine'))
require 'vec3'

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

puts '== Vektorrechnung =='
check('add/sub/scale') { Vec3.add([1, 2, 3], [4, 5, 6]) == [5, 7, 9] &&
                         Vec3.sub([5, 7, 9], [4, 5, 6]) == [1, 2, 3] &&
                         Vec3.scale([1, 2, 3], 2) == [2, 4, 6] }
check('komponentenweises mul') { Vec3.mul([1, 2, 3], [4, 5, 6]) == [4, 10, 18] }
check('dot/cross') { Vec3.dot([1, 0, 0], [0, 1, 0]) == 0 &&
                     Vec3.dot([1, 2, 3], [4, 5, 6]) == 32 &&
                     Vec3.cross([1, 0, 0], [0, 1, 0]) == [0, 0, 1] }
check('length/normalize/distance') { near(Vec3.length([3, 4, 0]), 5) &&
                                     vnear(Vec3.normalize([3, 4, 0]), [0.6, 0.8, 0]) &&
                                     near(Vec3.distance([0, 0, 0], [3, 4, 0]), 5) }
check('normalize(0) bleibt 0') { Vec3.normalize([0, 0, 0]) == [0.0, 0.0, 0.0] }
check('lerp') { vnear(Vec3.lerp([0, 0, 0], [10, 20, 30], 0.5), [5, 10, 15]) }

puts '== Rotationen (Engine-Konvention v*R) =='
h = Math::PI / 2
check('rot_x dreht y nach z') { vnear(Vec3.rot_x([0, 1, 0], h), [0, 0, 1]) }
check('rot_y dreht x nach -z') { vnear(Vec3.rot_y([1, 0, 0], h), [0, 0, -1]) }
check('rot_z dreht x nach y') { vnear(Vec3.rot_z([1, 0, 0], h), [0, 1, 0]) }
check('rotate = Rx*Ry*Rz') do
  v = [1.0, 2.0, 3.0]; rot = [0.3, -0.7, 1.1]
  vnear(Vec3.rotate(v, rot), Vec3.rot_z(Vec3.rot_y(Vec3.rot_x(v, 0.3), -0.7), 1.1))
end

puts '== Matrizen und Euler-Zerlegung =='
check('mat_apply stimmt mit rotate überein') do
  v = [1.0, -2.0, 0.5]; rot = [0.4, 0.9, -1.2]
  vnear(Vec3.mat_apply(v, Vec3.mat_from_euler(*rot)), Vec3.rotate(v, rot), 1e-9)
end
check('mat_mul ist assoziativ genug (Rx*Ry)*Rz = Rx*(Ry*Rz)') do
  a = Vec3.mat_from_euler(0.3, 0, 0); b = Vec3.mat_from_euler(0, -0.7, 0)
  c = Vec3.mat_from_euler(0, 0, 1.1)
  m1 = Vec3.mat_mul(Vec3.mat_mul(a, b), c); m2 = Vec3.mat_mul(a, Vec3.mat_mul(b, c))
  m1.flatten.zip(m2.flatten).all? { |x, y| near(x, y, 1e-9) }
end
check('Euler-Roundtrip (verschiedene Winkel)') do
  [[0, 0, 0], [0.3, -0.7, 1.1], [1.2, 0.4, -0.9], [-0.5, 0.2, 2.0]].all? do |rx, ry, rz|
    back = Vec3.euler_from_mat(Vec3.mat_from_euler(rx, ry, rz))
    vnear(Vec3.rotate([1, 2, 3], back), Vec3.rotate([1, 2, 3], [rx, ry, rz]), 1e-6)
  end
end
check('Gimbal-Lock ry=+pi/2 wird aufgelöst') do
  back = Vec3.euler_from_mat(Vec3.mat_from_euler(0.4, h, 0.0))
  vnear(Vec3.rotate([1, 2, 3], back), Vec3.rotate([1, 2, 3], [0.4, h, 0.0]), 1e-6)
end
check('Gimbal-Lock ry=-pi/2 wird aufgelöst') do
  back = Vec3.euler_from_mat(Vec3.mat_from_euler(-0.3, -h, 0.0))
  vnear(Vec3.rotate([1, 2, 3], back), Vec3.rotate([1, 2, 3], [-0.3, -h, 0.0]), 1e-6)
end

puts '== Hierarchische Transformation =='
check('identischer Elter lässt Kind unverändert') do
  pos, rot, scale = Vec3.compose([0, 0, 0], [0, 0, 0], [1, 1, 1],
                                 [5, 1, 3], [0, 0, 0], [2, 2, 2])
  vnear(pos, [5, 1, 3]) && vnear(rot, [0, 0, 0]) && vnear(scale, [2, 2, 2])
end
check('Elter-Versatz verschiebt Kind') do
  pos, = Vec3.compose([10, 0, 0], [0, 0, 0], [1, 1, 1], [1, 0, 0], [0, 0, 0], [1, 1, 1])
  vnear(pos, [11, 0, 0])
end
check('Elter-Yaw dreht Kind-Position (x nach -z)') do
  pos, = Vec3.compose([10, 0, 0], [0, h, 0], [1, 1, 1], [1, 0, 0], [0, 0, 0], [1, 1, 1])
  vnear(pos, [10, 0, -1])
end
check('Elter-Skalierung skaliert Kind-Position und -Größe') do
  pos, _rot, scale = Vec3.compose([0, 0, 0], [0, 0, 0], [2, 2, 2],
                                  [1, 0, 0], [0, 0, 0], [3, 3, 3])
  vnear(pos, [2, 0, 0]) && vnear(scale, [6, 6, 6])
end
check('Elter-Rotation composing mit Kind-Rotation') do
  _pos, rot, = Vec3.compose([0, 0, 0], [0, h, 0], [1, 1, 1],
                            [0, 0, 0], [h, 0, 0], [1, 1, 1])
  # Weltrotation = R_kind * R_elter; ein Vektor dreht wie rotate(rotate(v,kind),elter)
  v = [1.0, 2.0, 3.0]
  vnear(Vec3.rotate(v, rot), Vec3.rotate(Vec3.rotate(v, [h, 0, 0]), [0, h, 0]), 1e-6)
end
check('transform_point: lokal -> Welt') do
  # Node bei [10,0,0], Yaw 90, Scale 2; lokaler Punkt [1,0,0] -> [10,0,-2]
  vnear(Vec3.transform_point([1, 0, 0], [10, 0, 0], [0, h, 0], [2, 2, 2]), [10, 0, -2])
end

puts($fail.zero? ? 'VEC3-TEST OK (0 Fehler)' : "VEC3-TEST FEHLGESCHLAGEN (#{$fail} Fehler)")
exit($fail.zero? ? 0 : 1)
