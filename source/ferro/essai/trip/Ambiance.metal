// Matières du film, dans le repère de Ferro (Y vers le bas).
// Un même grain sur les deux GPU, indépendant de la précision du sinus.
static float pl_hash2(float2 p) {
    uint h = uint(int(p.x)) * 0x9e3779b1u + uint(int(p.y)) * 0x85ebca77u;
    h = (h ^ (h >> 16u)) * 0x7feb352du;
    h = (h ^ (h >> 15u)) * 0x846ca68bu;
    return float((h ^ (h >> 16u)) >> 8u) * (1.0f / 16777216.0f);
}

static float pl_noise2(float2 p) {
    float2 i = floor(p);
    float2 f = PL_FRACT(p);
    float2 u = f * f * (float2(3.0f, 3.0f) - float2(2.0f, 2.0f) * f);
    float a = pl_hash2(i);
    float b = pl_hash2(i + float2(1.0f, 0.0f));
    float c = pl_hash2(i + float2(0.0f, 1.0f));
    float d = pl_hash2(i + float2(1.0f, 1.0f));
    return PL_MIX(PL_MIX(a, b, u.x), PL_MIX(c, d, u.x), u.y);
}

static float3 pl_dirLune() {
    return normalize(float3(-0.551f, -0.080f, 0.831f));
}

static float3 pl_dirSoleil() {
    return normalize(float3(-0.470f, -0.030f, 0.882f));
}

static float3 pl_dirLumiere(float jour) {
    if (jour > 0.5f) return pl_dirSoleil();
    return pl_dirLune();
}

static float3 pl_couleurLumiere(float jour) {
    if (jour > 0.5f) return float3(1.0f, 0.72f, 0.42f);
    return float3(0.62f, 0.72f, 1.0f);
}

static float3 pl_refletCiel(float3 r, int scene, float jour) {
    float elev = -r.y;
    float3 horizonC;
    float3 zenithC;
    float3 belowC;
    if (jour > 0.5f) {
        horizonC = float3(0.90f, 0.54f, 0.31f);
        zenithC = float3(0.20f, 0.26f, 0.40f);
        if (scene == 2) belowC = float3(0.48f, 0.38f, 0.30f);
        else if (scene == 1) belowC = float3(0.38f, 0.34f, 0.28f);
        else belowC = float3(0.42f, 0.40f, 0.36f);
    } else {
        horizonC = float3(0.03f, 0.055f, 0.11f);
        zenithC = float3(0.008f, 0.015f, 0.045f);
        if (scene == 2) belowC = float3(0.02f, 0.035f, 0.055f);
        else if (scene == 1) belowC = float3(0.015f, 0.03f, 0.028f);
        else belowC = float3(0.02f, 0.03f, 0.05f);
    }
    float t = clamp(0.5f + elev * 1.7f, 0.0f, 1.0f);
    float3 col = PL_MIX(horizonC, zenithC, t);
    if (elev < 0.0f) col = PL_MIX(col, belowC, clamp(-elev * 3.0f, 0.0f, 1.0f));
    if (jour > 0.5f) {
        float ds = clamp(dot(r, pl_dirSoleil()), 0.0f, 1.0f);
        col += float3(1.0f, 0.72f, 0.42f) * (PL_POW(ds, 600.0f) * 1.6f + PL_POW(ds, 48.0f) * 0.30f + PL_POW(ds, 6.0f) * 0.16f);
    } else {
        float dm = clamp(dot(r, pl_dirLune()), 0.0f, 1.0f);
        col += float3(0.56f, 0.72f, 1.0f) * (PL_POW(dm, 540.f) * .65f + PL_POW(dm, 24.f) * .065f);
    }
    return col;
}

static float3 pl_animer(float3 q, uint k, int scene, float temps, float jour) {
    if (k == 60u) {
        float cal = PL_MIX(1.0f, 0.85f, jour);
        float amp = cal * clamp(0.55f + q.z * 0.018f, 0.55f, 1.25f);
        float3 r = q;
        r.y += amp * (0.016f * sin(q.x * 0.85f + q.z * 0.65f + temps * 1.05f) + 0.008f * sin(q.x * 1.90f - q.z * 1.35f + temps * 1.55f) + 0.004f * sin((q.x + q.z) * 3.10f + temps * 2.20f));
        r.x += amp * 0.006f * cos(q.x * 0.70f - q.z * 0.90f + temps * 0.90f);
        r.z += amp * 0.006f * sin(q.x * 0.90f + q.z * 0.70f + temps * 1.10f);
        return r;
    }
    if (k == 61u) {
        if (jour > 0.5f) return q;
        float hgt = clamp((-q.y - 0.08f) * 1.8f, 0.0f, 1.0f);
        float wgt = hgt * hgt * (3.0f - 2.0f * hgt);
        // Les mèches des petites bougies restent en contact avec la flamme.
        float amp = 0.002f;
        if (scene == 2) amp = 0.028f;
        float ph1 = q.x * 18.0f + q.z * 14.0f;
        float ph2 = q.x * 13.0f - q.z * 17.0f;
        float3 r = q;
        r.x += wgt * amp * sin(temps * 5.3f + ph1);
        r.z += wgt * amp * cos(temps * 4.7f + ph2);
        r.y -= wgt * (scene == 2 ? 0.008f : 0.001f) * sin(temps * 7.1f + ph1 * 0.7f);
        return r;
    }
    if (k == 62u) {
        float hgt = clamp(-q.y * 1.4f, 0.0f, 1.0f);
        float wgt = hgt * hgt * (3.0f - 2.0f * hgt);
        float3 r = q;
        r.x += wgt * 0.028f * sin(temps * 1.30f + q.x * 0.80f + q.z * 0.90f);
        r.z += wgt * 0.028f * cos(temps * 1.10f + q.x * 0.90f - q.z * 0.80f);
        r.y += wgt * 0.008f * sin(temps * 2.00f + q.x * 1.60f + q.z * 1.40f);
        return r;
    }
    if (k == 63u) {
        if (jour > 0.5f) return q;
        float ph = q.x * 4.0f + q.z * 3.0f;
        float3 r = q;
        r.x += 0.050f * sin(temps * 1.80f + ph);
        r.z += 0.050f * cos(temps * 1.60f + ph * 0.85f);
        r.y += 0.030f * sin(temps * 2.40f + q.x * 5.0f + q.z * 4.0f);
        return r;
    }
    if (k == 66u) {
        float topW = clamp(1.0f - (-q.y) / 2.10f, 0.0f, 1.0f);
        float wgt = topW * topW * (3.0f - 2.0f * topW);
        float3 r = q;
        r.z += wgt * 0.035f * sin(temps * 1.30f + q.x * 2.20f + q.y * 1.50f);
        r.x += wgt * 0.012f * sin(temps * 1.70f + q.x * 3.10f - q.y * 1.20f);
        r.y += wgt * 0.006f * cos(temps * 1.10f + q.x * 1.80f + q.z * 2.00f);
        return r;
    }
    return q;
}

static float3 pl_voute(float3 rayon, int scene, float temps, float jour) {
    float3 r = normalize(rayon);
    float elev = -r.y;
    float3 horizonC;
    float3 zenithC;
    float3 belowC;
    if (jour > 0.5f) {
        horizonC = float3(0.88f, 0.52f, 0.30f);
        zenithC = float3(0.20f, 0.26f, 0.40f);
        if (scene == 2) belowC = float3(0.48f, 0.38f, 0.30f);
        else if (scene == 1) belowC = float3(0.32f, 0.30f, 0.24f);
        else belowC = float3(0.42f, 0.40f, 0.36f);
    } else {
        horizonC = float3(0.017f, 0.037f, 0.086f);
        zenithC = float3(0.003f, 0.008f, 0.030f);
        if (scene == 2) belowC = float3(0.02f, 0.035f, 0.055f);
        else if (scene == 1) belowC = float3(0.015f, 0.03f, 0.028f);
        else belowC = float3(0.02f, 0.03f, 0.05f);
    }
    float t = clamp(0.5f + elev * 1.55f, 0.0f, 1.0f);
    float3 col = PL_MIX(horizonC, zenithC, PL_POW(t, 1.15f));
    if (jour > 0.5f) {
        float3 hs = normalize(float3(pl_dirSoleil().x, 0.0f, pl_dirSoleil().z));
        float dsH = clamp(dot(r, hs), 0.0f, 1.0f);
        col += float3(0.95f, 0.45f, 0.18f) * PL_POW(dsH, 3.0f) * clamp(1.0f - elev * 2.5f, 0.0f, 1.0f) * 0.28f;
    } else {
        float3 hm = normalize(float3(pl_dirLune().x, 0.0f, pl_dirLune().z));
        float dmH = clamp(dot(r, hm), 0.0f, 1.0f);
        col += float3(0.24f, 0.46f, 0.86f) * PL_POW(dmH, 3.0f) * clamp(1.0f - elev * 3.5f, 0.0f, 1.0f) * 0.05f;
    }
    if (jour <= 0.5f && elev > 0.02f) {
        float fade = smoothstep(0.02f, 0.10f, elev);
        float lon = atan2(r.z, r.x);
        float lat = asin(clamp(elev, -1.0f, 1.0f));
        float2 sp = float2(lon * 55.0f, lat * 55.0f);
        float2 sid = floor(sp);
        float sh = pl_hash2(sid);
        if (sh > 0.976f) {
            float2 centre = 0.3f + 0.4f * float2(pl_hash2(sid + float2(19.f, 7.f)), pl_hash2(sid + float2(3.f, 11.f)));
            float sd = length(PL_FRACT(sp) - centre);
            float star = 1.0f - smoothstep(0.015f, 0.14f, sd);
            float tw = 0.90f + 0.10f * sin(temps * 1.40f + sh * 40.0f);
            col += float3(0.85f, 0.90f, 1.0f) * star * 0.85f * tw * fade;
        }
        float2 sp2 = float2(lon * 130.0f, lat * 130.0f);
        float2 sid2 = floor(sp2);
        float sh2 = pl_hash2(sid2);
        if (sh2 > 0.978f) {
            float2 centre2 = 0.25f + 0.5f * float2(pl_hash2(sid2 + float2(11.f, 5.f)), pl_hash2(sid2 + float2(7.f, 13.f)));
            float sd2 = length(PL_FRACT(sp2) - centre2);
            float star2 = 1.0f - smoothstep(0.05f, 0.24f, sd2);
            col += float3(0.80f, 0.85f, 0.95f) * star2 * 0.45f * fade;
        }
    }
    if ((scene == 1 || scene == 2) && elev > -0.03f) {
        float fadeC = smoothstep(-0.03f, 0.07f, elev);
        float2 cp = float2(r.x, r.z) / (0.45f + elev) * 2.4f;
        cp += float2(temps * 0.010f, temps * 0.004f);
        float dens = 0.62f * pl_noise2(cp * 1.25f) + 0.38f * pl_noise2(cp * 3.10f + float2(5.0f, 2.0f));
        float cloud = smoothstep(0.54f, 0.74f, dens);
        if (jour > 0.5f) col = PL_MIX(col, float3(0.95f, 0.68f, 0.50f), cloud * 0.38f * fadeC);
        else col = PL_MIX(col, float3(0.035f, 0.05f, 0.085f), cloud * 0.55f * fadeC);
    }
    if (r.y > 0.0f) col = PL_MIX(col, belowC, smoothstep(0.0f, 0.30f, r.y));
    if (jour > 0.5f) {
        float ds = clamp(dot(r, pl_dirSoleil()), 0.0f, 1.0f);
        col += float3(1.0f, 0.72f, 0.42f) * (PL_POW(ds, 120.0f) * 0.45f + PL_POW(ds, 24.0f) * 0.18f + PL_POW(ds, 5.0f) * 0.10f);
        float disk = smoothstep(0.99960f, 0.99988f, ds);
        col += float3(2.0f, 1.55f, 1.05f) * disk;
    } else {
        float dm = clamp(dot(r, pl_dirLune()), 0.0f, 1.0f);
        col += float3(0.49f, 0.66f, 1.0f) * (PL_POW(dm, 290.f) * 0.22f + PL_POW(dm, 18.f) * 0.033f);
        float disk = smoothstep(0.99970f, 0.99990f, dm);
        col += float3(1.15f, 1.20f, 1.32f) * disk * 1.25f;
    }
    return max(col, float3(0.004f, 0.006f, 0.010f));
}

static float3 pl_animerMatiere(float3 base, float3 q, float3 n, float3 vue, uint k, int scene, float temps, float jour) {
    float3 v = normalize(vue);
    float3 nn = normalize(n);
    if (k == 0u) {
        float depth = q.z + 2.865f;
        float3 fogC = float3(0.03f, 0.045f, 0.08f);
        if (jour > 0.5f) fogC = float3(0.62f, 0.50f, 0.40f);
        float fogF = 0.0f;
        if (scene == 1) fogF = smoothstep(3.5f, 10.0f, depth) * 0.38f;
        else if (scene == 2) fogF = smoothstep(7.0f, 32.0f, depth) * 0.55f;
        if (fogF > 0.001f) return PL_MIX(base, fogC, fogF);
        return base;
    }
    if (k == 60u) {
        // Deux trains de houle croisés. Un clapot plus fin brise le reflet
        // près du rivage ; l'atténuer vers l'horizon, avant le sous-pixel.
        float2 courant = q.xz + float2(-.11f, .32f) * temps;
        float2 remous = float2(pl_noise2(courant * 1.52f), pl_noise2(courant.yx * 2.31f + 13.f)) - .5f;
        float2 vague = q.xz + remous * .44f;
        float a1 = vague.x * 0.85f + vague.y * 0.65f + temps * 1.05f;
        float a2 = vague.x * 1.90f - vague.y * 1.35f + temps * 1.55f;
        float a3 = (vague.x + vague.y) * 3.10f + temps * 2.20f;
        float a4 = vague.x * 5.50f - vague.y * 4.20f + temps * 2.90f;
        float hgt = 0.020f * sin(a1) + 0.012f * sin(a2) + 0.006f * sin(a3) + 0.004f * sin(a4);
        float dhdx = 0.0170f * cos(a1) + 0.0228f * cos(a2) + 0.0186f * cos(a3) + 0.0220f * cos(a4);
        float dhdz = 0.0130f * cos(a1) - 0.0162f * cos(a2) + 0.0186f * cos(a3) - 0.0168f * cos(a4);
        float pres = 1.f - smoothstep(4.f, 17.f, q.z);
        float2 pente = float2(dhdx, dhdz) + remous * .125f;
        float2 rides = (courant + remous * .28f) * float2(9.f, 13.f);
        pente += (float2(pl_noise2(rides), pl_noise2(rides.yx + 17.f)) - .5f) * (.126f * pres);
        float3 ns = normalize(nn + float3(pente.x, 0.f, pente.y));
        float fres = clamp(0.02f + 0.98f * PL_POW(1.0f - clamp(dot(ns, v), 0.0f, 1.0f), 5.0f), 0.0f, 1.0f);
        float3 refl = 2.0f * dot(ns, v) * ns - v;
        float3 eau = base * float3(.65f, .9f, 1.f);
        eau += PL_MIX(float3(0.f,.008f,.016f), float3(0.f,.048f,.052f), jour) * pres;
        float3 col = PL_MIX(eau, pl_refletCiel(refl, scene, jour), fres * 0.79f);
        float3 hv = normalize(pl_dirLumiere(jour) + v);
        float ndh = clamp(dot(ns, hv), 0.0f, 1.0f);
        col += pl_couleurLumiere(jour) * (PL_POW(ndh, 410.f) * 1.12f + PL_POW(ndh, 28.f) * .045f);
        float shore = q.z - 2.05f;
        float band = exp(-shore * shore * 15.0f);
        float foamPhase = 0.5f + 0.5f * sin(q.x * 2.20f + temps * 1.20f - q.z * 1.50f);
        float foamNoise = pl_noise2(float2(q.x * 3.0f + temps * 0.25f, q.z * 3.0f));
        float mousse = pl_noise2(rides * .83f);
        float foam = band * smoothstep(0.52f, 0.85f, foamPhase * 0.38f + foamNoise * 0.47f + mousse * .31f);
        float crest = smoothstep(0.020f, 0.034f, hgt) * smoothstep(0.55f, 0.85f, pl_noise2(float2(q.x * 2.4f, q.z * 2.4f - temps * 0.20f)));
        float3 ecume = PL_MIX(float3(.35f,.51f,.7f), float3(.88f,.92f,.94f), jour);
        return PL_MIX(col, ecume, clamp(foam * 0.7f + crest * 0.22f * pres, 0.0f, 0.85f));
    }
    if (k == 61u) {
        if (jour > 0.5f) return base;
        float hgt = clamp((-q.y - 0.08f) * 1.8f, 0.0f, 1.0f);
        float wgt = hgt * hgt * (3.0f - 2.0f * hgt);
        float flick = 0.92f + 0.08f * sin(temps * 9.0f + q.x * 18.0f + q.z * 14.0f) + 0.04f * sin(temps * 17.0f + q.x * 31.0f - q.z * 22.0f);
        float amp = 1.0f;
        if (scene == 2) amp = 1.30f;
        float3 col = base * (flick * PL_MIX(1.0f, 1.15f, wgt));
        if (scene == 2) {
            float langue = pl_noise2(float2(15.f * q.x + 11.f * q.z, 6.f * q.y + 1.8f * temps));
            float coeur = saturate(.94f - .94f * wgt + .52f * (langue - .5f));
            col *= PL_MIX(float3(1.f,.25f,.13f), float3(1.12f,.94f,.70f), coeur);
        }
        col += float3(1.0f, 0.55f, 0.18f) * 0.18f * wgt * flick * amp;
        return PL_MIX(col, float3(1.0f, 0.85f, 0.45f) * 1.40f, wgt * 0.35f);
    }
    if (k == 62u) {
        float3 ld = pl_dirLumiere(jour);
        float3 hv = normalize(ld + v);
        float back = clamp(-dot(nn, ld), 0.0f, 1.0f);
        float3 col = base * (1.0f + 0.03f * sin(temps * 1.30f + q.x * 2.0f + q.z * 2.0f));
        float3 nervure = sqrt(col) * float3(.23f,.40f,.18f) + float3(.004f,.015f,.006f);
        return col + pl_couleurLumiere(jour) * (back * nervure + PL_POW(saturate(dot(nn, hv)), 24.f) * .03f);
    }
    if (k == 63u) {
        if (jour > 0.5f) return base;
        float pulse = 0.60f + 0.40f * sin(temps * 2.20f + q.x * 7.0f + q.z * 6.0f + 0.35f * sin(temps * 3.10f + q.x * 3.0f));
        float3 col = base * (0.55f + 0.90f * pulse);
        return col + float3(0.35f, 0.90f, 0.30f) * pulse * 0.85f;
    }
    if (k == 64u) {
        float3 hv = normalize(pl_dirLumiere(jour) + v);
        float3 col = base + pl_couleurLumiere(jour) * PL_POW(clamp(dot(nn, hv), 0.0f, 1.0f), 32.0f) * 0.15f;
        if (jour <= 0.5f) col += float3(0.20f, 0.60f, 0.45f) * clamp(nn.y, 0.0f, 1.0f) * 0.10f;
        return col;
    }
    if (k == 65u) {
        float3 refl = 2.0f * dot(nn, v) * nn - v;
        float3 tint = float3(0.55f, 0.55f, 0.55f) + base * 0.90f;
        float3 col = PL_MIX(base, pl_refletCiel(refl, scene, jour) * tint, scene > 2 ? 0.11f : 0.30f);
        float3 hv = normalize(pl_dirLumiere(jour) + v);
        return col + pl_couleurLumiere(jour) * PL_POW(clamp(dot(nn, hv), 0.0f, 1.0f), 200.0f) * 1.2f;
    }
    if (k == 66u) {
        float3 ns = normalize(nn + float3(0.06f * sin(temps * 1.40f + q.x * 3.0f), 0.03f * sin(temps * 1.20f + q.z * 2.0f), 0.06f * cos(temps * 1.30f + q.x * 2.0f + q.z * 2.0f)));
        float3 hv = normalize(pl_dirLumiere(jour) + v);
        float3 col = base * (1.0f + 0.04f * sin(temps * 1.20f + q.x * 2.0f + q.z * 2.0f));
        return col + pl_couleurLumiere(jour) * PL_POW(clamp(dot(ns, hv), 0.0f, 1.0f), 12.0f) * 0.10f;
    }
    if (k == 67u) {
        if (jour > 0.5f) return base;
        float pulse = 0.85f + 0.15f * sin(temps * 2.80f + q.x * 20.0f + q.z * 18.0f);
        float3 col = base * (0.90f + 0.30f * pulse) + float3(0.90f, 0.30f, 0.05f) * 0.25f * pulse;
        return max(col, float3(0.30f, 0.11f, 0.02f) * pulse);
    }
    if (k == 68u) {
        float fres = clamp(0.04f + 0.96f * PL_POW(1.0f - clamp(dot(nn, v), 0.0f, 1.0f), 5.0f), 0.0f, 1.0f);
        float3 refl = 2.0f * dot(nn, v) * nn - v;
        float3 col = PL_MIX(base * 1.05f, pl_refletCiel(refl, scene, jour), clamp(fres * 0.55f + 0.12f, 0.0f, 0.75f));
        float3 hv = normalize(pl_dirLumiere(jour) + v);
        return col + pl_couleurLumiere(jour) * PL_POW(clamp(dot(nn, hv), 0.0f, 1.0f), 120.0f) * 0.9f;
    }
    if (k == 69u) {
        float3 hv = normalize(pl_dirLumiere(jour) + v);
        float3 col = base + pl_couleurLumiere(jour) * PL_POW(clamp(dot(nn, hv), 0.0f, 1.0f), 32.0f) * 0.10f;
        if (jour <= 0.5f) col += float3(0.10f, 0.30f, 0.25f) * clamp(nn.y, 0.0f, 1.0f) * 0.05f;
        return col;
    }
    if (k == 70u) {
        float3 refl = 2.0f * dot(nn, v) * nn - v;
        // Le miroir reflète la pièce calculée par Cycles. Seul le reflet
        // de la fenêtre glisse sur l'argenture quand l'œil se déplace.
        float baie = 1.f - smoothstep(.04f, .26f, length(refl.xy - float2(-.61f, .04f)));
        return base + pl_couleurLumiere(jour) * baie * PL_MIX(.045f, .12f, jour);
    }
    return base;
}
