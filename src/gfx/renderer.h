#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include <windows.h>
#include <d3d11.h>

#include "math/math.h"
#include "gfx/mesh_vertex.h"
#include "gfx/model_loader.h"
#include "gfx/draw_cmd.h"
#include "gfx/draw_batch.h"
#include "gfx/ui.h"
#include "world/atlas.h"
#include "world/terrain_limits.h"
#include "world/texture_limits.h"
#include "world/sky_settings.h"
#include "gfx/post_settings.h"
#include "gfx/texture_filter.h"
#include "gfx/water_settings.h"
#include "gfx/frame_transition.h"

#include <chrono>

namespace rune::gfx {

// Direct3D-11-Renderer: sammelt Box-Draws während eines Frames und zeichnet sie
// danach in einem Rutsch (Ruby füllt die Draw-List).
class Renderer {
public:
    // WARP ist ein expliziter Software-Testpfad; normale Programme verwenden Hardware.
    bool init(HWND hwnd, int width, int height, bool warp = false);
    void shutdown();
    void resize(int width, int height);

    // A8/S5: Graphics.freeze/transition. freeze friert das zuletzt gezeigte Bild
    // ein (Snapshot); transition blendet es über `frames` Frames zum neuen Bild
    // aus. Ohne gültige Snapshot-Ziele bleiben die Aufrufe wirkungslos.
    void freeze_frame();
    int  start_transition(int frames);
    bool transition_active() const { return m_transition.active(); }

    void begin_frame(const math::Mat4& view_proj, const math::Vec3& eye = math::Vec3{});
    void push_box(const math::Vec3& pos, const math::Vec3& size,
                  const math::Vec3& rot, uint32_t rgb,
                  int tex = -1, float tile = 0.0f);

    // C5: Models/Scenery. Registriert ein Mesh (MeshVertex + uint32-Indizes)
    // und liefert eine ID; push_mesh platziert eine Instanz pro Frame.
    int  add_mesh(const std::vector<MeshVertex>& verts, const std::vector<uint32_t>& indices);
    // 3D-Optimierung: Mesh registrieren, aber vorher aufbereiten (identische
    // Vertices verschweissen, Degenerate entfernen, fehlende Normalen
    // berechnen) und optional eine LOD-Stufe fuer die Ferne hinterlegen.
    int  add_model(const ModelData& data, bool weld = true, int lod_mesh = -1,
                   float lod_distance = 0.0f);
    void clear_meshes();
    void push_mesh(int mesh, const math::Vec3& pos, const math::Vec3& size,
                   const math::Vec3& rot, uint32_t rgb, int tex = -1, float tile = 0.0f);
    int  mesh_count() const { return static_cast<int>(m_meshes.size()); }

    // RGBA-Pixel (4 Bytes pro Pixel, zeilenweise, oben links) als Textur anmelden.
    // Rückgabe: Index für push_box, -1 bei Fehler.
    int  add_texture(const std::string& name, int w, int h, const uint8_t* rgba);
    int  texture_index(const std::string& name) const;
    std::vector<std::string> texture_names() const;

    // Projekttexturen überlagern eingebaute Namen, verändern deren Slots aber
    // nicht. Beim Wechsel werden Projekt-Slots und Atlas freigegeben; vor
    // weiteren Draws muss das Terrain neu aufgebaut werden.
    void begin_project_textures();
    void end_project_textures();
    bool remove_project_texture(const std::string& name);
    std::size_t texture_storage_slots() const { return m_tex_srvs.size(); }
    std::size_t texture_resident_bytes() const { return m_tex_resident_bytes; }

    // Himmel-Verlauf (Screen-Space) und Sonnenlicht; beides von Ruby aus gesetzt.
    void set_sky(uint32_t top_rgb, uint32_t bottom_rgb) { m_sky_top = top_rgb; m_sky_bottom = bottom_rgb; m_sky_on = true; }
    void set_sun(const math::Vec3& dir, float ambient) { m_sun = dir; m_ambient = ambient; }
    void set_fog(bool on, uint32_t rgb, float far_dist) {
        m_fog_on = on; m_fog_rgb = rgb;
        m_fog_far = world::atmosphere_valid_fog_far(far_dist) ? far_dist : 180.0f;
    }
    void set_terrain_tex(int index) { m_terrain_tex = index; }
    // Ein zu kleiner Wert würde im Shader 2/tile überlaufen.
    void set_terrain_tile(float meters) {
        m_terrain_tile = world::terrain_valid_tile_float(meters) ? meters : 2.0f;
    }
    // Pixel einer angemeldeten Textur (RGBA) für Dialog-Vorschauen; false
    // wenn Name unbekannt.
    bool texture_rgba(const std::string& name, std::vector<uint8_t>& out,
                      int& w, int& h) const;
    void set_shadows(bool on) { m_shadows_on = on; }

    // Etappe 35: kompletter Himmel aus world::sky_look (Verlauf, Sonne,
    // Licht, Wolken, Tag/Nacht, XP-Tönung). Überschreibt set_sky/set_sun.
    void set_sky_look(const world::SkyLook& look) {
        m_look = look;
        m_sky_top = look.top;
        m_sky_bottom = look.horizon;
        m_sky_on = true;
        m_sun = math::Vec3{look.sun_dir[0], look.sun_dir[1], look.sun_dir[2]};
        m_ambient = look.ambient;
    }
    const world::SkyLook& sky_look() const { return m_look; }

    // C1: Himmel drehen (Euler-Winkel in Radiant). [0,0,0] = aus.
    void set_sky_rotation(float rx, float ry, float rz) {
        m_sky_rot[0] = rx; m_sky_rot[1] = ry; m_sky_rot[2] = rz;
    }

    // Ersetzt das Gelände-Mesh (wird beim Start und bei jedem F5 neu gebaut).
    bool set_terrain(const std::vector<MeshVertex>& verts, const std::vector<uint32_t>& indices);
    void clear_terrain();

    // Begrenzt den 64x64-Atlas und verwendet ihn bei unveränderten Texturen
    // wieder. Ohne passenden/sicheren Atlas ist valid = false.
    world::AtlasInfo update_atlas();

    // Sichert den aktuellen Backbuffer als BMP (F12).
    bool save_screenshot(const std::string& path);
    void request_screenshot(const std::string& path) { m_shot_path = path; }

    void end_frame();

    void set_clear_color(uint32_t rgb) { m_clear_rgb = rgb; }

    // Teil C: Post-Processing (Bloom/Vignette/Color Correction). Opt-in;
    // Standard alles aus = bisheriges Bild. Werte werden geklemmt.
    void set_post(const PostSettings& s) { m_post = post_sanitized(s); }
    const PostSettings& post() const { return m_post; }

    // C4: Textur-Filterung + Mip-Level. Standard Point = bisheriges Bild.
    // Setzt den Sampler neu auf (billig); Mips werden pro Textur erzeugt.
    void set_texture_filter(const TextureFilterSettings& s);
    const TextureFilterSettings& texture_filter() const { return m_tex_filter; }

    // C6: Wasserfläche mit Himmel-Reflexion (Fresnel + Wellen). Opt-in.
    void set_water(const WaterSettings& s) { m_water = water_sanitized(s); }
    const WaterSettings& water() const { return m_water; }

    int  draw_count() const { return static_cast<int>(m_cmds.size()); }

    // --- 3D-Optimierung (Instanz-Zeichnen) -------------------------------
    // Modelle mit gleichem Mesh und gleicher Textur werden als EINE
    // DrawIndexedInstanced-Aufgabe gezeichnet (bis kMaxInstances Stueck).
    // mesh_lod: optionale groebere Stufe desselben Modells, die ab
    // lod_distance (Meter) genommen wird (0 = aus, immer mesh).
    // instanced_draws()/lod_draws() sind Zaehler fuer Log, Tests und die
    // Debug-Anzeige - ohne sie waere die Optimierung unsichtbar.
    static constexpr int kMaxInstances = 64;

    bool instancing_ready() const { return m_inst_vs && m_inst_ps && m_inst_world_cb && m_inst_params_cb; }
    void set_mesh_lod(int mesh, int lod_mesh, float lod_distance);
    void set_cull(bool on) { m_cull_on = on; }
    bool cull() const { return m_cull_on; }
    int  instanced_draws() const { return m_last_instanced_draws; }
    int  lod_draws() const { return m_last_lod_draws; }
    int  culled_draws() const { return m_last_culled; }
    // Sichtbarkeit fuer Skripte (Rune::Gfx.visible?) und interne Pruefungen.
    bool sphere_visible(const math::Vec3& center, float radius) const {
        return model_sphere_in_view(view_frustum_from_vp(m_view_proj), center, radius);
    }

    ID3D11Device* device() const { return m_device; }
    Ui&           ui() { return m_ui; }

private:
    // Der interne Atlas hat einen eigenen Slot und keinen öffentlichen Namen;
    // eine Projekttextur namens "atlas" bleibt dadurch unberührt.
    int add_texture_impl(const std::string& name, int w, int h, const uint8_t* rgba, bool internal_atlas);
    void release_texture_slot(int index);
    void unbind_texture();
    bool create_shaders();
    bool create_cube();
    bool create_targets(int width, int height);
    void release_targets();
    void rebuild_texture_sampler();   // C4: m_samp aus m_tex_filter neu bauen
    bool create_water();              // C6: Wasser-Shader/Blend/DSS/CB
    void release_water();
    void render_water();              // C6: Wasser-Quad nach der Szene
    // C6 planar: Szenen-Geometrie/Himmel wiederverwendbar für den Spiegel-Pass.
    void upload_frame_cb(const math::Mat4& vp, const math::Vec3& cam, bool clip, float clip_h);
    void draw_sky(const math::Mat4& vp, const math::Vec3& eye);
    void draw_scene_objects();
    bool create_reflection(int width, int height);
    void release_reflection();
    void apply_pipeline();
    // Teil C: Post-Processing-Ziele/Shader und der Kompositions-Pass.
    bool create_post(int width, int height);
    void release_post();
    bool post_active() const { return m_post.any() && m_scene_rtv != nullptr; }
    void render_post();
    // A8/S5: Frame-Snapshot für freeze/transition.
    bool create_freeze_targets(int width, int height);
    void release_freeze_targets();
    void capture_last_frame();        // Backbuffer -> m_freeze_last_tex (vor Present)
    void render_freeze_blend();       // eingefrorenes Bild über das neue Bild mischen

    HWND                     m_hwnd = nullptr;
    int                      m_width = 0;
    int                      m_height = 0;
    uint32_t                 m_clear_rgb = 0x101820;
    std::vector<DrawCmd>     m_cmds;

    ID3D11Device*            m_device = nullptr;
    ID3D11DeviceContext*     m_context = nullptr;
    IDXGISwapChain*          m_swap = nullptr;
    ID3D11RenderTargetView*  m_rtv = nullptr;
    ID3D11Texture2D*         m_depth_tex = nullptr;
    ID3D11DepthStencilView*  m_dsv = nullptr;
    ID3D11ShaderResourceView* m_depth_srv = nullptr;   // C12/C8: Tiefe für Post

    ID3D11VertexShader*      m_vs = nullptr;
    ID3D11PixelShader*       m_ps = nullptr;
    ID3D11InputLayout*       m_layout = nullptr;
    ID3D11Buffer*            m_frame_cb = nullptr;
    ID3D11Buffer*            m_object_cb = nullptr;
    ID3D11Buffer*            m_vb = nullptr;
    ID3D11Buffer*            m_ib = nullptr;
    ID3D11SamplerState*      m_samp = nullptr;
    TextureFilterSettings    m_tex_filter{};   // C4: Standard Point (Retro)

    // C6: Wasser.
    WaterSettings            m_water{};
    ID3D11VertexShader*      m_water_vs = nullptr;
    ID3D11PixelShader*       m_water_ps = nullptr;
    ID3D11Buffer*            m_water_cb = nullptr;
    ID3D11BlendState*        m_water_blend = nullptr;
    ID3D11DepthStencilState* m_water_dss = nullptr;
    ID3D11SamplerState*      m_water_samp = nullptr;
    // C6 planar: CPU-Kopie des FrameCB (68 floats) + Spiegel-Target (halbe Auflösung).
    float                    m_frame_data[68] = {};
    ID3D11Texture2D*         m_refl_tex = nullptr;
    ID3D11RenderTargetView*  m_refl_rtv = nullptr;
    ID3D11ShaderResourceView* m_refl_srv = nullptr;
    ID3D11Texture2D*         m_refl_depth_tex = nullptr;
    ID3D11DepthStencilView*  m_refl_dsv = nullptr;
    ID3D11RasterizerState*   m_refl_rs = nullptr;   // CULL_NONE (Spiegelung dreht Windung)
    int                      m_refl_w = 0;
    int                      m_refl_h = 0;

    // Himmel: eigener Mini-Shader (Fullscreen-Dreieck ohne Vertexbuffer).
    ID3D11VertexShader*      m_sky_vs = nullptr;
    ID3D11PixelShader*       m_sky_ps = nullptr;
    ID3D11Buffer*            m_sky_cb = nullptr;
    ID3D11DepthStencilState* m_sky_dss = nullptr;
    bool                     m_sky_on = false;
    uint32_t                 m_sky_top = 0x3D6FB5;
    uint32_t                 m_sky_bottom = 0xBFD8EC;

    // Schatten: Tiefenkarte aus Sicht der Sonne + eigener Depth-Pass.
    ID3D11Texture2D*         m_shadow_tex = nullptr;
    ID3D11DepthStencilView*  m_shadow_dsv = nullptr;
    ID3D11ShaderResourceView* m_shadow_srv = nullptr;
    ID3D11VertexShader*      m_shadow_vs = nullptr;
    ID3D11SamplerState*      m_shadow_samp = nullptr;
    math::Mat4               m_light_vp;
    bool                     m_shadows_on = true;

    // Texturen: RGBA8, von Ruby aus angemeldet (Name -> Slot).
    std::vector<ID3D11ShaderResourceView*> m_tex_srvs;
    std::map<std::string, int>             m_base_tex_ids;
    std::map<std::string, int>             m_project_tex_ids;
    bool                                    m_project_textures = false;
    // Freie Slots werden wiederverwendet; Prefabs speichern keine Slotnummern.
    std::vector<int>                        m_tex_free;
    std::size_t                             m_tex_resident_bytes = 0;
    // Etappe 18c: Pixel + Grössen für Vorschauen/G_tileset-Zugriff.
    std::vector<std::vector<uint8_t>>       m_tex_pixels;
    std::vector<std::pair<int, int>>         m_tex_sizes;
    world::AtlasInfo                         m_atlas_cache;
    int                                      m_atlas_slot = -1;
    bool                                     m_atlas_dirty = true;

    // Etappe 35: Himmel/Licht/Wolken; Standard = bisheriges Aussehen
    // (weißes Licht, keine Wolken, keine Tönung).
    world::SkyLook           m_look{};
    float                    m_sky_rot[3] = {0.0f, 0.0f, 0.0f};   // C1: Himmel-Rotation
    math::Mat4               m_view_proj{};
    std::chrono::steady_clock::time_point m_sky_start = std::chrono::steady_clock::now();
    float sky_time_seconds() const {
        // Begrenzt, damit float-Genauigkeit des Wolkenrauschens erhalten bleibt.
        const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - m_sky_start).count();
        return static_cast<float>(std::fmod(s, 20000.0));
    }

    math::Vec3               m_sun{ -0.45f, 0.85f, -0.30f };
    float                    m_ambient = 0.20f;
    int                      m_terrain_tex = -1;
    float                    m_terrain_tile = 2.0f;   // Meter pro Kachel

    // Distanznebel (Etappe 17b)
    bool                     m_fog_on = false;
    uint32_t                 m_fog_rgb = 0xBFD8EC;
    float                    m_fog_far = 180.0f;
    math::Vec3               m_eye{};

    ID3D11Buffer*            m_terrain_vb = nullptr;
    ID3D11Buffer*            m_terrain_ib = nullptr;

    // C5: registrierte Meshes + platzierte Instanzen dieses Frames.
    struct GpuMesh {
        ID3D11Buffer* vb = nullptr;
        ID3D11Buffer* ib = nullptr;
        int count = 0;
        int lod_mesh = -1;
        float lod_distance = 0.0f;
    };
    std::vector<GpuMesh>     m_meshes;
    std::vector<MeshCmd>     m_mesh_cmds;

    // 3D-Optimierung: Instanzpfad (vs/ps + zwei Konstantpuffer).
    ID3D11VertexShader*      m_inst_vs = nullptr;
    ID3D11PixelShader*       m_inst_ps = nullptr;
    ID3D11Buffer*            m_inst_world_cb = nullptr;
    ID3D11Buffer*            m_inst_params_cb = nullptr;
    bool                     m_cull_on = true;
    int                      m_last_instanced_draws = 0;
    int                      m_last_lod_draws = 0;
    int                      m_last_culled = 0;
    void draw_mesh_instances();

    Ui                       m_ui;
    std::string              m_shot_path;
    int                      m_terrain_index_count = 0;

    int                      m_index_count = 0;

    // Teil C: Post-Processing. Szene wird in ein HDR-Ziel gerendert, wenn ein
    // Effekt aktiv ist; Bloom liegt auf halber Auflösung (Ping-Pong).
    PostSettings             m_post{};
    ID3D11Texture2D*         m_scene_tex = nullptr;
    ID3D11RenderTargetView*  m_scene_rtv = nullptr;
    ID3D11ShaderResourceView* m_scene_srv = nullptr;
    ID3D11Texture2D*         m_bloom_tex[2] = {nullptr, nullptr};
    ID3D11RenderTargetView*  m_bloom_rtv[2] = {nullptr, nullptr};
    ID3D11ShaderResourceView* m_bloom_srv[2] = {nullptr, nullptr};
    int                      m_bloom_w = 0;
    int                      m_bloom_h = 0;
    ID3D11VertexShader*      m_post_vs = nullptr;
    ID3D11PixelShader*       m_bright_ps = nullptr;
    ID3D11PixelShader*       m_blur_ps = nullptr;
    ID3D11PixelShader*       m_composite_ps = nullptr;
    ID3D11Texture2D*         m_aa_tex = nullptr;       // C2: LDR-Zwischenziel (SMAA colorTex)
    ID3D11RenderTargetView*  m_aa_rtv = nullptr;
    ID3D11ShaderResourceView* m_aa_srv = nullptr;
    // C2+: echtes SMAA 1x (3 Pässe + Lookup-Texturen).
    ID3D11Texture2D*         m_smaa_edges_tex = nullptr;
    ID3D11RenderTargetView*  m_smaa_edges_rtv = nullptr;
    ID3D11ShaderResourceView* m_smaa_edges_srv = nullptr;
    ID3D11Texture2D*         m_smaa_blend_tex = nullptr;
    ID3D11RenderTargetView*  m_smaa_blend_rtv = nullptr;
    ID3D11ShaderResourceView* m_smaa_blend_srv = nullptr;
    ID3D11Texture2D*         m_smaa_area_tex = nullptr;
    ID3D11ShaderResourceView* m_smaa_area_srv = nullptr;
    ID3D11Texture2D*         m_smaa_search_tex = nullptr;
    ID3D11ShaderResourceView* m_smaa_search_srv = nullptr;
    ID3D11Buffer*            m_smaa_cb = nullptr;
    ID3D11VertexShader*      m_smaa_edge_vs = nullptr;
    ID3D11PixelShader*       m_smaa_edge_ps = nullptr;
    ID3D11VertexShader*      m_smaa_blend_vs = nullptr;
    ID3D11PixelShader*       m_smaa_blend_ps = nullptr;
    ID3D11VertexShader*      m_smaa_neigh_vs = nullptr;
    ID3D11PixelShader*       m_smaa_neigh_ps = nullptr;
    ID3D11Buffer*            m_post_cb = nullptr;
    ID3D11SamplerState*      m_post_samp = nullptr;
    // A8/S5: freeze/transition. m_freeze_last_tex hält das zuletzt präsentierte
    // Bild (jeden Frame kopiert); freeze_frame snapshottet es nach m_freeze_tex,
    // render_freeze_blend mischt es mit fallender Deckkraft über das neue Bild.
    ID3D11Texture2D*         m_freeze_last_tex = nullptr;
    ID3D11Texture2D*         m_freeze_tex = nullptr;
    ID3D11ShaderResourceView* m_freeze_srv = nullptr;
    ID3D11PixelShader*       m_freeze_ps = nullptr;
    ID3D11Buffer*            m_freeze_cb = nullptr;
    ID3D11BlendState*        m_freeze_blend = nullptr;
    FrameTransition          m_transition;
};

} // namespace rune::gfx
