#pragma once
// ============================================================================
//  Zeichen-Aufrufe sammeln und in Reihenfolge bringen (3D-Optimierungspaket).
//
//  Der Renderer bekommt pro Frame viele `push_box`/`push_mesh`. Bisher wurde
//  JEDE Box einzeln gezeichnet: Konstantpuffer neu mappen, DrawIndexed rufen.
//  Bei hunderten „Bäumen, Zäunen, Laternen" kostet das mehr CPU als die Pixel.
//  Außerdem wurde bei jedem Wechsel der Textur neu gebunden (häufig hin und
//  her), und es gab keine Sichtbarkeitsprüfung: auch was hinter der Kamera
//  oder 300 m im Nebel steht, wurde mitgeschickt.
//
//  Dieser Header ist die portable Sortier-/Filterstelle dafür:
//    model_draw_command_batches()  -> Aufrufe so umsortieren, dass gleiche
//                                     Textur + gleiches Mesh benachbart sind
//                                     (ein Texturbinden, weniger Zustands-
//                                     wechsel), stabile Reihenfolge innerhalb
//                                     einer Gruppe (beschriftende Deko bleibt
//                                     deckungsgleich).
//    model_sphere_in_view()        -> Kugel-vs-Kegelstumpf-Test gegen die
//                                     Sichtpyramide, Tiefenbereich inklusive.
//                                     Billig, konservativ, tut nie weh.
//
//  Kein D3D, keine Windows-Typen - kopflos testbar. Der Renderer ruft nur die
//  Ergebnisse ab (`DrawCmd`/`MeshCmd` sind reine PODs aus renderer.h).
// ============================================================================

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

#include "gfx/draw_cmd.h"
#include "math/math.h"

namespace rune::gfx {

// Sortierschlüssel: Textur zuerst (Bindings sind teuer), dann Mesh (eigener
// Vertexbuffer), dann Deckkraft (durchsichtiges zuletzt), dann Frontalabstand
// (nah zuerst - bessere Early-Z-Auslastung). `order` hält die Eingabe-
// reihenfolge für einen stabilen Rest.
struct DrawBatchKey {
    int      texture = -1;
    int      mesh = -1;
    int      blend = 0;      // 0 = deckend, 1 = Alpha < 255
    float    depth = 0.0f;   // Abstand Kamera -> Objektmitte
    std::size_t order = 0;
    // Bei Mesh-Instanzen ist der Vertexbuffer der teure Wechsel (eigener Buffer),
    // bei Welt-Boxen die Textur. mesh_first dreht die Priorität entsprechend;
    // beide Schlüssel einer Sortierung tragen denselben Wert.
    bool     mesh_first = false;

    bool operator<(const DrawBatchKey& o) const {
        if (mesh_first) {
            if (mesh != o.mesh) return mesh < o.mesh;
            if (texture != o.texture) return texture < o.texture;
        } else {
            if (texture != o.texture) return texture < o.texture;
            if (mesh != o.mesh) return mesh < o.mesh;
        }
        if (blend != o.blend) return blend < o.blend;
        if (std::fabs(depth - o.depth) > 1e-4f) return depth < o.depth;
        return order < o.order;
    }
};

// Eine Kugel im Weltraum gegen einen Kegelstumpf (Sichtpyramide in Welträumen
// oder Lichtraum - der Test nimmt nur die Ebenen entgegen).
struct ViewFrustum {
    // 6 Ebenen als n·x + d = 0, normiert (n zeigt nach innen).
    float plane[6][4] = {};
    bool  valid = false;
};

inline ViewFrustum view_frustum_from_vp(const math::Mat4& vp) {
    ViewFrustum f;
    const float* m = vp.m;   // row-major, Zeilenvektoren: clip = v * M
    // Ebenen aus den Zeilen: links/rechts/unten/oben/nah/fern.
    const float rows[6][4] = {
        {m[0] + m[3], m[4] + m[7], m[8] + m[11], m[12] + m[15]},    // links
        {m[3] - m[0], m[7] - m[4], m[11] - m[8], m[15] - m[12]},    // rechts
        {m[1] + m[3], m[5] + m[7], m[9] + m[11], m[13] + m[15]},    // unten
        {m[3] - m[1], m[7] - m[5], m[11] - m[9], m[15] - m[13]},    // oben
        {m[2], m[6], m[10], m[14]},                                  // nah
        {m[3] - m[2], m[7] - m[6], m[11] - m[10], m[15] - m[14]},    // fern
    };
    bool ok = true;
    for (int i = 0; i < 6; ++i) {
        const float len = std::sqrt(rows[i][0] * rows[i][0] + rows[i][1] * rows[i][1] +
                                    rows[i][2] * rows[i][2]);
        if (!(len > 1e-8f)) { ok = false; break; }
        for (int k = 0; k < 4; ++k) f.plane[i][k] = rows[i][k] / len;
    }
    f.valid = ok;
    return f;
}

// Kugel gegen alle Ebenen; false = sicher außerhalb (nie fälschlich weg).
inline bool model_sphere_in_view(const ViewFrustum& f, const math::Vec3& center, float radius) {
    if (!f.valid) return true;
    const float r = std::fabs(radius);
    for (int i = 0; i < 6; ++i) {
        const float d = f.plane[i][0] * center.x + f.plane[i][1] * center.y +
                        f.plane[i][2] * center.z + f.plane[i][3];
        if (d < -r) return false;
    }
    return true;
}

// Kugel um die Objektmitte: Boxen sind achsenparallel skaliert, die halbe
// Raumdiagonale ist die sichere Hülle.
inline float model_cmd_radius(const math::Vec3& size) {
    const float hx = std::fabs(size.x) * 0.5f;
    const float hy = std::fabs(size.y) * 0.5f;
    const float hz = std::fabs(size.z) * 0.5f;
    return std::sqrt(hx * hx + hy * hy + hz * hz);
}

// Sortiert DrawCmds in-place für weniger Textur-/Zustandswechsel. Mutiert nur
// die Reihenfolge, nie die Befehle. Liefert die Zahl der Texturwechsel im
// Ergebnis (1 = alles unter einer Textur, 0 = keine Befehle) - für Log/Tests.
inline int model_draw_command_batches(std::vector<DrawCmd>& cmds, const math::Vec3& eye) {
    if (cmds.empty()) return 0;
    std::vector<std::size_t> idx(cmds.size());
    for (std::size_t i = 0; i < idx.size(); ++i) idx[i] = i;
    std::vector<DrawBatchKey> keys(cmds.size());
    for (std::size_t i = 0; i < cmds.size(); ++i) {
        const DrawCmd& c = cmds[i];
        const math::Vec3 mid{c.pos.x, c.pos.y, c.pos.z};
        const float dx = mid.x - eye.x, dy = mid.y - eye.y, dz = mid.z - eye.z;
        DrawBatchKey k;
        k.texture = c.tex;
        k.mesh = -1;
        k.blend = c.color.w < 0.999f ? 1 : 0;
        k.depth = std::sqrt(dx * dx + dy * dy + dz * dz);
        k.order = i;
        keys[i] = k;
    }
    std::sort(idx.begin(), idx.end(), [&](std::size_t a, std::size_t b) { return keys[a] < keys[b]; });
    std::vector<DrawCmd> out;
    out.reserve(cmds.size());
    for (std::size_t i : idx) out.push_back(cmds[i]);
    cmds.swap(out);
    int switches = 0;
    int last = -12345;
    for (const DrawCmd& c : cmds) {
        if (c.tex != last) { ++switches; last = c.tex; }
    }
    return switches;
}

// Dasselbe für Mesh-Instanzen (Meshes haben einen eigenen Vertexbuffer):
// erst Mesh, dann Textur, dann Deckkraft, dann Tiefe.
inline int model_mesh_instance_batches(std::vector<MeshCmd>& cmds, const math::Vec3& eye) {
    if (cmds.empty()) return 0;
    std::vector<std::size_t> idx(cmds.size());
    for (std::size_t i = 0; i < idx.size(); ++i) idx[i] = i;
    std::vector<DrawBatchKey> keys(cmds.size());
    for (std::size_t i = 0; i < cmds.size(); ++i) {
        const MeshCmd& c = cmds[i];
        const float dx = c.pos.x - eye.x, dy = c.pos.y - eye.y, dz = c.pos.z - eye.z;
        DrawBatchKey k;
        k.mesh = c.mesh;
        k.texture = c.tex;
        k.mesh_first = true;
        k.blend = c.color.w < 0.999f ? 1 : 0;
        k.depth = std::sqrt(dx * dx + dy * dy + dz * dz);
        k.order = i;
        keys[i] = k;
    }
    std::sort(idx.begin(), idx.end(), [&](std::size_t a, std::size_t b) { return keys[a] < keys[b]; });
    std::vector<MeshCmd> out;
    out.reserve(cmds.size());
    for (std::size_t i : idx) out.push_back(cmds[i]);
    cmds.swap(out);
    int switches = 0;
    int last_mesh = -12345, last_tex = -12345;
    for (const MeshCmd& c : cmds) {
        if (c.mesh != last_mesh || c.tex != last_tex) { ++switches; last_mesh = c.mesh; last_tex = c.tex; }
    }
    return switches;
}

} // namespace rune::gfx
