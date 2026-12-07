#pragma once
// ============================================================================
//  Model-Optimierung (3D-Optimierungspaket, portabel, kein D3D).
//
//  Warum: Ein OBJ aus einem Modellierer ist für die Engine-Runtime ungeeignet -
//  es hat doppelte Vertices an jeder Kante (harter Bruch von Vertex-Batching),
//  teils sehr große oder weit vom Ursprung liegende Koordinaten (wird hinter
//  der Kamera geclippt oder flackert), und es hat keine Normalen bzw. falsch
//  orientierte Windung. Das hier ist die eine Stelle, die ein Modell vor dem
//  Hochladen in den Speicher aufräumt:
//
//   1. move_to_origin  - Modell auf seine Standfläche legen (Min-Y = 0) und
//                        den XZ-Mittelpunkt auf (0,0). Danach ist "Instanz
//                        platzieren" = "Node-Position = Fußpunkt" (wie die
//                        Boxen des Editors), Größe in Metern.
//   2. fit_height      - Modell auf eine Wunschhöhe in Metern skalieren.
//   3. weld_vertices   - identische Vertices (Position, Normale, UV, Farbe)
//                        zusammenlegen und Indizes umschreiben, Ungenutztes
//                        entfernen.
//   4. recompute_normals - flächengewichtete Normale je Vertex (glatt, wie
//                        OBJ ohne "s" / Auto-Smooth).
//   5. generate_lod    - grobere Stufen durch Vertex-Cluster (Grid-Snap auf
//                        eine Zellweite) für Distanz-LOD.
//
//  Alles reine Funktionen auf ModelData (gfx/model_loader.h), also kopflos
//  testbar (tools/model_optimize_test.cpp). Der Renderer ruft nur das Ergebnis.
//
//  Bewusste Grenzen: kein Quadrik-Fehler-Clustering, keine UV-Entfaltung und
//  keine echte Kanten-Kollaps-Vereinfachung (das braucht Kanten-Topologie und
//  ist für Deko-Gebäude nicht nötig). Cluster-LOD erhält die Silhouette
//  ausreichend für Objekte in Distanz.
// ============================================================================

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "gfx/mesh_vertex.h"
#include "gfx/model_loader.h"

namespace rune::gfx {

// Ein Modell darf nicht ins Unendliche wachsen; die Werte sind Meter.
inline constexpr float MODEL_MAX_EXTENT = 100000.0f;

struct ModelBounds {
    math::Vec3 min{};
    math::Vec3 max{};
};

inline bool model_bounds(const ModelData& data, ModelBounds& out) {
    if (data.verts.empty()) return false;
    out.min = out.max = data.verts[0].pos;
    for (const MeshVertex& v : data.verts) {
        if (!std::isfinite(v.pos.x) || !std::isfinite(v.pos.y) || !std::isfinite(v.pos.z)) return false;
        out.min.x = std::min(out.min.x, v.pos.x);
        out.min.y = std::min(out.min.y, v.pos.y);
        out.min.z = std::min(out.min.z, v.pos.z);
        out.max.x = std::max(out.max.x, v.pos.x);
        out.max.y = std::max(out.max.y, v.pos.y);
        out.max.z = std::max(out.max.z, v.pos.z);
    }
    return true;
}

inline math::Vec3 model_center(const ModelBounds& b) {
    return math::Vec3{(b.min.x + b.max.x) * 0.5f,
                      (b.min.y + b.max.y) * 0.5f,
                      (b.min.z + b.max.z) * 0.5f};
}

inline math::Vec3 model_extent(const ModelBounds& b) {
    return math::Vec3{b.max.x - b.min.x, b.max.y - b.min.y, b.max.z - b.min.z};
}

// ---------------------------------------------------------------------------
//  1. Auf den Ursprung legen: Min-Y auf 0 (Standfläche), XZ-Mittelpunkt auf 0.
//     Ein optionaler Pivot (x, y, z) in OBJ-Einheiten wird VORHER abgezogen -
//     so kann ein Modellierer den Drehpunkt einer Tür selbst bestimmen.
// ---------------------------------------------------------------------------
inline void model_move_to_origin(ModelData& data, math::Vec3 pivot = math::Vec3{0, 0, 0}) {
    for (MeshVertex& v : data.verts) {
        v.pos.x -= pivot.x;
        v.pos.y -= pivot.y;
        v.pos.z -= pivot.z;
    }
    ModelBounds b;
    if (!model_bounds(data, b)) return;
    const float dx = -(b.min.x + b.max.x) * 0.5f;
    const float dz = -(b.min.z + b.max.z) * 0.5f;
    const float dy = -b.min.y;
    for (MeshVertex& v : data.verts) {
        v.pos.x += dx;
        v.pos.y += dy;
        v.pos.z += dz;
    }
}

// 3. Auf eine Wunschhöhe (Meter) skalieren. h <= 0 oder leeres Modell: nichts.
inline bool model_fit_height(ModelData& data, float wanted_height) {
    ModelBounds b;
    if (!model_bounds(data, b) || wanted_height <= 0.0f) return false;
    const float h = b.max.y - b.min.y;
    if (h <= 1e-6f) return false;
    const float s = wanted_height / h;
    if (s * (b.max.x - b.min.x) > MODEL_MAX_EXTENT || s * (b.max.z - b.min.z) > MODEL_MAX_EXTENT) return false;
    for (MeshVertex& v : data.verts) {
        v.pos.x *= s;
        v.pos.y *= s;
        v.pos.z *= s;
    }
    return true;
}

// ---------------------------------------------------------------------------
//  3. Identische Vertices zusammenlegen. Schlüssel: alle Attribute bitgleich -
//     ein Vertex mit anderer Normale/UV bleibt getrennt (harte Kante).
// ---------------------------------------------------------------------------
namespace detail {

inline std::uint32_t fbits(float f) {
    std::uint32_t u = 0;
    static_assert(sizeof(u) == sizeof(f), "float != uint32");
    std::memcpy(&u, &f, sizeof(u));
    return u;
}

inline bool same_bits(float a, float b) { return fbits(a) == fbits(b); }

inline bool same_vertex(const MeshVertex& a, const MeshVertex& b) {
    return same_bits(a.pos.x, b.pos.x) && same_bits(a.pos.y, b.pos.y) && same_bits(a.pos.z, b.pos.z) &&
           same_bits(a.nrm.x, b.nrm.x) && same_bits(a.nrm.y, b.nrm.y) && same_bits(a.nrm.z, b.nrm.z) &&
           same_bits(a.col.x, b.col.x) && same_bits(a.col.y, b.col.y) && same_bits(a.col.z, b.col.z) &&
           same_bits(a.uv[0], b.uv[0]) && same_bits(a.uv[1], b.uv[1]) &&
           same_bits(a.uv2[0], b.uv2[0]) && same_bits(a.uv2[1], b.uv2[1]) &&
           same_bits(a.blend, b.blend);
}

struct VertexKey {
    std::uint32_t f[15];
    bool operator<(const VertexKey& o) const {
        for (int i = 0; i < 15; ++i) {
            if (f[i] != o.f[i]) return f[i] < o.f[i];
        }
        return false;
    }
};

inline VertexKey key_of(const MeshVertex& v) {
    return VertexKey{{fbits(v.pos.x), fbits(v.pos.y), fbits(v.pos.z),
                      fbits(v.nrm.x), fbits(v.nrm.y), fbits(v.nrm.z),
                      fbits(v.col.x), fbits(v.col.y), fbits(v.col.z),
                      fbits(v.uv[0]), fbits(v.uv[1]),
                      fbits(v.uv2[0]), fbits(v.uv2[1]),
                      fbits(v.blend), 0u}};
}

} // namespace detail

// Liefert die Zahl der eingesparten Vertices (0 = nichts zu tun).
inline std::size_t model_weld_vertices(ModelData& data) {
    if (data.verts.empty()) return 0;
    std::map<detail::VertexKey, std::uint32_t> map;
    std::vector<MeshVertex> out;
    std::vector<std::uint32_t> remap(data.verts.size(), 0u);
    out.reserve(data.verts.size());
    for (std::size_t i = 0; i < data.verts.size(); ++i) {
        const detail::VertexKey k = detail::key_of(data.verts[i]);
        auto it = map.find(k);
        if (it == map.end()) {
            const std::uint32_t idx = static_cast<std::uint32_t>(out.size());
            map.emplace(k, idx);
            out.push_back(data.verts[i]);
            remap[i] = idx;
        } else {
            remap[i] = it->second;
        }
    }
    const std::size_t saved = data.verts.size() - out.size();
    if (saved == 0) return 0;

    for (std::uint32_t& index : data.indices) {
        if (index < remap.size()) index = remap[index];
    }
    data.verts.swap(out);
    return saved;
}

// Entfernt Dreiecke mit doppelten Indizes (Degenerate) und solche, deren
// Indizes außerhalb liegen. Liefert die Zahl der entfernten Dreiecke.
inline std::size_t model_drop_degenerate(ModelData& data) {
    std::vector<std::uint32_t> keep;
    keep.reserve(data.indices.size());
    std::size_t dropped = 0;
    const std::size_t n = data.verts.size();
    for (std::size_t i = 0; i + 2 < data.indices.size(); i += 3) {
        const std::uint32_t a = data.indices[i], b = data.indices[i + 1], c = data.indices[i + 2];
        if (a >= n || b >= n || c >= n || a == b || b == c || a == c) {
            ++dropped;
            continue;
        }
        keep.push_back(a); keep.push_back(b); keep.push_back(c);
    }
    if (dropped > 0) data.indices.swap(keep);
    return dropped;
}

// ---------------------------------------------------------------------------
//  4. Normalen neu berechnen, flächengewichtet (Kreuzprodukt-Betrag = Fläche).
//     Danach normalisiert. Nur für Modelle ohne Normalen sinnvoll; die
//     Funktion überschreibt bewusst.
// ---------------------------------------------------------------------------
inline void model_recompute_normals(ModelData& data) {
    for (MeshVertex& v : data.verts) v.nrm = math::Vec3{0, 0, 0};
    const std::size_t n = data.verts.size();
    for (std::size_t i = 0; i + 2 < data.indices.size(); i += 3) {
        const std::uint32_t ia = data.indices[i], ib = data.indices[i + 1], ic = data.indices[i + 2];
        if (ia >= n || ib >= n || ic >= n) continue;
        const math::Vec3 a = data.verts[ia].pos, b = data.verts[ib].pos, c = data.verts[ic].pos;
        // Linkshändige Engine-Konvention: Flächennormale aus (b-a) x (c-a).
        const math::Vec3 fn = math::cross(math::sub(b, a), math::sub(c, a));
        data.verts[ia].nrm = math::add(data.verts[ia].nrm, fn);
        data.verts[ib].nrm = math::add(data.verts[ib].nrm, fn);
        data.verts[ic].nrm = math::add(data.verts[ic].nrm, fn);
    }
    for (MeshVertex& v : data.verts) {
        v.nrm = math::normalize(v.nrm);
        if (v.nrm.x == 0.0f && v.nrm.y == 0.0f && v.nrm.z == 0.0f) v.nrm = math::Vec3{0, 1, 0};
    }
}

// ---------------------------------------------------------------------------
//  5. Distanz-LOD durch Vertex-Cluster: Jede Zelle der Weite `cell` bekommt
//     einen Stellvertreter (Mittelwert der Position). Dreiecke, die in einer
//     Zelle zusammenfallen, entfallen; Dreiecke mit zwei gleichen Ecken
//     ebenfalls. `cell` <= 0 = nur weld+tidy.
// ---------------------------------------------------------------------------
inline ModelData model_cluster_lod(const ModelData& src, float cell) {
    ModelData out;
    if (src.verts.empty()) return out;
    if (cell <= 1e-6f) {
        out = src;
        model_weld_vertices(out);
        model_drop_degenerate(out);
        return out;
    }
    // Für gültige Zellenweite: Ursprung auf Min ziehen, damit negative Werte
    // nicht in floor() auf zwei Seiten derselben Zelle landen.
    ModelBounds b;
    if (!model_bounds(src, b)) return out;
    struct CellKey { long long x, y, z; bool operator<(const CellKey& o) const {
        if (x != o.x) return x < o.x;
        if (y != o.y) return y < o.y;
        return z < o.z;
    } };
    const auto cell_of = [&](const math::Vec3& p) {
        return CellKey{static_cast<long long>(std::floor((p.x - b.min.x) / cell)),
                       static_cast<long long>(std::floor((p.y - b.min.y) / cell)),
                       static_cast<long long>(std::floor((p.z - b.min.z) / cell))};
    };
    // Zelle -> Stellvertreter-Index + gesammelte Position/Normale.
    std::map<CellKey, std::uint32_t> map;
    std::vector<math::Vec3> pos_sum, nrm_sum;
    std::vector<float> count;
    // Ursprung -> Zelle.
    std::vector<std::uint32_t> vcell(src.verts.size(), 0u);
    for (std::size_t i = 0; i < src.verts.size(); ++i) {
        const CellKey k = cell_of(src.verts[i].pos);
        auto it = map.find(k);
        std::uint32_t idx;
        if (it == map.end()) {
            idx = static_cast<std::uint32_t>(pos_sum.size());
            map.emplace(k, idx);
            pos_sum.push_back(math::Vec3{0, 0, 0});
            nrm_sum.push_back(math::Vec3{0, 0, 0});
            count.push_back(0.0f);
        } else {
            idx = it->second;
        }
        vcell[i] = idx;
        pos_sum[idx] = math::add(pos_sum[idx], src.verts[i].pos);
        nrm_sum[idx] = math::add(nrm_sum[idx], src.verts[i].nrm);
        count[idx] += 1.0f;
    }
    out.verts.resize(pos_sum.size());
    for (std::size_t i = 0; i < pos_sum.size(); ++i) {
        const float inv = 1.0f / std::max(1.0f, count[i]);
        MeshVertex& v = out.verts[i];
        v.pos = math::scale(pos_sum[i], inv);
        v.nrm = math::normalize(nrm_sum[i]);
        if (v.nrm.x == 0.0f && v.nrm.y == 0.0f && v.nrm.z == 0.0f) v.nrm = math::Vec3{0, 1, 0};
        v.col = math::Vec3{1, 1, 1};
        v.uv[0] = v.uv[1] = 0.0f;
        v.uv2[0] = v.uv2[1] = 0.0f;
        v.blend = 0.0f;
    }
    // Dreiecke über die Zell-Indizes; Zell-Dreiecke mit zwei gleichen Ecken
    // entfallen (sie liegen komplett in einer Zelle).
    //
    // Ist das Modell kleiner als eine Zelle (kleine Deko, Briefkasten), fallen
    // ALLE Dreiecke zusammen. Dann wäre "LOD" ein unsichtbares Objekt; die
    // Stufe wird stattdessen VERWORFEN und der Aufrufer behält das Modell.
    // Ein LOD, das nichts zeigt, ist schlimmer als keins.
    const std::size_t tri_in = src.indices.size();
    out.indices.reserve(tri_in);
    for (std::size_t i = 0; i + 2 < tri_in; i += 3) {
        const std::uint32_t a = src.indices[i], bb = src.indices[i + 1], c = src.indices[i + 2];
        if (a >= vcell.size() || bb >= vcell.size() || c >= vcell.size()) continue;
        const std::uint32_t ca = vcell[a], cb = vcell[bb], cc = vcell[c];
        if (ca == cb || cb == cc || ca == cc) continue;
        out.indices.push_back(ca);
        out.indices.push_back(cb);
        out.indices.push_back(cc);
    }
    model_drop_degenerate(out);
    if (out.indices.empty()) {
        // Leeres LOD: lieber keine Stufe als ein verschwindendes Objekt.
        out = ModelData{};
    }
    return out;
}

// Bequemer Komplettlauf für ein neues Modell: Ursprung, Weld, Degenerate weg,
// Normalen nur wenn keine vorhanden sind (OBJ ohne vn liefert Nullvektoren).
struct ModelFixResult {
    std::size_t welded = 0;
    std::size_t dropped = 0;
    bool normals_fixed = false;
    bool origin_fixed = true;
    bool ok = true;
};

inline ModelFixResult model_prepare(ModelData& data, float pivot[3] = nullptr) {
    ModelFixResult r;
    if (data.verts.empty() || data.indices.empty()) {
        r.ok = false;
        return r;
    }
    math::Vec3 p{0, 0, 0};
    if (pivot) p = math::Vec3{pivot[0], pivot[1], pivot[2]};
    model_move_to_origin(data, p);
    r.welded = model_weld_vertices(data);
    r.dropped = model_drop_degenerate(data);
    bool has_normals = false;
    for (const MeshVertex& v : data.verts) {
        if (v.nrm.x != 0.0f || v.nrm.y != 0.0f || v.nrm.z != 0.0f) {
            has_normals = true;
            break;
        }
    }
    if (!has_normals) {
        model_recompute_normals(data);
        r.normals_fixed = true;
    }
    r.ok = !data.indices.empty();
    return r;
}

// Kompakte Statistik für Log/Tests ("6 Vertices, 4 Dreiecke").
inline std::string model_stats(const ModelData& data) {
    return std::to_string(data.verts.size()) + " Vertices, " +
           std::to_string(data.indices.size() / 3) + " Dreiecke";
}

} // namespace rune::gfx
