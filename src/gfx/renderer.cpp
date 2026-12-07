#include "core/log.h"
#include "core/win_path.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <new>
#include <stdexcept>
#include <string>

#include <d3dcompiler.h>

#include "gfx/smaa_reference.h"
#include "gfx/smaa_area_tex.h"
#include "gfx/smaa_search_tex.h"
#include "gfx/model_optimize.h"   // 3D-Optimierung: Verschweissen/LOD/Normalen
#include "gfx/renderer.h"         // 3D-Optimierung: Meshes, Instanzpfad

using namespace rune::core;
using namespace rune::math;

namespace rune::gfx {
namespace {

// Protokollieren darf insbesondere im Speicher-/GPU-Fehlerpfad nicht selbst
// einen zweiten C++-Ausnahmefehler aus dem Renderer herauswerfen.
void log_warn_safely(const char* message) noexcept { try { log_warn(message); } catch (...) {} }
void log_error_safely(const char* message) noexcept { try { log_error(message); } catch (...) {} }

const char* kShaderSource = R"(
cbuffer FrameCB : register(b0)
{
    float4x4 gViewProj;
    float4   gSun;      // xyz = Richtung zum Licht, w = Ambient (0..1)
    float4x4 gLightVP;  // Licht-Kamera (Schatten)
    float4   gShadow;   // x = an (0/1), y = Tiefen-Bias
    float4   gFog;      // x = an (0/1), y = Distanz, zw = Nebelfarbe R,G
    float4   gCamPos;   // xyz = Kameraposition, w = Nebelfarbe B
    // Etappe 35: Himmel/Tag-Nacht (world/sky_settings.h)
    float4   gSunColor; // rgb = Direktlicht, w = Wolkenschatten-Stärke
    float4   gAmbColor; // rgb = Umgebungslicht-Farbe, w = Schatten-Texel (1/Auflösung)
    float4   gCloud;    // x = Bedeckung, yz = Tempo m/s, w = Zeit s
    float4   gTone;     // rgb = XP-Tönung -1..1, w = Grau 0..1
    float4   gClipPlane; // C6 planar: x = an, y = Wasserhöhe (Unterwasser clippen)
};

// --- Etappe 35: Wolken-Rauschen (gleich für Himmel und Wolkenschatten) ----
static const float CLOUD_HEIGHT = 160.0f;

float hash21(float2 p)
{
    p = frac(p * float2(123.34f, 456.21f));
    p += dot(p, p + 45.32f);
    return frac(p.x * p.y);
}

float vnoise(float2 p)
{
    float2 i = floor(p), f = frac(p);
    float2 u = f * f * (3.0f - 2.0f * f);
    float a = hash21(i), b = hash21(i + float2(1, 0));
    float c = hash21(i + float2(0, 1)), d = hash21(i + float2(1, 1));
    return lerp(lerp(a, b, u.x), lerp(c, d, u.x), u.y);
}

float fbm(float2 p)
{
    float v = 0.0f, a = 0.5f;
    [unroll] for (int k = 0; k < 5; ++k) { v += a * vnoise(p); p = p * 2.03f + 17.1f; a *= 0.5f; }
    return v;
}

// Wolkendichte 0..1 an einer Stelle der Wolkenebene (x/z in Metern).
float cloud_density(float2 xz, float4 cloud)
{
    if (cloud.x <= 0.001f) return 0.0f;
    float n = fbm((xz + cloud.yz * cloud.w) / 220.0f);
    float edge = lerp(0.78f, 0.28f, saturate(cloud.x));
    return smoothstep(edge, edge + 0.18f, n);
}

// XP-Screen-Tone: Farbe verschieben, dann Richtung Grau entsättigen.
float3 apply_tone(float3 c, float4 tone)
{
    c = saturate(c + tone.rgb);
    float l = dot(c, float3(0.299f, 0.587f, 0.114f));
    return lerp(c, float3(l, l, l), saturate(tone.w));
}

cbuffer ObjectCB : register(b1)
{
    float4x4 gWorld;
    float4   gColor;
    float4   gSize;     // xyz = Grösse der Box in Metern
    float4   gParams;   // x = Textur-Slot (<0 = keine), y = Kachel in Metern (<=0 = UV roh)
};

Texture2D    gTex       : register(t0);
SamplerState gSamp      : register(s0);
Texture2D    gShadowMap : register(t1);
SamplerComparisonState gShadowSamp : register(s1);

struct VSIn
{
    float3 pos  : POSITION;
    float3 nrm  : NORMAL;
    float3 vcol : COLOR;
    float2 uv   : TEXCOORD0;
    // B7: zweite Atlas-Zelle und Mischgewicht für weiche Boden-Übergänge.
    float2 uv2  : TEXCOORD1;
    float  blend: TEXCOORD2;
};

struct VSOut
{
    float4 clip : SV_POSITION;
    float3 nrm  : NORMAL;
    float4 col  : COLOR;
    float2 uv   : TEXCOORD0;
    float4 lpos : TEXCOORD1;   // Position im Licht-Raum (Schatten)
    float3 wpos : TEXCOORD2;   // Weltposition (Nebel-Distanz)
    float2 uv2  : TEXCOORD3;   // B7: zweite Atlas-Zelle
    float  blend: TEXCOORD4;   // B7: Anteil der zweiten Zelle (0..1)
};

VSOut vs_transform(VSOut o, VSIn i, float4x4 w, float4 tint, float4 size, float4 params)
{
    float4 worldPos = mul(w, float4(i.pos, 1.0f));
    o.clip = mul(gViewProj, worldPos);
    float3 n = normalize(mul((float3x3)w, i.nrm));
    o.nrm  = n;
    o.col  = float4(i.vcol * tint.rgb, tint.a);
    o.uv   = i.uv;

    // Schatten: Position im Licht-Raum, leicht entlang der Normale versetzt
    // (gegen Shadow-Acne).
    o.lpos = mul(gLightVP, float4(worldPos.xyz + n * 0.06f, 1.0f));
    o.wpos = worldPos.xyz;

    // Boxen: UV an der Fläche in Weltmetern skalieren, damit Texturen
    // überall gleichmassig kacheln (Hauswand wie Zaunlatte).
    if (params.y > 0.0f)
    {
        float3 an = abs(n);
        float2 ext = (an.y >= an.x && an.y >= an.z)
                         ? float2(size.x, size.z)
                         : ((an.x >= an.z) ? float2(size.z, size.y)
                                           : float2(size.x, size.y));
        o.uv = i.uv * ext / params.y;
    }
    // Gelände (Etappe 18c): UV-Faktor in params.z - 1.0 = Standard
    // (2 m pro Kachel, gebacken), kleiner = grössere Kacheln.
    if (params.z > 0.0f)
    {
        o.uv = i.uv * params.z;
    }
    // B7: Die zweite Zelle liegt wie die erste schon fertig im Atlas-UV-Raum
    // (generate_splat rechnet sie pro Vertex), sie wird nicht mehr skaliert.
    o.uv2 = i.uv2;
    o.blend = i.blend;
    return o;
}

// 3D-Optimierung: instanzierte Modelle. Statt den Konstantpuffer je Instanz
// neu zu schreiben, liest der Vertex-Shader Weltmatrix/Groesse/Params aus
// Slot 0/1 je Instanz-ID; Farbe rechnet der Pixel-Shader mit. Die Nicht-
// Instanz-Zweige bleiben unverändert (Boxen, Gelände, Schatten zustandslos);
// gWorld/gColor/gSize/gParams sind dort weiterhin gültig.
//
// Die Puffer stehen VOR ihrer ersten Verwendung: fxc/D3DCompile liest
// Deklarationen nur vorwärts, ein spaeteres cbuffer waere "undefined
// identifier" (und damit ein Baufehler des ganzen Renderers).
cbuffer InstanceCB : register(b2)
{
    float4x4 gInstWorld[64];
};
cbuffer InstanceParamsCB : register(b3)
{
    float4   gInstColor[64];
    float4   gInstSize[64];
    float4   gInstParams[64];
};

// Vorwaertsdeklaration ohne Semantik: die Semantik gehoert an die Definition.
float4 shade_pixel(VSOut i, float4 params, float4 tint);

VSOut VSMain(VSIn i)
{
    VSOut o;
    return vs_transform(o, i, gWorld, gColor, gSize, gParams);
}

// Instanzierter Vertex-Pfad: Weltmatrix, Groesse und Params je Instanz-ID.
VSOut VSMainInst(VSIn i, uint iid : SV_InstanceID)
{
    VSOut o;
    const uint ii = min(iid, 63u);
    o = vs_transform(o, i, gInstWorld[ii], gColor, gInstSize[ii], gInstParams[ii]);
    // Der Pixel-Pfad gehoert zu dieser Instanz (PSMainInst in derselben
    // Shader-Quelle). Dadurch wird nur das instanzierte Paar gezogen.
    return o;
}

float4 PSMain(VSOut i) : SV_TARGET
{
    return shade_pixel(i, gParams, gColor);
}

// Instanzierter Pixelpfad (nur fuer gInst* gezogen).
float4 PSMainInst(VSOut i, uint iid : SV_InstanceID) : SV_TARGET
{
    const uint ii = min(iid, 63u);
    return shade_pixel(i, gInstParams[ii], gInstColor[ii]);
}

// Gemeinsamer Pixelpfad: `params` = gParams bzw. gInstParams[instance],
// `tint` = gColor bzw. gInstColor[instance].
float4 shade_pixel(VSOut i, float4 params, float4 tint) : SV_TARGET
{
    // C6 planar: im Reflexions-Pass Geometrie unterhalb der Wasserfläche clippen.
    if (gClipPlane.x > 0.5f && i.wpos.y < gClipPlane.y) discard;
    float3 base = i.col.rgb;
    if (params.x >= 0.0f)
    {
        // B7: Weiche Boden-Übergänge. Nur Vertices an einer Splat-Kante tragen
        // ein Gewicht; im Flächeninneren und bei allen Nicht-Gelände-Meshes
        // bleibt es beim einfachen Abgriff.
        float3 tex = gTex.Sample(gSamp, i.uv).rgb;
        if (i.blend > 0.0f)
        {
            float3 tex2 = gTex.Sample(gSamp, i.uv2).rgb;
            tex = lerp(tex, tex2, saturate(i.blend));
        }
        base *= tex;
    }

    float3 L = normalize(gSun.xyz);
    float ndl = saturate(dot(normalize(i.nrm), L));

    // Schatten (Etappe 35): Tiefenvergleich im Licht-Raum, 3x3-PCF aus
    // bilinearen SampleCmp-Abgriffen (weich, aber scharf begrenzt). Zum Rand
    // der kameranahen Schattenkarte sanft ausblenden statt hart abzuschneiden.
    float shadow = 1.0f;
    if (gShadow.x > 0.5f)
    {
        float3 p = i.lpos.xyz / i.lpos.w;
        float2 suv = float2(p.x * 0.5f + 0.5f, 0.5f - p.y * 0.5f);
        if (suv.x > 0.0f && suv.x < 1.0f && suv.y > 0.0f && suv.y < 1.0f && p.z < 1.0f)
        {
            float texel = gAmbColor.w;
            float acc = 0.0f;
            [unroll] for (int sy = -1; sy <= 1; ++sy)
                [unroll] for (int sx = -1; sx <= 1; ++sx)
                    acc += gShadowMap.SampleCmp(gShadowSamp, suv + float2(sx, sy) * texel, p.z - gShadow.y);
            float edge = saturate(min(min(suv.x, 1.0f - suv.x), min(suv.y, 1.0f - suv.y)) * 12.0f);
            shadow = lerp(1.0f, acc / 9.0f, edge);
        }
    }

    // Wolkenschatten: Punkt entlang der Sonnenrichtung auf die Wolkenebene
    // projizieren; dieselbe Dichte wie am Himmel, daher wandern sie mit.
    float cloud_shade = 1.0f;
    if (gCloud.x > 0.001f && L.y > 0.05f)
    {
        float3 cp = i.wpos + L * ((CLOUD_HEIGHT - i.wpos.y) / L.y);
        cloud_shade = 1.0f - gSunColor.w * cloud_density(cp.xz, gCloud);
    }

    float direct = (1.0f - gSun.w) * ndl * shadow * cloud_shade;

    // Dezente Himmels-/Bodenstreuung: von oben kühl, von unten warm.
    float hemi = i.nrm.y * 0.5f + 0.5f;
    float3 bounce = lerp(float3(0.06f, 0.05f, 0.03f), float3(0.07f, 0.09f, 0.13f), hemi);

    float3 outc = base * (gSun.w * gAmbColor.rgb + direct * gSunColor.rgb + bounce);

    // Distanznebel (Etappe 17b): sanfte Überblendung zur Nebelfarbe.
    if (gFog.x > 0.5f)
    {
        float d = distance(i.wpos, gCamPos.xyz);
        float f = smoothstep(gFog.y * 0.45f, gFog.y, d);
        outc = lerp(outc, float3(gFog.z, gFog.w, gCamPos.w), f);
    }

    return float4(apply_tone(outc, gTone), 1.0f);
}

// ---------------------------------------------------------------- Himmel

// Etappe 35: Himmel mit Blickrichtung (Verlauf Zenit->Horizont), Sonne mit
// Hof, Sternen bei Nacht und derselben Wolkendecke wie der Wolkenschatten.
cbuffer SkyCB : register(b0)
{
    float4   gTop;
    float4   gBottom;     // Horizontfarbe
    float4x4 gInvViewProj;
    float4   gSkyCam;     // xyz = Kamera
    float4   gSkySun;     // xyz = Richtung zur Sonne, w = Nacht 0..1
    float4   gSkySunRgb;  // rgb = Sonnenfarbe
    float4   gSkyCloud;   // wie gCloud
    float4   gSkyCloudRgb;
    float4   gSkyTone;
    float4   gSkyFog;     // rgb = Nebelfarbe, w = an (0/1) - Etappe 36
    float4   gSkyRot;     // xyz = Euler (Radiant), w = an - Himmel-Rotation (C1)
};

struct SkyVSOut
{
    float4 clip : SV_POSITION;
    float2 uv   : TEXCOORD0;
};

SkyVSOut SkyVS(uint id : SV_VertexID)
{
    SkyVSOut o;
    float2 uv = float2((id << 1) & 2, id & 2);   // 0,0 / 2,0 / 0,2 -> Bildschirm-Dreieck
    o.clip = float4(uv.x * 2.0f - 1.0f, 1.0f - uv.y * 2.0f, 1.0f, 1.0f);
    o.uv = uv;
    return o;
}

// C1: Blickstrahl um Euler-Winkel drehen (Reihenfolge wie C++
// rotation_roll_pitch_yaw, Zeilenvektor-Konvention). Standard: Winkel 0.
float3 sky_rotate(float3 d, float3 e)
{
    float cx = cos(e.x), sx = sin(e.x);
    d = float3(d.x, d.y * cx - d.z * sx, d.y * sx + d.z * cx);
    float cy = cos(e.y), sy = sin(e.y);
    d = float3(d.x * cy + d.z * sy, d.y, -d.x * sy + d.z * cy);
    float cz = cos(e.z), sz = sin(e.z);
    d = float3(d.x * cz - d.y * sz, d.x * sz + d.y * cz, d.z);
    return d;
}

float4 SkyPS(SkyVSOut i) : SV_TARGET
{
    float2 ndc = float2(i.uv.x * 2.0f - 1.0f, 1.0f - i.uv.y * 2.0f);
    float4 wp = mul(gInvViewProj, float4(ndc, 1.0f, 1.0f));
    float3 dir = normalize(wp.xyz / wp.w - gSkyCam.xyz);
    if (gSkyRot.w > 0.5f) dir = sky_rotate(dir, gSkyRot.xyz);   // C1
    float up = dir.y;

    // Verlauf: am Horizont hell/dunstig, zum Zenit kräftig; unter dem
    // Horizont leicht abgedunkelt (falls kein Gelände davor liegt).
    float3 col = lerp(gBottom.rgb, gTop.rgb, pow(saturate(up), 0.5f));
    if (up < 0.0f) col = gBottom.rgb * (0.85f + 0.15f * saturate(1.0f + up * 4.0f));

    // Sonne: scharfe Scheibe + weicher Hof (bei Nacht schwächer = Mond).
    float3 S = normalize(gSkySun.xyz);
    float sd = saturate(dot(dir, S));
    col += gSkySunRgb.rgb * (pow(sd, 1400.0f) * 3.0f + pow(sd, 14.0f) * 0.22f);

    // Sterne nachts (nur über dem Horizont, ohne Wolken davor).
    float night = gSkySun.w;
    float cloud = 0.0f;
    if (up > 0.02f && gSkyCloud.x > 0.001f && gSkyCam.y < CLOUD_HEIGHT - 2.0f)
    {
        float t = (CLOUD_HEIGHT - gSkyCam.y) / up;
        float2 xz = gSkyCam.xz + dir.xz * t;
        cloud = cloud_density(xz, gSkyCloud) * saturate(up * 6.0f);
    }
    if (night > 0.01f && up > 0.0f)
    {
        float2 sp = dir.xz / (up + 0.2f) * 220.0f;
        float star = step(0.9965f, hash21(floor(sp)));
        col += star * night * (1.0f - cloud) * saturate(up * 3.0f) * 0.9f;
    }

    // Wolken: zur Sonne hin heller angeleuchtet.
    float3 ccol = gSkyCloudRgb.rgb * (0.78f + 0.22f * sd);
    col = lerp(col, ccol, cloud * 0.92f);

    // Etappe 36: Nebel auch am Himmel - aber NUR horizontnah. Weit entferntes
    // Gelände wird im Szenen-Shader ganz zur Nebelfarbe; ohne diesen Übergang
    // stand eine harte weiße Bergsilhouette vor kräftigem Blau. Der Zenit
    // bleibt Himmel, Sonne und Wolken verschwinden zum Horizont im Dunst.
    if (gSkyFog.w > 0.5f)
    {
        float haze = 1.0f - smoothstep(-0.02f, 0.32f, up);
        col = lerp(col, gSkyFog.rgb, haze);
    }
    return float4(apply_tone(col, gSkyTone), 1.0f);
}

// ---------------------------------------------------------------- Schatten

// Nur-Tiefen-Pass: Position im Licht-Raum, mehr nicht.
struct ShadowVSOut
{
    float4 clip : SV_POSITION;
};

ShadowVSOut ShadowVS(VSIn i)
{
    ShadowVSOut o;
    float4 worldPos = mul(gWorld, float4(i.pos, 1.0f));
    o.clip = mul(gLightVP, worldPos);
    return o;
}

// ---------------------------------------------------------------- Wasser (C6)
cbuffer WaterCB : register(b1)
{
    float4x4 gWaterVP;
    float4   gWaterCam;       // xyz = Kamera
    float4   gWaterParams;    // x height, y reflectivity, z waves, w time
    float4   gWaterColor;     // rgb = Wasserfarbe, w = alpha
    float4   gWaterSkyTop;
    float4   gWaterSkyBottom;
    float4   gWaterSun;       // xyz = Richtung zur Sonne
    float4   gWaterSunRgb;
    float4   gWaterTone;
    float4   gWaterTexel;     // x = 1/Breite, y = 1/Höhe, z = Szenen-Reflexion an
};

Texture2D    gReflection : register(t2);   // C6 planar: gespiegelte Szene
SamplerState gWaterSamp  : register(s0);

struct WaterVSOut
{
    float4 clip : SV_POSITION;
    float3 wpos : TEXCOORD0;
};

// Kamerafolgendes Quad (±1000 m) auf der Wasserhöhe, ohne Vertexbuffer.
WaterVSOut WaterVS(uint id : SV_VertexID)
{
    float2 corners[6] = {
        float2(-1,-1), float2(1,-1), float2(-1,1),
        float2(-1,1),  float2(1,-1), float2(1,1)
    };
    float2 c = corners[id] * 1000.0f;
    float3 wp = float3(gWaterCam.x + c.x, gWaterParams.x, gWaterCam.z + c.y);
    WaterVSOut o;
    o.clip = mul(gWaterVP, float4(wp, 1.0f));
    o.wpos = wp;
    return o;
}

float4 WaterPS(WaterVSOut i) : SV_TARGET
{
    float3 V = normalize(i.wpos - gWaterCam.xyz);
    float w = gWaterParams.z;
    float t = gWaterParams.w;
    float3 N = float3(0.0f, 1.0f, 0.0f);
    if (w > 0.001f)
    {
        float r1 = sin(i.wpos.x * 0.3f + t * 1.3f) * cos(i.wpos.z * 0.2f + t * 0.9f);
        float r2 = sin(i.wpos.x * 0.7f - t * 1.1f) * cos(i.wpos.z * 0.5f + t * 1.7f);
        N = normalize(float3(r1 * w * 0.15f, 1.0f, r2 * w * 0.15f));
    }
    float3 R = reflect(V, N);
    // Himmel-Reflexion (Fallback): Verlauf + Sonnenglanz, getönt.
    float up = R.y;
    float3 sky = lerp(gWaterSkyBottom.rgb, gWaterSkyTop.rgb, pow(saturate(up), 0.5f));
    float sd = saturate(dot(R, normalize(gWaterSun.xyz)));
    sky += gWaterSunRgb.rgb * (pow(sd, 800.0f) * 3.0f + pow(sd, 20.0f) * 0.3f);
    sky = apply_tone(sky, gWaterTone);

    // C6 planar: echte Szenen-Reflexion aus dem Spiegel-Target. Screen-UV aus
    // der Clip-Position; Wellen verzerren leicht. Zum Bildschirmrand hin blendet
    // die Reflexion zum Himmel-Fallback (dort fehlen Szenendaten).
    float3 refl = sky;
    if (gWaterTexel.z > 0.5f)
    {
        float2 suv = i.clip.xy * gWaterTexel.xy;
        float2 ruv = suv + N.xz * gWaterParams.z * 0.03f;
        float3 scene_refl = gReflection.Sample(gWaterSamp, ruv).rgb;  // bereits getönt
        float2 e = smoothstep(0.0f, 0.08f, ruv) * smoothstep(0.0f, 0.08f, 1.0f - ruv);
        refl = lerp(sky, scene_refl, saturate(e.x * e.y));
    }

    // Fresnel: flacher Blick = mehr Spiegelung.
    float f = pow(1.0f - saturate(dot(-V, N)), 5.0f);
    f = lerp(0.02f, 1.0f, f);
    float3 water_t = apply_tone(gWaterColor.rgb, gWaterTone);
    float3 col = lerp(water_t, refl, saturate(f * gWaterParams.y));
    return float4(col, gWaterColor.w);
}
)";

// ---------------------------------------------------------------- Post (Teil C)
// Fullscreen-Pässe: Bright-Pass + Blur (Bloom) und Komposition (Bloom addieren,
// Color Correction, Vignette). Lesen die Szene als Textur, schreiben aufs Ziel.
const char* kPostShaderSource = R"(
Texture2D    gScene   : register(t0);
Texture2D    gBloomIn : register(t1);
Texture2D    gDepth   : register(t2);   // C12/C8: Szene-Tiefe (NDC 0..1)
SamplerState gLinear  : register(s0);

cbuffer PostCB : register(b0)
{
    float4 gBloom;    // x threshold, y intensity, z dirX, w dirY
    float4 gVignette; // x intensity, y radius, z softness, w on
    float4 gColor;    // x brightness, y contrast, z saturation, w temperature
    float4 gFlags;    // x bloomOn, y vignetteOn, z colorOn, w unused
    float4 gTexel;    // x texelX, y texelY
    float4 gDof;      // C12: x focus, y range, z intensity, w on
    float4 gOutline;  // C8: x intensity, y threshold, z thickness, w on
    float4 gAO;       // C3: x radius(px), y intensity, z bias(m), w on
    float4 gDepthParams; // x near, y far, z ao_range(m)
    float4 gSmaa;     // C2: x intensity, w on
};

struct PostVSOut
{
    float4 clip : SV_POSITION;
    float2 uv   : TEXCOORD0;
};

PostVSOut PostVS(uint id : SV_VertexID)
{
    PostVSOut o;
    o.uv = float2((id << 1) & 2, id & 2);
    o.clip = float4(o.uv * float2(2.0f, -2.0f) + float2(-1.0f, 1.0f), 0.0f, 1.0f);
    return o;
}

// Bright-Pass: nur helle Anteile über der Schwelle behalten.
float4 BrightPS(PostVSOut i) : SV_TARGET
{
    float3 c = gScene.Sample(gLinear, i.uv).rgb;
    float l = dot(c, float3(0.299f, 0.587f, 0.114f));
    float contrib = max(0.0f, l - gBloom.x) / max(l, 1e-4f);
    return float4(c * contrib, 1.0f);
}

// Separabler 9-Tap-Gauß entlang gBloom.zw * gTexel.xy.
float4 BlurPS(PostVSOut i) : SV_TARGET
{
    float2 dir = gBloom.zw * gTexel.xy;
    float3 acc = gScene.Sample(gLinear, i.uv).rgb * 0.227027f;
    acc += gScene.Sample(gLinear, i.uv + dir * 1.0f).rgb * 0.1945946f;
    acc += gScene.Sample(gLinear, i.uv - dir * 1.0f).rgb * 0.1945946f;
    acc += gScene.Sample(gLinear, i.uv + dir * 2.0f).rgb * 0.1216216f;
    acc += gScene.Sample(gLinear, i.uv - dir * 2.0f).rgb * 0.1216216f;
    acc += gScene.Sample(gLinear, i.uv + dir * 3.0f).rgb * 0.054054f;
    acc += gScene.Sample(gLinear, i.uv - dir * 3.0f).rgb * 0.054054f;
    acc += gScene.Sample(gLinear, i.uv + dir * 4.0f).rgb * 0.016216f;
    acc += gScene.Sample(gLinear, i.uv - dir * 4.0f).rgb * 0.016216f;
    return float4(acc, 1.0f);
}

// Komposition: Bloom addieren, Color Correction, Vignette.
// C3: NDC-Tiefe -> lineare Sichttiefe (Meter). near/far aus gDepthParams.
float ao_linear_depth(float d)
{
    float n = gDepthParams.x, f = gDepthParams.y;
    return n * f / max(f - d * (f - n), 1e-5f);
}

static const int2 AO_DIRS[8] = {
    int2(1,0), int2(-1,0), int2(0,1), int2(0,-1),
    int2(1,1), int2(-1,1), int2(1,-1), int2(-1,-1)
};

float4 CompositePS(PostVSOut i) : SV_TARGET
{
    float3 c = gScene.Sample(gLinear, i.uv).rgb;

    // C3 SSAO: nähere Nachbarn verdecken das Zentrum -> Kontaktverschattung.
    if (gAO.w > 0.5f)
    {
        int2 px = int2(i.clip.xy);
        float z0 = ao_linear_depth(gDepth.Load(int3(px, 0)).r);
        int rad = max(1, (int)gAO.x);
        float occ = 0.0f;
        [unroll] for (int k = 0; k < 8; ++k)
        {
            float zn = ao_linear_depth(gDepth.Load(int3(px + AO_DIRS[k] * rad, 0)).r);
            float diff = z0 - zn;                       // >0: Nachbar näher
            float range = saturate(gDepthParams.z / max(abs(diff), 1e-3f));
            occ += saturate((diff - gAO.z) * 2.0f) * range;
        }
        occ = saturate(occ * 0.25f);
        c *= 1.0f - occ * gAO.y;
    }

    // C12 Depth of Field: Gather-Unschärfe, Radius aus dem Zerstreuungskreis
    // (CoC) der Tiefe. Fokus + scharfer Bereich in NDC-Tiefe (0..1).
    if (gDof.w > 0.5f)
    {
        int2 px = int2(i.clip.xy);
        float depth = gDepth.Load(int3(px, 0)).r;
        float coc = saturate((abs(depth - gDof.x) - gDof.y) / max(gDof.y, 1e-3f));
        float radius = coc * gDof.z * 6.0f;
        if (radius > 0.5f)
        {
            float2 r = gTexel.xy * radius;
            float2 rd = r * 0.70710678f;
            float3 acc = c;
            acc += gScene.Sample(gLinear, i.uv + float2( r.x, 0)).rgb;
            acc += gScene.Sample(gLinear, i.uv + float2(-r.x, 0)).rgb;
            acc += gScene.Sample(gLinear, i.uv + float2(0,  r.y)).rgb;
            acc += gScene.Sample(gLinear, i.uv + float2(0, -r.y)).rgb;
            acc += gScene.Sample(gLinear, i.uv + float2( rd.x,  rd.y)).rgb;
            acc += gScene.Sample(gLinear, i.uv + float2(-rd.x,  rd.y)).rgb;
            acc += gScene.Sample(gLinear, i.uv + float2( rd.x, -rd.y)).rgb;
            acc += gScene.Sample(gLinear, i.uv + float2(-rd.x, -rd.y)).rgb;
            c = acc / 9.0f;
        }
    }

    if (gFlags.x > 0.5f)
        c += gBloomIn.Sample(gLinear, i.uv).rgb * gBloom.y;
    if (gFlags.z > 0.5f)
    {
        c += gColor.x;                              // Helligkeit
        c = (c - 0.5f) * gColor.y + 0.5f;           // Kontrast
        float l = dot(c, float3(0.299f, 0.587f, 0.114f));
        c = lerp(float3(l, l, l), c, gColor.z);     // Sättigung
        c.r += gColor.w * 0.10f;                    // Temperatur (warm)
        c.b -= gColor.w * 0.10f;
    }
    if (gFlags.y > 0.5f)
    {
        float2 d = i.uv - 0.5f;
        float dist = length(d) * 1.41421356f;       // 0 Mitte .. 1 Ecke
        float v = smoothstep(gVignette.y, gVignette.y + gVignette.z, dist);
        c *= 1.0f - v * gVignette.x;
    }

    // C8 Outline: Tiefen-Kanten (Silhouetten) dunkel nachzeichnen.
    if (gOutline.w > 0.5f)
    {
        int2 px = int2(i.clip.xy);
        int th = max(1, (int)gOutline.z);
        float dl = gDepth.Load(int3(px + int2(-th, 0), 0)).r;
        float dr = gDepth.Load(int3(px + int2( th, 0), 0)).r;
        float du = gDepth.Load(int3(px + int2(0, -th), 0)).r;
        float dd = gDepth.Load(int3(px + int2(0,  th), 0)).r;
        float diff = abs(dl - dr) + abs(du - dd);
        float edge = saturate(diff / max(gOutline.y, 1e-4f));
        c *= 1.0f - edge * gOutline.x;
    }
    return float4(saturate(c), 1.0f);
}

// C2: morphologische Kantenglättung (FXAA-Stil). Läuft als eigener Pass auf
// dem LDR-Ergebnis der Komposition; gScene ist hier das AA-Eingangsziel.
float aa_luma(float3 c) { return dot(c, float3(0.299f, 0.587f, 0.114f)); }

float4 AAPS(PostVSOut i) : SV_TARGET
{
    float2 inv = gTexel.xy;
    float3 rgbM  = gScene.Sample(gLinear, i.uv).rgb;
    float3 rgbNW = gScene.Sample(gLinear, i.uv + float2(-inv.x, -inv.y)).rgb;
    float3 rgbNE = gScene.Sample(gLinear, i.uv + float2( inv.x, -inv.y)).rgb;
    float3 rgbSW = gScene.Sample(gLinear, i.uv + float2(-inv.x,  inv.y)).rgb;
    float3 rgbSE = gScene.Sample(gLinear, i.uv + float2( inv.x,  inv.y)).rgb;
    float lM = aa_luma(rgbM), lNW = aa_luma(rgbNW), lNE = aa_luma(rgbNE);
    float lSW = aa_luma(rgbSW), lSE = aa_luma(rgbSE);
    float lMin = min(lM, min(min(lNW, lNE), min(lSW, lSE)));
    float lMax = max(lM, max(max(lNW, lNE), max(lSW, lSE)));
    float range = lMax - lMin;
    if (range < max(0.0312f, lMax * 0.125f))
        return float4(rgbM, 1.0f);                 // keine Kante -> unverändert
    float2 dir;
    dir.x = -((lNW + lNE) - (lSW + lSE));
    dir.y =  ((lNW + lSW) - (lNE + lSE));
    float dirReduce = max((lNW + lNE + lSW + lSE) * 0.0625f, 1.0f / 128.0f);
    float rcpDirMin = 1.0f / (min(abs(dir.x), abs(dir.y)) + dirReduce);
    dir = clamp(dir * rcpDirMin, -8.0f, 8.0f) * inv;
    float3 rgbA = 0.5f * (
        gScene.Sample(gLinear, i.uv + dir * (1.0f / 3.0f - 0.5f)).rgb +
        gScene.Sample(gLinear, i.uv + dir * (2.0f / 3.0f - 0.5f)).rgb);
    float3 rgbB = rgbA * 0.5f + 0.25f * (
        gScene.Sample(gLinear, i.uv + dir * -0.5f).rgb +
        gScene.Sample(gLinear, i.uv + dir *  0.5f).rgb);
    float lB = aa_luma(rgbB);
    float3 aa = (lB < lMin || lB > lMax) ? rgbA : rgbB;
    return float4(lerp(rgbM, aa, gSmaa.x), 1.0f);
}

// A8/S5: freeze/transition — das eingefrorene Bild mit fallender Deckkraft über
// das neue Bild mischen (eigene Register, damit die Post-Pässe ungestört bleiben).
Texture2D    gFreeze     : register(t5);
SamplerState gFreezeSamp : register(s5);
cbuffer FreezeCB : register(b5) { float4 gFreezeParams; };   // x = Deckkraft
float4 FreezePS(PostVSOut i) : SV_TARGET
{
    float3 rgb = gFreeze.Sample(gFreezeSamp, i.uv).rgb;
    return float4(rgb, saturate(gFreezeParams.x));
}
)";

// ---------------------------------------------------------------- SMAA (C2+)
// Echtes SMAA 1x (Jimenez et al.): Kantenerkennung -> Blend-Gewichte (mit
// Area-/Search-Lookup-Texturen) -> Nachbarschafts-Blending. Die Referenzshader
// (kSmaaReference) werden mit Makro-Setup + Entry-Points kombiniert. SMAA_RT_METRICS
// kommt aus einem Constant-Buffer (laufzeitfähig statt #define).
const std::string kSmaaShaderSource = std::string(
    "#define SMAA_HLSL_4_1\n"
    "#define SMAA_PRESET_HIGH\n"
    "cbuffer SmaaCB : register(b0) { float4 SMAA_RT_METRICS; float4 gSmaaParams; };\n"
) + kSmaaReference + R"SMAAENTRY(
Texture2D colorTex  : register(t0);
Texture2D edgesTex  : register(t1);
Texture2D blendTex  : register(t2);
Texture2D areaTex   : register(t3);
Texture2D searchTex : register(t4);

struct SmaaEdgeVSOut {
    float4 pos : SV_POSITION;
    float2 uv : TEXCOORD0;
    float4 offset[3] : TEXCOORD1;
};
SmaaEdgeVSOut SmaaEdgeVS(uint id : SV_VertexID) {
    SmaaEdgeVSOut o;
    float2 uv = float2((id << 1) & 2, id & 2);
    o.pos = float4(uv * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
    o.uv = uv;
    SMAAEdgeDetectionVS(uv, o.offset);
    return o;
}
float4 SmaaEdgePS(SmaaEdgeVSOut i) : SV_TARGET {
    return float4(SMAALumaEdgeDetectionPS(i.uv, i.offset, colorTex), 0.0, 1.0);
}

struct SmaaBlendVSOut {
    float4 pos : SV_POSITION;
    float2 uv : TEXCOORD0;
    float2 pixcoord : TEXCOORD1;
    float4 offset[3] : TEXCOORD2;
};
SmaaBlendVSOut SmaaBlendVS(uint id : SV_VertexID) {
    SmaaBlendVSOut o;
    float2 uv = float2((id << 1) & 2, id & 2);
    o.pos = float4(uv * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
    o.uv = uv;
    SMAABlendingWeightCalculationVS(uv, o.pixcoord, o.offset);
    return o;
}
float4 SmaaBlendPS(SmaaBlendVSOut i) : SV_TARGET {
    return SMAABlendingWeightCalculationPS(i.uv, i.pixcoord, i.offset, edgesTex, areaTex, searchTex, float4(0.0, 0.0, 0.0, 0.0));
}

struct SmaaNeighVSOut {
    float4 pos : SV_POSITION;
    float2 uv : TEXCOORD0;
    float4 offset : TEXCOORD1;
};
SmaaNeighVSOut SmaaNeighVS(uint id : SV_VertexID) {
    SmaaNeighVSOut o;
    float2 uv = float2((id << 1) & 2, id & 2);
    o.pos = float4(uv * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
    o.uv = uv;
    SMAANeighborhoodBlendingVS(uv, o.offset);
    return o;
}
float4 SmaaNeighPS(SmaaNeighVSOut i) : SV_TARGET {
    float4 result = SMAANeighborhoodBlendingPS(i.uv, i.offset, colorTex, blendTex);
    float4 orig = colorTex.SampleLevel(LinearSampler, i.uv, 0);
    return lerp(orig, result, saturate(gSmaaParams.x));
}
)SMAAENTRY";

// C2+: SMAA-Constant-Buffer (Reihenfolge = HLSL-SmaaCB).
struct SmaaCB {
    float rt_metrics[4];   // 1/w, 1/h, w, h
    float params[4];       // x = Intensität
};

struct BoxVertex {
    Vec3 pos;
    Vec3 nrm;
    float uv[2];
};

struct FrameCB {
    float view_proj[16];
    float sun[4];
    float light_vp[16];
    float shadow[4];
    float fog[4];
    float cam_pos[4];
    float sun_color[4];   // Etappe 35 (Reihenfolge = HLSL-FrameCB)
    float amb_color[4];
    float cloud[4];
    float tone[4];
    float clip_plane[4];   // C6 planar: x = an, y = Wasserhöhe
};

struct ObjectCB {
    float world[16];
    float color[4];
    float size[4];
    float params[4];
};

// 3D-Optimierung: Instanzdaten fuer Modelle mit gemeinsamem Mesh. Slot 0
// (b2) traegt 64 Welttransformationen, Slot 1 (b3) Farbe/Groesse/Params je
// Instanz. Nebeneffekt: 2 MB (64 x 64 B) statt 4096 x 64 B fuer den ganzen
// Frame. Reihenfolge = HLSL-InstanceCB.
// 256 Byte pro Instanz: 64 Byte Nutzdaten + 192 Byte Reserve. D3D11 verlangt
// fuer dynamisches Indizieren im Shader (gInstWorld[i]) ausgerichtete
// Elemente; 64 B (nur eine float4-Zeile) ist dafuer nicht ueberall sicher.
struct InstanceCB {
    float world[16];
    float pad[48];
};
static_assert(sizeof(InstanceCB) == 256, "InstanceCB muss 256 Byte sein");

struct SkyCB {
    float top[4];
    float bottom[4];
    float inv_view_proj[16];   // Etappe 35 (Reihenfolge = HLSL-SkyCB)
    float cam[4];
    float sun[4];
    float sun_rgb[4];
    float cloud[4];
    float cloud_rgb[4];
    float tone[4];
    float fog[4];              // Etappe 36: Nebel am Horizont
    float rot[4];              // C1: Himmel-Rotation (Radiant), w = an
};

// C6: Wasser-Constant-Buffer (Reihenfolge = HLSL-WaterCB).
struct WaterCB {
    float view_proj[16];
    float cam[4];
    float params[4];   // height, reflectivity, waves, time
    float color[4];    // rgb, alpha
    float sky_top[4];
    float sky_bottom[4];
    float sun[4];
    float sun_rgb[4];
    float tone[4];
    float texel[4];   // 1/w, 1/h, szenen-reflexion an
};

// Teil C: Post-Processing-Constant-Buffer (Reihenfolge = HLSL-PostCB).
struct PostCB {
    float bloom[4];
    float vignette[4];
    float color[4];
    float flags[4];
    float texel[4];
    float dof[4];      // C12
    float outline[4];  // C8
    float ao[4];       // C3
    float depth_params[4];  // near, far, ao_range
    float smaa[4];     // C2
};

// Schattenkarte (Etappe 35): Auflösung als Konstante, damit Viewport,
// Textur und Shader-Texel nicht auseinanderlaufen.
constexpr int kShadowSize = 2048;

std::string hresult_text(HRESULT hr) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "0x%08lX", static_cast<unsigned long>(hr));
    return std::string(buf);
}

bool compile_stage(const char* entry, const char* target, ID3DBlob** out) {
    ID3DBlob* errors = nullptr;
    UINT flags = D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3;
    HRESULT hr = D3DCompile(kShaderSource, std::strlen(kShaderSource), "rune_shader.hlsl",
                            nullptr, nullptr, entry, target, flags, 0, out, &errors);

    if (FAILED(hr)) {
        std::string msg = "Shader-Fehler in ";
        msg += entry;
        msg += " (";
        msg += hresult_text(hr);
        msg += "): ";
        if (errors) msg += static_cast<const char*>(errors->GetBufferPointer());
        log_error(msg);
        if (errors) errors->Release();
        return false;
    }
    if (errors) errors->Release();
    return true;
}

// Teil C: kompiliert einen Post-Shader aus kPostShaderSource.
bool compile_post_stage(const char* entry, const char* target, ID3DBlob** out) {
    ID3DBlob* errors = nullptr;
    UINT flags = D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3;
    HRESULT hr = D3DCompile(kPostShaderSource, std::strlen(kPostShaderSource), "rune_post.hlsl",
                            nullptr, nullptr, entry, target, flags, 0, out, &errors);
    if (FAILED(hr)) {
        std::string msg = "Post-Shader-Fehler in ";
        msg += entry; msg += " ("; msg += hresult_text(hr); msg += "): ";
        if (errors) msg += static_cast<const char*>(errors->GetBufferPointer());
        log_error(msg);
        if (errors) errors->Release();
        return false;
    }
    if (errors) errors->Release();
    return true;
}

// C2+: SMAA-Shader aus kSmaaShaderSource kompilieren.
bool compile_smaa_stage(const char* entry, const char* target, ID3DBlob** out) {
    ID3DBlob* errors = nullptr;
    UINT flags = D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3;
    HRESULT hr = D3DCompile(kSmaaShaderSource.c_str(), kSmaaShaderSource.size(), "rune_smaa.hlsl",
                            nullptr, nullptr, entry, target, flags, 0, out, &errors);
    if (FAILED(hr)) {
        std::string msg = "SMAA-Shader-Fehler in ";
        msg += entry; msg += " ("; msg += hresult_text(hr); msg += "): ";
        if (errors) msg += static_cast<const char*>(errors->GetBufferPointer());
        log_error(msg);
        if (errors) errors->Release();
        return false;
    }
    if (errors) errors->Release();
    return true;
}

// Würfel mit UV 0..1 je Fläche (Reihenfolge wie die Indizes darunter).
const BoxVertex kCubeVertices[24] = {
    // +Z
    {{-0.5f, -0.5f,  0.5f}, { 0.0f,  0.0f,  1.0f}, {0.0f, 1.0f}},
    {{ 0.5f, -0.5f,  0.5f}, { 0.0f,  0.0f,  1.0f}, {1.0f, 1.0f}},
    {{ 0.5f,  0.5f,  0.5f}, { 0.0f,  0.0f,  1.0f}, {1.0f, 0.0f}},
    {{-0.5f,  0.5f,  0.5f}, { 0.0f,  0.0f,  1.0f}, {0.0f, 0.0f}},
    // -Z
    {{ 0.5f, -0.5f, -0.5f}, { 0.0f,  0.0f, -1.0f}, {0.0f, 1.0f}},
    {{-0.5f, -0.5f, -0.5f}, { 0.0f,  0.0f, -1.0f}, {1.0f, 1.0f}},
    {{-0.5f,  0.5f, -0.5f}, { 0.0f,  0.0f, -1.0f}, {1.0f, 0.0f}},
    {{ 0.5f,  0.5f, -0.5f}, { 0.0f,  0.0f, -1.0f}, {0.0f, 0.0f}},
    // +X
    {{ 0.5f, -0.5f,  0.5f}, { 1.0f,  0.0f,  0.0f}, {0.0f, 1.0f}},
    {{ 0.5f, -0.5f, -0.5f}, { 1.0f,  0.0f,  0.0f}, {1.0f, 1.0f}},
    {{ 0.5f,  0.5f, -0.5f}, { 1.0f,  0.0f,  0.0f}, {1.0f, 0.0f}},
    {{ 0.5f,  0.5f,  0.5f}, { 1.0f,  0.0f,  0.0f}, {0.0f, 0.0f}},
    // -X
    {{-0.5f, -0.5f, -0.5f}, {-1.0f,  0.0f,  0.0f}, {0.0f, 1.0f}},
    {{-0.5f, -0.5f,  0.5f}, {-1.0f,  0.0f,  0.0f}, {1.0f, 1.0f}},
    {{-0.5f,  0.5f,  0.5f}, {-1.0f,  0.0f,  0.0f}, {1.0f, 0.0f}},
    {{-0.5f,  0.5f, -0.5f}, {-1.0f,  0.0f,  0.0f}, {0.0f, 0.0f}},
    // +Y
    {{-0.5f,  0.5f,  0.5f}, { 0.0f,  1.0f,  0.0f}, {0.0f, 0.0f}},
    {{ 0.5f,  0.5f,  0.5f}, { 0.0f,  1.0f,  0.0f}, {1.0f, 0.0f}},
    {{ 0.5f,  0.5f, -0.5f}, { 0.0f,  1.0f,  0.0f}, {1.0f, 1.0f}},
    {{-0.5f,  0.5f, -0.5f}, { 0.0f,  1.0f,  0.0f}, {0.0f, 1.0f}},
    // -Y
    {{-0.5f, -0.5f, -0.5f}, { 0.0f, -1.0f,  0.0f}, {0.0f, 0.0f}},
    {{ 0.5f, -0.5f, -0.5f}, { 0.0f, -1.0f,  0.0f}, {1.0f, 0.0f}},
    {{ 0.5f, -0.5f,  0.5f}, { 0.0f, -1.0f,  0.0f}, {1.0f, 1.0f}},
    {{-0.5f, -0.5f,  0.5f}, { 0.0f, -1.0f,  0.0f}, {0.0f, 1.0f}},
};

const uint16_t kCubeIndices[36] = {
     0,  1,  2,  0,  2,  3,
     4,  5,  6,  4,  6,  7,
     8,  9, 10,  8, 10, 11,
    12, 13, 14, 12, 14, 15,
    16, 17, 18, 16, 18, 19,
    20, 21, 22, 20, 22, 23,
};

} // namespace

bool Renderer::init(HWND hwnd, int width, int height, bool warp) {
    m_hwnd = hwnd;
    m_width = width;
    m_height = height;

    // Für den isolierten Starttest der echten EXEs und als langsamer
    // Diagnosemodus: nur ein ausdrücklich gesetztes "1" erzwingt WARP.
    wchar_t software[2]{};
    if (GetEnvironmentVariableW(L"RUNE_D3D_WARP", software, 2) == 1 && software[0] == L'1')
        warp = true;
    if (warp) log_info("D3D11: WARP-Software-Renderer");

    D3D_FEATURE_LEVEL wanted[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0};
    D3D_FEATURE_LEVEL got = D3D_FEATURE_LEVEL_10_0;

    HRESULT hr = D3D11CreateDevice(nullptr, warp ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE,
                                   nullptr, 0, wanted,
                                   static_cast<UINT>(sizeof(wanted) / sizeof(wanted[0])),
                                   D3D11_SDK_VERSION, &m_device, &got, &m_context);
    if (FAILED(hr)) {
        log_error("D3D11CreateDevice fehlgeschlagen: " + hresult_text(hr));
        return false;
    }

    char feat[96];
    std::snprintf(feat, sizeof(feat), "D3D11-Geraet erstellt, Feature-Level 0x%X",
                  static_cast<unsigned>(got));
    log_info(feat);

    IDXGIDevice* dxgi_device = nullptr;
    if (FAILED(m_device->QueryInterface(IID_IDXGIDevice, reinterpret_cast<void**>(&dxgi_device)))) {
        log_error("IDXGIDevice nicht verfügbar");
        return false;
    }

    IDXGIAdapter* adapter = nullptr;
    dxgi_device->GetAdapter(&adapter);
    dxgi_device->Release();

    IDXGIFactory* factory = nullptr;
    if (adapter) {
        adapter->GetParent(IID_IDXGIFactory, reinterpret_cast<void**>(&factory));
        adapter->Release();
    }
    if (!factory) {
        log_error("DXGI-Factory nicht verfügbar");
        return false;
    }

    DXGI_SWAP_CHAIN_DESC sd{};
    sd.BufferCount = 2;
    sd.BufferDesc.Width = static_cast<UINT>(width);
    sd.BufferDesc.Height = static_cast<UINT>(height);
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hwnd;
    sd.SampleDesc.Count = 1;
    sd.SampleDesc.Quality = 0;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    hr = factory->CreateSwapChain(m_device, &sd, &m_swap);
    if (FAILED(hr)) {
        log_error("CreateSwapChain fehlgeschlagen: " + hresult_text(hr));
        factory->Release();
        return false;
    }
    factory->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER);
    factory->Release();

    if (!create_targets(width, height)) return false;
    if (!create_shaders()) return false;
    if (!create_cube()) return false;
    if (!create_post(width, height)) return false;
    if (!create_water()) return false;
    // A8/S5: freeze/transition ist optional — schlägt der Aufbau fehl, bleibt
    // das Feature ein No-Op (Ruby-seitig gibt es denselben Fallback).
    if (!create_freeze_targets(width, height)) release_freeze_targets();

    m_width = width;
    m_height = height;

    if (!m_ui.init(m_device, m_context, width, height)) {
        log_error("Ui-Overlay konnte nicht initialisiert werden");
        return false;
    }

    log_info("Renderer bereit");
    return true;
}

bool Renderer::create_shaders() {
    ID3DBlob* vs_blob = nullptr;
    ID3DBlob* ps_blob = nullptr;

    if (!compile_stage("VSMain", "vs_5_0", &vs_blob)) return false;
    if (!compile_stage("PSMain", "ps_5_0", &ps_blob)) {
        vs_blob->Release();
        return false;
    }

    // 3D-Optimierung: instanzierte Modelle. Scheitert das Paar, bleibt der
    // Einzelpfad aktiv (m_inst_vs/m_inst_ps = nullptr) - kein Startabbruch.
    {
        ID3DBlob* ivs = nullptr;
        ID3DBlob* ips = nullptr;
        if (compile_stage("VSMainInst", "vs_5_0", &ivs)) {
            if (m_device->CreateVertexShader(ivs->GetBufferPointer(), ivs->GetBufferSize(),
                                             nullptr, &m_inst_vs) != S_OK) {
                m_inst_vs = nullptr;
            }
            ivs->Release();
        }
        if (m_inst_vs && compile_stage("PSMainInst", "ps_5_0", &ips)) {
            if (m_device->CreatePixelShader(ips->GetBufferPointer(), ips->GetBufferSize(),
                                            nullptr, &m_inst_ps) != S_OK) {
                m_inst_ps = nullptr;
            }
            ips->Release();
        }
        if (!m_inst_vs || !m_inst_ps) {
            // Beide oder keiner - ein halbes Paar ist unbrauchbar.
            if (m_inst_vs) { m_inst_vs->Release(); m_inst_vs = nullptr; }
            if (m_inst_ps) { m_inst_ps->Release(); m_inst_ps = nullptr; }
            log_info("Renderer: Instanz-Pfad nicht verfügbar, Modelle einzeln");
        }
    }

    HRESULT hr = m_device->CreateVertexShader(vs_blob->GetBufferPointer(), vs_blob->GetBufferSize(),
                                             nullptr, &m_vs);
    if (FAILED(hr)) {
        log_error("CreateVertexShader fehlgeschlagen: " + hresult_text(hr));
        vs_blob->Release();
        ps_blob->Release();
        return false;
    }

    hr = m_device->CreatePixelShader(ps_blob->GetBufferPointer(), ps_blob->GetBufferSize(), nullptr, &m_ps);
    ps_blob->Release();
    if (FAILED(hr)) {
        log_error("CreatePixelShader fehlgeschlagen: " + hresult_text(hr));
        vs_blob->Release();
        return false;
    }

    D3D11_INPUT_ELEMENT_DESC elems[] = {
        {"POSITION",  0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0,  D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"NORMAL",    0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"COLOR",     0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD",  0, DXGI_FORMAT_R32G32_FLOAT,    0, 36, D3D11_INPUT_PER_VERTEX_DATA, 0},
        // B7: zweite Atlas-Zelle + Mischgewicht (siehe MeshVertex).
        {"TEXCOORD",  1, DXGI_FORMAT_R32G32_FLOAT,    0, 44, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD",  2, DXGI_FORMAT_R32_FLOAT,       0, 52, D3D11_INPUT_PER_VERTEX_DATA, 0},
    };

    hr = m_device->CreateInputLayout(elems, 6, vs_blob->GetBufferPointer(), vs_blob->GetBufferSize(), &m_layout);
    vs_blob->Release();
    if (FAILED(hr)) {
        log_error("CreateInputLayout fehlgeschlagen: " + hresult_text(hr));
        return false;
    }

    D3D11_BUFFER_DESC cb{};
    cb.Usage = D3D11_USAGE_DYNAMIC;
    cb.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    cb.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    cb.ByteWidth = sizeof(FrameCB);
    if (FAILED(m_device->CreateBuffer(&cb, nullptr, &m_frame_cb))) {
        log_error("FrameCB konnte nicht erstellt werden");
        return false;
    }

    // C4: Textur-Sampler aus den Filter-Einstellungen (Standard Point).
    rebuild_texture_sampler();
    if (!m_samp) {
        log_error("Sampler konnte nicht erstellt werden");
        return false;
    }

    cb.ByteWidth = sizeof(ObjectCB);
    if (FAILED(m_device->CreateBuffer(&cb, nullptr, &m_object_cb))) {
        log_error("ObjectCB konnte nicht erstellt werden");
        return false;
    }

    // 3D-Optimierung: zwei Instanzpuffer (Weltmatrizen, dann Farbe/Groesse/
    // Params). Beide sind optional fuer den Betrieb; ohne sie laeuft der
    // Einzelpfad wie bisher.
    cb.ByteWidth = kMaxInstances * sizeof(InstanceCB);
    if (FAILED(m_device->CreateBuffer(&cb, nullptr, &m_inst_world_cb))) {
        log_error("Instanz-Weltpuffer konnte nicht erstellt werden");
        m_inst_world_cb = nullptr;
    }
    cb.ByteWidth = kMaxInstances * 3 * 16 * sizeof(float);
    if (FAILED(m_device->CreateBuffer(&cb, nullptr, &m_inst_params_cb))) {
        log_error("Instanz-Parameterpuffer konnte nicht erstellt werden");
        m_inst_params_cb = nullptr;
    }
    if (!m_inst_world_cb || !m_inst_params_cb) {
        if (m_inst_world_cb) { m_inst_world_cb->Release(); m_inst_world_cb = nullptr; }
        if (m_inst_params_cb) { m_inst_params_cb->Release(); m_inst_params_cb = nullptr; }
    }

    // Himmel-Shader + Konstantpuffer + Tiefenzustand (Tiefe aus, immer zeichnen).
    if (!compile_stage("SkyVS", "vs_5_0", &vs_blob)) return false;
    if (!compile_stage("SkyPS", "ps_5_0", &ps_blob)) {
        vs_blob->Release();
        return false;
    }
    if (FAILED(m_device->CreateVertexShader(vs_blob->GetBufferPointer(), vs_blob->GetBufferSize(), nullptr, &m_sky_vs)) ||
        FAILED(m_device->CreatePixelShader(ps_blob->GetBufferPointer(), ps_blob->GetBufferSize(), nullptr, &m_sky_ps))) {
        log_error("Himmel-Shader konnte nicht erstellt werden");
        vs_blob->Release();
        ps_blob->Release();
        return false;
    }
    vs_blob->Release();
    ps_blob->Release();

    cb.ByteWidth = sizeof(SkyCB);
    if (FAILED(m_device->CreateBuffer(&cb, nullptr, &m_sky_cb))) {
        log_error("SkyCB konnte nicht erstellt werden");
        return false;
    }

    D3D11_DEPTH_STENCIL_DESC dss{};
    dss.DepthEnable = FALSE;
    dss.StencilEnable = FALSE;
    if (FAILED(m_device->CreateDepthStencilState(&dss, &m_sky_dss))) {
        log_error("Himmel-Tiefenzustand konnte nicht erstellt werden");
        return false;
    }

    // Schatten: Depth-Shader + Vergleichs-Sampler + 2048er-Tiefenkarte.
    if (!compile_stage("ShadowVS", "vs_5_0", &vs_blob)) return false;
    HRESULT shr = m_device->CreateVertexShader(vs_blob->GetBufferPointer(), vs_blob->GetBufferSize(),
                                               nullptr, &m_shadow_vs);
    vs_blob->Release();
    if (FAILED(shr)) {
        log_error("Schatten-Vertexshader konnte nicht erstellt werden");
        return false;
    }

    D3D11_SAMPLER_DESC ssd{};
    ssd.Filter = D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
    ssd.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
    ssd.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
    ssd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    ssd.MaxAnisotropy = 1;
    ssd.ComparisonFunc = D3D11_COMPARISON_LESS_EQUAL;
    ssd.MinLOD = 0.0f;
    ssd.MaxLOD = D3D11_FLOAT32_MAX;
    if (FAILED(m_device->CreateSamplerState(&ssd, &m_shadow_samp))) {
        log_error("Schatten-Sampler konnte nicht erstellt werden");
        return false;
    }

    D3D11_TEXTURE2D_DESC std_{};
    std_.Width = kShadowSize;
    std_.Height = kShadowSize;
    std_.MipLevels = 1;
    std_.ArraySize = 1;
    std_.Format = DXGI_FORMAT_R32_TYPELESS;
    std_.SampleDesc.Count = 1;
    std_.Usage = D3D11_USAGE_DEFAULT;
    std_.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
    HRESULT hr0 = m_device->CreateTexture2D(&std_, nullptr, &m_shadow_tex);
    if (FAILED(hr0)) {
        log_error("Schatten-Tiefenkarte konnte nicht erstellt werden: " + hresult_text(hr0));
        return false;
    }
    D3D11_DEPTH_STENCIL_VIEW_DESC dvd{};
    dvd.Format = DXGI_FORMAT_D32_FLOAT;
    dvd.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
    D3D11_SHADER_RESOURCE_VIEW_DESC svd{};
    svd.Format = DXGI_FORMAT_R32_FLOAT;
    svd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    svd.Texture2D.MipLevels = 1;
    if (FAILED(m_device->CreateDepthStencilView(m_shadow_tex, &dvd, &m_shadow_dsv)) ||
        FAILED(m_device->CreateShaderResourceView(m_shadow_tex, &svd, &m_shadow_srv))) {
        log_error("Schatten-Views konnten nicht erstellt werden");
        return false;
    }
    return true;
}

bool Renderer::create_cube() {
    std::vector<MeshVertex> verts;
    verts.reserve(24);
    for (const BoxVertex& v : kCubeVertices) {
        verts.push_back(MeshVertex{v.pos, v.nrm, Vec3{1.0f, 1.0f, 1.0f}, {v.uv[0], v.uv[1]}});
    }

    D3D11_BUFFER_DESC bd{};
    bd.Usage = D3D11_USAGE_IMMUTABLE;
    bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    bd.ByteWidth = static_cast<UINT>(sizeof(MeshVertex) * verts.size());
    D3D11_SUBRESOURCE_DATA vd{};
    vd.pSysMem = verts.data();
    if (FAILED(m_device->CreateBuffer(&bd, &vd, &m_vb))) {
        log_error("Vertexbuffer konnte nicht erstellt werden");
        return false;
    }

    D3D11_BUFFER_DESC ibd{};
    ibd.Usage = D3D11_USAGE_IMMUTABLE;
    ibd.BindFlags = D3D11_BIND_INDEX_BUFFER;
    ibd.ByteWidth = sizeof(kCubeIndices);
    D3D11_SUBRESOURCE_DATA id{};
    id.pSysMem = kCubeIndices;
    if (FAILED(m_device->CreateBuffer(&ibd, &id, &m_ib))) {
        log_error("Indexbuffer konnte nicht erstellt werden");
        return false;
    }

    m_index_count = 36;
    return true;
}

bool Renderer::create_targets(int width, int height) {
    if (width <= 0 || height <= 0) return false;

    ID3D11Texture2D* back_buffer = nullptr;
    HRESULT hr = m_swap->GetBuffer(0, IID_ID3D11Texture2D, reinterpret_cast<void**>(&back_buffer));
    if (FAILED(hr) || !back_buffer) {
        log_error("Backbuffer nicht verfügbar: " + hresult_text(hr));
        return false;
    }
    hr = m_device->CreateRenderTargetView(back_buffer, nullptr, &m_rtv);
    back_buffer->Release();
    if (FAILED(hr)) {
        log_error("CreateRenderTargetView fehlgeschlagen: " + hresult_text(hr));
        return false;
    }

    D3D11_TEXTURE2D_DESC dd{};
    dd.Width = static_cast<UINT>(width);
    dd.Height = static_cast<UINT>(height);
    dd.MipLevels = 1;
    dd.ArraySize = 1;
    // Typeless, damit dieselbe Tiefe als DSV (Schreiben) und SRV (Lesen im
    // Post-Pass) nutzbar ist. Das Render-Verhalten bleibt identisch.
    dd.Format = DXGI_FORMAT_R24G8_TYPELESS;
    dd.SampleDesc.Count = 1;
    dd.Usage = D3D11_USAGE_DEFAULT;
    dd.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;

    hr = m_device->CreateTexture2D(&dd, nullptr, &m_depth_tex);
    if (FAILED(hr)) {
        log_error("Tiefentextur fehlgeschlagen: " + hresult_text(hr));
        return false;
    }
    D3D11_DEPTH_STENCIL_VIEW_DESC dsvd{};
    dsvd.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
    dsvd.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
    hr = m_device->CreateDepthStencilView(m_depth_tex, &dsvd, &m_dsv);
    if (FAILED(hr)) {
        log_error("CreateDepthStencilView fehlgeschlagen: " + hresult_text(hr));
        return false;
    }
    D3D11_SHADER_RESOURCE_VIEW_DESC dsrv{};
    dsrv.Format = DXGI_FORMAT_R24_UNORM_X8_TYPELESS;
    dsrv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    dsrv.Texture2D.MipLevels = 1;
    hr = m_device->CreateShaderResourceView(m_depth_tex, &dsrv, &m_depth_srv);
    if (FAILED(hr)) {
        log_error("Tiefen-SRV fehlgeschlagen: " + hresult_text(hr));
        return false;
    }

    m_context->OMSetRenderTargets(1, &m_rtv, m_dsv);

    D3D11_VIEWPORT vp{};
    vp.Width = static_cast<float>(width);
    vp.Height = static_cast<float>(height);
    vp.MinDepth = 0.0f;
    vp.MaxDepth = 1.0f;
    m_context->RSSetViewports(1, &vp);

    m_width = width;
    m_height = height;
    return true;
}

void Renderer::release_targets() {
    if (m_context) m_context->OMSetRenderTargets(0, nullptr, nullptr);
    if (m_depth_srv) { m_depth_srv->Release(); m_depth_srv = nullptr; }
    if (m_dsv) { m_dsv->Release(); m_dsv = nullptr; }
    if (m_depth_tex) { m_depth_tex->Release(); m_depth_tex = nullptr; }
    if (m_rtv) { m_rtv->Release(); m_rtv = nullptr; }
}

// Teil C: HDR-Szenenziel + Bloom-Ziele (halbe Auflösung) + Post-Shader.
bool Renderer::create_post(int width, int height) {
    if (width <= 0 || height <= 0) return false;
    auto make_target = [&](int w, int h, ID3D11Texture2D*& tex,
                           ID3D11RenderTargetView*& rtv, ID3D11ShaderResourceView*& srv) -> bool {
        D3D11_TEXTURE2D_DESC td{};
        td.Width = static_cast<UINT>(w); td.Height = static_cast<UINT>(h);
        td.MipLevels = 1; td.ArraySize = 1;
        td.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
        td.SampleDesc.Count = 1;
        td.Usage = D3D11_USAGE_DEFAULT;
        td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        HRESULT hr = m_device->CreateTexture2D(&td, nullptr, &tex);
        if (FAILED(hr)) { log_error("Post-Textur fehlgeschlagen: " + hresult_text(hr)); return false; }
        hr = m_device->CreateRenderTargetView(tex, nullptr, &rtv);
        if (FAILED(hr)) { log_error("Post-RTV fehlgeschlagen: " + hresult_text(hr)); return false; }
        hr = m_device->CreateShaderResourceView(tex, nullptr, &srv);
        if (FAILED(hr)) { log_error("Post-SRV fehlgeschlagen: " + hresult_text(hr)); return false; }
        return true;
    };
    if (!make_target(width, height, m_scene_tex, m_scene_rtv, m_scene_srv)) return false;
    m_bloom_w = std::max(1, width / 2);
    m_bloom_h = std::max(1, height / 2);
    for (int i = 0; i < 2; ++i)
        if (!make_target(m_bloom_w, m_bloom_h, m_bloom_tex[i], m_bloom_rtv[i], m_bloom_srv[i])) return false;

    // C2+: LDR-Ziele für SMAA — Kompositionsergebnis (colorTex), Kanten (edgesTex)
    // und Blend-Gewichte (blendTex), alle in voller Auflösung als RGBA8.
    auto make_rgba8 = [&](ID3D11Texture2D*& tex, ID3D11RenderTargetView*& rtv,
                          ID3D11ShaderResourceView*& srv, const char* what) -> bool {
        D3D11_TEXTURE2D_DESC td{};
        td.Width = static_cast<UINT>(width); td.Height = static_cast<UINT>(height);
        td.MipLevels = 1; td.ArraySize = 1;
        td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        td.SampleDesc.Count = 1;
        td.Usage = D3D11_USAGE_DEFAULT;
        td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        HRESULT h = m_device->CreateTexture2D(&td, nullptr, &tex);
        if (FAILED(h)) { log_error(std::string(what) + "-Textur fehlgeschlagen: " + hresult_text(h)); return false; }
        h = m_device->CreateRenderTargetView(tex, nullptr, &rtv);
        if (FAILED(h)) { log_error(std::string(what) + "-RTV fehlgeschlagen: " + hresult_text(h)); return false; }
        h = m_device->CreateShaderResourceView(tex, nullptr, &srv);
        if (FAILED(h)) { log_error(std::string(what) + "-SRV fehlgeschlagen: " + hresult_text(h)); return false; }
        return true;
    };
    if (!make_rgba8(m_aa_tex, m_aa_rtv, m_aa_srv, "AA")) return false;
    if (!make_rgba8(m_smaa_edges_tex, m_smaa_edges_rtv, m_smaa_edges_srv, "SMAA-Kanten")) return false;
    if (!make_rgba8(m_smaa_blend_tex, m_smaa_blend_rtv, m_smaa_blend_srv, "SMAA-Blend")) return false;

    // C2+: SMAA-Lookup-Texturen aus den eingebetteten Referenzdaten.
    auto make_lookup = [&](const unsigned char* data, int w, int ht, DXGI_FORMAT fmt, UINT pitch,
                           ID3D11Texture2D*& tex, ID3D11ShaderResourceView*& srv, const char* what) -> bool {
        D3D11_TEXTURE2D_DESC td{};
        td.Width = static_cast<UINT>(w); td.Height = static_cast<UINT>(ht);
        td.MipLevels = 1; td.ArraySize = 1;
        td.Format = fmt;
        td.SampleDesc.Count = 1;
        td.Usage = D3D11_USAGE_IMMUTABLE;
        td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA sd{};
        sd.pSysMem = data;
        sd.SysMemPitch = pitch;
        HRESULT h = m_device->CreateTexture2D(&td, &sd, &tex);
        if (FAILED(h)) { log_error(std::string(what) + "-Textur fehlgeschlagen: " + hresult_text(h)); return false; }
        h = m_device->CreateShaderResourceView(tex, nullptr, &srv);
        if (FAILED(h)) { log_error(std::string(what) + "-SRV fehlgeschlagen: " + hresult_text(h)); return false; }
        return true;
    };
    if (!make_lookup(areaTexBytes, AREATEX_WIDTH, AREATEX_HEIGHT, DXGI_FORMAT_R8G8_UNORM,
                     AREATEX_PITCH, m_smaa_area_tex, m_smaa_area_srv, "SMAA-Area")) return false;
    if (!make_lookup(searchTexBytes, SEARCHTEX_WIDTH, SEARCHTEX_HEIGHT, DXGI_FORMAT_R8_UNORM,
                     SEARCHTEX_PITCH, m_smaa_search_tex, m_smaa_search_srv, "SMAA-Search")) return false;

    ID3DBlob* blob = nullptr;
    if (!compile_post_stage("PostVS", "vs_5_0", &blob)) return false;
    HRESULT hr = m_device->CreateVertexShader(blob->GetBufferPointer(), blob->GetBufferSize(), nullptr, &m_post_vs);
    blob->Release();
    if (FAILED(hr)) { log_error("Post-VS fehlgeschlagen: " + hresult_text(hr)); return false; }
    auto make_ps = [&](const char* entry, ID3D11PixelShader*& ps) -> bool {
        ID3DBlob* b = nullptr;
        if (!compile_post_stage(entry, "ps_5_0", &b)) return false;
        HRESULT h = m_device->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &ps);
        b->Release();
        if (FAILED(h)) { log_error(std::string("Post-PS fehlgeschlagen: ") + entry); return false; }
        return true;
    };
    if (!make_ps("BrightPS", m_bright_ps)) return false;
    if (!make_ps("BlurPS", m_blur_ps)) return false;
    if (!make_ps("CompositePS", m_composite_ps)) return false;
    // C2+: SMAA-Shader (3 Pässe, je VS+PS) + Constant-Buffer.
    auto make_smaa = [&](const char* vs_entry, ID3D11VertexShader*& vs,
                         const char* ps_entry, ID3D11PixelShader*& ps) -> bool {
        ID3DBlob* b = nullptr;
        if (!compile_smaa_stage(vs_entry, "vs_5_0", &b)) return false;
        HRESULT h = m_device->CreateVertexShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &vs);
        b->Release();
        if (FAILED(h)) { log_error(std::string("SMAA-VS fehlgeschlagen: ") + vs_entry); return false; }
        if (!compile_smaa_stage(ps_entry, "ps_5_0", &b)) return false;
        h = m_device->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &ps);
        b->Release();
        if (FAILED(h)) { log_error(std::string("SMAA-PS fehlgeschlagen: ") + ps_entry); return false; }
        return true;
    };
    if (!make_smaa("SmaaEdgeVS", m_smaa_edge_vs, "SmaaEdgePS", m_smaa_edge_ps)) return false;
    if (!make_smaa("SmaaBlendVS", m_smaa_blend_vs, "SmaaBlendPS", m_smaa_blend_ps)) return false;
    if (!make_smaa("SmaaNeighVS", m_smaa_neigh_vs, "SmaaNeighPS", m_smaa_neigh_ps)) return false;
    {
        D3D11_BUFFER_DESC scb{};
        scb.ByteWidth = sizeof(SmaaCB);
        scb.Usage = D3D11_USAGE_DYNAMIC;
        scb.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        scb.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        if (FAILED(m_device->CreateBuffer(&scb, nullptr, &m_smaa_cb))) { log_error("SMAA-CB fehlgeschlagen"); return false; }
    }

    D3D11_BUFFER_DESC cbd{};
    cbd.ByteWidth = sizeof(PostCB);
    cbd.Usage = D3D11_USAGE_DYNAMIC;
    cbd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    cbd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(m_device->CreateBuffer(&cbd, nullptr, &m_post_cb))) { log_error("Post-CB fehlgeschlagen"); return false; }
    D3D11_SAMPLER_DESC sd{};
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.MaxLOD = D3D11_FLOAT32_MAX;
    if (FAILED(m_device->CreateSamplerState(&sd, &m_post_samp))) { log_error("Post-Sampler fehlgeschlagen"); return false; }
    // C6 planar: Spiegel-Target (Fehler ist nicht fatal — Wasser fällt auf
    // Himmel-Reflexion zurück, do_reflection prüft die Handles).
    if (!create_reflection(width, height)) log_warn_safely("Reflexions-Target nicht verfügbar");
    return true;
}

void Renderer::release_post() {
    release_reflection();
    if (m_post_samp) { m_post_samp->Release(); m_post_samp = nullptr; }
    if (m_post_cb) { m_post_cb->Release(); m_post_cb = nullptr; }
    if (m_aa_srv) { m_aa_srv->Release(); m_aa_srv = nullptr; }
    if (m_aa_rtv) { m_aa_rtv->Release(); m_aa_rtv = nullptr; }
    if (m_aa_tex) { m_aa_tex->Release(); m_aa_tex = nullptr; }
    if (m_smaa_neigh_ps) { m_smaa_neigh_ps->Release(); m_smaa_neigh_ps = nullptr; }
    if (m_smaa_neigh_vs) { m_smaa_neigh_vs->Release(); m_smaa_neigh_vs = nullptr; }
    if (m_smaa_blend_ps) { m_smaa_blend_ps->Release(); m_smaa_blend_ps = nullptr; }
    if (m_smaa_blend_vs) { m_smaa_blend_vs->Release(); m_smaa_blend_vs = nullptr; }
    if (m_smaa_edge_ps) { m_smaa_edge_ps->Release(); m_smaa_edge_ps = nullptr; }
    if (m_smaa_edge_vs) { m_smaa_edge_vs->Release(); m_smaa_edge_vs = nullptr; }
    if (m_smaa_cb) { m_smaa_cb->Release(); m_smaa_cb = nullptr; }
    if (m_smaa_search_srv) { m_smaa_search_srv->Release(); m_smaa_search_srv = nullptr; }
    if (m_smaa_search_tex) { m_smaa_search_tex->Release(); m_smaa_search_tex = nullptr; }
    if (m_smaa_area_srv) { m_smaa_area_srv->Release(); m_smaa_area_srv = nullptr; }
    if (m_smaa_area_tex) { m_smaa_area_tex->Release(); m_smaa_area_tex = nullptr; }
    if (m_smaa_blend_srv) { m_smaa_blend_srv->Release(); m_smaa_blend_srv = nullptr; }
    if (m_smaa_blend_rtv) { m_smaa_blend_rtv->Release(); m_smaa_blend_rtv = nullptr; }
    if (m_smaa_blend_tex) { m_smaa_blend_tex->Release(); m_smaa_blend_tex = nullptr; }
    if (m_smaa_edges_srv) { m_smaa_edges_srv->Release(); m_smaa_edges_srv = nullptr; }
    if (m_smaa_edges_rtv) { m_smaa_edges_rtv->Release(); m_smaa_edges_rtv = nullptr; }
    if (m_smaa_edges_tex) { m_smaa_edges_tex->Release(); m_smaa_edges_tex = nullptr; }
    if (m_composite_ps) { m_composite_ps->Release(); m_composite_ps = nullptr; }
    if (m_blur_ps) { m_blur_ps->Release(); m_blur_ps = nullptr; }
    if (m_bright_ps) { m_bright_ps->Release(); m_bright_ps = nullptr; }
    if (m_post_vs) { m_post_vs->Release(); m_post_vs = nullptr; }
    for (int i = 0; i < 2; ++i) {
        if (m_bloom_srv[i]) { m_bloom_srv[i]->Release(); m_bloom_srv[i] = nullptr; }
        if (m_bloom_rtv[i]) { m_bloom_rtv[i]->Release(); m_bloom_rtv[i] = nullptr; }
        if (m_bloom_tex[i]) { m_bloom_tex[i]->Release(); m_bloom_tex[i] = nullptr; }
    }
    if (m_scene_srv) { m_scene_srv->Release(); m_scene_srv = nullptr; }
    if (m_scene_rtv) { m_scene_rtv->Release(); m_scene_rtv = nullptr; }
    if (m_scene_tex) { m_scene_tex->Release(); m_scene_tex = nullptr; }
    m_bloom_w = m_bloom_h = 0;
}

// Teil C: Post-Kette. Szene liegt in m_scene_srv; Ergebnis geht auf den
// Backbuffer (m_rtv). Bloom nur wenn aktiv; Vignette/Color immer in der
// Komposition. Fullscreen-Dreieck ohne Vertexbuffer (SV_VertexID).
void Renderer::render_post() {
    if (!m_scene_srv || !m_post_vs || !m_composite_ps || !m_post_cb) return;
    const PostSettings p = post_sanitized(m_post);

    // Szene-Ziel + Tiefe lösen, bevor sie gleich als SRV gelesen werden
    // (sonst gleichzeitiges Schreiben/Lesen derselben Ressource).
    m_context->OMSetRenderTargets(0, nullptr, nullptr);
    m_context->IASetInputLayout(nullptr);
    m_context->IASetVertexBuffers(0, 0, nullptr, nullptr, nullptr);
    m_context->IASetIndexBuffer(nullptr, DXGI_FORMAT_UNKNOWN, 0);
    m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    m_context->VSSetShader(m_post_vs, nullptr, 0);
    m_context->VSSetConstantBuffers(0, 0, nullptr);
    m_context->PSSetSamplers(0, 1, &m_post_samp);
    m_context->PSSetConstantBuffers(0, 1, &m_post_cb);
    m_context->OMSetBlendState(nullptr, nullptr, 0xFFFFFFFF);
    m_context->RSSetState(nullptr);

    auto set_cb = [&](float dirX, float dirY, float tx, float ty) {
        D3D11_MAPPED_SUBRESOURCE m{};
        if (FAILED(m_context->Map(m_post_cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) return;
        PostCB cb{};
        cb.bloom[0] = p.bloom_threshold; cb.bloom[1] = p.bloom_intensity;
        cb.bloom[2] = dirX; cb.bloom[3] = dirY;
        cb.vignette[0] = p.vignette_intensity; cb.vignette[1] = p.vignette_radius;
        cb.vignette[2] = p.vignette_softness; cb.vignette[3] = p.vignette_on ? 1.0f : 0.0f;
        cb.color[0] = p.brightness; cb.color[1] = p.contrast;
        cb.color[2] = p.saturation; cb.color[3] = p.temperature;
        cb.flags[0] = p.bloom_on ? 1.0f : 0.0f; cb.flags[1] = p.vignette_on ? 1.0f : 0.0f;
        cb.flags[2] = p.color_on ? 1.0f : 0.0f; cb.flags[3] = 0.0f;
        cb.texel[0] = tx; cb.texel[1] = ty; cb.texel[2] = cb.texel[3] = 0.0f;
        cb.dof[0] = p.dof_focus; cb.dof[1] = p.dof_range;
        cb.dof[2] = p.dof_intensity; cb.dof[3] = p.dof_on ? 1.0f : 0.0f;
        cb.outline[0] = p.outline_intensity; cb.outline[1] = p.outline_threshold;
        cb.outline[2] = p.outline_thickness; cb.outline[3] = p.outline_on ? 1.0f : 0.0f;
        cb.ao[0] = p.ao_radius; cb.ao[1] = p.ao_intensity;
        cb.ao[2] = p.ao_bias; cb.ao[3] = p.ao_on ? 1.0f : 0.0f;
        // near/far wie in camera.cpp (perspective_fov_lh ... 0.08, 600).
        cb.depth_params[0] = 0.08f; cb.depth_params[1] = 600.0f;
        cb.depth_params[2] = p.ao_range; cb.depth_params[3] = 0.0f;
        cb.smaa[0] = p.smaa_intensity; cb.smaa[1] = cb.smaa[2] = 0.0f;
        cb.smaa[3] = p.smaa_on ? 1.0f : 0.0f;
        std::memcpy(m.pData, &cb, sizeof(cb));
        m_context->Unmap(m_post_cb, 0);
    };
    auto draw_to = [&](ID3D11RenderTargetView* rtv) {
        m_context->OMSetRenderTargets(1, &rtv, nullptr);
        m_context->Draw(3, 0);
    };

    if (p.bloom_on && m_bright_ps && m_blur_ps && m_bloom_w > 0) {
        D3D11_VIEWPORT vp{0.0f, 0.0f, static_cast<float>(m_bloom_w), static_cast<float>(m_bloom_h), 0.0f, 1.0f};
        m_context->RSSetViewports(1, &vp);
        const float tx = 1.0f / static_cast<float>(m_bloom_w);
        const float ty = 1.0f / static_cast<float>(m_bloom_h);
        // Bright-Pass: Szene -> Bloom[0]
        set_cb(0.0f, 0.0f, tx, ty);
        m_context->PSSetShader(m_bright_ps, nullptr, 0);
        m_context->PSSetShaderResources(0, 1, &m_scene_srv);
        draw_to(m_bloom_rtv[0]);
        // Blur horizontal: Bloom[0] -> Bloom[1]
        m_context->PSSetShader(m_blur_ps, nullptr, 0);
        set_cb(1.0f, 0.0f, tx, ty);
        m_context->PSSetShaderResources(0, 1, &m_bloom_srv[0]);
        draw_to(m_bloom_rtv[1]);
        // Blur vertikal: Bloom[1] -> Bloom[0]
        set_cb(0.0f, 1.0f, tx, ty);
        m_context->PSSetShaderResources(0, 1, &m_bloom_srv[1]);
        draw_to(m_bloom_rtv[0]);
    }

    // Komposition: Szene (+ Bloom) -> Backbuffer, mit Color/Vignette.
    D3D11_VIEWPORT vp{0.0f, 0.0f, static_cast<float>(m_width), static_cast<float>(m_height), 0.0f, 1.0f};
    m_context->RSSetViewports(1, &vp);
    set_cb(0.0f, 0.0f, 1.0f / static_cast<float>(m_width), 1.0f / static_cast<float>(m_height));
    m_context->PSSetShader(m_composite_ps, nullptr, 0);
    m_context->PSSetShaderResources(0, 1, &m_scene_srv);
    ID3D11ShaderResourceView* bloom_srv = p.bloom_on ? m_bloom_srv[0] : nullptr;
    m_context->PSSetShaderResources(1, 1, &bloom_srv);
    // C12/C8: Tiefe nur binden, wenn ein tiefenbasierter Effekt aktiv ist.
    ID3D11ShaderResourceView* depth_srv = (p.dof_on || p.outline_on || p.ao_on) ? m_depth_srv : nullptr;
    m_context->PSSetShaderResources(2, 1, &depth_srv);
    // C2: bei Kantenglättung erst ins LDR-Zwischenziel, sonst direkt Backbuffer.
    const bool aa = p.smaa_on && m_smaa_edge_vs && m_smaa_edge_ps && m_smaa_blend_vs &&
                    m_smaa_blend_ps && m_smaa_neigh_vs && m_smaa_neigh_ps &&
                    m_aa_rtv && m_aa_srv && m_smaa_edges_rtv && m_smaa_blend_rtv &&
                    m_smaa_area_srv && m_smaa_search_srv && m_smaa_cb;
    draw_to(aa ? m_aa_rtv : m_rtv);
    ID3D11ShaderResourceView* null_srv = nullptr;
    m_context->PSSetShaderResources(0, 1, &null_srv);
    m_context->PSSetShaderResources(1, 1, &null_srv);
    m_context->PSSetShaderResources(2, 1, &null_srv);

    // C2+: echtes SMAA 1x in drei Pässen auf das Kompositionsergebnis. Die
    // Sampler sind statisch im Shader definiert (Referenz), nur Texturen binden.
    if (aa) {
        m_context->OMSetRenderTargets(0, nullptr, nullptr);   // Kompositionsziel lösen
        D3D11_MAPPED_SUBRESOURCE sm{};
        if (SUCCEEDED(m_context->Map(m_smaa_cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &sm))) {
            SmaaCB scb;
            scb.rt_metrics[0] = 1.0f / static_cast<float>(m_width);
            scb.rt_metrics[1] = 1.0f / static_cast<float>(m_height);
            scb.rt_metrics[2] = static_cast<float>(m_width);
            scb.rt_metrics[3] = static_cast<float>(m_height);
            scb.params[0] = p.smaa_intensity; scb.params[1] = scb.params[2] = scb.params[3] = 0.0f;
            std::memcpy(sm.pData, &scb, sizeof(scb));
            m_context->Unmap(m_smaa_cb, 0);
        }
        m_context->VSSetConstantBuffers(0, 1, &m_smaa_cb);
        m_context->PSSetConstantBuffers(0, 1, &m_smaa_cb);
        const float zero[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        m_context->ClearRenderTargetView(m_smaa_edges_rtv, zero);   // Edge-Detection discardet Nicht-Kanten

        // Pass 1: Kantenerkennung (colorTex -> edgesTex).
        m_context->VSSetShader(m_smaa_edge_vs, nullptr, 0);
        m_context->PSSetShader(m_smaa_edge_ps, nullptr, 0);
        m_context->PSSetShaderResources(0, 1, &m_aa_srv);
        draw_to(m_smaa_edges_rtv);
        m_context->PSSetShaderResources(0, 1, &null_srv);

        // Pass 2: Blend-Gewichte (edgesTex + areaTex + searchTex -> blendTex).
        m_context->VSSetShader(m_smaa_blend_vs, nullptr, 0);
        m_context->PSSetShader(m_smaa_blend_ps, nullptr, 0);
        m_context->PSSetShaderResources(1, 1, &m_smaa_edges_srv);
        m_context->PSSetShaderResources(3, 1, &m_smaa_area_srv);
        m_context->PSSetShaderResources(4, 1, &m_smaa_search_srv);
        draw_to(m_smaa_blend_rtv);
        m_context->PSSetShaderResources(1, 1, &null_srv);
        m_context->PSSetShaderResources(3, 1, &null_srv);
        m_context->PSSetShaderResources(4, 1, &null_srv);

        // Pass 3: Nachbarschafts-Blending (colorTex + blendTex -> Backbuffer).
        m_context->VSSetShader(m_smaa_neigh_vs, nullptr, 0);
        m_context->PSSetShader(m_smaa_neigh_ps, nullptr, 0);
        m_context->PSSetShaderResources(0, 1, &m_aa_srv);
        m_context->PSSetShaderResources(2, 1, &m_smaa_blend_srv);
        draw_to(m_rtv);
        m_context->PSSetShaderResources(0, 1, &null_srv);
        m_context->PSSetShaderResources(2, 1, &null_srv);
    }
}

// A8/S5: Snapshot-Ziele für freeze/transition (Backbuffer-Format, volle Auflösung).
bool Renderer::create_freeze_targets(int width, int height) {
    release_freeze_targets();
    if (!m_device || width <= 0 || height <= 0) return false;
    D3D11_TEXTURE2D_DESC td{};
    td.Width = static_cast<UINT>(width); td.Height = static_cast<UINT>(height);
    td.MipLevels = 1; td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    HRESULT h = m_device->CreateTexture2D(&td, nullptr, &m_freeze_last_tex);
    if (FAILED(h)) { log_error("Freeze-Last-Textur fehlgeschlagen: " + hresult_text(h)); return false; }
    h = m_device->CreateTexture2D(&td, nullptr, &m_freeze_tex);
    if (FAILED(h)) { log_error("Freeze-Textur fehlgeschlagen: " + hresult_text(h)); return false; }
    h = m_device->CreateShaderResourceView(m_freeze_tex, nullptr, &m_freeze_srv);
    if (FAILED(h)) { log_error("Freeze-SRV fehlgeschlagen: " + hresult_text(h)); return false; }
    D3D11_BLEND_DESC bd{};
    bd.RenderTarget[0].BlendEnable = TRUE;
    bd.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
    bd.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    bd.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    bd.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    bd.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    bd.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    bd.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    h = m_device->CreateBlendState(&bd, &m_freeze_blend);
    if (FAILED(h)) { log_error("Freeze-Blend fehlgeschlagen: " + hresult_text(h)); return false; }
    D3D11_BUFFER_DESC cbd{};
    cbd.ByteWidth = 16;   // float4 gFreezeParams
    cbd.Usage = D3D11_USAGE_DYNAMIC;
    cbd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    cbd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    h = m_device->CreateBuffer(&cbd, nullptr, &m_freeze_cb);
    if (FAILED(h)) { log_error("Freeze-CB fehlgeschlagen: " + hresult_text(h)); return false; }
    ID3DBlob* b = nullptr;
    if (!compile_post_stage("FreezePS", "ps_5_0", &b)) return false;
    h = m_device->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &m_freeze_ps);
    b->Release();
    if (FAILED(h)) { log_error("Freeze-PS fehlgeschlagen: " + hresult_text(h)); return false; }
    return true;
}

void Renderer::release_freeze_targets() {
    if (m_freeze_ps) { m_freeze_ps->Release(); m_freeze_ps = nullptr; }
    if (m_freeze_cb) { m_freeze_cb->Release(); m_freeze_cb = nullptr; }
    if (m_freeze_blend) { m_freeze_blend->Release(); m_freeze_blend = nullptr; }
    if (m_freeze_srv) { m_freeze_srv->Release(); m_freeze_srv = nullptr; }
    if (m_freeze_tex) { m_freeze_tex->Release(); m_freeze_tex = nullptr; }
    if (m_freeze_last_tex) { m_freeze_last_tex->Release(); m_freeze_last_tex = nullptr; }
    m_transition.reset();
}

// Das zuletzt präsentierte Bild sichern (Backbuffer -> m_freeze_last_tex).
void Renderer::capture_last_frame() {
    if (!m_freeze_last_tex || !m_swap || !m_context) return;
    ID3D11Texture2D* back = nullptr;
    if (FAILED(m_swap->GetBuffer(0, IID_ID3D11Texture2D, reinterpret_cast<void**>(&back))) || !back) return;
    m_context->CopySubresourceRegion(m_freeze_last_tex, 0, 0, 0, 0, back, 0, nullptr);
    back->Release();
}

// A8/S5: das zuletzt gezeigte Bild einfrieren (Snapshot für die Überblendung).
void Renderer::freeze_frame() {
    m_transition.freeze();
    if (!m_freeze_tex || !m_freeze_last_tex || !m_context) return;
    m_context->CopySubresourceRegion(m_freeze_tex, 0, 0, 0, 0, m_freeze_last_tex, 0, nullptr);
}

int Renderer::start_transition(int frames) {
    return m_transition.transition(frames);
}

// Eingefrorenes Bild mit fallender Deckkraft über das neue Bild mischen.
void Renderer::render_freeze_blend() {
    if (!m_transition.active()) return;
    if (!m_freeze_srv || !m_freeze_ps || !m_freeze_cb || !m_freeze_blend ||
        !m_post_vs || !m_post_samp || !m_rtv) {
        m_transition.advance();   // ohne Ziele die Dauer trotzdem herunterzählen
        return;
    }
    m_context->OMSetRenderTargets(1, &m_rtv, nullptr);
    D3D11_VIEWPORT vp{0.0f, 0.0f, static_cast<float>(m_width), static_cast<float>(m_height), 0.0f, 1.0f};
    m_context->RSSetViewports(1, &vp);
    D3D11_MAPPED_SUBRESOURCE sm{};
    if (SUCCEEDED(m_context->Map(m_freeze_cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &sm))) {
        const float params[4] = {m_transition.overlay_alpha(), 0.0f, 0.0f, 0.0f};
        std::memcpy(sm.pData, params, sizeof(params));
        m_context->Unmap(m_freeze_cb, 0);
    }
    // Vollständiger Fullscreen-Zustand: das 2D-UI hat eigene VB/RS hinterlassen.
    m_context->IASetInputLayout(nullptr);
    m_context->IASetVertexBuffers(0, 0, nullptr, nullptr, nullptr);
    m_context->IASetIndexBuffer(nullptr, DXGI_FORMAT_UNKNOWN, 0);
    m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    m_context->VSSetShader(m_post_vs, nullptr, 0);
    m_context->PSSetShader(m_freeze_ps, nullptr, 0);
    m_context->PSSetConstantBuffers(5, 1, &m_freeze_cb);
    m_context->PSSetShaderResources(5, 1, &m_freeze_srv);
    m_context->PSSetSamplers(5, 1, &m_post_samp);
    m_context->OMSetBlendState(m_freeze_blend, nullptr, 0xFFFFFFFF);
    m_context->OMSetDepthStencilState(nullptr, 0);
    m_context->RSSetState(nullptr);
    m_context->Draw(3, 0);
    m_context->OMSetBlendState(nullptr, nullptr, 0xFFFFFFFF);
    ID3D11ShaderResourceView* null_srv = nullptr;
    m_context->PSSetShaderResources(5, 1, &null_srv);
    m_transition.advance();
}

// C6 planar: Spiegel-Target (halbe Auflösung) + Rasterizer ohne Culling.
bool Renderer::create_reflection(int width, int height) {
    if (!m_device || width <= 0 || height <= 0) return false;
    m_refl_w = std::max(1, width / 2);
    m_refl_h = std::max(1, height / 2);
    D3D11_TEXTURE2D_DESC td{};
    td.Width = static_cast<UINT>(m_refl_w); td.Height = static_cast<UINT>(m_refl_h);
    td.MipLevels = 1; td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    HRESULT hr = m_device->CreateTexture2D(&td, nullptr, &m_refl_tex);
    if (FAILED(hr)) { log_error("Reflexions-Textur fehlgeschlagen: " + hresult_text(hr)); return false; }
    hr = m_device->CreateRenderTargetView(m_refl_tex, nullptr, &m_refl_rtv);
    if (FAILED(hr)) { log_error("Reflexions-RTV fehlgeschlagen: " + hresult_text(hr)); return false; }
    hr = m_device->CreateShaderResourceView(m_refl_tex, nullptr, &m_refl_srv);
    if (FAILED(hr)) { log_error("Reflexions-SRV fehlgeschlagen: " + hresult_text(hr)); return false; }

    D3D11_TEXTURE2D_DESC dd{};
    dd.Width = static_cast<UINT>(m_refl_w); dd.Height = static_cast<UINT>(m_refl_h);
    dd.MipLevels = 1; dd.ArraySize = 1;
    dd.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
    dd.SampleDesc.Count = 1;
    dd.Usage = D3D11_USAGE_DEFAULT;
    dd.BindFlags = D3D11_BIND_DEPTH_STENCIL;
    hr = m_device->CreateTexture2D(&dd, nullptr, &m_refl_depth_tex);
    if (FAILED(hr)) { log_error("Reflexions-Tiefe fehlgeschlagen: " + hresult_text(hr)); return false; }
    hr = m_device->CreateDepthStencilView(m_refl_depth_tex, nullptr, &m_refl_dsv);
    if (FAILED(hr)) { log_error("Reflexions-DSV fehlgeschlagen: " + hresult_text(hr)); return false; }

    D3D11_RASTERIZER_DESC rd{};
    rd.FillMode = D3D11_FILL_SOLID;
    rd.CullMode = D3D11_CULL_NONE;   // Spiegelung kehrt die Dreiecks-Windung um
    rd.DepthClipEnable = TRUE;
    hr = m_device->CreateRasterizerState(&rd, &m_refl_rs);
    if (FAILED(hr)) { log_error("Reflexions-Rasterizer fehlgeschlagen: " + hresult_text(hr)); return false; }
    return true;
}

void Renderer::release_reflection() {
    if (m_refl_rs) { m_refl_rs->Release(); m_refl_rs = nullptr; }
    if (m_refl_dsv) { m_refl_dsv->Release(); m_refl_dsv = nullptr; }
    if (m_refl_depth_tex) { m_refl_depth_tex->Release(); m_refl_depth_tex = nullptr; }
    if (m_refl_srv) { m_refl_srv->Release(); m_refl_srv = nullptr; }
    if (m_refl_rtv) { m_refl_rtv->Release(); m_refl_rtv = nullptr; }
    if (m_refl_tex) { m_refl_tex->Release(); m_refl_tex = nullptr; }
    m_refl_w = m_refl_h = 0;
}

// C6: Wasser-Shader/Blend/DSS/CB anlegen.
bool Renderer::create_water() {
    if (!m_device) return false;
    ID3DBlob* blob = nullptr;
    if (!compile_stage("WaterVS", "vs_5_0", &blob)) return false;
    HRESULT hr = m_device->CreateVertexShader(blob->GetBufferPointer(), blob->GetBufferSize(), nullptr, &m_water_vs);
    blob->Release();
    if (FAILED(hr)) { log_error("Water-VS fehlgeschlagen: " + hresult_text(hr)); return false; }
    if (!compile_stage("WaterPS", "ps_5_0", &blob)) return false;
    hr = m_device->CreatePixelShader(blob->GetBufferPointer(), blob->GetBufferSize(), nullptr, &m_water_ps);
    blob->Release();
    if (FAILED(hr)) { log_error("Water-PS fehlgeschlagen: " + hresult_text(hr)); return false; }

    D3D11_BUFFER_DESC cbd{};
    cbd.ByteWidth = sizeof(WaterCB);
    cbd.Usage = D3D11_USAGE_DYNAMIC;
    cbd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    cbd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(m_device->CreateBuffer(&cbd, nullptr, &m_water_cb))) { log_error("Water-CB fehlgeschlagen"); return false; }

    D3D11_BLEND_DESC bd{};
    bd.RenderTarget[0].BlendEnable = TRUE;
    bd.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
    bd.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    bd.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    bd.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    bd.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    bd.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    bd.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    if (FAILED(m_device->CreateBlendState(&bd, &m_water_blend))) { log_error("Water-Blend fehlgeschlagen"); return false; }

    D3D11_DEPTH_STENCIL_DESC dd{};
    dd.DepthEnable = TRUE;
    dd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;   // Wasser schreibt keine Tiefe
    dd.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
    if (FAILED(m_device->CreateDepthStencilState(&dd, &m_water_dss))) { log_error("Water-DSS fehlgeschlagen"); return false; }
    D3D11_SAMPLER_DESC wsd{};
    wsd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    wsd.AddressU = wsd.AddressV = wsd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    wsd.MaxLOD = D3D11_FLOAT32_MAX;
    if (FAILED(m_device->CreateSamplerState(&wsd, &m_water_samp))) { log_error("Water-Sampler fehlgeschlagen"); return false; }
    return true;
}

void Renderer::release_water() {
    if (m_water_samp) { m_water_samp->Release(); m_water_samp = nullptr; }
    if (m_water_dss) { m_water_dss->Release(); m_water_dss = nullptr; }
    if (m_water_blend) { m_water_blend->Release(); m_water_blend = nullptr; }
    if (m_water_cb) { m_water_cb->Release(); m_water_cb = nullptr; }
    if (m_water_ps) { m_water_ps->Release(); m_water_ps = nullptr; }
    if (m_water_vs) { m_water_vs->Release(); m_water_vs = nullptr; }
}

// C6: Wasser-Quad nach der opaque Szene (alpha-blendet über den Hintergrund).
void Renderer::render_water() {
    if (!m_water.on || !m_water_vs || !m_water_ps || !m_water_cb || !m_water_blend || !m_water_dss) return;
    const WaterSettings ws = water_sanitized(m_water);
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (FAILED(m_context->Map(m_water_cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) return;
    WaterCB cb;
    std::memcpy(cb.view_proj, m_view_proj.m, sizeof(cb.view_proj));
    cb.cam[0] = m_eye.x; cb.cam[1] = m_eye.y; cb.cam[2] = m_eye.z; cb.cam[3] = 0.0f;
    cb.params[0] = ws.height; cb.params[1] = ws.reflectivity; cb.params[2] = ws.waves; cb.params[3] = sky_time_seconds();
    cb.color[0] = ((ws.color >> 16) & 0xFF) / 255.0f;
    cb.color[1] = ((ws.color >> 8) & 0xFF) / 255.0f;
    cb.color[2] = (ws.color & 0xFF) / 255.0f;
    cb.color[3] = ws.alpha;
    cb.sky_top[0] = ((m_sky_top >> 16) & 0xFF) / 255.0f;
    cb.sky_top[1] = ((m_sky_top >> 8) & 0xFF) / 255.0f;
    cb.sky_top[2] = (m_sky_top & 0xFF) / 255.0f; cb.sky_top[3] = 1.0f;
    cb.sky_bottom[0] = ((m_sky_bottom >> 16) & 0xFF) / 255.0f;
    cb.sky_bottom[1] = ((m_sky_bottom >> 8) & 0xFF) / 255.0f;
    cb.sky_bottom[2] = (m_sky_bottom & 0xFF) / 255.0f; cb.sky_bottom[3] = 1.0f;
    const Vec3 sun = normalize(m_sun);
    cb.sun[0] = sun.x; cb.sun[1] = sun.y; cb.sun[2] = sun.z; cb.sun[3] = 0.0f;
    for (int k = 0; k < 3; ++k) { cb.sun_rgb[k] = m_look.sun_rgb[k]; cb.tone[k] = m_look.tone[k]; }
    cb.sun_rgb[3] = 1.0f; cb.tone[3] = m_look.tone[3];
    const bool have_refl = m_refl_srv && m_water_samp;
    cb.texel[0] = 1.0f / static_cast<float>(m_width);
    cb.texel[1] = 1.0f / static_cast<float>(m_height);
    cb.texel[2] = have_refl ? 1.0f : 0.0f; cb.texel[3] = 0.0f;
    std::memcpy(mapped.pData, &cb, sizeof(cb));
    m_context->Unmap(m_water_cb, 0);

    m_context->IASetInputLayout(nullptr);
    m_context->IASetVertexBuffers(0, 0, nullptr, nullptr, nullptr);
    m_context->IASetIndexBuffer(nullptr, DXGI_FORMAT_UNKNOWN, 0);
    m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    m_context->VSSetShader(m_water_vs, nullptr, 0);
    m_context->PSSetShader(m_water_ps, nullptr, 0);
    m_context->VSSetConstantBuffers(1, 1, &m_water_cb);
    m_context->PSSetConstantBuffers(1, 1, &m_water_cb);
    if (have_refl) {
        m_context->PSSetShaderResources(2, 1, &m_refl_srv);
        m_context->PSSetSamplers(0, 1, &m_water_samp);
    }
    m_context->OMSetBlendState(m_water_blend, nullptr, 0xFFFFFFFF);
    m_context->OMSetDepthStencilState(m_water_dss, 0);
    m_context->Draw(6, 0);
    if (have_refl) {
        ID3D11ShaderResourceView* null_srv = nullptr;
        m_context->PSSetShaderResources(2, 1, &null_srv);
    }

    apply_pipeline();   // Hauptszene-Pipeline wiederherstellen
}

void Renderer::resize(int width, int height) {
    if (!m_swap || width <= 0 || height <= 0) return;

    release_targets();
    release_post();
    HRESULT hr = m_swap->ResizeBuffers(0, static_cast<UINT>(width), static_cast<UINT>(height),
                                      DXGI_FORMAT_UNKNOWN, 0);
    if (FAILED(hr)) {
        log_error("ResizeBuffers fehlgeschlagen: " + hresult_text(hr));
        return;
    }
    create_targets(width, height);
    create_post(width, height);
    if (!create_freeze_targets(width, height)) release_freeze_targets();
    m_width = width;
    m_height = height;
    m_ui.resize(width, height);

    // Etappe 18j: Nach ResizeBuffers ist der Inhalt des Backbuffers UNDEFINIERT.
    // Beim Ziehen der Fensterkante (Windows-Modalschleife) pausiert unsere
    // Render-Schleife, deshalb blieben schwarze/garbage-Flächen stehen.
    // Einmal leeren + präsentieren liefert sofort ein sauberes Bild.
    if (m_rtv) {
        const float c[4] = {
            ((m_clear_rgb >> 16) & 0xFF) / 255.0f,
            ((m_clear_rgb >> 8) & 0xFF) / 255.0f,
            (m_clear_rgb & 0xFF) / 255.0f,
            1.0f,
        };
        m_context->ClearRenderTargetView(m_rtv, c);
        if (m_dsv) m_context->ClearDepthStencilView(
            m_dsv, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
        m_swap->Present(0, 0);
    }
}

void Renderer::apply_pipeline() {
    const UINT stride = sizeof(MeshVertex);
    const UINT offset = 0;

    // Zustand zurücksetzen, den die UI-Schicht ändern kann (Blend, Tiefe, Raster).
    m_context->OMSetDepthStencilState(nullptr, 0);
    m_context->OMSetBlendState(nullptr, nullptr, 0xFFFFFFFF);
    m_context->RSSetState(nullptr);

    m_context->IASetInputLayout(m_layout);
    m_context->IASetVertexBuffers(0, 1, &m_vb, &stride, &offset);
    m_context->IASetIndexBuffer(m_ib, DXGI_FORMAT_R16_UINT, 0);
    m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    m_context->VSSetShader(m_vs, nullptr, 0);
    m_context->PSSetShader(m_ps, nullptr, 0);
    m_context->VSSetConstantBuffers(0, 1, &m_frame_cb);
    m_context->VSSetConstantBuffers(1, 1, &m_object_cb);
    m_context->PSSetConstantBuffers(0, 1, &m_frame_cb);  // gSun/gShadow werden im PS gebraucht
    m_context->PSSetConstantBuffers(1, 1, &m_object_cb);
    m_context->PSSetSamplers(0, 1, &m_samp);
    m_context->PSSetSamplers(1, 1, &m_shadow_samp);
    if (m_shadow_srv) m_context->PSSetShaderResources(1, 1, &m_shadow_srv);
}

void Renderer::begin_frame(const Mat4& view_proj, const Vec3& eye) {
    if (!m_context || !m_rtv) return;
    m_eye = eye;

    const float c[4] = {
        ((m_clear_rgb >> 16) & 0xFF) / 255.0f,
        ((m_clear_rgb >> 8) & 0xFF) / 255.0f,
        (m_clear_rgb & 0xFF) / 255.0f,
        1.0f,
    };
    // Teil C: bei aktivem Post auf das HDR-Szenenziel rendern, sonst direkt
    // auf den Backbuffer (bisheriges Verhalten unverändert).
    if (post_active()) {
        m_context->OMSetRenderTargets(1, &m_scene_rtv, m_dsv);
        m_context->ClearRenderTargetView(m_scene_rtv, c);
    } else {
        m_context->ClearRenderTargetView(m_rtv, c);
    }
    m_context->ClearDepthStencilView(m_dsv, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);

    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(m_context->Map(m_frame_cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        FrameCB cb;
        std::memcpy(cb.view_proj, view_proj.m, sizeof(cb.view_proj));
        Vec3 sun = normalize(m_sun);
        cb.sun[0] = sun.x; cb.sun[1] = sun.y; cb.sun[2] = sun.z;
        cb.sun[3] = m_ambient;

        // Licht-Kamera (Etappe 35): folgt der KAMERA statt fest auf die
        // Kartenmitte. Der Bereich wächst mit der Kamerahöhe (nah = scharf,
        // Übersicht = größer); vorher deckten 2048 Texel fest 360 m ab
        // (~18 cm pro Texel, breite weiche Kanten, weit weg gar kein Schatten).
        m_view_proj = view_proj;
        bool inv_ok = false;
        const Mat4 inv_vp = inverse(view_proj, &inv_ok);
        Vec3 center{m_eye.x, 10.0f, m_eye.z};
        if (inv_ok) {
            // Schattenmitte etwas in Blickrichtung vorschieben (Bildmitte am Boden).
            const float* iv = inv_vp.m;
            const float fx = iv[8] + iv[12], fy = iv[9] + iv[13], fz = iv[10] + iv[14], fw = iv[11] + iv[15];
            if (std::fabs(fw) > 1e-6f) {
                Vec3 far_pt{fx / fw, fy / fw, fz / fw};
                Vec3 fwd = normalize(sub(far_pt, m_eye));
                Vec3 flat = normalize(Vec3{fwd.x, 0.0f, fwd.z});
                center = add(center, scale(flat, 25.0f));
            }
        }
        const float range = std::clamp(std::fabs(m_eye.y - 10.0f) * 2.5f + 90.0f, 110.0f, 360.0f);
        Vec3 eye = add(center, scale(sun, 200.0f));
        Mat4 lview = look_at_lh(eye, center, Vec3{0.0f, 1.0f, 0.0f});
        Mat4 lproj = orthographic_lh(range, range, 1.0f, 420.0f);
        m_light_vp = mul(lview, lproj);
        // Auf ganze Schatten-Texel einrasten: verhindert Flimmern der
        // Schattenkanten, wenn die Kamera sich bewegt.
        {
            const float ox = m_light_vp.m[12] * (kShadowSize * 0.5f);
            const float oy = m_light_vp.m[13] * (kShadowSize * 0.5f);
            m_light_vp.m[12] += (std::round(ox) - ox) / (kShadowSize * 0.5f);
            m_light_vp.m[13] += (std::round(oy) - oy) / (kShadowSize * 0.5f);
        }
        std::memcpy(cb.light_vp, m_light_vp.m, sizeof(cb.light_vp));
        cb.shadow[0] = (m_shadows_on && m_shadow_dsv && m_shadow_srv) ? 1.0f : 0.0f;
        cb.shadow[1] = 0.00025f;
        cb.shadow[2] = cb.shadow[3] = 0.0f;
        cb.fog[0] = m_fog_on ? 1.0f : 0.0f;
        cb.fog[1] = m_fog_far;
        cb.fog[2] = ((m_fog_rgb >> 16) & 0xFF) / 255.0f;
        cb.fog[3] = ((m_fog_rgb >> 8) & 0xFF) / 255.0f;
        cb.cam_pos[0] = m_eye.x; cb.cam_pos[1] = m_eye.y; cb.cam_pos[2] = m_eye.z;
        cb.cam_pos[3] = (m_fog_rgb & 0xFF) / 255.0f;
        // Etappe 35: Licht-/Wolken-/Tönungswerte.
        for (int k = 0; k < 3; ++k) {
            cb.sun_color[k] = m_look.sun_rgb[k];
            cb.amb_color[k] = m_look.ambient_rgb[k];
            cb.tone[k] = m_look.tone[k];
        }
        cb.sun_color[3] = m_look.cloud_shadow;
        cb.amb_color[3] = 1.0f / static_cast<float>(kShadowSize);
        cb.cloud[0] = m_look.clouds;
        cb.cloud[1] = m_look.cloud_speed[0];
        cb.cloud[2] = m_look.cloud_speed[1];
        cb.cloud[3] = sky_time_seconds();
        cb.tone[3] = m_look.tone[3];
        cb.clip_plane[0] = cb.clip_plane[1] = cb.clip_plane[2] = cb.clip_plane[3] = 0.0f;
        static_assert(sizeof(FrameCB) == sizeof(m_frame_data), "FrameCB-Größe passt nicht zur CPU-Kopie");
        std::memcpy(m_frame_data, &cb, sizeof(cb));   // C6 planar: für Spiegel-Pass
        std::memcpy(mapped.pData, &cb, sizeof(cb));
        m_context->Unmap(m_frame_cb, 0);
    }

    apply_pipeline();
    m_cmds.clear();
    m_mesh_cmds.clear();
    m_ui.clear();
    m_last_instanced_draws = 0;
    m_last_lod_draws = 0;
    m_last_culled = 0;
}

// C4: baut den Textur-Sampler aus m_tex_filter. Wird beim Start und bei
// jeder Änderung aufgerufen. Standard mode 0 = Point (bisheriger Retro-Look).
void Renderer::rebuild_texture_sampler() {
    if (!m_device) return;
    const TextureFilterSettings f = texture_filter_sanitized(m_tex_filter);
    D3D11_SAMPLER_DESC sd{};
    switch (f.mode) {
        case 1:  sd.Filter = D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT; break;  // Bilinear
        case 2:  sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;       break;  // Trilinear
        case 3:  sd.Filter = D3D11_FILTER_ANISOTROPIC;              break;  // Anisotrop
        default: sd.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;        break;  // Point
    }
    sd.AddressU = D3D11_TEXTURE_ADDRESS_WRAP;
    sd.AddressV = D3D11_TEXTURE_ADDRESS_WRAP;
    sd.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
    sd.MaxAnisotropy = static_cast<UINT>(f.mode == 3 ? f.anisotropy : 1);
    sd.ComparisonFunc = D3D11_COMPARISON_NEVER;
    sd.MinLOD = 0.0f;
    sd.MaxLOD = D3D11_FLOAT32_MAX;
    sd.MipLODBias = f.lod_bias;
    ID3D11SamplerState* neu = nullptr;
    if (FAILED(m_device->CreateSamplerState(&sd, &neu)) || !neu) {
        if (neu) neu->Release();
        log_warn_safely("Textur-Sampler konnte nicht neu gebaut werden");
        return;   // alten Sampler behalten
    }
    if (m_samp) m_samp->Release();
    m_samp = neu;
    // Sofort binden, falls die Pipeline schon steht (Laufzeit-Umschaltung).
    if (m_context) m_context->PSSetSamplers(0, 1, &m_samp);
}

void Renderer::set_texture_filter(const TextureFilterSettings& s) {
    const TextureFilterSettings clean = texture_filter_sanitized(s);
    if (clean == m_tex_filter && m_samp) return;
    m_tex_filter = clean;
    rebuild_texture_sampler();
}

int Renderer::add_texture(const std::string& name, int w, int h, const uint8_t* rgba) {
    return add_texture_impl(name, w, h, rgba, false);
}

int Renderer::add_texture_impl(const std::string& name, int w, int h, const uint8_t* rgba, bool internal_atlas) {
    std::size_t byte_count = 0;
    if (!m_device || !world::terrain_valid_texture_name(name) || !rgba ||
        !world::texture_byte_count(w, h, byte_count)) return -1;

    // Ein neu hinzukommender Override kann den bisher verwendeten Basis-Slot
    // ersetzen; Atlas-UV sind bei jeder Änderung der Namensmenge veraltet.
    const int previous_effective = internal_atlas ? -1 : texture_index(name);
    auto& ids = m_project_textures ? m_project_tex_ids : m_base_tex_ids;
    const auto found = ids.find(name);
    const int existing = internal_atlas ? m_atlas_slot : found == ids.end() ? -1 : found->second;
    const bool replace_slot = existing >= 0 && static_cast<size_t>(existing) < m_tex_srvs.size() &&
        static_cast<size_t>(existing) < m_tex_pixels.size() &&
        static_cast<size_t>(existing) < m_tex_sizes.size() && m_tex_srvs[static_cast<size_t>(existing)];
    if (replace_slot && m_tex_sizes[static_cast<size_t>(existing)] == std::pair<int, int>{w, h} &&
        m_tex_pixels[static_cast<size_t>(existing)].size() == byte_count &&
        std::memcmp(m_tex_pixels[static_cast<size_t>(existing)].data(), rgba, byte_count) == 0)
        return existing;
    const std::size_t old_bytes = replace_slot ? m_tex_pixels[static_cast<size_t>(existing)].size() : 0;
    if (m_tex_resident_bytes < old_bytes ||
        byte_count > world::TEXTURE_MAX_RESIDENT_BYTES - (m_tex_resident_bytes - old_bytes)) {
        log_warn_safely("Textur-Speicherbudget erreicht");
        return -1;
    }
    if (!replace_slot && m_tex_free.empty() && m_tex_srvs.size() >= world::TEXTURE_MAX_SLOTS) {
        log_warn_safely("Textur-Slotbudget erreicht");
        return -1;
    }

    // C4: volle Mip-Kette (GenerateMips), damit lineare/anisotrope Filterung
    // sauber arbeitet. Der Standard-Point-Sampler liest nur Mip 0 -> das Bild
    // bleibt unverändert; die Kette wird erst bei Filterwechsel genutzt.
    D3D11_TEXTURE2D_DESC td{};
    td.Width = static_cast<UINT>(w);
    td.Height = static_cast<UINT>(h);
    td.MipLevels = 0;   // komplette Kette bis 1x1
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
    td.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;

    ID3D11Texture2D* tex = nullptr;
    if (FAILED(m_device->CreateTexture2D(&td, nullptr, &tex)) || !tex) {
        if (tex) tex->Release();
        try { log_error("Textur '" + name + "' konnte nicht erstellt werden"); } catch (...) {}
        return -1;
    }
    ID3D11ShaderResourceView* srv = nullptr;
    const HRESULT hr = m_device->CreateShaderResourceView(tex, nullptr, &srv);
    if (FAILED(hr) || !srv) {
        if (srv) srv->Release();
        tex->Release();
        try { log_error("Textur-View '" + name + "' konnte nicht erstellt werden"); } catch (...) {}
        return -1;
    }
    // Oberste Mip-Ebene hochladen, dann die übrigen Ebenen generieren.
    m_context->UpdateSubresource(tex, 0, nullptr, rgba, static_cast<UINT>(w) * 4, 0);
    m_context->GenerateMips(srv);
    tex->Release();

    const bool reuse = !replace_slot && !m_tex_free.empty();
    const int index = replace_slot ? existing : reuse ? m_tex_free.back() : static_cast<int>(m_tex_srvs.size());
    try {
        // Vor dem Einfügen alle potenziellen Allokationen erledigen. Die
        // parallelen Vektoren und die Freiliste behalten so denselben Stand.
        std::vector<uint8_t> copy(rgba, rgba + byte_count);
        if (!replace_slot && !reuse) {
            const size_t next = m_tex_srvs.size() + 1;
            auto reserve_slot = [next](auto& slots) {
                if (slots.capacity() >= next) return;
                size_t grow = slots.capacity() ? slots.capacity() + slots.capacity() / 2 + 1 : 8;
                if (grow < slots.capacity() || grow > slots.max_size()) grow = next;
                slots.reserve(std::max(next, grow));
            };
            reserve_slot(m_tex_srvs);
            reserve_slot(m_tex_pixels);
            reserve_slot(m_tex_sizes);
            reserve_slot(m_tex_free); // auch Freigabe darf nicht allokieren
        }
        if (!replace_slot && !internal_atlas) ids.emplace(name, index);
        if (replace_slot || reuse) {
            if (replace_slot && m_tex_srvs[static_cast<size_t>(index)])
                m_tex_srvs[static_cast<size_t>(index)]->Release();
            m_tex_srvs[static_cast<size_t>(index)] = srv;
            m_tex_pixels[static_cast<size_t>(index)] = std::move(copy);
            m_tex_sizes[static_cast<size_t>(index)] = {w, h};
            if (reuse) m_tex_free.pop_back();
        } else {
            m_tex_srvs.push_back(srv);
            m_tex_pixels.push_back(std::move(copy));
            m_tex_sizes.emplace_back(w, h);
        }
        if (internal_atlas) m_atlas_slot = index;
        m_tex_resident_bytes = m_tex_resident_bytes - old_bytes + byte_count;
    } catch (const std::bad_alloc&) {
        srv->Release();
        log_error_safely("Nicht genügend Speicher für Texturpixel");
        return -1;
    } catch (const std::length_error&) {
        srv->Release();
        log_error_safely("Texturpixel überschreiten den Speicherbereich");
        return -1;
    }
    if (!internal_atlas && m_terrain_tex >= 0 &&
        (m_terrain_tex == m_atlas_slot ||
         (previous_effective >= 0 && m_terrain_tex == previous_effective && previous_effective != index))) {
        // Keine alten Atlas-UV mit einem neu gebauten Atlas mischen. Der
        // Aufrufer baut das Terrain nach der Änderung ausdrücklich neu auf.
        clear_terrain();
        m_terrain_tex = -1;
    }
    m_atlas_dirty = true;
    try { log_info("Textur '" + name + "' registriert (" + std::to_string(w) + "x" + std::to_string(h) + ")"); }
    catch (...) {}
    return index;
}

void Renderer::unbind_texture() {
    if (m_context) {
        ID3D11ShaderResourceView* empty = nullptr;
        m_context->PSSetShaderResources(0, 1, &empty);
    }
}

void Renderer::release_texture_slot(int index) {
    if (index < 0 || static_cast<size_t>(index) >= m_tex_srvs.size() || !m_tex_srvs[index]) return;
    m_tex_srvs[index]->Release();
    m_tex_srvs[index] = nullptr;
    m_tex_resident_bytes -= m_tex_pixels[index].size();
    std::vector<uint8_t>().swap(m_tex_pixels[index]);
    m_tex_sizes[index] = {0, 0};
    m_tex_free.push_back(index); // beim Anlegen des Slots bereits reserviert
}

void Renderer::end_project_textures() {
    unbind_texture();
    // Ein zuvor gebautes Terrain kann Atlas-UV oder einen jetzt freigegebenen
    // Slot enthalten. Der Aufrufer baut es für das nächste Projekt neu auf.
    clear_terrain();
    m_terrain_tex = -1;
    m_cmds.clear();
    for (const auto& entry : m_project_tex_ids) release_texture_slot(entry.second);
    m_project_tex_ids.clear();
    release_texture_slot(m_atlas_slot);
    m_atlas_slot = -1;
    m_atlas_cache = {};
    m_atlas_dirty = true;
    m_project_textures = false;
}

void Renderer::begin_project_textures() {
    end_project_textures();
    m_project_textures = true;
}

bool Renderer::remove_project_texture(const std::string& name) {
    const auto it = m_project_tex_ids.find(name);
    if (it == m_project_tex_ids.end()) return false;
    unbind_texture();
    if (m_terrain_tex == it->second || (m_atlas_slot >= 0 && m_terrain_tex == m_atlas_slot)) {
        clear_terrain();
        m_terrain_tex = -1;
    }
    m_cmds.clear();
    release_texture_slot(it->second);
    m_project_tex_ids.erase(it);
    m_atlas_cache = {};
    m_atlas_dirty = true;
    return true;
}

int Renderer::texture_index(const std::string& name) const {
    const auto project = m_project_tex_ids.find(name);
    if (project != m_project_tex_ids.end()) return project->second;
    const auto base = m_base_tex_ids.find(name);
    return base == m_base_tex_ids.end() ? -1 : base->second;
}

std::vector<std::string> Renderer::texture_names() const {
    std::vector<std::string> names;
    names.reserve(m_base_tex_ids.size() + m_project_tex_ids.size());
    for (const auto& entry : m_base_tex_ids) names.push_back(entry.first);
    for (const auto& entry : m_project_tex_ids)
        if (m_base_tex_ids.find(entry.first) == m_base_tex_ids.end()) names.push_back(entry.first);
    std::sort(names.begin(), names.end());
    return names;
}

bool Renderer::texture_rgba(const std::string& name, std::vector<uint8_t>& out,
                           int& w, int& h) const {
    const int index = texture_index(name);
    if (index < 0 || index >= static_cast<int>(m_tex_pixels.size()) || !m_tex_srvs[index]) return false;
    out = m_tex_pixels[index];
    w = m_tex_sizes[index].first;
    h = m_tex_sizes[index].second;
    return true;
}

// Atlas aller 64x64-Texturen. Bei unveränderten Texturen wiederverwenden;
// bei Änderungen den bisherigen Atlas-Slot ersetzen statt Speicher zu häufen.
world::AtlasInfo Renderer::update_atlas() {
    try {
    if (!m_atlas_dirty && m_atlas_cache.valid) return m_atlas_cache;
    world::AtlasInfo info;
    // Projekt-Overrides gewinnen auch im Atlas. Eingebaute Texturen bleiben
    // in eigenen Slots erhalten und erscheinen nach dem Projektende wieder.
    std::map<std::string, int> effective = m_base_tex_ids;
    for (const auto& entry : m_project_tex_ids) effective.insert_or_assign(entry.first, entry.second);
    const world::AtlasSources sources = world::atlas_sources(effective, m_tex_sizes);
    if (sources.too_many) {
        log_warn_safely("Atlas: mehr als 1024 Kacheln; Einzeltextur als Ersatz");
        return info;
    }
    const auto& entries = sources.entries; // map bereits nach Namen sortiert
    const world::AtlasPlan plan = world::atlas_plan(entries.size());
    if (!plan.ok()) return info;

    const int n = static_cast<int>(entries.size());
    const int cols = plan.cols, rows = plan.rows;

    std::vector<uint8_t> px(plan.rgba_bytes, 0);
    for (int e = 0; e < n; ++e) {
        const auto& pixels = m_tex_pixels[entries[e].second];
        const int col = e % cols, row = e / cols;
        for (int y = 0; y < 64; ++y) {
            const size_t dst = (static_cast<size_t>(row * 64 + y) * cols * 64 + col * 64) * 4;
            std::memcpy(&px[dst], &pixels[static_cast<size_t>(y) * 64 * 4], 64 * 4);
        }
        info.cell_of[entries[e].first] = e;
    }

    info.tex_index = add_texture_impl("atlas", cols * 64, rows * 64, px.data(), true);
    info.cols = cols;
    info.rows = rows;
    info.valid = info.tex_index >= 0;
    if (info.valid) {
        m_atlas_cache = std::move(info);
        m_atlas_dirty = false;
        try {
            log_info("Atlas gebaut: " + std::to_string(n) + " Kacheln, " +
                     std::to_string(cols * 64) + "x" + std::to_string(rows * 64) + " px");
        } catch (...) {}
        return m_atlas_cache;
    }
    return info;
    } catch (const std::bad_alloc&) {
        log_warn_safely("Nicht genügend Speicher für den Atlas; Einzeltextur als Ersatz");
        return {};
    } catch (const std::length_error&) {
        log_warn_safely("Atlas überschreitet den Speicherbereich; Einzeltextur als Ersatz");
        return {};
    }
}

bool Renderer::set_terrain(const std::vector<MeshVertex>& verts, const std::vector<uint32_t>& indices) {
    clear_terrain();
    if (!m_device || verts.empty() || indices.empty()) return false;
    // D3D11 ByteWidth ist UINT, die Draw-Anzahl wird als int gespeichert.
    if (verts.size() > std::numeric_limits<UINT>::max() / sizeof(MeshVertex) ||
        indices.size() > std::numeric_limits<UINT>::max() / sizeof(uint32_t) ||
        indices.size() > static_cast<size_t>(std::numeric_limits<int>::max())) {
        log_error_safely("Gelände-Mesh ist für den Renderer zu groß");
        return false;
    }

    D3D11_BUFFER_DESC bd{};
    bd.Usage = D3D11_USAGE_IMMUTABLE;
    bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    bd.ByteWidth = static_cast<UINT>(sizeof(MeshVertex) * verts.size());
    D3D11_SUBRESOURCE_DATA vd{};
    vd.pSysMem = verts.data();
    if (FAILED(m_device->CreateBuffer(&bd, &vd, &m_terrain_vb))) {
        clear_terrain();
        log_error_safely("Gelände-Vertexbuffer konnte nicht erstellt werden");
        return false;
    }

    D3D11_BUFFER_DESC ibd{};
    ibd.Usage = D3D11_USAGE_IMMUTABLE;
    ibd.BindFlags = D3D11_BIND_INDEX_BUFFER;
    ibd.ByteWidth = static_cast<UINT>(sizeof(uint32_t) * indices.size());
    D3D11_SUBRESOURCE_DATA id{};
    id.pSysMem = indices.data();
    if (FAILED(m_device->CreateBuffer(&ibd, &id, &m_terrain_ib))) {
        clear_terrain();
        log_error_safely("Gelände-Indexbuffer konnte nicht erstellt werden");
        return false;
    }

    m_terrain_index_count = static_cast<int>(indices.size());
    return true;
}

void Renderer::clear_terrain() {
    m_terrain_index_count = 0;
    if (m_terrain_ib) { m_terrain_ib->Release(); m_terrain_ib = nullptr; }
    if (m_terrain_vb) { m_terrain_vb->Release(); m_terrain_vb = nullptr; }
}

// C5: registriert ein Mesh und liefert seine ID (oder -1 bei Fehler).
int Renderer::add_mesh(const std::vector<MeshVertex>& verts, const std::vector<uint32_t>& indices) {
    if (!m_device || verts.empty() || indices.empty()) return -1;
    if (verts.size() > std::numeric_limits<UINT>::max() / sizeof(MeshVertex) ||
        indices.size() > std::numeric_limits<UINT>::max() / sizeof(uint32_t) ||
        indices.size() > static_cast<size_t>(std::numeric_limits<int>::max())) {
        log_error_safely("Modell-Mesh ist für den Renderer zu groß");
        return -1;
    }
    GpuMesh mesh;
    D3D11_BUFFER_DESC bd{};
    bd.Usage = D3D11_USAGE_IMMUTABLE;
    bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    bd.ByteWidth = static_cast<UINT>(sizeof(MeshVertex) * verts.size());
    D3D11_SUBRESOURCE_DATA vd{};
    vd.pSysMem = verts.data();
    if (FAILED(m_device->CreateBuffer(&bd, &vd, &mesh.vb)) || !mesh.vb) {
        if (mesh.vb) mesh.vb->Release();
        log_error_safely("Modell-Vertexbuffer konnte nicht erstellt werden");
        return -1;
    }
    D3D11_BUFFER_DESC ibd{};
    ibd.Usage = D3D11_USAGE_IMMUTABLE;
    ibd.BindFlags = D3D11_BIND_INDEX_BUFFER;
    ibd.ByteWidth = static_cast<UINT>(sizeof(uint32_t) * indices.size());
    D3D11_SUBRESOURCE_DATA id{};
    id.pSysMem = indices.data();
    if (FAILED(m_device->CreateBuffer(&ibd, &id, &mesh.ib)) || !mesh.ib) {
        if (mesh.ib) mesh.ib->Release();
        mesh.vb->Release();
        log_error_safely("Modell-Indexbuffer konnte nicht erstellt werden");
        return -1;
    }
    mesh.count = static_cast<int>(indices.size());
    mesh.lod_mesh = -1;
    mesh.lod_distance = 0.0f;
    m_meshes.push_back(mesh);
    return static_cast<int>(m_meshes.size()) - 1;
}

// 3D-Optimierung: Mesh in den Renderer-Registrieren, aber bereits optimiert
// (Ursprung auf Fuss, verschweisst, Normalen) - und optional mit LOD-Stufe.
// Rune::Gfx.parse_model ruft das; die genaue Aufbereitung steht in
// gfx/model_optimize.h (kopflos getestet).
int Renderer::add_model(const ModelData& data, bool weld, int lod_mesh, float lod_distance) {
    ModelData work = data;
    // Nur die Aufbereitung selbst ist hier wichtig (Zahlen fuer Log/Tests
    // liefert model_prepare in gfx/model_optimize.h) - kein ungenutztes
    // Zwischenobjekt, das -Wunused-but-set-variable reizen wuerde.
    if (weld) model_weld_vertices(work);
    model_drop_degenerate(work);
    bool has_normals = false;
    for (const MeshVertex& v : work.verts) {
        if (v.nrm.x != 0.0f || v.nrm.y != 0.0f || v.nrm.z != 0.0f) { has_normals = true; break; }
    }
    if (!has_normals) model_recompute_normals(work);
    const int id = add_mesh(work.verts, work.indices);
    if (id >= 0) set_mesh_lod(id, lod_mesh, lod_distance);
    return id;
}

void Renderer::clear_meshes() {
    for (GpuMesh& m : m_meshes) {
        if (m.ib) m.ib->Release();
        if (m.vb) m.vb->Release();
    }
    m_meshes.clear();
    m_mesh_cmds.clear();
}

// 3D-Optimierung: groebere Stufe fuer die Ferne. Die LOD-ID darf noch nicht
// existieren (Modelle koennen nacheinander registriert werden); ungueltige
// Angaben schalten LOD einfach ab, statt zu werfen.
void Renderer::set_mesh_lod(int mesh, int lod_mesh, float lod_distance) {
    if (mesh < 0 || mesh >= static_cast<int>(m_meshes.size())) return;
    if (!(lod_distance > 0.0f) || !(lod_distance < 1.0e6f) || lod_mesh == mesh) {
        m_meshes[static_cast<std::size_t>(mesh)].lod_mesh = -1;
        m_meshes[static_cast<std::size_t>(mesh)].lod_distance = 0.0f;
        return;
    }
    m_meshes[static_cast<std::size_t>(mesh)].lod_mesh = lod_mesh;
    m_meshes[static_cast<std::size_t>(mesh)].lod_distance = lod_distance;
}

void Renderer::push_mesh(int mesh, const Vec3& pos, const Vec3& size, const Vec3& rot,
                         uint32_t rgb, int tex, float tile) {
    if (mesh < 0 || mesh >= static_cast<int>(m_meshes.size())) return;
    MeshCmd cmd{};
    cmd.mesh = mesh;
    cmd.pos = pos; cmd.size = size; cmd.rot = rot;
    cmd.color = Vec4{((rgb >> 16) & 0xFF) / 255.0f, ((rgb >> 8) & 0xFF) / 255.0f,
                     (rgb & 0xFF) / 255.0f, 1.0f};
    cmd.tex = tex; cmd.tile = tile;
    m_mesh_cmds.push_back(cmd);
}

bool Renderer::save_screenshot(const std::string& path) {
    if (!m_swap || !m_device || !m_context) return false;

    ID3D11Texture2D* back = nullptr;
    if (FAILED(m_swap->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&back))) || !back) {
        log_error("Screenshot: Backbuffer nicht verfügbar");
        return false;
    }

    D3D11_TEXTURE2D_DESC desc{};
    back->GetDesc(&desc);

    D3D11_TEXTURE2D_DESC sd = desc;
    sd.Usage = D3D11_USAGE_STAGING;
    sd.BindFlags = 0;
    sd.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    sd.MiscFlags = 0;
    sd.MipLevels = 1;
    sd.ArraySize = 1;

    ID3D11Texture2D* staging = nullptr;
    if (FAILED(m_device->CreateTexture2D(&sd, nullptr, &staging)) || !staging) {
        back->Release();
        log_error("Screenshot: Staging-Textur fehlgeschlagen");
        return false;
    }

    m_context->CopyResource(staging, back);
    back->Release();

    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (FAILED(m_context->Map(staging, 0, D3D11_MAP_READ, 0, &mapped))) {
        staging->Release();
        log_error("Screenshot: Map fehlgeschlagen");
        return false;
    }

    const int w = static_cast<int>(desc.Width);
    const int h = static_cast<int>(desc.Height);
    const bool swizzle = (desc.Format == DXGI_FORMAT_R8G8B8A8_UNORM);

    BITMAPFILEHEADER fh{};
    BITMAPINFOHEADER ih{};
    const uint32_t row_bytes = static_cast<uint32_t>(w) * 4;
    fh.bfType = 0x4D42; // "BM"
    fh.bfOffBits = sizeof(fh) + sizeof(ih);
    fh.bfSize = fh.bfOffBits + row_bytes * static_cast<uint32_t>(h);
    ih.biSize = sizeof(ih);
    ih.biWidth = w;
    ih.biHeight = -h; // top-down
    ih.biPlanes = 1;
    ih.biBitCount = 32;
    ih.biCompression = BI_RGB;
    ih.biSizeImage = row_bytes * static_cast<uint32_t>(h);

    bool ok = false;
    std::wstring wide_path;
    FILE* f = nullptr;
    if (core::win_path::to_wide(path, wide_path) &&
        _wfopen_s(&f, wide_path.c_str(), L"wb") == 0 && f) {
        std::fwrite(&fh, sizeof(fh), 1, f);
        std::fwrite(&ih, sizeof(ih), 1, f);

        std::vector<uint8_t> row(row_bytes);
        for (int y = 0; y < h; ++y) {
            const uint8_t* src = static_cast<const uint8_t*>(mapped.pData) +
                                 static_cast<size_t>(y) * mapped.RowPitch;
            if (swizzle) {
                for (int x = 0; x < w; ++x) {
                    row[x * 4 + 0] = src[x * 4 + 2];
                    row[x * 4 + 1] = src[x * 4 + 1];
                    row[x * 4 + 2] = src[x * 4 + 0];
                    row[x * 4 + 3] = 255;
                }
                std::fwrite(row.data(), 1, row_bytes, f);
            } else {
                std::fwrite(src, 1, row_bytes, f);
            }
        }
        std::fclose(f);
        ok = true;
    }

    m_context->Unmap(staging, 0);
    staging->Release();

    if (ok) log_info("Screenshot gespeichert: " + path);
    else log_error("Screenshot: Datei konnte nicht geschrieben werden");
    return ok;
}

void Renderer::push_box(const Vec3& pos, const Vec3& size, const Vec3& rot, uint32_t rgb,
                        int tex, float tile) {
    DrawCmd cmd{};
    cmd.pos = pos;
    cmd.size = size;
    cmd.rot = rot;
    cmd.color = Vec4{((rgb >> 16) & 0xFF) / 255.0f,
                     ((rgb >> 8) & 0xFF) / 255.0f,
                     (rgb & 0xFF) / 255.0f,
                     1.0f};
    cmd.tex = tex;
    cmd.tile = tile;
    m_cmds.push_back(cmd);
}

// C6 planar: FrameCB mit neuer View-Projection/Kamera hochladen (für den
// Spiegel-Pass), alle übrigen Felder aus der CPU-Kopie. clip = Unterwasser-Clip.
void Renderer::upload_frame_cb(const Mat4& vp, const Vec3& cam, bool clip, float clip_h) {
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (FAILED(m_context->Map(m_frame_cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) return;
    FrameCB cb;
    std::memcpy(&cb, m_frame_data, sizeof(cb));
    std::memcpy(cb.view_proj, vp.m, sizeof(cb.view_proj));
    cb.cam_pos[0] = cam.x; cb.cam_pos[1] = cam.y; cb.cam_pos[2] = cam.z;
    cb.clip_plane[0] = clip ? 1.0f : 0.0f; cb.clip_plane[1] = clip_h;
    cb.clip_plane[2] = cb.clip_plane[3] = 0.0f;
    std::memcpy(mapped.pData, &cb, sizeof(cb));
    m_context->Unmap(m_frame_cb, 0);
}

// Himmel zeichnen mit gegebener View-Projection/Kamera (Haupt- oder Spiegel-Pass).
void Renderer::draw_sky(const Mat4& vp, const Vec3& eye) {
    if (!m_sky_on || !m_sky_vs || !m_sky_ps) return;
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(m_context->Map(m_sky_cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        SkyCB cb;
        cb.top[0] = ((m_sky_top >> 16) & 0xFF) / 255.0f;
        cb.top[1] = ((m_sky_top >> 8) & 0xFF) / 255.0f;
        cb.top[2] = (m_sky_top & 0xFF) / 255.0f;
        cb.top[3] = 1.0f;
        cb.bottom[0] = ((m_sky_bottom >> 16) & 0xFF) / 255.0f;
        cb.bottom[1] = ((m_sky_bottom >> 8) & 0xFF) / 255.0f;
        cb.bottom[2] = (m_sky_bottom & 0xFF) / 255.0f;
        cb.bottom[3] = 1.0f;
        const Mat4 inv = inverse(vp);
        std::memcpy(cb.inv_view_proj, inv.m, sizeof(cb.inv_view_proj));
        cb.cam[0] = eye.x; cb.cam[1] = eye.y; cb.cam[2] = eye.z; cb.cam[3] = 0.0f;
        const Vec3 sun = normalize(m_sun);
        cb.sun[0] = sun.x; cb.sun[1] = sun.y; cb.sun[2] = sun.z; cb.sun[3] = m_look.night;
        for (int k = 0; k < 3; ++k) {
            cb.sun_rgb[k] = m_look.sun_rgb[k];
            cb.cloud_rgb[k] = m_look.cloud_rgb[k];
            cb.tone[k] = m_look.tone[k];
        }
        cb.sun_rgb[3] = cb.cloud_rgb[3] = 1.0f;
        cb.cloud[0] = m_look.clouds;
        cb.cloud[1] = m_look.cloud_speed[0];
        cb.cloud[2] = m_look.cloud_speed[1];
        cb.cloud[3] = sky_time_seconds();
        cb.tone[3] = m_look.tone[3];
        cb.fog[0] = ((m_fog_rgb >> 16) & 0xFF) / 255.0f;
        cb.fog[1] = ((m_fog_rgb >> 8) & 0xFF) / 255.0f;
        cb.fog[2] = (m_fog_rgb & 0xFF) / 255.0f;
        cb.fog[3] = m_fog_on ? 1.0f : 0.0f;
        cb.rot[0] = m_sky_rot[0]; cb.rot[1] = m_sky_rot[1]; cb.rot[2] = m_sky_rot[2];
        cb.rot[3] = (m_sky_rot[0] != 0.0f || m_sky_rot[1] != 0.0f || m_sky_rot[2] != 0.0f) ? 1.0f : 0.0f;
        std::memcpy(mapped.pData, &cb, sizeof(cb));
        m_context->Unmap(m_sky_cb, 0);
    }
    m_context->OMSetDepthStencilState(m_sky_dss, 0);
    m_context->VSSetShader(m_sky_vs, nullptr, 0);
    m_context->PSSetShader(m_sky_ps, nullptr, 0);
    m_context->VSSetConstantBuffers(0, 1, &m_sky_cb);
    m_context->PSSetConstantBuffers(0, 1, &m_sky_cb);
    m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    m_context->Draw(3, 0);
    apply_pipeline();
}

// Gelände + Modell-Instanzen + Boxen zeichnen (aktuelle FrameCB/ObjectCB).
void Renderer::draw_scene_objects() {
    if (m_terrain_vb && m_terrain_ib && m_terrain_index_count > 0) {
        const UINT stride = sizeof(MeshVertex);
        const UINT offset = 0;
        m_context->IASetVertexBuffers(0, 1, &m_terrain_vb, &stride, &offset);
        m_context->IASetIndexBuffer(m_terrain_ib, DXGI_FORMAT_R32_UINT, 0);
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (SUCCEEDED(m_context->Map(m_object_cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
            ObjectCB cb;
            const Mat4 ident = identity();
            std::memcpy(cb.world, ident.m, sizeof(cb.world));
            cb.color[0] = cb.color[1] = cb.color[2] = cb.color[3] = 1.0f;
            cb.size[0] = cb.size[1] = cb.size[2] = cb.size[3] = 0.0f;
            cb.params[0] = static_cast<float>(m_terrain_tex);
            cb.params[1] = 0.0f;
            cb.params[2] = world::terrain_uv_scale(m_terrain_tile);
            cb.params[3] = 0.0f;
            std::memcpy(mapped.pData, &cb, sizeof(cb));
            m_context->Unmap(m_object_cb, 0);
        }
        if (m_terrain_tex >= 0 && m_terrain_tex < static_cast<int>(m_tex_srvs.size())) {
            ID3D11ShaderResourceView* srv = m_tex_srvs[m_terrain_tex];
            m_context->PSSetShaderResources(0, 1, &srv);
        }
        m_context->DrawIndexed(static_cast<UINT>(m_terrain_index_count), 0, 0);
        m_context->IASetVertexBuffers(0, 1, &m_vb, &stride, &offset);
        m_context->IASetIndexBuffer(m_ib, DXGI_FORMAT_R16_UINT, 0);
    }

    if (!m_mesh_cmds.empty()) {
        // 3D-Optimierung: LOD waehlen, Sichtbarkeit pruefen, gleiche Meshes
        // und Texturen sammeln und als DrawIndexedInstanced zeichnen (der
        // Einzelpfad bleibt als Rueckfall, z. B. wenn der Instanz-Shader auf
        // der Ziel-GPU/WARP nicht angelegt werden konnte).
        const Vec3 eye = m_eye;
        const ViewFrustum frustum = view_frustum_from_vp(m_view_proj);
        std::vector<MeshCmd> visible;
        visible.reserve(m_mesh_cmds.size());
        int culled = 0;
        int lod = 0;
        for (MeshCmd cmd : m_mesh_cmds) {
            if (cmd.mesh < 0 || cmd.mesh >= static_cast<int>(m_meshes.size())) continue;
            if (m_cull_on) {
                const ViewFrustum* f = &frustum;
                if (!model_sphere_in_view(*f, cmd.pos, model_cmd_radius(cmd.size))) {
                    ++culled;
                    continue;
                }
            }
            const GpuMesh& gm = m_meshes[static_cast<std::size_t>(cmd.mesh)];
            if (gm.lod_mesh >= 0 && gm.lod_distance > 0.0f) {
                const float dx = cmd.pos.x - eye.x, dy = cmd.pos.y - eye.y, dz = cmd.pos.z - eye.z;
                if (std::sqrt(dx * dx + dy * dy + dz * dz) >= gm.lod_distance) {
                    cmd.mesh = gm.lod_mesh;
                    ++lod;
                }
            }
            if (cmd.mesh < 0 || cmd.mesh >= static_cast<int>(m_meshes.size())) continue;
            if (m_meshes[static_cast<std::size_t>(cmd.mesh)].count <= 0) continue;
            visible.push_back(cmd);
        }
        m_last_culled = culled;
        m_last_lod_draws = lod;

        const UINT mstride = sizeof(MeshVertex);
        const UINT moffset = 0;
        const bool inst = instancing_ready();
        int instanced = 0;
        // Slot 2/3 auf den Instanzpuffer halten - schon jetzt, damit der
        // instanzierte Vertexpfad durchgehend (auch fuer VS-Reflexionen)
        // dieselbe Bindung sieht. Ohne Instanzpfad bleiben sie leer.
        if (inst) {
            m_context->VSSetConstantBuffers(2, 1, &m_inst_world_cb);
            m_context->VSSetConstantBuffers(3, 1, &m_inst_params_cb);
            m_context->PSSetConstantBuffers(3, 1, &m_inst_params_cb);
        }

        if (inst) {
            model_mesh_instance_batches(visible, eye);
            // Nach dem Sortieren sind gleiche Mesh+Textur benachbart.
            std::size_t i = 0;
            while (i < visible.size()) {
                const int mesh = visible[i].mesh;
                const int tex = visible[i].tex;
                std::size_t end = i + 1;
                while (end < visible.size() && visible[end].mesh == mesh && visible[end].tex == tex) ++end;
                const GpuMesh& gm = m_meshes[static_cast<std::size_t>(mesh)];
                if (gm.count > 0) {
                    m_context->IASetVertexBuffers(0, 1, &gm.vb, &mstride, &moffset);
                    m_context->IASetIndexBuffer(gm.ib, DXGI_FORMAT_R32_UINT, 0);
                    ID3D11ShaderResourceView* srv = nullptr;
                    if (tex >= 0 && tex < static_cast<int>(m_tex_srvs.size())) srv = m_tex_srvs[tex];
                    m_context->PSSetShaderResources(0, 1, &srv);
                    m_context->VSSetShader(m_inst_vs, nullptr, 0);
                    m_context->PSSetShader(m_inst_ps, nullptr, 0);

                    while (i < end) {
                        const std::size_t n = std::min<std::size_t>(kMaxInstances, end - i);
                        // Weltmatrizen und Parameter fuer diese Instanzgruppe.
                        // Die Puffer bleiben gebunden und werden nur neu
                        // beschrieben - kein Rebind, kein Umweg ueber den
                        // Objekt-Konstantpuffer je Modell.
                        D3D11_MAPPED_SUBRESOURCE wm{}, pm{};
                        if (SUCCEEDED(m_context->Map(m_inst_world_cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &wm))) {
                            InstanceCB* out = static_cast<InstanceCB*>(wm.pData);
                            for (std::size_t k = 0; k < n; ++k) {
                                const MeshCmd& c = visible[i + k];
                                const Mat4 world = mul(mul(scaling(c.size.x, c.size.y, c.size.z),
                                                           rotation_roll_pitch_yaw(c.rot.x, c.rot.y, c.rot.z)),
                                                       translation(c.pos.x, c.pos.y, c.pos.z));
                                std::memcpy(out[k].world, world.m, sizeof(out[k].world));
                            }
                            m_context->Unmap(m_inst_world_cb, 0);
                        } else {
                            break;
                        }
                        if (SUCCEEDED(m_context->Map(m_inst_params_cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &pm))) {
                            float* base3 = static_cast<float*>(pm.pData);
                            float* col = base3;                  // gInstColor[64]
                            float* siz = base3 + 64 * 4;         // gInstSize[64]
                            float* par = base3 + 128 * 4;        // gInstParams[64]
                            for (std::size_t k = 0; k < kMaxInstances; ++k) {
                                const bool used = k < n;
                                const MeshCmd c = used ? visible[i + k] : MeshCmd{};
                                col[k * 4 + 0] = c.color.x;
                                col[k * 4 + 1] = c.color.y;
                                col[k * 4 + 2] = c.color.z;
                                col[k * 4 + 3] = c.color.w;
                                siz[k * 4 + 0] = c.size.x;
                                siz[k * 4 + 1] = c.size.y;
                                siz[k * 4 + 2] = c.size.z;
                                siz[k * 4 + 3] = 0.0f;
                                par[k * 4 + 0] = static_cast<float>(c.tex);
                                par[k * 4 + 1] = c.tile;
                                par[k * 4 + 2] = 0.0f;
                                par[k * 4 + 3] = 0.0f;
                            }
                            m_context->Unmap(m_inst_params_cb, 0);
                        } else {
                            break;
                        }
                        m_context->DrawIndexedInstanced(static_cast<UINT>(gm.count),
                                                        static_cast<UINT>(n), 0, 0, 0);
                        ++instanced;
                        i += n;
                    }
                }
                if (i < end) i = end;   // Rest ohne Instanz (Puffer-Map fehlgeschlagen)
            }
            // Zurueck auf den Einzelpfad fuer den naechsten Frame/Pass.
            m_context->VSSetShader(m_vs, nullptr, 0);
            m_context->PSSetShader(m_ps, nullptr, 0);
            m_context->VSSetConstantBuffers(1, 1, &m_object_cb);
        } else {
            int mesh_bound_tex = -2;
            for (const MeshCmd& cmd : visible) {
                const GpuMesh& gm = m_meshes[static_cast<std::size_t>(cmd.mesh)];
                if (!gm.vb || !gm.ib || gm.count <= 0) continue;
                m_context->IASetVertexBuffers(0, 1, &gm.vb, &mstride, &moffset);
                m_context->IASetIndexBuffer(gm.ib, DXGI_FORMAT_R32_UINT, 0);
                const Mat4 world = mul(mul(scaling(cmd.size.x, cmd.size.y, cmd.size.z),
                                           rotation_roll_pitch_yaw(cmd.rot.x, cmd.rot.y, cmd.rot.z)),
                                       translation(cmd.pos.x, cmd.pos.y, cmd.pos.z));
                D3D11_MAPPED_SUBRESOURCE mapped{};
                if (FAILED(m_context->Map(m_object_cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) continue;
                ObjectCB cb;
                std::memcpy(cb.world, world.m, sizeof(cb.world));
                cb.color[0] = cmd.color.x; cb.color[1] = cmd.color.y;
                cb.color[2] = cmd.color.z; cb.color[3] = cmd.color.w;
                cb.size[0] = cmd.size.x; cb.size[1] = cmd.size.y; cb.size[2] = cmd.size.z; cb.size[3] = 0.0f;
                cb.params[0] = static_cast<float>(cmd.tex); cb.params[1] = cmd.tile;
                cb.params[2] = cb.params[3] = 0.0f;
                std::memcpy(mapped.pData, &cb, sizeof(cb));
                m_context->Unmap(m_object_cb, 0);
                if (cmd.tex >= 0 && cmd.tex < static_cast<int>(m_tex_srvs.size()) && cmd.tex != mesh_bound_tex) {
                    ID3D11ShaderResourceView* srv = m_tex_srvs[cmd.tex];
                    m_context->PSSetShaderResources(0, 1, &srv);
                    mesh_bound_tex = cmd.tex;
                }
                m_context->DrawIndexed(static_cast<UINT>(gm.count), 0, 0);
            }
            m_context->IASetVertexBuffers(0, 1, &m_vb, &mstride, &moffset);
            m_context->IASetIndexBuffer(m_ib, DXGI_FORMAT_R16_UINT, 0);
        }
        m_last_instanced_draws = instanced;
    }

    // 3D-Optimierung: Boxen nach Textur/Deckkraft/Tiefe sortieren - ein
    // Texturbinden statt hin und her. Sichtbarkeit ist billig (Kugel), die
    // Reihung innerhalb einer Textur stabil.
    model_draw_command_batches(m_cmds, m_eye);
    int bound_tex = -2;
    for (const DrawCmd& cmd : m_cmds) {
        const Mat4 world = mul(mul(scaling(cmd.size.x, cmd.size.y, cmd.size.z),
                                   rotation_roll_pitch_yaw(cmd.rot.x, cmd.rot.y, cmd.rot.z)),
                               translation(cmd.pos.x, cmd.pos.y, cmd.pos.z));
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (FAILED(m_context->Map(m_object_cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) continue;
        ObjectCB cb;
        std::memcpy(cb.world, world.m, sizeof(cb.world));
        cb.color[0] = cmd.color.x; cb.color[1] = cmd.color.y;
        cb.color[2] = cmd.color.z; cb.color[3] = cmd.color.w;
        cb.size[0] = cmd.size.x; cb.size[1] = cmd.size.y; cb.size[2] = cmd.size.z; cb.size[3] = 0.0f;
        cb.params[0] = static_cast<float>(cmd.tex);
        cb.params[1] = cmd.tile;
        cb.params[2] = cb.params[3] = 0.0f;
        std::memcpy(mapped.pData, &cb, sizeof(cb));
        m_context->Unmap(m_object_cb, 0);
        if (cmd.tex >= 0 && cmd.tex < static_cast<int>(m_tex_srvs.size()) && cmd.tex != bound_tex) {
            ID3D11ShaderResourceView* srv = m_tex_srvs[cmd.tex];
            m_context->PSSetShaderResources(0, 1, &srv);
            bound_tex = cmd.tex;
        }
        m_context->DrawIndexed(static_cast<UINT>(m_index_count), 0, 0);
    }
}

void Renderer::end_frame() {
    if (!m_context) return;

    // --- Schatten-Pass: Szene aus Sicht der Sonne in die Tiefenkarte ---
    if (m_shadows_on && m_shadow_dsv && m_shadow_vs &&
        (m_terrain_index_count > 0 || !m_cmds.empty())) {
        D3D11_VIEWPORT svp{0.0f, 0.0f, static_cast<float>(kShadowSize), static_cast<float>(kShadowSize), 0.0f, 1.0f};
        m_context->RSSetViewports(1, &svp);
        m_context->OMSetRenderTargets(0, nullptr, m_shadow_dsv);
        m_context->ClearDepthStencilView(m_shadow_dsv, D3D11_CLEAR_DEPTH, 1.0f, 0);
        m_context->VSSetShader(m_shadow_vs, nullptr, 0);
        m_context->PSSetShader(nullptr, nullptr, 0);
        m_context->VSSetConstantBuffers(0, 1, &m_frame_cb);
        m_context->VSSetConstantBuffers(1, 1, &m_object_cb);
        m_context->IASetInputLayout(m_layout);
        m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

        const UINT stride = sizeof(MeshVertex);
        const UINT offset = 0;

        auto draw_object = [&](const Mat4& world) {
            D3D11_MAPPED_SUBRESOURCE m2{};
            if (FAILED(m_context->Map(m_object_cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &m2))) return;
            ObjectCB cb;
            std::memcpy(cb.world, world.m, sizeof(cb.world));
            cb.color[0] = cb.color[1] = cb.color[2] = cb.color[3] = 1.0f;
            cb.size[0] = cb.size[1] = cb.size[2] = cb.size[3] = 0.0f;
            cb.params[0] = cb.params[1] = cb.params[2] = cb.params[3] = 0.0f;
            std::memcpy(m2.pData, &cb, sizeof(cb));
            m_context->Unmap(m_object_cb, 0);
        };

        if (m_terrain_vb && m_terrain_ib && m_terrain_index_count > 0) {
            m_context->IASetVertexBuffers(0, 1, &m_terrain_vb, &stride, &offset);
            m_context->IASetIndexBuffer(m_terrain_ib, DXGI_FORMAT_R32_UINT, 0);
            draw_object(identity());
            m_context->DrawIndexed(static_cast<UINT>(m_terrain_index_count), 0, 0);
        }
        m_context->IASetVertexBuffers(0, 1, &m_vb, &stride, &offset);
        m_context->IASetIndexBuffer(m_ib, DXGI_FORMAT_R16_UINT, 0);
        for (const DrawCmd& cmd : m_cmds) {
            const Mat4 world = mul(mul(scaling(cmd.size.x, cmd.size.y, cmd.size.z),
                                       rotation_roll_pitch_yaw(cmd.rot.x, cmd.rot.y, cmd.rot.z)),
                                   translation(cmd.pos.x, cmd.pos.y, cmd.pos.z));
            draw_object(world);
            m_context->DrawIndexed(static_cast<UINT>(m_index_count), 0, 0);
        }

        // Haupt-Renderziel + Pipeline zurück (Teil C: Szenenziel bei Post).
        if (post_active()) m_context->OMSetRenderTargets(1, &m_scene_rtv, m_dsv);
        else m_context->OMSetRenderTargets(1, &m_rtv, m_dsv);
        D3D11_VIEWPORT vp{0.0f, 0.0f, static_cast<float>(m_width),
                          static_cast<float>(m_height), 0.0f, 1.0f};
        m_context->RSSetViewports(1, &vp);
        apply_pipeline();
    }

    // C6 planar: Spiegel-Pass — die gespiegelte Szene in ein eigenes Target
    // rendern, bevor die Hauptszene kommt. Nur bei aktivem Wasser.
    const WaterSettings ws = water_sanitized(m_water);
    const bool do_reflection = ws.on && m_refl_rtv && m_refl_dsv && m_refl_srv && m_refl_rs;
    if (do_reflection) {
        const Mat4 refl_vp = water_reflect_view_proj(m_view_proj, ws.height);
        const Vec3 refl_eye{m_eye.x, 2.0f * ws.height - m_eye.y, m_eye.z};
        m_context->OMSetRenderTargets(1, &m_refl_rtv, m_refl_dsv);
        D3D11_VIEWPORT rvp{0.0f, 0.0f, static_cast<float>(m_refl_w), static_cast<float>(m_refl_h), 0.0f, 1.0f};
        m_context->RSSetViewports(1, &rvp);
        const float rc[4] = {((m_clear_rgb >> 16) & 0xFF) / 255.0f, ((m_clear_rgb >> 8) & 0xFF) / 255.0f,
                             (m_clear_rgb & 0xFF) / 255.0f, 1.0f};
        m_context->ClearRenderTargetView(m_refl_rtv, rc);
        m_context->ClearDepthStencilView(m_refl_dsv, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
        upload_frame_cb(refl_vp, refl_eye, true, ws.height);
        apply_pipeline();
        m_context->RSSetState(m_refl_rs);          // Spiegelung dreht die Windung
        draw_sky(refl_vp, refl_eye);               // endet mit apply_pipeline
        m_context->RSSetState(m_refl_rs);
        draw_scene_objects();
        // Hauptszene vorbereiten (Ziel wurde in begin_frame geleert).
        if (post_active()) m_context->OMSetRenderTargets(1, &m_scene_rtv, m_dsv);
        else m_context->OMSetRenderTargets(1, &m_rtv, m_dsv);
        D3D11_VIEWPORT vp{0.0f, 0.0f, static_cast<float>(m_width), static_cast<float>(m_height), 0.0f, 1.0f};
        m_context->RSSetViewports(1, &vp);
        upload_frame_cb(m_view_proj, m_eye, false, 0.0f);
        apply_pipeline();
    }

    // Himmel + Szene (Haupt-Pass).
    draw_sky(m_view_proj, m_eye);
    draw_scene_objects();

    // C6: Wasserfläche über die opaque Szene blenden (vor Post).
    render_water();

    // Teil C: Post-Kette auf den Backbuffer, bevor das 2D-Overlay kommt.
    if (post_active()) {
        render_post();
        m_context->OMSetRenderTargets(1, &m_rtv, nullptr);
    }

    // 2D-Overlay (Rechtecke + Text) ganz zum Schluss
    m_ui.render();

    // A8/S5: Eingefrorenes Bild über alles legen (Graphics.transition), dann
    // das tatsächlich gezeigte Bild als Snapshot für das nächste freeze sichern.
    // Ruby läuft zwischen begin_frame und end_frame — freeze() in Frame N sieht
    // so exakt das zuletzt präsentierte Bild (Frame N-1), wie RGSS es verlangt.
    render_freeze_blend();
    capture_last_frame();

    if (!m_shot_path.empty()) {
        const std::string path = m_shot_path;
        m_shot_path.clear();
        save_screenshot(path);
    }

    if (m_swap) m_swap->Present(1, 0);
}

void Renderer::shutdown() {
    release_targets();
    release_post();
    release_freeze_targets();
    release_water();
    m_ui.shutdown();
    clear_terrain();
    clear_meshes();
    if (m_shadow_srv) { m_shadow_srv->Release(); m_shadow_srv = nullptr; }
    if (m_shadow_dsv) { m_shadow_dsv->Release(); m_shadow_dsv = nullptr; }
    if (m_shadow_tex) { m_shadow_tex->Release(); m_shadow_tex = nullptr; }
    if (m_shadow_samp) { m_shadow_samp->Release(); m_shadow_samp = nullptr; }
    if (m_shadow_vs) { m_shadow_vs->Release(); m_shadow_vs = nullptr; }
    for (ID3D11ShaderResourceView* srv : m_tex_srvs) if (srv) srv->Release();
    m_tex_srvs.clear();
    m_base_tex_ids.clear();
    m_project_tex_ids.clear();
    m_tex_free.clear();
    m_tex_resident_bytes = 0;
    m_project_textures = false;
    m_tex_pixels.clear();
    m_tex_sizes.clear();
    m_atlas_cache = {};
    m_atlas_slot = -1;
    m_atlas_dirty = true;
    if (m_sky_dss) { m_sky_dss->Release(); m_sky_dss = nullptr; }
    if (m_sky_cb) { m_sky_cb->Release(); m_sky_cb = nullptr; }
    if (m_sky_ps) { m_sky_ps->Release(); m_sky_ps = nullptr; }
    if (m_sky_vs) { m_sky_vs->Release(); m_sky_vs = nullptr; }
    if (m_inst_params_cb) { m_inst_params_cb->Release(); m_inst_params_cb = nullptr; }
    if (m_inst_world_cb) { m_inst_world_cb->Release(); m_inst_world_cb = nullptr; }
    if (m_inst_ps) { m_inst_ps->Release(); m_inst_ps = nullptr; }
    if (m_inst_vs) { m_inst_vs->Release(); m_inst_vs = nullptr; }
    if (m_samp) { m_samp->Release(); m_samp = nullptr; }
    if (m_ib) { m_ib->Release(); m_ib = nullptr; }
    if (m_vb) { m_vb->Release(); m_vb = nullptr; }
    if (m_object_cb) { m_object_cb->Release(); m_object_cb = nullptr; }
    if (m_frame_cb) { m_frame_cb->Release(); m_frame_cb = nullptr; }
    if (m_layout) { m_layout->Release(); m_layout = nullptr; }
    if (m_ps) { m_ps->Release(); m_ps = nullptr; }
    if (m_vs) { m_vs->Release(); m_vs = nullptr; }
    if (m_swap) { m_swap->Release(); m_swap = nullptr; }
    if (m_context) { m_context->Release(); m_context = nullptr; }
    if (m_device) { m_device->Release(); m_device = nullptr; }
}

} // namespace rune::gfx
