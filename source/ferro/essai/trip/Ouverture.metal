// Ouverture.metal : où il est vraiment. Cinq endroits, de nuit quand il part et au petit jour quand la nuit est gagnée.
// Ajouté après Voile.metal ; chaque endroit a ses programmes (Lieux.hpp : Scene0, Matin0), où le compilateur n'a gardé que lui.
//   ouvertureFige  : une fois par image, ce qui est le même partout : son squelette, l'œil, les lampes ;
//   ouvertureCube* : le lieu (une fois) et lui (à chaque image) rangés en petits cubes de distances, pour les ombres ;
//   ouvertureLoin  : à demi-définition, la distance de ce qu'on voit, ses deux ombres et ce que les creux cachent du ciel ;
//   ouvertureImage : en pleine définition, reprend cette distance, l'affine, et peint. Les bords sont peints trois fois.
// Repère : le sien. cm, y vers le haut, il est assis en (0, 0) et regarde vers +z ; l'œil est devant lui, à sa gauche (+x, +z).
constant int kScene [[function_constant(27)]];   // 0 sa chambre, 1 la forêt, 2 la plage, 3 le cercle de bougies, 4 la salle de bains
constant bool kMatin [[function_constant(28)]];
constant int ovScene = is_function_constant_defined(kScene) ? kScene : 0;
constant bool ovMatin = is_function_constant_defined(kMatin) && kMatin;
constant float ov_tau = 6.2831853f;

// ── Outils. ──
static float ov_h(float2 p) { return astS_sH(int3(int2(floor(p)), 57)); }
static float ov_n2(float2 p) { return astS_sBruit2(p); }
static float ov_n3(float3 p) { return astS_sBruit(p); }
static float ov_fbm(float2 p) { float s = 0.f, a = 0.5f; for (int i = 0; i < 4; ++i) { s += a * astS_sBruit2(p); p = float2x2(1.62f, 1.18f, -1.18f, 1.62f) * p + 7.3f; a *= 0.5f; } return s; }
static float ov_boite(float3 p, float3 b, float r) { const float3 q = abs(p) - b + r; return length(max(q, 0.f)) + min(max(q.x, max(q.y, q.z)), 0.f) - r; }
static float ov_cyl(float3 p, float r, float h) { const float2 q = float2(length(p.xz) - r, abs(p.y - h) - h); return length(max(q, 0.f)) + min(max(q.x, q.y), 0.f); } // posé en y = 0, haut de 2 h
static float2 ov_rot(float2 v, float a) { const float c = cos(a), s = sin(a); return float2(c * v.x - s * v.y, s * v.x + c * v.y); }
static float2 ov_os(float3 p, float3 a, float3 b, float ra, float rb) { const float3 pa = p - a, ba = b - a; const float h = saturate(dot(pa, ba) / dot(ba, ba)); return float2(length(pa - ba * h) - mix(ra, rb, h), h); }
static float ov_min(float a, float b, float k) { return astS_sMin(a, b, k); }
static void ov_union(thread float& d, thread int& m, float e, int me) { if (e < d) { d = e; m = me; } }

// ── Le film : ce qui est encore vrai, ce qui ne l'est plus. ──
struct OvFilm {
    float q, temps, geste; // place dans l'ouverture ; secondes ; secondes de l'ancien film, pour que le cri tombe toujours à la même image
    float effet;           // 0..1 : ce qu'il a pris commence à agir sur la pièce
    float onde;            // cm autour de son cœur : dedans, il n'est plus que lumière
    float part;            // 0..1 : la pièce s'en va
    float montre;          // 0..1 : la lumière du départ
    float couleurs;        // 0..1 : la part de son encre qui a pris des couleurs, avec le carnet
    float4 champs[169]; // les touffes de champignons : place, taille, hasard
    float4 bougies[11];    // le cercle : place, et hauteur en y
};
constant int ovNbBougies = 11;
// xz : place, y : hauteur. Le cercle s'ouvre vers l'œil.
static float3 ov_bougie(int i) { const float a = 1.62f + (float(i) + 0.5f) / float(ovNbBougies) * 5.05f, g = ov_h(float2(float(i), 3.f)); return float3((96.f + 9.f * sin(float(i) * 2.4f)) * cos(a), 7.f + 15.f * g, 12.f + (96.f + 9.f * sin(float(i) * 2.4f)) * sin(a)); }
static OvFilm ov_film(constant TripU& t) {
    OvFilm f; f.q = saturate(t.sortie); f.temps = t.horloge; f.couleurs = t.rencontre.z; const float T = f.temps;
    for (int i = 0; i < 11; ++i) { const float n = float(i);
        if (ovScene == 1) { const float g = ov_h(float2(n, 88.f)); f.bougies[i] = float4(150.f * sin(T * 0.13f + 7.f * g) - 40.f, 34.f + 46.f * g + 14.f * sin(T * 0.4f + 20.f * g), -70.f + 110.f * cos(T * 0.10f + 11.f * g), ovMatin ? 0.f : smoothstep(0.1f, 0.9f, 0.5f + 0.5f * sin(T * 1.3f + 40.f * g))); } // les lucioles
        else if (ovScene == 2) { const float g = ov_h(float2(n, 71.f)), u = fract(T * (0.22f + 0.16f * g) + g * 7.f); f.bougies[i] = float4(float3(-84.f, 3.f, 58.f) + float3(20.f * (g - 0.5f) + 16.f * sin(u * 5.f + g * 30.f) * u, 14.f + 150.f * u, 20.f * (fract(g * 13.f) - 0.5f)), ovMatin ? 0.f : (1.f - u) * smoothstep(0.f, 0.08f, u)); } // les étincelles
        else f.bougies[i] = float4(ov_bougie(i), 0.f); }
    f.geste = f.q * 4.f;
    f.effet = ovMatin ? 0.f : astS_sPas(0.10f, 0.36f, f.q); if (ovScene == 1) for (int i = 0; i < 169; ++i) { // ils poussent avec lui
        const float2 z = float2(37.f, 41.f), id = float2(float(i % 13), float(i / 13)) - 6.f; const float g = ov_h(id * 1.31f + 11.f), rr = length(id * z - float2(0.f, 6.f)); f.champs[i] = float4((id + 0.62f * (float2(ov_h(id + 3.f), ov_h(id + 7.f)) - 0.5f)) * z, g < 0.46f || rr < 40.f || rr > 205.f ? 0.f : (0.80f + 1.25f * (g - 0.46f)) * (1.f + 0.55f * f.effet * ov_h(id + 19.f)), g); }
    f.onde = ovMatin ? -60.f : mix(-34.f, 190.f, astS_sPas(0.300f, 0.510f, f.q));
    f.part = ovMatin ? 0.f : astS_sPas(0.385f, 0.640f, f.q); f.montre = ovMatin ? 1.f : astS_sPas(0.f, 0.085f, f.q);
    return f;
}
// L'œil : il s'approche de lui par le côté ; à partir du cri, c'est la vue d'Astral.metal, qui le quitte par le haut.
constant float2 ovRecul[5] = {float2(196.f, 300.f), float2(205.f, 330.f), float2(205.f, 330.f), float2(158.f, 226.f), float2(200.f, 292.f)}; // jusqu'où l'on s'éloigne de lui, au matin
static astS_SortieVue ov_vue(thread const OvFilm& f, float fin, float focale) {
    if (ovMatin) { // au matin on est avec lui, puis on s'éloigne doucement
        const float u = smoothstep(0.f, 0.62f, fin), l = 0.5f - 0.5f * cos(min(fin, 1.f) * 3.1416f);
        astS_SortieVue v = astS_sVue(float3(0.f), mix(0.52f, 0.30f, l), mix(-0.13f, -0.12f, u), 0.f, focale);
        v.oeil = astS_sVersMonde(float3(0.f, mix(56.f, 70.f, u), mix(6.f, 0.f, u))) - v.avant * mix(ovRecul[ovScene].x, ovRecul[ovScene].y, u); return v;
    }
    astS_SortieVue v = astS_sortieOuvertureVue(max(f.q, 0.30f), f.temps, focale, 0.f);
    if (f.q >= 0.30f) return v;
    const float u = 1.f - pow(1.f - f.q / 0.30f, 1.6f), w = smoothstep(0.f, 1.f, u);
    v = astS_sVue(float3(0.f), mix(0.60f, 0.20f, w), mix(-0.10f, -0.21f, w), mix(-0.015f, 0.05f, w), focale);
    v.oeil = astS_sVersMonde(mix(float3(-6.f, 66.f, -4.f), float3(0.f, 41.f, 4.f), w)) - v.avant * mix(292.f, 134.f, w);
    return v;
}

// ── Lui. Matières : 0 peau, 1 haut, 4 pantalon. ──
constant bool ovNu = ovScene == 2 || ovScene == 3, ovCourt = ovScene == 2; // torse nu ; le jean coupé au genou

constant float3 ovHaut[5] = {float3(0.47f, 0.30f, 0.085f), float3(0.170f, 0.270f, 0.200f), float3(0.50f, 0.47f, 0.40f), float3(0.50f, 0.45f, 0.36f), float3(0.36f, 0.38f, 0.37f)};
constant float3 ovBas[5] = {float3(0.105f, 0.138f, 0.190f), float3(0.225f, 0.190f, 0.140f), float3(0.105f, 0.150f, 0.215f), float3(0.27f, 0.225f, 0.165f), float3(0.105f, 0.112f, 0.120f)};

// Au matin : le dos se redresse, les avant-bras sur les genoux, la tête levée vers le jour.
static astS_Squelette ov_squelette(thread const OvFilm& f, float fin) {
    if (!ovMatin) return astS_sSquelette(f.temps, f.geste);
    astS_Squelette k; const float s = 0.5f + 0.5f * sin(f.temps * 1.55f), leve = smoothstep(0.02f, 0.22f, fin), bal = 0.012f * sin(f.temps * 0.7f);
    k.cri = 0.f; k.secoue = 0.f; k.souffle = s; k.batt = astS_sortieCoeur(f.temps, 62.f); k.trembleDoigt = 0.f;
    k.bassin = float3(0.f, 10.f, -9.f); k.lombe = k.bassin + astS_sPenche(15.f, -0.24f + bal); k.thorax = k.lombe + astS_sPenche(15.5f, mix(0.12f, 0.03f, leve) + bal);
    k.hautDos = k.thorax + astS_sPenche(13.5f + 0.6f * s, mix(0.52f, 0.30f, leve) + bal); k.baseCou = k.hautDos + astS_sPenche(5.0f, mix(0.70f, 0.34f, leve)); k.tete = k.baseCou + astS_sPenche(15.4f, mix(0.80f, 0.26f, leve));
    k.coeur = mix(k.thorax, k.hautDos, 0.35f) + float3(0.f, 0.f, 5.f);
    const float hausse = -1.6f + 0.6f * s; k.epauleG = k.hautDos + float3(16.6f, hausse, 2.6f); k.epauleD = k.hautDos + float3(-16.6f, hausse, 2.6f);
    const float pi = mix(0.80f, -0.08f, leve), la = mix(0.f, -0.30f, leve) + 0.05f * sin(f.temps * 0.31f), cp = cos(pi), sp = sin(pi), cy = cos(la), sy = sin(la);
    k.hdA = float3(sy * cp, -sp, cy * cp); k.hdD = float3(cy, 0.f, -sy); k.hdH = float3(sy * sp, cp, cy * sp);
    k.hancheG = k.bassin + float3(8.8f, 0.f, 3.f); k.hancheD = k.bassin + float3(-8.8f, 0.f, 3.f); k.chevilleG = float3(13.f, 7.4f, 30.f); k.chevilleD = float3(-12.f, 7.4f, 27.f);
    k.genouG = astS_sIK(k.hancheG, k.chevilleG, 43.f, 41.5f, float3(20.f, 90.f, 22.f)); k.genouD = astS_sIK(k.hancheD, k.chevilleD, 43.f, 41.5f, float3(-19.f, 90.f, 20.f));
    k.poignetG = k.genouG + float3(-7.f, 4.6f, 13.f); k.poignetD = k.genouD + float3(8.f, 4.4f, 12.f);
    k.coudeG = astS_sIK(k.epauleG, k.poignetG, 28.5f, 25.5f, k.genouG + float3(16.f, -14.f, -14.f)); k.coudeD = astS_sIK(k.epauleD, k.poignetD, 28.5f, 25.5f, k.genouD + float3(-16.f, -14.f, -14.f));
    return k;
}
// Une main au repos, qui pend au bout de l'avant-bras. l : le sens de l'avant-bras.
static float ov_mainLache(float3 p, float3 w, float3 l, float cote) {
    float3 r = p - w; if (length(r) > 24.f) return length(r) - 20.f;
    const float3 z = normalize(l), x = normalize(cross(float3(0.f, 1.f, 0.f), z)) * cote, y = cross(z, x) * cote; r = float3(dot(r, x), dot(r, y), dot(r, z));
    r.yz = ov_rot(r.yz, -0.62f); // le poignet cassé, la main tombe
    float d = ov_boite(r - float3(0.2f, -0.3f, 5.4f), float3(3.7f, 1.25f, 4.4f), 1.2f); d = astS_sMin(d, astS_sCone(r, float3(0.f, 0.f, -1.f), float3(0.f, -0.1f, 3.f), 2.4f, 2.5f), 2.f);
    for (int i = 0; i < 4; ++i) {
        const float a = (float(i) - 1.5f) * 1.86f, lg = i == 1 ? 1.08f : i == 3 ? 0.80f : 1.f, c = 0.24f + 0.08f * float(i), c2 = c + 0.48f + 0.05f * float(i), c3 = c2 + 0.34f; float3 o = float3(a, -0.3f, 9.4f), g = o + float3(0.10f * a, -sin(c), cos(c)) * 3.9f * lg, h = g + float3(0.04f * a, -sin(c2), cos(c2)) * 2.7f * lg, e = h + float3(0.f, -sin(c3), cos(c3)) * 2.1f * lg;
        d = astS_sMin(d, min(astS_sCone(r, o, g, 0.98f, 0.88f), min(astS_sCone(r, g, h, 0.90f, 0.80f), astS_sCone(r, h, e, 0.80f, 0.62f))), 0.62f);
    }
    const float3 t0 = float3(-3.f, -0.4f, 3.2f), t1 = float3(-5.2f, -1.4f, 6.4f), t2 = float3(-5.f, -2.4f, 9.4f); return astS_sMin(d, min(astS_sCone(r, t0, t1, 1.35f, 1.05f), astS_sCone(r, t1, t2, 1.f, 0.72f)), 1.f);
}
// Un pied nu. x : distance, y : 1 sur un ongle.
static float2 ov_pied(float3 p, float3 c, float cap, float cote) {
    float3 f = p - float3(c.x, 0.f, c.z); f.xz = ov_rot(f.xz, -cap); f.x *= cote; if (length(f - float3(0.f, 5.f, 5.f)) > 24.f) return float2(length(f - float3(0.f, 5.f, 5.f)) - 20.f, 0.f);
    float d = astS_sCone(f, float3(0.f, 14.f, -0.8f), float3(0.f, 7.f, -0.8f), 4.0f, 3.8f);
    d = astS_sMin(d, astS_sEll(f - float3(-0.1f, 3.2f, -4.2f), float3(3.6f, 3.5f, 4.2f)), 2.6f);
    d = astS_sMin(d, astS_sCone(f, float3(0.f, 6.8f, 0.2f), float3(0.9f, 3.1f, 10.4f), 3.6f, 2.8f), 3.0f);
    d = astS_sMin(d, astS_sCone(f, float3(-2.0f, 2.3f, -1.f), float3(-2.8f, 2.0f, 9.8f), 2.3f, 2.0f), 2.2f);
    d = astS_sMin(d, astS_sCone(f, float3(2.4f, 2.4f, 10.8f), float3(-3.2f, 2.0f, 9.2f), 2.5f, 2.0f), 1.8f);
    d = astS_sMin(d, astS_sCone(f, float3(0.f, 2.3f, -3.5f), float3(0.f, 2.3f, 11.5f), 2.4f, 2.2f), 2.4f);
    d = astS_sMin(d, min(length(f - float3(3.6f, 7.8f, -0.4f)), length(f - float3(-3.6f, 7.0f, -1.0f))) - 1.35f, 1.5f);
    float o = 1e3f, ongle = 0.f;
    for (int i = 0; i < 5; ++i) {
        const float u = float(i);
        const float x = 3.9f - 2.42f * u + 0.095f * u * u;
        const float z = 12.2f - 0.55f * u - 0.14f * u * u;
        const float l = i == 0 ? 5.2f : 4.4f - 0.32f * u;
        const float ra = i == 0 ? 1.47f : 1.17f - 0.092f * u;
        const float3 a = float3(x, ra + 0.85f, z - 2.0f);
        const float3 b = float3(x + 0.10f * (2.f - u), ra + (i == 0 ? 0.15f : 0.65f), z + l * 0.52f);
        const float3 e = float3(x + 0.16f * (2.f - u), ra * 0.95f, z + l);
        const float g = min(min(astS_sCone(f, a, b, ra * 1.08f, ra * 0.98f), astS_sCone(f, b, e, ra * 0.98f, ra * 0.90f)), length(f - b) - ra * 0.98f);
        if (g < o) {
            o = g;
            const float3 q = (f - e - float3(0.f, ra * 0.62f, 0.05f)) / float3(ra * 0.62f, ra * 0.55f, ra * 0.72f);
            ongle = smoothstep(1.12f, 0.86f, length(q));
        }
    }
    d = astS_sMin(d, o, 0.45f);
    return float2(max(d, 0.02f - p.y), ongle);
}
static float2 ov_jambe(float3 p, float3 h, float3 g, float3 c) {
    const float2 a = ov_os(p, h, g, 9.4f, 5.8f), b = ov_os(p, g, c, 5.9f, 5.5f);
    const float3 l = normalize(c - g), u = normalize(h - g);
    const float s = dot(p - g, l);
    const float ourlet = ovCourt ? 13.f : 36.f;
    // Tension au genou, volume du quadriceps et couture latérale.
    const float da = a.x - 0.55f * exp(-pow(abs((a.y - 0.38f) / 0.34f), 2.f)) - 0.35f * exp(-pow(a.y / 0.25f, 2.f)) + 0.30f * smoothstep(0.78f, 1.f, a.y);
    float jb = b.x - 0.45f * exp(-pow(abs((b.y - 0.30f) / 0.30f), 2.f)) - 0.8f * exp(-(s - 13.f) * (s - 13.f) / 90.f) - (ovCourt ? 0.9f : 0.f);
    jb = min(max(jb, s - ourlet + 5.f), astS_sMax(abs(jb + 0.30f) - 0.50f, s - ourlet, 0.7f));
    float3 bis = u + l;
    bis = length(bis) > 0.25f ? -normalize(bis) : float3(0.f, 0.f, 1.f);
    const float3 tr = normalize(l - u);
    const float3 q = p - g - bis * 1.9f;
    float d = astS_sMin(da, jb, 2.4f);
    d = astS_sMin(d, ov_boite(float3(dot(q, cross(bis, tr)), dot(q, tr), dot(q, bis)), float3(5.7f, 5.3f, 4.3f), 2.7f), 2.6f);
    d = astS_sMin(d, astS_sEll(q - bis * 1.2f, float3(4.6f, 4.2f, 3.2f)), 2.2f);
    const float proche = 1.f - smoothstep(1.2f, 3.5f, min(da, jb));
    if (proche > 0.001f) {
        const float3 axe = da < jb ? normalize(g - h) : l;
        const float3 org = da < jb ? h : g;
        const float t = da < jb ? a.y : b.y;
        const float3 rad = (p - org) - axe * dot(p - org, axe);
        float3 fwd = cross(float3(1.f, 0.f, 0.f), axe);
        fwd = length(fwd) > 0.2f ? normalize(fwd) : float3(0.f, 0.f, 1.f);
        const float3 side = cross(axe, fwd);
        const float ang = atan2(dot(rad, side), dot(rad, fwd)+.0001f);
        const float creux = pow(max(0.f, 1.f - abs(sin(1.5f * ang + 2.2f * t))), 2.f);
        const float zone = min(exp(-pow(abs((t - 1.f) / 0.18f), 2.f)) + exp(-pow(abs((t - 0.15f) / 0.22f), 2.f)) + 0.35f * exp(-pow(abs((t - 0.85f) / 0.15f), 2.f)), 1.2f);
        const float bande = pow(max(0.f, sin(6.28318f * 2.f * t + 0.8f * sin(2.f * ang))), 8.f);
        const float rl = length(rad);
        const float3 rn = rl > 0.001f ? rad / rl : fwd;
        const float couture = exp(-pow((dot(rn, fwd) + 1.f) / 0.16f, 2.f)) + 0.7f * exp(-pow((dot(rn, side) - 1.f) / 0.16f, 2.f));
        d -= proche * (0.16f * creux * zone + 0.10f * bande + 0.09f * couture);
    }
    return float2(d, da < jb ? a.y : 1.f + b.y);
}
static float ov_mollet(float3 p, float3 h, float3 g, float3 c) {
    const float3 l = normalize(c - g);
    float3 ar = 0.5f * (h + c) - g;
    ar = length(ar) > 0.5f ? normalize(ar) : float3(0.f, 0.f, -1.f);
    const float3 cr = cross(l, ar);
    const float3 side = length(cr) > 0.3f ? normalize(cr) : float3(1.f, 0.f, 0.f);
    float d = astS_sCone(p, g, c, 4.3f, 3.1f);
    d = astS_sMin(d, astS_sCone(p, g + l * 6.f + ar * 2.1f, g + l * 21.f + ar * 1.1f, 3.7f, 2.9f), 2.2f);
    d = astS_sMin(d, astS_sCone(p, g + l * 7.f + ar * 2.4f + side * 1.8f, g + l * 19.f + ar * 1.4f + side * 1.2f, 3.3f, 2.6f), 1.6f);
    d = astS_sMin(d, astS_sCone(p, g + l * 7.f + ar * 2.4f - side * 1.8f, g + l * 19.f + ar * 1.4f - side * 1.2f, 3.3f, 2.6f), 1.6f);
    d = astS_sMin(d, astS_sCone(p, g + l * 28.f + ar * 2.7f, c + ar * 2.5f, 1.15f, 0.95f), 1.4f);
    return astS_sMin(d, length(p - c - ar * 0.7f) - 2.7f, 1.6f);
}
static float ov_bras(float3 p, float3 e, float3 c, float3 w) {
    const float3 l = normalize(w - c), b = normalize(c - e);
    float3 pli = 0.5f * (e + w) - c;
    pli = length(pli) > 0.5f ? normalize(pli) : float3(0.f, 0.f, 1.f);
    const float3 cr = cross(b, pli);
    const float3 side = length(cr) > 0.3f ? normalize(cr) : float3(1.f, 0.f, 0.f);
    float a = astS_sCone(p, e, c, 3.9f, 3.0f);
    a = astS_sMin(a, astS_sCone(p, e + b * 8.f + pli * 1.9f + side * 1.4f, e + b * 20.f + pli * 1.5f + side * 1.1f, 2.9f, 2.4f), 1.6f);
    a = astS_sMin(a, astS_sCone(p, e + b * 8.f + pli * 1.9f - side * 1.4f, e + b * 20.f + pli * 1.5f - side * 1.1f, 2.9f, 2.4f), 1.6f);
    a = astS_sMin(a, astS_sCone(p, e + b * 5.f - pli * 1.7f, e + b * 19.f - pli * 1.3f, 3.0f, 2.4f), 1.8f);
    a = astS_sMin(a, astS_sCone(p, e + float3(0.f, 0.4f, 0.f), e + b * 7.f, 5.4f, 3.4f), 2.0f);
    a = astS_sMin(a, length(p - c - pli * 0.6f) - 2.6f, 1.6f);
    a = astS_sMin(a, length(p - c + pli * 2.8f) - 1.7f, 1.2f);
    const float av = astS_sMin(astS_sCone(p, c, c + l * 8.f, 3.0f, 3.8f), astS_sCone(p, c + l * 8.f, w, 3.8f, 2.4f), 1.5f);
    return astS_sMin(a, astS_sMin(av, astS_sCone(p, c + l * 3.f + pli * 1.4f, c + l * 14.f + pli * 1.0f, 2.8f, 2.2f), 1.4f), 1.6f);
}
// La tête, le crâne rasé, et les mains qui s'y accrochent.
constant float ovBouche = ovMatin ? -5.75f : -6.30f; // la hauteur de la bouche ; la nuit, celle du corps de lumière qui va le quitter
static float2 ov_tete(float3 p, constant astS_Squelette& k, bool fin) {
    const float3 pt = p - k.tete; const float dt = length(pt); if (dt > 22.f) return float2(dt - 16.5f, 0.f);
    const float3 h = float3(dot(pt, k.hdD), dot(pt, k.hdH), dot(pt, k.hdA)), m = float3(abs(h.x), h.yz); const float o = smoothstep(0.f, 0.55f, k.cri), ferme = ovMatin ? 0.f : 1.f - o; const float3 ma = float3(0.f, -3.f * o, -1.f * o);
    float t = astS_sEll(h - float3(0.f, 1.6f, -0.8f), ovMatin ? float3(7.35f, 9.1f, 9.15f) : float3(7.75f, 9.4f, 9.35f)); t = astS_sMin(t, astS_sEll(h - float3(0.f, 3.4f, 3.6f), float3(5.6f, 5.6f, 4.7f)), 2.4f); // le crâne, le front
    t = astS_sMin(t, astS_sCone(m, float3(0.f, -4.9f, -7.6f), float3(3.6f, -5.4f, -6.0f), 1.7f, 1.4f), 1.6f);                       // le pli de la nuque
    t = astS_sMin(t, astS_sEll(h - float3(0.f, -3.4f - 0.8f * o, 2.6f), float3(5.3f, 5.9f + 0.8f * o, 5.6f)), 3.f);                 // le bas du visage
    t = astS_sMin(t, astS_sCone(m, float3(4.7f, -5.2f, -0.4f), float3(1.9f, -8.7f, 5.4f) + ma, 1.15f, 1.05f), 2.2f);                // la mâchoire
    t = astS_sMin(t, astS_sEll(h - float3(0.f, -8.7f, 6.3f) - ma, float3(2.1f, 1.5f, 1.8f)), 2.0f);                                 // le menton
    t = astS_sMin(t, astS_sEll(m - float3(4.0f, -2.3f, 5.2f), float3(2.2f, 1.7f, 1.8f)), 2.4f);                                     // les pommettes
    t = astS_sMin(t, astS_sEll(h - float3(0.f, ovBouche + 0.2f, 6.4f) - 0.5f * ma, float3(3.0f, 2.2f, 2.3f)), 1.8f);                // le tour de la bouche
    t = astS_sMin(t, astS_sCone(m, float3(1.0f, 2.3f + 0.9f * o, 7.5f), float3(4.6f, 2.0f + 0.3f * o, 6.1f), 0.70f, 0.55f), 1.8f);  // les arcades
    t = astS_sMax(t, -astS_sEll(m - float3(3.1f, -0.05f, 9.1f), float3(1.9f, 1.35f + 0.5f * o, 1.75f)), 1.5f);                      // les orbites
    t = astS_sMin(t, astS_sEll(m - float3(3.1f, -0.1f, 6.45f + 0.3f * o), float3(1.55f, 1.15f + 0.25f * o, 1.15f)), 0.4f);          // les yeux
    t = astS_sMin(t, astS_sCone(m, float3(1.75f, 0.50f - 0.25f * ferme, 7.45f), float3(4.45f, 0.30f - 0.35f * ferme, 6.6f), 0.30f, 0.24f), 0.40f); // les paupières
    t = astS_sMin(t, astS_sCone(h, float3(0.f, 1.3f, 7.7f), float3(0.f, -2.5f, 9.75f), 0.55f, 0.80f), 1.3f);                        // le nez
    t = astS_sMin(t, astS_sEll(h - float3(0.f, -2.85f, 9.75f), float3(0.95f, 0.85f, 0.95f)), 0.7f);
    t = astS_sMin(t, astS_sEll(m - float3(1.05f, -3.15f, 8.75f), float3(0.80f, 0.68f, 0.95f)), 0.7f);
    // Aile du nez, creux des narines et sillon entre le nez et la lèvre.
    if(fin&&m.z>7.f&&m.y<-.8f){
        t=astS_sMax(t,-astS_sEll(m-float3(.84f,-3.56f,9.43f),float3(.39f,.245f,.54f)),.19f);
        t=astS_sMin(t,astS_sCone(m,float3(.34f,-3.62f,8.52f),float3(.56f,ovBouche+.59f,8.9f),.27f,.20f),.34f);
    }
    const float ly = h.y - ovBouche - (ovMatin ? 0.050f * h.x * h.x : 0.f);                                                      // au matin, les coins remontent un peu
    t = astS_sMin(t, astS_sEll(float3(h.x, ly - 0.42f, h.z - 8.45f), float3(2.15f, 0.50f, 0.80f)), 0.55f);                          // les lèvres
    t = astS_sMin(t, astS_sEll(float3(h.x, ly + 0.52f, h.z - 8.35f) - ma, float3(1.80f, 0.60f, 0.85f)), 0.50f);
    if (o > 0.03f) t = astS_sMax(t, -astS_sEll(h - float3(0.f, -6.35f - 1.5f * o, 8.6f), float3(1.0f + 1.35f * o, 0.1f + 2.9f * o, 4.2f)), 0.5f);
    float3 or_ = m - float3(7.05f, -1.2f, -0.7f); or_.xz = ov_rot(or_.xz, -0.44f); or_.yz = ov_rot(or_.yz, 0.16f); float oreille = astS_sEll(or_ - float3(0.35f, 0.f, 0.f), float3(0.78f, 2.95f, 1.85f)); oreille = astS_sMax(oreille, -astS_sEll(or_ - float3(1.10f, 0.30f, 0.25f), float3(0.62f, 2.05f, 1.15f)), 0.45f); oreille=astS_sMin(oreille,astS_sCone(or_,float3(.94f,-.89f,.2f),float3(.91f,1.48f,-.35f),.26f,.21f),.25f);
    oreille=astS_sMin(oreille,astS_sEll(or_-float3(.48f,-2.14f,.32f),float3(.65f,.91f,.8f)),.29f);
    t = astS_sMin(t, oreille, 0.7f);
    if (!ovMatin) {
        float3 hg = h, hd = h; hg.xz = astS_sTourne(h.xz, -0.34f * o); hd.xz = astS_sTourne(h.xz, 0.34f * o); hg.xy = astS_sTourne(hg.xy, -0.36f * o); hd.xy = astS_sTourne(hd.xy, 0.36f * o); // les mains montent vers le front
        t = astS_sMin(t, min(astS_sMainCrane(hg, 1.f, k.trembleDoigt), astS_sMainCrane(hd, -1.f, -k.trembleDoigt)), 0.6f);
    }
    return float2(t, 0.f);
}
// x : distance, y : matière, z : place le long de la jambe ou du dos, pour les plis et les coutures. fin : avec les plis.
static float3 ov_lui(float3 p, constant astS_Squelette& k, bool fin) {
    const float loin = length((p - float3(0.f, 42.f, 6.f)) / float3(1.f, 1.1f, 1.f)) - 56.f; if (loin > 9.f) return float3(loin, 1.f, 0.f);
    const float3 e = float3(0.74f, 1.f, 1.f), q = p * e; const float s0 = 0.7f * k.souffle + 0.8f * k.cri, creux = 1.8f * k.cri;
    float c = astS_sCone(q, k.lombe * e, k.thorax * e, 10.0f - creux, 11.2f + s0); c = astS_sMin(c, astS_sCone(q, k.bassin * e + float3(0.f, 3.5f, 0.f), k.lombe * e, 11.3f, 10.0f - creux), 4.f);
    c = astS_sMin(c, astS_sCone(q, k.thorax * e, k.hautDos * e, 11.2f + s0, 8.6f), 5.f); c = astS_sMin(c, astS_sCone(p, k.epauleD, k.epauleG, 5.3f, 5.3f), 6.f);
    const float3 om = float3(abs(p.x), p.yz) - k.hautDos - float3(8.5f, -6.f, -7.2f); c = astS_sMin(c, astS_sEll(om, float3(5.f, 7.5f, 2.6f)), 4.f); // omoplates
    const float3 av = normalize(cross(float3(1.f, 0.f, 0.f), k.hautDos - k.thorax)), ht = normalize(k.hautDos - k.thorax), mi = p - mix(k.thorax, k.hautDos, 0.55f); const float3 to = float3(abs(p.x), dot(mi, ht), dot(mi, av)); // le torse : dehors, haut, devant
    c = astS_sMin(c, astS_sEll(to - float3(7.0f, 0.6f, 8.0f), float3(6.8f, 5.0f, 3.0f)), 2.2f); c = astS_sMin(c, astS_sCone(float3(abs(p.x), p.yz), float3(0.f, mix(k.hautDos, k.baseCou, 0.9f).yz), k.epauleG - float3(3.f, -0.6f, 0.f), 3.6f, 3.2f), 4.0f); // les pectoraux, les trapèzes
    c += 0.75f * exp(-p.x * p.x / 1.6f) * smoothstep(0.f, -6.f, to.z) * smoothstep(-34.f, -20.f, to.y) + (ovNu ? 0.13f * exp(-pow((abs(p.x) - 9.5f) / 6.f, 2.f)) * smoothstep(2.f, -4.f, to.y) * smoothstep(-22.f, -12.f, to.y) * sin(to.y * 1.65f + 0.10f * abs(p.x)) : 0.f); // le creux du dos, les côtes
    const float3 cou = normalize(k.tete - k.baseCou); float tissu = 1e3f;
    if (!ovNu) { // le débardeur, ou en forêt le gilet à capuche : ouvert aux bras, échancré au cou
        tissu = astS_sMax(c - 0.45f, 9.2f - length((float3(abs(p.x), p.yz) - k.epauleG - float3(2.2f, -1.2f, 0.f)) * float3(1.f, 0.80f, 0.86f)), 0.8f);
        if (ovScene != 1) tissu = astS_sMax(tissu, 9.6f - length(p - k.baseCou - av * 3.2f - ht * 0.5f), 0.8f);
        else { const float3 pc = p - k.baseCou + cou * 1.4f; const float hc = dot(pc, cou); tissu = astS_sMin(tissu, length(float2(length(pc - cou * hc) - 6.9f, hc)) - 0.85f, 0.9f); const float3 cp = p - k.hautDos - float3(0.f, 4.5f, -8.f); tissu = astS_sMin(tissu, max(abs(astS_sEll(cp, float3(10.5f, 6.5f, 6.f))) - 0.7f, dot(cp, normalize(float3(0.f, 0.8f, 0.6f))) - 2.2f), 1.6f); } // la capuche, dans le dos
    }
    const float2 jg = ov_jambe(p, k.hancheG, k.genouG, k.chevilleG), jd = ov_jambe(p, k.hancheD, k.genouD, k.chevilleD); float j = min(jg.x, jd.x); const float place = jg.x < jd.x ? jg.y : jd.y; j = astS_sMin(j, astS_sEll(p - k.bassin - float3(0.f, -0.4f, 0.5f), float3(16.f, 9.8f, 12.2f)), 3.5f);
    if (fin) { // le tissu : des plis qui tirent aux genoux, à l'aine, au ventre et sous les bras
        if (j < 3.f) {
            const float3 g = jg.x < jd.x ? p - k.genouG : p - k.genouD; const float zone = exp(-dot(g, g) / 150.f) + 0.8f * exp(-pow((place - 1.86f) / 0.10f, 2.f)) + 0.6f * exp(-place * place / 0.05f);
            const float n = astS_sBruit(p * float3(0.13f, 0.10f, 0.13f) + 3.f), n2 = astS_sBruit(p * float3(0.055f, 0.15f, 0.055f) + 11.f), r = sin(place * 13.f + n * 11.f + 0.13f * p.x + 5.f * n2), pli = 1.f - sqrt(r * r + 0.02f); j -= max(pli, 0.f) * smoothstep(0.08f, 0.45f, place) * (1.f - 0.75f * exp(-pow((place - 1.f) / 0.05f, 2.f))) * smoothstep(0.38f, 0.66f, n2 + 0.30f * zone) * (0.10f + 0.80f * zone) - 0.55f * (n - 0.5f);
        }
        if (tissu < 3.f) {
            const float3 v = p - k.lombe - float3(0.f, -3.f, 6.f), a = float3(abs(p.x), p.yz) - k.hautDos - float3(13.f, -7.f, 2.f); const float zone = exp(-dot(v, v) / 230.f) + 0.9f * exp(-dot(a, a) / 110.f);
            const float n = astS_sBruit(p * float3(0.085f, 0.13f, 0.10f) + 21.f), n2 = astS_sBruit(p * float3(0.11f, 0.05f, 0.09f) + 33.f), r = sin(p.y * 0.36f + n * 10.f + abs(p.x) * 0.30f + 4.f * n2), pli = 1.f - sqrt(r * r + 0.02f); tissu -= max(pli, 0.f) * smoothstep(0.36f, 0.66f, n2 + 0.28f * zone) * (0.12f + 1.05f * zone) - 0.8f * (n - 0.5f);
        }
    }
    float3 r = tissu < j ? float3(tissu, 1.f, p.y) : float3(j, 4.f, place);
    float s = astS_sMin(c, min(ov_bras(p, k.epauleG, k.coudeG, k.poignetG), ov_bras(p, k.epauleD, k.coudeD, k.poignetD)), 2.6f);
    s = astS_sMin(s, astS_sCone(p, k.baseCou - cou * 3.f, k.tete - k.hdH * 5.f - k.hdA * 1.5f, 5.7f, 5.1f), 3.f); if (ovCourt) s = min(s, min(ov_mollet(p, k.hancheG, k.genouG, k.chevilleG), ov_mollet(p, k.hancheD, k.genouD, k.chevilleD)));
    float ongle = 0.f; if (p.y < 26.f && p.z > 4.f) { const float2 a = ov_pied(p, k.chevilleG, 0.20f, -1.f), b = ov_pied(p, k.chevilleD, -0.22f, 1.f), c0 = a.x < b.x ? a : b; if (c0.x < s) { s = c0.x; ongle = c0.y; } }
    if (ovMatin) s = astS_sMin(s, min(ov_mainLache(p, k.poignetG, k.poignetG - k.coudeG, 1.f), ov_mainLache(p, k.poignetD, k.poignetD - k.coudeD, -1.f)), 1.f);
    const float2 t = ov_tete(p, k, fin); if (t.y < 0.5f) s = astS_sMin(s, t.x, 1.6f); else if (t.x < s && t.x < r.x) return float3(t.x, 2.f, 0.f);
    return s < r.x ? float3(s, 0.f, ongle) : r;
}

// ── Les lieux : x distance ; m matière, 10 et plus. ──
// Loin d'un groupe d'objets, on n'en sait que la distance à sa boîte : sans elle le rayon sauterait par-dessus.
static bool ov_pres(thread float& d, float boite) { if (boite < 5.f) return true; d = min(d, boite); return false; }
static float ov_feuille(float3 p, float3 a, float cap, float lg, float la) { // une feuille courbée, plantée en a
    float3 q = p - a; q.xz = ov_rot(q.xz, cap); const float s = saturate(q.x / lg); q.y -= lg * (0.62f * s - 0.55f * s * s); const float w = la * sqrt(max(s * (1.f - s) * 4.f, 0.02f));
    return ov_boite(q - float3(0.5f * lg, 0.12f * abs(q.z), 0.f), float3(0.5f * lg, 0.18f, w), 0.18f) * 0.62f;
}
static float ov_chambre(float3 p, float temps, thread int& m) {
    float d = max(min(p.z + 130.f, p.x + 190.f), p.y - 9.f); m = 14;
    if (ov_pres(d, max(p.z + 20.f, max(p.y - 66.f, -p.x - 128.f)))) { // le lit, défait
        const float3 l = p - float3(-20.f, 0.f, -80.f); ov_union(d, m, ov_boite(l - float3(0.f, 14.f, 0.f), float3(101.f, 7.f, 48.f), 2.f), 14);
        const float dr = astS_sBruit2(p.xz * 0.045f + 3.f), dr2 = astS_sBruit2(float2(p.x * 0.09f + dr * 2.f, p.z * 0.05f + p.y * 0.06f));
        ov_union(d, m, ov_boite(l - float3(0.f, 31.f, 0.f), float3(99.f, 11.f, 47.f), 6.f), 15);
        ov_union(d, m, (ov_boite(l - float3(18.f, 34.f - 0.05f * l.x, 1.5f), float3(84.f, 15.f, 52.f), 8.f) - 3.2f * dr - 2.4f * (1.f - abs(2.f * dr2 - 1.f))) * 0.72f, 16);
        const float3 o = l - float3(-76.f, 50.f, 4.f); ov_union(d, m, (ov_boite(o, float3(20.f, 7.f - 0.010f * dot(o.xz, o.xz) * 0.5f, 33.f), 5.f) - 0.9f * dr2) * 0.8f, 15);
    }
    if (ov_pres(d, max(max(p.x + 131.f, p.z + 73.f), p.y - 102.f))) { // la table de nuit et la lampe à lave
        ov_union(d, m, ov_boite(p - float3(-157.f, 23.f, -98.f), float3(26.f, 23.f, 25.f), 1.5f), 14);
        const float3 q = p - float3(-150.f, 46.f, -92.f); const float a = length(q.xz);
        ov_union(d, m, max(a - mix(9.f, 5.2f, saturate(q.y / 15.f)), max(-q.y, q.y - 15.f)) * 0.85f, 17); ov_union(d, m, max(a - mix(6.6f, 3.6f, saturate((q.y - 15.f) / 33.f)), max(15.f - q.y, q.y - 48.f)) * 0.95f, 18); ov_union(d, m, max(a - mix(4.f, 2.7f, saturate((q.y - 48.f) / 8.f)), max(48.f - q.y, q.y - 56.f)), 17);
    }
    if (ov_pres(d, max(max(p.x + 139.f, -p.z - 38.f), p.y - 100.f))) { // les disques, la platine, l'enceinte
        ov_union(d, m, ov_boite(p - float3(-172.f, 25.f, 46.f), float3(19.f, 25.f, 66.f), 1.f), 19); const float3 t = p - float3(-170.f, 53.f, 26.f);
        ov_union(d, m, ov_boite(t, float3(17.f, 3.2f, 21.f), 1.f), 17); ov_union(d, m, max(length(t.xz) - 14.5f, abs(t.y - 4.2f) - 0.7f), 20); ov_union(d, m, ov_boite(p - float3(-174.f, 71.f, 84.f), float3(14.f, 21.f, 13.f), 1.2f), 21);
        const float3 b = p - float3(-168.f, 50.f, -9.f); ov_union(d, m, max(length(b.xz) - 7.f - 0.12f * b.y, abs(b.y - 6.f) - 6.f), 23);
        if (ov_pres(d, length(b - float3(0.f, 20.f, 0.f)) - 34.f)) { float f = 1e3f; for (int i = 0; i < 6; ++i) f = min(f, ov_feuille(b, float3(0.f, 11.f + 1.5f * float(i % 3), 0.f), 1.05f * float(i) + 0.3f, 20.f + 3.f * float(i % 2), 3.6f)); ov_union(d, m, f, 24); }
    }
    { const float3 w = p - float3(42.f, 150.f, -130.f); if (ov_pres(d, max(p.z + 116.f, 64.f - p.y))) { ov_union(d, m, max(ov_boite(w, float3(56.f, 64.f, 4.f), 1.f), -ov_boite(w, float3(50.f, 58.f, 12.f), 0.5f)), 25); ov_union(d, m, min(ov_boite(w, float3(1.8f, 58.f, 3.f), 0.4f), ov_boite(w - float3(0.f, 12.f, 0.f), float3(50.f, 1.8f, 3.f), 0.4f)), 25);
        const float x = abs(w.x) - 66.f; const float b = max(abs(p.z + 121.f) - 4.6f, max(abs(x) - 17.f, abs(w.y + 4.f) - 82.f)); ov_union(d, m, b > 2.5f ? b : max(abs(p.z + 121.f + 2.7f * sin(p.x * 0.60f) + 0.5f * sin(p.x * 1.6f + 1.f)) - 0.7f, max(abs(x) - 17.f, abs(w.y + 4.f) - 82.f)) * 0.42f, 26); } }
    if (p.y > 22.f) return min(d, p.y - 16.f);
    { float3 q = p - float3(50.f, 2.9f, 44.f); q.xz = ov_rot(q.xz, 0.5f); ov_union(d, m, ov_boite(q, float3(3.7f, 0.45f, 7.6f), 0.4f), 27); } // son téléphone, resté allumé
    { const float3 q = p - float3(66.f, 2.f, 10.f); const float a = length(q.xz); ov_union(d, m, min(max(abs(a - 3.9f) - 0.35f, abs(q.y - 4.6f) - 4.6f), max(a - 3.9f, abs(q.y - 0.5f) - 0.5f)), 23); ov_union(d, m, length(float2(length(q.xy - float2(5.f, 4.8f)) - 2.6f, q.z)) - 0.55f, 23); }
    { float3 q = p - float3(-62.f, 5.f, 66.f); q.yz = ov_rot(q.yz, 1.25f); const float a = length(q.xy); ov_union(d, m, max(length(float2(a - 8.4f, q.z)) - 0.8f, -q.y - 2.f), 17); q.x = abs(q.x) - 8.4f; ov_union(d, m, ov_boite(q - float3(0.f, -3.f, 0.f), float3(1.9f, 4.2f, 3.6f), 1.6f), 17); } // le casque
    return d;
}
static float ov_solForet(float2 q) { const float r = length(q - float2(0.f, 8.f)), l = smoothstep(34.f, 120.f, r); return l * (15.f * astS_sBruit2(q * 0.012f + 5.f) + 5.f * astS_sBruit2(q * 0.041f) - 7.f) + 1.1f * astS_sBruit2(q * 0.16f) * smoothstep(8.f, 40.f, r); }
constant float4 ovArbreX[2] = {float4(-128.f, 12.f, 196.f, -226.f), float4(-262.f, -330.f, -70.f, 260.f)}, ovArbreZ[2] = {float4(-190.f, -262.f, -168.f, -52.f), float4(-250.f, 30.f, -400.f, -20.f)}; // où
constant float4 ovArbreR[2] = {float4(21.f, 27.f, 19.f, 24.f), float4(30.f, 22.f, 34.f, 25.f)}, ovArbreP[2] = {float4(0.02f, -0.03f, 0.04f, 0.05f), float4(-0.02f, -0.05f, 0.03f, -0.04f)}; // leur rayon, leur pente
static float ov_champi(float3 p, float s, float g) { // un champignon de taille s, un peu penché
    p.xy = ov_rot(p.xy, 0.24f * sin(g * 40.f)); p.zy = ov_rot(p.zy, 0.20f * sin(g * 71.f)); p /= s; const float pied = max(length(p.xz) - 0.62f - 0.28f * exp(-p.y * 1.6f), abs(p.y - 2.6f) - 2.6f);
    const float3 c = p - float3(0.f, 4.7f, 0.f); const float chap = max(astS_sEll(c, float3(3.1f, 2.5f + 0.7f * g, 3.1f)), -(c.y + 0.25f)); return min(pied, astS_sMax(chap, -astS_sEll(c + float3(0.f, 1.3f, 0.f), float3(2.8f, 1.7f, 2.8f)), 0.2f)) * s * 0.85f;
}
static float ov_foret(float3 p, constant OvFilm& f, thread int& m, int seul) {
    const bool tout = seul < 2; const float sol = seul == 0 || seul == 30 || (p.y < 48.f && (seul == 1 || seul == 33)) ? ov_solForet(p.xz) : 0.f; float d = seul == 0 || seul == 30 ? (p.y - sol) * 0.72f : 1e3f; m = 30; if (seul == 30) return d;
    if ((tout || seul == 31) && ov_pres(d, length(p - float3(104.f, -4.f, -158.f)) - 107.f)) { // la tente, allumée du dedans
        float3 q = p - float3(104.f, 0.f, -158.f); q.xz = ov_rot(q.xz, -0.16f); const float e = astS_sEll(q - float3(0.f, -4.f, 0.f), float3(104.f, 100.f, 84.f)); const float arc = min(abs(q.z - q.x * 0.72f), abs(q.z + q.x * 0.72f));
        ov_union(d, m, (abs(e) - 0.8f - 1.1f * exp(-arc * arc / 5.f)) * 0.8f, 31);
    }
    if (tout || seul == 32) {
        const float pied = exp(-max(p.y, 0.f) / 17.f); float mieux = 1e3f; int a = 0; float2 q = float2(0.f);
        for (int j = 0; j < 2; ++j) { const float4 x = p.x - ovArbreX[j] - ovArbreP[j] * p.y, z = p.z - ovArbreZ[j] + 0.6f * ovArbreP[j] * p.y, b = sqrt(x * x + z * z) - ovArbreR[j] * (1.f + 1.12f * pied); const float2 u = b.x < b.y ? float2(b.x, 0.f) : float2(b.y, 1.f), v = b.z < b.w ? float2(b.z, 2.f) : float2(b.w, 3.f), w = u.x < v.x ? u : v; if (w.x < mieux) { mieux = w.x; const int k = int(w.y); a = 4 * j + k; q = float2(x[k], z[k]); } }
        if (mieux > 5.f) d = min(d, mieux * 0.96f);
        else { const float R = ovArbreR[a >> 2][a & 3], an = atan2(q.y, q.x), base = 1.f + 0.95f * pied * (0.72f + 0.45f * sin(an * 5.f + 37.f * float(a))); const float ec = 1.f - abs(2.f * astS_sBruit(float3(q * (0.36f - 0.0015f * R), p.y * 0.030f)) - 1.f); ov_union(d, m, (length(q) - R * base - 1.9f * ec) * 0.62f, 32); }
    }
    { const float2 z = float2(37.f, 41.f), c = floor(p.xz / z + 0.5f); if (tout && p.y < 32.f) d = min(d, 12.f + max(p.y - 27.f, 0.f)); if ((tout || seul == 33) && ov_pres(d, p.y - 27.f)) for (int j = 0; j < 2; ++j) { const float2 id = c + (j == 0 ? float2(0.f) : (abs(fract(p.x / z.x + 0.5f) - 0.5f) > abs(fract(p.z / z.y + 0.5f) - 0.5f) ? float2(sign(fract(p.x / z.x + 0.5f) - 0.5f), 0.f) : float2(0.f, sign(fract(p.z / z.y + 0.5f) - 0.5f))));
        const int2 k = int2(id) + 6; if (any(k < 0) || any(k > 12)) continue; const float4 e = f.champs[k.y * 13 + k.x]; const float2 q = e.xy; const float s = e.z, g = e.w; if (s <= 0.f) continue;
        const float touffe = length(p.xz - q - float2(0.9f, 2.4f) * s) - 11.5f * s; if (touffe > 3.f) { d = min(d, touffe); continue; }
        for (int i = 0; i < 3; ++i) { const float2 o = i == 0 ? float2(0.f) : (i == 1 ? float2(5.2f, 2.6f) : float2(-3.4f, 5.0f)) * s; const float t = s * (i == 0 ? 1.55f : 0.95f - 0.18f * float(i)); ov_union(d, m, ov_champi(p - float3(q.x + o.x, sol - 0.8f, q.y + o.y), t, fract(g * 7.f + 0.31f * float(i))), 33); } } }
    { const float3 q = p - float3(-54.f, 0.6f, 20.f); const float a = length(q.xz); if ((tout || seul > 33) && ov_pres(d, max(a - 8.f, q.y - 30.f))) { ov_union(d, m, min(max(a - 6.4f, abs(q.y - 2.f) - 2.f), max(a - 6.f + 0.5f * max(q.y - 20.f, 0.f), abs(q.y - 21.f) - 1.8f)), 34); ov_union(d, m, max(a - 4.9f, abs(q.y - 11.5f) - 7.6f), 35); const float an = abs(fract(atan2(q.z, q.x) / 1.5708f) - 0.5f) * 1.5708f * a; ov_union(d, m, max(length(float2(an - 0.7854f * a + 0.f, a - 5.9f)) - 0.35f, abs(q.y - 11.5f) - 8.f), 34); ov_union(d, m, length(float2(length(q.xy - float2(0.f, 22.f)) - 6.6f, q.z)) - 0.32f, 34); } } // la lanterne
    return d;
}
constant float3 ovPoste = float3(74.f, 13.f, -34.f); // le poste de radio
constant float3 ovPlanche = float3(89.4f, -4.f, -92.6f); // son pied, dans le sable
static float3 ov_planche(float3 p) { // la planche de surf, appuyée contre le palmier. Rend x de travers, y du pied au nez, z sur la face ; le nez se relève
    const float3 v = p - ovPlanche; float3 q = float3(dot(v, float3(0.9965f, -0.0799f, -0.0254f)), dot(v, float3(0.0675f, 0.9439f, -0.3234f)), dot(v, float3(0.0498f, 0.3205f, 0.9459f)));
    q.z -= 0.0011f * pow(max(q.y - 118.f, 0.f), 2.f); return q;
}
static float ov_solPlage(float2 q) { const float s = dot(q, float2(-0.66f, -0.75f)), r = length(q - float2(0.f, 8.f)); return -0.085f * max(s - 70.f, 0.f) - 0.00010f * pow(max(s - 70.f, 0.f), 2.f) + (ovMatin ? 5.5f * exp(-length_squared(q - ovPlanche.xz) / 380.f) : 0.f) + smoothstep(238.f, 120.f, s) * smoothstep(30.f, 80.f, r) * (2.6f * astS_sBruit2(q * 0.05f) + 0.9f * sin(q.x * 0.33f + 2.4f * astS_sBruit2(q * 0.035f) * 3.f) * smoothstep(0.3f, 0.7f, astS_sBruit2(q * 0.017f + 4.f)) - 1.2f); }
static float ov_plage(float3 p, float temps, thread int& m, int seul) {
    const bool tout = seul < 2; float d = seul == 0 || seul == 40 ? (p.y - ov_solPlage(p.xz)) * 0.8f : 1e3f; m = 40; if (seul == 40) return d;
    { const float3 q = p - float3(-84.f, 0.f, 58.f); const float a = length(q.xz); if ((tout || seul == 41 || seul == 42) && ov_pres(d, max(a - 37.f, p.y - 20.f))) { // le feu : des pierres, des bûches
        const float an = atan2(q.z, q.x), n = floor(an / ov_tau * 9.f + 0.5f), c = n * ov_tau / 9.f, g = ov_h(float2(n, 5.f)); ov_union(d, m, (astS_sEll(q - float3(27.f * cos(c), 1.f, 27.f * sin(c)), float3(8.f, 6.f + 2.f * g, 7.f)) - 0.8f * astS_sBruit(p * 0.3f)) * 0.8f, 41);
        for (int i = 0; i < 4; ++i) { const float b = 0.4f + 1.62f * float(i); ov_union(d, m, (astS_sCone(q, float3(19.f * cos(b), 2.5f, 19.f * sin(b)), float3(-6.f * cos(b), 13.f + 2.f * float(i % 2), -6.f * sin(b)), 3.3f, 2.7f) - 0.5f * astS_sBruit(q * 0.6f)) * 0.8f, 42); } } }
    { float3 q = p - ovPoste; q.xz = ov_rot(q.xz, -0.62f); if ((tout || seul == 43 || seul == 44) && ov_pres(d, length(q) - 33.f)) { ov_union(d, m, ov_boite(q, float3(27.f, 13.5f, 8.f), 2.f), 43); ov_union(d, m, length(float2(length((q.xy - float2(0.f, 12.f)) / float2(1.f, 0.42f)) - 19.f, q.z)) * 0.5f - 0.6f, 44); } } // le poste
    if (tout || seul == 45) { const float u = saturate(p.y / 430.f); const float2 c = float2(118.f, -196.f) + float2(-70.f * u * u, 60.f * u); const float l = length(p.xz - c); ov_union(d, m, (l - mix(15.f, 9.f, u) - 7.f * exp(-max(p.y, 0.f) / 16.f) - 1.2f * abs(fract(p.y / 11.f) - 0.5f)) * 0.75f, 45); } // un palmier
    if (ovMatin && (tout || seul == 46)) { const float3 q = ov_planche(p); if (ov_pres(d, max(length(q.xz) - 27.f, abs(q.y - 108.f) - 116.f))) { const float v = abs(q.y - 108.f) / 112.f; // la planche : le nez rond, l'arrière plus carré ; la nuit elle cacherait la lune, on ne la voit qu'au matin
        const float2 u = pow(abs(float2(q.x / (24.f * sqrt(max(1.f - pow(v, q.y > 108.f ? 2.3f : 3.4f), 0.0016f))), q.z / 3.6f)), float2(2.5f)); ov_union(d, m, max((pow(u.x + u.y, 0.4f) - 1.f) * 2.8f, (v - 1.f) * 100.f), 46); } }
    return d;
}
static float ov_bougies(float3 p, constant OvFilm& f, thread int& m) {
    float d = 1e3f; m = 50; const float2 c = p.xz - float2(0.f, 12.f); const float r = length(c);
    if (ov_pres(d, max(p.y - 26.f, abs(r - 96.f) - 18.f))) { float a = atan2(c.y, c.x); if (a < 1.62f) a += ov_tau; const int i = clamp(int((a - 1.62f) / 5.05f * float(ovNbBougies)), 0, ovNbBougies - 1); const float3 b = f.bougies[i].xyz; const float3 q = p - float3(b.x, 1.f, b.z); const float l = length(q.xz), an = atan2(q.z, q.x);
        const float cire = 3.5f + 0.45f * sin(an * 3.f + float(i)) * smoothstep(b.y, b.y * 0.3f, q.y) + 2.6f * exp(-max(q.y, 0.f) / 1.4f); ov_union(d, m, max(l - cire, q.y - b.y + 0.05f * (12.f - l * l) * step(l, 3.4f)) * 0.8f, 52); ov_union(d, m, max(l - 0.28f, abs(q.y - b.y - 0.9f) - 1.2f), 53); d = min(d, max(abs(a - 1.62f - (float(i) + 0.5f) / float(ovNbBougies) * 5.05f) < 0.17f ? 1e3f : 5.f, 5.f)); }
    { const float2 e = p.xz - float2(6.f, 6.f); const float R = length(e); if (R < 226.f) d = min(d, 236.f - R); else { const float an = atan2(e.y, e.x); ov_union(d, m, (254.f + 7.f * sin(an * 34.f) + 4.f * sin(an * 11.f + 1.f) - R) * 0.55f, 54); } } // les tentures
    { const float3 q = p - float3(-112.f, 0.f, -46.f); ov_union(d, m, (ov_boite(q - float3(0.f, 9.f, 0.f), float3(27.f, 8.f, 25.f), 7.f) - 1.2f * astS_sBruit(p * 0.09f)) * 0.8f, 55); const float3 s = p - float3(-70.f, 0.f, -84.f); ov_union(d, m, (ov_boite(s - float3(0.f, 8.f, 0.f), float3(24.f, 7.f, 24.f), 7.f) - 1.2f * astS_sBruit(p * 0.09f)) * 0.8f, 56); }
    { const float3 q = p - float3(62.f, 1.2f, 40.f); const float l = length(q.xz); ov_union(d, m, max(abs(length(q - float3(0.f, 8.4f, 0.f)) - 8.f) - 0.4f, q.y - 8.f), 57); (void)l; } // le bol
    return d;
}
static float ov_rideau(float3 p) { return 3.2f * sin(p.x * 0.40f + 0.5f * sin(p.x * 0.11f)) + 0.6f * sin(p.x * 1.07f + 1.f); }
static float ov_bain(float3 p, float temps, thread int& m, int seul) {
    float d = 1e3f; m = 63;
    if (ov_pres(d, max(p.z + 28.f, max(p.y - 64.f, abs(p.x + 14.f) - 94.f)))) { const float3 q = p - float3(-14.f, 31.f, -70.f); float b = ov_boite(q, float3(92.f, 31.f, 40.f), 12.f); b = astS_sMax(b, -ov_boite(q - float3(0.f, 12.f, 0.f), float3(84.f, 34.f, 32.f), 16.f), 3.f); ov_union(d, m, b, 63); }
    if (seul != 1 && ov_pres(d, max(abs(p.z + 24.5f) - 5.5f, 6.f - p.x))) ov_union(d, m, max(abs(p.z + 24.5f + ov_rideau(p)) - 0.5f, max(abs(p.x - 55.f) - 46.f - 1.5f * sin(p.y * 0.05f), abs(p.y - 110.f) - 92.f)) * 0.42f, 64); // le rideau de douche
    if (seul != 1) { const float t = length(p.yz - float2(203.f, -24.5f)); ov_union(d, m, min(t - 1.4f, max(t - 5.4f, abs(p.x + 167.f) - 1.8f)), 65); } // la tringle, et sa rosace au mur
    if (ov_pres(d, max(p.x + 118.f, abs(p.z - 34.f) - 36.f))) { // le lavabo, le miroir, le néon
        const float3 q = p - float3(-146.f, 84.f, 34.f); float l = ov_boite(q, float3(24.f, 8.f, 31.f), 7.f); l = astS_sMax(l, -astS_sEll(q - float3(2.f, 9.f, 0.f), float3(17.f, 12.f, 23.f)), 2.f); ov_union(d, m, l, 63); ov_union(d, m, max(length(q.xz - float2(-6.f, 0.f)) - 7.f - 2.f * cos(q.y * 0.05f), abs(q.y + 46.f) - 40.f), 63);
        ov_union(d, m, min(max(length(q.xz + float2(14.f, 0.f)) - 1.5f, abs(q.y - 14.f) - 8.f), astS_sCone(q, float3(-14.f, 21.f, 0.f), float3(0.f, 19.f, 0.f), 1.5f, 1.2f)), 65);
        ov_union(d, m, ov_boite(p - float3(-166.f, 146.f, 34.f), float3(1.6f, 36.f, 29.f), 0.4f), 66); ov_union(d, m, ov_boite(p - float3(-164.f, 193.f, 34.f), float3(5.f, 3.f, 34.f), 1.f), 65); ov_union(d, m, astS_sCone(p, float3(-157.f, 191.f, 6.f), float3(-157.f, 191.f, 62.f), 1.7f, 1.7f), 67);
    }
    { float3 q = p - float3(-66.f, 0.f, 62.f); q.xz = ov_rot(q.xz, 0.4f); const float n = astS_sBruit2(p.xz * 0.11f), n2 = astS_sBruit2(p.xz * 0.27f + 4.f); ov_union(d, m, (ov_boite(q - float3(0.f, 1.6f, 0.f), float3(33.f, 1.2f, 21.f), 1.f) - 3.0f * n * n2 - 0.6f * n2) * 0.65f, 68); } // une serviette par terre
    return d;
}
static float ov_lieu(float3 p, constant OvFilm& f, thread int& m, int seul = 0) {
    if (ovScene == 0) return ov_chambre(p + float3(0.f, 2.1f, 0.f), f.temps, m);
    if (ovScene == 1) return ov_foret(p, f, m, seul);
    if (ovScene == 2) return ov_plage(p, f.temps, m, seul);
    if (ovScene == 3) return ov_bougies(p + float3(0.f, 1.2f, 0.f), f, m);
    return ov_bain(p, f.temps, m, seul);
}

// ── Ce que sont les choses. ──
struct OvMat { float3 alb, emis; float rug, f0, fin; }; // fin : 1, la lumière passe au travers
static float ov_trait(float x, float l, float g) { return 1.f - smoothstep(l - g, l + g, abs(x)); }
static float3 ov_palette(int i) { const float3 c[6] = {float3(0.56f, 0.45f, 0.29f), float3(0.46f, 0.165f, 0.060f), float3(0.56f, 0.32f, 0.055f), float3(0.040f, 0.165f, 0.170f), float3(0.055f, 0.042f, 0.062f), float3(0.36f, 0.10f, 0.20f)}; return c[((i % 6) + 6) % 6]; }
static float3 ov_teinte(float x) { return 0.5f + 0.5f * cos(ov_tau * (x + float3(0.f, 0.33f, 0.62f))); }
static float3 ov_ville(float2 q, float g) { // par la fenêtre, la nuit : la lune, les toits, des fenêtres allumées. q : cm sur la vitre
    float3 c = mix(float3(0.060f, 0.075f, 0.150f), float3(0.014f, 0.022f, 0.062f), smoothstep(-40.f, 60.f, q.y)); const float2 l = q - float2(20.f, 34.f); const float r = length(l);
    c += float3(0.75f, 0.80f, 0.90f) * (1.15f * smoothstep(9.f + g, 9.f - g, r) * (0.86f + 0.20f * ov_n2(l * 0.45f)) + 0.20f * exp(-r / 12.f) + 0.05f * exp(-r / 40.f));
    for (int i = 0; i < 2; ++i) { const float s = i == 0 ? 11.f : 19.f, id = floor(q.x / s + 3.7f * float(i)), h = (i == 0 ? -8.f : -22.f) + 26.f * ov_h(float2(id, 40.f + float(i))) - 6.f; if (q.y < h) { c = i == 0 ? float3(0.018f, 0.024f, 0.050f) : float3(0.007f, 0.010f, 0.022f); const float2 w = float2(q.x, q.y) / (i == 0 ? float2(2.4f, 3.4f) : float2(3.6f, 5.0f)), k = floor(w), u = fract(w); const float a = ov_h(k + 9.f * id); c += (a > 0.74f ? float3(0.95f, 0.62f, 0.26f) : float3(0.f)) * (0.20f + 0.55f * a) * smoothstep(0.12f, 0.2f, min(u.x, 1.f - u.x)) * smoothstep(0.15f, 0.25f, min(u.y, 1.f - u.y)); } }
    return c;
}
static float3 ov_aube(float y) { // le ciel du petit jour, y : hauteur au-dessus de l'horizon, 0 à 1
    return mix(mix(float3(1.00f, 0.60f, 0.30f), float3(0.86f, 0.56f, 0.52f), smoothstep(0.f, 0.22f, y)), float3(0.32f, 0.46f, 0.66f), smoothstep(0.12f, 0.75f, y));
}
static float3 ov_affiche(float2 u, int i, float e, float temps, float g) { // u : -1 à 1. Deux affiches ; elles bougent quand ça commence
    const float r = length(u * float2(1.f, 1.35f)), a = atan2(u.y, u.x);
    if (i == 0) { const float w = r * 7.5f - 1.6f * sin(a * 8.f + e * temps * 1.6f) * smoothstep(0.1f, 0.9f, r) - e * temps * 0.8f; const int k = int(floor(w)); float3 c = ov_palette(k + 12); return r < 0.17f ? float3(0.62f, 0.44f, 0.16f) : c; }
    float2 q = u; const float bombe = sqrt(max(1.f - r * r * 1.25f, 0.f)); q = q / (0.35f + bombe) + float2(e * temps * 0.18f, 0.2f * e * sin(temps * 0.7f + u.y * 3.f)); const float2 k = floor(q * 4.5f); return fract((k.x + k.y) * 0.5f) > 0.25f ? float3(0.55f, 0.50f, 0.40f) : float3(0.030f, 0.028f, 0.040f);
}
static float ov_guirlande(float2 q, float l, thread float& halo) { // q.x le long du mur, q.y hauteur
    const float s = q.x / l, u = fract(s) - 0.5f, y = 216.f - 26.f * (0.25f - u * u) * 1.6f, pas = 9.f, k = floor(q.x / pas), x = q.x - (k + 0.5f) * pas; const float2 v = float2(x, q.y - y + 2.2f); const float r = length(v), g = 0.75f + 0.25f * sin(k * 2.3f);
    halo = exp(-r / 5.f) * g; return smoothstep(1.5f, 0.8f, r) * g;
}
__attribute__((noinline)) static OvMat ov_matiere(int m, float3 p, thread float3& n, float3 d, float t, constant OvFilm& f) {
    OvMat s; s.alb = float3(0.2f); s.emis = float3(0.f); s.rug = 0.6f; s.f0 = 0.04f; s.fin = 0.f; const float g = max(0.0011f * t / max(-dot(n, d), 0.15f), 0.02f), e = f.effet, T = f.temps, net = 1.f / (1.f + 0.35f * g);
    if (ovScene == 0) {
        if (m == 10) { const float k = floor(p.x / 12.5f); const float2 q = float2(p.x / 12.5f, p.z / 92.f + ov_h(float2(k, 1.f)) * 3.f), c = floor(q), u = fract(q); const float h = ov_h(c + 31.f), v = ov_fbm(float2(p.x * 0.8f + h * 40.f, p.z * 0.05f + h * 11.f));
            s.alb = mix(float3(0.120f, 0.058f, 0.028f), float3(0.290f, 0.155f, 0.078f), 0.30f * h + 0.75f * v); const float j = min(min(u.x, 1.f - u.x) * 12.5f, min(u.y, 1.f - u.y) * 92.f); s.alb *= mix(0.30f, 1.f, smoothstep(0.f, 0.28f + g, j)); s.rug = 0.30f + 0.25f * v; s.f0 = 0.045f; }
        else if (m == 11) { const float2 c = p.xz - float2(4.f, 18.f); float r = length(c); const float a = atan2(c.y, c.x); r += e * (7.f * sin(a * 6.f + T * 0.9f) + 4.f * sin(a * 11.f - T * 1.3f + r * 0.06f)) * smoothstep(4.f, 40.f, r); const float w = r / 11.5f + 0.42f * sin(a * 12.f) * smoothstep(16.f, 60.f, r) - 0.35f * e * T, k = floor(w), u = fract(w), b = smoothstep(0.5f, 0.5f - 0.06f - g * 0.1f, abs(u - 0.5f));
            s.alb = mix(ov_palette(int(k) + 60) * 0.55f, ov_palette(int(k) + 60), b) * (0.70f + 0.55f * ov_n2(p.xz * 1.9f) * net + 0.15f); s.rug = 0.95f; s.f0 = 0.02f; n = normalize(n + 0.55f * net * float3(ov_n2(p.xz * 1.6f) - 0.5f, 0.f, ov_n2(p.zx * 1.6f + 9.f) - 0.5f)); }
        else if (m == 12 || m == 13) {
            const float2 w = m == 12 ? float2(p.x, p.y) : float2(p.z, p.y); float2 q = w / float2(30.f, 34.f); q.x += 0.5f * fmod(abs(floor(q.y)), 2.f); const float2 c = fract(q) - 0.5f; const float r = length(c * float2(1.f, 1.13f)) + 0.035f * e * sin(T * 1.7f + 6.f * floor(q.x) + 3.f * floor(q.y));
            const float o = 0.5f + 0.5f * cos(r * 21.f - e * T * 1.8f); s.alb = mix(float3(0.050f, 0.092f, 0.112f), float3(0.086f, 0.150f, 0.158f), smoothstep(0.35f, 0.65f, o) * smoothstep(0.52f, 0.46f, r)); s.alb = mix(s.alb, s.alb.brg * 1.5f, 0.55f * e * (0.5f + 0.5f * sin(w.x * 0.02f + w.y * 0.03f + T))); s.rug = 0.85f;
            float halo = 0.f; if (m == 12 && abs(w.x - 42.f) < 51.f && abs(w.y - 150.f) < 59.f) { const float2 v = float2(w.x - 42.f, w.y - 150.f) + d.xy / max(-d.z, 0.2f) * 60.f; s.alb = float3(0.01f); s.rug = 0.08f; s.emis = ovMatin ? 1.5f * ov_aube(saturate(0.45f + v.y / 130.f)) : ov_ville(v, 0.5f + g); }
            else { const float b = ov_guirlande(m == 12 ? float2(w.x + 190.f, w.y) : float2(-w.x - 130.f, w.y), 96.f, halo); s.emis = (ovMatin ? 0.f : 1.f) * float3(1.f, 0.64f, 0.27f) * (1.9f * b + 0.10f * halo); }
            if (m == 13) for (int i = 0; i < 2; ++i) { const float2 u = (w - (i == 0 ? float2(36.f, 156.f) : float2(-38.f, 150.f))) / (i == 0 ? float2(28.f, 38.f) : float2(22.f, 30.f)); const float b = max(abs(u.x), abs(u.y)); if (b < 1.f) { s.alb = b > 0.93f ? float3(0.45f, 0.42f, 0.35f) : ov_affiche(u, i, e, T, g); s.rug = 0.35f; } }
        }
        else if (m == 14 || m == 19) { const float v = ov_fbm(float2((p.x + p.z) * 0.10f, p.y * 1.3f + 0.2f * p.x)); s.alb = mix(float3(0.095f, 0.048f, 0.024f), float3(0.190f, 0.105f, 0.055f), v); s.rug = 0.42f; if (m == 14 && p.x < -130.f && n.x > 0.6f) s.alb *= mix(0.35f, 1.f, smoothstep(0.3f, 0.7f, abs(p.y - 25.f)));
            if (m == 19 && n.x > 0.6f) { const float2 q = float2((p.z + 20.f) / 33.f, (p.y - 1.f) / 24.f), u = fract(q); if (min(min(u.x, 1.f - u.x) * 33.f, min(u.y, 1.f - u.y) * 24.f) > 1.6f) { const float k = floor(p.z * 1.75f), h = ov_h(float2(k, floor(q.y) + 3.f)); const bool plein = u.y * 24.f < 19.f + 1.5f * h; s.alb = plein ? mix(ov_palette(int(h * 29.f)) * 0.62f, float3(0.05f), 0.6f * smoothstep(0.25f, 0.5f, abs(fract(p.z * 1.75f) - 0.5f))) : float3(0.010f); s.rug = 0.5f; } } }
        else if (m == 15) { s.alb = float3(0.56f, 0.53f, 0.48f); s.rug = 0.9f; s.fin = 0.2f; }
        else if (m == 16) { const float2 q = float2(p.x, p.z + 0.8f * p.y) / 13.f, u = fract(float2(q.x + q.y, q.x - q.y)) - 0.5f; s.alb = mix(float3(0.215f, 0.088f, 0.052f), float3(0.42f, 0.36f, 0.27f), smoothstep(0.10f + 0.06f * g, 0.06f, abs(abs(u.x) + abs(u.y) - 0.30f))); s.rug = 0.92f; }
        else if (m == 17) { s.alb = float3(0.030f, 0.030f, 0.036f); s.rug = 0.30f; s.f0 = 0.06f; }
        else if (m == 18) { const float3 q = p - float3(-150.f, 61.f, -92.f); const float y = q.y / 33.f, x = dot(q.xz, normalize(float2(-d.z, d.x))) / 6.f; float b = 0.f; for (int i = 0; i < 6; ++i) { const float h = float(i), yb = i == 0 ? 0.02f : 0.52f + 0.48f * sin(T * (0.20f + 0.045f * h) + h * 2.1f), xb = 0.32f * sin(T * 0.27f + h * 4.f), rb = i == 0 ? 0.20f : 0.105f + 0.020f * h; b += rb * rb / (0.14f * (x - xb) * (x - xb) * 0.5f + (y - yb) * (y - yb) + 0.002f); }
            const float cire = smoothstep(0.85f, 1.25f, b); s.alb = float3(0.05f); s.emis = (ovMatin ? 0.10f : 1.f) * mix(float3(0.92f, 0.33f, 0.44f) * (0.85f - 0.35f * y), float3(1.f, 0.68f, 0.27f) * (2.1f - 0.7f * y), cire) * (0.55f + 0.45f * sqrt(saturate(1.f - x * x))); s.rug = 0.08f; }
        else if (m == 20) { float2 c = p.xz - float2(-170.f, 26.f); const float r = length(c), a = atan2(c.y, c.x); s.alb = r < 5.f ? mix(float3(0.60f, 0.26f, 0.05f), float3(0.55f, 0.48f, 0.34f), step(0.5f, fract((a + T * 3.49f) / ov_tau * 2.f))) : float3(0.012f); s.rug = 0.22f; s.f0 = 0.06f; s.emis = r < 5.f ? float3(0.f) : float3(0.16f, 0.09f, 0.07f) * pow(abs(cos(a - 0.6f)), 26.f) * (0.7f + 0.3f * sin(r * 9.f)); }
        else if (m == 21) { s.alb = float3(0.045f, 0.040f, 0.040f); if (n.x > 0.6f) { const float r1 = length(p.yz - float2(64.f, 84.f)), r2 = length(p.yz - float2(83.f, 84.f)); s.alb = mix(s.alb, float3(0.095f), ov_trait(r1 - 9.5f, 0.7f, g + 0.1f) + ov_trait(r2 - 4.2f, 0.5f, g + 0.1f)); s.alb *= r1 < 9.f ? 0.35f + 0.65f * smoothstep(2.f, 9.f, r1) : r2 < 4.f ? 0.5f : 1.f; } }
        else if (m == 23) { s.alb = p.x < -100.f ? float3(0.36f, 0.145f, 0.070f) : float3(0.54f, 0.50f, 0.42f); s.rug = 0.28f; }
        else if (m == 24) { s.alb = float3(0.050f, 0.150f, 0.045f); s.rug = 0.45f; s.fin = 0.6f; }
        else if (m == 25) { s.alb = float3(0.42f, 0.41f, 0.38f); s.rug = 0.5f; }
        else if (m == 26) { s.alb = float3(0.36f, 0.175f, 0.060f) * (0.85f + 0.3f * ov_n2(p.xy * 2.f)); s.rug = 0.95f; s.fin = 0.8f; }
        else if (m == 27) { s.alb = float3(0.015f); s.rug = 0.12f; float2 q = ov_rot(p.xz - float2(50.f, 44.f), 0.5f); if (n.y > 0.7f && abs(q.x) < 3.3f && abs(q.y) < 7.1f) { const float l = step(0.35f, fract(q.y * 0.55f)) * step(abs(q.x + 0.6f * ov_h(float2(floor(q.y * 0.55f), 2.f))), 2.3f); s.emis = (ovMatin ? 0.04f : 1.f) * mix(float3(0.36f, 0.56f, 0.86f), float3(0.80f, 0.92f, 1.f), l) * 1.15f; } }
    } else if (ovScene == 1) {
        if (m == 30) { const float a = ov_n2(p.xz * 0.045f + 8.f), b = ov_n2(p.xz * 0.6f), r = length(p.xz - float2(0.f, 8.f)); const float2 q = p.xz / 6.5f + 1.3f * float2(ov_n2(p.xz * 0.3f), ov_n2(p.zx * 0.3f + 5.f)), c = floor(q), u = fract(q) - 0.5f; const float h = ov_h(c + 5.f); const float2 v = ov_rot(u, h * 6.3f) * float2(1.f, 1.9f); const float feuille = smoothstep(0.42f, 0.34f, length(v)) * step(0.42f, h) * net;
            const float mousse = smoothstep(0.42f, 0.60f, a + 0.25f * (b - 0.5f)); s.alb = mix(float3(0.075f, 0.047f, 0.027f), float3(0.044f, 0.088f, 0.020f), mousse) * (0.55f + 0.9f * b); s.alb = mix(s.alb, mix(float3(0.23f, 0.105f, 0.030f), float3(0.19f, 0.135f, 0.045f), fract(h * 9.f)) * (0.6f + 0.8f * fract(h * 5.f)) * (0.75f + 0.5f * smoothstep(0.01f, 0.05f, abs(v.y))), feuille * (1.f - 0.6f * mousse)); s.rug = mix(0.85f, 0.42f, feuille); s.f0 = 0.035f;
            n = normalize(n + 0.8f * net * float3(b - 0.5f, 0.f, ov_n2(p.zx * 0.6f + 3.f) - 0.5f) + 0.5f * feuille * float3(v.x, 0.f, v.y));
            if (e > 0.f && r < 210.f * e + 6.f) { const float w = 1.f - abs(2.f * ov_n2(p.xz * 0.060f + 0.8f * ov_n2(p.xz * 0.14f)) - 1.f), w2 = 1.f - abs(2.f * ov_n2(p.xz * 0.17f + 4.f) - 1.f), av = smoothstep(210.f * e + 6.f, 210.f * e - 40.f, r); // le mycélium s'allume, de lui vers les arbres
            s.emis = float3(0.10f, 0.62f, 0.50f) * av * e * (0.85f * pow(w, 22.f) + 0.40f * pow(w2, 18.f)) * (0.65f + 0.35f * sin(r * 0.07f - T * 2.2f)); } }
        else if (m == 31) { float3 q = p - float3(104.f, 0.f, -158.f); q.xz = ov_rot(q.xz, -0.16f); const float arc = min(abs(q.z - q.x * 0.72f), abs(q.z + q.x * 0.72f)), porte = ov_trait(abs(q.x) - 30.f * sqrt(saturate(1.f - q.y / 84.f)), 1.1f, 0.6f) * step(0.f, q.z) * step(q.y, 84.f); s.alb = float3(0.44f, 0.200f, 0.050f); s.rug = 0.8f; s.fin = 0.7f;
            const float lampe = length((q - float3(-14.f, 16.f, 40.f)) * float3(1.f, 0.9f, 0.6f)), tissu = ov_n2(float2(atan2(q.z, q.x) * 26.f, q.y * 0.05f + 3.f)), dedans = (0.16f + 1.05f * exp(-lampe * lampe / 2300.f)) * (0.74f + 0.40f * tissu); const float2 sac = q.xy - float2(24.f, 15.f); const float ombre = smoothstep(3.f, -3.f, min(max(abs(sac.x) - 11.f, abs(sac.y) - 14.f), length(sac - float2(0.f, 17.f)) - 5.f)) * step(0.f, q.z);
            s.emis = (ovMatin ? 0.f : 1.f) * float3(1.f, 0.47f, 0.15f) * 0.86f * dedans * (1.f - 0.62f * exp(-arc * arc / 3.5f)) * (1.f - 0.70f * porte) * (1.f - 0.45f * ombre) * (1.f - 0.35f * ov_trait(abs(q.x) - 0.f, 0.5f, 0.4f) * step(0.f, q.z) * step(q.y, 84.f)); }
        else if (m == 32) { const float r = 1.f - abs(2.f * ov_n3(p * float3(0.22f, 0.050f, 0.22f)) - 1.f), h = ov_n3(p * float3(0.05f, 0.02f, 0.05f) + 3.f); s.alb = mix(float3(0.030f, 0.023f, 0.018f), float3(0.120f, 0.092f, 0.068f), r) * (0.7f + 0.6f * h); s.alb = mix(s.alb, float3(0.040f, 0.082f, 0.020f), smoothstep(0.50f, 0.72f, h + 0.45f * exp(-max(p.y, 0.f) / 34.f) + 0.12f * n.y)); s.rug = 0.9f; }
        else if (m == 33) { const float2 c = floor(p.xz / float2(37.f, 41.f) + 0.5f); const float h = ov_h(c + 23.f); const bool chap = n.y > 0.05f || length(n.xz) < 0.98f; const float3 tete = h < 0.45f ? float3(0.46f, 0.110f, 0.035f) : h < 0.75f ? float3(0.34f, 0.195f, 0.080f) : float3(0.17f, 0.12f, 0.30f);
            s.alb = n.y > 0.12f ? tete : float3(0.46f, 0.40f, 0.29f); if (h < 0.45f && n.y > 0.12f) { const float2 q = p.xz * 0.62f, k = floor(q), u = fract(q) - 0.5f - 0.25f * (float2(ov_h(k + 2.f), ov_h(k + 6.f)) - 0.5f); s.alb = mix(s.alb, float3(0.56f, 0.52f, 0.42f), smoothstep(0.30f, 0.20f, length(u)) * net); } s.rug = 0.38f; s.fin = 0.6f; (void)chap;
            const float3 lu = h < 0.45f ? float3(1.f, 0.46f, 0.20f) : h < 0.75f ? float3(0.36f, 0.95f, 0.62f) : float3(0.50f, 0.42f, 1.f); s.emis = lu * e * (n.y < 0.12f ? 0.95f : 0.24f) * (0.75f + 0.25f * sin(T * 2.f + 9.f * h)); }
        else if (m == 34) { s.alb = float3(0.045f, 0.060f, 0.050f); s.rug = 0.38f; s.f0 = 0.10f; }
        else { const float3 q = p - float3(-54.f, 12.f, 20.f); s.alb = float3(0.05f); s.rug = 0.1f; s.emis = (ovMatin ? 0.05f : 1.f) * float3(1.f, 0.74f, 0.38f) * (0.55f + 2.4f * exp(-pow(dot(q.xz, normalize(float2(-d.z, d.x))) / 1.7f, 2.f) - pow((q.y + 1.f) / 4.2f, 2.f))); }
    } else if (ovScene == 2) {
        if (m == 40) { const float a = ov_n2(p.xz * 0.05f), b = ov_n2(p.xz * 2.1f), mouille = smoothstep(-8.f, -17.f, p.y); s.alb = mix(float3(0.300f, 0.222f, 0.142f), float3(0.375f, 0.290f, 0.190f), a) * (0.78f + 0.42f * b * net); s.alb = mix(s.alb, float3(0.095f, 0.080f, 0.062f), mouille); s.rug = mix(0.88f, 0.16f, mouille); s.f0 = 0.04f; const float r = length(p.xz - float2(-84.f, 58.f)); s.alb *= mix(0.22f, 1.f, smoothstep(16.f, 44.f, r + 9.f * (a - 0.5f)));
            n = normalize(n + (1.f - mouille) * net * float3(ov_n2(p.xz * 0.9f) - 0.5f, 0.f, ov_n2(p.zx * 0.9f + 7.f) - 0.5f) * 0.6f); }
        else if (m == 41) { s.alb = float3(0.135f, 0.125f, 0.115f) * (0.6f + 0.7f * ov_n3(p * 0.4f)); s.rug = 0.85f; }
        else if (m == 42) { const float3 q = p - float3(-84.f, 0.f, 58.f); const float b = exp(-dot(q.xz, q.xz) / 120.f); s.alb = float3(0.045f, 0.034f, 0.028f); s.rug = 0.95f; const float cr = 1.f - abs(2.f * ov_n3(p * 0.55f) - 1.f); s.emis = (ovMatin ? 0.10f : 1.f) * float3(1.f, 0.48f, 0.13f) * b * (0.25f + 1.8f * pow(cr, 5.f)) * (0.8f + 0.2f * sin(T * 1.9f + p.x)); }
        else if (m == 43) { float3 q = p - ovPoste; q.xz = ov_rot(q.xz, -0.62f); s.alb = float3(0.062f, 0.058f, 0.060f); s.rug = 0.4f; if (q.z > 7.4f) { const float r = length(float2(abs(q.x) - 16.f, q.y + 1.f)); s.alb = mix(s.alb, float3(0.30f), ov_trait(r - 9.2f, 0.6f, 0.15f + g) + ov_trait(r - 3.f, 0.4f, 0.15f + g)); s.alb *= r < 9.f ? 0.45f + 0.5f * smoothstep(0.f, 9.f, r) : 1.f;
                if (abs(q.y - 10.4f) < 1.5f && abs(q.x) < 25.f) s.emis = (ovMatin ? 0.12f : 0.75f) * (q.x < -8.4f ? float3(0.80f, 0.20f, 0.12f) : q.x < 8.4f ? float3(0.90f, 0.62f, 0.12f) : float3(0.10f, 0.58f, 0.20f)); if (abs(q.x) < 5.f && abs(q.y + 2.f) < 4.5f) s.emis = float3(0.95f, 0.66f, 0.28f) * 0.35f * step(0.3f, fract(q.y * 0.7f)); } }
        else if (m == 44) { s.alb = float3(0.30f); s.rug = 0.2f; s.f0 = 0.5f; }
        else if (m == 45) { const float a = fract(p.y / 11.f + 0.15f * ov_n2(p.xz * 0.2f)); s.alb = mix(float3(0.070f, 0.052f, 0.038f), float3(0.190f, 0.145f, 0.100f), a * (0.5f + 0.8f * ov_n3(p * float3(0.5f, 0.12f, 0.5f)))); s.rug = 0.92f; }
        else { const float3 q = ov_planche(p); s.alb = float3(0.54f, 0.50f, 0.42f); const float x = q.x + 5.f * sin(q.y * 0.028f); s.alb = abs(x) < 2.f ? float3(0.52f, 0.32f, 0.05f) : abs(x + 5.f) < 1.9f ? float3(0.42f, 0.10f, 0.04f) : abs(x - 5.f) < 1.9f ? float3(0.05f, 0.24f, 0.08f) : s.alb; s.rug = 0.22f; }
    } else if (ovScene == 3) {
        if (m == 50) { const float k = floor(p.x / 17.f), v = ov_fbm(float2(p.x * 0.6f + 9.f * k, p.z * 0.04f)); s.alb = mix(float3(0.034f, 0.021f, 0.015f), float3(0.100f, 0.058f, 0.036f), v) * mix(0.3f, 1.f, smoothstep(0.f, 0.4f + g, 17.f * min(fract(p.x / 17.f), 1.f - fract(p.x / 17.f)))); s.rug = 0.32f; }
        else if (m == 51) { float2 c = p.xz - float2(0.f, 12.f); const float r = length(c), a0 = atan2(c.y, c.x) + 0.10f * e * sin(r * 0.05f - T * 0.8f), pas = ov_tau / 12.f, a = abs(fmod(a0 + ov_tau, pas) - 0.5f * pas); const float2 u = r * float2(cos(a), sin(a)); const float w = 0.55f + 0.04f * g;
            float l = 0.f; for (int i = 0; i < 4; ++i) { const float R = 26.f + 32.f * float(i); l = max(l, ov_trait(length(u - float2(R, 0.f)) - 17.f - 2.f * float(i), w, 0.4f + g)); l = max(l, ov_trait(r - R - 15.f, w, 0.4f + g)); } l = max(l, ov_trait(dot(u, float2(cos(0.5f * pas), sin(0.5f * pas))) * 0.f + abs(u.y) - 0.2f * r, w, 0.4f + g) * 0.7f);
            const float z = floor(r / 21.f), h = ov_h(float2(z, 3.f)); const float3 fond = r > 143.f ? float3(0.30f, 0.17f, 0.050f) : z < 1.f ? float3(0.26f, 0.13f, 0.035f) : fmod(z, 3.f) < 0.5f ? float3(0.175f, 0.036f, 0.040f) : fmod(z, 3.f) < 1.5f ? float3(0.038f, 0.044f, 0.120f) : float3(0.105f, 0.030f, 0.085f); s.alb = mix(fond, float3(0.42f, 0.27f, 0.085f), 0.85f * l) * (0.72f + 0.45f * ov_n2(p.xz * 1.8f)); s.rug = 0.93f; (void)h;
            const float av = smoothstep(170.f * e + 4.f, 170.f * e - 34.f, r); s.emis = mix(float3(1.f, 0.62f, 0.22f), ov_teinte(r * 0.006f - T * 0.16f), 0.65f) * l * av * e * (0.55f + 0.30f * sin(r * 0.13f - T * 3.f)); } // le tapis s'allume, trait par trait
        else if (m == 52) { const float2 c = p.xz - float2(0.f, 12.f); float a = atan2(c.y, c.x); if (a < 1.62f) a += ov_tau; const float3 b = f.bougies[clamp(int((a - 1.62f) / 5.05f * float(ovNbBougies)), 0, ovNbBougies - 1)].xyz; s.alb = float3(0.62f, 0.50f, 0.33f); s.rug = 0.45f; s.emis = (ovMatin ? 0.f : 1.f) * float3(1.f, 0.56f, 0.21f) * (0.10f + 1.25f * exp(-max(b.y + 1.f - p.y, 0.f) / 3.4f)); }
        else if (m == 53) s.alb = float3(0.01f);
        else if (m == 54) { const float2 e0 = p.xz - float2(6.f, 6.f); const float an = atan2(e0.y, e0.x); const float2 w = float2(an * 254.f, p.y), q = (w - float2(0.f, 18.f)) / 88.f; const float2 k = floor(q), u = (fract(q) - 0.5f) * 2.f; float l = 0.f; for (int i = 0; i < 7; ++i) { const float b = float(i) * ov_tau / 6.f; const float2 o = i == 6 ? float2(0.f) : 0.33f * float2(cos(b + 0.3f * e * sin(T * 0.6f)), sin(b + 0.3f * e * sin(T * 0.6f))); l = max(l, ov_trait(length(u - o) - 0.33f, 0.010f, 0.012f + 0.010f * g)); } l = max(l, ov_trait(length(u) - 0.70f, 0.014f, 0.012f + 0.010f * g)); // la fleur de vie, au fil d'or
            s.alb = mix(fmod(abs(k.x), 2.f) < 0.5f ? float3(0.155f, 0.030f, 0.042f) : float3(0.040f, 0.036f, 0.120f), float3(0.42f, 0.27f, 0.09f), 0.75f * l) * (0.8f + 0.3f * ov_n2(w * float2(0.9f, 0.3f))); s.rug = 0.9f; s.emis = ov_teinte(0.12f * k.x + 0.1f * T + 0.2f * length(u)) * l * e * 0.42f + (ovMatin ? 0.f : 1.f) * s.alb * float3(1.f, 0.56f, 0.27f) * (0.75f * exp(-max(p.y, 0.f) / 95.f) + 0.10f) * (0.7f + 0.3f * sin(an * 34.f)); }
        else if (m == 55 || m == 56) { s.alb = (m == 55 ? float3(0.32f, 0.155f, 0.030f) : float3(0.050f, 0.120f, 0.120f)) * (0.8f + 0.35f * ov_n2(p.xz * 1.5f)); s.rug = 0.94f; }
        else { s.alb = float3(0.40f, 0.235f, 0.070f); s.rug = 0.26f; s.f0 = 0.55f; }
    } else {
        const float hum = ov_n2(float2(p.x + p.z, p.y) * 0.05f);
        if (m == 60) { const float2 q = p.xz / 21.f, k = floor(q), u = fract(q); const float j = min(min(u.x, 1.f - u.x), min(u.y, 1.f - u.y)) * 21.f, h = ov_h(k + 3.f); s.alb = fract((k.x + k.y) * 0.5f) > 0.25f ? float3(0.40f, 0.42f, 0.385f) : float3(0.024f, 0.028f, 0.028f); s.alb *= 0.80f + 0.30f * h; s.alb = mix(float3(0.060f, 0.062f, 0.052f), s.alb, smoothstep(0.15f, 0.42f + g, j)); const float flaque = smoothstep(0.52f, 0.60f, ov_n2(p.xz * 0.028f + 2.f)); s.rug = mix(0.24f + 0.2f * h, 0.045f, flaque); s.f0 = 0.05f; s.alb *= mix(1.f, 0.62f, flaque); n = normalize(n + 0.05f * (1.f - flaque) * float3(h - 0.5f, 0.f, fract(h * 7.f) - 0.5f)); }
        else if (m == 61 || m == 62) { const float2 w = m == 61 ? p.xy : p.zy, q = w / 15.2f, k = floor(q), u = fract(q); const float j = min(min(u.x, 1.f - u.x), min(u.y, 1.f - u.y)) * 15.2f, h = ov_h(k + 41.f); 
            if (w.y < 152.f) { s.alb = float3(0.365f, 0.425f, 0.385f) * (0.84f + 0.26f * h); if (w.y > 136.8f) s.alb = float3(0.035f, 0.080f, 0.070f); s.alb = mix(float3(0.095f, 0.090f, 0.070f), s.alb, smoothstep(0.14f, 0.40f + g, j)); const float fe = abs(ov_n2(w * 0.35f + h * 20.f) - 0.5f); if (h > 0.92f) s.alb *= mix(0.40f, 1.f, smoothstep(0.f, 0.045f + 0.03f * g, fe)); s.rug = 0.16f + 0.15f * h; s.f0 = 0.05f; const float2 v = (float2(h, fract(h * 13.f)) - 0.5f) * 0.05f; n = normalize(n + (m == 61 ? float3(v, 0.f) : float3(0.f, v.yx))); }
            else { s.alb = float3(0.215f, 0.245f, 0.215f) * (0.75f + 0.4f * hum); s.rug = 0.9f; }
            s.alb *= mix(1.f, 0.60f, smoothstep(0.46f, 0.80f, 0.62f * ov_n2(w * float2(0.022f, 0.012f) + 6.f) + 0.26f * ov_n2(w * float2(0.061f, 0.027f) + 1.f) + 0.12f * ov_n2(w * float2(0.17f, 0.05f)) + 0.18f * exp(-w.y / 20.f))); } // des traînées d'humidité
        else if (m == 63) { s.alb = float3(0.56f, 0.585f, 0.550f) * (0.88f + 0.16f * hum); s.alb = mix(s.alb, float3(0.23f, 0.125f, 0.060f), 0.55f * smoothstep(0.62f, 0.80f, ov_n2(float2((p.x + p.z) * 0.13f, p.y * 0.022f)))); s.rug = 0.11f; s.f0 = 0.05f; }
        else if (m == 64) { s.alb = float3(0.33f, 0.40f, 0.385f) * (0.85f + 0.25f * hum); s.rug = 0.28f; s.fin = 0.9f; float2 q = float2(p.x - 58.f - 4.f * sin(T * 0.5f), p.y - 24.f) * 1.12f; // derrière le rideau, quelqu'un
            float o = length((q - float2(0.f, 98.f)) / float2(9.5f, 12.f)) - 1.f; o = min(o * 9.f, max(abs(q.x) - mix(20.f, 13.f, saturate((92.f - q.y) / 100.f)), q.y - 84.f)); s.alb *= mix(1.f, 0.08f, smoothstep(7.f, -5.f, o) * (0.30f + 0.70f * e) * (ovMatin ? 0.f : 1.f)); s.emis = ovMatin ? float3(0.f) : float3(0.100f, 0.140f, 0.125f) * 1.15f * (1.f - smoothstep(9.f, -4.f, o)) * exp(-pow((p.y - 120.f) / 90.f, 2.f)); }
        else if (m == 65) { s.alb = float3(0.42f, 0.45f, 0.44f); s.rug = 0.18f; s.f0 = 0.6f; }
        else if (m == 66) { const float2 q = (p.zy - float2(34.f, 146.f)); s.alb = float3(0.012f); s.rug = 0.05f; s.f0 = 0.55f; float fe = 1e3f; for (int i = 0; i < 6; ++i) { const float a = 0.4f + 1.05f * float(i), b = 3.f * ov_n2(float2(length(q) * 0.2f, float(i))); fe = min(fe, abs(dot(q - float2(6.f, 10.f), float2(-sin(a), cos(a))) + b - 1.5f) + 60.f * step(dot(q - float2(6.f, 10.f), float2(cos(a), sin(a))), 0.f)); }
            const float3 r = reflect(d, n); const float2 u = q - r.zy / max(r.x, 0.2f) * -30.f; s.emis = float3(0.060f, 0.090f, 0.080f) * (0.5f + 0.7f * ov_n2(u * 0.03f)) + float3(0.30f, 0.38f, 0.35f) * 0.5f * smoothstep(0.35f + g, 0.10f, fe); s.emis *= ovMatin ? 2.2f : 1.f; }
        else if (m == 67) { s.alb = float3(0.3f); s.emis = ovMatin ? float3(0.05f) : float3(0.80f, 1.f, 0.92f) * 2.3f; }
        else { s.alb = float3(0.36f, 0.30f, 0.235f) * (0.7f + 0.5f * ov_n2(p.xz * 1.4f)); s.rug = 0.95f; }
    }
    return s;
}

// ── La lumière de chaque lieu : trois lampes, et ce que rendent le plafond et le sol. ──
constant float3 ovFace[10] = {float3(0.150f, 0.140f, 0.170f), float3(0.330f, 0.270f, 0.190f), float3(0.225f, 0.170f, 0.135f), float3(0.235f, 0.135f, 0.070f), float3(0.150f, 0.190f, 0.180f), float3(0.160f, 0.130f, 0.110f), float3(0.120f, 0.130f, 0.110f), float3(0.130f, 0.120f, 0.130f), float3(0.130f, 0.100f, 0.090f), float3(0.120f, 0.130f, 0.130f)};
struct OvLum { float3 p[3], c[3]; float r[3]; float3 haut, bas; };
static OvLum ov_lumieres(thread const OvFilm& f) {
    OvLum l; const float T = f.temps, feu = 1.f + 0.07f * sin(T * 7.1f) + 0.05f * sin(T * 11.7f + 1.f) + 0.04f * sin(T * 4.3f + 2.f);
    if (ovMatin) {
        const float3 or_ = float3(1.f, 0.66f, 0.34f);
        if (ovScene == 0) { l.p[0] = float3(222.f, 474.f, -730.f); l.c[0] = or_ * 2.9f; l.r[0] = 1e5f; l.p[1] = float3(42.f, 150.f, -110.f); l.c[1] = float3(0.66f, 0.66f, 0.76f) * 1.7f; l.r[1] = 210.f; l.p[2] = float3(190.f, 190.f, 240.f); l.c[2] = float3(0.46f, 0.46f, 0.52f) * 1.5f; l.r[2] = 420.f; l.haut = float3(0.330f, 0.310f, 0.320f); l.bas = float3(0.300f, 0.215f, 0.150f); }
        else if (ovScene == 1) { l.p[0] = float3(-900.f, 560.f, -1500.f); l.c[0] = or_ * 2.7f; l.r[0] = 1e5f; l.p[1] = float3(300.f, 900.f, 500.f); l.c[1] = float3(0.42f, 0.52f, 0.56f) * 0.8f; l.r[1] = 1e5f; l.p[2] = float3(-60.f, 40.f, 40.f); l.c[2] = float3(0.f); l.r[2] = 50.f; l.haut = float3(0.150f, 0.185f, 0.170f); l.bas = float3(0.070f, 0.075f, 0.040f); }
        else if (ovScene == 2) { l.p[0] = float3(-1300.f, 330.f, -1200.f); l.c[0] = or_ * 3.0f; l.r[0] = 1e5f; l.p[1] = float3(600.f, 900.f, 500.f); l.c[1] = float3(0.52f, 0.52f, 0.66f) * 0.75f; l.r[1] = 1e5f; l.p[2] = float3(-84.f, 12.f, 58.f); l.c[2] = float3(1.f, 0.5f, 0.2f) * 0.12f; l.r[2] = 40.f; l.haut = float3(0.250f, 0.235f, 0.265f); l.bas = float3(0.165f, 0.120f, 0.085f); }
        else if (ovScene == 3) { l.p[0] = float3(170.f, 190.f, -170.f); l.c[0] = or_ * 3.4f; l.r[0] = 300.f; l.p[1] = float3(120.f, 170.f, 150.f); l.c[1] = float3(0.50f, 0.50f, 0.58f) * 1.3f; l.r[1] = 320.f; l.p[2] = float3(0.f, 90.f, 0.f); l.c[2] = float3(0.f); l.r[2] = 90.f; l.haut = float3(0.215f, 0.190f, 0.200f); l.bas = float3(0.190f, 0.120f, 0.085f); }
        else { l.p[0] = float3(150.f, 190.f, -90.f); l.c[0] = float3(1.f, 0.70f, 0.46f) * 3.0f; l.r[0] = 230.f; l.p[1] = float3(120.f, 170.f, 190.f); l.c[1] = float3(0.52f, 0.60f, 0.72f); l.r[1] = 230.f; l.p[2] = float3(-140.f, 180.f, 34.f); l.c[2] = float3(0.f); l.r[2] = 90.f; l.haut = float3(0.165f, 0.170f, 0.180f); l.bas = float3(0.100f, 0.095f, 0.085f); }
        return l;
    }
    if (ovScene == 0) { // la lampe à lave derrière lui, la lune à la fenêtre, le téléphone par terre
        l.p[0] = float3(-136.f, 88.f, -78.f); l.c[0] = float3(1.f, 0.62f, 0.38f) * 5.2f; l.r[0] = 84.f; l.p[1] = float3(42.f, 152.f, -112.f); l.c[1] = float3(0.50f, 0.64f, 1.f) * 4.2f; l.r[1] = 104.f; l.p[2] = float3(58.f, 20.f, 62.f); l.c[2] = float3(0.60f, 0.78f, 1.f) * 2.6f; l.r[2] = 46.f; l.haut = float3(0.140f, 0.146f, 0.190f); l.bas = float3(0.125f, 0.092f, 0.080f);
    } else if (ovScene == 1) { l.p[0] = float3(-51.f, 21.f, 24.f); l.c[0] = float3(1.f, 0.66f, 0.32f) * 2.7f * (0.5f + 0.5f * feu); l.r[0] = 46.f; l.p[1] = float3(-700.f, 1100.f, -900.f); l.c[1] = float3(0.34f, 0.50f, 0.80f) * 0.62f; l.r[1] = 1e5f; l.p[2] = float3(84.f, 46.f, -96.f); l.c[2] = float3(1.f, 0.50f, 0.18f) * 1.5f; l.r[2] = 58.f; l.haut = float3(0.036f, 0.058f, 0.082f); l.bas = float3(0.030f, 0.032f, 0.020f);
    } else if (ovScene == 2) { l.p[0] = float3(-80.f, 25.f, 58.f) + float3(1.4f * sin(T * 5.f), 1.5f * sin(T * 6.3f), 0.f); l.c[0] = float3(1.f, 0.62f, 0.31f) * 3.7f * feu; l.r[0] = 54.f; l.p[1] = float3(-1500.f, 900.f, -1050.f); l.c[1] = float3(0.40f, 0.54f, 0.86f) * 0.72f; l.r[1] = 1e5f; l.p[2] = float3(84.f, 26.f, -26.f); l.c[2] = float3(0.55f, 0.75f, 0.25f) * 0.35f; l.r[2] = 30.f; l.haut = float3(0.042f, 0.056f, 0.100f); l.bas = float3(0.040f, 0.032f, 0.028f);
    } else if (ovScene == 3) { l.p[0] = float3(-78.f, 27.f, 66.f); l.c[0] = float3(1.f, 0.60f, 0.27f) * 2.5f * (0.4f + 0.6f * feu); l.r[0] = 58.f; l.p[1] = float3(84.f, 27.f, -34.f); l.c[1] = float3(1.f, 0.57f, 0.24f) * 2.3f * (1.6f - 0.6f * feu); l.r[1] = 58.f; l.p[2] = float3(-58.f, 25.f, -76.f); l.c[2] = float3(1.f, 0.55f, 0.24f) * 1.5f; l.r[2] = 54.f; l.haut = float3(0.062f, 0.042f, 0.050f); l.bas = float3(0.090f, 0.052f, 0.032f);
        l.c[2] += ov_teinte(T * 0.16f) * f.effet * 0.4f;
    } else { const float v = 1.f - 0.13f * smoothstep(0.90f, 0.985f, sin(T * 1.7f)) - 0.06f * smoothstep(0.86f, 0.97f, sin(T * 2.9f + 1.f)); // le néon hésite, sans jamais claquer
        l.p[0] = float3(-138.f, 187.f, 34.f); l.c[0] = float3(0.74f, 1.f, 0.90f) * 4.6f * v; l.r[0] = 92.f; l.p[1] = float3(170.f, 70.f, -120.f); l.c[1] = float3(1.f, 0.62f, 0.34f) * 1.0f; l.r[1] = 90.f; l.p[2] = float3(60.f, 120.f, 160.f); l.c[2] = float3(0.30f, 0.42f, 0.44f) * 0.55f; l.r[2] = 150.f; l.haut = float3(0.060f, 0.080f, 0.075f); l.bas = float3(0.040f, 0.048f, 0.045f);
    }
    return l;
}
// Au matin, le soleil n'entre que par la fenêtre : ce qu'elle laisse passer jusqu'à p.
static float ov_rayon(float3 p) {
    if (!ovMatin) return 1.f;
    if (ovScene == 0) { const float2 v = p.xy + float2(0.30f, 0.54f) * (p.z + 130.f) - float2(42.f, 150.f); const float b = max(abs(v.x) - 48.f, abs(v.y) - 56.f); return smoothstep(5.f, -5.f, b) * smoothstep(1.2f, 3.f, abs(v.x)) * smoothstep(1.2f, 3.f, abs(v.y - 12.f)); }
    return 1.f;
}
static float ov_porte(float x, float r) { if (r > 1e4f) return 1.f; const float w = x / (4.2f * r), a = saturate(1.f - w * w * w * w); return a * a / (1.f + x * x / (r * r)); }
static float3 ov_brdf(float3 n, float3 v, float3 l, thread const OvMat& s, float peau) {
    const float nl = dot(n, l), nv = max(dot(n, v), 0.04f); const float3 h = normalize(l + v); const float nh = saturate(dot(n, h)), vh = saturate(dot(v, h)), a = max(s.rug * s.rug, 0.004f), a2 = a * a, q = nh * nh * (a2 - 1.f) + 1.f;
    const float sp = a2 / (3.1416f * q * q) * (0.25f / mix(max(saturate(nl) * nv, 0.01f), 1.f, 0.5f * a)) * (s.f0 + (1.f - s.f0) * pow(1.f - vh, 5.f)) * saturate(nl * 3.f); const float x = saturate((nl + 0.42f) / 1.42f);
    float3 c = s.alb * mix(float3(saturate(nl)), pow(float3(x), float3(1.25f, 1.9f, 2.3f)), peau) + min(sp * saturate(nl), 6.f) * mix(float3(1.f), s.alb / max(max(s.alb.r, s.alb.g), max(s.alb.b, 0.05f)), step(0.3f, s.f0));
    return c + s.alb * s.fin * 0.55f * saturate(-nl) * (0.6f + 0.4f * saturate(-dot(v, l)));
}

// ── Les flammes : un voile de lumière qui fait face à l'œil. b : la mèche, h : hauteur, r : largeur. ──
static float3 ov_flamme(float3 o, float3 d, float t, float3 b, float h, float r, float T, float g) {
    const float3 w = b - o; const float a = max(dot(d.xz, d.xz), 1e-4f), s = dot(w.xz, d.xz) / a; if (s < 8.f || s > t + 3.f) return float3(0.f);
    const float3 p = o + d * s - b; float x = dot(p.xz, normalize(float2(d.z, -d.x))); const float y = p.y / h; const float y0 = y - 0.45f; const float gl = exp(-(x * x + y0 * y0 * h * h) / (h * h * 2.2f)); if (y < -0.3f || y > 1.6f) return float3(1.f, 0.55f, 0.20f) * 0.10f * gl;
    x += r * (0.55f * sin(T * 3.7f + g * 20.f + y * 2.6f) + 0.20f * sin(T * 9.1f + g * 9.f + y * 5.f)) * max(y, 0.f); const float l = r * 1.25f * sqrt(max(y, 0.f)) * pow(max(1.f - y, 0.f), 0.75f) * 1.6f + 0.02f; const float f = smoothstep(1.f, 0.25f, abs(x) / l) * smoothstep(-0.02f, 0.10f, y);
    return mix(float3(1.f, 0.46f, 0.13f), float3(1.f, 0.88f, 0.58f), smoothstep(0.25f, 0.95f, f) * smoothstep(1.05f, 0.35f, y)) * f * 2.1f + float3(0.12f, 0.26f, 0.80f) * 0.5f * smoothstep(0.20f, 0.f, y) * f + float3(1.f, 0.55f, 0.20f) * 0.16f * gl;
}
static float3 ov_brasier(float3 o, float3 d, float t, float T) { // le feu de camp, en six couches qui montent
    const float3 b = float3(-84.f, 3.f, 58.f); const float s0 = dot(b.xz - o.xz, d.xz) / max(dot(d.xz, d.xz), 1e-4f); if (s0 < 8.f) return float3(0.f); float3 c = float3(0.f); const float2 cote = normalize(float2(d.z, -d.x)); const float ecart = abs(dot(o.xz - b.xz, cote));
    if (ecart < 34.f) for (int i = 0; i < 6; ++i) { const float s = s0 + (float(i) - 2.5f) * 4.6f; if (s > t) continue; const float3 p = o + d * s - b; const float x = dot(p.xz, cote), y = p.y / 52.f; if (y < -0.05f || y > 1.5f || abs(x) > 34.f) continue; const float g = float(i) * 7.3f, n = ov_n2(float2(x * 0.075f + g, p.y * 0.050f - T * 2.3f)), n2 = ov_n2(float2(x * 0.17f - g, p.y * 0.10f - T * 3.6f));
        const float l = (1.f - 0.10f * abs(float(i) - 2.5f)) * 17.f * pow(max(1.f - y, 0.f), 0.65f) * (0.45f + 1.0f * n), f = smoothstep(1.f, 0.30f, abs(x + 9.f * (n2 - 0.5f) * y) / max(l, 0.5f)) * smoothstep(0.05f, 0.35f, n + 0.55f - y) * smoothstep(0.98f, 0.70f, y); c += mix(float3(1.f, 0.40f, 0.10f), float3(1.f, 0.82f, 0.42f), f * smoothstep(0.75f, 0.1f, y)) * f * 0.46f; }
    const float3 q = o + d * s0 - b - float3(0.f, 18.f, 0.f); c += float3(1.f, 0.50f, 0.17f) * 0.20f * exp(-dot(q, q) / 2600.f) * step(s0, t + 40.f);
    return c;
}

// ── Dehors. o, d : son repère. ──
static float3 ov_etoiles(float3 d) { float3 c = float3(0.f); for (int i = 0; i < 2; ++i) { const float3 q = d * (i == 0 ? 62.f : 135.f), k = floor(q), u = fract(q) - 0.5f; const float h = astS_sH(int3(k) + 17 * i); if (h > 0.93f) c += mix(float3(0.70f, 0.82f, 1.f), float3(1.f, 0.86f, 0.70f), fract(h * 91.f)) * exp(-dot(u, u) * (i == 0 ? 46.f : 30.f)) * (h - 0.93f) * (i == 0 ? 20.f : 9.f); } return c; }
constant float ovTrait = 0.0017f; // un pixel, en angle
static float2 ov_palme(float2 q, float a, float l, float g) { // une palme en contre-jour. Rend x : la feuille, y : la pointe des folioles, que le soleil traverse
    q = ov_rot(q, -a); const float x = q.x / l; if (x < -0.05f || x > 1.10f) return float2(0.f);
    const float y = q.y - l * (0.36f * x - 0.80f * x * x); float c = smoothstep(ovTrait, -ovTrait, abs(y) - l * 0.012f * max(1.f - x, 0.f)) * step(x, 1.f), fin = 0.f;
    for (int k = 0; k < 2; ++k) { // deux rangs de folioles : les longues pendent, les courtes se dressent
        const float bas = k == 0 ? 1.f : -1.f, dy = -bas * y; if (dy < -ovTrait) continue; const float xb = x - (k == 0 ? 0.55f : 0.95f) * dy / l; if (xb < 0.015f || xb > 0.995f) continue;
        const float v = xb * 27.f + 7.f * g + 0.37f * float(k), n = floor(v), h = ov_h(float2(n, 11.f * float(k) + 31.f * g + 3.f)), env = l * (k == 0 ? 0.34f : 0.15f) * pow(saturate(4.f * xb * (1.02f - xb)), 0.42f) * (0.66f + 0.48f * h), s = dy / max(env, 1e-4f); if (s > 1.f) continue;
        const float e = (abs(v - n - 0.5f + 0.42f * (h - 0.5f) * s) - 0.56f * pow(1.f - s, 0.62f)) * l / 27.f, f = smoothstep(ovTrait, -ovTrait, e); if (f > c) { c = f; fin = s; }
    }
    return float2(c, fin * c);
}
static float3 ov_palmier(float2 q, float h, float g, float T) { // q : depuis son pied ; h : sa taille. Rend la couverture, la part de feuille mince, le bord éclairé du tronc
    const float cote = g > 0.5f ? -1.f : 1.f, u = saturate(q.y / h), x = q.x - cote * h * (0.20f * u * u - 0.04f * u), anneau = abs(fract(u * 34.f) - 0.5f) * 2.f, w = h * (mix(0.0165f, 0.0095f, u) + 0.013f * exp(-u * 26.f)) * (0.95f + 0.09f * anneau);
    float3 r = float3(smoothstep(ovTrait, -ovTrait, abs(x) - w) * smoothstep(-ovTrait, ovTrait, q.y) * smoothstep(ovTrait, -ovTrait, q.y - h), 0.f, 0.f); r.z = r.x * smoothstep(0.35f, 1.f, x / max(w, 1e-4f)) * (0.55f + 0.45f * anneau);
    const float2 c = float2(q.x - cote * 0.16f * h, q.y - h); const float R = length(c) / h; if (R > 0.62f) return r;
    { const float coeur = smoothstep(ovTrait, -ovTrait, length(c / float2(1.f, 0.8f)) - 0.030f * h); r = mix(r, float3(1.f, 0.f, 0.f), coeur); for (int i = 0; i < 4; ++i) { const float a = 3.6f + 0.75f * float(i) + g; r = mix(r, float3(1.f, 0.f, 0.2f), smoothstep(ovTrait, -ovTrait, length(c - 0.034f * h * float2(cos(a), sin(a) - 0.35f)) - 0.0145f * h)); } } // le coeur, les noix de coco
    for (int i = 0; i < 13; ++i) { const float hi = ov_h(float2(float(i), 90.f + 9.f * g)), a = -0.80f + 0.395f * float(i) + 0.22f * (hi - 0.5f) + 0.035f * sin(T * 0.8f + float(i) * 1.7f + g * 9.f); const bool dos = cos(a) < 0.f;
        const float2 p = ov_palme(dos ? float2(-c.x, c.y) : c, dos ? 3.1416f - a : a, h * (0.46f + 0.10f * fract(hi * 7.f)), fract(hi * 13.f)); if (p.x > 0.f) { const float voile = p.x * (1.f - 0.75f * r.x); r.y = mix(r.y, p.y, voile); r.z *= 1.f - p.x; r.x = max(r.x, p.x); } }
    return r;
}
static float3 ov_cielPlage(float3 d, float T, bool reflet = false) {
    const float y = d.y; const float2 a = float2(atan2(dot(d, float3(-0.75f, 0.f, 0.66f)), dot(d, float3(-0.66f, 0.f, -0.75f))), asin(clamp(y, -1.f, 1.f))); float3 c;
    if (ovMatin) { c = ov_aube(saturate(y * 1.25f)) * 0.92f; const float2 s = a - float2(0.14f, 0.055f); const float r = length(s); c += float3(1.f, 0.70f, 0.36f) * (1.7f * smoothstep(0.050f, 0.044f, r) + 0.55f * exp(-r * 7.f) + 0.18f * exp(-r * 2.f)); if (reflet) return c; const float n = ov_fbm(float2(a.x * 2.4f + T * 0.006f, a.y * 11.f)); c = mix(c, float3(1.f, 0.62f, 0.44f) * (0.55f + 0.6f * exp(-r * 2.f)), 0.65f * smoothstep(0.50f, 0.80f, n) * smoothstep(0.02f, 0.12f, y)); return c; }
    c = mix(float3(0.070f, 0.088f, 0.160f), float3(0.010f, 0.016f, 0.050f), smoothstep(0.f, 0.55f, y)); if (reflet) return c; c += ov_etoiles(d) * smoothstep(0.02f, 0.22f, y); const float bande = exp(-pow(dot(d, normalize(float3(0.5f, 0.55f, -0.62f))) / 0.17f, 2.f)); c += float3(0.17f, 0.15f, 0.26f) * bande * (0.25f + 0.75f * ov_fbm(a * float2(4.f, 5.f) + 3.f)) * smoothstep(0.f, 0.3f, y);
    const float2 l = a - float2(-0.235f, 0.205f); const float r = length(l); c += float3(0.86f, 0.88f, 0.92f) * (0.66f * smoothstep(0.040f, 0.037f, r) * (0.62f + 0.62f * smoothstep(0.25f, 0.75f, 0.7f * ov_n2(l * 60.f + 3.f) + 0.3f * ov_n2(l * 170.f))) + 0.20f * exp(-r * 13.f) + 0.06f * exp(-r * 4.f)); const float n = ov_fbm(float2(a.x * 2.f + T * 0.008f, a.y * 9.f) + 20.f); return mix(c, float3(0.105f, 0.125f, 0.190f) * (0.6f + exp(-r * 4.f)), 0.6f * smoothstep(0.52f, 0.80f, n) * smoothstep(0.f, 0.15f, y));
}
static float3 ov_mer(float3 p, float3 d, float t, float T) { // p : sur l'eau
    const float s = dot(p.xz, float2(-0.66f, -0.75f)), u = dot(p.xz, float2(-0.75f, 0.66f)); const float loin = 1.f / (1.f + t * 0.0011f); float3 n = float3(0.f, 1.f, 0.f); n.xz += (float2(ov_n2(float2(u * 0.020f, s * 0.055f - T * 0.55f)), ov_n2(float2(u * 0.018f + 9.f, s * 0.050f - T * 0.48f))) - 0.5f) * 0.30f * loin + (float2(ov_n2(p.xz * 0.11f + T * 0.5f), ov_n2(p.zx * 0.11f - T * 0.4f)) - 0.5f) * 0.14f * loin; n = normalize(n);
    float3 r = reflect(d, n); r.y = abs(r.y) + 0.01f; const float fr = 0.03f + 0.97f * pow(1.f - saturate(dot(-d, n)), 5.f); float3 c = ov_cielPlage(normalize(r), T, true) * fr + (ovMatin ? float3(0.045f, 0.105f, 0.115f) : float3(0.0045f, 0.0145f, 0.024f));
    const float2 a = float2(atan2(dot(r, float3(-0.75f, 0.f, 0.66f)), dot(r, float3(-0.66f, 0.f, -0.75f))), asin(clamp(r.y, -1.f, 1.f))) - (ovMatin ? float2(0.14f, 0.055f) : float2(-0.235f, 0.205f)); c += (ovMatin ? float3(1.f, 0.62f, 0.30f) * 0.9f : float3(0.62f, 0.72f, 0.90f) * 0.55f) * exp(-a.x * a.x * 90.f - a.y * a.y * 26.f); // le chemin de lumière
    const float v = s - 268.f - 14.f * sin(T * 0.55f) - 26.f * ov_n2(float2(u * 0.012f, 3.f)), ec = exp(-v * v / 90.f) + 0.5f * exp(-pow(v - 62.f - 20.f * ov_n2(float2(u * 0.02f, 8.f)), 2.f) / 60.f); return mix(c, ovMatin ? float3(0.85f, 0.78f, 0.74f) : float3(0.22f, 0.27f, 0.36f), saturate(ec * (0.35f + 0.9f * ov_n2(p.xz * float2(0.09f, 0.16f) + T * 0.2f))) * 0.8f);
}
static float3 ov_brumeForet(float3 d) { const float y = max(d.y, 0.f), ll = saturate(dot(d, normalize(float3(-0.52f, 0.42f, -0.78f)))), l2 = ll * ll, l4 = l2 * l2, l16 = l4 * l4 * l4 * l4; return ovMatin ? mix(float3(0.95f, 0.72f, 0.42f), float3(0.42f, 0.52f, 0.52f), smoothstep(0.f, 0.7f, y)) * 0.42f + float3(1.f, 0.66f, 0.32f) * 0.5f * l16 : mix(float3(0.024f, 0.040f, 0.060f), float3(0.009f, 0.017f, 0.034f), smoothstep(0.f, 0.7f, y)) + float3(0.36f, 0.50f, 0.70f) * 0.14f * l16; }
static float3 ov_cielForet(float3 o, float3 d, float T) { // entre les troncs : la brume, la lune ou le soleil bas
    const float an = atan2(d.x, -d.z), y = d.y; const float3 lu = normalize(float3(-0.52f, 0.42f, -0.78f)); const float ll = saturate(dot(d, lu)); float3 fond = ovMatin ? mix(float3(0.95f, 0.72f, 0.42f), float3(0.42f, 0.52f, 0.52f), smoothstep(0.f, 0.7f, y)) * 0.75f + float3(1.f, 0.66f, 0.32f) * (0.8f * pow(ll, 14.f)) : mix(float3(0.034f, 0.056f, 0.082f), float3(0.012f, 0.022f, 0.044f), smoothstep(0.f, 0.7f, y)) + float3(0.36f, 0.50f, 0.70f) * (0.22f * pow(ll, 18.f) + 0.9f * smoothstep(0.9990f, 0.9994f, ll)); if (!ovMatin) fond += ov_etoiles(d) * smoothstep(0.25f, 0.6f, y);
    const float3 brume = mix(ov_brumeForet(d), fond, 0.45f); float3 c = fond;
    for (int i = 3; i >= 0; --i) { // quatre rangs, du plus loin au plus près
        const float fi = float(i), n = 11.f + 8.f * fi, q = an * n / 3.1416f * 2.f + 3.7f * fi, k = floor(q), h = ov_h(float2(k, 60.f + fi)), h2 = fract(h * 17.f), h3 = fract(h * 31.f), pied = exp(-max(y + 0.10f, 0.f) * 16.f);
        const float x = (fract(q) - 0.5f - 0.42f * (h - 0.5f) - 0.55f * (h2 - 0.5f) * y - 0.030f * sin(y * (9.f + 7.f * h3) + 40.f * h)) / n, w = (0.0044f + 0.0088f * h3 * h3) * (1.f - 0.09f * fi) * (1.f - 0.45f * saturate(y)) * (1.f + 0.9f * pied) + 0.0008f * sin(y * 46.f + 30.f * h);
        const float flou = 0.0010f + 0.0011f * fi, tr = smoothstep(w + flou, w - flou, abs(x)) * step(0.16f, h);
        const float br = step(0.40f, h2) * smoothstep(0.0024f + flou, 0.f, abs(y - 0.16f - 0.22f * h3 - abs(x) * (1.3f + 2.f * h))) * smoothstep(0.052f, 0.010f, abs(x)) * 0.8f; // une branche basse
        const float cime = smoothstep(0.34f + 0.07f * fi, 0.60f + 0.07f * fi, y + 0.46f * ov_fbm(float2(an * (6.f + 2.f * fi), y * 6.f) + 11.f * fi)); const float3 bois = fond * (ovMatin ? 0.17f : 0.08f);
        c = mix(c, mix(bois, brume, 0.14f + 0.21f * fi), max(max(tr, br), cime * 0.94f)); c = mix(c, brume, (ovMatin ? 0.17f : 0.13f) + 0.30f * exp(-max(y + 0.05f, 0.f) * 11.f)); }
    return c;
}
static float3 ov_dehors(float3 o, float3 d, float T) {
    if (ovScene == 1) return ov_cielForet(o, d, T);
    if (ovScene == 2) { float3 c = d.y < 0.f ? ov_mer(o + d * min((o.y + 20.f) / max(-d.y, 1e-4f), 60000.f), d, min((o.y + 20.f) / max(-d.y, 1e-4f), 60000.f), T) : ov_cielPlage(d, T); const float2 a = float2(atan2(dot(d, float3(-0.75f, 0.f, 0.66f)), dot(d, float3(-0.66f, 0.f, -0.75f))), d.y / max(length(d.xz), 1e-3f));
        const float soleil = exp(-1.9f * length(a - float2(0.14f, 0.055f))), lune = exp(-1.6f * length(a - float2(-0.235f, 0.205f)));
        for (int i = 0; i < 3; ++i) { const float2 q = a - (i == 0 ? float2(0.50f, -0.30f) : i == 1 ? float2(0.63f, -0.30f) : float2(-0.66f, -0.30f)); const float3 r = ov_palmier(q, 0.56f + 0.09f * float(i), float(i) * 0.4f, T); if (r.x < 0.004f) continue;
            const float3 bois = ovMatin ? float3(0.040f, 0.030f, 0.028f) + float3(0.95f, 0.50f, 0.20f) * 0.34f * r.z * soleil + float3(0.62f, 0.40f, 0.07f) * (0.10f + 0.85f * soleil) * r.y * r.y : float3(0.004f, 0.006f, 0.011f) + float3(0.030f, 0.042f, 0.066f) * (0.6f * r.z + r.y * r.y) * lune;
            c = mix(c, mix(bois, c, ovMatin ? 0.10f + 0.03f * float(2 - i) : 0.02f), r.x); } return c; }
    return float3(0.f);
}

// ── De quoi il est fait, tant que c'est vrai. h : dans sa tête (x sa gauche, y le haut du crâne, z devant). ──
//DESSINS-DEBUT
static float tat_ang(float2 p) {
    float x = (abs(p.x) + abs(p.y) < 1e-4f) ? 1e-4f : p.x;
    return atan2(p.y, x);
}

static float tat_wrap(float x, float p) {
    float h = max(p, 1e-4f);
    return x - h * floor(x / h + 0.5f);
}

static float tat_aa(float d, float l, float px) {
    float w = max(px, 1e-4f);
    return 1.0f - smoothstep(l - w, l + w, d);
}

static float tat_fill(float d, float px) {
    return tat_aa(d, 0.0f, px);
}

static float tat_line(float d, float w, float px) {
    return tat_aa(abs(d), 0.5f * w, px);
}

static float tat_cut(float base, float d_hole, float px) {
    return min(base, 1.0f - tat_fill(d_hole, px));
}

static float tat_lod(float v, float avg, float px, float sz) {
    return mix(v, avg, smoothstep(0.35f, 0.9f, px / max(sz, 1e-4f)));
}

static float2 tat_rot_xy(float2 p, float a) {
    float c = cos(a);
    float s = sin(a);
    return float2(c * p.x - s * p.y, s * p.x + c * p.y);
}

static float tat_vesica(float2 p, float rx, float ry) {
    float a = max(rx, 1e-4f);
    float b = max(ry, a);
    float c = (b * b - a * a) / (2.0f * a);
    float r = (b * b + a * a) / (2.0f * a);
    p = abs(p);
    return ((p.y - b) * c > p.x * b) ? length(p - float2(0.0f, b))
                                     : length(float2(p.x + c, p.y)) - r;
}

static float tat_tri(float2 p, float w, float h) {
    float ww = max(w, 1e-4f);
    float hh = max(h, 1e-4f);
    float2 q = float2(ww, hh);
    p = float2(abs(p.x), hh - p.y);
    float2 a = p - q * clamp(dot(p, q) / max(dot(q, q), 1e-4f), 0.0f, 1.0f);
    float2 b = p - q * float2(clamp(p.x / ww, 0.0f, 1.0f), 1.0f);
    float d = min(dot(a, a), dot(b, b));
    float s = max(p.x * q.y - p.y * q.x, p.y - q.y);
    return sqrt(max(d, 0.0f)) * ((s <= 0.0f) ? -1.0f : 1.0f);
}

static float tat_diamond(float2 p, float rx, float ry) {
    float a = max(rx, 1e-4f);
    float b = max(ry, 1e-4f);
    return (abs(p.x) / a + abs(p.y) / b - 1.0f) * a * b / max(sqrt(a * a + b * b), 1e-4f);
}

static float2 tat_fold(float2 p, float n) {
    float seg = ov_tau / max(n, 1.0f);
    float fa = tat_wrap(tat_ang(float2(p.y, p.x)), seg);
    float r = length(p);
    return float2(r * sin(fa), r * cos(fa));
}

static float tat_stipple(float2 p, float cell, float dens, float px) {
    float c = max(cell, 1e-4f);
    float2 q = p / c;
    float2 id = floor(q);
    float2 f = q - id - 0.5f;
    float2 j = float2(ov_h(id) - 0.5f, ov_h(id + float2(17.3f, 9.1f)) - 0.5f) * 0.14f;
    float d_n = clamp(dens, 0.0f, 1.0f);
    float d = (length(f - j) - 0.40f * sqrt(d_n)) * c;
    return tat_lod(tat_fill(d, px), 0.50f * d_n, px, c);
}

static float tat_stipple_wrap(float ux, float uy, float tour, float cols, float cy, float dens, float px) {
    float t = max(tour, 1e-4f);
    float cn = max(cols, 1.0f);
    float c = max(t / cn, 1e-4f);
    float2 q = float2(ux / t * cn, uy / max(cy, 1e-4f));
    float2 id = floor(q);
    float2 f = q - id - 0.5f;
    float ix = id.x - cn * floor(id.x / cn);
    float2 hid = float2(ix, id.y);
    float2 j = float2(ov_h(hid) - 0.5f, ov_h(hid + float2(17.3f, 9.1f)) - 0.5f) * 0.14f;
    float d_n = clamp(dens, 0.0f, 1.0f);
    float d = (length(f - j) - 0.40f * sqrt(d_n)) * c;
    return tat_lod(tat_fill(d, px), 0.50f * d_n, px, c);
}

static float tat_hatch(float coord, float period, float w, float px) {
    float p = max(period, 1e-4f);
    float d = abs(tat_wrap(coord, p)) - 0.5f * w;
    return tat_lod(tat_fill(d, px), clamp(w / p, 0.0f, 1.0f), px, p);
}

static float tat_eye(float2 p, float rx, float ry, float px) {
    if (abs(p.x) > rx + px + 0.9f || abs(p.y) > ry + px + 0.9f) return 0.0f;
    float d_out = tat_vesica(float2(p.y, p.x), ry, rx);
    float lid_w = clamp(0.24f * ry, 0.18f, 0.72f);
    float d_scl = d_out + lid_w;
    float ink = tat_fill(d_out, px);
    if (d_scl < px) {
        float scl = tat_fill(d_scl, px);
        float r = length(p);
        float ir = 0.62f * ry;
        float iw = max(0.18f * ry, 0.14f);
        float iris = tat_line(r - ir, iw, px);
        float spk = tat_lod(tat_line(tat_wrap(tat_ang(p), ov_tau / 16.0f) * max(r, 1e-4f), 0.07f * ry, px),
                            0.18f, px, max(0.22f * ry, 0.12f));
        iris = max(iris, spk * tat_fill(r - ir, px) * (1.0f - tat_fill(r - 0.34f * ry, px)));
        iris = max(iris, tat_fill(r - 0.30f * ry, px));
        iris = tat_cut(iris, length(p - float2(-0.16f * ry, 0.18f * ry)) - 0.10f * ry, px);
        ink = tat_cut(ink, d_scl, px);
        ink = max(ink, iris * scl);
    }
    return ink;
}

static float tat_mandala(float2 p, float r, float petals, float px) {
    float dist = length(p);
    if (dist > r + px + 0.35f) return 0.0f;
    float np = max(petals, 1.0f);
    float k = 8.0f / np;
    float2 fp1 = tat_fold(p, np);
    float2 fp2 = tat_fold(ov_rot(p, 0.5f * ov_tau / np), np);
    float d_po = tat_vesica(fp1 - float2(0.0f, 0.74f * r), 0.21f * r * k, 0.21f * r);
    float d_pi = tat_vesica(fp2 - float2(0.0f, 0.42f * r), 0.13f * r * k, 0.19f * r);
    float ink = tat_line(dist - 0.96f * r, max(0.065f * r, 0.22f), px);
    ink = max(ink, tat_line(dist - 0.60f * r, max(0.055f * r, 0.19f), px));
    float po = tat_fill(d_po, px);
    po = tat_cut(po, tat_vesica(fp1 - float2(0.0f, 0.73f * r), 0.08f * r * k, 0.11f * r), px);
    float pi = tat_fill(d_pi, px);
    float dots = tat_fill(length(fp2 - float2(0.0f, 0.85f * r)) - 0.055f * r, px);
    float core = tat_fill(dist - 0.15f * r, px);
    return max(max(ink, core), max(max(po, pi), dots));
}

static float tat_champi(float2 p, float cw, float ch, float sh, float px, thread float &d_hull) {
    d_hull = 10.0f;
    if (abs(p.x) > cw + px + 1.0f || p.y > ch + px + 1.0f || p.y < -sh - px - 1.0f) return 0.0f;
    float st = clamp(-p.y / max(sh, 1e-4f), 0.0f, 1.0f);
    float sx = p.x - 0.14f * cw * sin(st * 0.65f * ov_tau);
    float sw = cw * (0.19f + 0.06f * st * st);
    float d_stem = max(abs(sx) - sw, max(p.y, -sh - p.y));
    d_stem = min(d_stem, length(float2(sx, p.y + sh)) - sw * 1.12f);
    float ct = clamp(p.y / max(ch, 1e-4f), 0.0f, 1.0f);
    float chw = cw * (1.0f - ct) * (1.0f + 0.92f * ct);
    float xr = min(abs(p.x) / max(cw, 1e-4f), 1.0f);
    float bot = -0.24f * ch * sqrt(max(1.0f - xr * xr, 0.0f));
    float d_cap = max((abs(p.x) - chw) * 0.78f, max(p.y - ch, bot - p.y));
    d_hull = min(d_cap, d_stem);
    float stem_ink = tat_fill(d_stem, px);
    float d_st_in = d_stem + 0.36f;
    if (d_st_in < px) {
        stem_ink = tat_cut(stem_ink, d_st_in, px);
        float tex = tat_hatch(sx, 0.36f, 0.11f, px) * tat_fill(d_st_in, px);
        stem_ink = max(stem_ink, tat_lod(tex, 0.22f, px, 0.36f));
    }
    float cap_ink = tat_fill(d_cap, px);
    float2 gp = float2(p.x, p.y - 0.01f * ch);
    float d_gill = (length(float2(gp.x / max(0.86f * cw, 1e-4f), gp.y / max(0.22f * ch, 1e-4f))) - 1.0f) * 0.22f * ch;
    if (d_gill < px) {
        float2 gc = float2(gp.x, gp.y - 0.38f * ch);
        float ga = tat_ang(gc);
        float gr = max(length(gc), 1e-4f);
        float gills = tat_lod(tat_line(tat_wrap(ga, ov_tau / 34.0f) * gr, 0.11f, px), 0.34f, px, 0.28f);
        cap_ink = tat_cut(cap_ink, d_gill, px);
        cap_ink = max(cap_ink, gills * tat_fill(d_gill, px));
        cap_ink = max(cap_ink, stem_ink * tat_fill(max(d_stem, -0.04f * ch - p.y), px));
    }
    if (p.y > 0.18f * ch) {
        float d_sp = min(length(p - float2(-0.42f * cw, 0.36f * ch)) - 0.11f * cw,
                     min(length(p - float2( 0.35f * cw, 0.32f * ch)) - 0.13f * cw,
                     min(length(p - float2( 0.03f * cw, 0.51f * ch)) - 0.11f * cw,
                     min(length(p - float2(-0.21f * cw, 0.67f * ch)) - 0.08f * cw,
                         length(p - float2( 0.24f * cw, 0.65f * ch)) - 0.08f * cw))));
        cap_ink = tat_cut(cap_ink, d_sp, px);
    }
    return max(stem_ink, cap_ink);
}

static float tat_wave(float2 p, float r_c, float px) {
    float r = length(p);
    if (r > r_c * 4.5f + px || p.y > r_c * 1.4f + px || p.y < -r_c * 1.8f - px) return 0.0f;
    float a = tat_ang(p);
    float sp = 0.38f * r_c;
    float sr = (r - r_c) - sp * ((a - 0.25f * ov_tau) / ov_tau);
    float d_sp_band = abs(tat_wrap(sr, sp)) - 0.24f * sp;
    float r_lim = (p.x >= -0.05f * r_c) ? (r_c + 0.24f * sp) : (r_c - 0.14f * r_c);
    float d_sp = max(d_sp_band, max(r - r_lim, 0.18f * r_c - r));
    float ink = tat_fill(d_sp, px);
    float bx = p.x;
    float y_top = r_c - 0.10f * bx * bx / max(r_c, 1e-4f);
    float y_bot = -1.05f * r_c + 0.10f * bx;
    if (bx < 0.06f * r_c && bx > -4.2f * r_c && p.y < y_top + 0.2f * r_c + px && p.y > y_bot - px) {
        float rel = y_top - p.y;
        float d_body = max(max(-rel, y_bot - p.y), max(bx - 0.06f * r_c, -4.2f * r_c - bx));
        float d_rib = abs(tat_wrap(rel, 0.38f * r_c)) - 0.105f * r_c;
        float body = tat_fill(max(d_rib, d_body), px);
        body = max(body, tat_line(rel, 0.22f * r_c, px) * tat_fill(d_body - 0.12f * r_c, px));
        if (bx > -0.78f * r_c && r < 0.72f * r_c) {
            body = tat_cut(body, r - 0.72f * r_c, px);
        }
        ink = max(ink, body);
    }
    float d_drop = min(length(p - float2(0.90f * r_c, 1.02f * r_c)) - 0.13f * r_c,
                   min(length(p - float2(1.24f * r_c, 0.62f * r_c)) - 0.10f * r_c,
                       length(p - float2(1.30f * r_c, 0.10f * r_c)) - 0.08f * r_c));
    return max(ink, tat_fill(d_drop, px));
}

// Bras. u.x : -tour/2..+tour/2 (0 dehors), u.y : 0 épaule, 28 coude, 53 poignet.
static float tat_flame_ink(float2 p, float len, float w0, float amp, float freq, float px, float cut_in) {
    float t = clamp(p.x / max(len, 1e-4f), 0.0f, 1.0f);
    float w_env = pow(max(1.0f - t, 0.0f), 0.60f) * smoothstep(-0.04f, 0.15f, t);
    float yc = amp * t * t + 0.30f * amp * sin(t * freq * ov_tau);
    float hw = w0 * w_env;
    float d = max(abs(p.y - yc) - hw, max(-p.x, p.x - len)) * 0.88f;
    float ink = tat_fill(d, px);
    if (cut_in > 0.0f) {
        float d_in = max(abs(p.y - yc) - cut_in * w_env, max(0.14f * len - p.x, p.x - 0.62f * len));
        ink = tat_cut(ink, d_in, px);
    }
    return ink;
}
static float tat_pepper_wrap(float ux, float uy, float tour, float cols, float cy, float dens, float px) {
    float t = max(tour, 1e-4f);
    float cn = max(cols, 1.0f);
    float c = max(t / cn, 1e-4f);
    float2 q = float2(ux / t * cn, uy / max(cy, 1e-4f));
    float2 id = floor(q);
    float2 f = q - id - 0.5f;
    float ix = id.x - cn * floor(id.x / cn);
    float2 hid = float2(ix, id.y);
    float2 j = float2(ov_h(hid) - 0.5f, ov_h(hid + float2(17.3f, 9.1f)) - 0.5f) * 0.32f;
    float k_var = 0.55f + 0.70f * ov_h(hid + float2(5.7f, 31.2f));
    float d_n = clamp(dens * k_var, 0.0f, 0.72f);
    float d = (length(f - j) - 0.38f * sqrt(d_n)) * c;
    return tat_lod(tat_fill(d, px), 0.48f * d_n, px, c);
}
static float tat_flank_row(float2 f, float row_x, float y_shift, float max_back, float px, thread float &d_hull) {
    float t_up = clamp((42.0f - f.y) / 36.0f, 0.0f, 1.0f);
    float x0 = row_x + 1.10f * (t_up - 0.5f) + 0.65f * sin(f.y * 0.15f + y_shift * 0.40f);
    float rx = f.x - x0;
    float per = 9.0f;
    float ph = (f.y + y_shift) * (ov_tau / per);
    float y_loc = tat_wrap(f.y + y_shift, per);

    float x_swell = -0.55f - 1.35f * sin(ph) + 0.25f * sin(2.0f * ph - 0.5f);
    float d_body = max(x_swell - rx, rx - max_back);

    float d_rim = max(d_body, rx - x_swell - 0.78f);
    float ink = tat_fill(d_rim, px);
    float ribs = tat_hatch((rx - x_swell) - 1.355f - 0.14f * sin(2.0f * ph), 1.15f, 0.62f, px);
    ink = max(ink, ribs * tat_fill(max(d_body, x_swell + 0.78f - rx), px));

    float r_c = 2.05f;
    float2 q = float2(rx + 1.05f, -(y_loc + 1.55f));
    float r = length(q);
    ink = tat_cut(ink, r - 0.86f * r_c, px);

    float a = tat_ang(q);
    float sp = 0.48f * r_c;
    float r_top = r_c - 0.30f * sp;
    float sr = (r - r_top) - sp * ((a - 0.25f * ov_tau) / ov_tau);
    float is_cap = smoothstep(-0.20f * r_c, 0.25f * r_c, q.y) * smoothstep(0.58f * r_c, 0.76f * r_c, r);
    float half_w = mix(0.28f * sp, 0.36f * sp, is_cap);
    float d_sp_band = abs(tat_wrap(sr, sp)) - half_w;
    float tuck = smoothstep(0.05f * r_c, 0.35f * r_c, q.x) * (1.0f - smoothstep(-0.35f * r_c, -0.02f * r_c, q.y));
    float r_lim = mix(r_c, r_c - 0.20f * sp, tuck);
    float d_sp = max(d_sp_band, max(r - r_lim, 0.16f * r_c - r));
    float crest = tat_lod(tat_fill(d_sp, px), 0.44f * tat_fill(r - r_lim, px), px, sp);
    ink = max(ink, crest);

    float d_drops = min(length(q - float2(0.96f * r_c, 0.44f * r_c)) - 0.33f,
                        length(q - float2(1.12f * r_c, -0.02f * r_c)) - 0.26f);
    ink = max(ink, tat_fill(d_drops, px));
    d_hull = min(min(d_body, r - r_lim), d_drops);
    return ink;
}
static float tat_flank_waves(float2 f, float px, thread float &d_hull) {
    d_hull = 10.0f;
    if (f.y < 5.0f || f.y > 43.2f) return 0.0f;
    float v_env = smoothstep(5.0f, 7.6f, f.y) * (1.0f - smoothstep(40.8f, 43.2f, f.y));
    float dh0 = 10.0f;
    float dh1 = 10.0f;
    float dh2 = 10.0f;
    float w0 = tat_flank_row(f, -4.7f, 0.0f, 5.2f, px, dh0);
    float w1 = tat_flank_row(f,  0.5f, 3.0f, 5.2f, px, dh1);
    float w2 = tat_flank_row(f,  5.7f, 6.0f, 3.9f, px, dh2);
    float ink = max(tat_cut(w0, dh1 - 0.46f, px), w1);
    ink = max(tat_cut(ink, dh2 - 0.46f, px), w2);
    d_hull = min(dh0, min(dh1, dh2));
    return ink * v_env;
}
static float tat_manche(float2 u, float tour, float cote, float px) {
    float t = max(tour, 1e-4f);
    float dx = tat_wrap(u.x, t);
    float ang = dx * ov_tau / t;
    float ink = 0.0f;

    if (cote > 0.0f) {
        // Bras gauche : mandala-soleil épaule, volutes, 2 champignons, bandeau coude, 3 anneaux + triangles
        float2 p_sh = float2(dx, u.y - 5.0f);
        float r_sh = length(p_sh);
        float d_sh_halo = r_sh - 7.1f;
        float mand = 0.0f;
        if (u.y < 15.5f) {
            mand = tat_mandala(p_sh, 6.2f, 12.0f, px);
            float d_f2 = abs(tat_wrap(tat_ang(float2(p_sh.y, p_sh.x)), ov_tau / 16.0f)) * max(r_sh, 1e-4f);
            float sr = tat_fill(d_f2 - 0.24f, px) * tat_fill(r_sh - 10.6f, px) * (1.0f - tat_fill(r_sh - 6.0f, px));
            float sr_down = tat_fill(d_f2 - 0.28f, px) * tat_fill(r_sh - 12.2f, px) * (1.0f - tat_fill(r_sh - 6.2f, px))
                          * smoothstep(0.5f, 3.0f, u.y - 5.0f);
            mand = max(mand, max(sr, sr_down));
        }

        float dm1 = 10.0f;
        float dm2 = 10.0f;
        float m1 = 0.0f;
        float m2 = 0.0f;
        if (u.y > 12.0f && u.y < 28.0f) {
            float2 mp1 = tat_rot_xy(float2(dx, 19.6f - u.y), 0.14f);
            m1 = tat_champi(mp1, 5.2f, 5.5f, 6.2f, px, dm1);
        }
        if (u.y > 34.0f && u.y < 46.5f) {
            float2 mp2 = tat_rot_xy(float2(tat_wrap(u.x - 0.5f, t), 40.0f - u.y), -0.15f);
            m2 = tat_champi(mp2, 3.9f, 4.3f, 4.9f, px, dm2);
        }

        float bg = 0.0f;
        if (u.y > 6.5f && u.y < 45.6f) {
            float2 nc = float2(cos(ang) * 1.45f, sin(ang) * 1.45f + u.y * 0.17f);
            float sw = sin(ang * 2.0f + u.y * 0.30f + 4.0f * ov_n2(nc) + 1.4f * ov_n2(nc * 1.85f + float2(4.7f, -2.3f)));
            float upper = 1.0f - smoothstep(28.2f, 34.2f, u.y);
            float w_out = mix(0.56f, 0.80f, upper);
            float w_in = mix(0.14f, 0.21f, upper);
            bg = tat_aa(abs(sw), w_out, px * 0.65f);
            bg = tat_cut(bg, abs(sw) - w_in, px * 0.65f);
            float edge = tat_aa(abs(abs(sw) - (w_out + 0.09f)), 0.10f, px * 0.65f);
            bg = max(bg, edge * tat_stipple_wrap(u.x, u.y, t, 64.0f, 0.36f, 0.46f, px));
            bg *= smoothstep(6.2f, 8.2f, u.y) * (1.0f - smoothstep(44.2f, 45.3f, u.y));
        }

        bg = tat_cut(bg, d_sh_halo, px);
        bg = tat_cut(bg, min(dm1, dm2) - 0.68f, px);
        ink = max(max(bg, mand), max(m1, m2));

        if (u.y > 28.4f && u.y < 34.1f) {
            float band = tat_line(u.y - 31.25f, 2.5f, px);
            float f1 = tat_line(u.y - 29.2f, 0.48f, px);
            float f2 = tat_line(u.y - 33.3f, 0.48f, px);
            ink = max(band, max(f1, f2));
        }

        if (u.y > 45.0f) {
            float r1 = tat_line(u.y - 46.2f, 1.20f, px);
            float r2 = tat_line(u.y - 49.8f, 0.85f, px);
            float r3 = tat_line(u.y - 51.8f, 0.48f, px);
            float cell = t / 10.0f;
            float tx = tat_wrap(u.x, cell);
            float tri = tat_fill(tat_tri(float2(tx, 49.1f - u.y), 0.38f * cell, 1.55f), px);
            ink = max(max(r1, r2), max(r3, tri));
        }
        return clamp(ink, 0.0f, 1.0f);
    }

    // Bras droit : serpent en hélice à écailles losanges, ventre clair, tête avant-bras, fumée pleine + feuilles + fleurs 8 pétales, phases lunaires
    float bg = 0.0f;
    float d_sm = 10.0f;
    float d_flora = 10.0f;
    float env_sm = 0.0f;
    if (u.y > 0.5f && u.y < 46.0f) {
        float col_w = t / 3.0f;
        float row_h = 8.6f;
        float row = floor(u.y / row_h);
        float odd = row - 2.0f * floor(row * 0.5f);
        float sx = u.x + 0.5f * col_w * odd;
        float col = floor(sx / max(col_w, 1e-4f) + 0.5f);
        float2 lp = float2(sx - col * col_w, u.y - (row + 0.5f) * row_h);
        float flora = 0.0f;
        if (odd < 0.5f) {
            float fr = clamp(0.41f * col_w, 2.0f, 3.6f);
            float2 fp = tat_fold(lp, 8.0f);
            float d_pet = tat_vesica(fp - float2(0.0f, 0.56f * fr), 0.24f * fr, 0.44f * fr);
            float fl = tat_fill(d_pet, px);
            fl = tat_cut(fl, length(lp) - 0.28f * fr, px);
            fl = max(fl, tat_fill(length(lp) - 0.16f * fr, px));
            flora = fl;

            float lr = clamp(0.17f * col_w, 0.90f, 1.28f);
            float lw = 0.44f * lr;
            float2 lp_a = tat_rot_xy(lp - float2(0.34f * col_w, 3.10f), -0.76f);
            float2 lp_b = tat_rot_xy(-lp - float2(0.34f * col_w, 3.10f), -0.76f);
            float d_la = tat_vesica(lp_a, lw, lr);
            float d_lb = tat_vesica(lp_b, lw, lr);
            float l2_a = tat_cut(tat_fill(d_la, px), max(abs(lp_a.x) - 0.08f, abs(lp_a.y) - 0.72f * lr), px);
            float l2_b = tat_cut(tat_fill(d_lb, px), max(abs(lp_b.x) - 0.08f, abs(lp_b.y) - 0.72f * lr), px);
            flora = max(flora, max(l2_a, l2_b));
            d_flora = min(min(d_pet, length(lp) - 0.28f * fr), min(d_la, d_lb));
        } else {
            float2 lf = tat_rot_xy(float2(abs(lp.x), lp.y) - float2(0.35f, -0.3f), 0.58f);
            float d_lf = tat_vesica(lf - float2(0.0f, 1.55f), 0.92f, 2.1f);
            float leaf = tat_fill(d_lf, px);
            leaf = tat_cut(leaf, max(abs(lf.x) - 0.12f, abs(lf.y - 1.45f) - 1.65f), px);
            float veins = tat_lod(tat_line(tat_wrap(lf.y - abs(lf.x) * 0.9f, 0.65f), 0.13f, px), 0.0f, px, 0.30f);
            leaf = min(leaf, 1.0f - veins * tat_fill(d_lf + 0.18f, px));
            flora = leaf;
            d_flora = d_lf;
        }

        float2 nc = float2(cos(ang) * 1.35f, sin(ang) * 1.35f + u.y * 0.16f);
        float sw1 = sin(ang * 2.0f - u.y * 0.26f + 3.6f * ov_n2(nc) + 1.2f * ov_n2(nc * 1.9f + float2(3.1f, -4.2f)));
        float sw2 = sin(ang - u.y * 0.18f + 2.4f * ov_n2(nc * 0.9f + float2(-2.1f, 5.4f)));
        float smoke_f = 0.72f * sw1 + 0.28f * sw2;
        d_sm = 0.24f - smoke_f;
        float smoke = tat_aa(d_sm, 0.0f, px * 0.52f);
        smoke = tat_cut(smoke, abs(smoke_f - 0.68f) - 0.085f, px * 0.42f);
        env_sm = smoothstep(0.6f, 2.8f, u.y) * (1.0f - smoothstep(43.8f, 45.6f, u.y));
        smoke *= env_sm;

        bg = max(tat_cut(smoke, d_flora - 0.42f, px), flora);
    }

    float pitch = 20.5f;
    float hx = (u.y - 20.8f) * t / pitch;
    float s_dx = tat_wrap(u.x - hx, t);
    float L = max(sqrt(pitch * pitch + t * t), 1e-4f);
    float c_n = pitch / L;
    float s_n = t / L;
    float sn = -s_dx * c_n;
    float st = u.y * c_n + s_dx * s_n;
    float body_r = 1.30f * mix(0.28f, 1.0f, smoothstep(1.0f, 10.5f, u.y));
    float d_body = max(abs(sn) - body_r, max(1.0f - u.y, u.y - 41.6f));
    float snake = 0.0f;
    if (d_body < 0.78f + px) {
        snake = tat_fill(d_body, px);
        float d_in = d_body + 0.30f;
        if (d_in < px) {
            if (sn > 0.34f * body_r) {
                snake = tat_cut(snake, d_in, px);
                float ribs = tat_hatch(st, 0.92f, 0.24f, px);
                snake = max(snake, ribs * tat_fill(d_in, px));
            } else {
                float u_sc = st / 0.85f;
                float v_sc = sn / 0.68f;
                float s_line = min(abs(tat_wrap(u_sc + v_sc, 1.0f)), abs(tat_wrap(u_sc - v_sc, 1.0f))) * 0.50f;
                float sc_cut = tat_lod(tat_fill(s_line - 0.08f, px), 0.26f, px, 0.24f);
                snake = min(snake, 1.0f - sc_cut * tat_fill(d_in, px));
            }
        }
    }

    float d_head = 10.0f;
    float head = 0.0f;
    if (u.y > 39.2f && u.y < 46.2f) {
        float2 rel = float2(dx, u.y - 41.3f);
        float h_f = rel.x * s_n + rel.y * c_n;
        float h_l = abs(-rel.x * c_n + rel.y * s_n);
        float ht = clamp(h_f / 4.2f, 0.0f, 1.0f);
        float hw = mix(1.85f, 0.42f, ht * ht) * smoothstep(-1.1f, 0.6f, h_f);
        d_head = max(h_l - hw, max(-0.8f - h_f, h_f - 4.2f));
        head = tat_fill(d_head, px);
        float d_se = length(float2((h_l - 0.96f) * 1.15f, h_f - 2.0f)) - 0.34f;
        head = tat_cut(head, d_se, px);
        head = max(head, tat_fill(length(float2((h_l - 0.96f) * 2.1f, h_f - 2.0f)) - 0.16f, px));
        head = tat_cut(head, tat_diamond(float2(h_l, h_f - 0.95f), 0.46f, 0.72f), px);
        float t_f = h_f - 4.2f;
        if (t_f > -0.1f && t_f < 1.25f) {
            float fork = (t_f > 0.6f) ? abs(h_l - (t_f - 0.6f) * 0.55f) : h_l;
            head = max(head, tat_fill(max(fork - 0.09f, max(-t_f, t_f - 1.2f)), px));
        }
    }

    float d_sn_min = min(d_body, d_head);
    float g_sm = (1.0f - smoothstep(0.0f, 0.24f, max(d_sm, 0.0f))) * smoothstep(-0.02f, 0.03f, d_sm);
    float g_sn = (1.0f - smoothstep(0.75f, 2.05f, d_sn_min)) * smoothstep(0.68f, 0.85f, d_sn_min);
    float g_fl = (1.0f - smoothstep(0.42f, 1.25f, d_flora)) * smoothstep(0.35f, 0.52f, d_flora);
    float g_dots = max(max(g_sm * 0.88f, g_sn * 0.72f), g_fl * 0.62f) * env_sm;
    if (g_dots > 0.05f) {
        float dots = tat_pepper_wrap(u.x, u.y, t, 54.0f, 0.46f, 0.58f * g_dots, px);
        dots = tat_cut(dots, d_flora - 0.38f, px);
        bg = max(bg, dots * smoothstep(0.05f, 0.18f, g_dots));
    }

    bg = tat_cut(bg, d_sn_min - 0.72f, px);
    ink = max(bg, max(snake, head));

    if (u.y > 46.0f) {
        float top_r = tat_line(u.y - 46.6f, 0.55f, px);
        float bot_r = tat_line(u.y - 52.0f, 0.55f, px);
        float cuff = tat_line(u.y - 49.3f, 3.6f, px);
        float sp_m = t / 5.0f;
        float fi = floor(u.x / sp_m + 0.5f);
        float idx = tat_wrap(fi, 5.0f);
        float2 mp = float2(u.x - fi * sp_m, u.y - 49.3f);
        float mr = 1.18f;
        float d_disc = length(mp) - mr;
        float d_lit = d_disc;
        if (idx < -1.5f) {
            d_lit = max(d_disc, -(length(mp - float2(-0.52f * mr, 0.0f)) - 0.90f * mr));
        } else if (idx < -0.5f) {
            d_lit = max(d_disc, -mp.x);
        } else if (idx > 1.5f) {
            d_lit = max(d_disc, -(length(mp - float2(0.52f * mr, 0.0f)) - 0.90f * mr));
        } else if (idx > 0.5f) {
            d_lit = max(d_disc, mp.x);
        }
        cuff = tat_cut(cuff, d_lit, px);
        ink = max(cuff, max(top_r, bot_r));
    }
    return clamp(ink, 0.0f, 1.0f);
}

// Dos. u.x : -20 (droite) à +20 (gauche), u.y : 0 cou, 48 reins.
static float tat_dos(float2 u, float px) {
    float ax = abs(u.x);
    float rays = 0.0f;

    if (u.y < 26.5f) {
        float2 ep = float2(u.x, u.y - 15.0f);
        float er = length(ep);
        float ea = tat_ang(float2(ep.y, ep.x));
        float d_ray = abs(tat_wrap(ea, ov_tau / 20.0f)) * max(er, 1e-4f) - 0.30f;
        float r_env = (1.0f - tat_fill(er - 19.2f, px)) * (1.0f - tat_fill(8.5f - er, px));
        rays = tat_fill(d_ray, px) * r_env * (1.0f - smoothstep(23.0f, 25.5f, u.y));
    }

    float d_tri_out = 10.0f;
    float tri_ink = 0.0f;
    if (u.y > 0.8f && u.y < 23.6f && ax < 15.0f) {
        d_tri_out = tat_tri(float2(u.x, 22.2f - u.y), 13.5f, 20.4f);
        tri_ink = tat_fill(d_tri_out, px);
        float d_t_in = d_tri_out + 0.85f;
        if (d_t_in < px) {
            tri_ink = tat_cut(tri_ink, d_t_in, px);
            tri_ink = max(tri_ink, tat_line(d_t_in + 0.55f, 0.36f, px));
            float2 ep = float2(u.x, u.y - 15.0f);
            float er = max(length(ep), 1e-4f);
            float d_in_ray = abs(tat_wrap(tat_ang(float2(ep.y, ep.x)), ov_tau / 24.0f)) * er - 0.16f;
            tri_ink = max(tri_ink, tat_lod(tat_fill(d_in_ray, px), 0.24f, px, 0.30f) * tat_fill(d_t_in + 0.72f, px));
            float d_e_halo = tat_vesica(float2(ep.y, ep.x), 3.6f, 8.0f);
            tri_ink = tat_cut(tri_ink, d_e_halo, px);
            tri_ink = max(tri_ink, tat_eye(ep, 7.5f, 3.1f, px));
        }
    }

    float d_wings = 10.0f;
    float wings = 0.0f;
    if (ax > 6.5f && u.y < 24.5f) {
        float2 rw = float2(ax - 7.5f, u.y - 11.5f);
        float fu = rw.x * 0.766f - rw.y * 0.643f;
        float fv = rw.x * 0.643f + rw.y * 0.766f;
        float wt = clamp(fu / 14.8f, 0.0f, 1.0f);
        float v_lead = -1.6f * sin(wt * 0.5f * ov_tau);
        float v_trail = 5.9f * sqrt(max(1.0f - wt, 0.0f)) * (0.65f + 0.70f * wt) + 0.55f * sin(wt * 2.5f * ov_tau);
        float d_fw = max(max(v_lead - fv, fv - v_trail), max(-fu, fu - 14.8f)) * 0.85f;
        float2 hp = float2(ax - 12.6f, u.y - 17.8f);
        float d_hw = (length(hp / float2(4.6f, 5.0f)) - 1.0f) * 4.7f + 0.35f * sin(tat_ang(hp) * 5.0f);
        d_wings = min(d_fw, d_hw);
        wings = tat_fill(d_wings, px);
        if (d_wings < px) {
            float va = tat_ang(float2(fv + 0.8f, max(fu + 1.8f, 0.1f)));
            float veins = tat_line(tat_wrap(va, 0.22f) * max(fu + 2.0f, 1.0f), 0.22f, px);
            wings = min(wings, 1.0f - veins * tat_fill(d_fw + 0.65f, px));
            float rim_fw = tat_line(fv - (v_trail - 0.95f), 0.44f, px) * tat_fill(d_fw + 0.30f, px);
            wings = min(wings, 1.0f - rim_fw);
            float r1 = length(float2(fu - 8.4f, fv - 1.4f));
            wings = tat_cut(wings, r1 - 2.15f, px);
            wings = max(wings, tat_fill(r1 - 1.32f, px));
            wings = tat_cut(wings, r1 - 0.76f, px);
            wings = max(wings, tat_fill(r1 - 0.38f, px));
            float r2 = length(float2(ax - 12.6f, u.y - 18.0f));
            wings = tat_cut(wings, r2 - 1.55f, px);
            wings = max(wings, tat_fill(r2 - 1.02f, px));
            wings = tat_cut(wings, r2 - 0.55f, px);
            wings = max(wings, tat_fill(r2 - 0.25f, px));
        }
    }

    float d_totem_halo = 10.0f;
    float totem = 0.0f;
    if (u.y > 22.0f && ax < 7.8f) {
        float spine = tat_line(u.x, 0.44f, px) * tat_fill(max(22.2f - u.y, u.y - 47.6f), px);
        float d_d1 = tat_diamond(float2(u.x, u.y - 26.0f), 5.3f, 3.6f);
        float dm1 = tat_line(d_d1, 0.72f, px);
        dm1 = max(dm1, tat_line(d_d1 + 1.05f, 0.34f, px));
        dm1 = max(dm1, tat_fill(tat_diamond(float2(u.x, u.y - 26.0f), 1.6f, 1.1f), px));
        float2 flp = float2(u.x, u.y - 34.0f);
        float flr = length(flp);
        float d_fl = flr - 5.2f;
        float fl = tat_line(d_fl, 0.65f, px);
        if (d_fl < px) {
            float rf = 2.45f;
            float2 fp = tat_fold(flp, 6.0f);
            float petals = max(tat_line(flr - rf, 0.38f, px), tat_line(length(fp - float2(0.0f, rf)) - rf, 0.38f, px));
            float dark_l = tat_fill(max(flr - rf, length(fp - float2(0.0f, rf)) - rf), px);
            dark_l = tat_cut(dark_l, max(flr - 1.90f, length(fp - float2(0.0f, rf)) - 1.90f), px);
            fl = max(fl, max(petals, dark_l * 0.85f) * tat_fill(d_fl + 0.30f, px));
        }
        float d_d2 = tat_diamond(float2(u.x, u.y - 43.2f), 5.4f, 4.4f);
        float dm2 = tat_line(d_d2, 0.68f, px);
        dm2 = max(dm2, tat_line(length(float2(u.x, u.y - 41.4f)) - 2.6f, 0.42f, px));
        dm2 = max(dm2, tat_line(length(float2(u.x, u.y - 45.0f)) - 2.6f, 0.42f, px));
        d_totem_halo = min(min(d_d1, d_fl), d_d2);
        totem = max(max(spine, dm1), max(fl, dm2));
    }

    float d_wave_hull = 10.0f;
    float waves = 0.0f;
    if (u.y > 7.0f && u.y < 47.0f && ax > 8.5f) {
        float2 f_flank = float2(20.0f - ax, 6.0f + (u.y - 8.0f) * (36.0f / 38.0f));
        waves = tat_flank_waves(f_flank, px, d_wave_hull);
        waves = tat_cut(waves, min(min(d_tri_out, d_wings), d_totem_halo) - 0.72f, px);
        float w_env = smoothstep(5.0f, 7.6f, f_flank.y) * (1.0f - smoothstep(40.8f, 43.2f, f_flank.y));
        rays *= 1.0f - w_env * smoothstep(9.5f, 10.8f, ax) * tat_fill(d_wave_hull - 0.52f, px);
    }

    rays = tat_cut(rays, min(d_tri_out, d_wings) - 0.72f, px);
    float ink = max(max(rays, waves), max(max(tri_ink, wings), totem));
    return clamp(ink, 0.0f, 1.0f);
}

// Torse et ventre. u.x : -18..+18, u.y : 0 clavicules, 42 bas du ventre.
static float tat_torse(float2 u, float px) {
    float ax = abs(u.x);
    float ink = 0.0f;

    float d_moth = 10.0f;
    float moth = 0.0f;
    if (u.y < 16.5f) {
        float2 rw = float2(ax - 1.3f, u.y - 6.4f);
        float fu = rw.x * 0.984f - rw.y * 0.178f;
        float fv = rw.x * 0.178f + rw.y * 0.984f;
        float mt = clamp(fu / 15.8f, 0.0f, 1.0f);
        float v_lead = -1.1f * sin(mt * 0.5f * ov_tau);
        float v_trail = 4.6f * (1.0f - mt) * (1.0f + 0.55f * mt) + 0.35f * sin(mt * 3.0f * ov_tau);
        float d_fw = max(max(v_lead - fv, fv - v_trail), max(-fu, fu - 15.8f)) * 0.88f;
        float2 hp = float2(ax - 5.4f, u.y - 11.4f);
        float2 hpr = tat_rot_xy(hp, 0.25f);
        float d_hw = (length(hpr / float2(4.2f, 2.0f)) - 1.0f) * 2.2f;
        float body_w = mix(1.25f, 0.55f, smoothstep(5.5f, 14.5f, u.y)) * smoothstep(2.8f, 4.8f, u.y);
        float d_bd = max(ax - body_w, max(3.3f - u.y, u.y - 14.5f));
        d_moth = min(min(d_fw, d_hw), d_bd);
        moth = tat_fill(d_moth, px);
        if (d_moth < px) {
            float chv = tat_line(tat_wrap(fu - abs(fv) * 0.6f, 2.3f), 0.42f, px) * tat_fill(d_fw + 0.55f, px);
            moth = min(moth, 1.0f - chv);
            float ro = length(float2(fu - 9.0f, fv - 0.7f));
            moth = tat_cut(moth, ro - 1.15f, px);
            moth = max(moth, tat_fill(ro - 0.62f, px));
            float hw_band = tat_line(length(hpr / float2(4.2f, 2.0f)) - 0.62f, 0.22f, px) * tat_fill(d_hw, px);
            moth = min(moth, 1.0f - hw_band);
            float seg = tat_line(tat_wrap(u.y - 9.8f, 1.15f), 0.24f, px) * tat_fill(max(d_bd + 0.12f, 9.2f - u.y), px);
            moth = min(moth, 1.0f - seg);
            moth = tat_cut(moth, tat_diamond(float2(u.x, u.y - 6.4f), 0.62f, 1.15f), px);
            moth = max(moth, tat_fill(length(float2(u.x, u.y - 6.4f)) - 0.28f, px));
        }
        float ant_y = 3.7f - 0.85f * sqrt(max(ax - 0.4f, 0.0f)) - 0.14f * max(ax - 0.4f, 0.0f);
        float d_ant = max(abs(u.y - ant_y) - 0.20f, max(0.45f - ax, ax - 4.3f));
        moth = max(moth, tat_fill(d_ant, px));
    }

    float2 mp = float2(u.x, u.y - 21.5f);
    float mr = length(mp);
    float rays = 0.0f;
    if (u.y > 14.0f) {
        float a_dn = tat_ang(float2(mp.y, mp.x));
        float fa = tat_wrap(a_dn, ov_tau / 22.0f);
        float d_ray = abs(fa) * max(mr, 1e-4f) - 0.28f * mix(0.9f, 1.55f, smoothstep(8.0f, 18.0f, mr));
        float ray_mask = (1.0f - tat_fill(mr - 20.5f, px)) * (1.0f - tat_fill(6.2f - mr, px));
        ray_mask *= smoothstep(1.85f, 1.10f, abs(a_dn));
        rays = tat_fill(d_ray, px) * ray_mask;
        float arc_r = length(float2(u.x * 0.82f, u.y - 16.5f));
        float filets = (tat_line(arc_r - 12.2f, 0.46f, px) + tat_line(arc_r - 15.2f, 0.42f, px))
                     * tat_fill(max(19.5f - u.y, u.y - 38.5f), px) * smoothstep(5.5f, 8.2f, ax);
        rays = max(rays, clamp(filets, 0.0f, 1.0f));
        float stip = tat_stipple(u, 0.42f, 0.34f, px) * tat_fill(mr - 7.4f, px) * (1.0f - tat_fill(mr - 18.0f, px))
                   * smoothstep(1.55f, 0.75f, abs(a_dn));
        rays = max(rays, stip);
    }

    float side_arc = tat_line(length(float2(ax - 12.5f, u.y - 20.5f)) - 8.2f, 0.50f, px)
                   * tat_fill(max(12.2f - u.y, u.y - 20.5f), px);
    rays = max(rays, side_arc);

    float d_wave_hull = 10.0f;
    float waves = 0.0f;
    if (u.y > 5.0f && u.y < 43.2f && ax > 9.0f) {
        float2 f_flank = float2(ax - 18.0f, u.y);
        waves = tat_flank_waves(f_flank, px, d_wave_hull);
        waves = tat_cut(waves, min(d_moth, mr - 6.6f) - 0.65f, px);
        float w_env = smoothstep(5.0f, 7.6f, u.y) * (1.0f - smoothstep(40.8f, 43.2f, u.y));
        rays *= 1.0f - w_env * smoothstep(9.5f, 10.8f, ax) * tat_fill(d_wave_hull - 0.52f, px);
    }

    float mand = tat_mandala(mp, 6.5f, 12.0f, px);
    rays = tat_cut(rays, min(d_moth, mr - 6.6f) - 0.65f, px);
    ink = max(max(max(moth, mand), rays), waves);

    float2 np = float2(u.x, u.y - 32.0f);
    float nr = length(np);
    ink = tat_cut(ink, nr - 1.45f, px);
    float2 nfp = tat_fold(np, 10.0f);
    float n_ring = max(tat_fill(tat_vesica(nfp - float2(0.0f, 2.15f), 0.38f, 0.56f), px),
                       tat_line(nr - 1.55f, 0.34f, px));
    float spear = tat_fill(tat_diamond(float2(u.x, u.y - 37.5f), 1.45f, 3.0f), px);
    spear = tat_cut(spear, tat_diamond(float2(u.x, u.y - 37.5f), 0.62f, 1.55f), px);
    ink = max(ink, max(n_ring, spear));
    return clamp(ink, 0.0f, 1.0f);
}

// Crâne et visage. h : x vers sa gauche, y haut, z avant. Sommet y = 10.6. Nuque z = -9, y = -4.
static float tat_crane(float3 h, float px) {
    float ink = 0.0f;

    float3 c = h - float3(0.0f, 1.4f, -0.6f);
    float3 n = c / float3(7.4f, 9.2f, 9.1f);
    float3 nu = n / max(length(n), 1e-4f);
    float sr = acos(clamp(nu.y, -1.0f, 1.0f)) * 8.6f;
    float front_lift = smoothstep(0.15f, 0.90f, nu.z);
    float back_lift = smoothstep(0.25f, 0.90f, -nu.z);
    float scale_f = mix(1.0f, 1.62f, front_lift) * mix(1.0f, 1.04f, back_lift);
    float s_eff = sr * scale_f;
    float px_c = px * scale_f;
    float phi = tat_ang(float2(nu.z, nu.x));
    float2 lp = float2(s_eff * sin(phi), s_eff * cos(phi));
    float2 f3 = tat_fold(lp, 12.0f);
    float d3 = tat_vesica(f3 - float2(0.0f, 9.50f), 1.85f, 2.30f);

    if (s_eff < 13.0f + px_c) {
        float lotus = max(tat_fill(s_eff - 1.05f, px_c), tat_line(s_eff - 1.72f, 0.36f, px_c));
        float2 f1 = tat_fold(lp, 8.0f);
        float d1 = tat_vesica(f1 - float2(0.0f, 3.35f), 0.92f, 1.55f);
        float p1 = max(tat_fill(d1 + 0.32f, px_c), tat_line(d1 - 0.14f, 0.28f, px_c));
        float2 f2 = tat_fold(ov_rot(lp, 0.5f * ov_tau / 12.0f), 12.0f);
        float d2 = tat_vesica(f2 - float2(0.0f, 6.20f), 1.15f, 2.00f);
        float p2 = max(tat_fill(d2 + 0.34f, px_c), tat_line(d2 - 0.14f, 0.28f, px_c));
        float p3 = max(tat_fill(d3 + 0.40f, px_c), tat_line(d3 - 0.16f, 0.32f, px_c));
        p3 = tat_cut(p3, tat_vesica(f3 - float2(0.0f, 9.35f), 0.52f, 0.78f), px_c);
        lotus = max(lotus, p1);
        lotus = max(lotus, tat_cut(p2, d1 - 0.24f, px_c));
        lotus = max(lotus, tat_cut(p3, min(d1, d2) - 0.26f, px_c));
        ink = max(ink, lotus);
    }

    if (abs(h.x) > 1.8f && h.z < 4.0f && h.z > -9.8f && h.y > -5.8f && h.y < 5.6f) {
        float theta = tat_ang(float2(abs(h.x), h.z + 0.6f));
        float s_arc = (0.52f - theta) * 8.1f;
        float fl = tat_flame_ink(float2(s_arc + 0.1f, h.y - 3.15f), 12.6f, 0.88f, -0.85f, 0.85f, px, 0.0f);
        fl = max(fl, tat_flame_ink(float2(s_arc - 3.4f, h.y - 3.65f), 9.2f, 0.78f, -0.25f, 1.00f, px, 0.0f));
        fl = max(fl, tat_flame_ink(float2(s_arc - 0.4f, h.y - 1.50f), 4.6f, 0.68f, -0.15f, 0.60f, px, 0.0f));
        fl = max(fl, tat_flame_ink(float2(s_arc - 6.6f, h.y - 1.95f), 7.2f, 0.94f, -2.25f, 0.55f, px, 0.18f));
        fl = max(fl, tat_flame_ink(float2(s_arc - 7.3f, h.y - 0.05f), 5.8f, 0.94f, -2.45f, 0.45f, px, 0.18f));
        fl = max(fl, tat_flame_ink(float2(s_arc - 7.5f, h.y + 2.25f), 5.3f, 0.92f, -2.05f, 0.40f, px, 0.18f));
        fl = max(fl, tat_flame_ink(float2(s_arc - 6.7f, h.y + 4.25f), 5.4f, 0.80f, -0.80f, 0.50f, px, 0.0f));

        float d_ear = length(float2(h.z + 0.7f, h.y + 1.2f)) - 3.0f;
        fl = tat_cut(fl, d_ear - 0.24f, px);
        if (s_eff < 13.8f + px_c) {
            float d_lotus_out = min(d3 - 0.30f, s_eff - 9.2f);
            fl = tat_cut(fl, d_lotus_out - 0.28f, px_c);
        }
        if (h.z < -2.0f) {
            float r_sun = length(float2(h.x, h.y + 4.0f));
            fl = tat_cut(fl, r_sun - 5.45f, px);
        }
        if (h.x < -3.0f) {
            float d_cr_halo = length(float2(h.z - 4.4f, h.y - 1.6f)) - 1.65f;
            fl = tat_cut(fl, d_cr_halo, px);
        }
        fl *= (1.0f - smoothstep(2.9f, 3.8f, h.z)) * smoothstep(-5.6f, -4.6f, h.y);
        ink = max(ink, fl);
    }

    if (h.z > -0.3f && h.z < 5.4f && h.y < -5.2f && h.y > -8.6f && abs(h.x) > 1.6f) {
        float sp_j = 0.85f;
        float zi = clamp(floor(h.z / sp_j + 0.5f), 0.0f, 6.0f);
        float zp = zi * sp_j;
        float yp = -6.0f - 0.34f * zp;
        float d_jd = length(float2(h.z - zp, h.y - yp)) - 0.24f;
        float dot_v = tat_lod(tat_fill(d_jd, px), 0.14f * tat_line(h.y - (-6.0f - 0.34f * h.z), 0.42f, px), px, 0.48f);
        ink = max(ink, dot_v * smoothstep(-0.3f, 0.2f, h.z) * (1.0f - smoothstep(5.0f, 5.4f, h.z)));
    }

    if (h.z < -2.5f) {
        float2 sp = float2(h.x, h.y + 4.0f);
        float r = length(sp);
        if (r < 5.6f + px) {
            float sun = max(tat_fill(r - 1.45f, px), tat_line(r - 2.25f, 0.44f, px));
            float2 fp1 = tat_fold(sp, 12.0f);
            float2 fp2 = tat_fold(ov_rot(sp, 0.5f * ov_tau / 12.0f), 12.0f);
            float rays1 = tat_fill(tat_vesica(fp1 - float2(0.0f, 3.85f), 0.34f, 1.25f), px);
            float rays2 = tat_fill(tat_vesica(fp2 - float2(0.0f, 3.45f), 0.18f, 0.85f), px);
            ink = max(ink, max(sun, max(rays1, rays2)));
        }
    }

    if (h.z > 4.5f && abs(h.x) < 2.2f && abs(h.y - 6.0f) < 1.4f) {
        ink = max(ink, tat_eye(float2(h.x, h.y - 6.0f), 1.50f, 0.72f, px));
    }

    if (h.z > 5.0f && h.x > 1.5f && h.x < 4.7f && h.y < -0.9f && h.y > -2.7f) {
        float2 fxy = h.xy;
        float d_dots = min(length(fxy - float2(2.3f, -1.60f)),
                       min(length(fxy - float2(3.1f, -1.85f)),
                           length(fxy - float2(3.9f, -1.60f)))) - 0.26f;
        ink = max(ink, tat_fill(d_dots, px));
    }

    if (h.x < -3.5f && h.z > 1.8f && h.z < 6.8f && h.y > -0.2f && h.y < 3.6f) {
        float2 tp = float2(h.z - 4.4f, h.y - 1.6f);
        float d_cr = max(length(tp) - 1.15f, -(length(tp - float2(0.32f, 0.12f)) - 1.02f));
        ink = max(ink, tat_fill(d_cr, px));
    }

    return clamp(ink, 0.0f, 1.0f);
}

// Cou. u.x : 0 devant (gorge), ±tour/2 nuque. u.y : 0 base, 9 sous la mâchoire.
static float tat_cou(float2 u, float tour, float px) {
    float t = max(tour, 1e-4f);
    float dx = tat_wrap(u.x, t);
    float ax = abs(dx);
    float ink = 0.0f;

    if (ax < 6.5f) {
        float2 lp = float2(ax, u.y - 1.6f);
        float d_p0 = tat_vesica(float2(dx, lp.y - 3.3f), 1.10f, 3.3f);
        float d_p1 = tat_vesica(tat_rot_xy(lp, 0.44f) - float2(0.0f, 2.95f), 0.96f, 2.95f);
        float d_p2 = tat_vesica(tat_rot_xy(lp, 0.88f) - float2(0.0f, 2.70f), 0.88f, 2.70f);
        float d_p3 = tat_vesica(tat_rot_xy(lp, 1.26f) - float2(0.0f, 2.40f), 0.78f, 2.40f);
        float p3 = max(tat_fill(d_p3 + 0.30f, px), tat_line(d_p3, 0.28f, px));
        float p2 = tat_line(d_p2, 0.34f, px);
        float p1 = max(tat_fill(d_p1 + 0.30f, px), tat_line(d_p1, 0.28f, px));
        float p0 = max(tat_fill(d_p0 + 0.34f, px), tat_line(d_p0, 0.30f, px));
        p0 = tat_cut(p0, tat_vesica(float2(dx, lp.y - 3.0f), 0.36f, 1.05f), px);
        float lot = p3;
        lot = max(tat_cut(lot, d_p2 - 0.16f, px), p2);
        lot = max(tat_cut(lot, d_p1 - 0.18f, px), p1);
        lot = max(tat_cut(lot, d_p0 - 0.20f, px), p0);
        float base = tat_line(length(float2(dx * 0.55f, u.y - 2.3f)) - 1.75f, 0.32f, px) * tat_fill(u.y - 2.0f, px);
        float d_b = min(length(float2(dx, u.y - 0.65f)) - 0.30f,
                        length(float2(ax - 1.6f, u.y - 0.85f)) - 0.24f);
        ink = max(ink, max(lot, max(base, tat_fill(d_b, px))));
    }

    if (ax > 5.0f && ax < 12.6f) {
        float2 f1 = tat_rot_xy(float2(ax - 6.9f, u.y - 0.7f), 0.24f);
        float d_f1 = tat_vesica(f1 - float2(0.0f, 3.85f), 1.02f, 3.85f);
        float pl1 = tat_fill(d_f1, px);
        pl1 = tat_cut(pl1, max(abs(f1.x) - 0.14f, abs(f1.y - 3.7f) - 3.6f), px);
        float notch1 = tat_line(tat_wrap(f1.y - abs(f1.x) * 0.85f, 1.15f), 0.24f, px);
        pl1 = min(pl1, 1.0f - notch1 * tat_fill(d_f1 + 0.22f, px));

        float2 f2 = tat_rot_xy(float2(ax - 9.4f, u.y - 1.1f), 0.20f);
        float d_f2 = tat_vesica(f2 - float2(0.0f, 3.65f), 0.96f, 3.65f);
        float pl2 = tat_fill(d_f2, px);
        pl2 = tat_cut(pl2, max(abs(f2.x) - 0.14f, abs(f2.y - 3.5f) - 3.4f), px);
        float notch2 = tat_line(tat_wrap(f2.y - abs(f2.x) * 0.85f, 1.15f), 0.24f, px);
        pl2 = min(pl2, 1.0f - notch2 * tat_fill(d_f2 + 0.22f, px));

        ink = max(ink, max(pl1, pl2));
    }

    float nx = tat_wrap(u.x - 0.5f * t, t);
    if (abs(nx) < 4.5f) {
        float2 np = float2(nx, u.y - 12.2f);
        float na = tat_ang(float2(np.y, np.x));
        float nr = max(length(np), 1e-4f);
        float d_l = abs(tat_wrap(na, 0.155f)) * nr - 0.26f;
        float rays = tat_fill(d_l, px) * (1.0f - smoothstep(3.0f, 4.3f, abs(nx)));
        ink = max(ink, rays);
    }

    return clamp(ink, 0.0f, 1.0f);
}

// Dessus de la main et doigts. u.x : -4..+4, u.y : 0 poignet, 9.4 jointures, 18 bout.
static float tat_main(float2 u, float cote, float px) {
    float ink = 0.0f;

    if (u.y < 9.5f) {
        float2 p = float2(u.x, u.y - 4.8f);
        if (cote > 0.0f) {
            float eye = tat_eye(p, 2.65f, 1.25f, px);
            float er = length(p);
            float ea = tat_ang(p);
            float rays = tat_fill(abs(tat_wrap(ea, ov_tau / 14.0f)) * max(er, 1e-4f) - 0.17f, px)
                       * tat_fill(er - 3.35f, px) * (1.0f - tat_fill(er - 1.95f, px))
                       * smoothstep(0.25f, 0.65f, abs(sin(ea)));
            ink = max(eye, rays);
        } else {
            ink = tat_mandala(p, 3.25f, 8.0f, px);
        }
    }

    if (u.y > 9.4f && u.y < 17.6f) {
        float fi = clamp(floor((u.x + 3.8667f) / 1.9333f), 0.0f, 3.0f);
        float cx = -2.90f + fi * 1.9333f;
        float fx = u.x - cx;
        if (abs(fx) < 0.94f + px) {
            float ring = tat_line(u.y - 11.1f, 1.05f, px);
            float2 sp = float2(fx, u.y - 14.1f);
            float sym_id = (cote > 0.0f) ? fi : (3.0f - fi);
            float d_sym = 10.0f;
            if (sym_id < 0.5f) {
                d_sym = length(sp) - 0.44f;
            } else if (sym_id < 1.5f) {
                d_sym = tat_tri(float2(sp.x, sp.y + 0.46f), 0.50f, 0.94f);
            } else if (sym_id < 2.5f) {
                d_sym = max(length(sp) - 0.52f, -(length(sp - float2(0.22f, 0.06f)) - 0.43f));
            } else {
                d_sym = tat_diamond(sp, 0.44f, 0.64f);
            }
            ink = max(ring, tat_fill(d_sym, px));
        }
    }

    return clamp(ink, 0.0f, 1.0f);
}

// Dessus du pied. u.x : -4..+4, u.y : 0 cheville, 12 orteils, 16 bout.
static float tat_pied(float2 u, float cote, float px) {
    float sx = u.x * ((cote >= 0.0f) ? 1.0f : -1.0f);
    float ink = 0.0f;

    if (u.y > 0.3f && u.y < 11.7f) {
        ink = tat_wave(float2(sx - 0.8f, u.y - 6.2f), 1.95f, px);
        float flow = tat_hatch(u.y - 0.32f * sx + 0.55f * sin(sx * 0.7f), 0.98f, 0.46f, px);
        ink = max(ink, flow * tat_fill(max(1.0f - u.y, u.y - 4.2f), px));
    }

    if (u.y > 12.0f && u.y < 15.8f) {
        float d_toes = min(length(float2(sx + 2.85f, u.y - 13.15f)) - 0.38f,
                       min(length(float2(sx + 1.45f, u.y - 13.50f)) - 0.42f,
                       min(length(float2(sx - 0.00f, u.y - 13.75f)) - 0.46f,
                       min(length(float2(sx - 1.42f, u.y - 13.90f)) - 0.50f,
                           length(float2(sx - 2.80f, u.y - 14.00f)) - 0.58f))));
        ink = max(ink, tat_fill(d_toes, px));
    }

    return clamp(ink, 0.0f, 1.0f);
}

// Autour de la cheville et du bas de la jambe. u.x : 0 devant, tour ≈ 24. u.y : 6..16.
static float tat_cheville(float2 u, float tour, float px) {
    if (u.y < 6.0f || u.y > 16.0f) return 0.0f;
    float t = max(tour, 1e-4f);
    float r_bot = tat_line(u.y - 7.3f, 0.78f, px);
    float r_top = tat_line(u.y - 14.3f, 0.78f, px);
    float f_bot = tat_line(u.y - 8.4f, 0.30f, px);
    float f_top = tat_line(u.y - 13.2f, 0.30f, px);

    float cell = t / 10.0f;
    float tx = tat_wrap(u.x, cell);
    float d_up = tat_tri(float2(tx, u.y - 9.2f), 0.41f * cell, 2.95f);
    float tris = tat_cut(tat_fill(d_up, px), tat_tri(float2(tx, u.y - 9.6f), 0.16f * cell, 1.35f), px);

    float tx2 = tat_wrap(u.x - 0.5f * cell, cell);
    float d_dn = tat_tri(float2(tx2, 12.3f - u.y), 0.28f * cell, 1.85f);
    tris = max(tris, tat_fill(d_dn, px));

    return clamp(max(max(r_bot, r_top), max(max(f_bot, f_top), tris)), 0.0f, 1.0f);
}
//DESSINS-FIN
// L'encre est noire ; elle prend des couleurs des pieds vers la tête, à mesure que le carnet se remplit.
static float3 ov_pigment(float3 p, float part) {
    const float3 noir = float3(0.020f, 0.023f, 0.029f); if (part <= 0.f) return noir; const float g = ov_n3(p * 0.11f + 21.f), x = 5.f * fract(1.7f * ov_n3(p * 0.075f + 5.f) + 0.006f * p.y), u = floor(x);
    const float3 c[6] = {float3(0.004f, 0.080f, 0.098f), float3(0.205f, 0.006f, 0.020f), float3(0.235f, 0.052f, 0.003f), float3(0.074f, 0.008f, 0.165f), float3(0.010f, 0.082f, 0.017f), float3(0.004f, 0.080f, 0.098f)}; // sarcelle, carmin, rouille, violet, vert
    const float3 vif = mix(mix(c[int(u)], c[int(u) + 1], smoothstep(0.42f, 0.58f, x - u)), noir, 0.85f * smoothstep(0.56f, 0.62f, ov_n3(p * 0.13f + 40.f))); // le noir reste par places
    return mix(noir, vif, smoothstep(5.f, -5.f, p.y + 9.f * (g - 0.5f) - 92.f * part));
}
// Où tombe p sur sa peau. Autour d'un membre : cm autour (0 dehors), cm le long.
static float2 ov_autour(float3 p, float3 a, float3 l, float3 dehors, float r) { const float3 q = p - a; const float s = dot(q, l); const float3 x = normalize(dehors - l * dot(dehors, l)), e = q - l * s; return float2(r * atan2(dot(e, cross(l, x)), dot(e, x) + 1e-4f), s); }
static float ov_encreBras(float3 p, float3 n, float3 e, float3 c, float3 w, float cote, float px) {
    const float3 b = normalize(c - e), l = normalize(w - c); float3 N = cross(b, l) + float3(1e-3f * cote, 0.f, 0.f); N = normalize(N.x * cote < 0.f ? -N : N); const float2 u = ov_os(p, e, c, 4.6f, 3.4f), v = ov_os(p, c, w, 4.f, 2.6f);
    if (ovMatin && dot(p - w, l) > 0.f) { const float3 x = normalize(cross(float3(0.f, 1.f, 0.f), l)) * cote, y = cross(l, x) * cote; float3 q = p - w; q = float3(dot(q, x), dot(q, y), dot(q, l)); q.yz = ov_rot(q.yz, -0.62f); return smoothstep(-0.25f, 0.20f, dot(n, y) + (q.z > 10.f ? 0.4f : 0.f)) * tat_main(float2(q.x, q.z < 9.4f ? q.z : 9.4f + length(float2(q.z - 9.4f, q.y + 0.3f))), cote, px); }
    if (v.x < u.x) { const float y = v.y * 25.5f, r = mix(4.0f, 2.7f, smoothstep(6.f, 25.f, y)); return tat_manche(float2(ov_autour(p, c, l, N, r).x, 28.f + y), ov_tau * r, cote, px); }
    const float r = mix(5.0f, 3.7f, u.y); return tat_manche(ov_autour(p, e, b, N, r), ov_tau * r, cote, px);
}
static float ov_encrePied(float3 p, float3 n, float3 c, float cap, float cote, float px) { float3 f = p - float3(c.x, 0.f, c.z); f.xz = ov_rot(f.xz, -cap); f.x *= cote; if (p.y > 8.2f) return tat_cheville(float2(3.8f * atan2(f.x, f.z + 1.f + 1e-4f), p.y), 3.8f * ov_tau, px); return smoothstep(0.05f, 0.45f, n.y) * tat_pied(float2(f.x, f.z), cote, px); }
static float ov_encre(float3 p, float3 n, float3 h, constant astS_Squelette& k, float px) {
    const float3 cou = normalize(k.tete - k.baseCou), av = normalize(cross(float3(1.f, 0.f, 0.f), k.hautDos - k.thorax)); float d1 = 1e3f, d2 = 1e3f; int q = 0; // les deux parties les plus proches : entre elles, un filet de peau nue
    const float ds[7] = {astS_sEll(h - float3(0.f, 0.2f, -0.4f), float3(8.f, 9.6f, 9.8f)), ov_os(p, k.baseCou, k.tete - k.hdH * 6.f, 5.6f, 5.2f).x,
        min(ov_os(p, k.epauleG, k.coudeG, 5.0f, 3.5f).x, ov_os(p, k.coudeG, k.poignetG + (ovMatin ? normalize(k.poignetG - k.coudeG) * 9.f : float3(0.f)), 4.1f, 3.2f).x), min(ov_os(p, k.epauleD, k.coudeD, 5.0f, 3.5f).x, ov_os(p, k.coudeD, k.poignetD + (ovMatin ? normalize(k.poignetD - k.coudeD) * 9.f : float3(0.f)), 4.1f, 3.2f).x),
        ov_os(p, k.genouG, float3(k.chevilleG.x, 3.f, k.chevilleG.z + 5.f), 5.f, 5.f).x, ov_os(p, k.genouD, float3(k.chevilleD.x, 3.f, k.chevilleD.z + 5.f), 5.f, 5.f).x,
        min(ov_os(p * float3(0.72f, 1.f, 1.f), k.thorax, k.hautDos - cou * 2.f, 11.2f, 9.2f).x, ov_os(p * float3(0.72f, 1.f, 1.f), k.bassin, k.thorax, 10.4f, 11.2f).x)};
    for (int i = 0; i < 7; ++i) { if (ds[i] < d1) { d2 = d1; d1 = ds[i]; q = i; } else d2 = min(d2, ds[i]); }
    const float filet = smoothstep(0.15f, 0.9f, d2 - d1);
    if (q == 0) {
        if (!ovMatin) { const float o = smoothstep(0.f, 0.55f, k.cri), cote = h.x > 0.f ? 1.f : -1.f; float3 g = h; g.xz = astS_sTourne(h.xz, -0.34f * o * cote); g.xy = astS_sTourne(g.xy, -0.36f * o * cote); // la nuit, les mains sont sur le crâne
            if (astS_sMainCrane(g, cote, cote * k.trembleDoigt) < 0.25f) { const float3 e = normalize((g - float3(0.f, 1.4f, -0.6f)) / float3(9.f, 10.6f, 10.4f)); const float el = asin(clamp(e.y, -0.99f, 0.99f)), az = atan2(e.z, abs(e.x) + 1e-3f); return tat_main(float2(5.f * az, el < 0.24f ? (el + 0.22f) * 20.4f : 9.4f + (el - 0.24f) * 12.1f), cote, px); } }
        return filet * tat_crane(h, px) * (1.f - smoothstep(6.6f, 7.1f, abs(h.x)) * smoothstep(3.4f, 2.6f, length(h.yz - float2(-1.2f, -0.7f)))); // les oreilles restent nues
    }
    if (q == 1) return filet * tat_cou(ov_autour(p, k.baseCou, cou, k.hdA, 5.4f), 5.4f * ov_tau, px);
    if (q == 2) return filet * ov_encreBras(p, n, k.epauleG, k.coudeG, k.poignetG, 1.f, px);
    if (q == 3) return filet * ov_encreBras(p, n, k.epauleD, k.coudeD, k.poignetD, -1.f, px);
    if (q < 6) { const bool g = q == 4; const float3 a = g ? k.genouG : k.genouD, c = g ? k.chevilleG : k.chevilleD; if (p.y < (ovCourt ? 12.f : 17.f)) return ov_encrePied(p, n, c, g ? 0.20f : -0.22f, g ? -1.f : 1.f, px); const float3 l = normalize(c - a); const float2 u = ov_autour(p, a, l, float3(g ? 1.f : -1.f, 0.f, 0.f), 4.4f); return smoothstep(30.5f, 30.f, u.y) * tat_manche(float2(u.x, 0.80f * u.y - 4.f), 4.4f * ov_tau, g ? -1.f : 1.f, px); }
    // le tronc : la place le long de la colonne, puis l'angle autour
    const float3 o[5] = {k.baseCou, k.hautDos, k.thorax, k.lombe, k.bassin}; float y = 0.f, long_ = 0.f, mieux = 1e3f; float2 z = float2(0.f);
    for (int i = 0; i < 4; ++i) { const float2 a = o[i].yz, b = o[i + 1].yz, ba = b - a, pa = p.yz - a; const float l = length(ba), s = saturate(dot(pa, ba) / (l * l)); const float2 e = pa - ba * s; const float m = length(e); if (m < mieux) { mieux = m; y = long_ + s * l; z = float2((ba.y * e.x - ba.x * e.y) / l, m); } long_ += l; }
    const float an = atan2(p.x * 0.74f, z.x + 1e-4f); const bool devant = abs(an) < 1.571f; const float bord = smoothstep(0.02f, 0.07f, abs(abs(an) - 1.571f));
    return filet * bord * (devant ? tat_torse(float2(12.5f * an, y - 2.f), px) : tat_dos(float2(12.5f * (an > 0.f ? 3.1416f - an : -3.1416f - an), y), px));
}
__attribute__((noinline)) static OvMat ov_matLui(int m, float3 p, float place, thread float3& n, float3 d, float t, constant astS_Squelette& k, thread float& peau, float px, constant OvFilm& f) {
    OvMat s; s.emis = float3(0.f); s.rug = 0.6f; s.f0 = 0.035f; s.fin = 0.f; s.alb = float3(0.3f); peau = 0.f;
    const float3 pt = p - k.tete, h = float3(dot(pt, k.hdD), dot(pt, k.hdH), dot(pt, k.hdA)); const bool tete = dot(pt, pt) < 260.f; const float cri = smoothstep(0.f, 0.55f, k.cri), ouvert = ovMatin ? 0.62f : cri;
    if (m == 0) {
        peau = 1.f; const float b = ov_n3(p * 0.32f + 3.f), b2 = ov_n3(p * 2.1f), sueur = ovMatin ? 0.f : smoothstep(0.62f, 0.86f, ov_n3(p * 0.75f + 11.f)); s.alb = mix(float3(0.415f, 0.250f, 0.168f), float3(0.520f, 0.335f, 0.235f), ovMatin && tete ? 0.62f + 0.22f * (b - 0.5f) : b) * (0.88f + 0.20f * b2); s.rug = mix(0.60f, 0.42f, sueur); s.f0 = 0.028f; s.fin = 0.10f; if (!tete && place > 0.01f) { s.alb = mix(s.alb, float3(0.600f, 0.420f, 0.350f), place); s.rug = mix(s.rug, 0.30f, place); }
        if (tete) {
            const float2 q = float2(abs(h.x), h.y); s.fin += 0.30f * smoothstep(6.9f, 8.0f, q.x) * step(h.y, 3.5f); s.alb = mix(s.alb, float3(0.40f, 0.190f, 0.140f), 0.65f * smoothstep(6.6f, 8.0f, q.x) * step(h.y, 3.5f));
            if (h.z > 1.f) {
                const float2 nz = h.xy - float2(0.f, -2.6f), jo = q - float2(4.3f, -2.6f); s.alb = mix(s.alb, float3(0.50f, 0.235f, 0.175f), 0.42f * exp(-dot(nz, nz) / 3.2f) + (ovMatin ? 0.24f : 0.34f) * exp(-dot(jo, jo) / (ovMatin ? 9.f : 5.5f)));
                const float barbe = smoothstep(-3.6f, -5.4f, h.y + 0.10f * q.x * q.x * 0.35f) * (0.55f + 0.6f * ov_n3(h * float3(3.4f, 2.f, 3.4f))); s.alb = mix(s.alb, s.alb * float3(0.52f, 0.56f, 0.62f), (ovMatin ? 0.13f : 0.60f) * barbe);
                float2 l = h.xy - float2(0.f, ovBouche - 1.5f * cri); if (ovMatin) l.y -= 0.050f * l.x * l.x; const float bo = length(l / float2(2.30f + 0.35f * cri, 0.92f + 3.1f * cri)); s.alb = mix(s.alb, (ovMatin ? float3(0.470f, 0.205f, 0.165f) : float3(0.375f, 0.150f, 0.125f)), 0.75f * smoothstep(1.15f, 0.80f, bo)); s.rug = mix(s.rug, 0.30f, smoothstep(1.1f, 0.9f, bo));
                if (cri < 0.4f) s.alb *= 1.f - 0.70f * exp(-pow((ovMatin ? l.y : l.y + 0.05f * l.x * l.x) / 0.14f, 2.f)) * smoothstep(2.3f, 1.7f, q.x); // la bouche close
                else { const float g = length((l + float2(0.f, 0.f)) / float2(1.25f + 1.2f * cri, 0.2f + 2.85f * cri)); s.alb = mix(s.alb, float3(0.060f, 0.012f, 0.012f), smoothstep(1.04f, 0.82f, g)); }
                const float2 a = float2(1.25f, (ovMatin ? 2.80f : 2.55f) + 1.2f * cri), so = q - a - (ovMatin ? float2(0.f, 0.42f * sin(saturate((q.x - 1.25f) / 3.7f) * 3.1416f)) : float2(0.f)), l2 = float2(ovMatin ? 3.7f : 4.1f, (ovMatin ? -0.15f : 0.35f) - 0.55f * cri), so2 = so - l2 * saturate(dot(so, l2) / dot(l2, l2)); const float poil = ov_n3(float3(h.x * 6.f, h.y * 2.2f + abs(h.x) * 1.6f, 3.f)), le = saturate(dot(so, l2) / dot(l2, l2)); s.alb = mix(s.alb, float3(0.085f, 0.050f, 0.032f), 0.86f * smoothstep(1.f, 0.55f, (length(so2) + 0.16f * (poil - 0.5f)) / mix(0.52f, 0.22f, le)));
                const float2 y = q - float2(3.1f, -0.1f); const float demi = mix(0.05f, 0.92f, ouvert), fente = length((ovMatin ? y + float2(0.f, 0.05f * y.x * y.x) : y) / float2(ovMatin ? 1.50f : 1.62f, demi * (ovMatin && y.y < 0.f ? 0.86f : 1.f))); s.alb *= 1.f - (ovMatin ? 0.16f : 0.42f) * smoothstep(2.3f, 0.7f, length(y / float2(1.7f, 1.35f))); // les cernes
                if (ouvert > 0.15f) { const float2 g = y - float2(h.x > 0.f ? 0.12f : -0.12f, 0.02f); const float ir = length(g), in = smoothstep(1.02f, 0.90f, fente); float3 o = float3(0.55f, 0.50f, 0.46f) * (1.f - 0.30f * smoothstep(0.8f, 1.7f, abs(y.x))); o = mix(o, float3(0.115f, 0.062f, 0.030f), smoothstep(0.74f, 0.66f, ir)); o = mix(o, float3(0.008f), smoothstep(ovMatin ? 0.34f : 0.60f, ovMatin ? 0.28f : 0.52f, ir)); s.alb = mix(s.alb, o, in); s.rug = mix(s.rug, 0.05f, in); s.alb *= 1.f - (ovMatin ? (y.y > 0.f ? 0.78f : 0.34f) : 0.80f) * exp(-pow((fente - 1.f) / (ovMatin ? 0.11f : 0.13f), 2.f)); if (ovMatin) s.alb *= 1.f - 0.45f * in * smoothstep(0.10f, 0.55f, y.y); }
                else s.alb *= 1.f - 0.82f * exp(-pow((y.y + 0.42f - 0.10f * y.x * y.x) / 0.15f, 2.f)) * smoothstep(1.75f, 1.35f, abs(y.x)); // les paupières serrées
                s.alb *= 1.f - 0.20f * exp(-pow((h.y - 5.6f - 0.4f * sin(h.x * 0.7f)) / 0.20f, 2.f)) * cri; // le front plissé
            }
        } else s.alb = mix(s.alb, float3(0.470f, 0.240f, 0.185f), 0.34f * smoothstep(9.f, 3.f, p.y) + 0.26f * smoothstep(16.f, 4.f, min(length(p - k.coudeG), length(p - k.coudeD)))); // coudes, pieds
        const float encre = ov_encre(p, n, h, k, px / clamp(-dot(n, d), 0.35f, 1.f)); s.alb = mix(s.alb, ov_pigment(p, f.couleurs), 0.90f * encre); s.fin *= 1.f - 0.6f * encre;
        if (!ovMatin && f.effet > 0.f) { const float onde = 0.5f + 0.5f * sin(p.y * 0.11f - f.temps * 1.5f + 2.f * ov_n3(p * 0.05f)); s.emis += encre * f.effet * (0.05f + 0.34f * onde * onde) * ov_teinte(0.018f * p.y + 0.05f * f.temps + 0.25f * ov_n3(p * 0.04f + 7.f)); } // quand ça monte, l'encre s'allume
    } else if (m == 1) {
        const float3 c = ovHaut[ovScene]; const float tr = ov_n3(p * float3(1.9f, 2.4f, 1.9f)), g = ov_n3(p * 0.09f); s.alb = c * (0.74f + 0.30f * tr + 0.16f * g); s.rug = 0.94f; s.f0 = 0.02f; s.fin = 0.12f;
        if (ovScene == 1) { const float cote = abs(fract(p.y * 0.42f) - 0.5f); s.alb *= 0.86f + 0.28f * smoothstep(0.1f, 0.4f, cote) * step(p.y, k.bassin.y + 16.f); }
        if (ovScene == 2) s.alb = mix(s.alb, float3(0.30f, 0.34f, 0.40f), 0.55f * smoothstep(0.44f, 0.48f, abs(fract(p.y * 0.145f) - 0.5f) + 0.02f)); // des rayures passées
        if (!ovMatin) s.alb *= 1.f - 0.34f * smoothstep(0.35f, 0.75f, exp(-dot(p - k.thorax - float3(0.f, 3.f, -9.f), (p - k.thorax - float3(0.f, 3.f, -9.f)) * float3(1.6f, 0.45f, 1.f)) / 95.f) + 0.25f * (g - 0.5f)); // la sueur, le long du dos
    } else {
        const float3 c = ovBas[ovScene]; const float tr = ov_n3(p * float3(3.1f, 1.1f, 3.1f)), g = ov_n3(p * 0.11f + 5.f), use = exp(-pow((place - 1.f) / 0.13f, 2.f)) + 0.55f * smoothstep(0.15f, 0.55f, place) * step(place, 1.f) * smoothstep(-0.1f, 0.7f, n.y);
        s.alb = c * (0.72f + 0.42f * tr + 0.20f * (g - 0.5f)); if (ovScene == 0 || ovScene == 2) { s.alb = mix(s.alb, float3(0.215f, 0.285f, 0.375f) * (0.75f + 0.4f * tr), 0.62f * saturate(use) * (0.65f + 0.6f * g)); s.alb = mix(s.alb, float3(0.40f, 0.255f, 0.095f), 0.8f * smoothstep(0.008f, 0.003f, abs(place - 1.935f)) * step(0.4f, fract((p.x + p.z) * 1.3f))); }
        else s.alb = mix(s.alb, c * 1.7f, 0.35f * saturate(use)); s.rug = 0.88f; s.f0 = 0.025f;
    }
    (void)d; (void)t; return s;
}

// ── De quoi il est fait, quand la lumière l'a pris : ce qu'il voit de lui-même. ──
__attribute__((noinline)) static float3 ov_astral(float3 p, float3 n, float3 d, float t, int mat, float mince, float ao, constant astS_Squelette& k, float temps) {
    const float nv = saturate(-dot(n, d)), bord = pow(1.f - nv, 1.9f); const float3 teint = mat == 0 ? float3(0.30f, 0.43f, 0.82f) : mat == 1 ? float3(0.17f, 0.27f, 0.66f) : mat == 2 ? float3(0.028f, 0.042f, 0.14f) : float3(0.09f, 0.17f, 0.52f);
    float3 w = p * float3(0.16f, 0.07f, 0.16f) - float3(0.f, temps * 0.5f, 0.f); w += 0.9f * astS_sBruit(w * 0.8f + 5.f); float veine = astS_sBruit(w * 1.6f) * 2.f - 1.f; veine = exp(-veine * veine * 34.f); const float courant = 0.62f + 0.45f * astS_sBruit(w) + 0.60f * veine * smoothstep(0.35f, 0.9f, nv), cle = saturate(dot(n, normalize(float3(0.75f, 0.62f, -0.10f))));
    float3 c = teint * (0.02f + 0.58f * cle * cle + 0.05f * saturate(n.y)) * ao; c += teint * float3(0.9f, 1.05f, 1.25f) * (0.06f + 0.22f * mince * mince) * courant * mix(0.2f, 1.f, ao); c += astS_S_ARGENT * bord * (mat == 2 ? 0.30f : 1.15f) * mix(1.f, 0.5f, smoothstep(350.f, 900.f, t)) * (0.25f + 0.75f * ao); c *= 0.64f;
    const float3 hc = p - k.coeur, pt = p - k.tete; c += astS_S_OR * exp(-dot(hc, hc) / 420.f) * (0.12f + 0.10f * k.batt) * (0.3f + 0.7f * nv);
    const float3 o = p - d * 60.f; const float2 a = astS_sRayonOs(o, d, k.bassin + float3(0.f, 9.f, 3.f), k.thorax), b = astS_sRayonOs(o, d, k.thorax, k.baseCou), e = astS_sRayonOs(o, d, k.baseCou, k.tete); float2 r = float2(a.x, 0.40f * a.y); if (b.x < r.x) r = float2(b.x, 0.40f + 0.38f * b.y); if (e.x < r.x) r = float2(e.x, 0.78f + 0.22f * e.y); // la montée, le long du dos
    const float v = astS_sVague(temps, r.y), tronc = mat == 4 ? 0.30f : mat == 0 ? 0.40f : mat == 2 ? 0.15f : 1.f; c += mix(float3(1.f, 0.60f, 0.32f), float3(1.f, 0.80f, 0.64f), r.y) * tronc * (exp(-r.x * r.x / 7.f) * (0.05f + 0.30f * v) + exp(-r.x * r.x / 90.f) * 0.13f * v) * (0.4f + 0.6f * nv);
    return c + float3(1.f, 0.84f, 0.70f) * exp(-dot(pt, pt) / 170.f) * (0.06f + 0.06f * k.cri + 0.03f * astS_sVague(temps, 1.f)) * (mat == 2 ? 0.10f : 1.f) * ao * (0.3f + 0.7f * nv);
}
// La montée lui sort par les yeux et la bouche.
static float3 ov_yeux(float3 p, int mat, constant astS_Squelette& k, float3 c) {
    const float feu = smoothstep(0.35f, 1.f, k.cri), cri = smoothstep(0.f, 0.55f, k.cri); if (mat != 0 || feu <= 0.f) return c; const float3 pt = p - k.tete, h = float3(dot(pt, k.hdD), dot(pt, k.hdH), dot(pt, k.hdA)); if (h.z < 0.5f || abs(h.x) > 6.2f || dot(pt, pt) > 260.f) return c;
    const float oeil = length((float2(abs(h.x), h.y) - float2(3.1f, -0.1f)) / float2(1.70f, 0.14f + 0.80f * cri)); c += float3(1.f, 0.62f, 0.30f) * 0.24f * feu * exp(-1.5f * max(oeil - 0.9f, 0.f)); if (h.z > 3.f) c = mix(c, mix(float3(1.75f, 1.60f, 1.30f), float3(1.15f, 0.66f, 0.30f), smoothstep(0.15f, 1.f, oeil)), smoothstep(1.06f, 0.80f, oeil) * feu);
    const float2 b = h.xy - float2(0.f, -6.35f - 1.5f * cri); const float bo = length(b / float2(1.1f + (1.30f - 0.12f * b.y) * cri, 0.16f + 3.05f * cri)); c += float3(1.f, 0.58f, 0.26f) * 0.20f * feu * exp(-2.f * max(bo - 0.9f, 0.f)); return mix(c, mix(float3(1.70f, 1.42f, 1.02f), float3(0.66f, 0.26f, 0.13f), smoothstep(0.10f, 1.f, length((b - float2(0.f, -0.5f)) / float2(2.1f, 2.9f)))), smoothstep(1.04f, 0.84f, bo) * feu);
}

// ── Un rayon dans la scène. ──
constant float ovLoin = ovScene == 1 ? 640.f : ovScene == 2 ? 1300.f : 640.f;
constant float ovExpo[5] = {1.f, 1.f, 1.f, 1.f, 1.f};
constant float ovAir[5] = {0.85f, 1.5f, 0.55f, 1.3f, 0.75f};
// Sols et murs : la distance le long du rayon, d'un coup. n : leur face.
static void ov_plan(float e, int me, float3 ne, thread float& t, thread int& m, thread float3& n) { if (e > 0.f && e < t) { t = e; m = me; n = ne; } }
static float ov_plans(float3 o, float3 d, thread int& m, thread float3& n) {
    float t = 1e5f; m = -1; n = float3(0.f, 1.f, 0.f); if (ovScene == 1 || ovScene == 2) return t; const float3 u = float3(0.f, 1.f, 0.f);
    if (ovScene == 0) { ov_plan((-2.1f - o.y) / d.y, 10, u, t, m, n); const float e = -o.y / d.y; if (length(o.xz + d.xz * e - float2(4.f, 18.f)) < 104.f) ov_plan(e, 11, u, t, m, n); ov_plan((-132.f - o.z) / d.z, 12, float3(0.f, 0.f, 1.f), t, m, n); ov_plan((-192.f - o.x) / d.x, 13, float3(1.f, 0.f, 0.f), t, m, n); }
    else if (ovScene == 3) { ov_plan((-1.2f - o.y) / d.y, 50, u, t, m, n); const float e = -o.y / d.y; if (length(o.xz + d.xz * e - float2(0.f, 12.f)) < 152.f) ov_plan(e, 51, u, t, m, n); }
    else { ov_plan(-o.y / d.y, 60, u, t, m, n); ov_plan((-112.f - o.z) / d.z, 61, float3(0.f, 0.f, 1.f), t, m, n); ov_plan((-168.f - o.x) / d.x, 62, float3(1.f, 0.f, 0.f), t, m, n); }
    return t;
}
static float ov_presDuSol(float3 p) { return ovScene == 0 ? min(p.y, min(p.z + 132.f, p.x + 192.f)) : ovScene == 3 ? p.y : ovScene == 4 ? min(p.y, min(p.z + 112.f, p.x + 168.f)) : 1e3f; }
struct OvFige { OvFilm f; astS_Squelette k; OvLum l; astS_SortieVue w; float3 o; astS_Corde corde; float4 file[21], boites[5]; }; // o : l'œil, dans son repère ; file : la corde à l'écran, sa profondeur, sa longueur ; boites : quatre segments chacune
kernel void ouvertureFige(device OvFige& g [[buffer(0)]], constant Camera& c [[buffer(1)]], constant TripU& t [[buffer(2)]]) { const OvFilm f = ov_film(t); g.f = f; g.k = ov_squelette(f, t.fin); g.l = ov_lumieres(f); const astS_SortieVue w = ov_vue(f, t.fin, c.projection.z / max(c.monde.y, 1.f)); g.w = w; g.o = astS_sVersCorps(w.oeil);
    astS_Corde k = astS_cordeOuverture(w, f.q, f.temps); k.presence *= f.q > 0.30f && f.q < 1.f && !ovMatin ? astPas(0.33f, 0.46f, f.q) * (1.f - smoothstep(0.95f, 1.f, f.q)) : 0.f; g.corde = k; float l = 0.f; float3 av = float3(0.f);
    float4 p[21]; for (int i = 0; i < 21; ++i) { const float3 x = astS_sPoint(k, pow(float(i) / 20.f, 1.55f)), r = x - w.oeil; float3 e = float3(dot(r, w.droite), dot(r, w.haut), dot(r, w.avant)); e.xy *= w.focale / max(e.z, 1.f); if (i > 0) l += length(x - av); av = x; p[i] = float4(e, l); g.file[i] = p[i]; }
    for (int b = 0; b < 5; ++b) { float4 x = float4(1e5f, 1e5f, -1e5f, -1e5f); float z = 1e5f; for (int i = 4 * b; i <= 4 * b + 4; ++i) if (p[i].z > 4.f) { x.xy = min(x.xy, p[i].xy); x.zw = max(x.zw, p[i].xy); z = min(z, p[i].z); } const float m = k.rayon * 13.f * w.focale / max(z, 4.f); g.boites[b] = float4(x.xy - m, x.zw + m); } }
static float4 ov_corde(astS_SortieVue v, float2 uv, constant OvFige& g, float prof, float pix) {
    float mieux = 1e9f, f0 = 0.f; int s = 0; for (int b = 0; b < 5; ++b) { const float4 x = g.boites[b]; if (any(uv < x.xy) || any(uv > x.zw)) continue;
        for (int i = 4 * b + 1; i <= 4 * b + 4; ++i) { const float4 c0 = g.file[i - 1], c = g.file[i]; if (c0.z <= 4.f || c.z <= 4.f) continue; const float2 e = c.xy - c0.xy, q = uv - c0.xy; const float h = saturate(dot(q, e) / max(dot(e, e), 1e-9f)), f = h * c0.z / max(c.z - h * (c.z - c0.z), 1e-3f), d = length(q - e * h) * mix(c0.z, c.z, f); if (d < mieux) { mieux = d; s = i; f0 = f; } } }
    if (s == 0 || mieux > g.corde.rayon * 12.f * v.focale) return float4(0.f);
    const float ta = pow(float(s - 1) / 20.f, 1.55f), tb = pow(float(s) / 20.f, 1.55f); return astS_cordePeinte(v, uv, g.corde, prof, pix, mix(ta, tb, f0), g.file[s - 1].w, g.file[s].w - g.file[s - 1].w, ta, tb);
}
// Le champ : ce qui est posé là, et lui si le rayon passe près de lui (quoi : 1), avec ses plis (2). Écrit une seule fois : hors ligne.
// x : distance, y : matière, z : place le long d'une jambe.
__attribute__((noinline)) static float3 ov_champ(float3 p, constant OvFige& g, int quoi) { int l = 10; const float a = quoi & 4 ? 1e4f : ov_lieu(p, g.f, l, quoi >> 4); if (quoi & 1) { const float3 b = ov_lui(p, g.k, (quoi & 2) != 0); if (b.x < a) return b; } return float3(a, float(l), 0.f); }
// Les cubes : bornes, en cm. Le champ vrai coûte cher ; de loin et pour les ombres, la valeur rangée suffit.
constant float3 ovCubeBas[5] = {float3(-194.f, -4.f, -134.f), float3(-360.f, -14.f, -440.f), float3(-190.f, -50.f, -260.f), float3(-262.f, -2.f, -262.f), float3(-170.f, -1.f, -114.f)};
constant float3 ovCubeHaut[5] = {float3(130.f, 232.f, 116.f), float3(300.f, 250.f, 240.f), float3(150.f, 440.f, 110.f), float3(274.f, 46.f, 274.f), float3(96.f, 208.f, 92.f)};
constant float3 ovLuiBas = float3(-50.f, -2.f, -36.f), ovLuiHaut = float3(50.f, 100.f, 56.f);
constant bool ovDehors = ovScene == 1 || ovScene == 2;
kernel void ouvertureCubeLieu(uint3 i [[thread_position_in_grid]], constant OvFige& g [[buffer(0)]], constant uint& z0 [[buffer(1)]], texture3d<float, access::write> cube [[texture(0)]]) { i.z += z0; const float3 n = float3(cube.get_width(), cube.get_height(), cube.get_depth()); int m; cube.write(float4(ov_lieu(mix(ovCubeBas[ovScene], ovCubeHaut[ovScene], (float3(i) + 0.5f) / n), g.f, m, ovScene == 4 || ovDehors ? 1 : 0)), i); }
kernel void ouvertureCubeLui(uint3 i [[thread_position_in_grid]], constant OvFige& g [[buffer(0)]], texture3d<float, access::write> cube [[texture(0)]]) { const float3 n = float3(cube.get_width(), cube.get_height(), cube.get_depth()); cube.write(float4(ov_lui(mix(ovLuiBas, ovLuiHaut, (float3(i) + 0.5f) / n), g.k, false).x), i); }
static float ov_gros(float3 p, texture3d<float> lieu, texture3d<float> lui, bool avec) {
    constexpr sampler s(filter::linear, address::clamp_to_edge); const float3 a = ovCubeBas[ovScene], b = ovCubeHaut[ovScene], q = clamp(p, a, b); const float v = lieu.sample(s, (q - a) / (b - a)).r, e = length(p - q); float d = ovScene == 3 ? v : max(v - e, e); if (e <= 0.f) d = v;
    if (avec) { const float3 u = clamp(p, ovLuiBas, ovLuiHaut); const float x = length(p - u), v1 = lui.sample(s, (u - ovLuiBas) / (ovLuiHaut - ovLuiBas)).r; d = min(d, max(v1 - x, x)); } return d;
}
static float ov_fond(float3 o, float3 d) { return ovScene == 2 && d.y < 0.f ? min(ovLoin, (o.y + 20.f) / -d.y) : ovLoin; } // la mer arrête le rayon
static float ov_debut(float3 o, float3 d) { return ovScene == 1 && d.y < 0.f && o.y > 150.f ? (o.y - 150.f) / -d.y : 24.f; }
static float3 ov_face(float3 p, float e, constant OvFige& g, int quoi) { float3 n = float3(0.f); for (int i = 0; i < 4; ++i) { const float3 u = 0.5773f * (2.f * float3(((i + 3) >> 1) & 1, (i >> 1) & 1, i & 1) - 1.f); n += u * ov_champ(p + u * e, g, quoi).x; } return normalize(n); }
// Ce qui reste du lieu : il se défait de loin en loin, jusqu'à l'îlot où il est assis. bord : la tranche, qui luit.
static float ov_reste(float3 p, constant OvFilm& f, thread float& bord) {
    bord = 0.f; if (f.part <= 0.f) return 1.f; const float r = length((p - float3(0.f, 4.f, 9.f)) * float3(1.f, 1.15f, 1.f)), l = 60.f + 700.f * pow(1.f - f.part, 2.1f), n = 0.55f * ov_n3(p * 0.021f) + 0.30f * ov_n3(p * 0.067f + 7.f) + 0.15f * ov_n3(p * 0.19f);
    const float s = (r - l) / (0.30f * l + 14.f) + (n - 0.5f) * 1.7f; bord = 0.8f * exp(-s * s / 0.0035f) + 0.22f * exp(-s * s / 0.05f); return 1.f - smoothstep(-0.05f, 0.05f, s);
}
static float3 ov_cosmos(float3 d, float q, float temps, float px) { const float ciel = astPas(0.36f, 0.62f, q); return ciel < 0.001f ? float3(0.f) : (astNuees(d, temps, 4) * 0.46f + astA_etoiles(d, 31.f, 0.26f, 0.5f * px, 1.1f) + astA_etoiles(d.yzx, 89.f, 0.20f, 0.5f * px, 0.34f)) * ciel + astClarte(d, temps) * astPas(0.55f, 0.80f, q); }

static float ov_range(float e, int m) { return (floor(e * 32.f) + (float(m) + 0.5f) / 128.f) / 32.f; }
static float ov_lit(float x, thread int& m) { if (x > 9e4f) { m = -1; return x; } const float y = x * 32.f, e = floor(y); m = int((y - e) * 128.f); return (e + 0.5f) / 32.f; }
// Quoi calculer quand on sait ce qu'on touche : lui seul, ou cet objet-là seul.
static int ov_quoi(int m) { return m < 10 ? 5 : 16 * m; }

// 1. À demi-définition : où ça touche, trois ombres, les creux. Là où il ne reste que le ciel : le ciel, et une distance de 2e5.
// Le sol dehors est une hauteur : sa pente se calcule avec elle, et un seul essai suffit pour le toucher.
static float3 ov_dn2(float2 x) { const float2 g = floor(x), f = x - g, u = f * f * f * (f * (f * 6.f - 15.f) + 10.f), v = 30.f * f * f * (f * (f - 2.f) + 1.f); const int3 i = int3(int2(g), 7); const float a = astS_sH(i), b = astS_sH(i + int3(1, 0, 0)), c = astS_sH(i + int3(0, 1, 0)), d = astS_sH(i + int3(1, 1, 0)); return float3(mix(mix(a, b, u.x), mix(c, d, u.x), u.y), v.x * mix(b - a, d - c, u.y), v.y * mix(c - a, d - b, u.x)); }
static float3 ov_solPente(float2 q) { // x : la hauteur, yz : la pente
    const float2 c = q - float2(0.f, 8.f); const float r = max(length(c), 0.01f); const float2 e = c / r;
    if (ovScene == 1) { const float x = saturate((r - 34.f) / 86.f), l = x * x * (3.f - 2.f * x), y = saturate((r - 8.f) / 32.f), s = y * y * (3.f - 2.f * y); const float3 a = ov_dn2(q * 0.012f + 5.f), b = ov_dn2(q * 0.041f), g = ov_dn2(q * 0.16f); const float h = 15.f * a.x + 5.f * b.x - 7.f; return float3(l * h + 1.1f * g.x * s, l * (0.18f * a.yz + 0.205f * b.yz) + 6.f * x * (1.f - x) / 86.f * h * e + 1.1f * (0.16f * g.yz * s + g.x * 6.f * y * (1.f - y) / 32.f * e)); }
    const float2 v = float2(-0.66f, -0.75f); const float m = max(dot(q, v) - 70.f, 0.f), x = saturate((r - 30.f) / 50.f), w = x * x * (3.f - 2.f * x); const float3 a = ov_dn2(q * 0.05f), b = ov_dn2(q * 0.035f), g = ov_dn2(q * 0.017f + 4.f); const float k = saturate((g.x - 0.3f) / 0.4f), K = k * k * (3.f - 2.f * k), f = q.x * 0.33f + 7.2f * b.x, s = sin(f), h = 2.6f * a.x + 0.9f * s * K - 1.2f;
    const float y = saturate((238.f - dot(q, v)) / 118.f), F = y * y * (3.f - 2.f * y); const float2 z = q - ovPlanche.xz; const float tas = ovMatin ? 5.5f * exp(-dot(z, z) / 380.f) : 0.f; // près de l'eau, le sable est lisse ; au pied de la planche, un petit tas
    return float3(-0.085f * m - 0.00010f * m * m + tas + F * w * h, (m > 0.f ? -0.085f - 0.0002f * m : 0.f) * v - tas * z / 190.f - 6.f * y * (1.f - y) / 118.f * w * h * v + F * (6.f * x * (1.f - x) / 50.f * h * e + w * (0.13f * a.yz + 0.9f * (cos(f) * (float2(0.33f, 0.f) + 0.252f * b.yz) * K + s * 6.f * k * (1.f - k) / 0.4f * 0.017f * g.yz))));
}
constant int ovSol = ovScene == 1 ? 30 : 40;
// Où le rayon touche ce sol : on descend prudemment, puis droit dessus.
static float ov_solTouche(float3 o, float3 d, float loin, thread float3& n) {
    if (d.y > -0.004f) return 1e5f; const float l = length(d.xz); float t = max(((ovScene == 1 ? 14.5f : 2.5f) - o.y) / d.y, 1.f); float3 s = float3(0.f); bool vu = false;
    for (int i = 0; i < 14 && t < loin; ++i) { const float3 p = o + d * t; s = ov_solPente(p.xz); const float e = p.y - s.x; if (e < 0.0006f * t) { vu = true; break; } const float v = dot(s.yz, d.xz); t += e / max(-d.y + (i < 6 ? max(v, 0.22f * l) : v), i < 6 ? 0.02f : 0.30f * -d.y + 0.01f); }
    n = normalize(float3(-s.y, 1.f, -s.z)); return t < loin && (vu || o.y + d.y * t - s.x < 0.02f * t) ? t : 1e5f;
}
fragment VoilePresence ouvertureLoin(VoileSortie s [[stage_in]], constant Camera& c [[buffer(0)]], constant TripU& t [[buffer(1)]], constant OvFige& g [[buffer(2)]], texture3d<float> lieu3 [[texture(4)]], texture3d<float> lui3 [[texture(5)]]) {
    VoilePresence r; r.couleur = float4(1.f); r.distance = 1e5f; constant OvFilm& f = g.f; constant astS_Squelette& k = g.k; constant OvLum& l = g.l; if (!ovMatin && f.q >= 0.93f) return r;
    const TripVue v = voileVue(s.uv, t.feu.zw, c, t); const float3 dm = astS_sortieDirection(g.w, float2(v.ecran.x, -v.ecran.y)), o = g.o, d = astS_sDirCorps(dm);
    int mp; float3 n, ns = float3(0.f, 1.f, 0.f); const float tp = ov_plans(o, d, mp, n), fond = ov_fond(o, d), ts = ovDehors ? ov_solTouche(o, d, fond, ns) : 1e5f, loin = min(min(fond, tp), ts); const int lui = astS_sFantome(o, d, k).x < 7.f ? 1 : 0; bool touche = false; float e = ov_debut(o, d); int mm = 10;
    if (f.part > 0.55f && !lui) { const float a = (0.f - o.y) / min(d.y, -1e-4f); if (a < 0.f || length(o.xz + d.xz * a - float2(0.f, 9.f)) > 230.f) { r.couleur = float4(ov_cosmos(dm, f.q, f.temps, v.pixel), 1.f); r.distance = 2e5f; return r; } }
    for (int i = 0; i < 64 && e < loin; ++i) { const float3 x = o + d * e; float h = ov_gros(x, lieu3, lui3, lui != 0) - (ovDehors ? 3.5f : 2.f); if (ovScene == 4) h = min(h, max(abs(x.z + 24.5f) - 4.5f, min(abs(x.x - 55.f) - 48.f, abs(x.y - 203.f) - 4.f))); if (h < 2.f || (ovDehors && any(clamp(x, ovCubeBas[ovScene], ovCubeHaut[ovScene]) != x))) { const float3 y = ov_champ(x, g, ovDehors ? lui | 16 : lui); h = y.x; mm = int(y.y + 0.5f); if (h < 0.0005f * e) { touche = true; break; } } e += h; }
    const bool plan = e >= loin && tp <= loin; const bool sol = ovDehors && e >= loin && ts <= loin; if (plan) { e = tp; touche = true; mm = mp; } else if (sol) { e = ts; touche = true; mm = ovSol; n = ns; } else if (e < loin) touche = true;
    const float3 p = o + d * min(e, loin); float bord; if (f.part > 0.f && (!touche || ov_reste(p, f, bord) < 0.004f) && !(lui && ov_lui(p, k, false).x < 2.f) && (touche || f.part > 0.9f)) { r.couleur = float4(ov_cosmos(dm, f.q, f.temps, v.pixel), 1.f); r.distance = 2e5f; return r; }
    if (!touche) { if (ovScene == 1) r.couleur = float4(ov_dehors(o, d, f.temps), 1.f); return r; }
    r.distance = ov_range(e, mm); if (!plan && !sol) n = ov_face(p, max(0.0010f * e, 0.32f), g, ov_quoi(mm)); const float3 p1 = p + n * (0.9f + 0.002f * e);
    float3 om = float3(0.f);
    for (int j = 0; j < 3; ++j) {
        const float3 q = l.p[j] - p; const float x = length(q), at = ov_porte(x, l.r[j]); const float3 u = q / x; if (max(l.c[j].r, l.c[j].b) * at < 0.02f || dot(n, u) < -0.35f) continue;
        const float dur = l.r[j] > 1e4f ? 26.f : ovScene == 4 ? (ovMatin ? 18.f : j == 0 ? 4.f : 9.f) : 9.f, fin = min(x - (j > 0 ? 15.f : ovScene == 2 ? 27.f : ovScene == 4 && !ovMatin ? 48.f : ovScene == 0 && !ovMatin ? 30.f : 15.f), 380.f); const bool avec = astS_sFantome(p1, u, k).x < 16.f; float a = 1.f, y = 1.5f; for (int i = 0; i < (ovScene == 4 ? 44 : 14) && y < fin; ++i) { const float h = ov_gros(p1 + u * y, lieu3, lui3, avec) + 0.3f; a = min(a, dur * h / y); if (a < 0.01f) break; y += ovScene == 4 ? clamp(0.42f * h, 0.8f + 0.02f * y, 16.f) : clamp(h, 2.2f + 0.05f * y, 40.f); } a = saturate(a); om[j] = a * a * (3.f - 2.f * a);
    }
    const float bas = !ovDehors || sol ? -1e3f : ovScene == 1 ? ov_solForet(p.xz) : ov_solPlage(p.xz); float occ = 0.f, q = 1.f; for (int i = 0; i < 3; ++i) { const float h = 1.6f + 8.f * float(i); const float3 x = p + n * h; occ += max(h - min(ov_gros(x, lieu3, lui3, true), min(ov_presDuSol(x), x.y - bas)), 0.f) * q; q *= 0.55f; } r.couleur = float4(om, saturate(1.f - occ * 0.085f)); return r;
}

// 2. En pleine définition. Un rayon, peint : tout ce qui est vrai, puis ce qui s'en va.
struct OvTrait { float3 c; float t; bool lui; };
struct OvTouche { float t, place; int m; bool plan, touche; float3 n; }; // m < 10 : lui
// La première surface à partir de t, ou le plan qui l'arrête, ou rien : le dehors.
// La distance à lui, en gros, et le sens qui va de lui à p.
static float4 ov_lueur(float3 p, constant astS_Squelette& k) {
    const float3 a[3] = {k.bassin, k.hancheG, k.hancheD}, b[3] = {k.tete, k.genouG, k.genouD}; float4 r = float4(0.f, 1.f, 0.f, 1e3f);
    for (int i = 0; i < 3; ++i) { const float3 u = b[i] - a[i], v = p - a[i], q = v - u * saturate(dot(v, u) / dot(u, u)); const float l = length(q); if (l - 9.f < r.w) r = float4(q / max(l, 0.1f), l - 9.f); } return r;
}
static OvTouche ov_touche(float3 o, float3 d, float t, bool colle, int lui, float px, constant OvFige& g) {
    OvTouche r; r.place = 0.f; r.m = -1; r.touche = false; int mp; const float tp = ov_plans(o, d, mp, r.n), fin = min(ov_fond(o, d), tp); r.plan = colle && tp < 9e4f && abs(t - tp) < 0.004f * tp;
    if (ovDehors && lui == 16 * ovSol && t < fin) { float3 s = float3(0.f); for (int i = 0; i < 3; ++i) { const float3 p = o + d * t; s = ov_solPente(p.xz); const float e = p.y - s.x, k = min(d.y - dot(s.yz, d.xz), -0.02f); t -= clamp(e / k, -0.05f * t, 0.05f * t); if (abs(e) < 0.9f * px * t) break; } r.n = normalize(float3(-s.y, 1.f, -s.z)); r.t = t; r.m = ovSol; r.touche = r.plan = true; return r; }
    if (!r.plan) { for (int i = 0; i < 9 && t < fin; ++i) { const float3 h = ov_champ(o + d * t, g, lui); r.m = int(h.y + 0.5f); r.place = h.z; t += h.x; if (abs(h.x) < max(0.32f * px * t, 0.10f)) { r.touche = true; break; } } r.plan = !r.touche && t >= fin && tp <= fin; if (!r.touche && t < fin) r.touche = true; }
    if (r.plan) { t = tp; r.m = mp; r.touche = true; } r.t = t; return r;
}
// Ce qui est devant, au bord : le plus près que le rayon en passe, compté en pixels, dit la part qu'il prend.
static float ov_devant(float3 o, float3 d, float pres, int lui, float px, constant OvFige& g, thread OvTouche& r) {
    int mp; const float fin = min(ov_plans(o, d, mp, r.n), pres * 1.06f + 5.f); float t = max(min(pres, 1500.f) * 0.988f - 0.5f, 8.f), mieux = 1e3f; r.plan = false; r.touche = true; r.t = t; r.m = 10; r.place = 0.f;
    for (int i = 0; i < 12 && t < fin; ++i) { const float3 h = ov_champ(o + d * t, g, lui); const float e = h.x / (px * t); if (e < mieux) { mieux = e; r.t = t; r.m = int(h.y + 0.5f); r.place = h.z; } if (e < 0.30f) { r.t = t + h.x; mieux = 0.f; break; } t += max(h.x, 0.45f * px * t); }
    return saturate(1.15f - mieux);
}
// Hors ligne : sans cela, chaque pixel réserve la place du plus gros des chemins.
__attribute__((noinline)) static OvTrait ov_peindre(float3 o, float3 d, float3 dm, OvTouche h, float4 om, float px, constant OvFige& g) {
    constant OvFilm& f = g.f; constant astS_Squelette& k = g.k; constant OvLum& l = g.l; OvTrait r; r.t = 1e5f; r.lui = false; float t = h.t; const int m = h.m; const bool plan = h.plan; const float T = f.temps;
    float3 c = float3(0.f); float reste = 1.f, bord = 0.f; const float onde = f.onde;
    if (!h.touche) { if (ovScene == 1 && om.w > 0.f) c = om.rgb; else c = ov_dehors(o, d, T); reste = 1.f - smoothstep(0.05f, 0.55f, f.part + 0.35f * (ov_n3(d * 5.f) - 0.5f)); t = 1e5f; }
    else {
        const float3 p = o + d * t; const bool lui = m < 10; r.lui = lui; float3 n = plan ? h.n : ov_face(p, max(0.6f * px * t, lui ? 0.07f : 0.14f), g, lui ? 7 : 16 * m);
        if (dot(n, d) > 0.f) n = normalize(n - 1.02f * dot(n, d) * d); r.t = t; float peau = 0.f; const float3 v = -d;
        const float vague = lui && !ovMatin ? smoothstep(onde + 9.f, onde - 9.f, length(p - k.coeur) + 14.f * (ov_n3(p * 0.16f - float3(0.f, T * 0.7f, 0.f)) - 0.5f)) : 0.f; const float ao = om.w;
        if (vague < 0.999f) {
            const OvMat s = lui ? ov_matLui(m, p, h.place, n, d, t, k, peau, px * t, f) : ov_matiere(m, p + float3(0.f, ovScene == 0 ? 2.1f : ovScene == 3 ? 1.2f : 0.f, 0.f), n, d, t, f); const float nv = saturate(dot(n, v)); c = s.emis;
            for (int i = 0; i < 3; ++i) { const float3 q = l.p[i] - p; const float dist = length(q); const float3 u = q / dist; const float att = ov_porte(dist, l.r[i]), ob = (i == 0 ? om.x : i == 1 ? om.y : om.z) * (i == 0 ? ov_rayon(p) : 1.f); if (att * ob < 0.002f) continue; c += l.c[i] * att * ob * ov_brdf(n, v, u, s, peau); }
            const float fr = s.f0 + (1.f - s.f0) * pow(1.f - nv, 5.f) * (1.f - s.rug * 0.85f); c += s.alb * mix(l.bas, l.haut, 0.5f + 0.5f * n.y) * mix(ao, 1.f, 0.15f * peau) * mix(float3(1.f), float3(1.f, 0.86f, 0.80f), peau * (1.f - ao));
            if (s.rug < 0.5f) { const float3 u = reflect(d, n); float3 g = mix(l.bas, l.haut, 0.5f + 0.5f * u.y) * 1.3f; for (int i = 0; i < 3; ++i) if (l.r[i] < 1e4f) g += l.c[i] * astS_sDiffuse(p, u, 420.f, l.p[i], 7.f + 40.f * s.rug) * (2.2f + 6.f * s.rug); c += g * fr * ao * (1.f - s.rug) * (s.f0 > 0.3f ? s.alb * 1.8f : float3(1.f)); }
            { const float3 q = p - float3(0.f, 34.f, 8.f); c += s.alb * ovFace[ovScene + (ovMatin ? 5 : 0)] * (0.25f + 0.75f * nv) * mix(ao, 1.f, 0.15f) * exp(-dot(q, q) / (lui ? 40000.f : 16000.f)); }
            if (lui) c = ov_yeux(p, m, k, c);
            if (ovScene == 2 && m == ovSol) { const float l = 0.22f * px * t / max(-d.y, 0.05f), h = p.y + 20.f; if (h < l) c = mix(ov_mer(p, d, t, T), c, smoothstep(0.f, l, h)); } // l'eau finit en douceur sur le sable
            if (!lui && !ovMatin && onde > 0.f) { const float4 g = ov_lueur(p, k); const float w = smoothstep(0.f, 90.f, onde); c += s.alb * float3(0.42f, 0.62f, 1.30f) * w * (0.85f * exp(-max(g.w, 0.f) / 26.f) + 0.10f) * saturate(0.35f + 0.65f * dot(n, normalize(-g.xyz + float3(0.f, 0.3f, 0.f)))) * (0.4f + 0.6f * ao); } // sa lumière, sur le sol
        }
        if (vague > 0.001f) { const float mince = saturate(1.f + ov_champ(p + d * 5.f, g, 5).x / 5.f); float3 a = ov_astral(p, n, d, t, m, mince, ao, k, T); if (m == 0) { const float3 pt = p - k.tete; a += ov_encre(p, n, float3(dot(pt, k.hdD), dot(pt, k.hdH), dot(pt, k.hdA)), k, px * t / clamp(-dot(n, d), 0.35f, 1.f)) * mix(float3(0.95f, 0.80f, 0.52f), ov_teinte(0.018f * p.y + 0.05f * T), 0.45f) * (0.16f + 0.30f * astS_sVague(T, saturate(p.y / 90.f))); } c = mix(c, ov_yeux(p, m, k, a), vague); } // sur son corps de lumière, l'encre est de l'or
        if (lui && !ovMatin) { const float e = length(p - k.coeur) + 14.f * (ov_n3(p * 0.16f - float3(0.f, T * 0.7f, 0.f)) - 0.5f) - onde; c += mix(float3(0.45f, 0.70f, 1.f), float3(1.f, 0.90f, 0.78f), 0.20f) * 0.11f * exp(-e * e / 22.f) * step(-30.f, onde); } // le front de l'onde
        if (!lui) reste = ov_reste(p, f, bord);
    }
    // L'air du lieu : la brume, l'éclat des lampes, les flammes.
    const float te = min(t, 900.f); float3 air = float3(0.f); for (int i = 0; i < 3; ++i) if (l.r[i] < 1e4f) air += l.c[i] * astS_sDiffuse(o, d, te, l.p[i], ovMatin ? 60.f : 9.f); air *= 0.030f * ovAir[ovScene] * (ovMatin ? 2.4f : 1.f);
    if (ovScene == 1) { const float b = 1.f - exp(-max(min(t, 2600.f) - 150.f, 0.f) * (ovMatin ? 0.0030f : 0.0030f)); if (t < 9e4f) c = mix(c, ov_brumeForet(d), b); if (!ovMatin) for (int i = 0; i < 9; ++i) { const float3 q = f.bougies[i].xyz - o; const float b1 = dot(q, d); if (b1 > 20.f && b1 < t) { const float e = length(q - d * b1); if (e < 16.f) air += float3(0.62f, 0.95f, 0.30f) * (0.9f * exp(-e * e / 0.22f) + 0.05f * exp(-e / 3.f)) * f.bougies[i].w; } } }
    if (ovScene == 2 && !ovMatin) { air += ov_brasier(o, d, t, T); for (int i = 0; i < 11; ++i) { const float3 w = f.bougies[i].xyz - o; const float k = dot(w, d); if (k > 0.f && k < t) { const float r = length_squared(w - d * k); if (r < 2.f) air += float3(1.f, 0.60f, 0.22f) * 1.6f * f.bougies[i].w * exp(-r / 0.28f); } } }
    if (ovScene == 3 && !ovMatin) for (int i = 0; i < ovNbBougies; ++i) { const float3 b = f.bougies[i].xyz; air += ov_flamme(o, d, t, float3(b.x, b.y + 1.6f, b.z), 5.6f, 0.95f, T, float(i) * 0.37f); }
    if (ovScene == 3 && !ovMatin) { const float2 w = float2(62.f, 40.f) - o.xz; const float e = dot(w, d.xz) / max(dot(d.xz, d.xz), 1e-4f); if (e > 5.f && e < t) { const float y = o.y + d.y * e - 9.f; if (y > 0.f && y < 190.f) { const float x = dot(o.xz + d.xz * e - float2(62.f, 40.f), normalize(float2(d.z, -d.x))) - (1.f + 0.05f * y) * (2.2f * sin(y * 0.055f - T * 1.1f) + 1.3f * sin(y * 0.021f - T * 0.7f + 2.f)), la = 0.5f + 0.035f * y; air += float3(0.23f, 0.175f, 0.145f) * exp(-x * x / (la * la)) * (0.35f + 0.8f * ov_n2(float2(x * 0.4f / la, y * 0.05f - T * 0.9f))) * 0.45f * smoothstep(190.f, 40.f, y); } } } // l'encens
    if (ovMatin && ovScene == 0) { float s = 0.f; const float g = fract(52.9829189f * fract(dot(floor(d.xy * 700.f), float2(0.06711056f, 0.00583715f)))); for (int i = 0; i < 14; ++i) s += ov_rayon(o + d * (te * (float(i) + g) / 14.f)) * step(-130.f, o.z + d.z * (te * (float(i) + g) / 14.f)); air += float3(1.f, 0.66f, 0.34f) * 0.00075f * te * s / 14.f; }
    c += air;
    // Il s'en va : la lumière du lieu baisse, le lieu se défait, et derrière il y a le ciel.
    if (!ovMatin && !r.lui) c *= 1.f - (ovScene == 3 ? 0.76f : 0.56f) * astPas(0.34f, 0.46f, f.q);
    if (f.part > 0.f && reste < 1.f) c = mix(ov_cosmos(dm, f.q, T, px), c, reste); c += mix(float3(0.42f, 0.36f, 1.f), float3(0.60f, 0.86f, 1.f), ov_n3(o * 0.f + d * 9.f)) * bord * 0.32f * astPas(0.f, 0.12f, f.part);
    r.c = c; if (reste < 0.5f) r.t = 1e5f; return r;
}
fragment half4 ouvertureImage(VoileSortie s [[stage_in]], constant Camera& c [[buffer(0)]], constant TripU& t [[buffer(1)]], texture2d<float> vue [[texture(0)]], depth2d<float> z [[texture(1)]], texture2d<float> presences [[texture(2)]], texture2d<float> distances [[texture(3)]], constant OvFige& fige [[buffer(2)]]) {
    constexpr sampler lisse(filter::linear, address::clamp_to_edge); const float2 taille = float2(vue.get_width(), vue.get_height()); const TripVue v = voileVue(s.uv, taille, c, t); constant OvFilm& f = fige.f; constant astS_Squelette& k = fige.k; const float q = f.q, temps = f.temps, pix = v.pixel * v.focale; const astS_SortieVue w = fige.w;
    const float2 uv = float2(v.ecran.x, -v.ecran.y); float3 col = float3(0.f); float prof = 1e5f, lui = 1e5f;
    if (ovMatin || q < 0.93f) {
        const float3 o = fige.o, dm = astS_sortieDirection(w, uv), d = astS_sDirCorps(dm); const float2 petite = t.feu.zw, g = s.uv * petite - 0.5f, b = floor(g), u = g - b; float4 ds; int ms[4]; for (int i = 0; i < 4; ++i) ds[i] = ov_lit(distances.read(uint2(clamp(b + float2(i & 1, i >> 1), 0.f, petite - 1.f))).r, ms[i]);
        const bool toutLui = ms[0] >= 0 && ms[1] >= 0 && ms[2] >= 0 && ms[3] >= 0 && max(max(ms[0], ms[1]), max(ms[2], ms[3])) < 10, meme = toutLui || (ms[0] >= 10 && ms[1] == ms[0] && ms[2] == ms[0] && ms[3] == ms[0]);
        const float3 mi = float3(0.f, 46.f, 6.f) - o; const float2 fantome = length(mi - d * dot(mi, d)) < 78.f ? astS_sFantome(o, d, k) : float2(99.f, 0.f); const float pres = min(min(ds.x, ds.y), min(ds.z, ds.w)), loin = max(max(ds.x, ds.y), max(ds.z, ds.w)); const float4 a = float4((1.f - u.x) * (1.f - u.y), u.x * (1.f - u.y), (1.f - u.x) * u.y, u.x * u.y) + 0.002f; int m0 = -2; bool sol = loin > pres * 1.022f + 1.4f; if (sol) for (int i = 0; i < 4 && sol; ++i) { const float2 y = (clamp(b + float2(i & 1, i >> 1), 0.f, petite - 1.f) + 0.5f) / petite; int m1; float3 n1; const float e = ov_plans(o, astS_sDirCorps(astS_sortieDirection(w, (y * 2.f - 1.f) * float2(v.format, -1.f))), m1, n1); sol = sol && abs(e - ds[i]) < 0.002f * e && (i == 0 || m1 == m0); m0 = m1; }
        const bool bordure = !sol && loin > pres * 1.022f + 1.4f, deLui = fantome.x < 7.f, vide = pres > 1.5e5f;
        const float t0 = 1.008f / dot(a, 1.f / max(ds, 1.f)); float4 pr[4]; for (int j = 0; j < 4; ++j) pr[j] = presences.read(uint2(clamp(b + float2(j & 1, j >> 1), 0.f, petite - 1.f))); bool dessus = false;
        if (vide) col = (a.x * pr[0].rgb + a.y * pr[1].rgb + a.z * pr[2].rgb + a.w * pr[3].rgb) / 1.008f;
        else {
            OvTouche h[2]; float part[2] = {1.f, 0.f};
            if (!bordure) h[0] = ov_touche(o, d, t0, true, meme ? ov_quoi(ms[0]) : deLui ? 1 : 0, v.pixel, fige);
            else { // devant, l'objet le plus proche ; derrière, le suivant
                int a1 = 0, a2 = -1; for (int i = 1; i < 4; ++i) if (ds[i] < ds[a1]) a1 = i; for (int i = 0; i < 4; ++i) if (ds[i] > pres * 1.022f + 1.4f && (a2 < 0 || ds[i] < ds[a2])) a2 = i;
                part[0] = ov_devant(o, d, pres, ov_quoi(max(ms[a1], 0)), v.pixel, fige, h[0]); if (part[0] < 0.97f) { part[1] = 1.f - part[0]; if (a2 < 0) a2 = a1; if (ms[a2] < 0) { h[1].t = 1e5f; h[1].m = -1; h[1].plan = h[1].touche = false; h[1].place = 0.f; h[1].n = float3(0.f, 1.f, 0.f); } else h[1] = ov_touche(o, d, max(min(ds[a2], 1500.f) * 0.990f - 0.4f, pres + 0.4f), false, ov_quoi(ms[a2]), v.pixel, fige); } else part[0] = 1.f;
            }
            for (int j = 0; j < 2; ++j) if (part[j] > 0.03f) {
                const float4 z = h[j].touche ? select(a / (0.01f + abs(ds - h[j].t) / max(h[j].t, 1.f)), float4(0.f), ds > 9e4f) : select(a, float4(0.f), ds < 9e4f); const float p1 = z.x + z.y + z.z + z.w; const float4 om = p1 > 0.f ? (z.x * pr[0] + z.y * pr[1] + z.z * pr[2] + z.w * pr[3]) / p1 : float4(h[j].touche ? 1.f : -1.f);
                const OvTrait r = ov_peindre(o, d, dm, h[j], om, v.pixel, fige); col += r.c * part[j]; if (part[j] >= 0.5f) { prof = r.t; dessus = r.lui; }
            }
        }
        col *= ovExpo[ovScene];
        if (!ovMatin) { // autour de lui : l'air qui luit, l'aura qui monte, ses deux copies
            const float vie = smoothstep(0.f, 60.f, f.onde), feu = smoothstep(0.35f, 1.f, k.cri) * smoothstep(-0.15f, 0.45f, -dot(k.hdA, d)); if (dessus) lui = prof;
            if (vie > 0.f && q < 0.92f) { const float recule = 1.f - smoothstep(0.80f, 0.92f, q); const float3 co = k.coeur, te = k.tete; const float air = astS_sDiffuse(o, d, min(prof, 1400.f), co, 34.f) + 0.6f * astS_sDiffuse(o, d, min(prof, 1400.f), te, 24.f); const float3 axe = o + d * max(dot(te - o, d), 0.f); const float hp = axe.y - (co.y - 5.f); const float2 x = axe.xz - te.xz + float2(5.5f * sin(hp * 0.055f - temps * 1.6f), 0.f); const bool libre = !(dessus || dot(x, x) > 3600.f || hp < -4.f);
                const float v1 = libre ? astS_sBruit(float3(axe.x * 0.075f, axe.y * 0.036f - temps * 1.1f, axe.z * 0.075f)) : 0.f, v2 = libre ? astS_sBruit(float3(axe.x * 0.15f + 7.f, axe.y * 0.060f - temps * 1.7f, axe.z * 0.13f)) : 0.f, aura = libre ? exp(-dot(x, x) / 900.f) * smoothstep(-4.f, 30.f, hp) * exp(-max(hp - 20.f, 0.f) / 42.f) * smoothstep(0.25f, 0.95f, 0.6f * v1 + 0.5f * v2) : 0.f;
                col += vie * recule * (float3(0.09f, 0.16f, 0.40f) * air * (dessus ? 0.14f : 0.32f) + mix(float3(0.22f, 0.46f, 0.96f), float3(0.68f, 0.40f, 1.f), saturate(hp / 80.f)) * aura * (0.22f + 0.13f * astS_sVague(temps, 1.15f) + 0.16f * k.cri)); }
            if (!dessus && vie > 0.f) { const float e = max(fantome.x, 0.f); col += vie * (1.f - smoothstep(0.80f, 0.92f, q)) * (float3(0.30f, 0.52f, 1.f) * 0.30f * exp(-e / 2.4f) + float3(0.20f, 0.30f, 0.95f) * 0.13f * exp(-e / 11.f)); }
            if (!dessus) { const float2 g0 = fantome; const float ecart = (0.8f + 4.2f * k.secoue * (0.66f + 0.34f * sin(temps * 11.f + 0.6f))) * smoothstep(0.28f, 0.40f, q); if (ecart > 1.f && g0.x < 9.f) { const float x = ecart * abs(g0.y), fin = max(0.75f, 1.4f * v.pixel * length(k.coeur - o)), ec = g0.x - x; col += mix(float3(0.66f, 0.26f, 1.f), float3(0.14f, 0.78f, 1.f), smoothstep(-0.25f, 0.25f, g0.y)) * (0.26f * exp(-ec * ec / (fin * fin)) + 0.14f * saturate(g0.x / max(x, 0.1f)) * smoothstep(fin, -fin, ec)) * smoothstep(0.12f, 0.5f, abs(g0.y)) * smoothstep(1.f, 2.6f, ecart); } }
            if (feu > 0.f) { const float3 pb = k.tete - k.hdH * 7.6f + k.hdA * 10.f - o, pg = k.tete + k.hdD * 3.1f + k.hdA * 9.f - o, pd = k.tete - k.hdD * 3.1f + k.hdA * 9.f - o; const float3 x = float3(length_squared(pb - d * dot(pb, d)), length_squared(pg - d * dot(pg, d)), length_squared(pd - d * dot(pd, d))); col += feu * (float3(1.f, 0.74f, 0.46f) * (0.24f * exp(-x.x / 22.f) + 0.18f * (exp(-x.y / 7.f) + exp(-x.z / 7.f))) + float3(1.f, 0.58f, 0.32f) * 0.16f * exp(-x.x / 260.f)); }
            col += astS_sortiePoussiere(w.oeil, dm, min(prof, 1500.f), temps, pix) * astPas(0.30f, 0.55f, q);
        }
        const float ro = max(0.f, col.r - 0.60f * (col.r + col.g + col.b)); col.gb += ro * 0.9f; // ni la bougie ni la braise ne font une image rouge
        const float bv = dot(v.ecran, v.ecran * float2(0.30f, 0.55f)); col *= 1.f - 0.42f * saturate(bv) * (ovMatin ? 0.6f : 1.f - 0.7f * astPas(0.45f, 0.62f, q));
    }
    if (ovMatin) { // du couloir au petit jour : une seule montée de lumière, lente
        const float p = saturate(t.fin); const float3 avant = vue.read(uint2(min(s.uv * taille, taille - 1.f))).rgb, or_ = float3(1.10f, 0.80f, 0.52f); const float a = astPas(0.f, 0.060f, p), b = astPas(0.045f, 0.150f, p); return half4(half3(max(mix(mix(avant, or_, a), col, b), 0.f)), 1.h);
    }
    col *= f.montre; float fait = 0.f, profondeur = 1e5f;
    if (t.confort > .5f) return half4(half3(max(col * (1.f - astPas(0.235f, 0.298f, q)), 0.f)), 1.h); // Confort : chez lui, puis un fondu au noir ; pas de sortie du corps
    if (q > 0.50f) { // le couloir se condense autour de lui
        const float3 d = astS_sortieDirection(w, uv); const float2 e = float2(d.x, -d.y) / max(d.z, 0.05f) * v.focale; const float hors = length(w.avant.xy) / max(w.avant.z, 0.05f) * v.focale; const float2 a = 0.5f + 0.5f * e / float2(v.format, 1.f) / (1.f + min(hors, 0.30f)); const float3 g = astHaut(d); const float paroi = min(tripParoi(v.oeil, g, v.demi), 9000.f); const float3 point = float3(v.oeil.xy, -512.f) + g * paroi; profondeur = paroi * max(dot(d, w.avant), 0.1f);
        const float avance = 0.53f + 0.47f * saturate((q - 0.52f) / 0.41f), dedans = d.z > 0.05f ? smoothstep(0.f, 0.10f, min(min(a.x, 1.f - a.x), min(a.y, 1.f - a.y)) + 0.11f * (1.f - smoothstep(0.26f, 0.36f, hors))) : 0.f; fait = astS_sortieCondense(astHaut(point), avance) * dedans; const float monte = saturate((q - 0.56f) / 0.44f);
        const float3 image = vue.read(uint2(min(s.uv * taille, taille - 1.f))).rgb; float3 couloir = vue.sample(lisse, clamp(a, 0.f, 1.f)).rgb; couloir = mix(couloir, image, astPas(0.965f, 1.f, q)); couloir = mix(tripLum(couloir) * float3(0.80f, 0.92f, 1.14f), couloir, astPas(0.10f, 0.85f, monte)) * exp(-2.6f * (1.f - monte) * (1.f - monte));
        col = mix(col, couloir, fait) + AST_ARGENT * (0.030f * 4.f * fait * (1.f - fait) * (1.f - monte)); if (q >= 0.93f) col = couloir * mix(1.f, fait, 1.f - astPas(0.93f, 1.f, q));
    }
    if (fige.corde.presence > 0.003f) { const float4 l = ov_corde(w, uv, fige, mix(lui < 9e4f ? lui * dot(astS_sortieDirection(w, uv), w.avant) : 1e5f, profondeur, smoothstep(0.3f, 0.9f, fait)), pix); col = col * (1.f - l.a) + l.rgb; }
    return half4(half3(max(col + astS_sortieVibration(uv, q, temps, 0.f) * (lui < 9e4f ? 0.35f : 0.8f), 0.f)), 1.h);
}
