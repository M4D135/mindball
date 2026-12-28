// Un seul programme pour les maillages Ferro, Metal et Direct3D 11.
// Le convertisseur sélectionne l'étage HLSL par PLATEAU_SOMMET : les
// registres t0, t2 et t3 ont chacun deux usages, selon l'étage.
#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define PL_MIX(a, b, t) mix(a, b, t)
#define PL_FRACT(x) fract(x)
#define PL_POW(a, b) pow(a, b)
#define PL_DFDX(x) dfdx(x)
#define PL_DFDY(x) dfdy(x)
#define PL_DISCARD discard_fragment()
#define PL_DETAIL_TEX texture2d<float>
#define PL_DIST_TEX texture2d<uint>
#define PL_DETAIL_RGB(tex, xy) ((tex).read(xy).rgb)
#define PL_DIST_RAW(tex, xy) ((tex).read(xy).x)
#define PL_SOMMET(id) s[id]
#define PL_CLASSE(id) classes[id / 3u]
#define PL_MORPH(id) morphs[id]
#else
#define PL_MIX(a, b, t) lerp(a, b, t)
#define PL_FRACT(x) frac(x)
#define PL_POW(a, b) pow(a, b)
#define PL_DFDX(x) ddx(x)
#define PL_DFDY(x) ddy(x)
#define PL_DISCARD discard
#define PL_DETAIL_TEX Texture2D<float4>
#define PL_DIST_TEX Texture2D<uint>
#define PL_DETAIL_RGB(tex, xy) ((tex).Load(int3(int(xy.x), int(xy.y), 0))).rgb
#define PL_DIST_RAW(tex, xy) ((tex).Load(int3(int(xy.x), int(xy.y), 0)))
#define PL_SOMMET(id) sommets[id]
#define PL_CLASSE(id) classes[id / 3u]
#define PL_MORPH(id) morphs[id]
#endif

#include "Ambiance.metal"

struct Sommet {
    float4 positionU;
    float4 normale;
};

#ifdef __METAL_VERSION__
struct Cadre {
    float4x4 projection;
    float4 oeil;
};
#else
struct Cadre {
    column_major float4x4 projection;
    float4 oeil;
};
#endif

struct Film {
    Cadre camera;
    Cadre poses[2];
    float4 jeu;
    float4 mouvement;
    float4 expression;
};

struct Morph {
    uint4 code;
};

#ifndef __METAL_VERSION__
cbuffer FilmBuffer : register(b1) {
    Film film;
};
#if PLATEAU_SOMMET
StructuredBuffer<Sommet> sommets : register(t0);
Buffer<uint> classes : register(t2);
StructuredBuffer<Morph> morphs : register(t3);
#else
Texture2D<float4> eclaire : register(t0);
Texture2D<float4> relief : register(t1);
Texture2D<float4> sourcils : register(t2);
Texture2D<float4> details : register(t3);
Texture2D<uint> distanceMM : register(t4);
SamplerState filtre : register(s0);
#endif
#endif

static float4 pl_matVec(float4x4 m, float4 v) {
#ifdef __METAL_VERSION__
    return m * v;
#else
    return mul(m, v);
#endif
}

static float pl_int8(uint u) {
    return float(int((u & 255u) ^ 128u) - 128);
}

static float3 pl_decaler(uint u) {
    return float3(pl_int8(u), pl_int8(u >> 8), pl_int8(u >> 16));
}

static float pl_int16(uint u) {
    return float(int((u & 65535u) ^ 32768u) - 32768);
}

// 16 octets par sommet, produits par plateau/acteur.py. Les clés sont des
// déplacements XYZ en mètres dans les axes de la scène, pas dans la normale.
static float3 pl_geste(uint4 u, float3 poids, float yeux) {
    float3 repos = float3(pl_int16(u.z), pl_int16(u.z >> 16), pl_int16(u.w));
    float3 paupiere = float3(pl_int8(u.x >> 24), pl_int8(u.y >> 24), pl_int8(u.w >> 16));
    return 0.0002f * (pl_decaler(u.x) * poids.x + paupiere * yeux)
         + 0.0005f * pl_decaler(u.y) * poids.y + 0.000025f * repos * poids.z;
}

#if defined(__METAL_VERSION__) || !PLATEAU_SOMMET
static float4 pl_retour(float3 rgb, bool acteur) {
    return float4(rgb, acteur ? 1.0f : 0.0f);
}

static float3 pl_affiche(float2 p) {
    float2 u = (p - float2(0.706f, 1.252f)) / float2(0.508f, 0.534f);
    float2 dx = PL_DFDX(u);
    float2 dy = PL_DFDY(u);
    float part = 0.0f;
    for (int k = 0; k < 4; k++) {
        for (int l = 0; l < 4; l++) {
            float2 v = u + ((float(k) - 1.5f) * dx + (float(l) - 1.5f) * dy) * 0.25f;
            float2 t = 12.0f * v / (length(v) + 0.32f);
            t.x += 1.4f * sin(v.y * 12.0f);
            part += float((int(floor(t.x)) + int(floor(t.y))) & 1) / 16.0f;
        }
    }
    float3 encre = PL_MIX(float3(0.024f, 0.009f, 0.023f), float3(0.814f, 0.505f, 0.279f), part);
    if (abs(u.x) > 0.473f || abs(u.y) > 0.475f) encre = float3(0.631f, 0.386f, 0.26f);
    return encre * (0.92f - 0.18f * u.x - 0.10f * u.y);
}

static float3 pl_afficheSoleil(float2 p) {
    float2 u = (p - float2(1.358f, 1.287f)) / float2(0.508f, 0.534f);
    float2 dx = PL_DFDX(u);
    float2 dy = PL_DFDY(u);
    float3 palette[8];
    palette[0] = float3(0.76f, 0.25f, 0.032f);
    palette[1] = float3(0.87f, 0.64f, 0.405f);
    palette[2] = float3(0.5f, 0.038f, 0.019f);
    palette[3] = float3(0.21f, 0.016f, 0.045f);
    palette[4] = float3(0.043f, 0.013f, 0.047f);
    palette[5] = float3(0.86f, 0.151f, 0.032f);
    palette[6] = float3(0.86f, 0.46f, 0.082f);
    palette[7] = float3(0.023f, 0.096f, 0.097f);
    float3 c = float3(0.0f, 0.0f, 0.0f);
    for (int k = 0; k < 4; k++) {
        for (int l = 0; l < 4; l++) {
            float2 v = u + ((float(k) - 1.5f) * dx + (float(l) - 1.5f) * dy) * 0.25f;
            float r = length(v);
            float a = atan2(v.y, v.x);
            int i = int(floor(20.0f * r * (1.0f + 0.139f * sin(10.0f * a + 9.0f * r))));
            c += (r < 0.047f ? float3(0.35f, 0.008f, 0.01f) : palette[i & 7]) * 0.0625f;
        }
    }
    if (abs(u.x) > 0.473f || abs(u.y) > 0.475f) c = float3(0.631f, 0.386f, 0.26f);
    return c * (0.80f - 0.29f * u.x + 0.28f * u.y);
}

static float3 pl_teinteActeur(int scene, float matinFlag) {
    float3 tint = float3(1.0f, 1.0f, 1.0f);
    if (scene == 1) tint = float3(0.93f, 1.02f, 0.95f);
    else if (scene == 2) tint = float3(1.05f, 1.02f, 0.95f);
    else if (scene == 3) tint = float3(1.09f, 0.92f, 0.78f);
    else if (scene == 4) tint = float3(0.94f, 1.03f, 1.07f);
    if (matinFlag > 0.5f) tint = PL_MIX(tint, float3(1.04f, 1.0f, 0.93f), 0.45f);
    return tint;
}

static float3 pl_matiere(float3 base, float3 q,
#ifdef __METAL_VERSION__
    constant Film &film,
#endif
    PL_DETAIL_TEX details, PL_DIST_TEX distanceMM, int j, float poids) {
    float4 p = pl_matVec(film.poses[j].projection, float4(q, 1.0f));
    if (p.w < 0.04f || poids < 0.001f) return base;
    float2 taille = j ? float2(1440.0f, 810.0f) : float2(1920.0f, 1080.0f);
    float2 uv = (0.5f + 0.5f * p.xy * float2(1.0f, -1.0f) / p.w) * taille;
    float bord = min(min(uv.x, uv.y), min(taille.x - uv.x, taille.y - uv.y));
    if (bord < 1.0f) return base;
    if (j) uv.y += 1100.0f;
    float3 somme = float3(0.0f, 0.0f, 0.0f);
    float alpha = 0.0f;
    float2 a = PL_FRACT(uv - 0.5f);
    uint2 o = uint2(uint(uv.x - 0.5f), uint(uv.y - 0.5f));
    for (uint i = 0u; i < 4u; i++) {
        uint2 ij = uint2(i & 1u, i >> 1u);
        uint2 xy = o + ij;
        float z = float(PL_DIST_RAW(distanceMM, xy)) * 0.001f;
        float2 part = PL_MIX(1.0f - a, a, float2(float(ij.x), float(ij.y)));
        float w = part.x * part.y * (1.0f - smoothstep(0.002f, 0.011f, abs(z - p.w)));
        somme += w * PL_DETAIL_RGB(details, xy);
        alpha += w;
    }
    return PL_MIX(base, somme / max(0.0001f, alpha), poids * smoothstep(0.0f, 0.45f, alpha) * smoothstep(1.0f, 9.0f, bord));
}
#endif

#ifdef __METAL_VERSION__
struct PlateauSurface {
    float4 clip [[position]];
    float3 monde [[centroid_perspective]];
    float3 repos [[centroid_perspective]];
    float3 normale;
    float2 uv [[centroid_perspective]];
    uint classe [[flat]];
};
#else
struct PlateauSurface {
    float4 clip : SV_POSITION;
    centroid float3 monde : TEXCOORD0;
    centroid float3 repos : TEXCOORD1;
    float3 normale : TEXCOORD2;
    centroid float2 uv : TEXCOORD3;
    nointerpolation uint classe : TEXCOORD4;
};
#endif

#if defined(__METAL_VERSION__) || PLATEAU_SOMMET
#ifdef __METAL_VERSION__
vertex PlateauSurface plateauSommet(uint id [[vertex_id]], const device Sommet *s [[buffer(0)]],
    constant Film &film [[buffer(1)]], const device uchar *classes [[buffer(2)]],
    const device Morph *morphs [[buffer(3)]]) {
#else
PlateauSurface plateauSommet(uint id : SV_VertexID) {
#endif
    Sommet v = PL_SOMMET(id);
    uint k = uint(PL_CLASSE(id));
    float t = film.jeu.z > .5f ? film.jeu.w * 14.f : film.camera.oeil.w;
    float confortFlag = film.mouvement.w > 0.5f ? 1.0f : 0.0f;
    float tAnim = confortFlag > 0.5f ? 0.0f : t;
    float3 qRest = v.positionU.xyz;
    float3 q = qRest;
    if (k >= 11u && k <= 16u) {
        q.y += 0.011f * sin(tAnim * 0.68544f) * ((k % 2u) != 0u ? 1.0f : -1.0f);
        q.x += 0.0018f * sin(tAnim * 1.35f) * cos(float(k) * 4.0f);
    }
    if (k == 18u || k == 19u) {
        float trajet = film.jeu.z > .5f ? film.jeu.w * 14.0f - 5.0f : tAnim;
        q.z += confortFlag > .5f ? 0.f : trajet * (k == 18u ? 0.12f : -0.12f);
    }
    int lot = int(film.jeu.x + 0.5f);
    if (lot == 2 && k >= 60u && k <= 70u && confortFlag < .5f)
        q = pl_animer(q, k, int(film.jeu.y + .5f), tAnim, film.jeu.z);
    if (lot == 0 && k != 0u) {
        uint4 code = PL_MORPH(id).code;
        q += pl_geste(code, film.mouvement.xyz, film.expression.x);
        // Le modèle assis enfonçait les talons de 14 mm sous le sol. Garder
        // les orteils en appui et amortir la correction jusqu'à la cheville.
        // Le bas du jean suit la peau. Les coordonnées des atlas restent fixes.
        float sol = film.jeu.y < .5f ? .0104f : 0.f;
        if ((k == 1u || k == 3u) && q.z < -.45f && q.y > -.15f) {
            float talon = q.x < 0.f ? .716f : .616f;
            float appui = .0144f * (1.f - smoothstep(.005f, .117f, -q.z - talon));
            float cheville = 1.f - smoothstep(.05f, .15f, -q.y);
            q.y = min(q.y - (sol + appui) * cheville, -sol - .0002f);
        } else if (k == 3u && q.z >= -.45f && q.y > -.05f) {
            // Le siège du jean était à 5,3 mm : à mi-hauteur du tapis.
            q.y -= (sol - .00505f) * (1.f - smoothstep(.012f, .05f, -q.y));
        }
        // Les deux atlas du jour sont observés sur le corps assis, mains
        // baissées. La respiration n'entraîne jamais les UV sur le bras voisin.
        if (film.jeu.z > .5f)
            qRest += pl_geste(code, float3(0.f, 0.f, 1.f), 0.f);
    }
    PlateauSurface resultat;
    resultat.clip = pl_matVec(film.camera.projection, float4(q, 1.0f));
    // Les accessoires et le tapis de Proche n'appartiennent qu'à la chambre.
    if (lot == 0 && k == 0u && film.jeu.y > 0.5f) resultat.clip = float4(2.f, 2.f, 2.f, 1.f);
    // Les atlas du matin ont été observés sans flammes ni lucioles.
    if (lot == 2 && film.jeu.z > .5f && (k == 61u || k == 63u))
        resultat.clip = float4(2.f, 2.f, 2.f, 1.f);
    resultat.monde = q;
    resultat.repos = qRest;
    resultat.normale = v.normale.xyz;
    resultat.uv = float2(v.positionU.w, v.normale.w);
    resultat.classe = k;
    return resultat;
}
#endif

#if defined(__METAL_VERSION__) || !PLATEAU_SOMMET
#ifdef __METAL_VERSION__
fragment float4 plateauPixel(PlateauSurface p [[stage_in]], constant Film &film [[buffer(1)]],
    texture2d<float> eclaire [[texture(0)]],
    texture2d<float> relief [[texture(1)]],
    texture2d<float> sourcils [[texture(2)]],
    texture2d<float> details [[texture(3)]],
    texture2d<uint> distanceMM [[texture(4)]]) {
#else
float4 plateauPixel(PlateauSurface p) : SV_Target {
#endif
    int lot = int(film.jeu.x + 0.5f);
    int scene = int(film.jeu.y + 0.5f);
    float matinFlag = film.jeu.z > 0.5f ? 1.0f : 0.0f;
    float progression = clamp(film.jeu.w, 0.0f, 1.0f);
    float t = matinFlag > .5f ? progression * 14.f : film.camera.oeil.w;
    float confortFlag = film.mouvement.w > 0.5f ? 1.0f : 0.0f;
    float tEff = confortFlag > 0.5f ? 0.0f : t;
    float calme = confortFlag > 0.5f ? 0.0f : (matinFlag > 0.5f ? 0.35f : 1.0f);
    float exposition = PL_MIX(0.94f, 1.0f, smoothstep(0.0f, PL_MIX(0.27f, 0.65f, matinFlag), progression));
#ifdef __METAL_VERSION__
    constexpr sampler filtre(coord::normalized, address::clamp_to_edge, filter::linear,
                             mip_filter::linear, max_anisotropy(4));
    float3 base = eclaire.sample(filtre, p.uv).xyz;
#else
    float3 base = eclaire.Sample(filtre, p.uv).xyz;
#endif
    float2 st = (p.uv * 2048.0f - float2(1603.0f, 5.0f)) / float2(440.0f, 120.0f);
    float2 alphaUV = PL_MIX(float2(0.0271f, 0.3176f), float2(0.9628f, 0.7597f), st);
#ifdef __METAL_VERSION__
    float masque = sourcils.sample(filtre, alphaUV).a;
    float3 b = 2.0f * relief.sample(filtre, p.uv).xyz - 1.0f;
#else
    float masque = sourcils.Sample(filtre, alphaUV).a;
    float3 b = 2.0f * relief.Sample(filtre, p.uv).xyz - 1.0f;
#endif
    float3 n0 = normalize(p.normale);
    float3 detail = float3(b.x, -b.z, b.y);
    float3 n = dot(detail, n0) > 0.35f ? normalize(detail) : n0;
    float3 q = p.monde;
    float3 qRepos = p.repos;
    float3 vue = normalize(film.camera.oeil.xyz - q);
    float facing = abs(dot(vue, n0));
    uint k = p.classe;
    bool acteur = lot == 0 && k > 0u;

    if (k == 71u) return pl_retour(pl_voute(-vue, scene, tEff, matinFlag) * exposition, false);
    if (k == 41u) return pl_retour(pl_afficheSoleil(float2(q.x, -q.y)) * exposition, false);
    if (k == 40u) return pl_retour(pl_affiche(float2(q.x, -q.y)) * exposition, false);
    if (k >= 30u && k <= 35u) {
        float3 couleurs[6];
        couleurs[0] = float3(1.0f, 0.51f, 0.19f);
        couleurs[1] = float3(1.0f, 0.85f, 0.58f);
        couleurs[2] = float3(0.22f, 0.47f, 0.95f);
        couleurs[3] = float3(0.92f, 0.20f, 0.14f);
        couleurs[4] = float3(0.048f, 0.12f, 0.28f);
        couleurs[5] = float3(0.032f, 0.039f, 0.096f);
        float id = floor(-q.y / 0.116f + 0.5f) + floor(q.x * 10.0f) * 17.0f + 2.76f * floor(q.z * 8.4f);
        float vie = 0.93f + 0.07f * sin(id + tEff * 1.6f);
        if (k > 32u) vie += 2.6f * smoothstep(0.97f, 1.0f, sin(id * 1.32f + tEff * 0.67f));
        vie = PL_MIX(vie, 1.0f, 1.0f - calme);
        float3 vitre = couleurs[int(k - 30u)] * vie;
        if (matinFlag > .5f) vitre = PL_MIX(vitre, float3(.26f,.36f,.49f), .83f + .1f * cos(id));
        return pl_retour(vitre * exposition, false);
    }
    if (k == 50u) {
        float h = clamp(-q.y, 0.0f, 1.6f);
        float voile = clamp((abs(q.x) - 4.0f) * 0.06f, 0.0f, 0.45f);
        float3 nuit = PL_MIX(float3(0.0014f, 0.0022f, 0.008f), float3(0.006f, 0.011f, 0.036f), voile + 0.2f * h);
        if (matinFlag > 0.5f) nuit = PL_MIX(float3(.061f,.085f,.145f),float3(.28f,.26f,.32f),voile+.2f*h);
        return pl_retour(nuit * (0.75f + 0.25f * abs(n0.x)) * exposition, false);
    }
    if (k == 18u) return pl_retour(float3(1.0f, 0.91f, 0.66f) * exposition, false);
    if (k == 19u) return pl_retour(float3(1.0f, 0.041f, 0.018f) * exposition, false);
    if (k == 21u) {
        float phare = 0.32f + 0.68f * PL_POW(0.5f + 0.5f * cos(3.6f * tEff), 8.0f);
        phare = PL_MIX(phare, 0.66f, 1.0f - calme);
        return pl_retour(float3(phare, 0.018f, 0.006f) * exposition, false);
    }
    if (k == 20u) {
        float reflet = 1.0f - smoothstep(0.018f, 0.061f, abs(n0.x + 0.42f));
        if (reflet > 0.25f && dot(vue, n0) > 0.0f && -q.y > 0.767f && -q.y < 0.923f) {
            return pl_retour(float3(1.0f, 0.37f + 0.33f * reflet, 0.3f + 0.18f * reflet) * exposition, false);
        }
        if (facing > 0.33f || dot(vue, n0) < 0.0f) PL_DISCARD;
        return pl_retour(float3(1.0f, 0.078f + 0.26f * (1.0f - 3.0f * facing), 0.098f) * exposition, false);
    }
    if (k == 22u) {
        float trait = saturate(abs(n0.x));
        return pl_retour(float3(0.77f - 0.28f * trait, 0.025f, 0.059f + 0.019f * trait) * exposition, false);
    }
    if (k >= 10u && k <= 16u) {
        float3 cire = PL_MIX(float3(0.98f, 0.11f, 0.025f), float3(1.0f, 0.54f, 0.24f), facing * facing);
        if (k == 10u || k == 13u || k == 15u) cire.g += 0.22f;
        return pl_retour(cire * exposition, false);
    }

    if (acteur) base *= pl_teinteActeur(scene, matinFlag);
    if (lot == 0 && k == 4u) {
        if (masque < 0.34f) PL_DISCARD;
        base = max(base, float3(0.028f, 0.012f, 0.006f));
    } else if (k != 60u && k != 61u && k != 63u) {
#ifdef __METAL_VERSION__
        base = pl_matiere(base, qRepos, film, details, distanceMM, 0, 1.0f);
#else
        base = pl_matiere(base, qRepos, details, distanceMM, 0, 1.0f);
#endif
        float pres = 1.0f - smoothstep(0.02f, 0.71f, length(film.camera.oeil.xyz - film.poses[1].oeil.xyz));
        if (lot == 0) {
#ifdef __METAL_VERSION__
            base = pl_matiere(base, qRepos, film, details, distanceMM, 1, pres);
#else
            base = pl_matiere(base, qRepos, details, distanceMM, 1, pres);
#endif
        }
    }
    if (lot == 1 && q.z > 1.4799f && q.z < 1.4801f) {
        float2 s = 1.5f / 2048.0f * float2(1.0f, 0.0f);
#ifdef __METAL_VERSION__
        float3 flou = (eclaire.sample(filtre, p.uv + s).rgb + eclaire.sample(filtre, p.uv - s).rgb
                     + eclaire.sample(filtre, p.uv + s.yx).rgb + eclaire.sample(filtre, p.uv - s.yx).rgb) * 0.25f;
#else
        float3 flou = (eclaire.Sample(filtre, p.uv + s).rgb + eclaire.Sample(filtre, p.uv - s).rgb
                     + eclaire.Sample(filtre, p.uv + s.yx).rgb + eclaire.Sample(filtre, p.uv - s.yx).rgb) * 0.25f;
#endif
        base = PL_MIX(base, flou, 0.48f);
    }
    if (lot == 2)
        base = pl_animerMatiere(base, q, n, vue, k, scene, tEff, matinFlag);
    base *= exposition;
    float3 lune = normalize(float3(-1.6f, -1.15f, -0.44f) - q);
    float3 lampe = normalize(float3(0.48f, -0.98f, 1.08f) - q);
    float diffuse = clamp(dot(n - n0, lune) * 0.13f + dot(n - n0, lampe) * 0.09f, -0.10f, 0.16f) * PL_MIX(1.0f, 0.65f, matinFlag);
    float lisere = PL_POW(saturate(dot(normalize(vue + lune), n)), 32.0f) * PL_MIX(1.0f, 0.5f, matinFlag);
    return pl_retour(base * (1.0f + diffuse) + sqrt(base) * float3(0.025f, 0.038f, 0.061f) * lisere, acteur);
}
#endif
