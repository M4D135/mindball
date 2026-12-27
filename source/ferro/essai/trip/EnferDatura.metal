// EnferDatura.metal : l'asile, le bad trip au datura (variante 2 de l'Enfer).
// Un couloir d'hôpital abandonné où poussent les trompettes des anges ; les portes s'ouvrent, tout se tord. En vol : le couloir
// tourne sur lui-même, la fleur nous avale, la pupille se dilate au-dessus d'une mer de lits, et une fenêtre à barreaux sur l'aube.
// Repère : y vers le HAUT, z continu avec le chemin, en centimètres du couloir du jeu.
constant float da_W = 462.f, da_H = 260.f, da_P = 760.f, da_LOIN = 5600.f;

// Les deux indices désignent des cases entières. Un sinus amplifié donnait
// des portes et même des fenêtres différentes entre Metal et Direct3D.
static float da_h(float a, float b) { return mc_h(int2(int(a), int(b))); }
static float2 da_rot(float2 p, float a) { const float c = cos(a), s = sin(a); return float2(c * p.x - s * p.y, s * p.x + c * p.y); }
static float da_boite(float3 p, float3 b) { const float3 q = abs(p) - b; return length(max(q, 0.f)) + min(max(q.x, max(q.y, q.z)), 0.f); }
static float da_tube(float3 p, float3 a, float3 b, float r) { const float3 v = p - a, w = b - a; return length(v - w * saturate(dot(v, w) / dot(w, w))) - r; }
static float da_seg(float2 p, float2 a, float2 b) { const float2 v = p - a, w = b - a; return length(v - w * saturate(dot(v, w) / dot(w, w))); }
static float3 da_froid(float3 c) { const float e = max(0.f, c.r - 0.50f * (c.r + c.g + c.b)); c.gb += 0.8f * e; return c; }

struct da_Case { float i, dz, type, s, h; };                                   // travée : numéro, place dedans, ce qu'il y a dans le mur, côté, hasard
struct da_Vie { float ouvre, pousse, tord, temps, z0; };                       // portes ouvertes, lianes, torsion au loin
static da_Case da_case(float3 p) {                                             // 0 porte fermée, 1 porte ouverte sur le noir, 2 fenêtre à barreaux, 3 mur et fauteuil roulant
    da_Case k; k.s = p.x < 0.f ? -1.f : 1.f; k.i = floor(p.z / da_P); k.dz = p.z - (k.i + 0.5f) * da_P; k.h = da_h(k.i, k.s * 3.f + 5.f);
    k.type = k.h < 0.32f ? 0.f : k.h < 0.62f ? 1.f : k.h < 0.84f ? 2.f : 3.f; return k;
}
static float3 da_tordre(float3 p, thread const da_Vie& v) {
    const float e = p.z - v.z0, k = v.tord * smoothstep(300.f, 2500.f, e);
    p.xy = da_rot(p.xy, k * 0.66f * sin(e * 0.00095f + 0.21f * v.temps)); p.x += k * 140.f * sin(e * 0.0013f - 0.16f * v.temps); return p;
}
static float da_tige(float z, float s) { return 58.f + 66.f * sin(z * 0.0063f + s * 1.7f) + 30.f * sin(z * 0.0171f + s * 0.6f); }

// Matières : 1 mur, 2 sol, 3 plafond, 4 tuyaux, 5 néon, 6 fauteuil, 7 tige, 8 quelqu'un, 9 fleur.
static float da_carte(float3 p0, thread const da_Vie& v, thread int& mat, thread float& extra) {
    const float3 p = da_tordre(p0, v); const float ax = abs(p.x), bord0 = da_P * 0.5f; const da_Case k = da_case(p); const float bord = bord0 - abs(k.dz);
    mat = 1; extra = 0.f;
    const bool porte = k.type < 1.5f, baie = k.type < 2.5f;
    const float demi = porte ? 104.f : 150.f, haut = porte ? 150.f : 168.f, bas = porte ? -400.f : -58.f, prof = k.type < 0.5f ? 30.f : porte ? mix(30.f, 460.f, v.ouvre) : 54.f;
    float d = da_W - ax;
    if (baie) {
        const float o = min(demi - abs(k.dz), min(haut - p.y, p.y - bas)), e = max(abs(k.dz) - demi - 17.f, max(p.y - haut - 17.f, bas - 17.f - p.y));
        d = max(d, min(o, da_W + prof - ax)); d = min(d, max(max(e, o), da_W - 8.f - ax));
    }
    d = min(d, max(bord - 24.f, da_W - 19.f - ax));
    float pl = max(da_W - 9.f - ax, p.y + da_H - 38.f); if (porte) pl = max(pl, demi - abs(k.dz)); d = min(d, pl);
    const float sol = p.y + da_H; if (sol < d) { d = sol; mat = 2; }
    const float pla = min(da_H - p.y, max(bord - 19.f, da_H - 27.f - p.y)); if (pla < d) { d = pla; mat = 3; }
    const float2 tu = float2(ax - (da_W - 62.f), p.y - (da_H - 45.f)); const float tuy = min(length(tu) - 12.f, length(tu + float2(33.f, -9.f)) - 6.5f); if (tuy < d) { d = tuy; mat = 4; }
    { const float h2 = da_h(k.i, 40.f), pend = h2 > 0.70f ? 0.34f : 0.f; const float3 q = float3(p.x, p.y - (da_H - 42.f) + pend * (k.dz + 122.f), k.dz);
      const float n = da_boite(q, float3(14.f, 4.f, 122.f)) - 3.f; if (n * 0.94f < d) { d = n * 0.94f; mat = 5; extra = h2; } }
    if (!baie) {
        const float3 q = float3(ax - (da_W - 118.f), p.y + da_H, k.dz + 500.f * (k.h - 0.92f)); const float b = da_boite(q - float3(0.f, 82.f, 0.f), float3(56.f, 92.f, 80.f));
        if (b < 14.f) {
            const float xq = abs(q.x); const float2 r1 = q.yz - float2(58.f, -8.f);
            float f = length(float2(length(r1) - 54.f, xq - 44.f)) - 3.6f; f = min(f, length(float2(length(r1) - 45.f, xq - 49.f)) - 1.7f);
            const float ra = abs(fract(atan2(r1.y, r1.x) * 1.59155f + 0.2f) - 0.5f) * length(r1) * 0.63f; f = min(f, max(length(float2(ra, xq - 44.f)) - 0.9f, length(r1) - 54.f)); // rayons
            f = min(f, length(float2(length(q.yz - float2(15.f, 56.f)) - 12.f, xq - 34.f)) - 3.f); f = min(f, da_boite(q - float3(0.f, 66.f, 6.f), float3(36.f, 3.f, 34.f)) - 1.f);
            float3 r = q - float3(0.f, 114.f, -34.f); r.yz = da_rot(r.yz, 0.16f); f = min(f, da_boite(r, float3(35.f, 44.f, 2.f)) - 1.5f);
            const float3 m = float3(xq, q.yz); f = min(f, da_tube(m, float3(38.f, 164.f, -50.f), float3(38.f, 62.f, -28.f), 2.6f)); f = min(f, da_tube(m, float3(38.f, 98.f, -34.f), float3(38.f, 96.f, 30.f), 3.6f));
            f = min(f, da_tube(m, float3(38.f, 64.f, 36.f), float3(26.f, 14.f, 62.f), 2.4f));
            if (f * 0.9f < d) { d = f * 0.9f; mat = 6; }
        } else d = min(d, b);
    } else if (k.type > 0.5f && porte && v.ouvre > 0.02f) {                    // quelqu'un se tient dans l'embrasure
        const float3 q = float3(ax - mix(da_W + 330.f, da_W + 34.f, v.ouvre), p.y + da_H, k.dz - 20.f * sin(k.i * 2.1f)); const float b = da_boite(q - float3(0.f, 168.f, 0.f), float3(72.f, 176.f, 76.f));
        if (b < 16.f) {
            const float3 c = q - float3(3.f * sin(v.temps * 0.7f + k.i) * q.y * 0.01f, 0.f, 0.f);
            float f = length((c - float3(-12.f, 306.f, 6.f * sin(k.i))) * float3(1.f, 0.84f, 1.08f)) - 24.f;
            const float ry = saturate(c.y / 268.f), plis = 2.6f * sin(atan2(c.z, c.x) * 9.f) * (1.f - ry);
            f = mc_smin(f, max((length(c.xz * float2(1.35f, 1.f)) - mix(64.f, 30.f, smoothstep(0.f, 1.f, ry)) - plis) * 0.72f, c.y - 272.f), 16.f);
            f = mc_smin(f, da_tube(float3(c.xy, abs(c.z)), float3(0.f, 252.f, 34.f), float3(-14.f, 134.f, 52.f), 8.5f), 9.f);
            if (f < d) { d = f; mat = 8; extra = c.y; }
        } else d = min(d, b);
    }
    if (v.pousse > 0.02f) {
        if (ax < da_W - 160.f) d = min(d, da_W - 132.f - ax);
        else {
            const float yt = da_tige(p.z, k.s), trou = baie ? smoothstep(demi + 40.f, demi + 6.f, abs(k.dz)) : 0.f;
            const float l = length(float2(ax - (da_W - 7.f), (p.y - yt) * 0.78f)) - 6.5f * v.pousse + 60.f * trou; if (l < d) { d = l; mat = 7; }
            const float cf = floor(p.z / 215.f), zc = (cf + 0.5f + 0.30f * (da_h(cf, k.s + 20.f) - 0.5f)) * 215.f, hf = da_h(cf, k.s + 31.f);
            if (hf > 0.18f) {
                const float3 q = float3(ax, p.y, p.z) - float3(da_W - 10.f, da_tige(zc, k.s), zc), a = normalize(float3(-0.72f, -0.30f - 0.55f * hf, -0.35f + 0.5f * (da_h(cf, k.s + 8.f) - 0.5f)));
                const float L = (84.f + 46.f * hf) * v.pousse, t = dot(q, a) / L, tt = saturate(t); const float3 e = q - a * (t * L), u = normalize(cross(a, float3(0.f, 1.f, 0.f)));
                const float an = atan2(dot(e, cross(a, u)), dot(e, u)), R = v.pousse * (4.f + 10.f * tt + 40.f * pow(tt, 5.f) * (1.f + 0.24f * cos(5.f * an + 2.f * tt)));
                const float fl = (length(float2(max(max(-t, t - 1.f), 0.f) * L, abs(length(e) - R))) - 1.7f) * 0.55f; if (fl < d) { d = fl; mat = 9; extra = tt; }
            }
        }
    }
    return d;
}
static float3 da_normale(float3 p, thread const da_Vie& v, float e) {
    int m; float x; const float2 k = float2(1.f, -1.f);
    return normalize(k.xyy * da_carte(p + k.xyy * e, v, m, x) + k.yyx * da_carte(p + k.yyx * e, v, m, x) + k.yxy * da_carte(p + k.yxy * e, v, m, x) + k.xxx * da_carte(p + k.xxx * e, v, m, x));
}

// L'œil derrière les barreaux : la pupille dilatée mange tout.
static float3 da_oeilFenetre(float2 q, float2 vers, float cligne, float time) {
    const float fente = (1.f - q.x * q.x * 0.62f) * 0.80f * cligne - abs(q.y); if (fente < 0.f) return float3(0.030f, 0.020f, 0.024f) * (0.6f + 0.4f * exp(fente * 8.f));
    const float r = length(q - vers), a = atan2(q.y - vers.y, q.x - vers.x), f = tripNuage(float2(a * 9.f, r * 4.f));
    float3 c = float3(0.30f, 0.29f, 0.22f) * (1.f - 0.45f * length(q)); c = mix(c, float3(0.26f, 0.05f, 0.04f), 0.55f * exp(-pow((tripNuage(q * 4.5f + 3.f) - 0.5f) / 0.018f, 2.f)));
    c = mix(c, mix(float3(0.50f, 0.46f, 0.07f), float3(0.12f, 0.20f, 0.04f), f) * 0.9f, 1.f - smoothstep(0.58f, 0.62f, r)); c *= smoothstep(0.44f + 0.03f * sin(time * 0.8f), 0.50f, r);
    return c * smoothstep(0.f, 0.14f, fente) + 0.55f * exp(-dot(q - vers - float2(-0.20f, 0.24f), q - vers - float2(-0.20f, 0.24f)) * 220.f);
}

struct da_Peau { float3 alb, lueur; float brillant, relief; };
static da_Peau da_matiere(float3 p, float3 p0, int mat, float extra, float n2, float n3, float n4, float3 boule, float time) {
    da_Peau m; m.alb = float3(0.20f, 0.24f, 0.19f); m.lueur = float3(0.f); m.brillant = 0.10f; m.relief = 1.f;
    const da_Case k = da_case(p); const float ax = abs(p.x), sale = mc_fbm(float2(p.z, p.y) * 0.006f + k.s * 7.f, 3);
    if (mat == 1) {
        if (ax > da_W + 20.f && k.type < 0.5f) {                               // la porte et son hublot
            const float2 q = float2(k.dz, p.y - 46.f); const float r = length(q), rouille = smoothstep(0.52f, 0.66f, mc_fbm(float2(p.z, p.y) * 0.02f, 3));
            m.alb = mix(float3(0.17f, 0.22f, 0.19f), float3(0.17f, 0.085f, 0.045f), 0.7f * rouille * n2); m.brillant = 0.25f;
            m.alb *= 1.f - 0.6f * exp(-pow((abs(abs(k.dz) - 74.f) - 0.f) / 3.f, 2.f)) * step(p.y, -30.f) - 0.5f * exp(-pow((p.y + 34.f) / 3.f, 2.f)) * step(abs(k.dz), 74.f);
            if (r < 46.f) {
                m.alb = float3(0.14f, 0.14f, 0.12f); m.brillant = 0.8f;
                if (r < 36.f) { // une lampe verdâtre derrière, et un visage collé au verre
                    float creux; const float vis = mc_visage(float2(q.x + 5.f * sin(time * 0.4f + k.i), -q.y - 2.f) / 27.f, 0.6f + 0.4f * sin(time * 0.5f + k.i * 3.f), 0.f, creux);
                    m.alb = float3(0.015f); m.lueur = float3(0.16f, 0.23f, 0.12f) * (0.55f + 0.2f * sin(time * 0.9f + k.i * 5.f)) * (1.f - 0.55f * r / 36.f);
                    m.lueur = mix(m.lueur, float3(0.20f, 0.20f, 0.15f) * saturate(0.25f + 0.9f * vis) * (1.f - 0.85f * saturate(creux)), n3 * step(0.10f, k.h) * smoothstep(33.f, 27.f, r));
                }
            } else if (length(float2(k.dz - 82.f, p.y + 20.f)) < 9.f) { m.alb = float3(0.30f, 0.29f, 0.24f); m.brillant = 0.9f; }
        } else if (ax > da_W + 46.f && k.type > 1.5f && k.type < 2.5f) {       // dehors : la lune et les arbres ; puis l'œil
            const float2 q = float2(k.dz, p.y - 55.f); const float bar = max(smoothstep(4.5f, 3.f, abs(fract(q.x / 50.f) - 0.5f) * 50.f), smoothstep(4.5f, 3.f, abs(abs(q.y) - 46.f)));
            const float arbres = smoothstep(0.02f, -0.05f, q.y / 110.f + 0.30f - 0.55f * tripNuage(float2(q.x * 0.05f + k.i * 5.f, 2.f)));
            float3 ciel = float3(0.10f, 0.145f, 0.19f) * (0.75f + 0.5f * tripNuage(q * 0.012f + k.i)) * (1.f - 0.85f * arbres);
            const float2 vers = clamp((boule.zy - float2(p0.z - k.dz, 55.f)) / float2(900.f, 520.f), -1.f, 1.f) * float2(0.34f, 0.14f);
            const float cl = smoothstep(0.02f, 0.10f, abs(fract(time * 0.13f + k.h * 9.f) - 0.5f) * 1.f);
            ciel = mix(ciel, da_oeilFenetre(q / float2(140.f, 118.f), vers, cl, time) * 1.1f, smoothstep(0.15f, 0.75f, n4));
            m.alb = float3(0.02f); m.lueur = ciel * (1.f - bar); m.brillant = 0.4f;
        } else {
            const float dessus = smoothstep(-34.f, -28.f, p.y); // carreaux en bas, peinture au-dessus
            const float2 g = float2(p.z, p.y + 4.f) / 38.f, f = abs(fract(g) - 0.5f), id = floor(g); const float hc = da_h(id.x, id.y + k.s * 31.f), joint = smoothstep(0.455f, 0.485f, max(f.x, f.y));
            float3 car = mix(float3(0.150f, 0.250f, 0.190f), float3(0.215f, 0.300f, 0.215f), hc); const float perdu = step(0.93f, hc);
            car = mix(car, float3(0.085f, 0.078f, 0.064f), perdu); car = mix(car, float3(0.035f, 0.040f, 0.032f), joint * (1.f - perdu));
            const float e = mc_fbm(float2(p.z, p.y) * 0.0105f + k.s * 3.f, 4) + 0.10f * smoothstep(60.f, 240.f, p.y), pele = smoothstep(0.560f, 0.572f, e);
            float3 pei = mix(float3(0.285f, 0.300f, 0.205f), float3(0.200f, 0.185f, 0.155f), pele); pei *= 1.f - 0.75f * exp(-pow((e - 0.562f) / 0.007f, 2.f));
            pei *= 1.f - 0.55f * smoothstep(0.45f, 0.8f, mc_fbm(float2(p.z * 0.035f, p.y * 0.0035f), 3)); // coulures
            const float u = abs(k.dz) - 186.f, w = p.y - 4.f;                  // des jours comptés, gravés dans le mur
            if (u > 0.f && u < 150.f && w > -20.f && w < 100.f && da_h(k.i, k.s + 77.f) > 0.35f) {
                const float lu = fmod(u, 60.f), lw = (fract(w / 40.f) - 0.5f) * 40.f; float tr = 1e3f;
                for (int j = 0; j < 4; ++j) tr = min(tr, da_seg(float2(lu, lw), float2(8.f + 10.f * float(j), -13.f), float2(9.f + 10.f * float(j), 13.f)));
                tr = min(tr, da_seg(float2(lu, lw), float2(1.f, -8.f), float2(47.f, 9.f))); pei = mix(pei, float3(0.05f, 0.045f, 0.040f), 0.85f * smoothstep(1.9f, 0.9f, tr));
            }
            m.alb = mix(m.alb, mix(car, pei, dessus), n2) * (0.62f + 0.6f * sale); m.brillant = mix(0.55f * (1.f - joint) * (1.f - perdu), 0.06f, dessus);
            if (ax > da_W + 40.f) m.alb *= 0.35f;
        }
    } else if (mat == 2) {
        const float2 g = float2(p.x, p.z) / 96.f, f = abs(fract(g) - 0.5f), id = floor(g); const float pair = fmod(abs(id.x + id.y), 2.f), hc = da_h(id.x, id.y), eau = smoothstep(0.50f, 0.58f, mc_fbm(p.xz * 0.0043f, 3));
        float3 c = mix(float3(0.030f, 0.040f, 0.036f), float3(0.300f, 0.290f, 0.225f), pair) * (0.75f + 0.45f * hc); c = mix(c, float3(0.10f, 0.095f, 0.08f), step(0.95f, hc)); c *= 1.f - 0.7f * smoothstep(0.482f, 0.495f, max(f.x, f.y));
        c *= 0.45f + 0.8f * mc_fbm(p.xz * 0.013f, 3); m.alb = mix(m.alb, c, n2) * (1.f - 0.55f * eau * n2); m.brillant = mix(0.35f, 1.f, eau * n2);
    } else if (mat == 3) { m.alb = float3(0.17f, 0.18f, 0.145f) * (0.35f + 1.1f * mc_fbm(p.xz * 0.008f, 3)); m.brillant = 0.04f; }
    else if (mat == 4) { const float r = smoothstep(0.42f, 0.62f, mc_fbm(p.xz * float2(0.05f, 0.012f), 3)); m.alb = mix(float3(0.17f, 0.19f, 0.17f), float3(0.19f, 0.090f, 0.045f), r); m.brillant = 0.35f * (1.f - r); }
    else if (mat == 5) { m.alb = float3(0.24f, 0.25f, 0.22f); m.brillant = 0.3f; if (extra < 0.34f && p.y < da_H - 42.f) m.lueur = float3(0.62f, 1.00f, 0.74f) * (0.62f + 0.18f * sin(time * 0.8f + k.i * 3.f)); }
    else if (mat == 6) { m.alb = float3(0.075f, 0.080f, 0.080f); m.brillant = 0.8f; }
    else if (mat == 7) { m.alb = mix(float3(0.050f, 0.085f, 0.035f), float3(0.085f, 0.040f, 0.080f), 0.5f + 0.5f * sin(p.z * 0.04f)); m.brillant = 0.3f; }
    else if (mat == 8) { const float t = smoothstep(276.f, 284.f, extra); m.alb = mix(float3(0.34f, 0.35f, 0.30f) * (0.55f + 0.6f * sale), float3(0.020f, 0.017f, 0.016f), t); m.brillant = 0.10f; } // la chemise d'hôpital ; les cheveux tombent devant
    else if (mat == 9) { m.alb = mix(float3(0.22f, 0.30f, 0.12f), mix(float3(0.76f, 0.73f, 0.62f), float3(0.52f, 0.30f, 0.56f), smoothstep(0.80f, 1.f, extra)), smoothstep(0.10f, 0.45f, extra)); m.lueur = m.alb * 0.018f; m.brillant = 0.15f; }
    return m;
}

// Ce qu'on voit le long d'un regard : la matière, la boule-lanterne, les rares néons, la lune des fenêtres, la brume.
static float3 da_voir(float3 ro, float3 rd, float tmax, thread const da_Vie& v, float n2, float n3, float n4, float3 boule, float feu, float pixel, thread float& tt) {
    float t = 6.f, extra = 0.f; int mat = 0; bool touche = false;
    for (int i = 0; i < 60; ++i) {
        const float d = da_carte(ro + rd * t, v, mat, extra); if (d < 0.35f + 0.0010f * t) { touche = true; break; }
        t += d * (v.tord > 0.02f ? 0.86f : 0.97f); if (t > tmax) break;
    }
    const float3 brume = float3(0.0050f, 0.0078f, 0.0066f) * (1.f + 1.6f * n4); tt = min(t, tmax);
    if (!touche && t > tmax) return brume;
    const float3 p0 = ro + rd * t, p = da_tordre(p0, v); const da_Peau m = da_matiere(p, p0, mat, extra, n2, n3, n4, boule, v.temps);
    float3 n = da_normale(p0, v, 0.7f + 0.0010f * t); if (dot(n, rd) > 0.f) n = -n;
    int mo; float xo; const float om = saturate(0.30f + da_carte(p0 + n * 26.f, v, mo, xo) / 34.f) * saturate(0.45f + da_carte(p0 + n * 70.f, v, mo, xo) / 110.f);
    const float3 r = reflect(rd, n); float3 c = m.alb * float3(0.0125f, 0.0165f, 0.0150f) * (0.6f + 0.4f * n.y) * om;
    // la boule
    { const float3 L = boule - p0; const float d2 = dot(L, L), d = sqrt(d2); const float3 l = L / d; const float att = feu / (1.f + d2 / 62000.f), di = saturate(dot(n, l)), travers = mat == 9 ? 0.45f * saturate(dot(-n, l)) : 0.f;
      c += m.alb * float3(0.76f, 0.88f, 1.00f) * 1.75f * att * (0.86f * di + 0.14f + travers) * mix(om, 1.f, 0.35f);
      c += float3(0.72f, 0.85f, 1.00f) * m.brillant * 1.1f * att * pow(saturate(dot(r, l)), 38.f); }
    // les néons qui marchent encore
    const float i0 = floor(p.z / da_P - 0.5f);
    for (int j = 0; j < 2; ++j) {
        const float i = i0 + float(j); if (da_h(i, 40.f) >= 0.34f) continue; const float zc = (i + 0.5f) * da_P;
        const float3 A = float3(0.f, da_H - 50.f, clamp(p.z, zc - 118.f, zc + 118.f)), L = A - p; const float d2 = dot(L, L); const float3 l = L / sqrt(d2);
        const float resp = 0.75f + 0.20f * sin(v.temps * 0.8f + i * 3.f), att = 0.42f * resp / (1.f + d2 / 40000.f);
        c += m.alb * float3(0.55f, 0.95f, 0.68f) * att * (0.8f * saturate(dot(n, l)) + 0.12f) * om;
        if (mat == 2) { const float3 pr = p + r * ((da_H - 46.f - p.y) / max(r.y, 0.05f)); c += float3(0.42f, 0.78f, 0.55f) * m.brillant * 0.36f * resp * exp(-pow(pr.x / 46.f, 2.f)) * smoothstep(160.f, 90.f, abs(pr.z - zc)) * step(0.05f, r.y); }
    }
    // la lune à travers les barreaux, couchée sur le sol et le mur d'en face
    for (int j = 0; j < 2; ++j) {
        const float s = j ? 1.f : -1.f, h = da_h(da_case(p).i, s * 3.f + 5.f); if (h < 0.62f || h >= 0.84f) continue;
        const float loin = da_W - s * p.x, dz = p.z - (floor(p.z / da_P) + 0.5f) * da_P - 0.38f * loin, y = p.y + 0.62f * loin - 55.f;
        const float fen = smoothstep(150.f, 138.f, abs(dz)) * smoothstep(112.f, 100.f, abs(y)) * smoothstep(3.f, 6.f, abs(fract(dz / 50.f) - 0.5f) * 50.f) * smoothstep(3.f, 6.f, abs(abs(y) - 46.f));
        c += m.alb * float3(0.34f, 0.48f, 0.66f) * 0.62f * fen * saturate(dot(n, normalize(float3(s * 0.75f, 0.62f, -0.30f)))) * step(20.f, loin);
    }
    if (mat == 2 && m.brillant > 0.5f) { // l'eau rend les portes et les fenêtres
        const float k = ((r.x > 0.f ? da_W : -da_W) - p.x) / (abs(r.x) < 1e-3f ? 1e-3f : r.x); const float3 q = p + r * k; const da_Case b = da_case(q);
        if (k > 0.f && q.y < da_H) c += (m.brillant - 0.5f) * (b.type > 1.5f && b.type < 2.5f ? float3(0.060f, 0.085f, 0.110f) * step(abs(b.dz), 150.f) * step(abs(q.y - 55.f), 112.f) : b.type < 0.5f ? float3(0.100f, 0.140f, 0.080f) * step(length(float2(b.dz, q.y - 46.f)), 36.f) : float3(0.f));
    }
    c += m.lueur;
    return mix(brume, c, exp(-max(t - 250.f, 0.f) / mix(2300.f, 1700.f, n4)));
}

// Les obstacles et les cloisons sont capitonnés, comme la cellule.
static float3 da_capiton(float3 p, float3 n, float3 rd, float3 boule, float feu, float n2, float bordure) {
    const float2 q = abs(n.z) > 0.6f ? p.xy : abs(n.x) > 0.6f ? p.zy : p.xz, g = da_rot(q, 0.7853982f) / 66.f, f = fract(g) - 0.5f;
    const float2 a = 1.f - pow(abs(f) * 2.f, float2(3.f)); const float bombe = a.x * a.y, bouton = smoothstep(9.f, 6.f, length(abs(f) - 0.5f) * 66.f);
    const float2 pente = da_rot(-6.f * f * abs(f) * 2.f * a.yx, -0.7853982f) * 0.42f * n2;
    const float3 nn = normalize(abs(n.z) > 0.6f ? n - float3(pente, 0.f) : abs(n.x) > 0.6f ? n - float3(0.f, pente.y, pente.x) : n - float3(pente.x, 0.f, pente.y));
    float3 alb = float3(0.36f, 0.35f, 0.275f) * (0.55f + 0.6f * mc_fbm(q * 0.009f, 3)); alb = mix(alb, float3(0.13f, 0.09f, 0.055f), 0.65f * n2 * smoothstep(0.56f, 0.72f, mc_fbm(q * 0.006f + 9.f, 3)));
    alb *= mix(1.f, 0.35f + 0.65f * smoothstep(0.f, 0.30f, bombe), n2); alb = mix(alb, float3(0.10f, 0.095f, 0.08f), bouton * n2);
    const float3 L = boule - p; const float d2 = dot(L, L); const float3 l = L / sqrt(d2); const float att = feu / (1.f + d2 / 62000.f);
    float3 c = alb * (float3(0.014f, 0.018f, 0.016f) + float3(0.76f, 0.88f, 1.f) * 1.75f * att * (0.85f * saturate(dot(nn, l)) + 0.15f)) + 0.20f * att * pow(saturate(dot(reflect(rd, nn), l)), 22.f);
    return c + float3(0.150f, 0.180f, 0.125f) * bordure;
}

// ── 1. Le couloir (niveaux 1 à 4) ───────────────────────────────────────────
static float4 enferBCouloir(TripVue v, constant TripU& t, float3 g) {
    const float3 point = v.oeil + v.regard * v.distance; const float np = tripNiveau(point, v.oeil.z, t, 150.f).x;
    const float nVis = max(np, tripNiveau(float3(0.f, 0.f, v.oeil.z + 500.f), v.oeil.z, t, 300.f).x), time = t.horloge, feu = t.boule.w > 0.f ? t.lanterne * t.feu.x : 0.f;
    const float3 oeilV = enferV(v.oeil, t), dirV = float3(v.regard.x, -v.regard.y, v.regard.z), bouleV = enferV(t.boule.xyz, t);
    const float tb = dot(bouleV - oeilV, dirV), rb = length(bouleV - oeilV - dirV * tb); const float2 cadre = abs(point.xy - t.vitre.xy);
    if ((t.boule.w > 0.f && rb < t.boule.w * 1.04f && abs(v.distance - tb) < t.boule.w * 1.2f) || (abs(point.z - t.vitre.z) < 12.f && max(cadre.x, cadre.y) < t.vitre.w + 10.f) || enferObjet(point, v.demi, t)) return float4(0.f);
    const bool paroi = v.distance >= tripParoi(v.oeil, v.regard, v.demi) * 0.97f; const float n1 = saturate(nVis), n2 = saturate(nVis - 1.f), n3 = saturate(nVis - 2.f), n4 = smoothstep(3.05f, 3.85f, nVis);
    const float3 ech = float3(da_W / v.demi.x, -da_H / v.demi.y, 1.f), ro = v.oeil * ech + float3(0.f, 0.f, t.chemin), rd = normalize(v.regard * ech), boule = t.boule.xyz * ech + float3(0.f, 0.f, t.chemin);
    float3 c = float3(0.f); float opaque = 0.f, tmaxLieu = v.distance; const float degage = tripDegage(v.oeil, v.regard, t); const bool calme = t.confort > .5f;
    if (n1 > 0.002f) {
        if (!paroi) {
            float3 n = -rd; float bordure = 0.f;
            for (int i = 0; i < 2; ++i) if (t.cloison[i].w >= 0.f && abs(point.z - t.cloison[i].z) < t.baie[i].z + 24.f) {
                n = float3(0.f, 0.f, -1.f); const float2 e = abs(point.xy - t.cloison[i].xy), b = max(t.baie[i].xy, float2(1.f));
                const float o = t.cloison[i].w < 0.5f ? max(e.x - b.x, e.y - b.y) : t.cloison[i].w < 1.5f ? (length(e / b) - 1.f) * min(b.x, b.y) : (e.x / b.x + e.y / b.y - 1.f) * min(b.x, b.y);
                bordure = max(bordure, smoothstep(26.f, 4.f, abs(o)));
            }
            if (n.z > -0.99f) { if (dot(g, g) > 1e-9f) { n = normalize(g) * float3(1.f, -1.f, 1.f); if (dot(n, rd) > 0.f) n = -n; } }
            c = da_capiton(point * ech + float3(0.f, 0.f, t.chemin), n, rd, boule, feu, n2, bordure); c = mix(float3(0.0050f, 0.0078f, 0.0066f), c, exp(-max(v.distance - 250.f, 0.f) / 2300.f));
        } else {
            da_Vie w; w.ouvre = smoothstep(0.05f, 0.95f, n3); w.pousse = smoothstep(0.f, 1.f, n3); w.tord = n4; w.temps = time; w.z0 = ro.z;
            if (calme) w.ouvre = w.tord = 0.f; // Confort : les portes restent fermées, rien ne se tord
            c = da_voir(ro, rd, da_LOIN, w, n2, n3, n4, boule, feu, v.pixel, tmaxLieu);
        }
        // une brume basse, et la poussière dans la lumière de la boule
        const float nappe = n3 * smoothstep(0.02f, -0.30f, rd.y) * smoothstep(200.f, 1100.f, tmaxLieu); c = mix(c, float3(0.020f, 0.027f, 0.024f) * (0.4f + 1.2f * tripNuage(float2(rd.x / max(-rd.y, 0.08f) * 1.3f + time * 0.04f, (ro.z / 700.f) + 0.6f / max(-rd.y, 0.08f)))), 0.42f * nappe * degage);
        c *= n1; opaque = n1;
    }
    // ── La Chose : code repris tel quel depuis Enfer.metal ───────────────────
    const float peau = t.rideau.y > 0.002f ? (t.rideau.x - v.oeil.z) / max(v.regard.z, 0.05f) : 1e5f;
    const float voilee = 1.f - 0.80f * t.rideau.y;
    float tmax = min(v.distance, tmaxLieu);
    if (t.chose > 0.004f && t.loge.z > 0.f && !calme) {
        const bool rate = t.effroi >= 0.f;
        const float ou = t.chose > 0.75f ? 0.75f + 0.25f * pow(saturate((t.chose - 0.75f) * 4.f), rate ? 1.f : 2.2f) : t.chose;
        const float3 axeChose=normalize(t.axeChose.xyz);
        const float3 origineChose=chose_repere(t.oeilChose.xyz,axeChose)+float3(0.f,0.f,t.loge.w);
        const float3 rayonChose=chose_repere(float3(v.regard.x,-v.regard.y,v.regard.z),axeChose);
        const float limiteChose=min(tmax-2.f,t.rideau.y>.9f?peau:1.e5f);
        ChosePose P = chose_pose(ou, 0.f, time, t.niveau,t.loge.xy);
        const float lueur = rate ? smoothstep(0.50f, 0.86f, t.effroi) * (1.f - smoothstep(1.15f, 2.1f, t.effroi)) : 0.f;
        const float3 lampe = rate ? mix(float3(-150.f, -215.f, -130.f), bouleV, feu) : bouleV;
        const float force = max(feu, 1.15f * lueur);
        float tc = -1.f;
        const float visible = t.loge.z * smoothstep(0.01f, 0.06f, t.chose);
        if (force > 0.004f && chose_eclairee(P, lampe)) {
            const ChoseEnveloppe E = chose_enveloppe(P);
            tc = chose_trace(origineChose, rayonChose, limiteChose, P, E);
            if (tc > 0.f) {
                const float3 q = origineChose + rayonChose * tc;
                const float3 n = chose_normale(q, P, tc);
                const ChoseMatiere M = chose_matiere(q, n, P);
                const float om = t.chose < 0.80f ? chose_ombre(q + n * 1.2f * P.echelle, lampe, P, E) : 1.f;
                float a = visible * (tc > peau ? voilee : 1.f);
                if (t.boule.w > 0.f && tb > tc) a *= smoothstep(1.15f, 1.75f, rb / t.boule.w);
                const float montre = mix(0.16f, 1.f, smoothstep(230.f, 45.f, distance(q, P.tete) / P.echelle));
                const float3 k = 4.2f * force * montre * chose_lumiere(q, rayonChose, M, lampe, om);
                c = c * (1.f - a) + k * a;
                opaque = opaque * (1.f - a) + a;
                if (a > 0.5f) tmax = min(tmax, tc);
            }
        }
        const float libre = t.boule.w > 0.f ? smoothstep(1.1f, 1.8f, rb / t.boule.w) : 1.f;
        c += (P.tete.z+t.vitre.z>t.rideau.x?voilee:1.f) * chose_yeux(origineChose, rayonChose, tc > 0.f ? tc : limiteChose-4.5f*P.echelle, v.pixel, P, feu > 0.01f ? bouleV : lampe) *
             visible * libre * (rate ? lueur + 0.12f : 1.f) * (1.f - t.noir);
    }

    c = da_froid(max(c, 0.f)); const float reste = tripAvant(t) > 0 ? 1.f - tripQuitte(point, v.oeil.z, t) : 1.f; // on se pose : seulement là où le nouveau monde est déjà là
    return float4(c, opaque) * reste;
}

// ── 2. Le vol ───────────────────────────────────────────────────────────────
static float3 da_volCouloir(float3 d, float k, float time, float px) { // le couloir tourne sur lui-même, de plus en plus vite
    da_Vie w; w.ouvre = 1.f; w.pousse = 1.f; w.tord = 1.f + 1.2f * k; w.temps = time; const float3 ro = float3(40.f * sin(k * 5.f), -30.f + 60.f * k, 5200.f * k * (0.4f + 0.6f * k)); w.z0 = ro.z;
    float3 rd = d; rd.xy = da_rot(rd.xy, 2.6f * k * k); float tt; const float3 boule = ro + float3(0.f, -70.f, 330.f);
    return da_voir(ro, rd, 4600.f, w, 1.f, 1.f, 1.f, boule, 0.75f, px, tt) * 1.35f * (1.f - smoothstep(0.80f, 1.f, k));
}
static float da_aile(float2 p, float angle, float L, float haut, float bas, float pointe, thread float2& uv) { // une aile : du corps vers la pointe
    p = da_rot(p, -angle); const float s = p.x / L, ss = saturate(s), yh = haut * pow(ss, 0.55f) * (1.f - 0.62f * ss * ss), yb = -bas * sin(3.14159f * pow(ss, pointe)) - 0.03f * L * (1.f - ss);
    uv = float2(s, (p.y - yb) / max(yh - yb, 1e-3f)); return max(max(p.y - yh, yb - p.y), max(-p.x, p.x - L));
}
static float4 da_sphinx(float2 p, float battre, float time, float aa) { // le sphinx tête-de-mort : couleur, opacité
    const float cote = abs(p.x); float2 uv; float4 r = float4(0.f); const float2 a = float2((cote - 0.05f) / battre, p.y);
    float f = da_aile(a - float2(0.f, 0.02f), -0.42f, 0.62f, 0.10f, 0.24f, 0.8f, uv); // l'aile du dessous, ocre à bandes noires
    { float3 c = mix(float3(0.40f, 0.27f, 0.075f), float3(0.045f, 0.030f, 0.020f), max(smoothstep(0.09f, 0.05f, abs(uv.x - 0.62f + 0.10f * uv.y)), smoothstep(0.10f, 0.06f, abs(uv.x - 0.90f + 0.08f * uv.y)))); c *= (0.55f + 0.45f * battre) * (0.75f + 0.5f * tripNuage(uv * float2(30.f, 9.f)));
      const float o = 1.f - smoothstep(-aa, aa, f); r = float4(c, o); }
    f = da_aile(a - float2(0.f, 0.09f), 0.34f, 1.05f, 0.13f, 0.30f, 0.62f, uv);
    { const float onde = tripNuage(float2(uv.x * 5.f, uv.y * 3.f)); float3 c = mix(float3(0.055f, 0.038f, 0.028f), float3(0.27f, 0.205f, 0.135f), smoothstep(0.55f, 0.95f, 0.5f + 0.5f * sin(uv.x * 26.f + 3.f * onde + 2.f * uv.y)) * 0.75f); c = mix(c, float3(0.34f, 0.30f, 0.23f), smoothstep(0.05f, 0.f, abs(uv.x - 0.72f + 0.06f * sin(uv.y * 14.f))) * 0.8f);
      c *= 1.f - 0.45f * smoothstep(0.10f, 0.03f, abs(fract(uv.y * 6.f + 0.4f * uv.x) - 0.5f)) * smoothstep(0.15f, 0.5f, uv.x); c = mix(c, float3(0.62f, 0.55f, 0.36f), smoothstep(0.035f, 0.02f, length((uv - float2(0.45f, 0.62f)) * float2(1.f, 0.30f))));
      c *= (0.50f + 0.50f * battre) * (0.70f + 0.6f * tripNuage(uv * float2(40.f, 12.f))) * smoothstep(-0.06f, 0.05f, uv.y + 0.03f); const float o = 1.f - smoothstep(-aa, aa, f); r = mix(r, float4(c, 1.f), o); }
    const float ab = (length((p - float2(0.f, -0.24f)) / float2(0.105f, 0.36f)) - 1.f) * 0.105f; // l'abdomen annelé
    { const float w = p.y * 26.f; float3 c = mix(float3(0.36f, 0.25f, 0.07f), float3(0.040f, 0.030f, 0.024f), smoothstep(0.35f, 0.65f, 0.5f + 0.5f * sin(w))); c = mix(c, float3(0.09f, 0.10f, 0.12f), smoothstep(0.035f, 0.02f, cote)); c *= 0.35f + 0.65f * sqrt(saturate(1.f - pow(p.x / 0.105f, 2.f))); r = mix(r, float4(c, 1.f), 1.f - smoothstep(-aa, aa, ab)); }
    const float th = (length((p - float2(0.f, 0.12f)) / float2(0.155f, 0.185f)) - 1.f) * 0.155f - 0.012f * tripNuage(p * 60.f); // le thorax en fourrure, et le crâne
    { float3 c = float3(0.075f, 0.055f, 0.040f) * (0.6f + 0.9f * tripNuage(p * float2(70.f, 22.f))); const float2 q = (p - float2(0.f, 0.125f)) / 0.105f; const float ax = abs(q.x);
      const float crane = min((length((q - float2(0.f, 0.18f)) / float2(0.92f, 0.86f)) - 1.f), max(ax - 0.52f, max(q.y - 0.2f, -1.02f - q.y))), orbite = length((float2(ax, q.y) - float2(0.37f, 0.02f)) * float2(1.f, 0.9f)) - 0.235f, nez = max(ax * 1.6f + (q.y + 0.30f) * 0.9f - 0.10f, -0.52f - q.y);
      float3 os = float3(0.60f, 0.52f, 0.36f) * (0.72f + 0.35f * q.y) * (0.8f + 0.4f * tripNuage(q * 5.f)); os *= smoothstep(-0.02f, 0.05f, orbite) * smoothstep(-0.02f, 0.05f, nez); os *= 1.f - 0.8f * smoothstep(-0.62f, -0.70f, q.y) * smoothstep(0.16f, 0.06f, abs(fract(q.x * 3.6f) - 0.5f) * 0.5f);
      c = mix(c, os, 1.f - smoothstep(-0.05f, 0.05f, crane)); r = mix(r, float4(c, 1.f), 1.f - smoothstep(-aa, aa, th)); }
    const float te = length((p - float2(0.f, 0.325f)) / float2(1.f, 0.85f)) - 0.070f; r = mix(r, float4(float3(0.10f, 0.075f, 0.055f) * (0.7f + 0.7f * tripNuage(p * 80.f)), 1.f), 1.f - smoothstep(-aa, aa, te));
    const float yx = length(float2(cote, p.y) - float2(0.052f, 0.345f)) - 0.026f; r = mix(r, float4(float3(0.012f) + 0.5f * smoothstep(0.012f, 0.004f, length(float2(cote, p.y) - float2(0.046f, 0.355f))), 1.f), 1.f - smoothstep(-aa, aa, yx));
    const float an = min(da_seg(float2(cote, p.y), float2(0.03f, 0.38f), float2(0.15f, 0.50f)), da_seg(float2(cote, p.y), float2(0.15f, 0.50f), float2(0.31f, 0.55f + 0.01f * sin(time * 5.f)))) - 0.011f; return mix(r, float4(0.16f, 0.12f, 0.08f, 1.f), 1.f - smoothstep(-aa, aa, an));
}
static float3 da_volFleur(float3 d, float k, float time, float px) { // la trompette des anges s'ouvre et nous avale ; du fond sort un sphinx tête-de-mort
    const float2 q = d.xy / max(d.z, 0.10f); const float z = mix(0.36f, 30.f, k * k * k), r = length(q) / z, a0 = atan2(q.y, q.x), tors = a0 + 0.80f * log(max(r, 0.015f)) + 0.6f * k + 0.05f * time, cinq = cos(5.f * tors);
    const float rim = 0.80f + 0.13f * cinq + 0.26f * pow(saturate(cinq), 12.f), s = r / rim, aa = 0.006f + 2.f * px / z;
    float3 c = float3(0.0050f, 0.0080f, 0.0105f) + float3(0.030f, 0.040f, 0.036f) * pow(tripNuage(q * 1.3f + float2(time * 0.05f, 0.f)), 2.f) * smoothstep(-0.7f, 0.9f, d.y + 0.3f);
    for (int i = 0; i < 7; ++i) { // d'autres trompettes pendent dans le noir
        const float h = da_h(float(i), 3.f), h2 = da_h(float(i), 9.f), ta = 0.20f + 0.16f * h; const float2 e = (q - float2((float(i) - 3.f) * 0.62f + 0.3f * h, 0.95f - 0.35f * h2 - 0.8f * k)) / (ta * (1.f + 2.f * k)); const float y = -e.y;
        if (y > 0.f && y < 1.9f) { const float l = 0.10f + 0.12f * y + 0.52f * pow(y / 1.9f, 5.f), x = abs(e.x) / l; c = mix(c, mix(float3(0.10f, 0.11f, 0.09f), float3(0.24f, 0.22f, 0.24f), y / 1.9f) * (0.35f + 0.5f * (1.f - x * x)) * (0.75f + 0.25f * cos(e.x / l * 7.f)), smoothstep(1.f, 0.90f, x) * smoothstep(1.9f, 1.84f, y) * smoothstep(1.02f, 1.10f, s) * 0.8f); }
    }
    const float grain = tripNuage(float2(tors * 26.f, s * 5.f)); // la fibre du pétale
    float3 p = mix(float3(0.010f, 0.002f, 0.018f), float3(0.27f, 0.11f, 0.35f), smoothstep(0.02f, 0.32f, s)); p = mix(p, float3(0.66f, 0.62f, 0.55f), smoothstep(0.24f, 0.74f, s + 0.16f * (grain - 0.5f))); p = mix(p, float3(0.46f, 0.22f, 0.53f), 0.85f * smoothstep(0.80f, 1.f, s)); p *= 0.72f + 0.50f * grain;
    const float ner = abs(fract(tors * 5.5704f) - 0.5f), fin = abs(fract(tors * 27.852f + 0.35f * sin(s * 11.f)) - 0.5f); p *= 1.f - 0.42f * exp(-pow(ner / 0.07f, 2.f)) * smoothstep(0.08f, 0.35f, s); p *= 1.f - 0.22f * exp(-pow(fin / 0.10f, 2.f)) * smoothstep(0.20f, 0.5f, s); p *= 1.f + 0.40f * exp(-pow((1.f - cinq) / 0.06f, 2.f));
    p *= max(0.05f, 0.40f + 0.44f * sin(5.f * tors + 1.0f) * smoothstep(0.06f, 0.5f, s) + 0.30f * cos(a0 - 2.1f) * min(s, 1.f)); c = mix(c, p, 1.f - smoothstep(1.f - aa, 1.f + aa, s));
    const float eta = 1.f - smoothstep(0.34f, 0.52f, k);
    if (eta > 0.f) for (int i = 0; i < 5; ++i) { // les étamines
        const float a = float(i) * 1.2566f + 0.4f + 0.05f * sin(time * 0.7f + float(i)); const float2 b = float2(cos(a), sin(a)) * (0.27f + 0.03f * sin(float(i) * 2.f)), e = q / z; const float f = da_seg(e, b * 0.12f, b); const float2 w = da_rot(e - b, -a) * float2(1.f, 2.8f); const float an = length(w);
        c = mix(c, float3(0.52f, 0.55f, 0.38f) * (0.20f + 0.65f * saturate(length(e) / 0.30f)), eta * (1.f - smoothstep(0.0050f, 0.0050f + aa, f))); c = mix(c, float3(0.55f, 0.42f, 0.12f) * (0.45f + 0.9f * tripNuage(e * 260.f)) * (0.6f + 0.6f * smoothstep(0.045f, -0.045f, w.y)), eta * (1.f - smoothstep(0.044f, 0.044f + aa, an)));
    }
    c *= 0.86f * smoothstep(0.f, 0.14f, k);
    if (k > 0.30f) {
        const float v = saturate((k - 0.30f) / 0.70f), taille = 0.035f + 4.2f * v * v * v; const float2 m = da_rot((q - float2(0.16f * sin(v * 9.f), 0.10f * sin(v * 7.f + 1.f)) * (1.f - v)) / taille, 0.24f * sin(v * 6.f)); const float battre = 0.62f + 0.36f * sin(time * 11.f);
        if (all(abs(m) < float2(1.25f, 0.75f))) { const float4 b = da_sphinx(m, battre, time, 0.004f + 1.5f * px / taille); c = mix(c, b.rgb * (0.30f + 1.05f * smoothstep(0.f, 0.55f, v)), b.a * smoothstep(0.f, 0.10f, v)); }
    }
    return c * (1.f - smoothstep(0.88f, 1.f, k));
}
static float da_lit(float3 q, float loin) { // un lit de fer, un drap, une forme dessous
    float d = da_boite(q - float3(0.f, 62.f, 0.f), float3(78.f, 11.f, 182.f)) - 6.f; const float ond = 3.f * sin(q.x * 0.10f) * sin(q.z * 0.055f);
    d = mc_smin(d, (length((q - float3(0.f, 74.f, -20.f)) / float3(44.f, 27.f, 150.f)) - 1.f) * 27.f - ond, 14.f); d = mc_smin(d, length(q - float3(0.f, 90.f, 148.f)) - 25.f, 10.f);
    const float3 m = float3(abs(q.x), q.y, abs(q.z)); d = min(d, da_tube(m, float3(80.f, 0.f, 196.f), float3(80.f, 134.f, 196.f), 4.f)); d = min(d, da_tube(m, float3(0.f, 134.f, 196.f), float3(80.f, 134.f, 196.f), 4.f));
    return loin > 1300.f ? d : min(d, max(length(float2(fract(m.x / 27.f + 0.5f) * 27.f - 13.5f, m.z - 196.f)) - 2.2f, max(m.x - 80.f, m.y - 134.f)));
}
static float da_assis(float2 p) { // un homme assis par terre, de dos, la tête dans les mains
    p.x = abs(p.x); float f = length(p / float2(1.f, 1.16f)) - 0.118f; f = min(f, da_seg(p, float2(0.f, -0.10f), float2(0.f, -0.24f)) - 0.056f);
    f = mc_smin(f, (length((p - float2(0.f, -0.54f)) / float2(0.275f, 0.36f)) - 1.f) * 0.275f, 0.05f); f = mc_smin(f, da_seg(p, float2(0.21f, -0.36f), float2(0.345f, -0.15f)) - 0.056f, 0.04f);
    f = mc_smin(f, da_seg(p, float2(0.345f, -0.15f), float2(0.125f, 0.02f)) - 0.040f, 0.02f); return mc_smin(f, (length((p - float2(0.17f, -0.88f)) / float2(0.32f, 0.12f)) - 1.f) * 0.12f, 0.05f);
}
static float da_jourFenetre(float2 q, float ouvre, float aa) { // ce qui passe par la fenêtre : l'arche, moins les barreaux qui s'écartent
    const float f = q.y > 0.35f ? length(q - float2(0.f, 0.35f)) - 1.f : max(abs(q.x) - 1.f, -1.30f - q.y), x = abs(q.x) - 1.15f * ouvre;
    const float b = x < 0.f ? 1.f : min(abs(fract(q.x * 2.5f) - 0.5f) / 2.5f - 0.030f, min(abs(q.y - 0.35f), abs(q.y + 0.50f)) - 0.024f); return (1.f - smoothstep(-aa, aa, f)) * smoothstep(-aa, aa, b);
}
static float3 da_fenetre(float2 e, float z, float ouvre, float time, float px) { // au bout du noir, une fenêtre d'asile et l'aube ; lui, assis dessous
    const float2 q = e / z; const float aa = 0.007f + 1.5f * px / z, f = q.y > 0.35f ? length(q - float2(0.f, 0.35f)) - 1.f : max(abs(q.x) - 1.f, -1.30f - q.y); if (f > 14.f) return float3(0.f);
    const float h = q.y + 0.62f; float3 ciel = mix(float3(0.300f, 0.250f, 0.215f), ENFER_AUBE * 1.05f, smoothstep(0.f, 0.80f, h)) * (0.78f + 0.40f * tripNuage(float2(q.x * 1.3f + time * 0.05f, q.y * 4.5f)));
    const float loin = h - 0.20f * tripNuage(float2(q.x * 2.2f + 3.f, 1.f)) - 0.05f * tripNuage(float2(q.x * 17.f, 5.f)), pres = h + 0.16f - 0.30f * tripNuage(float2(q.x * 1.7f, 7.f)) - 0.09f * tripNuage(float2(q.x * 13.f, 2.f));
    ciel = mix(ciel, float3(0.120f, 0.130f, 0.138f), 0.75f * smoothstep(0.012f, -0.012f, loin)); ciel = mix(ciel, float3(0.045f, 0.052f, 0.055f), 0.90f * smoothstep(0.010f, -0.010f, pres)); // deux rangées d'arbres dans la brume
    const float dedans = 1.f - smoothstep(-aa, aa, f), jour = da_jourFenetre(q, ouvre, aa);
    const float2 g = abs(fract(q * float2(4.2f, 5.6f) + float2(0.f, 0.3f)) - 0.5f); const float embrasure = smoothstep(0.17f, 0.10f, f);
    float3 mur = float3(0.085f, 0.105f, 0.092f) * (0.45f + 0.8f * tripNuage(q * 2.7f)) * (1.f - 0.6f * smoothstep(0.455f, 0.485f, max(g.x, g.y)) * (1.f - embrasure)); mur = mix(mur, float3(0.150f, 0.160f, 0.155f) * (0.35f + 0.65f * smoothstep(-0.9f, 0.6f, -q.y)), embrasure); mur *= exp(-max(f, 0.f) * 1.25f) * 0.75f;
    const float ex = (fract(q.x * 2.5f) - 0.5f) / 2.5f / 0.030f; const float3 fer = float3(0.012f, 0.014f, 0.014f) + ENFER_AUBE * 0.40f * pow(saturate(abs(ex)), 4.f); // le barreau rond, frisé de jour
    float3 c = mix(mur, mix(fer, ciel, jour), dedans); float rai = 0.f; for (int i = 1; i <= 7; ++i) rai += da_jourFenetre(mix(q, float2(0.f, 0.9f), 0.085f * float(i)), ouvre, 0.03f); // les rais de lumière dans la poussière
    c += ENFER_AUBE * 0.045f * rai * exp(-max(f, 0.f) * 0.55f) * (0.75f + 0.5f * tripNuage(q * 1.5f + float2(time * 0.10f, -time * 0.06f)));
    if (q.y < -2.05f) { const float y = -2.05f - q.y, w = 1.f + 0.55f * y; c = float3(0.018f, 0.022f, 0.020f) * exp(-y * 0.9f) + ENFER_AUBE * 0.50f * exp(-y * 0.75f) * smoothstep(1.08f, 0.96f, abs(q.x) / w) * smoothstep(0.02f, 0.05f, abs(fract(q.x / w * 2.5f) - 0.5f) / 2.5f); }
    const float a = da_assis(q - float2(0.f, -1.20f)); c = mix(c, float3(0.010f, 0.012f, 0.012f) + ENFER_AUBE * 0.55f * smoothstep(-0.045f, 0.f, a) * smoothstep(-0.55f, 0.10f, q.y + 1.20f), 1.f - smoothstep(-aa, aa, a));
    return c;
}
static float3 da_volPupille(float3 d, float k, float time, float px) { // un œil au-dessus d'une mer de lits ; la pupille gagne tout
    const float R = mix(0.40f, 2.6f, k * k * k), ouvert = smoothstep(0.f, 0.20f, k); const float2 q = d.xy / max(d.z, 0.12f) - float2(0.05f * sin(time * 0.35f), 0.36f * (1.f - smoothstep(0.35f, 1.f, k))); const float r = length(q), a = atan2(q.y, q.x);
    const float pup = R * mix(0.42f, 1.02f, smoothstep(0.12f, 0.80f, k)), lid = R * 1.24f * ouvert * sqrt(max(0.f, 1.f - pow(q.x / (R * 2.2f), 2.f))) * (q.y > 0.f ? 1.f : 0.80f) - abs(q.y);
    float3 c = float3(0.0055f, 0.0080f, 0.0072f) * (1.f + 1.5f * exp(-r * 1.6f));
    if (lid > -0.03f) {
        float3 o = float3(0.40f, 0.39f, 0.30f) * (1.f - 0.30f * r / R); const float v1 = tripNuage(q / R * 3.6f + 5.f); o = mix(o, float3(0.30f, 0.06f, 0.05f), 0.60f * exp(-pow((v1 - 0.5f) / 0.016f, 2.f)) * smoothstep(1.0f, 1.7f, r / R));
        const float f = tripNuage(float2(a * 13.f, r / R * 2.6f)), f2 = tripNuage(float2(a * 34.f + 9.f, r / R * 1.2f)); float3 iris = mix(float3(0.60f, 0.54f, 0.07f), float3(0.09f, 0.19f, 0.045f), saturate(0.55f * f + 0.75f * f2)); iris *= 0.35f + 0.9f * smoothstep(1.f, 0.72f, r / R);
        o = mix(o, iris, 1.f - smoothstep(R * 0.985f, R * 1.01f, r)); o *= smoothstep(pup * 0.97f, pup * 1.04f, r);
        float2 w = (q - float2(-0.34f, 0.34f) * R) / (R * 0.16f); w += float2(0.16f, -0.16f) * w.yx * w.yx; // une fenêtre, dans son reflet
        o += float3(0.42f, 0.50f, 0.56f) * smoothstep(1.f, 0.80f, max(abs(w.x), abs(w.y) * 0.8f)) * smoothstep(0.05f, 0.14f, abs(w.x)) * smoothstep(0.05f, 0.14f, abs(w.y - 0.15f)) * (1.f - smoothstep(0.30f, 0.55f, k));
        o *= smoothstep(-0.02f * R, 0.30f * R, lid) * 0.75f; c = mix(c, o, smoothstep(-0.012f, 0.012f, lid));
    }
    const float reste = 1.f - smoothstep(0.62f, 0.88f, k);
    if (d.y < 0.16f && reste > 0.01f) {
        const float3 ro = float3(0.f, 120.f + 160.f * k, 900.f * k + 60.f * time); float t = 40.f; bool ok = false; float3 p = ro; float3 id = float3(0.f);
        for (int i = 0; i < 64 && t < 5200.f; ++i) {
            p = ro + d * t; id.xz = round(p.xz / float2(330.f, 560.f)); const float h = da_h(id.x, id.z); float3 e = p - float3(id.x * 330.f, -210.f + 42.f * sin(time * 0.5f + h * 9.f) + 110.f * k * h, id.z * 560.f); e.xy = da_rot(e.xy, 0.12f * sin(time * 0.4f + h * 20.f));
            const float bord = min(165.f - abs(p.x - id.x * 330.f), 280.f - abs(p.z - id.z * 560.f)) + 6.f, m = min(h < 0.10f ? 120.f : da_lit(e, t), max(bord, 14.f + 0.004f * t)); if (m < 0.5f + 0.0012f * t) { ok = true; break; } t += m * 0.86f;
        }
        if (ok) {
            const float2 e = float2(1.f, -1.f) * (0.8f + 0.001f * t); const float h = da_h(id.x, id.z); const float3 b = float3(id.x * 330.f, -210.f + 42.f * sin(time * 0.5f + h * 9.f) + 110.f * k * h, id.z * 560.f); float3 g = p - b; g.xy = da_rot(g.xy, 0.12f * sin(time * 0.4f + h * 20.f));
            const float3 n = normalize(e.xyy * da_lit(g + e.xyy, t) + e.yyx * da_lit(g + e.yyx, t) + e.yxy * da_lit(g + e.yxy, t) + e.xxx * da_lit(g + e.xxx, t)); const bool fer = abs(g.z) > 189.f || g.y < 44.f;
            const float3 l = normalize(float3(-0.10f, 0.80f, 0.60f)); float3 s = (fer ? float3(0.05f) : float3(0.46f, 0.47f, 0.39f)) * (0.05f + 0.75f * saturate(dot(n, l)) + 0.25f * saturate(dot(n, float3(0.f, 0.2f, 1.f)))); s += fer ? 0.18f * pow(saturate(dot(reflect(d, n), l)), 16.f) : 0.f;
            c = mix(c, mix(float3(0.0055f, 0.0080f, 0.0072f), s * 0.55f, exp(-t / 1700.f)), reste);
        }
    }
    c *= smoothstep(0.f, 0.10f, k) * (1.f - smoothstep(0.84f, 1.f, k)); const float v = saturate((k - 0.50f) / 0.50f);
    return k > 0.50f ? c + da_fenetre(q, mix(0.012f, 0.17f, v * v), 0.f, time, px) * smoothstep(0.f, 0.25f, v) : c;
}
static float3 da_aube(float3 d, float time) { // dehors : la brume du matin, une rangée d'arbres, le bruit qui retombe
    const float2 q = d.xy / max(d.z, 0.20f); const float h = q.y + 0.10f; const float3 haut = ENFER_AUBE * (0.62f + 0.15f * d.y);
    float3 c = mix(float3(0.330f, 0.275f, 0.235f), haut, smoothstep(-0.05f, 0.55f, h)) * (0.90f + 0.20f * tripNuage(float2(q.x * 0.9f + time * 0.03f, q.y * 3.2f)));
    const float loin = h - 0.10f * tripNuage(float2(q.x * 2.1f + 3.f, 1.f)) - 0.030f * tripNuage(float2(q.x * 14.f, 5.f)), pres = h + 0.10f - 0.17f * tripNuage(float2(q.x * 1.6f, 7.f)) - 0.060f * tripNuage(float2(q.x * 11.f, 2.f));
    c = mix(c, haut * 0.62f, 0.55f * smoothstep(0.016f, -0.016f, loin)); c = mix(c, haut * 0.30f, 0.70f * smoothstep(0.014f, -0.014f, pres));
    return mix(c, haut * 0.80f, saturate(0.75f * smoothstep(-0.10f, -0.55f, h) + 0.45f * tripNuage(float2(q.x * 1.1f - time * 0.05f, h * 4.f)) * smoothstep(0.10f, -0.20f, h))); // la brume monte du sol
}
static float3 da_volFenetre(float3 d, float k, float time, float px) { // les barreaux s'écartent, on passe dehors, vers les arbres
    const float z = mix(0.17f, 7.5f, k * k * k);
    return mix(da_fenetre(d.xy / max(d.z, 0.15f) + float2(0.f, -0.50f * z * smoothstep(0.10f, 0.62f, k)), z, smoothstep(0.42f, 0.86f, k), time, px), da_aube(d, time), smoothstep(0.74f, 0.94f, k));
}
static float3 da_vol(float3 d, float u, float time, float px) { // quatre actes ; entre deux, le noir
    if (u < 0.26f) return da_volCouloir(d, u / 0.26f, time, px);
    if (u < 0.52f) return da_volFleur(d, (u - 0.26f) / 0.26f, time, px);
    if (u < 0.80f) return da_volPupille(d, (u - 0.52f) / 0.28f, time, px);
    return da_volFenetre(d, (u - 0.80f) / 0.20f, time, px);
}
static float4 enferBVol(TripVue v, constant TripU& t) {
    const float3 point = v.oeil + v.regard * v.distance; const bool pose = t.phase < 1.5f && tripAvant(t) == 3;
    float a = pose ? tripQuitte(point, v.oeil.z, t) : max(smoothstep(4.55f, 5.f, tripNiveau(point, v.oeil.z, t, 150.f).x), astralLointain(v.distance) * smoothstep(0.f, 0.05f, t.envol));
    if (!pose) { a = max(a, smoothstep(0.055f, 0.125f, t.envol)); if (t.phase > 2.5f) a = 1.f - smoothstep(0.10f, 0.34f, t.retour); }
    const float3 vb = t.boule.xyz - v.oeil; const float le = dot(vb, v.regard);
    if (t.boule.w > 0.f && le > 0.f && length(vb - v.regard * le) < t.boule.w * 1.1f && v.distance < le + t.boule.w) return float4(0.f);
    if (abs(point.z - t.vitre.z) < 14.f && all(abs(point.xy - t.vitre.xy) < t.vitre.w + 14.f)) a *= 1.f - t.baie[0].w;
    else if (t.phase > 1.5f && t.phase < 2.5f && t.envol > 0.18f && point.z > v.oeil.z + 30.f && point.z < t.vitre.z + 2750.f && all(abs(point.xy) < v.demi - 8.f)) { // l'objet qui vient reste devant
        bool decor = false;
        for (int i = 0; i < 2; ++i) if (t.cloison[i].w > -0.5f && point.z >= t.cloison[i].z - 4.f && point.z <= t.cloison[i].z + t.baie[i].z + 4.f) decor = true;
        for (int i = 0; i < int(t.choc.w); ++i) if (all(abs(point - t.solides[i][0].xyz) < t.solides[i][1].xyz)) decor = true;
        if (!decor) return float4(0.f);
    }
    if (a <= 0.002f) return float4(0.f);
    const float3 d = float3(v.regard.x, -v.regard.y, v.regard.z); const float aube = t.phase > 2.5f || pose ? saturate(t.retour / 0.30f) : 0.f;
    const float3 c = da_froid(max(mix(aube < 0.999f ? da_vol(d, saturate(t.envol), t.horloge, v.pixel) : float3(0.f), aube > 0.001f ? da_aube(d, t.horloge) : float3(0.f), aube), 0.f));
    return float4(c * a, a);
}
