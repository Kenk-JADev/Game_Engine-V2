// Teil C (C5): Models/Scenery. Portabler Wavefront-OBJ-Loader (kein D3D),
// damit das Parsen kopflos geprüft wird (tools/json_test.cpp). Erzeugt
// MeshVertex-Listen (pos/nrm/col/uv) + uint32-Indizes für den Renderer.
//
// Unterstützt: v (Position), vn (Normale), vt (UV), f (Polygon, Fan-Triangulation).
// Face-Formate: v, v/vt, v//vn, v/vt/vn. Negative (relative) Indizes. Wenn keine
// Normalen vorliegen, wird die Flächennormale berechnet (flaches Shading).
#pragma once

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "gfx/mesh_vertex.h"

namespace rune::gfx {

struct ModelData {
    std::vector<MeshVertex> verts;
    std::vector<std::uint32_t> indices;
};

// Obergrenze gegen Speicher-Exzess durch fehlerhafte/riesige Dateien.
constexpr std::size_t MODEL_MAX_VERTS = 200000;

inline bool model_parse_float(const std::string& tok, float& out) {
    if (tok.empty()) return false;
    char* end = nullptr;
    const double d = std::strtod(tok.c_str(), &end);
    if (end == tok.c_str() || !std::isfinite(d)) return false;
    out = static_cast<float>(d);
    return true;
}

// 1-basierter OBJ-Index; negativ = relativ zum aktuellen Bestand. Liefert
// einen 0-basierten Index oder -1 bei Ungültigkeit.
inline int model_index(const std::string& tok, int count) {
    if (tok.empty()) return -1;
    char* end = nullptr;
    const long v = std::strtol(tok.c_str(), &end, 10);
    if (end == tok.c_str()) return -1;
    if (v > 0) return static_cast<int>(v - 1);
    if (v < 0) return count + static_cast<int>(v);
    return -1;   // 0 ist in OBJ ungültig
}

inline std::vector<std::string> model_split(const std::string& line) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : line) {
        if (c == ' ' || c == '\t' || c == '\r') {
            if (!cur.empty()) { out.push_back(cur); cur.clear(); }
        } else {
            cur.push_back(c);
        }
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

// Parst OBJ-Text. Bei Fehler: false + Fehlermeldung, out bleibt leer.
inline bool parse_obj(const std::string& text, ModelData& out, std::string& err) {
    out.verts.clear();
    out.indices.clear();
    std::vector<math::Vec3> positions;
    std::vector<math::Vec3> normals;
    std::vector<std::pair<float, float>> uvs;

    std::size_t start = 0;
    while (start <= text.size()) {
        std::size_t nl = text.find('\n', start);
        const std::string line = text.substr(start, nl == std::string::npos ? std::string::npos : nl - start);
        start = nl == std::string::npos ? text.size() + 1 : nl + 1;

        const std::vector<std::string> tok = model_split(line);
        if (tok.empty() || tok[0][0] == '#') continue;

        if (tok[0] == "v" && tok.size() >= 4) {
            float x, y, z;
            if (!model_parse_float(tok[1], x) || !model_parse_float(tok[2], y) || !model_parse_float(tok[3], z)) {
                err = "v: ungültige Zahl"; return false;
            }
            positions.push_back(math::Vec3{x, y, z});
        } else if (tok[0] == "vn" && tok.size() >= 4) {
            float x, y, z;
            if (!model_parse_float(tok[1], x) || !model_parse_float(tok[2], y) || !model_parse_float(tok[3], z)) {
                err = "vn: ungültige Zahl"; return false;
            }
            const float len = std::sqrt(x * x + y * y + z * z);
            normals.push_back(len > 1e-8f ? math::Vec3{x / len, y / len, z / len} : math::Vec3{0, 1, 0});
        } else if (tok[0] == "vt" && tok.size() >= 3) {
            float u, v;
            if (!model_parse_float(tok[1], u) || !model_parse_float(tok[2], v)) {
                err = "vt: ungültige Zahl"; return false;
            }
            uvs.emplace_back(u, v);
        } else if (tok[0] == "f" && tok.size() >= 4) {
            // Jede Ecke: v[/vt][/vn]. Wir erzeugen eine Vertex pro Ecke.
            std::vector<std::uint32_t> face;
            for (std::size_t k = 1; k < tok.size(); ++k) {
                const std::string& corner = tok[k];
                const std::size_t s1 = corner.find('/');
                const std::string vtok = corner.substr(0, s1);
                const int pi = model_index(vtok, static_cast<int>(positions.size()));
                if (pi < 0 || pi >= static_cast<int>(positions.size())) {
                    err = "f: Positionsindex ausserhalb"; return false;
                }
                int ti = -1, ni = -1;
                if (s1 != std::string::npos) {
                    const std::size_t s2 = corner.find('/', s1 + 1);
                    const std::string ttok = corner.substr(s1 + 1, s2 == std::string::npos ? std::string::npos : s2 - s1 - 1);
                    if (!ttok.empty()) {
                        ti = model_index(ttok, static_cast<int>(uvs.size()));
                        if (ti < 0 || ti >= static_cast<int>(uvs.size())) { err = "f: UV-Index ausserhalb"; return false; }
                    }
                    if (s2 != std::string::npos) {
                        const std::string ntok = corner.substr(s2 + 1);
                        if (!ntok.empty()) {
                            ni = model_index(ntok, static_cast<int>(normals.size()));
                            if (ni < 0 || ni >= static_cast<int>(normals.size())) { err = "f: Normalenindex ausserhalb"; return false; }
                        }
                    }
                }
                MeshVertex mv{};
                mv.pos = positions[static_cast<std::size_t>(pi)];
                mv.col = math::Vec3{1, 1, 1};
                if (ti >= 0) { mv.uv[0] = uvs[static_cast<std::size_t>(ti)].first; mv.uv[1] = uvs[static_cast<std::size_t>(ti)].second; }
                if (ni >= 0) mv.nrm = normals[static_cast<std::size_t>(ni)];
                else mv.nrm = math::Vec3{0, 0, 0};   // Marker: später Flächennormale
                if (out.verts.size() >= MODEL_MAX_VERTS) { err = "Modell zu gross"; return false; }
                face.push_back(static_cast<std::uint32_t>(out.verts.size()));
                out.verts.push_back(mv);
            }
            // Fan-Triangulation (konvexe Polygone).
            for (std::size_t k = 1; k + 1 < face.size(); ++k) {
                const std::uint32_t a = face[0], b = face[k], c = face[k + 1];
                // Flächennormale, falls eine Ecke keine Normalenreferenz hatte.
                math::Vec3 fn{0, 1, 0};
                const math::Vec3 e1 = math::sub(out.verts[b].pos, out.verts[a].pos);
                const math::Vec3 e2 = math::sub(out.verts[c].pos, out.verts[a].pos);
                const math::Vec3 cr = math::cross(e1, e2);
                const float len = std::sqrt(cr.x * cr.x + cr.y * cr.y + cr.z * cr.z);
                if (len > 1e-8f) fn = math::Vec3{cr.x / len, cr.y / len, cr.z / len};
                for (std::uint32_t idx : {a, b, c}) {
                    math::Vec3& n = out.verts[idx].nrm;
                    if (n.x == 0.0f && n.y == 0.0f && n.z == 0.0f) n = fn;
                }
                out.indices.push_back(a); out.indices.push_back(b); out.indices.push_back(c);
            }
        }
        // Unbekannte Zeilen (o, g, s, mtllib, usemtl, ...) werden ignoriert.
    }
    if (out.indices.empty()) { err = "keine Faces gefunden"; return false; }
    return true;
}

} // namespace rune::gfx
