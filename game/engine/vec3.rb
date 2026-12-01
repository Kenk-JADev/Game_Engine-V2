#encoding: utf-8
# ============================================================================
#  vec3.rb - wiederverwendbare 3D-Mathematik für Ruby-Spiele (B3D).
#
#  Bisher rechnete jedes Script 3D-Mathematik selbst (z. B. Pick.rot_x/y/z).
#  Dieses Modul bündelt Vektor- und Rotationsrechnung in EINER Konvention,
#  exakt passend zur Engine (src/math/math.h, Zeilenvektoren v' = v * M):
#
#    rotation_roll_pitch_yaw(rx,ry,rz) = Rx(rx) * Ry(ry) * Rz(rz)
#    Weltmatrix einer Box = S(size) * R(rx,ry,rz) * T(pos)
#
#  Vektoren sind [x, y, z]-Arrays (wie Node.position und Rune::Gfx.box).
#  Winkel sind Radiant. Die Rotation rot_x/rot_y/rot_z dreht einen Vektor mit
#  v * Rx bzw. v * Ry bzw. v * Rz (dieselbe Rechnung wie in pick.rb).
#
#  Kopflos testbar: ruby -I game/engine tools/vec3_test.rb
# ============================================================================

module Vec3
  module_function

  def add(a, b) = [a[0] + b[0], a[1] + b[1], a[2] + b[2]]
  def sub(a, b) = [a[0] - b[0], a[1] - b[1], a[2] - b[2]]
  def scale(a, s) = [a[0] * s, a[1] * s, a[2] * s]
  def mul(a, b) = [a[0] * b[0], a[1] * b[1], a[2] * b[2]]   # komponentenweise
  def dot(a, b) = a[0] * b[0] + a[1] * b[1] + a[2] * b[2]

  def cross(a, b)
    [a[1] * b[2] - a[2] * b[1],
     a[2] * b[0] - a[0] * b[2],
     a[0] * b[1] - a[1] * b[0]]
  end

  def length_sq(a) = dot(a, a)
  def length(a) = Math.sqrt(length_sq(a))
  def distance(a, b) = length(sub(a, b))

  def normalize(a)
    len = length(a)
    len <= 1e-8 ? [0.0, 0.0, 0.0] : scale(a, 1.0 / len)
  end

  def lerp(a, b, t) = [a[0] + (b[0] - a[0]) * t,
                       a[1] + (b[1] - a[1]) * t,
                       a[2] + (b[2] - a[2]) * t]

  # --- Rotationen (Zeilenvektor v * R, exakt wie Engine/Pick) --------------
  def rot_x(v, a)
    return v if a.abs < 1e-12
    c = Math.cos(a); s = Math.sin(a)
    [v[0], v[1] * c - v[2] * s, v[1] * s + v[2] * c]
  end

  def rot_y(v, a)
    return v if a.abs < 1e-12
    c = Math.cos(a); s = Math.sin(a)
    [v[0] * c + v[2] * s, v[1], -v[0] * s + v[2] * c]
  end

  def rot_z(v, a)
    return v if a.abs < 1e-12
    c = Math.cos(a); s = Math.sin(a)
    [v[0] * c - v[1] * s, v[0] * s + v[1] * c, v[2]]
  end

  # v * Rx(rx) * Ry(ry) * Rz(rz) — die Engine-Rotation eines Ortsvektors.
  def rotate(v, rot)
    rot_z(rot_y(rot_x(v, rot[0]), rot[1]), rot[2])
  end

  # --- 3x3-Rotationsmatrizen (Zeilenmajor, Array aus 3 Zeilen) -------------
  # Nur für die Komposition hierarchischer Drehungen nötig; skalierungsfrei.
  def mat_identity = [[1.0, 0.0, 0.0], [0.0, 1.0, 0.0], [0.0, 0.0, 1.0]]

  def mat_mul(a, b)
    Array.new(3) do |i|
      Array.new(3) do |j|
        a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j]
      end
    end
  end

  # R = Rx(rx) * Ry(ry) * Rz(rz), ausmultipliziert (siehe math.h).
  def mat_from_euler(rx, ry, rz)
    sx = Math.sin(rx); cx = Math.cos(rx)
    sy = Math.sin(ry); cy = Math.cos(ry)
    sz = Math.sin(rz); cz = Math.cos(rz)
    [[cy * cz, cy * sz, -sy],
     [sx * sy * cz - cx * sz, sx * sy * sz + cx * cz, sx * cy],
     [cx * sy * cz + sx * sz, cx * sy * sz - sx * cz, cx * cy]]
  end

  # Eine Zeile der Matrix auf einen Vektor anwenden (v * M).
  def mat_apply(v, m)
    [v[0] * m[0][0] + v[1] * m[1][0] + v[2] * m[2][0],
     v[0] * m[0][1] + v[1] * m[1][1] + v[2] * m[2][1],
     v[0] * m[0][2] + v[1] * m[1][2] + v[2] * m[2][2]]
  end

  # Euler-Winkel (rx,ry,rz) aus einer Rotationsmatrix zurückgewinnen.
  # Invers zu mat_from_euler; Gimbal-Lock (ry ≈ ±π/2) wird mit rz=0 aufgelöst.
  def euler_from_mat(m)
    sy = -m[0][2].clamp(-1.0, 1.0)
    ry = Math.asin(sy)
    cy = Math.cos(ry)
    if cy.abs > 1e-6
      rx = Math.atan2(m[1][2], m[2][2])
      rz = Math.atan2(m[0][1], m[0][0])
    elsif sy > 0
      rx = Math.atan2(m[1][0], m[1][1]); rz = 0.0
    else
      rx = Math.atan2(-m[1][0], m[1][1]); rz = 0.0
    end
    [rx, ry, rz]
  end

  # --- Hierarchische Transformation (Node-Szenengraph) ---------------------
  # Kind-lokale Transformation relativ zur Welt-Transformation des Elters.
  # parent = {pos:, rot:, scale:} (Welt), child lokal likewise. Ergebnis ist
  # die Welt-Transformation des Kindes. Rotations-Komposition über Matrizen,
  # Position exakt über die Eltern-Rotation; Skalierung komponentenweise
  # (bei rotierter, ungleichmäßiger Eltern-Skalierung eine bewusste Näherung).
  def compose(parent_pos, parent_rot, parent_scale, child_pos, child_rot, child_scale)
    world_scale = mul(parent_scale, child_scale)
    world_pos = add(parent_pos, rotate(mul(child_pos, parent_scale), parent_rot))
    parent_mat = mat_from_euler(*parent_rot)
    child_mat = mat_from_euler(*child_rot)
    world_rot = euler_from_mat(mat_mul(child_mat, parent_mat))
    [world_pos, world_rot, world_scale]
  end

  # Lokal -> Welt eines Punktes in einem Node (Skalierung, Rotation, Versatz).
  def transform_point(point, pos, rot, scale)
    add(rotate(mul(point, scale), rot), pos)
  end
end
