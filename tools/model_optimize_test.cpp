// ============================================================================
//  3D-Optimierung: Modelle aufbereiten, LOD bauen, Zeichenbefehle bündeln.
//
//     g++ -std=c++20 -O2 -Wall -Wextra -Werror -Isrc
//         tools/model_optimize_test.cpp -o model_optimize_test
//     ./model_optimize_test
//
//  Geprüft wird die Naht, die ein Modell von "Modelldatei aus dem Netz" zu
//  "bezahlbares Objekt in der 3D-Karte" macht:
//    1. Ursprung/Standfläche (Pivot, XZ-Mitte, Min-Y = 0)
//    2. Wunschhöhe in Metern
//    3. Verschweissen doppelter Vertices ohne Verlust harter Kanten
//    4. Degenerate entfernen
//    5. Normalen flächengewichtet berechnen
//    6. LOD durch Vertex-Cluster (Dreieckszahl sinkt, Silhouette bleibt grob)
//    7. Sichtbarkeit (Kugel vs. Sichtkegel, konservativ)
//    8. Zeichenbefehle bündeln (weniger Textur-/Mesh-Wechsel, stabile Reihenfolge)
//  Kein D3D, kein Fenster: reine Kopfrechnung auf ModelData/DrawCmd.
// ============================================================================

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "gfx/draw_batch.h"
#include "gfx/model_loader.h"
#include "gfx/model_optimize.h"

using namespace rune;
using namespace rune::gfx;

namespace {

int g_fail = 0;
int g_ok = 0;

void check(const char* name, bool ok) {
    if (ok) {
        ++g_ok;
        std::printf("  ok   %s\n", name);
    } else {
        ++g_fail;
        std::printf("  FAIL %s\n", name);
    }
}

bool near(float a, float b, float eps = 1e-4f) { return std::fabs(a - b) <= eps; }

// Würfel mit 8 Ecken als 36 Indizes - absichtlich mit doppelten Vertices
// (jede Fläche eigene Ecke), so wie ein OBJ aus einem Modellierer aussieht.
ModelData cube_with_duplicates(float size, float offset_x, float offset_y) {
    ModelData m;
    const math::Vec3 corners[8] = {
        {0, 0, 0}, {size, 0, 0}, {size, size, 0}, {0, size, 0},
        {0, 0, size}, {size, 0, size}, {size, size, size}, {0, size, size}};
    const int faces[6][4] = {
        {0, 1, 2, 3}, {4, 5, 6, 7}, {0, 1, 5, 4},
        {1, 2, 6, 5}, {2, 3, 7, 6}, {3, 0, 4, 7}};
    for (const auto& f : faces) {
        const std::uint32_t base = static_cast<std::uint32_t>(m.verts.size());
        for (int k = 0; k < 4; ++k) {
            const math::Vec3 p = corners[f[k]];
            MeshVertex v{};
            v.pos = math::Vec3{p.x + offset_x, p.y + offset_y, p.z};
            v.nrm = math::Vec3{0, 0, 0};
            v.col = math::Vec3{1, 1, 1};
            v.uv[0] = v.uv[1] = 0.0f;
            m.verts.push_back(v);
        }
        // Quad in zwei Dreiecke (Fan), wie parse_obj.
        const std::uint32_t i0 = base, i1 = base + 1, i2 = base + 2, i3 = base + 3;
        m.indices.insert(m.indices.end(), {i0, i1, i2, i0, i2, i3});
    }
    return m;
}

} // namespace

int main() {
    std::printf("== 1. Ursprung und Standfläche ==\n");
    {
        ModelData m = cube_with_duplicates(2.0f, 10.0f, 5.0f);
        ModelBounds before;
        model_bounds(m, before);
        model_move_to_origin(m);
        ModelBounds after;
        model_bounds(m, after);
        check("Min-Y liegt auf 0 (Standfläche)",
              near(after.min.y, 0.0f) && near(after.max.y, 2.0f));
        check("XZ-Mittelpunkt liegt auf (0,0)",
              near((after.min.x + after.max.x) * 0.5f, 0.0f) &&
              near((after.min.z + after.max.z) * 0.5f, 0.0f));
        check("Größe bleibt erhalten",
              near(after.max.x - after.min.x, 2.0f) && near(after.max.z - after.min.z, 2.0f));
    }
    {
        // Pivot: Drehpunkt an der Unterkante (Modellierer-Konvention für Türen).
        ModelData m = cube_with_duplicates(1.0f, 0.0f, 0.0f);
        const float pivot[3] = {0.5f, 0.0f, 0.5f};
        model_move_to_origin(m, math::Vec3{pivot[0], pivot[1], pivot[2]});
        ModelBounds b;
        model_bounds(m, b);
        check("Pivot wird vor dem Zentrieren abgezogen",
              near((b.min.x + b.max.x) * 0.5f, 0.0f) && near(b.min.y, 0.0f));
    }

    std::printf("== 2. Wunschhöhe in Metern ==\n");
    {
        ModelData m = cube_with_duplicates(4.0f, 0, 0);
        check("Wunschhöhe 1.8 m skaliert", model_fit_height(m, 1.8f));
        ModelBounds b;
        model_bounds(m, b);
        check("Höhe = 1.8 m", near(b.max.y - b.min.y, 1.8f, 1e-3f));
        check("Breite skaliert mit", near(b.max.x - b.min.x, 1.8f, 1e-3f));
        check("Höhe 0 wird abgelehnt", !model_fit_height(m, 0.0f));
        ModelData leer;
        check("leeres Modell wird abgelehnt", !model_fit_height(leer, 1.0f));
    }

    std::printf("== 3. Doppelte Vertices verschweissen ==\n");
    {
        ModelData m = cube_with_duplicates(2.0f, 0, 0);
        const std::size_t before_verts = m.verts.size();
        const std::size_t before_idx = m.indices.size();
        const std::size_t saved = model_weld_vertices(m);
        check("24 -> 8 Vertices (jede Ecke einmal)", m.verts.size() == 8 && saved == 16);
        check("Dreieckszahl unverändert", m.indices.size() == before_idx && before_idx == 36);
        check("alle Indizes im Bereich", [&] {
            for (auto i : m.indices) if (i >= m.verts.size()) return false;
            return true;
        }());
        check("Vertex-Anzahl nimmt ab (before > after)", before_verts > m.verts.size());
        check("zweiter Lauf ändert nichts", model_weld_vertices(m) == 0);
    }
    {
        // Harte Kante: gleiche Position, andere UV -> bleibt getrennt.
        ModelData m;
        MeshVertex a{};
        a.col = math::Vec3{1, 1, 1};
        a.uv[0] = 0.0f;
        MeshVertex b = a;
        b.uv[0] = 0.5f;
        m.verts = {a, b};
        m.indices = {0, 1, 0};
        check("andere UV bleibt ein eigener Vertex", model_weld_vertices(m) == 0 && m.verts.size() == 2);
    }

    std::printf("== 4. Degenerate entfernen ==\n");
    {
        ModelData m;
        m.verts.resize(3);
        for (auto& v : m.verts) { v.col = math::Vec3{1, 1, 1}; }
        m.indices = {0, 1, 2, 0, 0, 1, 1, 2, 9};
        check("zwei kaputte Dreiecke entfernt", model_drop_degenerate(m) == 2);
        check("gültiges Dreieck bleibt", m.indices.size() == 3);
    }

    std::printf("== 5. Normalen berechnen ==\n");
    {
        ModelData m;
        const char* obj = "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n";
        std::string err;
        check("OBJ ohne Normalen parsebar", parse_obj(obj, m, err));
        model_recompute_normals(m);
        check("Flächennormale zeigt in +z", near(m.verts[0].nrm.z, 1.0f, 1e-3f));
        check("Normale ist normiert", near(std::sqrt(m.verts[1].nrm.x * m.verts[1].nrm.x +
                                                    m.verts[1].nrm.y * m.verts[1].nrm.y +
                                                    m.verts[1].nrm.z * m.verts[1].nrm.z), 1.0f, 1e-3f));
    }

    std::printf("== 6. LOD durch Vertex-Cluster ==\n");
    {
        ModelData m = cube_with_duplicates(2.0f, 0, 0);
        model_weld_vertices(m);
        // Ein 3x3x3-Gitter (27 Ecken, 8 Wuerfel) mit Zellweite ~1.4 m:
        // 8 Ecken bleiben, Dreiecke werden weniger.
        ModelData gitter;
        for (int z = 0; z <= 2; ++z) {
            for (int y = 0; y <= 2; ++y) {
                for (int x = 0; x <= 2; ++x) {
                    MeshVertex v{};
                    v.pos = math::Vec3{static_cast<float>(x), static_cast<float>(y), static_cast<float>(z)};
                    v.nrm = math::Vec3{0, 1, 0};
                    v.col = math::Vec3{1, 1, 1};
                    gitter.verts.push_back(v);
                }
            }
        }
        const auto idx = [](int x, int y, int z) {
            return static_cast<std::uint32_t>(x + y * 3 + z * 9);
        };
        for (int z = 0; z < 2; ++z) {
            for (int y = 0; y < 2; ++y) {
                for (int x = 0; x < 2; ++x) {
                    const std::uint32_t a = idx(x, y, z), b = idx(x + 1, y, z);
                    const std::uint32_t c = idx(x + 1, y + 1, z), d = idx(x, y + 1, z);
                    gitter.indices.insert(gitter.indices.end(), {a, b, c, a, c, d});
                }
            }
        }
        const ModelData lod = model_cluster_lod(gitter, 1.4f);
        check("LOD hat weniger Dreiecke", lod.indices.size() < gitter.indices.size() && !lod.indices.empty());
        check("LOD hat weniger Vertices", lod.verts.size() < gitter.verts.size() && !lod.verts.empty());
        check("LOD ist nicht leer", !lod.verts.empty() && !lod.indices.empty());
        const ModelData zu_grob = model_cluster_lod(m, 3.0f);
        check("zu grobe Zelle -> LOD verworfen statt unsichtbar",
              zu_grob.verts.empty() && zu_grob.indices.empty());
        ModelBounds b;
        model_bounds(lod, b);
        check("LOD enthält keine entarteten Dreiecke (nie unsichtbare Flächen)",
              [&] {
                  for (std::size_t i = 0; i + 2 < lod.indices.size(); i += 3) {
                      const auto a = lod.indices[i], b = lod.indices[i + 1], c = lod.indices[i + 2];
                      if (a == b || b == c || a == c) return false;
                  }
                  return true;
              }());
        check("LOD bleibt in der Hülle des Modells",
              b.min.x >= -0.01f && b.max.x <= 2.01f && b.min.y >= -0.01f && b.max.y <= 2.01f);
        const ModelData same = model_cluster_lod(m, 0.0f);
        check("Zellweite 0 = nur weld+tidy (Dreiecke bleiben)", same.indices.size() == m.indices.size());
    }

    std::printf("== 7. Sichtbarkeit (konservativ) ==\n");
    {
        ViewFrustum leer;
        check("ohne Pyramide ist alles sichtbar", model_sphere_in_view(leer, math::Vec3{0, 0, 0}, 1.0f));
        const math::Mat4 vp = math::mul(math::look_to_lh(math::Vec3{0, 0, -10}, math::Vec3{0, 0, 1},
                                                         math::Vec3{0, 1, 0}),
                                        math::perspective_fov_lh(1.0f, 1.0f, 0.1f, 100.0f));
        const ViewFrustum f = view_frustum_from_vp(vp);
        check("Pyramide ist gültig", f.valid);
        check("Kugel vor der Kamera sichtbar",
              model_sphere_in_view(f, math::Vec3{0, 0, 2}, 1.0f));
        check("Kugel weit außerhalb unsichtbar",
              !model_sphere_in_view(f, math::Vec3{0, 0, 400}, 1.0f));
        check("Kugel hinter der Kamera unsichtbar",
              !model_sphere_in_view(f, math::Vec3{0, 0, -40}, 1.0f));
        check("Kugel am Rand: Radius rettet sie",
              model_sphere_in_view(f, math::Vec3{0, 0, -6.05f}, 6.0f));
        check("Box-Radius = halbe Raumdiagonale",
              near(model_cmd_radius(math::Vec3{2, 2, 2}), std::sqrt(3.0f)));
    }

    std::printf("== 8. Zeichenbefehle bündeln ==\n");
    {
        std::vector<DrawCmd> cmds(6);
        const int tex[] = {3, 1, 3, 1, 3, 1};
        for (int i = 0; i < 6; ++i) {
            cmds[i].tex = tex[i];
            cmds[i].pos = math::Vec3{static_cast<float>(i), 0, 5};
            cmds[i].size = math::Vec3{1, 1, 1};
            cmds[i].color = math::Vec4{1, 1, 1, 1};
        }
        const int switches = model_draw_command_batches(cmds, math::Vec3{0, 0, 0});
        check("6 Befehle mit 2 Texturen -> 2 Wechsel", switches == 2);
        check("gleiche Textur ist benachbart",
              cmds[0].tex == cmds[2].tex && cmds[3].tex == cmds[5].tex);
        check("Reihenfolge bleibt stabil (Tiefe steigt)", cmds[0].pos.x < cmds[2].pos.x);
        check("keine Befehle -> 0", model_draw_command_batches(cmds, math::Vec3{}) == 0 ||
                                    (cmds.clear(), model_draw_command_batches(cmds, math::Vec3{}) == 0));

        // Durchsichtiges gehört hinter Deckendes derselben Textur.
        std::vector<DrawCmd> alpha(2);
        alpha[0].tex = 2;
        alpha[0].color = math::Vec4{1, 1, 1, 0.5f};
        alpha[0].size = math::Vec3{1, 1, 1};
        alpha[1].tex = 2;
        alpha[1].color = math::Vec4{1, 1, 1, 1.0f};
        alpha[1].size = math::Vec3{1, 1, 1};
        model_draw_command_batches(alpha, math::Vec3{});
        check("deckend vor durchsichtig", alpha[0].color.w == 1.0f && alpha[1].color.w == 0.5f);
    }
    {
        std::vector<MeshCmd> meshes(4);
        const int ids[] = {2, 2, 1, 1};
        const int tex[] = {5, 4, 5, 4};
        for (int i = 0; i < 4; ++i) {
            meshes[i].mesh = ids[i];
            meshes[i].tex = tex[i];
            meshes[i].pos = math::Vec3{0, 0, static_cast<float>(i)};
            meshes[i].size = math::Vec3{1, 1, 1};
            meshes[i].color = math::Vec4{1, 1, 1, 1};
        }
        const int switches = model_mesh_instance_batches(meshes, math::Vec3{});
        check("Mesh-Instanzen nach Mesh+Textur gruppiert", switches == 4);
        check("Mesh 1 vor Mesh 2 (aufsteigend)",
              meshes[0].mesh == 1 && meshes[2].mesh == 2);
        check("innerhalb eines Meshes steigt die Textur",
              meshes[0].mesh == meshes[1].mesh && meshes[0].tex < meshes[1].tex &&
              meshes[2].mesh == meshes[3].mesh && meshes[2].tex < meshes[3].tex);
    }

    std::printf("== 9. Komplettlauf model_prepare ==\n");
    {
        ModelData m = cube_with_duplicates(2.0f, 4.0f, 4.0f);
        float pivot[3] = {0, 0, 0};
        const ModelFixResult r = model_prepare(m, pivot);
        check("prepare meldet Erfolg", r.ok);
        check("prepare verschweisst", r.welded == 16);
        check("prepare berechnet Normalen", r.normals_fixed);
        ModelBounds b;
        model_bounds(m, b);
        check("prepare legt das Modell auf den Boden", near(b.min.y, 0.0f));
        check("Statistik nennt Vertices und Dreiecke", model_stats(m).find("Vertices") != std::string::npos);

        ModelData leer;
        check("leeres Modell: prepare meldet Fehler", !model_prepare(leer).ok);
    }

    if (g_fail == 0) {
        std::printf("\nMODEL-OPTIMIZE-TEST OK (%d Prüfungen)\n", g_ok);
        return 0;
    }
    std::printf("\nMODEL-OPTIMIZE-TEST FEHLGESCHLAGEN (%d Fehler, %d ok)\n", g_fail, g_ok);
    return 1;
}
