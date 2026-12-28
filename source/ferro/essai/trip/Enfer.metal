// Enfer.metal : le bad trip (genre 3), le bas astral.
// Il fait noir ; la boule est la seule lumière, froide. Autour d'elle, le couloir pourrit :
//   1 la nuit tombe, grandes dalles mouillées ; 2 chair, tendons, os, sang sombre ;
//   3 visages et mains sous la peau, yeux qui suivent la boule, fantômes ;
//   4 arches de côtes, cercle gravé au sol, la gueule au bout, la Chose toute proche ;
//   envol : avalé par la gueule, la gorge, l'ossuaire, le lac, le colosse ; retour : l'aube grise.
// Ce que chaque fonction du jeu reçoit et rend est décrit dans Trip.metal. Elles sont à la FIN du fichier,
// avec tous les réglages ; ce qui précède, ce sont les quatre études de trips/enfer/, retouchées :
//   mc_ murs de chair, ch_ la Chose, f fantômes, g_ le gouffre.
// Repère des études : y vers le HAUT ; celui du jeu : y vers le BAS (enferM et enferV font le passage).
// Règles : presque tout est noir ; pas de rouge vif en grande surface ; pas de flash ; la boule reste ce
// qu'il y a de plus clair, sans halo. En Confort : ni sang ni monstres, seulement la nuit et la brume.

constant float MC_L = 462.0;       // demi-largeur
constant float MC_H = 260.0;       // demi-hauteur
constant float MC_R = 40.0;        // rayon de la boule
constant float MC_SAILLIE = 66.0;  // plus forte avancee du relief, cm
constant float MC_PAS_COTES = 330.0;

struct MC_Lieu {
    float2 u;      // x : le long du couloir ; y : tour de la section, continu aux angles
    float2 a;      // x : le long ; y : 0..haut de la paroi (hauteur sur les murs)
    float haut;    // etendue de a.y
    float graine;
    int paroi;                  // 0 gauche, 1 droite, 2 sol, 3 plafond, 4 face d'une cloison ou d'un obstacle
    float3 m;                   // le point lui-même (repère des murs : y vers le haut)
    float3 n, tz, ta;   // normale vers l'interieur, axe du long, axe de a.y
};
struct MC_Forme {
    float h, chair, peau, os, nerf, plaque, creux, bas, visage, w1, w2;
    float oeil; float3 globe; float3 regard; float iris;   // globe : point sur la sphere de l'oeil
};
struct MC_Matiere {
    float relief; float3 couleur; float rugosite, mouille, chair, creux; float3 normale; float oeil;
};

// ── Bruit ────────────────────────────────────────────────────────────────────
// Hachage sur 16 bits : les multiplications courtes sont quatre fois moins chères sur la carte graphique.
static ushort4 mc_melange(ushort4 n) {
    n ^= n >> 8; n *= ushort(27437); n ^= n >> 7; n *= ushort(51787); n ^= n >> 9; return n;
}
static float mc_h(int2 i) {
    ushort x = ushort(i.x), y = ushort(i.y);
    return float(mc_melange(ushort4(ushort(x * ushort(40503) + ushort(y * ushort(30011)) + ushort(7919)))).x) * (1.0 / 65536.0);
}
static float mc_bruit(float2 p) {
    float2 f = floor(p); int2 i = int2(f); f = p - f; f = f * f * (3.0 - 2.0 * f);
    ushort x = ushort(ushort(i.x) * ushort(40503) + ushort(ushort(i.y) * ushort(30011)) + ushort(7919));
    ushort4 n = mc_melange(ushort4(x, ushort(x + ushort(40503)), ushort(x + ushort(30011)), ushort(x + ushort(40503) + ushort(30011))));
    float4 v = float4(n) * (1.0 / 65536.0);
    v.xy = mix(v.xz, v.yw, f.x); return mix(v.x, v.y, f.y);
}
static float mc_fbm(float2 p, int n) {
    float s = 0.0, a = 0.5;
    for (int i = 0; i < n; i++) { s += a * mc_bruit(p); p = float2(1.6 * p.x + 1.2 * p.y, -1.2 * p.x + 1.6 * p.y) + 17.3; a *= 0.5; }
    return s;
}
static float mc_smax(float a, float b, float k) { float h = max(k - abs(a - b), 0.0) / k; return max(a, b) + h * h * k * 0.25; }
static float mc_smin(float a, float b, float k) { return -mc_smax(-a, -b, k); }
static float mc_bosse(float2 d, float2 r) { d /= r; return exp(-dot(d, d)); }
static float mc_cone(float2 p, float2 a, float2 b, float ra, float rb) {
    float2 ba = b - a; float h = saturate(dot(p - a, ba) / dot(ba, ba));
    float d = length(p - a - ba * h), r = mix(ra, rb, h);
    d /= r; return r * exp(-d * d * 0.85);
}
static float mc_cone3(float3 p, float3 a, float3 b, float ra, float rb) {
    float3 ba = b - a; float h = saturate(dot(p - a, ba) / dot(ba, ba));
    return length(p - a - ba * h) - mix(ra, rb, h);
}

// ── Coordonnees de paroi ─────────────────────────────────────────────────────
static MC_Lieu mc_lieu(float3 m, int paroi) {
    MC_Lieu l; l.paroi = paroi; l.m = m; l.tz = float3(0, 0, 1);
    float2 w = float2(MC_L - abs(m.x), MC_H - abs(m.y));          // distance aux murs, au sol ou au plafond
    float dm = w.x * smoothstep(110.0, 25.0, w.y), ds = w.y * smoothstep(110.0, 25.0, w.x);   // le motif tourne l'angle sans couture
    if (paroi < 2) {
        float g = paroi == 0 ? -1.0 : 1.0; if (m.y > 0.0) dm = paroi == 1 ? -dm : 0.0;
        l.a = float2(m.z, m.y + MC_H); l.haut = 2.0 * MC_H; l.u = float2(m.z, g * (MC_L + l.a.y - dm));
        l.n = float3(-g, 0, 0); l.ta = float3(0, 1, 0); l.graine = paroi == 0 ? 11.0 : 47.0;
    } else {
        float g = m.x < 0.0 ? -1.0 : 1.0;                      // la seule couture du motif est cachee dans l'angle haut gauche
        l.a = float2(m.z, m.x + MC_L); l.haut = 2.0 * MC_L; l.ta = float3(1, 0, 0);
        if (paroi == 2) { l.u = float2(m.z, m.x + g * ds); l.n = float3(0, 1, 0); l.graine = 83.0; }
        else { l.u = float2(m.z, 2.0 * MC_L + 2.0 * MC_H - m.x - (g > 0.0 ? ds : 0.0)); l.n = float3(0, -1, 0); l.graine = 131.0; }
    }
    return l;
}
// La face d'une cloison ou d'un obstacle : un plan à part, même matière.
static MC_Lieu mc_lieu_face(float3 m, float3 n) {
    MC_Lieu l; l.paroi = 4; l.m = m; l.haut = 2.0 * MC_H; l.graine = 173.0;
    float3 a = abs(n);
    if (a.z > 0.6) { l.tz = float3(1, 0, 0); l.a = float2(m.x + 5000.0 + 370.0 * floor(m.z / 370.0), m.y + MC_H); l.ta = float3(0, 1, 0); l.n = float3(0, 0, n.z < 0.0 ? -1 : 1); }
    else if (a.x > 0.6) { l.tz = float3(0, 0, 1); l.a = float2(m.z, m.y + MC_H); l.ta = float3(0, 1, 0); l.n = float3(n.x < 0.0 ? -1 : 1, 0, 0); }
    else { l.tz = float3(0, 0, 1); l.a = float2(m.z, m.x + MC_H); l.ta = float3(1, 0, 0); l.n = float3(0, n.y < 0.0 ? -1 : 1, 0); }
    l.u = l.a; return l;
}

// ── Un visage qui hurle. q : 1 = demi-hauteur du visage. Hauteur en unites de q. ──
// drap 1 : sous la peau (creux adoucis) ; drap 0 : crane nu.
static float mc_visage(float2 q, float ouvre, float drap, thread float& creux) {
    float ax = abs(q.x);
    float larg = mix(0.44, 0.74, smoothstep(-1.05, 0.05, q.y));
    float2 e = float2(q.x / larg, (q.y - 0.02) / 1.02);
    float r2 = dot(e, e);
    float h = 0.66 * pow(max(1.0 - r2 * 0.84, 0.0), 0.55) - 0.12;
    // arcade, pommettes, tempes, joues
    h += 0.085 * mc_bosse(float2(ax - 0.27, q.y - 0.36 + 0.25 * (ax - 0.27) * (ax - 0.27)), float2(0.25, 0.075));
    h += 0.10 * mc_bosse(float2(ax - 0.43, q.y + 0.10), float2(0.15, 0.11));
    h -= 0.06 * mc_bosse(float2(ax - 0.62, q.y - 0.30), float2(0.12, 0.20));
    h -= mix(0.13, 0.075, drap) * mc_bosse(float2(ax - 0.37, q.y + 0.42), float2(0.11, 0.20));
    // orbites, tirees vers le bas a l'exterieur
    float2 o = float2(ax - 0.27, q.y - 0.145 + 0.22 * (ax - 0.27));
    float orb = exp(-pow(dot(o / float2(0.165, 0.125), o / float2(0.165, 0.125)), 1.5));
    h -= mix(0.34, 0.21, drap) * orb;
    h += drap * 0.105 * mc_bosse(o - float2(-0.005, -0.012), float2(0.088, 0.064)) - drap * 0.020 * mc_bosse(float2(o.x, o.y + 0.010), float2(0.085, 0.012));   // globe clos
    // nez
    float tn = saturate((0.27 - q.y) / 0.46);
    float ln = mix(0.060, 0.125, tn * tn);
    float nez = mix(0.03, 0.215, tn * (0.6 + 0.4 * tn)) * smoothstep(-0.30, -0.15, q.y) * smoothstep(0.40, 0.16, q.y) * exp(-q.x * q.x / (ln * ln));
    float nar = mc_bosse(float2(ax - 0.065, q.y + 0.215), float2(0.035, 0.028));
    h += drap * (nez - 0.05 * nar) + (1.0 - drap) * (nez * 0.25 - 0.24 * mc_bosse(float2(ax * 0.9, q.y + 0.13 + 0.7 * ax), float2(0.085, 0.12)));
    // bouche
    float ry = 0.035 + 0.215 * ouvre, cy = -0.50 - 0.10 * ouvre;
    float2 b = float2(q.x / (0.255 - 0.045 * ouvre), (q.y - cy) / ry);
    float rb = length(b);
    float bou = 1.0 - smoothstep(0.35, 1.15, rb);
    h += 0.045 * exp(-pow((rb - 1.22) / 0.24, 2.0));
    h -= mix(0.40, 0.27, drap) * bou * (0.35 + 0.65 * ouvre);
    h += 0.10 * mc_bosse(float2(q.x, q.y + 0.93 + 0.07 * ouvre), float2(0.17, 0.10));
    creux = max(orb, bou * (0.4 + 0.6 * ouvre));
    return h;
}

// ── Une main qui pousse, doigts ecartes, paume vers nous. q : 1 = longueur de la paume. ──
static float mc_main(float2 q, float crispe) {
    float h = 0.30 * mc_bosse(q - float2(0.0, -0.05), float2(0.42, 0.46));
    h -= 0.08 * mc_bosse(q - float2(0.02, -0.02), float2(0.16, 0.20));
    h = mc_smax(h, 0.75 * mc_cone(q, float2(0.0, -0.45), float2(0.02, -1.35), 0.27, 0.22) - 0.05, 0.12);
    for (int i = 0; i < 4; i++) {
        float k = float(i) - 1.5;
        float2 r = float2(k * 0.225, 0.42 - 0.05 * k * k);
        float an = k * 0.23 + 0.05 * float(i & 1);
        float lo = (i == 0 ? 0.80 : i == 1 ? 1.0 : i == 2 ? 0.96 : 0.68);
        float2 d = float2(sin(an), cos(an)), d2 = float2(sin(an * 1.25), cos(an * 1.25));
        float2 m = r + d * lo * 0.46, f = m + d2 * lo * 0.40 * (1.0 - 0.4 * crispe);
        float g = max(1.25 * mc_cone(q, r, m, 0.115, 0.115), 1.35 * mc_cone(q, m, f, 0.12, 0.098));
        g += 0.055 * mc_bosse(q - m, float2(0.10, 0.09)) + 0.09 * mc_bosse(q - f, float2(0.10, 0.10));
        h = mc_smax(h, g, 0.05);
    }
    float2 p0 = float2(-0.34, -0.20), p1 = float2(-0.72, 0.12), p2 = float2(-0.86, 0.42);
    h = mc_smax(h, 1.2 * max(mc_cone(q, p0, p1, 0.16, 0.13), mc_cone(q, p1, p2, 0.135, 0.11)), 0.08);
    return h;
}

// ── Un oeil dans la paroi. d : cm depuis son centre. Hauteur en cm. ──
static float mc_oeil(float2 d, float R, float ouvert, thread float& vu, thread float& om) {
    float r2 = dot(d, d), x = d.x / (0.96 * R);
    float ay = max(1.0 - x * x, 0.0);
    float A = ouvert * R * (d.y > 0.0 ? 0.74 : 0.42) * ay;
    float e = abs(d.y) - A;                        // < 0 : le globe est a nu
    float globe = sqrt(max(R * R - r2, 0.0)) - 0.52 * R;
    float r = sqrt(r2) / R;
    float pau = 0.60 * R * exp(-pow(r / 1.18, 4.0)) + 0.20 * R * exp(-r * r * 0.35);
    pau += 0.10 * R * exp(-pow((e / R - 0.07) / 0.075, 2.0)) * smoothstep(1.25, 0.8, r);   // bord charnu
    pau -= 0.055 * R * exp(-pow((e / R - 0.27) / 0.055, 2.0)) * smoothstep(1.35, 0.7, r);  // pli de paupiere
    vu = smoothstep(0.05, -0.02, e / R) * step(r, 0.995);
    om = smoothstep(0.02, d.y > 0.0 ? -0.30 : -0.14, e / R);          // l'ombre des paupieres sur le globe
    return mix(pau, globe, vu);
}

// ── Objets sous la peau : une case de 370 cm le long du mur, un sujet par case. ──
static float mc_case_hauteur(float haut) { return haut > 700.0 ? 308.0 : 260.0; }
static int2 mc_case(MC_Lieu l, thread float2& d) {
    float hc = mc_case_hauteur(l.haut);
    int r = int(floor(clamp(l.a.y, 1.0, l.haut - 1.0) / hc));
    float z = l.a.x / 370.0 + 0.5 * float(r & 1);
    int c = int(floor(z));
    d = float2((z - float(c) - 0.5) * 370.0, l.a.y - (float(r) + 0.5) * hc);
    return int2(c, r + int(l.graine));
}
static int mc_genre(int2 id) {      // 0 visage et mains, 1 mains, 2 yeux
    float h = mc_h(id + int2(5, 91)); return h < 0.52 ? 0 : h < 0.70 ? 1 : 2;
}
static float mc_eveil(float3 c, float3 boule) { return smoothstep(640.0, 330.0, distance(c, boule)); }

static void mc_objets(MC_Lieu l, float n, float t, float3 boule, thread MC_Forme& f) {
    float2 d; int2 id = mc_case(l, d);
    int g = mc_genre(id);
    if (g == 2 && l.paroi == 2) g = 1;                         // pas d'yeux au sol
    float h1 = mc_h(id + 7), h2 = mc_h(id + 23), h3 = mc_h(id + 41);
    float w = smoothstep(2.0 + 0.5 * h1, 2.6 + 0.4 * h1, n);
    float sol = l.paroi == 2 ? 0.45 : 1.0;                     // le sol reste lisible
    float bord = smoothstep(184.0, 140.0, abs(d.x)) * smoothstep(0.5, 0.41, abs(d.y) / mc_case_hauteur(l.haut));
    if (w * bord <= 0.001) return;
    // le tangage : jamais deux visages droits
    float an = (h2 - 0.5) * 0.62 + 0.05 * sin(t * 0.31 + h1 * 40.0) + (l.paroi == 2 || l.paroi == 3 ? (h3 > 0.5 ? 1.57 : -1.57) : 0.0);
    float ca = cos(an), sa = sin(an);
    float2 c = float2(h3 - 0.5, h1 - 0.5) * float2(34.0, 12.0);
    float2 q = d - c; q = float2(ca * q.x + sa * q.y, -sa * q.x + ca * q.y);
    float pousse = w * bord * sol * (0.80 + 0.20 * sin(t * 0.55 + h2 * 30.0));
    if (g < 2) {
        float h = 0.0, cr = 0.0;
        if (g == 0) {
            float S = 74.0 + 11.0 * h1;
            float2 v = q / S; v.y -= 0.12; v.x = v.x * (0.90 + 0.26 * h3) + (h2 - 0.5) * 0.22 * v.y;   // etroit ou large, de travers
            float ouv = saturate(mix(0.15, 0.85, mc_h(id + 53)) + 0.25 * sin(t * 0.40 + h3 * 20.0));
            float r = length(v / float2(0.80, 1.06));
            float hv = mc_visage(v, ouv, 1.0, cr);
            // la peau tiree tout autour : tente et plis rayonnants
            float th = atan2(v.y, v.x);
            float pl = sin(th * 11.0 + 3.0 * mc_bruit(v * 2.1 + h1 * 50.0));
            float tente = 0.13 * exp(-2.3 * max(r - 0.85, 0.0)) * (1.0 + 0.30 * pl * smoothstep(0.85, 1.25, r));
            h = mc_smax(hv, tente, 0.13) * S * 0.98;
            cr *= smoothstep(1.1, 0.8, r);
            // une main de chaque cote, ou une seule
            float2 m = v; float cote = m.x > 0.0 ? 1.0 : -1.0;
            if (h2 > 0.35 || cote > 0.0) {
                m.x = abs(m.x) - 1.42; m.y += 0.12 + 0.35 * cote * (h3 - 0.5);
                float2 mm = float2(0.94 * m.x + 0.34 * m.y, -0.34 * m.x + 0.94 * m.y) / 0.50;
                if (dot(mm, mm) < 4.6) h = mc_smax(h, mc_main(mm, 0.4 + 0.4 * sin(t * 0.5 + cote)) * 0.50 * S * 1.65, 6.0 * smoothstep(4.6, 2.6, dot(mm, mm)) + 0.01);
            }
        } else {
            float S = 56.0 + 9.0 * h1;
            float cote = q.x > 0.0 ? 1.0 : -1.0;
            float2 m = float2(abs(q.x) - 58.0, q.y + 14.0 + 18.0 * cote * (h2 - 0.5)) / S;
            m = float2(0.97 * m.x + 0.22 * m.y, -0.22 * m.x + 0.97 * m.y);
            if (dot(m, m) < 4.6) h = mc_main(m, 0.5 + 0.5 * sin(t * 0.45 + cote * 1.3 + h1 * 9.0)) * S * 1.45;
        }
        f.peau = max(f.peau, smoothstep(1.0, 7.0, h) * w * bord);
        float net = saturate(h / 9.0 + 0.15) * w * bord;
        f.h = mix(f.h, 0.25 * f.h, net); f.nerf *= 1.0 - net; f.creux = mix(f.creux, 1.0, net); f.visage = max(f.visage, net);
        { float v = saturate(h * pousse / 7.0); f.h = mc_smax(f.h, f.h * (1.0 - 0.6 * v) + h * pousse, 8.0 * v + 0.01); }
        f.creux = mix(f.creux, min(f.creux, 1.0 - 0.95 * cr), w * bord);
    } else {
        for (int i = 0; i < 3; i++) {
            float k1 = mc_h(id + int2(61 + i * 13, 3)), k2 = mc_h(id + int2(9, 77 + i * 17));
            float R = i == 0 ? 34.0 + 8.0 * k1 : i == 1 ? 19.0 + 5.0 * k1 : 12.0 + 4.0 * k1;
            float2 ce = i == 0 ? float2(-26.0 + 20.0 * k1, 10.0 - 20.0 * k2) : i == 1 ? float2(58.0 + 14.0 * k1, 34.0 - 26.0 * k2) : float2(30.0 + 20.0 * k1, -58.0 + 14.0 * k2);
            float2 dd = q - ce;
            if (dot(dd, dd) > R * R * 5.5) continue;
            float2 cm = float2(ca * ce.x - sa * ce.y, sa * ce.x + ca * ce.y) + c;   // centre de l'oeil dans la case
            float3 pc = l.m + l.tz * (cm.x - d.x) + l.ta * (cm.y - d.y);
            float ev = mc_eveil(pc, boule);
            float cil = smoothstep(0.0, 0.05, abs(fract(t * 0.083 + k1 * 7.0) - 0.5));        // un battement lent, rare
            float ouvert = w * bord * ev * (0.25 + 0.75 * cil) * (0.88 + 0.12 * k2);
            float vu, om; float h = mc_oeil(dd, R, ouvert, vu, om) * w * bord * smoothstep(5.4, 3.2, dot(dd, dd) / (R * R));
            f.peau = max(f.peau, smoothstep(1.0, 8.0, h) * w * bord);
            { float net = saturate(h / 8.0) * w * bord; f.h = mix(f.h, 0.3 * f.h, net); f.nerf *= 1.0 - net; f.creux = mix(f.creux, 0.95, net); f.visage = max(f.visage, 0.7 * net); }
            { float v = saturate(h / 7.0); f.h = mix(mc_smax(f.h, f.h * (1.0 - 0.6 * v) + h, 5.0 * v + 0.01), h, vu); }
            if (vu > f.oeil) {
                f.creux = mix(f.creux, 0.10 + 0.90 * om, vu);
                f.oeil = vu;
                f.globe = float3(dd, sqrt(max(R * R - dot(dd, dd), 1.0))) / R;
                float3 g3 = boule - pc;
                float3 v3 = float3(dot(g3, l.tz), dot(g3, l.ta), max(dot(g3, l.n), 40.0));
                v3.xy = float2(ca * v3.x + sa * v3.y, -sa * v3.x + ca * v3.y);
                v3 = normalize(v3);
                v3.y *= 0.75; float lim = min(1.0, 0.56 / max(length(v3.xy), 1e-3));                       // l'iris ne passe pas derriere
                v3.xy *= lim; v3.z = sqrt(max(1.0 - dot(v3.xy, v3.xy), 0.0));
                f.regard = v3; f.iris = k2;
                f.h += 0.09 * R * vu * smoothstep(0.86, 0.95, dot(f.globe, v3));             // cornee
            }
        }
    }
}

// Direction des fibres : une oblique fixe, tordue par un bruit borne.
static float2 mc_fil(float2 u, float w1, float w2) {
    return float2(0.92 * u.x + 0.39 * u.y + 62.0 * (w1 - 0.5) + 34.0 * (w2 - 0.5), -0.39 * u.x + 0.92 * u.y + 60.0 * (w2 - 0.5));
}
// ── Grosses formes ───────────────────────────────────────────────────────────
static MC_Forme mc_forme(MC_Lieu l, float n, float t, float3 boule) {
    MC_Forme f; f.peau = 0.0; f.os = 0.0; f.nerf = 0.0; f.plaque = 0.0; f.creux = 1.0; f.oeil = 0.0; f.visage = 0.0;
    f.globe = float3(0, 0, 1); f.regard = float3(0, 0, 1); f.iris = 0.0; f.w1 = 0.5; f.w2 = 0.5;
    float2 u = l.u;
    float lb = mc_bruit(u / 131.0) * 0.68 + mc_bruit(u / 57.0 + 9.7) * 0.32;
    f.bas = lb;
    f.chair = smoothstep(-0.10, 0.10, (n - 1.0) * 1.25 - 0.12 - lb);
    float sol = l.paroi == 2 ? 0.35 : 1.0;
    float h = 0.0;
    if (f.chair < 1.0) {                                  // 1 : la pierre, blocs disjoints et uses
        float ra = floor(u.y / 208.0);
        float2 b = float2(u.x / 352.0 + 0.5 * fract(ra * 0.5) * 2.0 + 0.23 * mc_h(int2(int(ra), 5)), u.y / 208.0);
        int2 ib = int2(floor(b)); b -= floor(b);
        float2 bo = min(b, 1.0 - b) * float2(352.0, 208.0);
        bo += (lb - 0.5) * 34.0 - 9.0 * mc_bruit(u / 17.0);
        float jo = -mc_smax(-bo.x, -bo.y, 14.0);
        float hb = mc_h(ib + 3);
        float inc = (b.x - 0.5) * (mc_h(ib + 19) - 0.5) + (b.y - 0.5) * (mc_h(ib + 29) - 0.5);
        h = (smoothstep(1.0, 15.0, jo) * (10.0 + 17.0 * hb + 26.0 * inc) - 15.0 + 20.0 * (lb - 0.5)) * mix(0.45, 1.0, sol);
        f.creux = 0.25 + 0.75 * smoothstep(0.0, 12.0, jo);
    }
    if (f.chair > 0.0) {                                  // 2 : la chair, en faisceaux tordus
        float w1 = mc_bruit(u / 88.0 + 31.0), w2 = mc_bruit(u.yx / 73.0 + 57.0);
        f.w1 = w1; f.w2 = w2;
        float2 q = mc_fil(u, w1, w2);                      // x : en travers des fibres, y : le long
        float rg = smoothstep(0.55, 0.66, mc_bruit(u / 190.0 + 23.0));
        float hc = 0.0, cr = 0.0;
        if (rg < 1.0) {                                    // toile de tendons au-dessus de poches noires
            float2 v = q / float2(54.0, 118.0); float2 iv = floor(v), fv = v - iv; float d1 = 9.0, d2 = 9.0;
            for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) {
                float2 g = float2(i, j); int2 c = int2(iv + g);
                float2 o = g + 0.12 + 0.76 * float2(mc_h(c), mc_h(c + int2(57, 113))) - fv; float dd = dot(o, o);
                if (dd < d1) { d2 = d1; d1 = dd; } else d2 = min(d2, dd);
            }
            float b = sqrt(d2) - sqrt(d1);                 // 0 sur les cordes, grand au fond des poches
            float co = exp(-b * b * 14.0);
            hc = (24.0 * co - 13.0) + 26.0 * (lb - 0.5); cr = 0.10 + 0.90 * co;
        }
        if (rg > 0.0) {                                    // boyaux et faisceaux de muscles
            float ph = q.x / 37.0, ip = floor(ph), x = 2.0 * (ph - ip) - 1.0, tub = 1.0 - x * x;
            float am = 0.45 + 0.75 * mc_h(int2(int(ip), 13));
            tub *= 0.80 + 0.35 * mc_bruit(float2(ip * 3.7, q.y / 24.0));
            hc = mix(hc, 17.0 * tub * am + 26.0 * (lb - 0.5) - 6.0, rg);
            cr = mix(cr, 0.15 + 0.85 * smoothstep(0.0, 0.6, tub), rg);
        }
        // plaques de fer rouille, avalees par la chair
        float pm = mc_bruit(u / 205.0 + 71.0) + 0.25 * (w1 - 0.5);
        f.plaque = smoothstep(0.66, 0.70, pm) * (1.0 - smoothstep(2.2, 2.9, n));
        hc += 12.0 * smoothstep(0.54, 0.65, pm) * (1.0 - f.plaque) * (1.0 - smoothstep(2.2, 2.9, n));
        hc = mix(hc, -12.0, f.plaque); cr = mix(cr, 0.85, f.plaque);
        // peau morte, tendue par-dessus (3)
        f.peau = smoothstep(-0.10, 0.10, ((n - 2.0) * 1.0 - 0.12 - w2) * (l.paroi == 2 ? 0.55 : 1.0) - (l.paroi == 2 ? 0.12 : 0.0));
        float pli = abs(mc_bruit(float2(q.x / 120.0, q.y / 52.0) + 2.0 * lb) - 0.5) * 2.0;   // plis lourds de peau qui pend
        pli = smoothstep(0.22, 0.0, pli);
        hc = mix(hc, hc * 0.30 + 6.0 - 7.0 * pli, f.peau); cr = mix(cr, (0.72 + 0.28 * cr) * (1.0 - 0.55 * pli), f.peau);
        // tendons : cordes blanchatres qui brident l'ensemble
        float tp = (u.y + 85.0 * (w1 - 0.5) + 0.55 * u.x) / 137.0;
        float it = floor(tp), td = (tp - it - 0.5) * 137.0 + 26.0 * (w2 - 0.5);
        float ex = smoothstep(0.40, 0.55, mc_bruit(float2(u.x / 120.0, it * 7.7))) * (1.0 - 0.8 * f.plaque);
        float rn = 4.5 + 4.0 * mc_h(int2(int(it), 31));
        float co = exp(-pow(td / rn, 2.0)) + 0.7 * exp(-pow((td - 2.3 * rn) / (0.55 * rn), 2.0));
        f.nerf = ex * co;
        hc = mc_smax(hc, mix(hc, 15.0 + 14.0 * (lb - 0.5), 0.6) * ex * co, 5.0);
        // os affleurants
        float wo = (1.0 - smoothstep(2.3, 3.0, n)) * smoothstep(1.4, 1.9, n) * (1.0 - f.plaque);
        if (wo > 0.0) {
            float2 d; int2 id = mc_case(l, d);
            float k = mc_h(id + int2(15, 2)), k2 = mc_h(id + int2(33, 8));
            d += float2(k2 - 0.5, mc_h(id + 77) - 0.5) * float2(120.0, 50.0);
            float a2 = (k2 - 0.5) * 2.2, c2 = cos(a2), s2 = sin(a2);
            float2 q = float2(c2 * d.x + s2 * d.y, -s2 * d.x + c2 * d.y);
            float ho = -99.0, co2 = 1.0;
            if (k < 0.34 && l.paroi != 2) {               // un crane noye dans la chair
                float cr2; float2 v = q / 46.0;
                ho = mc_visage(v, 0.75, 0.0, cr2) * 50.0 - 5.0 - 4.0 * w1; co2 = 1.0 - 0.9 * cr2;
                ho = dot(v, v) > 2.0 ? -99.0 : ho;
            } else if (k < (l.paroi == 2 ? 0.30 : 0.66)) {                        // une cage de cotes
                float kk = clamp(round(q.y / 37.0), -2.0, 2.0);
                float y = q.y - 37.0 * kk + 0.0030 * q.x * q.x - 14.0;
                float L = 116.0 - 14.0 * abs(kk);
                float e = 1.0 - (q.x / L) * (q.x / L);
                ho = e > 0.0 ? 1.5 * sqrt(max(64.0 * min(1.0, 3.0 * e) - y * y, 0.0)) + 24.0 * e - 14.0 : -99.0;
                if (y * y > 64.0) ho = -99.0;
            }
            float vo = smoothstep(-2.0, 2.5, ho - hc) * wo;
            f.os = vo; f.plaque *= 1.0 - vo; cr = mix(cr, co2, vo);
            hc = mix(hc, mc_smax(hc, ho, 5.0), wo * step(-90.0, ho));
        }
        hc *= sol;
        h = mix(h, hc, f.chair); f.creux = mix(f.creux, cr, f.chair);
    }
    f.h = h;
    if (n > 2.0) mc_objets(l, n, t, boule, f);
    return f;
}

static float mc_relief(MC_Lieu l, float n, float t, float3 boule) { return mc_forme(l, n, t, boule).h; }

// ── Sang (ou eau au niveau 1) : filets lents sur les murs. x : epaisseur, y : trace sechee. ──
static float2 mc_coulee(MC_Lieu l, float t, float larg, float graine) {
    if (l.paroi == 2 || l.paroi == 3) return float2(0.0);
    float y = l.a.y, z = l.a.x;
    float x = (z + 64.0 * (mc_bruit(float2(z / 170.0, y / 92.0) + graine) - 0.5) + 5.0 * (mc_bruit(float2(z / 90.0, y / 19.0) + graine) - 0.5)) / larg;
    float i = floor(x); int2 id = int2(int(i), int(graine) + l.paroi * 37);
    float a = mc_h(id), b = mc_h(id + 11), c = mc_h(id + 29);
    if (a > 0.12 + 0.62 * mc_bruit(float2(i * larg / 260.0 + graine, 3.0))) return float2(0.0);
    float dx = abs((x - i - 0.5) + (b - 0.5) * 0.4) * larg;
    float y0 = 520.0 - 300.0 * b * b;                                  // d'ou ca coule
    float v = 7.0 + 9.0 * c, cyc = y0 + 260.0;
    float s = fract((t * v) / cyc + a * 3.7 + c) * cyc;                // chemin de la goutte de tete
    float yt = y0 - s;
    float wi = larg * (0.055 + 0.075 * c);
    float haut = smoothstep(y0, y0 - 30.0, y);
    float film = smoothstep(-4.0, 6.0, y - yt) * haut * smoothstep(cyc, cyc - 160.0, s);
    float gonfle = mc_bruit(float2(a * 91.0, (y + t * v * 1.6) / 17.0));   // les bourrelets descendent
    float w = wi * (0.55 + 0.75 * gonfle);
    float e = film * smoothstep(w, 0.15 * w, dx) * (0.45 + 0.75 * gonfle);
    float2 g = float2(dx, y - yt - 2.0) / float2(wi * 1.25, wi * (y > yt + 2.0 ? 3.2 : 1.5));
    e = max(e, 1.5 * haut * smoothstep(1.0, 0.2, dot(g, g)));
    float sec = haut * smoothstep(wi * 3.0, wi * 0.6, dx + 3.0 * (mc_bruit(float2(z, y) / 7.0) - 0.5));
    return float2(e, sec);
}

// ── Gravure occulte inventee : trois couronnes excentrees, sept rayons brises, un oeil fendu, des signes. ──
static float mc_trait(float2 p, float2 a, float2 b) { float2 e = b - a, d = p - a; return length(d - e * saturate(dot(d, e) / dot(e, e))); }
static float2 mc_cercle(float2 q, float t) {
    float r = length(q);
    if (r > 262.0) return float2(0.0);
    float th = atan2(q.y, q.x), d = 99.0;
    d = min(d, abs(r - 226.0) - 3.6);
    d = min(d, abs(length(q - float2(4.0, -3.0)) - 172.0) - 2.4);
    d = min(d, abs(length(q - float2(-9.0, 6.0)) - 84.0) - 3.0);
    // sept rayons brises, decales
    float k = floor(th / 0.8975979 + 0.5), a = th - k * 0.8975979;
    float2 s = r * float2(cos(a), sin(a));
    float si = mc_h(int2(int(k) + 9, 4)) > 0.5 ? 1.0 : -1.0; s.y *= si;
    d = min(d, mc_trait(s, float2(88.0, 0.0), float2(128.0, 20.0)) - 2.6);
    d = min(d, mc_trait(s, float2(128.0, 20.0), float2(122.0, -16.0)) - 2.2);
    d = min(d, mc_trait(s, float2(122.0, -16.0), float2(172.0, 0.0)) - 2.6);
    d = min(d, abs(length(s - float2(146.0, 17.0)) - 7.0) - 1.6);
    // couronne de signes
    float k2 = floor(th / 0.2617994), a2 = (th - (k2 + 0.5) * 0.2617994) * 199.0;
    float2 g = float2(a2, r - 199.0);
    int2 ig = int2(int(k2) + 40, 7);
    float m1 = mc_h(ig), m2 = mc_h(ig + 5), m3 = mc_h(ig + 9);
    d = min(d, mc_trait(g, float2(-9.0 + 10.0 * m1, -13.0), float2(-6.0 + 12.0 * m2, 14.0)) - 1.7);
    d = min(d, mc_trait(g, float2(-12.0, 14.0 * m2 - 6.0), float2(12.0, 16.0 * m3 - 9.0)) - 1.5);
    if (m3 > 0.45) d = min(d, abs(length(g - float2(6.0 * m1, 8.0 * m2)) - 6.0) - 1.4);
    else d = min(d, mc_trait(g, float2(9.0, 14.0), float2(2.0 - 9.0 * m1, 1.0)) - 1.5);
    // l'oeil fendu du centre
    float2 o = float2(abs(q.x + 9.0), abs(q.y - 6.0));
    d = min(d, abs(length(o - float2(0.0, -46.0)) - 78.0) - 2.6 + 99.0 * step(0.0, -o.y) * 0.0 + max(o.x - 63.0, 0.0));
    d = min(d, mc_trait(o, float2(0.0, 0.0), float2(3.0, 24.0)) - 3.4);
    d += 1.6 * (mc_bruit(q / 6.0) - 0.5);
    return float2(smoothstep(1.4, -1.8, d), smoothstep(34.0, 0.0, d + 26.0 * mc_bruit(q / 23.0)) );
}

// ── La matiere complete d'un point ───────────────────────────────────────────
struct MC_Brut { MC_Forme f; float h, sang, sec, fibre, fissure, flaque; float2 cercle; };
// Le grain, posé sur une forme déjà calculée.
static MC_Brut mc_brut(MC_Lieu l, MC_Forme forme, float n, float t, float pas, float zCercle) {
    MC_Brut b; b.f = forme;
    float2 u = l.u; float h = b.f.h; b.fibre = 0.5; b.fissure = 0.0; b.flaque = 0.0; b.cercle = float2(0.0);
    float fin = smoothstep(5.0, 1.2, pas), moy = smoothstep(14.0, 4.0, pas);
    float nu = 1.0 - b.f.oeil;
    if (b.f.chair < 1.0) {
        float g = mc_fbm(u / 34.0, 4);
        float fi = abs(mc_bruit(u / 47.0 + 3.0 * g) - 0.5);
        b.fissure = smoothstep(0.030, 0.0, fi) * smoothstep(0.45, 0.6, mc_bruit(u / 160.0 + 5.0)) * (1.0 - b.f.chair);
        float gr = mc_bruit(u / 2.3) * fin;
        h += (1.0 - b.f.chair) * (11.0 * (g - 0.47) + 0.7 * gr - 4.0 * b.fissure);
        b.fibre = g;
    }
    if (b.f.chair > 0.0) {
        float2 q = mc_fil(u, b.f.w1, b.f.w2) + 9.0 * (mc_bruit(u / 31.0) - 0.5);
        float fa = mc_bruit(q / float2(3.1, 24.0)), fb = mc_bruit(q / float2(1.25, 13.0) + 9.0) * fin;
        float gras = mc_fbm(u / 11.0 + 40.0, 2);
        float viande = 0.0, cuir = 0.0, ecaille = 0.0, veine = 0.0;
        if (b.f.peau < 1.0) viande = 1.3 * (fa - 0.5) * moy + 0.55 * fb + 2.6 * (gras - 0.4);
        // la peau : rides le long de la tension, pores, veines gonflees
        if (b.f.peau > 0.0) {
        float ri = abs(mc_bruit(float2(q.x / 9.0, q.y / 30.0) + 1.1 * gras) - 0.5) * 2.0;
        float vei = abs(mc_bruit(float2(q.x / 34.0, q.y / 88.0) + 0.7 * mc_bruit(u / 19.0)) - 0.5);
        veine = smoothstep(0.050, 0.0, vei);
        veine *= smoothstep(0.48, 0.62, mc_bruit(u / 58.0 + 3.0));
        float rf = b.f.visage * mc_bruit(float2(u.x / 21.0, u.y / 4.2) + 1.4 * gras); cuir = 1.5 * (rf - 0.5 * b.f.visage) * moy + -0.6 * smoothstep(0.45, 0.0, ri) * moy * (1.0 - 0.7 * b.f.visage) + 0.9 * veine + 0.55 * (mc_fbm(float2(0.8 * u.x + 0.6 * u.y, 0.8 * u.y - 0.6 * u.x) / 3.4, 2) - 0.38) * fin + 1.2 * (gras - 0.4);
        }
        float ob = saturate(b.f.nerf + b.f.os);
        float de = mix(viande, cuir, b.f.peau);
        if (ob > 0.0) de = mix(de, 1.6 * (mc_fbm(u / 9.0, 3) - 0.45), ob);
        // la tole : rivets, bosses, ecailles
        float2 rv = u / 46.0; rv = (rv - floor(rv) - 0.5) * 46.0;
        float riv = smoothstep(5.0, 3.0, length(rv));
        if (b.f.plaque > 0.0) ecaille = mc_fbm(u / 15.0, 4);
        de = mix(de, 3.0 * riv + 5.0 * (ecaille - 0.45), b.f.plaque);
        h += de * b.f.chair * nu;
        b.fibre = mix(b.fibre, mix(mix(fa, 1.4 * gras, 0.72), mix(gras, veine * 0.9 + 0.1, 0.5), b.f.peau), b.f.chair);
        b.fibre = mix(b.fibre, ecaille, b.f.plaque * b.f.chair);
        b.fissure = max(b.fissure, veine * b.f.peau * b.f.chair);
    }
    float2 c = mc_coulee(l, t, 61.0, 3.0);
    if (pas < 4.0) c = max(c, mc_coulee(l, t * 0.8 + 40.0, 23.0, 71.0) * float2(0.8, 0.8));
    c *= smoothstep(1.0, 2.0, n) * 0.8 + 0.2;
    b.sang = c.x * nu; b.sec = c.y * nu;
    h += 2.6 * sqrt(b.sang + 1e-4) * nu;
    if (l.paroi == 2) {
        if (zCercle > 0.0 && n > 3.0) {
            b.cercle = mc_cercle(float2(u.y, u.x - zCercle), t) * smoothstep(3.0, 3.6, n);
            float dalle = smoothstep(266.0, 252.0, length(float2(u.y, u.x - zCercle)) + 34.0 * (mc_bruit(u / 37.0) - 0.5)) * smoothstep(3.0, 3.6, n);
            float2 pv = u / float2(97.0, 121.0) + 0.5; float2 pf = min(pv - floor(pv), 1.0 - pv + floor(pv)) * 100.0 + 9.0 * (mc_bruit(u / 23.0) - 0.5);
            float gp = mc_fbm(u / 21.0, 4), lis = 6.0 * (gp - 0.45) - 5.0 * smoothstep(4.5, 1.0, min(pf.x, pf.y)); b.fibre = mix(b.fibre, gp, dalle); b.f.oeil *= 1.0 - dalle; b.f.os *= 1.0 - dalle; b.f.plaque *= 1.0 - dalle;
            h = mix(h, lis, dalle) - 9.0 * b.cercle.x;
            b.f.chair *= 1.0 - dalle; b.f.peau *= 1.0 - dalle; b.f.nerf *= 1.0 - dalle; b.f.creux = mix(b.f.creux, 1.0, dalle);
        }
        // flaques : un niveau plat qui noie les creux
        float ni = -9.0 + 4.0 * smoothstep(1.5, 2.5, n) + 7.0 * mc_bruit(u / 240.0 + 13.0) + 11.0 * smoothstep(330.0, 450.0, abs(u.y)) * (mc_bruit(float2(u.x / 95.0, 8.0)) - 0.25);
        ni -= zCercle > 0.0 && n > 3.0 ? 8.0 * smoothstep(300.0, 240.0, length(float2(u.y, u.x - zCercle))) : 0.0;
        ni = mix(ni, -3.5, b.cercle.x);
        b.flaque = smoothstep(-0.6, 0.8, ni - h) * smoothstep(450.0, 425.0, abs(u.y) + 60.0 * (mc_bruit(u / 41.0) - 0.4));
        h = mix(h, ni + 0.10 * mc_bruit(u / 14.0 + t * 0.15), b.flaque);
    }
    b.h = h; return b;
}

static MC_Matiere mc_teindre(MC_Lieu l, MC_Brut b, float3 normale, float n, float t, float pas, float zCercle) {
    MC_Matiere m; m.relief = b.h; m.normale = normale;
    MC_Forme f = b.f; float2 u = l.u;
    float ta = mc_bruit(u / 76.0 + 19.0), fi = b.fibre;
    // pierre
    float3 pi = mix(float3(0.050, 0.054, 0.058), float3(0.155, 0.155, 0.150), smoothstep(0.25, 0.75, fi));
    pi = mix(pi, float3(0.040, 0.056, 0.036), smoothstep(0.52, 0.78, ta) * 0.75);
    pi *= (0.35 + 0.65 * f.creux) * (1.0 - 0.75 * b.fissure);
    float suinte = smoothstep(0.40, 0.70, mc_bruit(float2(u.x / 38.0, u.y / 210.0) + 4.0) * 0.7 + 0.3 * ta);
    if (b.cercle.y >= 0.0 && zCercle > 0.0 && l.paroi == 2) pi *= mix(1.0, 0.50, smoothstep(290.0, 240.0, length(float2(u.y, u.x - zCercle))));
    m.couleur = pi * (1.0 - 0.45 * suinte); m.rugosite = mix(0.78, 0.34, suinte); m.mouille = 0.15 + 0.75 * suinte; m.chair = 0.0;
    // viande
    if (f.chair > 0.0) {
        float3 vi = mix(float3(0.040, 0.006, 0.007), float3(0.225, 0.070, 0.054), smoothstep(0.15, 0.85, fi) * (0.35 + 0.65 * f.creux));
        vi = mix(vi, float3(0.30, 0.205, 0.115), smoothstep(0.62, 0.80, ta) * smoothstep(0.42, 0.7, fi) * 0.65);   // graisse
        vi = mix(vi, float3(0.055, 0.022, 0.028), smoothstep(0.45, 0.15, ta) * 0.65);                           // bleui
        float3 pe = mix(float3(0.135, 0.076, 0.052), float3(0.27, 0.218, 0.153), smoothstep(-8.0, 58.0, f.h));
        pe = mix(pe, float3(0.110, 0.056, 0.050), smoothstep(0.48, 0.80, ta) * 0.70);
        pe = mix(pe, float3(0.155, 0.165, 0.110), smoothstep(0.42, 0.15, ta) * 0.55);
        pe = mix(pe, float3(0.095, 0.050, 0.058), b.fissure * 0.55);
        float3 cc = mix(vi, pe, f.peau) * (0.22 + 0.78 * f.creux);
        cc = mix(cc, float3(0.50, 0.40, 0.30) * (0.55 + 0.6 * fi), saturate(f.nerf * 1.1 - 0.15) * mix(0.9, 0.35, f.peau));
        cc = mix(cc, mix(float3(0.13, 0.085, 0.050), float3(0.50, 0.42, 0.30), smoothstep(0.2, 0.7, fi)) * (0.12 + 0.88 * f.creux), f.os);
        cc = mix(cc, float3(0.070, 0.012, 0.009), f.os * smoothstep(0.40, 0.68, mc_fbm(u / 26.0 + 3.0, 3)) * 0.85);
        float3 ro = mix(float3(0.022, 0.020, 0.021), float3(0.085, 0.034, 0.016), smoothstep(0.28, 0.50, fi)); ro = mix(ro, float3(0.17, 0.070, 0.026), smoothstep(0.50, 0.72, fi));
        ro *= 0.45 + 0.75 * mc_bruit(float2(u.x / 9.0, u.y / 95.0));
        cc = mix(cc, ro, f.plaque);
        m.couleur = mix(m.couleur, cc, f.chair);
        float ru = mix(mix(0.30 + 0.30 * mc_bruit(u / 8.0), 0.56, f.peau), 0.70, f.plaque); ru = mix(ru, 0.42, saturate(f.os + f.nerf));
        m.rugosite = mix(m.rugosite, ru, f.chair);
        m.mouille = mix(m.mouille, mix(mix(0.30 + 0.65 * smoothstep(0.3, 0.6, mc_bruit(u / 25.0 + 8.0)), 0.12 + 0.45 * ta, f.peau), 0.20, f.plaque), f.chair);
        m.chair = f.chair * (1.0 - f.plaque) * (1.0 - 0.7 * f.os);
    }
    if (l.paroi == 2) m.couleur *= mix(1.0, 0.60, smoothstep(6.0, 150.0, MC_L - abs(u.y)));                        // le sol reste sombre : la boule s'y detache
    // sang (de l'eau tant que le mur est de pierre)
    float rouge = smoothstep(1.1, 1.7, n);
    float3 sg = mix(float3(0.055, 0.0045, 0.004), float3(0.020, 0.0015, 0.002), saturate(b.sang));
    m.couleur = mix(m.couleur, mix(m.couleur * 0.5, float3(0.050, 0.010, 0.008), rouge), b.sec * 0.75);
    float sa = smoothstep(0.10, 0.45, b.sang);
    m.couleur = mix(m.couleur, mix(m.couleur * 0.6, sg, rouge), sa);
    m.rugosite = mix(m.rugosite, 0.16, sa); m.mouille = mix(m.mouille, 1.0, sa); m.chair *= 1.0 - 0.8 * sa;
    m.couleur = mix(m.couleur, float3(0.045, 0.004, 0.004), saturate(b.cercle.y * 0.75));
    m.couleur = mix(m.couleur, mix(float3(0.012, 0.015, 0.016), float3(0.026, 0.002, 0.002), rouge), b.flaque);
    m.rugosite = mix(m.rugosite, 0.10, b.flaque); m.mouille = mix(m.mouille, 1.0, b.flaque); m.chair *= 1.0 - b.flaque;
    // l'oeil
    if (f.oeil > 0.0) {
        float c = acos(clamp(dot(f.globe, f.regard), -1.0, 1.0));       // angle depuis l'axe du regard
        float3 cote = f.globe - f.regard * dot(f.globe, f.regard);
        float az = atan2(cote.y, cote.x);
        float st0 = mc_bruit(f.globe.xy * 5.0 + f.iris * 40.0);
        float vs = abs(mc_bruit(float2(az * 5.0 + 2.5 * mc_bruit(float2(az * 3.0, c * 8.0)), c * 2.2) + f.iris * 30.0) - 0.5);
        float3 bl = mix(float3(0.40, 0.345, 0.235), float3(0.27, 0.105, 0.060), smoothstep(0.50, 1.10, c) * 0.8 + 0.2 * st0) * (0.80 + 0.35 * st0);
        bl = mix(bl, float3(0.24, 0.016, 0.012), smoothstep(0.075, 0.0, vs) * smoothstep(0.36, 0.75, c));
        float st = mc_bruit(float2(az * 14.0, c * 6.0) + f.iris * 9.0), st2 = mc_bruit(float2(az * 31.0, 3.0));
        float3 ir = mix(float3(0.16, 0.13, 0.07), float3(0.50, 0.47, 0.33), 0.55 * st + 0.45 * st2);
        ir = mix(ir, float3(0.34, 0.15, 0.03), smoothstep(0.26, 0.15, c) * 0.8);
        ir = mix(ir * (smoothstep(0.43, 0.30, c) * 0.80 + 0.20), float3(0.30, 0.31, 0.27), 0.30 * st0);     // voile laiteux
        float3 co = mix(ir, bl, smoothstep(0.36, 0.46, c));
        float pup = 0.135 + 0.020 * sin(t * 0.7 + f.iris * 20.0);
        co *= smoothstep(pup, pup + 0.035, c);
        m.couleur = mix(m.couleur, co, f.oeil); m.rugosite = mix(m.rugosite, 0.12, f.oeil);
        m.mouille = mix(m.mouille, 1.0, f.oeil); m.chair = mix(m.chair, 0.35, f.oeil);
    }
    m.creux = f.creux;
    m.oeil = f.oeil > 0.0 ? f.oeil * smoothstep(0.93, 0.955, dot(f.globe, f.regard)) * smoothstep(0.990, 0.980, dot(f.globe, f.regard)) : 0.0;     // iris, pour l'eclat de bete
    m.rugosite = clamp(m.rugosite + 0.045 * pas, 0.08, 1.0);
    return m;
}
// ── Niveau 4 : arches de cotes, gueule, autel ────────────────────────────────
static float mc_cotes(float3 m, float n) {
    float w = smoothstep(3.0, 3.9, n); if (w <= 0.0) return 1e3;
    float2 q = float2(abs(m.x), m.y) / float2(MC_L - 6.0, MC_H - 4.0);
    float2 q2 = q * q; float s = q2.x * q2.x + q2.y * q2.y;
    float f = sqrt(sqrt(s + 1e-5));
    float2 g = q2 * q / float2(MC_L - 6.0, MC_H - 4.0) / max(f * f * f, 1e-3);
    float dc = (f - 1.0) / max(length(g), 1e-3 / 4.6);
    float an = atan2(q.x, q.y) / 2.42;                                  // 0 : echine, 1 : pointe au sol
    float z = m.z + 95.0 * an * an - 40.0 * an;
    float iz = floor(z / MC_PAS_COTES), k = mc_h(int2(int(iz), m.x > 0.0 ? 3 : 8));
    z -= (iz + 0.5) * MC_PAS_COTES; z += (k - 0.5) * 46.0 * an;
    float r = (25.0 - 6.0 * an + 5.0 * k) * sqrt(max(1.0 - an * an * an * an, 0.0)) * w;
    r += 2.4 * (mc_bruit(float2(an * 17.0, iz * 5.0)) - 0.5) * w;
    if (an > 1.0) r = -40.0 * (an - 1.0) - 1.0;
    float d = length(float2(dc * 1.15, z * 0.86)) - r;
    // echine au plafond
    float zv = m.z / 82.5; float iv = floor(zv); zv = (zv - iv - 0.5) * 82.5;
    float3 e = float3(abs(m.x), m.y - MC_H + 2.0, zv);
    float ve = (length(e / float3(44.0, 24.0, 33.0)) - 1.0) * 24.0;
    ve = mc_smin(ve, mc_cone3(e, float3(0, -8, 0), float3(0, -44, -20), 13.0, 3.5), 9.0);
    ve = mc_smin(ve, mc_cone3(e, float3(25, 0, 0), float3(96, 4, -13), 12.0, 4.0), 9.0);
    d = mc_smin(d, ve + 30.0 * (1.0 - w), 12.0);
    return d * 0.8;
}
static float mc_gueule(float3 m, float zf, float t, float n) {   // ferme le couloir en z = zf
    float z = m.z - zf; if (z < -210.0) return -z - 120.0;
    float2 q = float2(m.x / 1.62, m.y + 6.0);
    float th = atan2(q.y, q.x), e = length(q);
    float res = 4.0 * sin(t * 0.7);                                     // elle respire
    float bo = mc_bruit(float2(th * 5.0 + 20.0, z / 60.0)) - 0.5;
    float R = 205.0 + res - 95.0 * smoothstep(0.0, 420.0, z) + 13.0 * sin(z * 0.052 + 1.3 * bo) * smoothstep(20.0, 90.0, z) + 26.0 * bo;
    float pls = sin(th * 23.0 + 5.0 * bo + 0.02 * e); float d = mc_smax(-z - 22.0 * bo + 9.0 * pls * smoothstep(170.0, 250.0, e), (R - e) * 0.9, 85.0);
    // dents : trois rangs, irregulieres, tournees vers l'interieur
    for (int i = 0; i < 3; i++) {
        float N = i == 0 ? 24.0 : i == 1 ? 19.0 : 15.0, zr = i == 0 ? 6.0 : i == 1 ? 74.0 : 150.0;
        float tt = th * N / 6.2831853 + 0.37 * float(i), it = floor(tt), a = (tt - it - 0.5) * 6.2831853 / N;
        float k = mc_h(int2(int(it) + (int(it) < 0 ? int(N) : 0), i * 9 + 2)), k2 = mc_h(int2(int(it) + (int(it) < 0 ? int(N) : 0), i * 9 + 5));
        float Rg = 205.0 + res - 95.0 * smoothstep(0.0, 420.0, zr);
        float3 p = float3(e * cos(a), e * sin(a), z - zr);
        float lo = (i == 0 ? 82.0 : 62.0) * (0.50 + 0.75 * k);
        float3 A = float3(Rg + 14.0, 0.0, 6.0), M = float3(Rg - 0.55 * lo, 6.0 * (k2 - 0.5), -20.0), B = float3(Rg - lo, 22.0 * (k2 - 0.5), 4.0);
        float g = min(mc_cone3(p, A, M, 14.5, 8.5), mc_cone3(p, M, B, 8.5, 1.2));
        d = mc_smin(d, g, 7.0);
    }
    // langue
    float3 l = m - float3(18.0 * sin(t * 0.33), 0.0, zf);
    l.y += 150.0 - 34.0 * smoothstep(0.0, 260.0, l.z) + 10.0 * sin(l.z * 0.021 - t * 0.6);
    float la = 92.0 * smoothstep(-95.0, 40.0, l.z);
    float tg = max((length(float2(l.x / max(la, 1.0), l.y / 30.0)) - 1.0) * 26.0 * smoothstep(-110.0, -20.0, l.z) + 40.0 * smoothstep(-40.0, -110.0, l.z), -l.z - 96.0);
    tg += 5.0 * exp(-l.x * l.x / 90.0);
    d = mc_smin(d, tg, 14.0);
    return d * 0.62;
}
// Matieres du niveau 4. nn : normale lisse de l'objet, p : point du monde.
static MC_Matiere mc_vernis(float3 nn, float3 c, float r, float w, float ch, float cr) {
    MC_Matiere m; m.relief = 0.0; m.couleur = c; m.rugosite = r; m.mouille = w; m.chair = ch; m.creux = cr; m.normale = nn; m.oeil = 0.0; return m;
}
static float mc_b3(float3 p, float3 n) {      // bruit sur un volume, deux projections
    float3 a = abs(n); return a.x > max(a.y, a.z) ? mc_fbm(p.zy, 3) : a.y > a.z ? mc_fbm(p.xz, 3) : mc_fbm(p.xy, 3);
}
static float3 mc_gratter(float3 p, float3 n, float force) {
    float e = 0.12, b = mc_b3(p, n); float3 g = float3(mc_b3(p + float3(e, 0, 0), n), mc_b3(p + float3(0, e, 0), n), mc_b3(p + float3(0, 0, e), n)) - b;
    g -= n * dot(g, n); return normalize(n - g / e * force);
}
static MC_Matiere mc_matiere_os(float3 p, float3 nn, float t) {
    float g = mc_b3(p / float3(17.0), nn), s = mc_b3(p / float3(63.0) + 5.0, nn);
    float3 c = mix(float3(0.10, 0.060, 0.038), float3(0.46, 0.385, 0.275), smoothstep(0.22, 0.60, g));
    float sg = smoothstep(0.36, 0.66, s + 0.12 * g);
    c = mix(c, float3(0.055, 0.007, 0.006), sg * 0.9);
    return mc_vernis(mc_gratter(p / 13.0, nn, 0.22), c, mix(0.50, 0.28, sg), 0.35 + 0.6 * sg, 0.25, 0.45 + 0.55 * smoothstep(0.15, 0.45, g));
}
static MC_Matiere mc_matiere_gueule(float3 p, float3 nn, float zf, float t) {
    float2 q = float2(p.x / 1.62, p.y + 6.0); float e = length(q), z = p.z - zf;
    float th = atan2(q.y, q.x); float g = 0.6 * mc_bruit(float2(th * 16.0 + 60.0, (e + z) / 55.0)) + 0.4 * mc_b3(p / 27.0, nn);
    float R = 205.0 - 95.0 * smoothstep(0.0, 420.0, z);
    float dent = smoothstep(4.0, 15.0, R - e - 9.0) * smoothstep(178.0, 160.0, z) * (z > -90.0 && abs(p.x) < 104.0 && p.y < -80.0 ? 0.0 : 1.0);
    float3 ch = mix(float3(0.035, 0.006, 0.008), float3(0.21, 0.068, 0.060), smoothstep(0.2, 0.75, g));
    float3 os = mix(float3(0.20, 0.10, 0.045), float3(0.50, 0.42, 0.28), smoothstep(6.0, 40.0, R - e) * (0.5 + g));
    return mc_vernis(mc_gratter(p / 15.0, nn, 0.30), mix(ch, os, dent), mix(0.34, 0.30, dent), 0.9, 1.0 - 0.7 * dent, 0.4 + 0.6 * smoothstep(0.15, 0.5, g));
}
constant float CH_DEMI_L = 462.0;
constant float CH_DEMI_H = 260.0;
constant float CH_PORTEE = 1500.0;
constant float CH_PI = 3.14159265;

struct ChosePose {
    float3 racine;      // monde : point du sol sous le bassin
    float  echelle;     // 1 au fond, plus de 3 contre la vitre
    float2 roulis;      // (cos, sin) du roulis de tout le corps autour de z
    float  hanche;      // hauteur du bassin (local)
    float2 buste;       // (cos, sin) de l'inclinaison du buste vers la vitre
    float3 epaule;      // local. Tout ce qui suit est donne du cote +x ; le champ replie x.
    float3 coude;       // cote +x
    float3 poignet;
    float3 mainC;       // axes de la main (local) : cote, dos, doigts
    float3 mainN;
    float3 mainF;
    float3 genou;
    float3 cheville;
    float3 coudeG;      // cote -x, ecrit en miroir (x >= 0) : les deux cotes n'ont pas la meme pose
    float3 poignetG;
    float3 mainCG;
    float3 mainNG;
    float3 mainFG;
    float3 genouG;
    float3 chevilleG;
    float3 cou;         // local : base du cou
    float3 teteL;       // local : centre de la tete
    float3 tete;        // monde : centre de la tete
    float3 teteX;       // monde : axes de la tete ; le visage regarde vers -teteZ
    float3 teteY;
    float3 teteZ;
    float  gueule;      // 0 fermee (rictus) ... 1 grande ouverte
    float  cornes;      // longueur des cornes
    float  niveau;
    float3 boiteMin;    // monde
    float3 boiteMax;
};

struct ChoseEnveloppe {  // monde : quinze capsules larges autour des morceaux de la Chose
    float4 a[15];       // xyz, rayon
    float4 b[15];
    float3 n[2];        // normale des mains (elles sont plates)
};

struct ChoseMatiere {
    float3 albedo;
    float  brillance;   // force du reflet, 0 ... 1
    float  finesse;     // exposant du reflet
    float3 normale;     // normale avec le grain de la matiere
    float  creux;       // 0 = fond d'un pli, 1 = degage
};

// ---------------------------------------------------------------- outils
static float ch_hash(float3 p) {
    p = fract(p * 0.1031);
    p += dot(p, p.zyx + 31.32);
    return fract((p.x + p.y) * p.z);
}
static float ch_h1(float n) { return fract(sin(n * 127.1 + 3.7) * 43758.5453); }

static float ch_bruit(float3 x) {
    float3 i = floor(x), f = fract(x);
    f = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);          // quintique : pas de grille visible dans les bosses
    float a = mix(mix(ch_hash(i), ch_hash(i + float3(1, 0, 0)), f.x),
                  mix(ch_hash(i + float3(0, 1, 0)), ch_hash(i + float3(1, 1, 0)), f.x), f.y);
    float b = mix(mix(ch_hash(i + float3(0, 0, 1)), ch_hash(i + float3(1, 0, 1)), f.x),
                  mix(ch_hash(i + float3(0, 1, 1)), ch_hash(i + float3(1, 1, 1)), f.x), f.y);
    return mix(a, b, f.z);
}
static float ch_fbm(float3 x) {
    return 0.57 * ch_bruit(x) + 0.29 * ch_bruit(x * 2.13 + 7.1) + 0.14 * ch_bruit(x * 4.71 + 3.3);
}
static float ch_smin(float a, float b, float k) {
    float h = max(k - abs(a - b), 0.0) / k;
    return min(a, b) - h * h * k * 0.25;
}
static float ch_smax(float a, float b, float k) { return -ch_smin(-a, -b, k); }

static float ch_capsule(float3 p, float3 a, float3 b, float r) {
    float3 pa = p - a, ba = b - a;
    float h = saturate(dot(pa, ba) / max(dot(ba, ba), 1e-4));
    return length(pa - ba * h) - r;
}
static float ch_cone(float3 p, float3 a, float3 b, float ra, float rb) {  // capsule effilee
    float3 pa = p - a, ba = b - a;
    float h = saturate(dot(pa, ba) / max(dot(ba, ba), 1e-4));
    return length(pa - ba * h) - mix(ra, rb, h);
}
static float ch_ellipsoide(float3 p, float3 r) {
    float k0 = length(p / r);
    float k1 = length(p / (r * r));
    if (k0 < 1.0) return (k0 - 1.0) * min(min(r.x, r.y), r.z);   // dedans : la formule du dehors est fausse
    return k0 * (k0 - 1.0) / max(k1, 1e-5);
}
static float3 ch_ik(float3 a, float3 c, float l1, float l2, float3 pole) {  // articulation du milieu
    float3 ac = c - a;
    float l = max(length(ac), 1e-3);
    float3 dir = ac / l;
    float d = min(l, l1 + l2 - 0.5);
    float x = (l1 * l1 - l2 * l2 + d * d) / (2.0 * d);
    float h = sqrt(max(l1 * l1 - x * x, 0.0));
    float3 pp = pole - dir * dot(pole, dir);
    pp = pp / max(length(pp), 1e-3);
    return a + dir * x + pp * h;
}
static float ch_cle(float k, float a, float b, float c, float d, float e) {  // cinq poses : 0, 0.25, 0.5, 0.75, 1
    float x = saturate(k) * 4.0;
    float i = min(floor(x), 3.0);
    float f = x - i;
    float v0 = i < 0.5 ? a : (i < 1.5 ? b : (i < 2.5 ? c : d));
    float v1 = i < 0.5 ? b : (i < 1.5 ? c : (i < 2.5 ? d : e));
    return mix(v0, v1, f);
}
static float3 ch_cle3(float k, float3 a, float3 b, float3 c, float3 d, float3 e) {
    return float3(ch_cle(k, a.x, b.x, c.x, d.x, e.x), ch_cle(k, a.y, b.y, c.y, d.y, e.y), ch_cle(k, a.z, b.z, c.z, d.z, e.z));
}

// La lumiere de la boule : faible, froide, nulle au-dela de 15 m.
static float enfer_lanterne(float d) {
    float a = saturate(1.0 - (d * d) / (CH_PORTEE * CH_PORTEE));
    return a * a / (1.0 + (d * d) / (340.0 * 340.0));
}

// ---------------------------------------------------------------- la pose
static float3 ch_monde(const thread ChosePose& P, float3 l, float cote) {       // local (ecrit cote +x) vers le monde
    float2 a = float2(cote * l.x, l.y - P.hanche);
    a = float2(P.roulis.x * a.x - P.roulis.y * a.y, P.roulis.y * a.x + P.roulis.x * a.y);
    return P.racine + P.echelle * float3(a.x, a.y + P.hanche, l.z);
}
// Le virage est sur un seul axe. Rotation inverse de la tangente locale.
static float3 chose_repere(float3 q, float3 axe) {
    return float3(q.xy - axe.xy * (q.z + dot(axe.xy,q.xy)/(1.f+axe.z)), dot(q,axe));
}
static ChosePose chose_pose(float proximite, float bond, float temps, float niveau, float2 loge) {
    ChosePose P;
    float k = saturate(proximite);
    float b = saturate(bond);
    float bb = b * b * (3.0 - 2.0 * b);
    float souffle = sin(temps * 0.9);                      // respiration, a peine visible

    float s     = ch_cle(k, 1.2, 1.35, 1.5, 1.75, 4.4);
    float hy    = ch_cle(k, 212.0, 206.0, 196.0, 172.0, 20.0);
    float lean  = ch_cle(k, 0.20, 0.34, 0.52, 0.80, 1.28);
    float g     = ch_cle(k, 0.0, 0.03, 0.12, 0.42, 1.0);
    float rTete = ch_cle(k, 0.0, 0.10, 0.24, -0.20, 0.10);
    float tang  = ch_cle(k, 0.10, 0.16, 0.30, 0.38, 0.10);  // menton rentre : elle regarde par en dessous
    float bas   = ch_cle(k, 10.0, 18.0, 26.0, 30.0, 14.0);    // la tete descend sous les epaules
    float zFace = ch_cle(k, 2800.0, 2050.0, 1480.0, 1080.0, 16.0);

    // le bond : vers la vitre, gueule grande ouverte, corps de travers
    s = mix(s, 4.6, bb);
    hy = mix(hy, 20.0, bb) + 30.0 * sin(CH_PI * b);
    lean = mix(lean, 1.35, saturate(bb * 1.7));
    g = mix(g, 1.25, bb);
    rTete = mix(rTete, -0.28, bb);
    tang = mix(tang, -0.12, bb);
    bas = mix(bas, 8.0, bb);
    zFace = mix(zFace, 14.0, bb);
    // la tete ne sort jamais de l'image : on baisse le bassin s'il le faut
    float yMax = mix(140.0, 75.0, saturate((s - 1.0) * 0.5));
    hy = max(16.0, min(hy, (yMax + CH_DEMI_H) / s - (150.0 * cos(lean) - 3.0 * sin(lean) + 30.0 - bas)));
    float roul = ch_cle(k, 0.0, 0.02, 0.05, -0.05, 0.0) * (1.0 - bb) + 0.20 * bb;

    P.echelle = s;
    P.hanche = hy;
    P.buste = float2(cos(lean), sin(lean));
    P.roulis = float2(cos(roul), sin(roul));
    P.gueule = g;
    P.niveau = niveau;
    P.cornes = 0.9 + 0.1 * clamp(niveau, 1.0, 4.0);

    float3 H = float3(0.0, hy, 0.0);
    float3 u = float3(0.0, P.buste.x, -P.buste.y);          // le long de la colonne
    float3 w = float3(0.0, P.buste.y, P.buste.x);           // vers le dos
    P.cou = H + u * 150.0 - w * 3.0;
    P.teteL = P.cou + float3(0.0, 30.0 - bas, -24.0 - 0.5 * bas);
    P.epaule = H + u * (150.0 + 0.8 * souffle) + float3(76.0, 0.0, 0.0);

    float zRacine = zFace - s * (P.teteL.z - 33.0);
    P.racine = float3(0.0, -CH_DEMI_H, zRacine);

    // les mains : sur le sol, puis sur les murs (une haute, une basse), le plafond, enfin la vitre.
    // Cibles dans le monde, ecrites du cote +x.
    float3 cD = ch_cle3(k, float3(80.0, -CH_DEMI_H, zRacine - 14.0), float3(300.0, -110.0, zFace + 10.0),
                        float3(CH_DEMI_L, 40.0, zFace + 10.0), float3(CH_DEMI_L, 95.0, zFace - 170.0), float3(345.0, -150.0, 0.0));
    float3 nD = ch_cle3(k, float3(0, 1, 0), float3(-0.7, 0.6, -0.3), float3(-1, 0, 0), float3(-1, 0, 0), float3(0, 0, 1));
    float3 fD = ch_cle3(k, float3(0.2, 0, -1), float3(0.5, 0.5, -0.7), float3(0, 0.45, -0.9), float3(0, 0.3, -0.95), float3(0.22, 0.97, 0));
    float3 cG = ch_cle3(k, float3(96.0, -CH_DEMI_H, zRacine + 8.0), float3(150.0, -CH_DEMI_H, zFace - 40.0),
                        float3(CH_DEMI_L, -120.0, zFace - 110.0), float3(235.0, CH_DEMI_H, zFace - 150.0), float3(300.0, 40.0, 0.0));
    float3 nG = ch_cle3(k, float3(0, 1, 0), float3(0, 1, 0), float3(-1, 0, 0), float3(0, -1, 0), float3(0, 0, 1));
    float3 fG = ch_cle3(k, float3(0.1, 0, -1), float3(0.3, 0, -1), float3(0, -0.2, -1), float3(0.35, 0, -1), float3(-0.12, 1, 0));
    cD = mix(cD, float3(350.0, -90.0, 0.0), bb);  nD = mix(nD, float3(0, 0, 1), bb);  fD = mix(fD, float3(0.15, 1, 0), bb);
    cG = mix(cG, float3(270.0, 100.0, 0.0), bb);  nG = mix(nG, float3(0, 0, 1), bb);  fG = mix(fG, float3(0.0, 1, 0), bb);
    nD = normalize(nD);  fD = normalize(fD - nD * dot(fD, nD));
    nG = normalize(nG);  fG = normalize(fG - nG * dot(fG, nG));
    P.mainN = nD;  P.mainF = fD;  P.mainC = cross(nD, fD);
    P.mainNG = nG; P.mainFG = fG; P.mainCG = cross(nG, fG);
    P.poignet = (cD - P.racine) / s + nD * 6.0;              // le poignet est decolle de la surface
    P.poignetG = (cG - P.racine) / s + nG * 6.0;
    float kk = saturate(k * 1.2 + bb);
    P.coude = ch_ik(P.epaule, P.poignet, 200.0, 240.0, normalize(mix(float3(0.25, 1.0, 0.7), float3(0.9, 0.7, 0.5), kk)));
    P.coudeG = ch_ik(P.epaule, P.poignetG, 200.0, 240.0, normalize(mix(float3(0.5, 0.6, 0.9), float3(1.0, 0.3, 0.6), kk)));

    // les jambes : un pied devant l'autre
    float plie = saturate((216.0 - hy) / 150.0);
    float pas = 20.0 * (1.0 - plie);
    P.cheville = float3(23.0 + 14.0 * plie * plie, 34.0, 22.0 + 40.0 * plie + pas);
    P.chevilleG = float3(25.0 + 14.0 * plie * plie, 34.0, 22.0 + 40.0 * plie - pas);
    float3 poleJ = normalize(mix(float3(-0.05, 0.1, -1.0), float3(0.35, 1.0, -0.6), plie * plie));
    P.genou = ch_ik(float3(21.0, hy - 4.0, 0.0), P.cheville, 106.0, 112.0, poleJ);
    P.genouG = ch_ik(float3(21.0, hy - 4.0, 0.0), P.chevilleG, 106.0, 112.0, poleJ);

    // la tete dans le monde
    float ct = cos(tang), st = sin(tang);
    float3 X = float3(1, 0, 0), Y = float3(0, ct, -st), Z = float3(0, st, ct);
    float rr = rTete + roul;
    float cr = cos(rr), sr = sin(rr);
    P.teteX = float3(cr * X.x - sr * X.y, sr * X.x + cr * X.y, X.z);
    P.teteY = float3(cr * Y.x - sr * Y.y, sr * Y.x + cr * Y.y, Y.z);
    P.teteZ = float3(cr * Z.x - sr * Z.y, sr * Z.x + cr * Z.y, Z.z);
    float2 tl = P.teteL.xy - float2(0.0, hy);
    tl = float2(P.roulis.x * tl.x - P.roulis.y * tl.y, P.roulis.y * tl.x + P.roulis.x * tl.y) + float2(0.0, hy);
    P.tete = P.racine + s * float3(tl.x, tl.y, P.teteL.z);

    // la boite englobante (monde)
    float zAvant = min(min(zFace - 50.0 * s, min(cD.z, cG.z) - 75.0 * s), P.racine.z + s * (min(P.coude.z, P.coudeG.z) - 12.0));
    float zArriere = P.racine.z + s * max(max(45.0, max(P.coude.z, P.coudeG.z) + 12.0), max(P.genou.z, P.cheville.z) + 34.0);
    float xMax = min(CH_DEMI_L + 4.0, s * (max(max(max(P.poignet.x, P.poignetG.x), max(P.coude.x, P.coudeG.x)), P.genou.x) + 85.0));
    // Reculer la pose entière, mains et yeux compris. Dans une alcôve
    // courte la créature se ramasse en conservant toutes ses proportions.
    float place = max(loge.y-loge.x,1.f);
    float facteur = min(1.f,place/max(zArriere-zAvant,1.f));
    float avant = clamp(zAvant,loge.x,max(loge.x,loge.y-facteur*(zArriere-zAvant)));
    float3 pied = float3(0.f,-CH_DEMI_H,zAvant);
    float3 appui = float3(0.f,-CH_DEMI_H,avant);
    P.racine = appui + (P.racine-pied)*facteur;
    P.tete = appui + (P.tete-pied)*facteur;
    P.echelle *= facteur;
    zArriere = avant + facteur*(zArriere-zAvant);
    P.boiteMin = float3(-xMax, -CH_DEMI_H - 2.0, avant);
    P.boiteMax = float3(xMax, min(CH_DEMI_H + 2.0, -CH_DEMI_H + s * (max(P.teteL.y + 150.0, max(P.coude.y, P.coudeG.y) + 15.0))), zArriere);
    return P;
}

static ChoseEnveloppe chose_enveloppe(const thread ChosePose& P) {
    ChoseEnveloppe E;
    float s = P.echelle, g = P.gueule, hy = P.hanche;
    float3 H = float3(0.0, hy, 0.0);

    // l'enveloppe : des capsules larges autour de chaque morceau
    E.a[0] = float4(P.tete + s * (12.0 * P.teteY + 2.0 * P.teteZ), 39.5 * s);
    E.b[0] = float4(P.tete + s * ((-31.0 - 36.0 * g) * P.teteY - 8.0 * P.teteZ), 39.5 * s);
    for (int i = 0; i < 2; i++) {
        float cote = i == 0 ? 1.0 : -1.0;
        float3 co = i == 0 ? P.coude : P.coudeG, po = i == 0 ? P.poignet : P.poignetG;
        float3 ge = i == 0 ? P.genou : P.genouG, ch = i == 0 ? P.cheville : P.chevilleG;
        float3 mn = i == 0 ? P.mainN : P.mainNG, mf = i == 0 ? P.mainF : P.mainFG;
        float3 cc = P.tete + s * (cote * (15.0 + 21.0 * P.cornes) * P.teteX + (30.0 + 43.0 * P.cornes) * P.teteY);
        E.a[1 + i] = float4(cc, (50.0 * P.cornes + 10.0) * s);
        E.b[1 + i] = E.a[1 + i];
        float3 ep = ch_monde(P, P.epaule, cote), cw = ch_monde(P, co, cote), pw = ch_monde(P, po, cote);
        E.a[3 + i] = float4(ep, 21.0 * s);   E.b[3 + i] = float4(cw, 21.0 * s);
        E.a[5 + i] = float4(cw, 16.5 * s);   E.b[5 + i] = float4(pw, 16.5 * s);
        float3 mw = ch_monde(P, po + mn * 2.0 + mf * 38.0, cote);
        E.a[7 + i] = float4(mw, 64.0 * s);   E.b[7 + i] = E.a[7 + i];
        float2 nn = float2(P.roulis.x * cote * mn.x - P.roulis.y * mn.y, P.roulis.y * cote * mn.x + P.roulis.x * mn.y);
        E.n[i] = float3(nn.x, nn.y, mn.z);
        float3 hw = ch_monde(P, float3(21.0, hy - 4.0, 0.0), cote), gw = ch_monde(P, ge, cote);
        float3 sw = ch_monde(P, float3(ch.x + 2.5, 3.0, ch.z - 21.0), cote);
        E.a[9 + i] = float4(hw, 23.0 * s);   E.b[9 + i] = float4(gw, 23.0 * s);
        E.a[11 + i] = float4(gw, 22.0 * s);  E.b[11 + i] = float4(sw, 22.0 * s);
    }
    E.a[13] = float4(ch_monde(P, H, 1.0), 76.0 * s);
    E.b[13] = float4(ch_monde(P, P.cou, 1.0), 76.0 * s);
    E.a[14] = float4(ch_monde(P, P.epaule, 1.0), 25.0 * s);
    E.b[14] = float4(ch_monde(P, P.epaule, -1.0), 25.0 * s);
    return E;
}

// Le rayon touche-t-il l'enveloppe ? Rend l'intervalle [t0, t1] a parcourir (t0 = 0 si on part de dedans).
static bool ch_enveloppe(const thread ChoseEnveloppe& E, float echelle, float3 ro, float3 rd, thread float& t0, thread float& t1) {
    t0 = 1e9;
    t1 = -1.0;
    for (int i = 0; i < 15; i++) {
        float3 pa = E.a[i].xyz, pb = E.b[i].xyz;
        float r = E.a[i].w;
        float3 ba = pb - pa, oa = ro - pa, ob = ro - pb;
        float baba = dot(ba, ba), bard = dot(ba, rd), baoa = dot(ba, oa), rdoa = dot(rd, oa), oaoa = dot(oa, oa);
        float a = baba - bard * bard;
        float e = -1.0, x = -1.0;                              // entree, sortie
        if (a < 1e-4 * max(baba, 1.0)) {                       // une boule, ou un rayon dans l'axe : les deux bouts
            float h1 = rdoa * rdoa - (oaoa - r * r);
            float b2 = dot(rd, ob), h2 = b2 * b2 - (dot(ob, ob) - r * r);
            if (h1 > 0.0) { float q = sqrt(h1); e = -rdoa - q; x = -rdoa + q; }
            if (h2 > 0.0) { float q = sqrt(h2); e = h1 > 0.0 ? min(e, -b2 - q) : -b2 - q; x = max(x, -b2 + q); }
            if (h1 <= 0.0 && h2 <= 0.0) continue;
        } else {
            float b = baba * rdoa - baoa * bard;
            float c = baba * oaoa - baoa * baoa - r * r * baba;
            float h = b * b - a * c;
            if (h < 0.0) continue;
            float q = sqrt(h);
            float te = (-b - q) / a, tx = (-b + q) / a;
            float ye = baoa + te * bard, yx = baoa + tx * bard;
            if (ye > 0.0 && ye < baba) {
                e = te;
            } else {
                float3 oc = ye <= 0.0 ? oa : ob;
                float b2 = dot(rd, oc), h2 = b2 * b2 - (dot(oc, oc) - r * r);
                if (h2 <= 0.0) continue;
                e = -b2 - sqrt(h2);
            }
            if (yx > 0.0 && yx < baba) {
                x = tx;
            } else {
                float3 oc = yx <= 0.0 ? oa : ob;
                float b2 = dot(rd, oc), h2 = b2 * b2 - (dot(oc, oc) - r * r);
                if (h2 <= 0.0) continue;
                x = -b2 + sqrt(h2);
            }
        }
        if (i == 7 || i == 8) {                                // les mains : une tranche de 32 cm d'epaisseur
            float3 nm = E.n[i - 7];
            float dn = dot(rd, nm), on = dot(oa, nm), ep = 16.0 * echelle;
            if (abs(dn) > 1e-5) {
                float ta = (-ep - on) / dn, tb = (ep - on) / dn;
                e = max(e, min(ta, tb));
                x = min(x, max(ta, tb));
            } else if (abs(on) > ep) continue;
        }
        if (x < 0.0 || x < e) continue;
        t0 = min(t0, max(e, 0.0));
        t1 = max(t1, x);
    }
    return t1 >= 0.0;
}

// ---------------------------------------------------------------- la tete
// h : repere de la tete, x replie (>= 0), visage vers -z, en cm a l'echelle 1.
// fin = false : version legere pour les ombres (ni dents, ni orbites, ni narines).
static float ch_tete(float3 h, float g, float niveau, bool fin, thread float& mat) {
    float yT = -20.0, yB = -27.0 - 36.0 * g;
    float yc = 0.5 * (yT + yB), ry = 0.5 * (yT - yB);

    float d = ch_ellipsoide(h - float3(0, 14, 6), float3(23, 26, 29));              // crane
    d = ch_smin(d, ch_ellipsoide(h - float3(0, -10, -10), float3(20.5, 27, 21)), 6.0); // face, longue
    float sac = ch_ellipsoide(h - float3(0, yc, 3), float3(18.5, ry + 9.0, 26));      // peau tendue de la gueule
    float mach = ch_ellipsoide(h - float3(0, yB - 4.0, -11), float3(18, 10, 19));     // machoire
    mach = ch_smin(mach, length(h - float3(18.5, yB + 7.0, 3.0)) - 6.5, 6.0);          // angle de la machoire
    float joue = ch_capsule(h, float3(17.5, -8, -4), float3(17, yB - 2.0, -7), 4.6);
    d = ch_smin(d, ch_smin(ch_smin(sac, mach, 6.0), joue, 6.0), 8.0);
    float3 hc = h - float3(0, yc, -14);
    float cav = ch_ellipsoide(hc, float3(16.2, ry + 1.0, 30));                        // la cavite
    mat = 0.0;
    if (!fin) return ch_smax(d, -cav, 2.0);

    d = ch_smin(d, ch_capsule(h, float3(2.5, 7.5, -27.0), float3(20, 17.5, -16), 5.0), 4.0); // arcade, en V
    d = ch_smin(d, length(h - float3(18.5, -5, -14)) - 7.0, 6.0);                     // pommette
    d = ch_smax(d, -(length(h - float3(10.5, 3, -27.5)) - 7.6), 3.0);                 // orbite
    if (niveau > 2.5) d = ch_smax(d, -(length(h - float3(6.0, 21.0, -26.5)) - 3.6), 2.0);  // yeux en plus
    if (niveau > 3.5) d = ch_smax(d, -(length(h - float3(15.5, -12.0, -22.0)) - 3.2), 2.0);
    d = ch_smax(d, -ch_ellipsoide(h - float3(1.7, -9, -31.5), float3(2.0, 5.5, 5)), 1.5); // nez : deux fentes
    d = ch_smax(d, -ch_ellipsoide(h - float3(21.5, yc - 2.0, -13.0), float3(5.0, 0.72 * ry + 4.0, 10.0)), 5.0);  // joues creuses
    d = ch_smax(d, -cav, 2.0);
    mat = cav < 1.2 ? 4.0 : 0.0;

    float oe = length(h - float3(10.5, 3, -23)) - 3.5;                                // globe
    if (oe < d) { d = oe; mat = 5.0; }

    if (cav > 4.5) return min(d, cav - 3.9);                                          // loin de la gueule : pas de dents a calculer

    // trop de dents : trois rangs, haut et bas, qui s'enfoncent dans la gorge
    float yy = abs(hc.y);
    float bas = hc.y < 0.0 ? 1.0 : 0.0;
    float dd = 1e5;
    for (int j = 0; j < 3; j++) {
        float fj = float(j);
        float sc = 1.0 - 0.14 * fj;
        float a = 15.0 * sc, bq = (ry + 0.6) * sc;
        float pas = 2.5 * sc;
        float decal = 0.5 * bas * pas + 0.31 * fj;
        float idx = floor((h.x - decal) / pas);
        float xi = (idx + 0.5) * pas + decal;
        xi = min(xi, a - 0.3 * pas);
        float ha = ch_h1(idx * 3.1 + fj * 17.0 + bas * 41.0 + 0.5);
        float yt = bq * sqrt(max(1.0 - (xi * xi) / (a * a), 0.0));
        float z0 = -10.0 - 21.0 * sqrt(max(0.863 - (xi * xi) / (20.5 * 20.5), 0.05)) + 2.2 + 6.5 * fj;
        float paroi = (ry + 1.0) * sqrt(max(1.0 - (xi * xi) / (16.2 * 16.2) - (z0 + 14.0) * (z0 + 14.0) / (30.0 * 30.0), 0.0));
        float lon = (4.0 + 7.5 * ha * ha) * sc * (0.75 + 0.4 * g);
        float3 base = float3(xi, max(yt, paroi) + 1.9, z0);
        float3 bout = float3(xi * 0.96, yt - lon, z0 + (ha - 0.5) * 2.0 - 0.6 * fj);
        float3 pa = float3(h.x, yy, h.z) - base, ba = bout - base;                  // un croc : epais a la racine, en aiguille au bout
        float u = saturate(dot(pa, ba) / dot(ba, ba));
        float v = 1.0 - u;
        dd = min(dd, length(pa - ba * u) - (1.25 * v * sqrt(v) + 0.03));
    }
    if (dd < d) { d = dd; mat = 2.0; }

    // des filets de bave et de chair tendus entre les machoires
    if (g > 0.15) {
        float fil = 1e5;
        for (int j = 0; j < 2; j++) {
            float3 a = j == 0 ? float3(4.6, yT - 1.0, -25.5) : float3(11.6, yT - 3.0, -21.0);
            float3 b = j == 0 ? float3(6.4, yB + 3.0, -24.0) : float3(10.2, yB + 5.0, -22.5);
            float3 pa = h - a, ba = b - a;
            float u = saturate(dot(pa, ba) / dot(ba, ba));
            float w = 2.0 * u - 1.0;
            fil = min(fil, length(pa - ba * u) - (0.16 + 0.75 * w * w * w * w));
        }
        if (fil < d) mat = 4.0;
        d = ch_smin(d, fil, 0.6);
    }
    return d;
}

static float ch_cornes(float3 h, float cornes) {     // trois troncons effiles, de chaque cote
    float3 c0 = float3(15, 30, 8);
    float3 c1 = c0 + float3(25, 11, 7) * cornes;
    float3 c2 = c0 + float3(42, 40, 3) * cornes;
    float3 c3 = c0 + float3(33, 86, -16) * cornes;
    float co = ch_cone(h, c0, c1, 11.5, 9.5);
    co = ch_smin(co, ch_cone(h, c1, c2, 9.5, 6.6), 2.5);
    return ch_smin(co, ch_cone(h, c2, c3, 6.6, 0.6), 2.5);
}

// ---------------------------------------------------------------- la main
// hh : repere de la main (cote, dos, doigts), origine au poignet. Six doigts.
static float ch_main(float3 hh, thread float& mat) {
    float3 a = float3(abs(hh.x), hh.y, hh.z);
    float d = ch_ellipsoide(a - float3(0, 1.5, 9), float3(8.5, 2.3, 10.5));        // paume plate
    float griffe = 1e5;
    for (int i = 0; i < 3; i++) {
        float ang = i == 0 ? 0.16 : (i == 1 ? 0.56 : 1.08);
        float lg = i == 0 ? 1.0 : (i == 1 ? 0.9 : 0.62);
        float3 dir = float3(sin(ang), 0.0, cos(ang));
        float3 K = dir * 17.0 + float3(0, 3, 2);
        float3 M = K + dir * 27.0 * lg + float3(0, 10, 0);
        float3 T = M + dir * 25.0 * lg + float3(0, -17, 0);
        float3 C = T + dir * 11.0 + float3(0, -3.5, 0);
        float f = ch_cone(a, float3(0.25 * K.x, 2.5, 1.0), K, 2.9, 2.6);           // os de la paume
        f = min(f, length(a - K) - 3.3);
        f = ch_smin(f, ch_cone(a, K, M, 2.9, 2.4), 1.0);
        f = min(f, length(a - M) - 3.0);
        f = ch_smin(f, ch_cone(a, M, T, 2.4, 1.8), 1.0);
        d = ch_smin(d, f, 2.2);
        griffe = min(griffe, ch_cone(a, T, C, 1.8, 0.12));
    }
    mat = 0.0;
    if (griffe < d) { mat = 3.0; }
    return ch_smin(d, griffe, 0.8);
}

// ---------------------------------------------------------------- le champ
static float ch_champ(float3 pm, const thread ChosePose& P, bool fin, thread float& mat) {
    float s = P.echelle;
    float3 q = (pm - P.racine) / s;
    float2 qp = q.xy - float2(0.0, P.hanche);
    q.xy = float2(P.roulis.x * qp.x + P.roulis.y * qp.y, -P.roulis.y * qp.x + P.roulis.x * qp.y) + float2(0.0, P.hanche);
    float3 m = float3(abs(q.x), q.y, q.z);
    bool droit = q.x >= 0.0;
    float3 coude = droit ? P.coude : P.coudeG, poignet = droit ? P.poignet : P.poignetG;
    float3 genou = droit ? P.genou : P.genouG, cheville = droit ? P.cheville : P.chevilleG;
    float3 mainC = droit ? P.mainC : P.mainCG, mainN = droit ? P.mainN : P.mainNG, mainF = droit ? P.mainF : P.mainFG;

    // le buste, dans son repere (y le long de la colonne, z vers le dos)
    float3 t = m - float3(0.0, P.hanche, 0.0);
    t = float3(t.x, P.buste.x * t.y - P.buste.y * t.z, P.buste.y * t.y + P.buste.x * t.z);
    float d;
    float dbT = ch_capsule(t, float3(0, 0, 0), float3(0, 150, 0), 104.0);
    if (dbT > 14.0) {
        d = dbT;
    } else {
        d = ch_ellipsoide(t, float3(38, 20, 21));                                   // bassin
        d = ch_smin(d, length(t - float3(23, 3, -3)) - 9.5, 6.0);
        float col = ch_capsule(t, float3(0, 0, 7), float3(0, 150, 9), 7.0) - 1.3 * cos(t.y * 0.40) * saturate(t.z * 0.2);
        float ventre = ch_ellipsoide(t - float3(0, 48, 0), float3(29, 48, 19.0));    // ventre creux
        d = ch_smin(d, ch_smin(col, ventre, 5.0), 10.0);
        float cage = ch_ellipsoide(t - float3(0, 106, 0), float3(54, 54, 34));
        cage = ch_smin(cage, ch_ellipsoide(t - float3(0, 136, 24), float3(66, 34, 34)), 16.0);   // la bosse du dos
        cage -= 1.5 * cos((t.y + 0.30 * t.x) * 0.48) * smoothstep(4.0, 14.0, t.x) * smoothstep(150.0, 128.0, t.y);  // cotes
        d = ch_smin(d, cage, 9.0);
        d = ch_smax(d, -ch_ellipsoide(t - float3(0, 60, -21), float3(19, 27, 15)), 6.0);  // creux sous le sternum
        d = ch_smin(d, ch_capsule(t, float3(0, 145, -14), float3(72, 152, -3), 5.5), 5.0); // clavicule
        d = ch_smin(d, length(t - float3(76, 150, 0)) - 20.0, 12.0);                     // epaule
    }

    // bras
    float bras = ch_cone(m, P.epaule, coude, 15.5, 8.5);
    bras = min(bras, length(m - coude) - 10.8);
    bras = ch_smin(bras, ch_cone(m, coude, poignet, 10.8, 6.0), 5.0);
        d = ch_smin(d, bras, 9.0);
    // jambes
    float3 hj = float3(21.0, P.hanche - 4.0, 0.0);
    float sabot = 1e5;
    float dbJ = min(ch_capsule(m, hj, genou, 21.0), ch_capsule(m, genou, float3(cheville.x + 2.5, 3.0, cheville.z - 21.0), 21.0));
    if (dbJ > 12.0) {
        d = min(d, dbJ);
    } else {
    float jambe = ch_cone(m, hj, genou, 17.0, 9.6);
    jambe = min(jambe, length(m - genou) - 11.6);
    jambe = ch_smin(jambe, ch_cone(m, genou, cheville, 10.4, 6.2), 5.0);
    float3 pied = float3(cheville.x + 2.0, 9.0, cheville.z - 16.0);
    jambe = ch_smin(jambe, ch_cone(m, cheville, pied, 5.6, 6.0), 3.0);
    d = ch_smin(d, jambe, 6.0);
    sabot = ch_cone(m, pied, pied + float3(0.5, -6.0, -5.0), 6.6, 8.2);                // sabot fendu
    sabot = max(sabot, 1.1 - abs(m.x - pied.x - 0.3));
    sabot = max(sabot, -m.y);
    }
    // cou
    d = ch_smin(d, ch_cone(m, P.cou, P.teteL + float3(0.0, 4.0, 22.0), 16.0, 12.0), 9.0);
    mat = 0.0;
    if (sabot < d) mat = 1.0;
    d = ch_smin(d, sabot, 1.5);

    // main
    float3 v = m - poignet;
    float3 hh = float3(dot(v, mainC), dot(v, mainN), dot(v, mainF));
    float dbM = length(hh - float3(0, 2, 38)) - 62.0;
    if (dbM > 10.0) {
        d = min(d, dbM);
    } else {
        float mm;
        float dm = ch_main(hh, mm);
        if (dm < d) mat = mm;
        d = ch_smin(d, dm, 3.0);
    }

    // tete : le crane et la gueule d'un cote, les cornes de l'autre, chacun dans sa boule
    float3 vt = (pm - P.tete) / s;
    float3 h = float3(abs(dot(vt, P.teteX)), dot(vt, P.teteY), dot(vt, P.teteZ));
    float g = P.gueule;
    float dbS = ch_capsule(h, float3(0.0, 12.0, 2.0), float3(0.0, -31.0 - 36.0 * g, -8.0), 39.0);
    if (dbS > 10.0) {
        d = min(d, dbS);
    } else {
        float mh;
        float dh = ch_tete(h, g, P.niveau, fin, mh);
        if (dh < d + 1.0) mat = mh;
        d = ch_smin(d, dh, 4.0);
    }
    float dbC = length(h - float3(15.0 + 21.0 * P.cornes, 30.0 + 43.0 * P.cornes, 0.0)) - (50.0 * P.cornes + 10.0);
    if (dbC > 10.0) {
        d = min(d, dbC);
    } else {
        float co = ch_cornes(h, P.cornes);
        if (co < d) mat = 1.0;
        d = ch_smin(d, co, 2.5);
    }

    d *= s;
    return max(d, 1.0 - pm.z);     // ecrasee contre la vitre : elle ne la traverse jamais
}

static float chose_champ(float3 p, const thread ChosePose& P, thread float& mat) { return ch_champ(p, P, true, mat); }

static float chose_distance(float3 p, const thread ChosePose& P) {
    float m;
    return ch_champ(p, P, true, m);
}

static bool chose_boite(const thread ChosePose& P, float3 oeil, float3 dir, thread float& t0, thread float& t1) {
    float3 inv = 1.0 / (dir + float3(dir.x == 0.0 ? 1e-6 : 0.0, dir.y == 0.0 ? 1e-6 : 0.0, dir.z == 0.0 ? 1e-6 : 0.0));
    float3 a = (P.boiteMin - oeil) * inv, b = (P.boiteMax - oeil) * inv;
    float3 lo = min(a, b), hi = max(a, b);
    t0 = max(max(lo.x, lo.y), max(lo.z, 0.0));
    t1 = min(min(hi.x, hi.y), hi.z);
    return t1 > t0;
}

// La Chose peut-elle recevoir de la lumiere ? Sinon elle est noire : inutile de la calculer,
// sauf la ou un mur eclaire se trouve derriere elle (sa silhouette).
static bool chose_eclairee(const thread ChosePose& P, float3 boule) {
    float3 v = max(max(P.boiteMin - boule, boule - P.boiteMax), float3(0.0));
    return P.boiteMin.z<3400.f || dot(v,v)<(CH_PORTEE+40.f)*(CH_PORTEE+40.f);
}

static float chose_trace(float3 oeil, float3 dir, float tMax, const thread ChosePose& P, const thread ChoseEnveloppe& E) {
    float t0, t1;
    if (!chose_boite(P, oeil, dir, t0, t1) || t0 > tMax) return -1.0;      // la boite d'abord : presque gratuit
    if (!ch_enveloppe(E, P.echelle, oeil, dir, t0, t1) || t0 > tMax) return -1.0;
    t1 = min(t1, tMax);
    float t = t0;
    for (int i = 0; i < 56 && t < t1; i++) {
        float h = chose_distance(oeil + dir * t, P);
        if (h < 0.0009 * t + 0.02) return t;
        t += h * 0.85;
    }
    return -1.0;
}

static float3 chose_normale(float3 p, const thread ChosePose& P, float t) {
    float e = max(0.10 * P.echelle, 0.0006 * t);
    float2 k = float2(1.0, -1.0);
    return normalize(k.xyy * chose_distance(p + k.xyy * e, P) + k.yyx * chose_distance(p + k.yyx * e, P) +
                     k.yxy * chose_distance(p + k.yxy * e, P) + k.xxx * chose_distance(p + k.xxx * e, P));
}

static float chose_ombre(float3 p, float3 boule, const thread ChosePose& P, const thread ChoseEnveloppe& E) {
    float3 v = boule - p;
    float l = length(v);
    if (l > CH_PORTEE + 40.0) return 1.0;                   // hors de portee : de toute facon noir
    float3 dir = v / max(l, 1e-3);
    float t0, t1;
    if (!ch_enveloppe(E, P.echelle, p, dir, t0, t1) || t0 > l) return 1.0;
    t1 = min(t1, l);
    float clair = 1.0;
    float t = max(t0, 2.0 * P.echelle);
    float m;
    for (int i = 0; i < 10 && t < t1; i++) {
        float h = ch_champ(p + dir * t, P, false, m);
        clair = min(clair, 9.0 * h / t);
        if (clair < 0.01) break;
        t += clamp(h, 2.5 * P.echelle, 90.0);
    }
    return saturate(clair);
}

// ---------------------------------------------------------------- la matiere
static float ch_relief(float3 pm, const thread ChosePose& P, float fq) {      // bosses de la peau, plis tendus autour de la gueule
    float s = P.echelle;
    float3 q = (pm - P.racine) / s;
    float3 vt = (pm - P.tete) / s;
    float3 h = float3(dot(vt, P.teteX), dot(vt, P.teteY), dot(vt, P.teteZ));
    float3 qr = float3(0.80 * q.x - 0.48 * q.y + 0.36 * q.z, 0.60 * q.x + 0.64 * q.y - 0.48 * q.z, 0.60 * q.y + 0.80 * q.z) * fq;   // de travers
    float r = 0.65 * ch_bruit(qr) + 0.35 * ch_bruit(qr * 2.6 + 7.1);
    float yc = -23.5 - 18.0 * P.gueule, ry = 3.5 + 18.0 * P.gueule;
    float2 e = float2(h.x / 16.2, (h.y - yc) / ry);
    float re = length(e);
    float pli = cos(atan2(e.y, e.x) * 30.0 + 5.0 * ch_bruit(q * 0.25));
    float masque = smoothstep(0.9, 1.08, re) * smoothstep(2.6, 1.2, re) * step(h.z, 4.0) * step(length(h - float3(0.0, yc, -8.0)), 44.0 + 20.0 * P.gueule);
    return r + 0.30 * pli * masque;
}

static ChoseMatiere chose_matiere(float3 pm, float3 n, const thread ChosePose& P) {
    ChoseMatiere M;
    float mat;
    chose_champ(pm, P, mat);
    float s = P.echelle;
    float3 q = (pm - P.racine) / s;                       // le grain tient au corps (translation, taille)
    float2 qp = q.xy - float2(0.0, P.hanche);
    q.xy = float2(P.roulis.x * qp.x + P.roulis.y * qp.y, -P.roulis.y * qp.x + P.roulis.x * qp.y) + float2(0.0, P.hanche);
    float3 poignet = q.x >= 0.0 ? P.poignet : P.poignetG, mainF = q.x >= 0.0 ? P.mainF : P.mainFG;
    float3 vt = (pm - P.tete) / s;
    float3 h = float3(dot(vt, P.teteX), dot(vt, P.teteY), dot(vt, P.teteZ));
    float sang = smoothstep(1.4, 2.4, P.niveau);

    // creux : deux sondes le long de la normale
    float c1 = chose_distance(pm + n * 2.5 * s, P) / (2.5 * s);
    float mc;
    float c2 = ch_champ(pm + n * 9.0 * s, P, false, mc) / (9.0 * s);
    M.creux = saturate(0.25 + 0.75 * min(c1, 0.5 * c1 + 0.5 * c2));

    // grain : bosses du bruit, par differences
    float fq = mat < 0.5 ? 0.30 : 0.6;
    float3 e = float3(0.5 * s, 0.0, 0.0);
    float b0 = ch_relief(pm, P, fq);
    float3 gr = float3(ch_relief(pm + e.xyy, P, fq) - b0, ch_relief(pm + e.yxy, P, fq) - b0, ch_relief(pm + e.yyx, P, fq) - b0) / 0.5;
    float force = mat < 0.5 ? 1.5 : (mat < 1.5 ? 2.2 : 0.3);
    M.normale = normalize(n - force * (gr - n * dot(gr, n)));

    if (mat < 0.5) {                                       // peau morte
        float gros = ch_fbm(q * 0.045 + 11.0);
        float fin = ch_bruit(q * 1.1);
        float3 peau = mix(float3(0.52, 0.45, 0.39), float3(0.24, 0.23, 0.26), smoothstep(0.30, 0.72, gros));
        float veine = 1.0 - abs(2.0 * ch_bruit(q * 0.13 + 3.7) - 1.0);
        peau = mix(peau, float3(0.06, 0.07, 0.12), 0.65 * smoothstep(0.90, 0.985, veine));
        peau *= 0.82 + 0.36 * fin;
        // le tour des yeux et de la gueule : meurtri, presque noir
        float3 ha = float3(abs(h.x), h.y, h.z);
        float cerne = smoothstep(17.0, 7.0, length(ha - float3(10.5, 3.0, -27.0)));
        float levre = smoothstep(9.0, 0.0, abs(length(float2(ha.x / 15.0, (h.y + 23.5 + 18.0 * P.gueule) / (5.0 + 18.0 * P.gueule))) - 1.0) * 8.0) * step(h.z, -8.0);
        peau = mix(peau, float3(0.035, 0.020, 0.022), 0.85 * max(cerne, 0.7 * levre));
        // le bout des doigts : necrose
        float3 m = float3(abs(q.x), q.y, q.z);
        float doigt = smoothstep(30.0, 75.0, dot(m - poignet, mainF)) * step(length(m - poignet), 110.0);
        peau = mix(peau, float3(0.03, 0.028, 0.03), 0.8 * doigt);
        // seul le visage est pale : le corps est un cuir noir et mouille, qu'on devine par ses reflets
        float visage = smoothstep(46.0, 24.0, length(h - float3(0.0, -6.0, -14.0)));
        peau *= mix(float3(0.15, 0.135, 0.13), float3(0.80, 0.76, 0.70), visage);
        // le sang : sombre, epais, il a coule de la gueule sur le menton, le cou et la poitrine
        float coule = ch_bruit(float3(q.x * 0.55, q.y * 0.035, q.z * 0.55 + 5.0));
        float sousGueule = saturate(1.0 - length(float2(h.x, h.z + 20.0)) / 34.0) * smoothstep(-14.0, -24.0, h.y) * smoothstep(-175.0, -60.0, h.y);
        float tache = smoothstep(0.62 - 0.45 * sousGueule, 0.70 - 0.45 * sousGueule, coule) * saturate(sousGueule * 3.0);
        float mains = smoothstep(0.35, 0.6, ch_bruit(q * 0.21 + 9.0)) * smoothstep(8.0, 40.0, dot(m - poignet, mainF)) * step(length(m - poignet), 110.0);
        tache = max(tache, 0.8 * mains) * sang;
        peau = mix(peau, float3(0.050, 0.009, 0.007), tache);
        M.albedo = peau;
        M.brillance = mix(mix(0.62, 0.30, visage), 0.75, tache);
        M.finesse = mix(mix(13.0, 18.0, visage), 60.0, tache);
        // la peau ecrasee sur la vitre blanchit
        float ecrase = smoothstep(3.0, 1.2, pm.z);
        M.albedo = mix(M.albedo, float3(0.50, 0.46, 0.40), 0.75 * ecrase);
        if (pm.z < 1.6) { M.normale = normalize(mix(M.normale, float3(0, 0, -1), 0.8)); M.creux = 1.0; }
    } else if (mat < 1.5) {                                // corne : noire a la base, os au bout
        float haut = saturate((h.y - 30.0) / (90.0 * P.cornes));
        float strie = 0.5 + 0.5 * cos(h.y * 1.7 + 3.0 * ch_bruit(q * 0.3));
        M.albedo = mix(float3(0.030, 0.026, 0.024), float3(0.30, 0.26, 0.19), haut * haut) * (0.7 + 0.3 * strie);
        M.brillance = 0.35;
        M.finesse = 40.0;
    } else if (mat < 2.5) {                                // dents : ivoire sale, racines brunes
        float sale = ch_bruit(q * 1.7);
        float3 ivoire = mix(float3(0.50, 0.44, 0.30), float3(0.26, 0.19, 0.10), smoothstep(0.35, 0.8, sale));
        float racine = ch_bruit(q * 0.9 + 2.0);
        ivoire = mix(ivoire, float3(0.07, 0.015, 0.012), sang * smoothstep(0.45, 0.75, racine));
        M.albedo = ivoire;
        M.brillance = 0.8;
        M.finesse = 90.0;
    } else if (mat < 3.5) {                                // griffes
        M.albedo = mix(float3(0.035, 0.03, 0.028), float3(0.07, 0.013, 0.011), sang * 0.7);
        M.brillance = 0.7;
        M.finesse = 80.0;
    } else if (mat < 4.5) {                                // interieur de la gueule : chair noire et mouillee
        float fond = smoothstep(-30.0, -6.0, h.z);
        M.albedo = mix(float3(0.11, 0.020, 0.018), float3(0.004, 0.0007, 0.0006), fond) * (0.6 + 0.8 * ch_bruit(q * 0.8));
        M.brillance = 0.9 * (1.0 - 0.95 * fond);
        M.finesse = 60.0;
    } else {                                               // globe de l'oeil : noir, mouille
        M.albedo = float3(0.012, 0.012, 0.010);
        M.brillance = 1.0;
        M.finesse = 200.0;
        M.normale = n;
    }
    return M;
}

static float3 chose_lumiere(float3 pm, float3 dir, ChoseMatiere M, float3 boule, float ombre) {
    float3 v = boule - pm;
    float l = length(v);
    float3 L = v / max(l, 1e-3);
    float I = enfer_lanterne(max(l - 40.0, 0.0)) * ombre;
    float3 froid = float3(0.62, 0.80, 1.0);
    float ndl = dot(M.normale, L);
    float diff = saturate((ndl + 0.18) / 1.18);
    diff *= diff * 0.5 + 0.5;
    float3 Hh = normalize(L - dir);
    float spec = pow(saturate(dot(M.normale, Hh)), M.finesse) * M.brillance * (M.finesse + 8.0) / 40.0 * saturate(ndl * 4.0 + 0.3);
    float3 chair = float3(0.20, 0.035, 0.025) * saturate(0.35 - abs(ndl)) * 0.6;   // un peu de sang sous la peau, a la limite de l'ombre
    // Le liseré et la lumière haute détachent les arcades et les
    // phalanges dans la pénombre quand la bille éclaire le premier plan.
    float bord = 1.f-saturate(dot(M.normale,-dir));
    float haut = saturate(dot(M.normale,float3(-.44f,.72f,-.53f)));
    float3 contre = float3(.14f,.22f,.33f)*haut*M.albedo
                  + float3(.12f,.023f,.013f)*bord*bord*haut;
    return M.creux * (contre + froid * I * (M.albedo * diff + M.albedo * chair + float3(spec) * 0.35));
}

// Les yeux : ils renvoient la lumiere de la boule, de tres loin, et ne s'eteignent jamais tout a fait.
static float3 chose_yeux(float3 oeil, float3 dir, float tDevant, float radParPixel, const thread ChosePose& P, float3 boule) {
    float3 somme = float3(0.0);
    float s = P.echelle;
    int n = P.niveau > 3.5 ? 6 : (P.niveau > 2.5 ? 4 : 2);
    for (int i = 0; i < n; i++) {
        float cote = (i & 1) == 0 ? 1.0 : -1.0;
        int paire = i / 2;
        float3 e = paire == 0 ? float3(10.5, 3.0, -25.4) : (paire == 1 ? float3(6.0, 21.0, -24.6) : float3(15.5, -12.0, -20.4));
        float r = (paire == 0 ? 1.9 : 0.9) * s;
        float3 C = P.tete + s * (cote * e.x * P.teteX + e.y * P.teteY + e.z * P.teteZ);
        float te = dot(C - oeil, dir);
        if (te < 1.0) continue;
        if (C.z < 1.5) continue;
        if (tDevant < te - 4.5 * s) continue;                       // cache par quelque chose
        float3 o = oeil + dir * te - C;
        float m = length(o);
        float px = te * radParPixel;
        float R = max(r, 1.3 * px);
        float disque = smoothstep(R + 0.7 * px, R - 0.7 * px, m);
        
        float lueur = 0.10 * exp(-(m * m) / (6.0 * R * R)) * smoothstep(5.0, 2.0, R / px);               // un rien de lueur autour, pour qu'on les trouve dans le noir
        if (disque + lueur <= 0.001) continue;
        float energie = max((r * r) / (R * R), 0.85);
        float3 vb = boule - C;
        float lb = length(vb);
        float recu = 1.0 / (1.0 + (lb * lb) / (2400.0 * 2400.0));      // les yeux prennent la lumiere de bien plus loin que la peau
        float retour = saturate(dot(vb / max(lb, 1e-3), -dir));
        float face = smoothstep(0.05, 0.5, dot(P.teteZ, dir));
        float force = (0.10 + 1.5 * recu * (0.25 + 0.75 * retour * retour)) * face;
        if (paire > 0) force *= 0.3 * smoothstep(0.6, 1.8, r / px);   // de loin, deux yeux seulement
        // de pres : une lueur au fond de l'oeil noir, sans bord net
        float grand = smoothstep(2.5, 7.0, R / px);
        float doux = smoothstep(1.0, 0.15, m / R);
        float profil = mix(1.0, doux * doux, grand);
        somme += float3(0.84, 1.0, 0.70) * force * energie * (disque * profil + lueur);
    }
    return somme;
}
constant float FPI = 3.14159265;

struct Fantome {
    float3 pos; float ech;       // tete (cm), echelle
    float2 rot; float forme, graine;
    float3x3 tete;               // rotation de la tete
    float net, presence, ouv, temps; // nettete, opacite generale, bouche ouverte
    float niveau, courbe;        // courbe : dos voute
    float3 coude[2], poignet[2]; // bras gauche (0) et droit (1), x en valeur absolue
    float3 md[2], mw[2], mn[2];  // main : vers les doigts, largeur, dos
    float3 bmin, bmax;           // boite locale
};
struct FantomePoint { float d, tete, corps, bras, chev, creux; };

// --- petits outils ----------------------------------------------------------
static float fH(float n) { return mc_h(int2(int(n), 37)); }
// Hachage entier : le calcul rapide de Metal casse les hachages a base de fract().
static float fH3(int3 p) { uint3 q = uint3(p) * uint3(1597334673u, 3812015801u, 2798796415u); uint n = (q.x ^ q.y ^ q.z) * 1597334673u; return float(n >> 8) * (1.0 / 16777216.0); }
static float fBruit(float3 x) {
    float3 g = floor(x), f = x - g; f = f * f * (3.0 - 2.0 * f); int3 i = int3(g); int2 u = int2(0, 1);
    return mix(mix(mix(fH3(i), fH3(i + u.yxx), f.x), mix(fH3(i + u.xyx), fH3(i + u.yyx), f.x), f.y),
               mix(mix(fH3(i + u.xxy), fH3(i + u.yxy), f.x), mix(fH3(i + u.xyy), fH3(i + u.yyy), f.x), f.y), f.z);
}
static float fMin(float a, float b, float k) { float h = max(k - abs(a - b), 0.0) / k; return min(a, b) - h * h * k * 0.25; }
static float fMax(float a, float b, float k) { return -fMin(-a, -b, k); }
static float fEll(float3 p, float3 r) { float k = length(p / r); return k * (k - 1.0) / max(length(p / (r * r)), 1e-4); }
static float fCone(float3 p, float3 a, float3 b, float ra, float rb) {
    float3 pa = p - a, ba = b - a; float h = saturate(dot(pa, ba) / dot(ba, ba));
    return length(pa - ba * h) - mix(ra, rb, h);
}
static float3 fLocal(float3 v, float2 r) { return float3(v.x * r.x - v.z * r.y, v.y, -(v.x * r.y + v.z * r.x)); }

// --- le crane : tete de noye, joues creusees, orbites vides, machoire decrochee ---
// voile = 1 : le meme visage, mais sous un tissu tendu qui s'enfonce dans les trous.
static float fCrane(float3 q, float ouv, float voile, thread float& creux) {
    float3 a = float3(abs(q.x), q.yz);
    float j = 5.5 * ouv;                                                                          // descente de la machoire
    float d = fEll(q - float3(0, 4.0, -1.8), float3(7.5, 9.4, 9.7));
    d = fMin(d, fCone(q, float3(0, -2.5, 3.0), float3(0, -11.0 - j, 4.4), 5.7, 3.0), 4.0);
    d = fMin(d, fCone(a, float3(4.9, -2.9, 6.3), float3(6.7, -1.6, 1.0), 1.15, 0.8), 2.6);       // pommettes
    d = fMin(d, fCone(a, float3(1.0, 2.0, 8.5), float3(5.8, 1.5, 5.4), 0.95, 0.8), 2.4);         // arcades
    d = voile > 0.5 ? fMin(d, fCone(q, float3(0, 2.0, 7.4), float3(0, -4.4, 8.6), 0.9, 1.7), 3.2)
                    : fMin(d, fCone(q, float3(0, 1.0, 8.6), float3(0, -3.9, 10.6), 0.65, 0.95), 1.9);  // nez
    d = fMax(d, -fEll(a - float3(6.9, -8.6, 6.4), float3(2.9, 4.8 + 0.4 * j, 4.0)), 3.2);         // joues avalees
    d = fMax(d, -fEll(a - float3(9.2, 2.6, 3.2), float3(2.2, 3.6, 3.6)), 2.6);                    // tempes
    float3 o = a - float3(3.05, -0.75, 9.3); o.y += o.x * 0.22;
    float c = fEll(o, float3(1.95, 1.60, 5.2));                                                   // orbites, taille humaine
    // Bouche : levre du haut etroite, bas large et de travers, bord dechire.
    float3 m = q - float3(0.35, -9.0 - 0.52 * j, 7.6);
    float h = 0.55 + 0.62 * j;
    float w = 1.85 - 0.12 * m.y - 0.35 * saturate(m.y / h) + 0.16 * sin(q.y * 2.7) + 0.10 * sin(q.x * 5.0 + 1.0);
    float bo = fEll(m, float3(max(w, 0.6), h, 6.4));
    if (voile > 0.5) { creux = min(c, bo); return d; }
    c = min(c, fEll(a - float3(0.62, -4.7, 10.6), float3(0.42, 0.55, 1.6)));                      // narines
    c = min(c, bo);
    d = fMax(d, -c, 0.8);
    // Dents : deux rangees courtes et inegales au bord du noir.
    float ix = clamp(round(q.x / 0.78), -3.0, 3.0), tx = q.x - ix * 0.78;
    float iz = 8.3 - 0.13 * q.x * q.x, tail = 0.72 + 0.3 * sin(ix * 7.3);
    float ha = -9.0 - 0.52 * j + h, ba = -9.0 - 0.52 * j - h;
    float de = fEll(float3(tx, q.y - ha + 0.15, q.z - iz), float3(0.34, tail, 0.34));
    de = min(de, fEll(float3(tx, q.y - ba - 0.1, q.z - iz + 0.5), float3(0.33, tail * 0.8, 0.34)));
    // Filets de peau tendus d'une levre a l'autre.
    float fx = 0.95 * sin(q.y * 0.33 + 1.0);
    float fi = max(length(float2(q.x + 1.0 - 0.35 * fx, q.z - 8.7)), 0.0) - 0.13 - 0.05 * (q.y - ba) * 0.3;
    fi = min(fi, length(float2(q.x - 1.35 + 0.3 * fx, q.z - 8.5)) - 0.10);
    fi = max(fi, max(q.y - ha - 0.6, ba - 0.6 - q.y));
    float x = min(de, fi);
    if (x < d) { d = x; c = 1.2; }
    creux = c;
    return d;
}

// --- la main : quatre doigts et un pouce, deux fois trop longs --------------
static float fMain(float3 h, float temps, float g) {
    float b = length(h - float3(0, -2, 15)) - 20.0;
    if (b > 5.0) return b;
    float d = fEll(h - float3(0, 0, 4.6), float3(3.5, 1.35, 5.6));
    for (int i = 0; i < 4; i++) {
        float u = float(i) - 1.5;
        float L = 10.8 - abs(u - 0.25) * 1.5;
        float c = 0.20 + 0.16 * sin(temps * 0.6 + float(i) * 1.9 + g * 3.0);
        float3 p0 = float3(u * 1.75, 0.2, 8.6 - abs(u) * 0.7);
        float3 p1 = p0 + float3(u * 0.17, 0.12 - c * 0.5, 1.0) * L;
        float3 p2 = p1 + float3(u * 0.12, -0.35 - c * 1.6, 0.86) * L * 0.62;
        float3 p3 = p2 + float3(u * 0.04, -0.75 - c * 1.7, 0.55) * L * 0.42;
        d = fMin(d, fCone(h, p0, p1, 0.92, 0.55), 0.9);
        d = fMin(d, length(h - p1) - 0.86, 0.6);
        d = fMin(d, fCone(h, p1, p2, 0.58, 0.46), 0.3);
        d = fMin(d, length(h - p2) - 0.66, 0.5);
        d = fMin(d, fCone(h, p2, p3, 0.5, 0.10), 0.3);
    }
    float3 t1 = float3(5.2, -1.6, 8.5), t2 = float3(6.0, -3.6, 14.0);
    d = fMin(d, fCone(h, float3(2.2, -0.2, 2.6), t1, 1.1, 0.6), 1.2);
    return fMin(d, fCone(h, t1, t2, 0.62, 0.12), 0.4);
}

// --- le linceul entier, en repere local (tete en 0, avant = +z, unite = cm / echelle)
__attribute__((noinline)) static FantomePoint fChamp(float3 q, thread const Fantome& f) {
    FantomePoint r;
    float bas = saturate((-q.y - 16.0) / 130.0);
    // Le tissu traine derriere et ondule.
    float3 c = q;
    c.z += 0.0021 * max(-q.y - 22.0, 0.0) * max(-q.y - 22.0, 0.0) + f.courbe * 13.0 * smoothstep(-2.0, -30.0, q.y);
    c.x += bas * 7.0 * sin(q.y * 0.035 + f.temps * 0.55 + f.graine);
    // Enveloppe : loin de la surface, une distance grossiere suffit (dix fois moins chere).
    int s = q.x < 0.0 ? 0 : 1;
    float3 a = float3(abs(q.x), q.yz), ep = float3(15.5, -31.0, -f.courbe * 11.0), co = f.coude[s], po = f.poignet[s];
    float gros = max(length(c.xz) - 17.5 - 0.15 * max(-q.y - 20.0, 0.0) - f.courbe * 3.0, q.y - 20.0) * 0.85;
    gros = min(gros, fCone(a, co, po + f.md[s] * 22.0, 6.5, 13.0));
    gros = min(gros, f.courbe > 0.5 ? length(a - float3(24.0, -42.0, -2.0)) - 27.0 : fCone(a, ep, co, 7.0, 9.0) - 6.0);
    if (gros > 4.0) { r.d = gros; r.tete = r.corps = r.bras = r.chev = r.creux = 99.0; return r; }
    // Tete
    float3 t = f.tete * q;
    r.creux = 9.0;
    float crane = length(t - float3(0, -3, 0)) - 17.0;
    if (crane < 4.0) crane = fCrane(t, f.ouv, f.forme < 0.5 ? 1.0 : 0.0, r.creux);
    // Corps : epaules tombantes, taille creuse, bas qui s'evase et se dechire.
    float y = q.y, y1 = sin(y * 0.034 + f.graine * 2.0), y2 = sin(y * 0.061 + 2.0 + f.temps * 0.3);
    float ra = 4.6 + 12.9 * smoothstep(-15.0, -33.0, y) - 5.5 * smoothstep(-36.0, -70.0, y) + 19.0 * smoothstep(-60.0, -150.0, y);
    float2 rc = float2(ra, ra * mix(0.62, 0.88, bas));
    float2 e = c.xz / rc; float k = length(e);
    float corps = max(k * (k - 1.0) / max(length(e / rc), 1e-3), y + 13.0);
    // Plis tombants : dos ronds, creux etroits. Les coordonnees reduites les font s'ouvrir en eventail.
    float p1 = abs(sin(e.x * 3.7 + e.y * 1.9 + 0.9 * y1 + 0.5 * y2 + f.graine));
    float p2 = abs(sin(e.x * 8.3 - e.y * 4.1 + 1.5 * y1 - 0.7 * y2));
    float p3 = abs(sin(e.x * 17.0 + e.y * 11.0 + 2.2 * y2 + p1 * 1.5));
    float pli = (p1 * 2.4 + p2 * 1.1 + p3 * 0.45) * min(k, 1.5) - 1.6;
    corps -= pli * mix(0.42, 1.7, smoothstep(-34.0, -120.0, y));
    if (f.forme > 0.5 && f.forme < 1.5) {                                                    // cotes sous le tissu mouille
        float cote = smoothstep(-31.0, -38.0, y) * smoothstep(-74.0, -62.0, y);
        corps -= cote * 0.42 * sin(y * 1.05 + c.z * 0.30 + abs(c.x) * 0.16 + 0.6 * sin(y * 0.21)) * saturate(c.z * 0.3);
    }
    // Coiffe : voile (0), cheveux mouilles (1), capuche (2)
    float chev;
    float3 v = t; v.y = t.y;
    float ev = mix(0.42, 1.0, smoothstep(9.0, -15.0, y));   // la coiffe s'evase vers les epaules
    if (f.forme < 0.5) {            // voile tendu sur le crane, qui retombe d'un seul pan
        chev = fEll(v - float3(0, 1.6, -3.8), float3(8.5, 12.6, 9.8));
        float2 rv = float2(13.0, 9.6) * ev, z = (c.xz + float2(0, 1.0)) / rv; float kz = length(z);
        float rob = kz * (kz - 1.0) / max(length(z / rv), 1e-3);
        float pv = abs(sin(z.x * 4.6 + z.y * 2.2 + 1.1 * y1 + 0.8)) * 1.5 + abs(sin(z.x * 10.5 - z.y * 5.0 + 1.6 * y2)) * 0.7 - 1.1;
        rob -= pv * 0.75 * smoothstep(8.0, -12.0, y);
        chev = fMin(chev, max(max(rob + 5.0 * smoothstep(2.0, 6.0, c.z) * smoothstep(-22.0, -8.0, y), y - 8.0), -36.0 - y), 8.0);
    } else if (f.forme < 1.5) {     // cheveux : meches fines jusqu'a la poitrine
        chev = fEll(v - float3(0, 3.2, -2.6), float3(8.6, 10.8, 10.0));
        // Les meches tombent droit, meme si la tete est cassee.
        float3 g = float3(mix(v.x, q.x, smoothstep(2.0, -26.0, q.y)), v.y, mix(v.z, q.z, smoothstep(2.0, -26.0, q.y)));
        float dv = smoothstep(-16.0, -36.0, q.y);
        float2 rh = float2(9.6 + 3.0 * dv, 8.8 + 4.6 * dv);
        float tom = max(max((mix(length((v.xz + float2(0.0, 1.0)) / rh), length((q.xz + float2(0.0, 1.0)) / rh), smoothstep(2.0, -26.0, q.y)) - 1.0) * rh.y, v.y - 3.0), -72.0 - q.y);
        tom += 6.5 * smoothstep(-30.0, -70.0, q.y + 10.0 * sin(q.x * 0.8 + 1.0) + 5.0 * sin(q.x * 2.3));
        chev = fMin(chev, tom, 4.0);
        float wv = sin(q.y * 0.13 + f.graine) * 1.1 + 0.6 * sin(q.y * 0.31 + q.x * 0.2);
        chev = fMax(chev, -fEll(v - float3(1.7 + 0.3 * wv, -13.0, 11.0), float3(4.9 , 21.0, 10.2)), 1.0);
        float me = 1.0 - abs(sin(g.x * 0.62 + g.z * 0.35 + wv)), mf = 1.0 - abs(sin(g.x * 1.9 + g.z * 1.1 - wv * 1.7));
        chev -= 1.1 * me * me + 0.50 * mf + 0.22 * sin(g.x * 5.0 + g.z * 3.0 + wv * 3.0);
    } else {                        // capuche profonde, le visage au fond
        chev = fEll(v - float3(0, 2.6, -1.0), float3(11.0, 15.0, 14.2));
        float2 rv = float2(16.0, 12.0) * ev, z = (c.xz + float2(0, 2.0)) / rv; float kz = length(z);
        float rob = kz * (kz - 1.0) / max(length(z / rv), 1e-3);
        rob -= (abs(sin(z.x * 4.2 + z.y * 2.0 + 1.2 * y1)) * 1.6 + abs(sin(z.x * 9.7 - z.y * 5.0 + 1.5 * y2)) * 0.8 - 1.2) * 0.9;
        chev = fMin(chev, max(max(rob, y - 8.0), -38.0 - y), 9.0);
        chev = fMax(chev, -fEll(v - float3(0.6, -6.5, 14.0), float3(7.0 + 0.6 * sin(v.y * 0.5), 14.0, 15.0)), 1.4);
        chev -= (abs(sin(v.x * 0.42 + v.z * 0.30 + 0.6)) * 0.8 + abs(sin(v.z * 0.7 - v.y * 0.12)) * 0.5 - 0.6) * smoothstep(-16.0, 0.0, v.y);
    }
    chev = max(chev, 0.4 - r.creux); corps = max(corps, 0.4 - r.creux);   // rien ne bouche les orbites
    // Bras decharnes et manches qui pendent
    float av = fCone(a, co, po, 1.55, 1.15);
    av = fMin(av, length(a - co) - 1.9, 1.2);
    float3 h = a - po;
    float mains = fMain(float3(dot(h, f.mw[s]), dot(h, f.mn[s]), dot(h, f.md[s])), f.temps, f.graine + float(s));
    r.bras = fMin(av, mains, 1.4);
    float3 b = a - ep, d2 = co - ep; float u = saturate(dot(b, d2) / dot(d2, d2));
    float3 m = b - d2 * u; float pend = (f.forme > 1.5 ? 74.0 : 16.0) * u * (1.16 - u) + u * (3.0 * sin(q.x * 1.1 + f.graine) + 2.2 * sin(q.x * 2.7)); m.y = m.y > 0.0 ? m.y : min(m.y + pend, 0.0);
    float manche = length(m) - mix(4.2, 2.1, u) - pli * 0.30;
    if (f.forme < 1.5) manche = fMin(manche, fCone(a, co, mix(co, po, 0.72), 2.3, 3.9) - 0.35 * sin(a.x * 1.7 + a.z * 1.3 + a.y * 0.3), 2.0);
    r.corps = fMin(corps, manche, 6.0);
    r.tete = crane; r.chev = chev;
    float tissu = fMin(r.corps, chev, f.forme > 0.5 && f.forme < 1.5 ? 0.8 : 5.0);
    r.d = min(f.forme < 0.5 ? fMax(fMin(tissu, crane, 4.0), -(r.creux + 0.2), 2.4) : min(tissu, crane), r.bras);
    return r;
}

// Squelette vu a contre-jour : epaisseur d'os autour d'un point local.
static float fOs(float3 q, thread const Fantome& f) {
    float3 c = q; c.z += 0.0021 * max(-q.y - 22.0, 0.0) * max(-q.y - 22.0, 0.0) + f.courbe * 13.0 * smoothstep(-2.0, -30.0, q.y);
    c.x += saturate((-q.y - 16.0) / 130.0) * 7.0 * sin(q.y * 0.035 + f.temps * 0.55 + f.graine);
    float col = smoothstep(2.4, 1.0, length(c.xz + float2(0, 4.0))) * smoothstep(-100.0, -90.0, q.y) * (0.65 + 0.35 * sin(q.y * 1.7));
    float cage = abs(length(c.xz / float2(10.5, 6.6)) - 1.0) * 6.6;
    float rib = smoothstep(1.7, 0.5, cage) * smoothstep(-0.1, 0.9, sin(q.y * 1.05 + c.z * 0.30 + abs(c.x) * 0.16 + 0.6 * sin(q.y * 0.21))) * smoothstep(-31.0, -34.0, q.y) * smoothstep(-70.0, -62.0, q.y);
    return max(col, rib * 0.9);
}

// ============================================================================
static Fantome fantomePreparer(float graine, float3 pos, float cap, float tete, float3 boule, float temps, float niveau) {
    Fantome f;
    f.graine = graine; f.forme = graine - 3.0 * floor(graine / 3.0); f.forme = floor(f.forme + 0.01);
    f.temps = temps + 40.0 * fH(graine); f.niveau = niveau;
    f.ech = 2.55 + 0.25 * fH(graine + 9.0);
    f.pos = pos; f.rot = float2(cos(cap), sin(cap));
    // Net pres de la boule, fumee ailleurs. La distance se mesure au buste.
    float d = length(boule - pos + float3(0, 70, 0));
    f.net = smoothstep(760.0, 230.0, d) * smoothstep(0.3, 2.6, niveau);
    f.presence = smoothstep(0.0, 1.2, niveau) * mix(0.42, 1.0, f.net) * smoothstep(-390.0, -215.0, pos.z);   // se dissout avant l'oeil
    bool v0 = f.forme < 0.5, v1 = !v0 && f.forme < 1.5;
    f.ouv = (v0 ? 0.55 : v1 ? 0.8 : 0.35) + 0.22 * sin(f.temps * 0.37) + 0.10 * max(niveau - 3.0, 0.0);
    f.courbe = v0 ? 0.0 : v1 ? 0.0 : 1.0;
    // Tete : lacet, hochement, inclinaison (nuque brisee pour la Pendue).
    float ro = (v0 ? 0.10 : v1 ? 0.62 : -0.16) + 0.05 * sin(f.temps * 0.5);
    float ho = (v0 ? 0.10 : v1 ? 0.12 : 0.24) + 0.05 * sin(f.temps * 0.31 + 1.0);
    float cy = cos(tete), sy = sin(tete), cr = cos(ro), sr = sin(ro), ch = cos(ho), sh = sin(ho);
    float3x3 Y = float3x3(float3(cy, 0, sy), float3(0, 1, 0), float3(-sy, 0, cy));
    float3x3 R = float3x3(float3(cr, sr, 0), float3(-sr, cr, 0), float3(0, 0, 1));
    float3x3 X = float3x3(float3(1, 0, 0), float3(0, ch, sh), float3(0, -sh, ch));
    f.tete = X * R * Y;
    for (int i = 0; i < 2; i++) {
        float s = i == 0 ? -1.0 : 1.0, o = sin(f.temps * 0.43 + s * 1.3) ;
        float3 d1, n1;
        if (v0) {        // mains tendues vers le joueur
            f.coude[i] = float3(23.0, -52.0 + 2.0 * o, 10.0);
            f.poignet[i] = float3(16.0 + 2.0 * s, -39.0 + 3.0 * o + 5.0 * s, 33.0);
            d1 = float3(0.10, 0.30 , 0.75); n1 = float3(0.0, 1.0, 0.1);
        } else if (v1) { // bras morts, mains sous les genoux
            f.coude[i] = float3(20.5, -62.0, 1.0 + 2.0 * o);
            f.poignet[i] = float3(23.5 + s, -92.0 + 2.0 * s, 9.0 + 3.0 * o);
            d1 = float3(0.05, -1.0, 0.12); n1 = float3(0.35, 0.1, 1.0);
        } else {         // bras ouverts, griffes levees
            f.coude[i] = float3(36.0, -35.0 + 3.0 * s + 2.0 * o, 6.0);
            f.poignet[i] = float3(43.0 + 2.0 * s, -8.0 + 5.0 * s + 3.0 * o, 20.0);
            d1 = float3(0.10, 1.0, 0.25); n1 = float3(-0.1, 0.35, -1.0);
        }
        f.md[i] = normalize(d1);
        f.mw[i] = normalize(cross(n1, f.md[i])); if (f.mw[i].x > 0.0) f.mw[i] = -f.mw[i];
        f.mn[i] = normalize(cross(f.md[i], f.mw[i])); if (dot(f.mn[i], n1) < 0.0) f.mn[i] = -f.mn[i];
    }
    float bx = v0 ? 34.0 : v1 ? 34.0 : 56.0;
    f.bmin = float3(-bx, -152.0, -52.0); f.bmax = float3(bx, v0 || v1 ? 20.0 : 32.0, v0 ? 64.0 : v1 ? 24.0 : 36.0);
    return f;
}

// Silhouette simple, pour l'ombre portee seulement.
static float fSilhouette(float3 q, thread const Fantome& f) {
    float x = max(-q.y - 22.0, 0.0); float3 c = q; c.z += 0.0021 * x * x + f.courbe * 13.0 * smoothstep(-2.0, -30.0, q.y);
    int s = q.x < 0.0 ? 0 : 1; float3 a = float3(abs(q.x), q.yz), po = f.poignet[s];
    float d = max(length(c.xz) - 12.0 - 0.12 * x + 4.0 * smoothstep(-26.0, -14.0, q.y), q.y + 14.0) * 0.9;
    d = min(d, length(q - float3(0, -2, -2)) - 13.0);
    d = min(d, fCone(a, float3(15.5, -31.0, 0), f.coude[s], 5.0, 4.0));
    d = min(d, fCone(a, f.coude[s], po, 2.2, 1.8));
    float3 h = a - po; float2 m = float2(dot(h, f.mw[s]), dot(h, f.md[s])); float w = saturate(m.y / 26.0);
    float e = max(abs(fract(m.x / (2.2 + 4.0 * w) + 0.5) - 0.5) * (2.2 + 4.0 * w) - 0.9 * (1.0 - 0.6 * w), abs(m.x) - 4.2 - 7.0 * w);  // doigts ecartes
    return min(d, max(max(m.y > 8.0 ? e : abs(m.x) - 4.0, abs(dot(h, f.mn[s])) - 3.0), max(-m.y, m.y - 26.0)));
}

static float4 fantomeRayon(float3 oeil, float3 dir, float tmax, thread const Fantome& f, float3 boule, float3 lumiere, thread float& tt) {
    tt = 1e9;
    if (f.presence < 0.01) return 0.0;
    float3 o = fLocal((oeil - f.pos) / f.ech, f.rot), d = fLocal(dir, f.rot);
    float3 inv = 1.0 / (d + select(float3(-1e-5), float3(1e-5), d >= 0.0));
    float3 a = (f.bmin - o) * inv, b = (f.bmax - o) * inv, mi = min(a, b), ma = max(a, b);
    float t = max(max(mi.x, mi.y), max(mi.z, 8.0 / f.ech)), t1 = min(min(ma.x, ma.y), min(ma.z, tmax / f.ech));
    if (t >= t1) return 0.0;
    // Bord flou loin de la boule, net pres d'elle : on garde le point le plus proche.
    float flou = max(mix(4.5, 0.30, f.net), t * 0.0011), best = 1e9, tb = t, avant = 0.0, pas = 0.0, seuil = max(0.10, 0.10 * flou);
    int nmax = f.net > 0.05 ? 32 : 20;
    for (int i = 0; i < nmax && t < t1; i++) {
        FantomePoint z = fChamp(o + d * t, f); float h = z.d;
        if (z.creux > 90.0) { pas = 0.0; t += h * 0.95; continue; }                          // enveloppe : on saute
        float y = pas > 0.0 ? (pas * pas + h * h - avant * avant) / (2.0 * pas) : 0.0, ap = h, ta = t;
        if (y > 0.0 && y < pas) { ap = sqrt(max(h * h - y * y, 0.0)); ta = t - y; }
        if (h < seuil) { best = h; tb = t; break; }
        if (ap < best) { best = ap; tb = ta; }
        avant = h; pas = max(h * 0.85, 0.22); t += pas;
    }
    float couv = 1.0 - smoothstep(seuil, flou + seuil, best);
    float3 q = o + d * tb;
    float3 L = fLocal((boule - f.pos) / f.ech, f.rot) - q; float dl = length(L); L /= dl;
    float cm = dl * f.ech;
    float att = 0.62 * smoothstep(800.0, 180.0, cm) / (0.62 + cm * cm / 30000.0);   // plafonne : jamais blanc au contact
    float n1 = fBruit(float3(q.x * 0.35, q.y * 0.045 + f.temps * 0.05, q.z * 0.35) + f.graine * 7.0);
    float eff = 1.0 - smoothstep(62.0, 138.0, -q.y + 46.0 * (n1 - 0.5));
    float3 ax = o + d * (-dot(o.xz, d.xz) / max(dot(d.xz, d.xz), 1e-4));
    float nf = fBruit(float3(ax.x * 0.16 + 1.5 * sin(ax.y * 0.05 + f.temps * 0.3), ax.y * 0.035 - f.temps * 0.12, f.graine * 5.0));
    // Fumee froide qui se detache du tissu : elle adoucit la silhouette.
    float fu = saturate(1.0 - max(best, 0.0) / 5.5);
    float fum = fu * fu * smoothstep(0.35, 0.85, nf) * (1.0 - smoothstep(90.0, 146.0, -ax.y)) * 0.34 * f.presence;
    float3 cf = float3(0.0035, 0.0048, 0.0052) + 0.10 * lumiere * att * float3(0.30, 0.34, 0.34);
    tt = tb * f.ech;
    if (couv < 0.004) return fum < 0.004 ? 0.0 : float4(cf * fum, fum);
    FantomePoint m = fChamp(q, f);
    float e = mix(2.0, 0.16, f.net);
    float2 k = float2(1, -1);
    float3 n = normalize(k.xyy * fChamp(q + k.xyy * e, f).d + k.yyx * fChamp(q + k.yyx * e, f).d +
                         k.yxy * fChamp(q + k.yxy * e, f).d + k.xxx * fChamp(q + k.xxx * e, f).d + 1e-6);
    // Quelle matiere ? La Voilee n'a pas de peau au visage : c'est du tissu tendu.
    bool voilee = f.forme < 0.5, noyee = !voilee && f.forme < 1.5;
    float main = smoothstep(0.35, 0.0, m.bras - m.d), visage = smoothstep(0.35, 0.0, m.tete - m.d) * (1.0 - main);
    float peau = max(main, voilee ? 0.0 : visage);
    float poil = noyee ? smoothstep(0.3, 0.0, m.chev - m.d) * (1.0 - peau) : 0.0;
    float tissu = (1.0 - peau) * (1.0 - poil);
    float trou = (1.0 - main) * (1.0 - smoothstep(voilee ? -1.6 : 0.0, voilee ? 1.5 : 0.8, m.creux));
    // Grain : trame du tissu, peau fripee, veines.
    float3 th = f.tete * q;
    float n2 = fBruit(q * float3(1.9, 0.6, 1.9)), n3 = fBruit(q * 0.13 + 11.0), n4 = fBruit(q * 2.3 + 5.0);
    float n5 = fBruit(q * 0.55 + float3(n3 * 3.0));
    n = normalize(n + f.net * (float3(n2, n4, n5) - 0.5) * (0.14 + 0.30 * visage * peau));
    float face = saturate(-dot(n, d)), bord = 1.0 - face;
    float veine = peau * smoothstep(0.09, 0.0, abs(n5 - 0.5)) * 0.30 * (1.0 - main);
    float usure = 0.62 * n3 + 0.12 * n5 + 0.32 * n1;
    float3 alb = mix(float3(0.215, 0.235, 0.225), float3(0.085, 0.082, 0.064), smoothstep(0.40, 0.80, usure) * 0.75);
    alb *= 0.62 + 0.76 * fBruit(float3(q.x * 6.0, q.y * 0.40, q.z * 6.0));                    // fils
    alb *= mix(1.0, mix(0.42, 1.45, bord), tissu);                                          // tissu mince : sombre de face, clair de biais
    alb *= mix(1.0, 0.35, smoothstep(-50.0, -120.0, q.y));                                   // ourlet noirci
    alb = mix(alb, mix(float3(0.27, 0.272, 0.235), float3(0.095, 0.082, 0.074), smoothstep(0.4, 0.8, n5 * 0.6 + n4 * 0.35)) * (0.7 + 0.4 * n2), peau);
    alb *= 1.0 - veine;
    alb = mix(alb, float3(0.0022, 0.0020, 0.0020), poil);
    // Doigts necroses : noirs vers le bout.
    int sd = q.x < 0.0 ? 0 : 1; float bout = dot(float3(abs(q.x), q.yz) - f.poignet[sd], f.md[sd]);
    alb *= 1.0 - 0.28 * main;
    alb *= 1.0 - 0.80 * main * smoothstep(9.0, 27.0, bout + 5.0 * n5);
    // Cernes et coulures epaisses, presque noires.
    float cerne = smoothstep(3.2, 0.2, m.creux) * (1.0 - main) * smoothstep(1.6, 0.4, m.tete - m.d);
    alb *= 1.0 - (voilee ? 0.80 : 0.62) * cerne;
    float col = smoothstep(0.46, 0.66, fBruit(float3(th.x * 0.85 + 0.5 * n1 + 0.09 * th.y + 0.5 * sin(th.y * 0.4), th.y * 0.07, 3.0 + f.graine)));
    float zone = smoothstep(7.5, 2.5, abs(th.x)) * smoothstep(0.5, -3.0, th.y) * smoothstep(-62.0, -10.0, th.y) * smoothstep(-2.0, 2.0, th.z);
    float sang = saturate(col * zone * 1.2 + 0.5 * cerne * (0.4 + n5)) * smoothstep(1.6, 3.2, f.niveau) * (1.0 - 0.8 * poil) * (1.0 - main);
    alb = mix(alb, float3(0.0200, 0.0026, 0.0020), sang);
    // Lumiere de la boule : dure sur la peau, douce sur le tissu.
    float ao = saturate(0.15 + 0.85 * fChamp(q + n * 3.6, f).d / 3.6);
    float omb = saturate(0.08 + fChamp(q + n * 0.5 + L * 5.0, f).d / 2.8);
    float nl = dot(n, L), en = mix(0.05, 0.22, tissu);
    float dif = saturate((nl + en) / (1.0 + en)) * omb * ao;
    // Contre-jour : le tissu s'allume, les os font ombre.
    float der = saturate(dot(L, d));
    float trans = (tissu + 0.55 * poil * bord) * (0.22 * saturate(-nl) + 1.15 * der * der * der * der * mix(0.30, 1.0, face));
    float os = 0.0;
    if (tissu * att > 0.004 && q.y < -24.0) {
        for (int i = 1; i <= 6; i++) os += fOs(q + d * (float(i) * 3.6 - 1.5), f);
        os = saturate(os * 0.5);
    }
    trans *= (1.0 - 0.70 * os) * (0.35 + 0.95 * n1) * (0.6 + 0.6 * n2);
    float3 hv = normalize(L - d);
    float hh = saturate(dot(n, hv)), h2 = hh * hh, h8 = h2 * h2 * h2 * h2;
    float spec = (h8 * 0.02 * tissu + h8 * h8 * h8 * (0.16 * peau * (0.4 + n4) + 0.55 * sang)) * omb;
    if (poil > 0.0) {                                                                          // cheveux mouilles : reflet le long des meches
        float b1 = fBruit(float3(q.x * 7.0 + 1.5 * sin(q.y * 0.13), q.y * 0.16, q.z * 7.0)), b2 = fBruit(float3(q.x * 2.2, q.y * 0.12, q.z * 2.2));
        float3 T = normalize(float3(0.10 * sin(q.y * 0.17), -1.0, 0.5 * (b2 - 0.5)) + 0.35 * n); float st = dot(T, hv);
        spec += poil * pow(max(1.0 - st * st, 0.0), 28.0) * smoothstep(0.45, 0.95, b1) * (0.2 + 0.8 * b2) * 0.13 * omb * saturate(nl + 0.4);
    }
    float3 c = (alb * (dif * 1.9 + trans * 1.6) + spec * 0.55 + float3(0.050, 0.050, 0.041) * os * (1.0 - der) * (0.3 + 0.7 * saturate(nl + 0.3))) * lumiere * att;
    // Lueur propre : un reste de froid sur les bords.
    c += float3(0.0040, 0.0060, 0.0066) * (0.25 + 1.8 * bord * bord) * ao * (1.0 - 0.8 * poil) * (0.4 + n1);
    c *= 1.0 - (voilee ? 0.93 : 0.995) * trou;
    // Opacite : tissu use, troue, plus dense sur les plis vus de biais.
    float voile = mix(0.80, 0.34, smoothstep(-22.0, -80.0, q.y));
    voile = saturate(voile + 0.55 * bord * bord + 0.30 * os + 0.25 * (n2 - 0.5));
    voile *= 1.0 - smoothstep(0.62, 0.74, n5 + 0.25 * smoothstep(-40.0, -110.0, q.y) * n1) * smoothstep(-26.0, -60.0, q.y) * 0.85;
    float al = mix(voile, 0.98, max(peau, poil)) * eff;
    al *= mix(smoothstep(0.15, 0.75, n1 + 0.35 * bord), 1.0, max(f.net, peau * 0.8));
    al *= couv * f.presence;
    return float4(c * al + cf * fum * (1.0 - al), al + fum * (1.0 - al));
}

static float2 fantomeGivre(float2 xy, thread const Fantome& f, float temps) {
    float3 q = fLocal((float3(xy, 0) - f.pos) / f.ech, f.rot);
    if (any(q < f.bmin - 12.0) || any(q > f.bmax + 12.0)) return 0.0;
    float d = fChamp(q, f).d * f.ech * smoothstep(-160.0, -120.0, q.y) + 60.0 * smoothstep(-90.0, -135.0, q.y);
    // Fougeres de givre : elles partent du contact et s'eteignent a une main de distance.
    float g = fBruit(float3(xy * 0.045, 2.0)), h = 1.0 - abs(2.0 * fBruit(float3(xy * 0.11 + 3.0 * g, 5.0)) - 1.0), l = 1.0 - abs(2.0 * fBruit(float3(xy * 0.33 + 2.0 * h, 8.0)) - 1.0);
    float w = fSilhouette(q, f) * f.ech + 60.0 * smoothstep(-90.0, -135.0, q.y), a = max(w, 0.0) / (14.0 + 40.0 * g * h);
    float givre = saturate(1.0 - a) * saturate(0.15 + 1.1 * h * l * l + 0.6 * (1.0 - 3.0 * a)) * smoothstep(-6.0, 0.0, w);
    return float2(givre, smoothstep(2.2, 0.3, abs(d))) * f.presence;
}
constant float G_YLAC = -5600.0;                       // surface du lac de sang
constant float G_ZMUR = 37500.0;                       // mur du fond, celui de la fente
constant float3 G_TRONE = float3(0.0, -4950.0, 35700.0);   // base du siege du colosse
constant float3 G_CHAUD = float3(1.0, 0.40, 0.19);     // lumiere de la fente sur les matieres
constant float3 G_ROUILLE = float3(0.55, 0.135, 0.07); // la meme, dans la brume
constant float3 G_PALE = float3(0.42, 0.58, 0.62);     // rai froid de la voute
constant float3 G_AUBE = float3(0.135, 0.160, 0.185);  // brume de l'atterrissage

// ------------------------------------------------------------------ outils
static float g_ss(float a, float b, float x) {                // marche lisse, bornes dans n'importe quel ordre
    float t = saturate((x - a) / (b - a));
    return t * t * (3.0 - 2.0 * t);
}
static float g_h11(float n) { return fract(sin(n * 127.1 + 1.7) * 43758.5453); }
static float2 g_h22(float2 p) {
    float3 p3 = fract(p.xyx * float3(0.1031, 0.1030, 0.0973));
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.xx + p3.yz) * p3.zy);
}
static float g_bruit(float3 x) {
    float3 i = floor(x), f = x - i;
    f = f * f * (3.0 - 2.0 * f);
    float n = dot(i, float3(1.0, 57.0, 113.0));
    float4 a = fract(sin(float4(n, n + 1.0, n + 57.0, n + 58.0)) * 43758.5453);
    float4 b = fract(sin(float4(n + 113.0, n + 114.0, n + 170.0, n + 171.0)) * 43758.5453);
    float2 m0 = mix(a.xz, a.yw, f.x), m1 = mix(b.xz, b.yw, f.x);
    return mix(mix(m0.x, m0.y, f.y), mix(m1.x, m1.y, f.y), f.z);
}
static float g_fbm(float3 p) {
    float s = 0.5 * g_bruit(p);
    s += 0.25 * g_bruit(p * 2.03 + float3(17.0, 31.0, 7.0));
    s += 0.125 * g_bruit(p * 4.11 + float3(5.0, 3.0, 41.0));
    return s * 1.143;
}
static float g_smin(float a, float b, float k) {
    float h = max(k - abs(a - b), 0.0) / k;
    return min(a, b) - h * h * k * 0.25;
}
static float g_capsule(float3 p, float3 a, float3 b, float ra, float rb) {
    float3 pa = p - a, ba = b - a;
    float h = saturate(dot(pa, ba) / dot(ba, ba));
    return length(pa - ba * h) - mix(ra, rb, h);
}
static float g_boite(float3 p, float3 c, float3 demi, float rond) {
    float3 b = abs(p - c) - demi;
    return length(max(b, 0.0)) + min(max(b.x, max(b.y, b.z)), 0.0) - rond;
}

// ------------------------------------------------------------------ chemin
static float3 gouffre_chemin(float z) {
    float x = sin(z * 0.0011 + 0.5), y = -0.30 * z;
    if (z < 7000.0) return float3(140.0 * x, y, z);
    float t = saturate((z - 7000.0) / 12000.0);
    y = -2100.0 - 3180.0 * (1.0 - pow(1.0 - t, 1.6));
    return float3(x * mix(140.0, 420.0, g_ss(7000.0, 12000.0, z)) * g_ss(33000.0, 25000.0, z), y, z);
}


static void gouffre_camera(float u, float temps, thread float3& oeil, thread float3x3& base) {
    float s = mix(u, u * u * (3.0 - 2.0 * u), 0.7);
    float z = -900.0 + 32700.0 * s;
    oeil = gouffre_chemin(z);
    float cav = g_ss(6000.0, 9500.0, z);
    float3 cible = gouffre_chemin(z + mix(700.0, 3000.0, cav));
    cible.y += 1050.0 * cav * g_ss(20000.0, 11000.0, z);
    // Garder le trône entier dans le champ et laisser le regard se poser avant le choix.
    float plateau = g_ss(0.675, 0.80, u);
    float3 oeilFin = float3(0.0, -3040.0, 28400.0 + 300.0 * g_ss(0.80, 0.96, u));
    float3 cibleFin = G_TRONE + float3(0.0, 2420.0, 0.0);
    oeil = mix(oeil, oeilFin, plateau);
    cible = mix(cible, cibleFin, g_ss(0.52, 0.82, u));
    float3 f = normalize(cible - oeil);
    float roul = (0.17 * cos(z * 0.0011 + 0.5) + 0.03 * sin(temps * 0.45)) * (1.0 - plateau);
    float3 h0 = float3(sin(roul), cos(roul), 0.0);
    float3 r = normalize(cross(h0, f));
    base = float3x3(r, cross(f, r), f);
}

// ------------------------------------------------------------------ decor
static float g_gorge_rayon(float z) {
    float f = g_ss(6200.0, 7700.0, z);
    return 330.0 + 520.0 * g_ss(-150.0, -800.0, z) + 1500.0 * f * f;
}
static float g_gorge_plis(float ang, float z) { return 0.5 + 0.5 * sin(ang * 13.0 + 2.5 * sin(z * 0.006)); }
static float g_gorge_anneau(float ang, float z) { return 0.5 + 0.5 * cos((z + 45.0 * sin(ang * 3.0)) * 0.0209); }

static float2 g_section(float z) {                            // demi-largeur et hauteur de la voute
    float e = g_ss(15000.0, 19500.0, z);
    return float2(mix(3000.0, 5200.0, e), mix(4700.0, 3900.0, e) + 3400.0 * g_ss(28500.0, 35000.0, z));
}
static float g_voute(float3 p) {
    float2 wh = g_section(p.z);
    float2 el = float2(p.x / wh.x, (p.y - (G_YLAC - 300.0)) / wh.y);
    float s = (1.0 - length(el)) * min(wh.x, wh.y);
    s -= 110.0 * sin(p.x * 0.0031 + 1.3) * sin(p.z * 0.0027 + 0.4) + 60.0 * sin(p.y * 0.0053 + p.z * 0.0041);
    return s;
}
static float g_sol(float2 xz) {
    float h = G_YLAC + mix(420.0, -600.0, g_ss(14000.0, 18500.0, xz.y));
    h += 70.0 * sin(xz.x * 0.011 + 2.0 * sin(xz.y * 0.004)) * sin(xz.y * 0.009);
    float2 di = xz - float2(0.0, 35900.0);
    h += 1350.0 * exp(-dot(di, di) / (1500.0 * 1500.0));
    return h;
}

static float g_dents(float3 p, float r, float ang, float dcur) {   // rangs de crocs en crochet, tournes vers le fond
    float d = 1e5;
    for (int k = 0; k < 5; k++) {
        float fk = float(k);
        float z0 = -360.0 + 210.0 * fk, n = 10.0 + 3.0 * fk, lon = 340.0 - 50.0 * fk;
        float R0 = g_gorge_rayon(z0) - 30.0;
        if (k == 4) {                                    // au-dela : un anneau de petites dents tous les deux cartilages
            float kz = max(floor(p.z / 601.2 + 0.5), 1.0);
            z0 = kz * 601.2; n = 17.0; lon = 150.0; R0 = 296.0; fk = kz + 4.0;
            if (z0 > 6200.0) break;
        }
        if (abs(p.z - z0 - 0.45 * lon) - 0.6 * lon - 40.0 > dcur) continue;
        float sect = 6.2831853 / n;
        float ia = floor(ang / sect + 0.5 * fk);
        float hs = g_h11(ia + 31.0 * fk), hs2 = g_h11(ia * 3.7 + 11.0 * fk + 5.0);
        float a0 = (ia + 0.5 - 0.5 * fk + 0.36 * (hs2 - 0.5)) * sect;
        float da = ang - a0;
        float L = lon * (0.40 + 0.80 * hs) * (hs2 < 0.13 ? 0.35 : 1.0);
        float rb = L * 0.085 * (0.8 + 0.4 * hs2) + 3.0;
        float3 l = float3(R0 - r * cos(da), r * sin(da), p.z - z0);
        float3 m = float3(0.45 * L, (hs2 - 0.5) * 0.25 * L, 0.35 * L);
        d = min(d, min(g_capsule(l, float3(-60.0, 0.0, 0.0), m, rb, 0.55 * rb),
                       g_capsule(l, m, float3(0.60 * L, m.y * 1.3, 0.95 * L), 0.55 * rb, 1.0)));
    }
    return d;
}

static float g_cotes(float3 p, float dcur) {
    float top = G_YLAC + 3750.0;
    float2 q = float2(abs(p.x), p.y - (G_YLAC + 200.0));
    float zz = p.z - 0.12 * q.y;
    float iz = clamp(floor(zz / 1050.0), 8.0, 15.0);
    float zl = zz - (iz + 0.5) * 1050.0;
    float a = 2550.0, b = 3550.0;
    float de = (length(q / float2(a, b)) - 1.0) * a;
    if (abs(de) - 330.0 > dcur && (q.y < 2300.0 || q.x > 1100.0)) return dcur + 1.0;
    float ep = mix(200.0, 95.0, saturate(q.y / b));
    float d = length(float2(de * 1.25, zl * 0.7)) - ep;
    float hs2 = g_h11(iz * 1.7 + (p.x > 0.0 ? 11.0 : 29.0));
    if (hs2 > 0.6) d = max(d, q.y - b * (0.3 + 0.55 * g_h11(iz + 51.0)) + 0.5 * zl);   // cote brisee, cassure en biseau
    // colonne vertebrale, epines vers le bas
    float3 v = float3(abs(p.x), p.y - top, p.z);
    if (v.y > -1100.0 && v.x < 1000.0 && p.z > 8000.0 && p.z < 17300.0) {
        float zv = clamp(v.z, 8300.0, 16900.0);
        zv = v.z - (floor(zv / 420.0) + 0.5) * 420.0;
        float3 l = float3(v.x, v.y, zv);
        float corps = (length(l * float3(1.0, 1.0, 1.3)) - 190.0) * 0.77;
        float epine = g_capsule(l, float3(0.0, -100.0, 0.0), float3(0.0, -640.0, 100.0), 75.0, 8.0);
        float trans = g_capsule(l, float3(120.0, 0.0, 0.0), float3(540.0, -130.0, 40.0), 62.0, 14.0);
        d = g_smin(d, min(min(corps, epine), trans), 60.0);
    }
    return d;
}

static float g_cranes(float3 p, float hsol) {                  // cranes de geants a demi enfouis
    float2 c = floor(p.xz / 760.0);
    float2 f = p.xz - (c + 0.5) * 760.0;
    float2 h2 = g_h22(c + 0.5);
    float bord = 380.0 - max(abs(f.x), abs(f.y)) + 30.0;
    if (h2.x + h2.y > 1.25) return bord;
    float s = 120.0 + 150.0 * h2.x;
    float3 l = float3(f.x - (h2.x - 0.5) * 90.0, p.y - hsol - s * (0.15 + 0.45 * h2.y), f.y - (h2.y - 0.5) * 90.0);
    if (length(l) - 1.6 * s > bord) return bord;
    float ya = h2.y * 6.2831853, pa = 0.25 + 0.9 * h2.x;
    float cy = cos(ya), sy = sin(ya), cp = cos(pa), sp = sin(pa);
    l.xz = float2(cy * l.x - sy * l.z, sy * l.x + cy * l.z);
    l.yz = float2(cp * l.y - sp * l.z, sp * l.y + cp * l.z);
    l /= s;
    float cr = length(l * float3(1.0, 1.0, 0.84)) - 1.0;
    float fa = g_boite(l, float3(0.0, -0.62, 0.52), float3(0.34, 0.30, 0.26), 0.15);
    float d = g_smin(cr, fa, 0.3);
    float3 e = float3(abs(l.x) - 0.40, l.y + 0.10, l.z - 0.84);
    d = max(d, -(length(e * float3(1.0, 1.15, 1.0)) - 0.34));
    d = max(d, -(length((l - float3(0.0, -0.46, 1.02)) * float3(1.5, 1.0, 1.0)) - 0.20));
    return min(d * s * 0.85, bord);
}

// stalactites, colonnes de vertebres et formes pendues au-dessus du lac
static float2 g_pendus(float3 p, float temps, float confort, float dcur) {
    float2 per = float2(1500.0, 1700.0);
    float2 c = floor(p.xz / per + float2(0.5, 0.0));
    float2 f = p.xz - (c + float2(0.0, 0.5)) * per;
    float bord = min(per.x * 0.5 - abs(f.x), per.y * 0.5 - abs(f.y)) + 40.0;
    if (c.x == 0.0) return float2(bord, 2.0);            // le couloir de vol reste libre
    float2 h2 = g_h22(c + float2(3.1, 7.7));
    float2 ctr = (c + float2(0.0, 0.5)) * per + (h2 - 0.5) * per * float2(0.25, 0.4);
    ctr.x -= sign(c.x) * 230.0 * step(abs(c.x), 1.5);    // le premier rang se serre contre le chemin
    float3 l = float3(p.x - ctr.x, p.y, p.z - ctr.y);
    if (length(l.xz) - 520.0 > min(dcur, bord) || ctr.y < 17400.0 || ctr.y > (abs(c.x) == 1.0 ? 28400.0 : 32300.0)) return float2(bord, 2.0);
    float h3 = fract(h2.x * 7.31 + h2.y * 3.17);
    float2 wh = g_section(ctr.y);
    float kx = ctr.x / wh.x;
    float ytop = G_YLAC - 300.0 + wh.y * sqrt(max(0.03, 1.0 - kx * kx)) - 60.0;
    if (h3 < 0.22) {                                     // colonne de vertebres, du lac a la voute
        float rr = 130.0 + 60.0 * h2.x + 34.0 * pow(abs(sin(p.y * 0.0105 + h2.y * 6.0)), 0.5);
        rr += 260.0 * exp(-max(ytop - p.y, 0.0) / 500.0) + 120.0 * exp(-max(p.y - G_YLAC, 0.0) / 250.0);
        return float2(min((length(l.xz) - rr) * 0.7, bord), 3.0);
    }
    float L = 500.0 + 1100.0 * h2.y;
    float d = g_capsule(l, float3(0.0, ytop + 200.0, 0.0), float3(0.0, ytop - L, 0.0), 190.0, 6.0);
    float id = 2.0;
    if (h3 < 0.90 && confort < 0.5) {                    // une forme pendue, qui se balance a peine
        float yanc = ytop - L + 30.0;
        float yb = G_YLAC + 800.0 + 1700.0 * h2.x;
        float sw = 0.04 * sin(temps * 0.55 + h3 * 40.0);
        float3 m = l;
        m.x -= sw * (yanc - p.y);
        m.z -= 0.6 * sw * (yanc - p.y) * cos(h3 * 9.0);
        float fil = g_capsule(m, float3(0.0, yanc, 0.0), float3(0.0, yb, 0.0), 9.0, 9.0);
        float ech = 1.7 + 0.6 * h2.y;
        float3 b = float3(m.x, m.y - yb, m.z) / ech;
        float ca = cos(h3 * 20.0), sa = sin(h3 * 20.0);
        b.xz = float2(ca * b.x - sa * b.z, sa * b.x + ca * b.z);
        float corps = g_capsule(b, float3(0.0, 0.0, 0.0), float3(0.0, -175.0, 0.0), 11.0, 30.0);
        corps = g_smin(corps, (length((b - float3(0.0, -245.0, 0.0)) * float3(0.66, 0.62, 1.2)) - 39.0) * 0.62, 26.0);
        corps = g_smin(corps, length(b - float3(4.0, -336.0, 10.0)) - 24.0, 8.0);
        corps = min(corps, g_capsule(float3(abs(b.x), b.y, b.z), float3(50.0, -275.0, 0.0), float3(27.0, -455.0, 16.0), 8.5, 5.0));
        corps *= ech * 0.85;
        float df = min(fil, corps);
        if (df < d) { d = df; id = 4.0; }
    }
    return float2(min(d, bord), id);
}

// tete du colosse : coordonnees locales (face vers -z, haut +y)
static float3 g_tete_locale(float3 q, float u) {
    float tang = mix(1.42, 0.74, g_ss(0.68, 0.85, u));
    float3 w = q - float3(0.0, 2750.0, -520.0);
    float c = cos(tang), s = sin(tang);
    return float3(w.x, c * w.y - s * w.z, s * w.y + c * w.z) / 1.45;
}

static float2 g_colosse(float3 p, float u, float dcur) {
    float3 q = p - G_TRONE;
    q.x = abs(q.x);
    float db = length(q - float3(0.0, 2300.0, -100.0)) - 3700.0;
    if (db > min(dcur, 250.0)) return float2(db, 5.0);
    // trone d'os : siege, accoudoirs, eventail de cotes qui se referme au-dessus de lui
    float d = (length((q - float3(0.0, 150.0, 250.0)) / float3(1250.0, 720.0, 900.0)) - 1.0) * 720.0, id = 3.0;
    d = (d - 45.0 * sin(q.x * 0.013 + 1.0) * sin(q.y * 0.016 + q.z * 0.011)) * 0.7;
    d = min(d, dcur);
    if (60.0 - q.z < d && q.z - 1150.0 < d) {
        float2 fq = float2(q.x, q.y - 1300.0);
        float fa = atan2(fq.x, fq.y);
        float ia = clamp(floor(fa / 0.36 + 0.5), 0.0, 4.0);
        float a0 = ia * 0.36;
        float2 dirf = float2(sin(a0), cos(a0));
        float lon = 3100.0 - 430.0 * ia + 350.0 * g_h11(ia + 9.0);
        float along = dot(fq, dirf);
        float hh = saturate(along / lon);
        float2 perp = fq - dirf * clamp(along, 0.0, lon);
        float zc = 950.0 - 700.0 * hh * hh;
        d = min(d, (length(float3(perp, q.z - zc)) - mix(175.0, 10.0, hh)) * 0.8);
    }
    // corps decharne, voute, les mains pendues devant les genoux ; chaque groupe a sa boite englobante
    float corps = 1e5;
    if (g_boite(q, float3(0.0, 1750.0, -280.0), float3(800.0, 1200.0, 560.0), 0.0) < d + 110.0) {       // torse, ventre, cou
        float to = (length((q - float3(0.0, 1980.0, -330.0)) / float3(700.0, 560.0, 440.0)) - 1.0) * 440.0;
        to -= 16.0 * sin(q.y * 0.040 + 0.002 * q.x) * g_ss(1500.0, 1800.0, q.y) * g_ss(2500.0, 2250.0, q.y);   // les cotes sous la peau
        to = g_smin(to, g_capsule(q, float3(0.0, 850.0, -40.0), float3(0.0, 1650.0, -230.0), 340.0, 235.0), 140.0);
        to = g_smin(to, g_capsule(q, float3(0.0, 2380.0, -380.0), float3(0.0, 2750.0, -520.0), 200.0, 170.0), 90.0);
        corps = to;
    }
    if (g_boite(q, float3(800.0, 1480.0, -1050.0), float3(360.0, 1260.0, 930.0), 0.0) < d + 110.0) {     // epaule, bras, main, griffes
        float br = length(q - float3(660.0, 2300.0, -380.0)) - 250.0;
        br = g_smin(br, g_capsule(q, float3(680.0, 2280.0, -390.0), float3(950.0, 1480.0, -700.0), 175.0, 115.0), 60.0);
        br = g_smin(br, length(q - float3(950.0, 1480.0, -700.0)) - 150.0, 50.0);
        br = g_smin(br, g_capsule(q, float3(950.0, 1480.0, -700.0), float3(720.0, 1280.0, -1560.0), 115.0, 80.0), 50.0);
        br = g_smin(br, length(q - float3(700.0, 1230.0, -1660.0)) - 120.0, 50.0);
        for (int j = 0; j < 3; j++) {
            float fj = float(j) - 1.0;
            br = g_smin(br, g_capsule(q, float3(700.0 + fj * 85.0, 1200.0, -1720.0),
                                         float3(690.0 + fj * 150.0, 330.0 + 110.0 * fj * fj, -1800.0 - 60.0 * fj), 40.0, 3.0), 26.0);
        }
        corps = g_smin(corps, br, 110.0);
    }
    if (g_boite(q, float3(480.0, 240.0, -800.0), float3(340.0, 1120.0, 880.0), 0.0) < d + 110.0) {       // cuisse, genou, tibia dans le lac
        float ja = g_capsule(q, float3(380.0, 930.0, -100.0), float3(540.0, 1060.0, -1300.0), 270.0, 185.0);
        ja = g_smin(ja, length(q - float3(545.0, 1070.0, -1330.0)) - 235.0, 70.0);
        ja = g_smin(ja, g_capsule(q, float3(545.0, 1040.0, -1340.0), float3(580.0, -760.0, -1500.0), 170.0, 100.0), 60.0);
        corps = g_smin(corps, ja, 110.0);
    }
    if (corps < d) { d = corps; id = 5.0; }
    // tete : un crane long, des cornes en lyre
    if (length(q - float3(0.0, 2750.0, -520.0)) - 2700.0 < d) {
        float3 l = g_tete_locale(q, u);
        if ((length(l - float3(0.0, 120.0, -330.0)) - 680.0) * 1.45 < d) {
            float cr = (length((l - float3(0.0, 260.0, -80.0)) / float3(300.0, 300.0, 370.0)) - 1.0) * 300.0;
            cr = g_smin(cr, g_capsule(l, float3(0.0, 170.0, -300.0), float3(0.0, -70.0, -820.0), 205.0, 115.0), 90.0);
            cr = g_smin(cr, g_capsule(l, float3(0.0, -40.0, -230.0), float3(0.0, -230.0, -720.0), 125.0, 75.0), 40.0);
            cr = max(cr, -(length(l - float3(170.0, 235.0, -410.0)) - 108.0));
            cr = max(cr, -(length(l - float3(55.0, -15.0, -900.0)) - 42.0));
            cr *= 1.45;
            if (cr < d) { d = cr; id = 3.0; }
        }
        if (g_boite(l, float3(560.0, 980.0, -140.0), float3(500.0, 760.0, 430.0), 0.0) * 1.45 < d) {
            float co = g_capsule(l, float3(230.0, 400.0, -40.0), float3(600.0, 560.0, 60.0), 125.0, 105.0);
            co = g_smin(co, g_capsule(l, float3(600.0, 560.0, 60.0), float3(840.0, 900.0, 20.0), 105.0, 78.0), 60.0);
            co = g_smin(co, g_capsule(l, float3(840.0, 900.0, 20.0), float3(860.0, 1300.0, -200.0), 78.0, 44.0), 50.0);
            co = g_smin(co, g_capsule(l, float3(860.0, 1300.0, -200.0), float3(740.0, 1580.0, -460.0), 44.0, 5.0), 40.0);
            co *= 1.45;
            if (co < d) { d = co; id = 5.0; }
        }
    }
    return float2(d, id);
}

static float2 g_carte(float3 p, float temps, float u, float confort) {
    float d, id = 2.0;
    if (p.z < 7700.0) {                                  // la gueule et la gorge
        float3 c = gouffre_chemin(p.z);
        float2 q = p.xy - c.xy;
        float r = length(q);
        float ang = atan2(q.y, q.x);
        float R = g_gorge_rayon(p.z) + 26.0 * sin(p.z * 0.0045 - temps * 1.1);
        float an = g_gorge_anneau(ang, p.z);
        R -= 46.0 * an * an * an + 18.0 * g_gorge_plis(ang, p.z);
        float dg = min((R - r) * 0.8, 7700.0 - p.z);
        float dc = p.z - 7000.0;
        if (p.z > 6900.0) dc = min(min(dc, g_voute(p)), p.y - g_sol(p.xz)) * 0.75;
        d = max(dg, dc);
        id = dg > dc ? 0.0 : 2.0;
        if (p.z < 6500.0 && confort < 0.5) {
            float dt = g_dents(p, r, ang, d);
            if (dt < d) { d = dt; id = 1.0; }
        }
        return float2(d, id);
    }
    // la caverne, le lac, la salle du trone
    float mur = G_ZMUR - p.z + 80.0 * sin(p.x * 0.004) * sin(p.y * 0.003);
    d = min(g_voute(p), p.z - 7000.0);
    if (mur < d) { d = mur; id = 7.0; }
    // au large le fond est sous le lac ; tres haut au-dessus du sol, inutile de le calculer
    bool loin = (p.z > 19500.0 && p.z < 33000.0) || p.y - (G_YLAC + 2200.0) > d;
    float hs = loin ? G_YLAC - 450.0 : g_sol(p.xz);
    float fl = p.y - hs;
    if (fl < d) { d = fl; id = (hs > G_YLAC - 40.0 && confort < 0.5) ? 3.0 : 2.0; }
    d *= 0.75;
    if (confort < 0.5) {
        if (p.z < 17400.0) {
            float dr = g_cotes(p, d);
            if (dr < d) { d = dr; id = 3.0; }
            if (fl < 560.0 && hs > G_YLAC - 60.0) {
                float dk = g_cranes(p, hs);
                if (dk < d) { d = dk; id = 3.0; }
            }
        }
        float2 co = g_colosse(p, u, d);
        if (co.x < d) { d = co.x; id = co.y; }
    }
    if (p.z > 16500.0 && p.z < 34000.0) {
        float2 pe = g_pendus(p, temps, confort, d);
        if (pe.x < d) { d = pe.x; id = pe.y; }
    }
    return float2(d, id);
}

static float gouffre_distance(float3 p, float temps, float u, float confort) { return g_carte(p, temps, u, confort).x; }
static float gouffre_matiere_id(float3 p, float temps, float u, float confort) { return g_carte(p, temps, u, confort).y; }

// ------------------------------------------------------------------ lumiere dans la brume
// lumiere d'un point noye dans la brume, integree le long du rayon jusqu'a t (0..pi)
static float g_lueur(float3 ro, float3 rd, float t, float3 S, float r0) {
    float3 o = S - ro;
    float ts = dot(o, rd);
    float b = sqrt(max(dot(o, o) - ts * ts, 0.0) + r0 * r0);
    return (atan((t - ts) / b) + atan(ts / b)) * r0 / b;
}
static float3 g_point_fente(float3 ro, float3 rd) {            // le point de la fente le plus proche du rayon
    float2 o2 = float2(800.0, G_ZMUR - 150.0) - ro.xz;
    float ts = max(dot(o2, rd.xz) / max(dot(rd.xz, rd.xz), 1e-5), 0.0);
    return float3(800.0, clamp(ro.y + rd.y * ts, G_YLAC + 600.0, G_YLAC + 6400.0), G_ZMUR - 150.0);
}
static float g_rai(float3 ro, float3 rd, float t) {            // nappe de lumiere pale qui tombe d'une faille de la voute
    float3 nrm = float3(0.866, 0.5, 0.0);
    float aa = dot(ro - float3(-1500.0, G_YLAC + 4300.0, 0.0), nrm), bb = dot(rd, nrm);
    bb = abs(bb) < 0.002 ? 0.002 : bb;
    t = min(t, 7000.0);
    float w = 430.0;
    float I = w * 0.886 / bb * (tanh(1.2 * (aa + bb * t) / w) - tanh(1.2 * aa / w));
    float s1 = (-w - aa) / bb, s2 = (w - aa) / bb;         // milieu de la traversee de la nappe
    float3 q = ro + rd * 0.5 * (max(min(s1, s2), 0.0) + min(max(s1, s2), t));
    float fen = g_ss(8800.0, 10400.0, q.z) * g_ss(15500.0, 12800.0, q.z) * g_ss(G_YLAC + 4500.0, G_YLAC + 3400.0, q.y);
    float stries = 0.8 + 0.2 * sin(q.z * 0.0043) * sin(q.z * 0.0171 + 1.0);
    return max(I, 0.0) * fen * stries;
}

static float3 g_brume(float3 c, float3 ro, float3 rd, float t, float a, float confort) {
    float zg = g_ss(6000.0, 8600.0, ro.z);
    float froid = max(confort, a);
    float3 rouille = mix(G_ROUILLE, float3(0.42, 0.48, 0.55), froid);
    float D = mix(mix(2600.0, 15000.0, zg), 520.0, a * a * (3.0 - 2.0 * a));
    float3 fc = mix(mix(float3(0.010, 0.0016, 0.0010), float3(0.0030, 0.0042, 0.0055), zg), G_AUBE, a);
    if (confort > 0.5) fc = mix(float3(0.003, 0.0045, 0.006), G_AUBE, a);
    float T = exp(-t / D);
    // brume basse sur le lac
    float hf = 170.0;
    float ry = abs(rd.y) < 1e-3 ? 1e-3 : rd.y;
    float e0 = exp(-max(ro.y - G_YLAC, 0.0) / hf), e1 = exp(-max(ro.y + rd.y * t - G_YLAC, 0.0) / hf);
    float tau = min(abs((e0 - e1) / ry) * hf / 14000.0, 2.0) * zg;
    float Tm = exp(-tau);
    // la fente eclaire la brume ; ce qui passe devant se decoupe en noir
    float3 S = g_point_fente(ro, rd);
    float att = exp(-length(S - ro) / 40000.0);
    float halo = (0.085 * g_lueur(ro, rd, t, S, 650.0) + 0.085 * g_lueur(ro, rd, t, S, 3200.0)) * att * g_ss(4500.0, 7600.0, ro.z);
    // le fond de la gorge rougeoie
    float3 Sg = gouffre_chemin(7500.0);
    float hg = 0.045 * g_lueur(ro, rd, t, Sg, 420.0) * exp(-length(Sg - ro) / 3600.0) * (1.0 - zg) * (1.0 - a);
    float3 bc = mix(float3(0.013, 0.012, 0.014) + rouille * 0.05 * halo, G_AUBE, a);
    c = c * T * Tm + fc * (1.0 - T) + bc * (1.0 - Tm) * T;
    c += rouille * (halo * mix(1.0, 1.6, a) + hg);
    c += G_PALE * g_rai(ro, rd, t) * (1.0 - a) * 5.0e-6 * exp(-t / 30000.0);
    return c;
}

// ------------------------------------------------------------------ matiere et lumiere d'un point
static float3 g_ombrer(float3 p, float3 n, float3 rd, float id, float t, float temps, float u, float a, float confort) {
    float3 alb = float3(0.03), emis = float3(0.0);
    float spec = 0.3, brill = 40.0, bosse = 0.25, lisere = 0.05, dessous = 1.0;
    float3 fb = float3(0.03);
    float gr = g_fbm(p * 0.045), braiseSol = 0.0;
    float eteint = (1.0 - a) * (1.0 - a);
    float froid = max(confort, a);
    if (id < 0.5) {                                      // chair de la gorge
        float3 c = gouffre_chemin(p.z);
        float2 q = p.xy - c.xy;
        float ang = atan2(q.y, q.x);
        float pli = g_gorge_plis(ang, p.z), an = g_gorge_anneau(ang, p.z);
        alb = mix(float3(0.040, 0.007, 0.006), float3(0.15, 0.045, 0.035), an * an) * (0.55 + 0.45 * pli) * (0.6 + 0.8 * gr);
        spec = 1.3; brill = 170.0; bosse = 0.22; fb = float3(0.02);
        float braise = pow(1.0 - pli, 24.0) * g_ss(0.56, 0.74, g_bruit(float3(ang * 2.0, p.z * 0.0035, 3.0))) * g_ss(600.0, 2000.0, p.z);
        emis = float3(0.50, 0.060, 0.020) * 0.14 * (0.4 + 1.2 * gr) * braise * (0.85 + 0.15 * sin(temps * 2.2 - p.z * 0.002)) * eteint;
        if (confort > 0.5) { alb = float3(0.03) * (0.5 + gr); emis = float3(0.0); spec = 0.5; }
    } else if (id < 1.5) {                               // dents
        float3 c = gouffre_chemin(p.z);
        float r = length(p.xy - c.xy);
        float racine = g_ss(0.62, 0.95, r / g_gorge_rayon(p.z));
        alb = mix(float3(0.26, 0.21, 0.12), float3(0.035, 0.007, 0.005), racine) * (0.55 + 0.7 * gr);
        spec = 2.2; brill = 60.0; bosse = 0.10; fb = float3(0.08);
    } else if (id < 2.5 || id > 6.5) {                   // roche mouillee, striee de coulures
        float st = g_fbm(p * float3(0.020, 0.0035, 0.020));
        alb = float3(0.030, 0.028, 0.032) * (0.7 + 0.5 * st);
        spec = 0.16; brill = 30.0; bosse = 0.18; fb = float3(0.012, 0.003, 0.012);
        if (id > 6.5) {                                  // la grande fente
            float yy = p.y - G_YLAC;
            float cx = 800.0 + 120.0 * sin(yy * 0.0019) + 45.0 * sin(yy * 0.0077) + 70.0 * (g_bruit(float3(yy * 0.006, 7.0, 1.0)) - 0.5);
            float k = (yy - 3500.0) / 3250.0;
            float ov = saturate(1.0 - k * k);
            float larg = 150.0 * sqrt(ov) * saturate(1.9 * g_bruit(float3(yy * 0.0045, 2.0, 5.0)) - 0.25);
            float dx = abs(p.x - cx);
            // Quand la faille se referme, les deux bornes de g_ss étaient
            // nulles. Le GPU pouvait alors éclairer toute la ligne du mur.
            float coeur = (1.0 - g_ss(0.25, 1.0, dx / max(larg, 0.001))) * step(0.001, larg) * step(0.001, ov);
            float3 chaud = mix(float3(1.0, 0.50, 0.22), float3(0.62, 0.70, 0.78), froid);
            emis = chaud * (1.5 * coeur + 0.22 * exp(-dx / 260.0) * ov);
        }
    } else if (id < 3.5) {                               // os
        alb = float3(0.42, 0.355, 0.25) * (0.50 + 0.60 * gr);
        float hsol = p.y - (p.z < 19500.0 || p.z > 33000.0 ? g_sol(p.xz) : G_YLAC);
        float sang = saturate(g_ss(0.46, 0.64, g_fbm(p * 0.0057 + 3.0)) + 0.6 * g_ss(1200.0, 300.0, hsol) * g_ss(-50.0, 250.0, hsol));
        alb = mix(alb, float3(0.040, 0.007, 0.005), sang * 0.85);
        spec = 0.10 + 0.7 * sang; brill = 40.0; bosse = 0.35; fb = float3(0.04); lisere = 0.16; dessous = 2.0;
        if (p.z < 18500.0 && hsol < 30.0) {              // quelques braises entre les os du sol
            float f = g_fbm(float3(p.xz * 0.0024, 1.0));
            braiseSol = g_ss(0.52, 0.72, f) * (0.8 + 0.2 * sin(temps * 1.3 + p.x * 0.01)) * eteint;
        }
        float3 q = p - G_TRONE;                          // yeux du colosse : deux braises au fond des orbites
        if (dot(q, q) < 4200.0 * 4200.0) {
            float3 l = g_tete_locale(float3(abs(q.x), q.y, q.z), u);
            float de = length(l - float3(170.0, 235.0, -330.0));
            emis += float3(1.0, 0.24, 0.04) * 3.5 * g_ss(42.0, 8.0, de) * g_ss(0.68, 0.84, u) * eteint;
        }
    } else if (id < 4.5) {                               // linceul
        float pl = 0.5 + 0.5 * sin(p.y * 0.11 + 4.0 * gr);
        alb = float3(0.17, 0.15, 0.125) * (0.35 + 0.65 * pl) * (0.5 + gr);
        alb = mix(alb, float3(0.04, 0.007, 0.005), g_ss(0.42, 0.60, g_fbm(p * 0.009 + 11.0)));
        spec = 0.2; brill = 20.0; bosse = 0.4; fb = float3(0.05);
    } else {                                             // peau du colosse
        float cot = 0.5 + 0.5 * sin(p.y * 0.021 + 0.004 * abs(p.x - G_TRONE.x));
        alb = float3(0.036, 0.030, 0.030) * (0.5 + gr) * (0.6 + 0.4 * cot);
        spec = 0.8; brill = 30.0; bosse = 0.4; fb = float3(0.012); lisere = 0.30; dessous = 9.0;
    }
    // relief fin
    float3 pb = p * fb;
    n = normalize(n + bosse * (float3(g_bruit(pb), g_bruit(pb + 31.7), g_bruit(pb + 71.3)) - 0.5));
    // occlusion
    float ao = 1.0;
    ao = saturate(0.15 + 0.85 * g_carte(p + n * 70.0, temps, u, confort).x / 70.0);
    emis += float3(0.80, 0.17, 0.04) * 0.5 * braiseSol * saturate(1.5 * (0.8 - ao));
    float3 v = -rd;
    float zc = g_ss(7000.0, 8200.0, p.z);                // 0 gorge, 1 caverne
    float3 chaud = mix(G_CHAUD, float3(0.55, 0.62, 0.70), froid);
    float3 col = alb * float3(0.45, 0.55, 0.66) * 0.0045 * ao;
    // 1. derniere lueur froide de la boule, derriere nous : elle meurt pendant qu'on s'enfonce
    if (p.z < 5000.0) {
        float3 L = float3(-450.0, 520.0, -1250.0) - p;
        float d2 = dot(L, L);
        L *= rsqrt(d2);
        float I = (1.0 - g_ss(0.03, 0.17, u)) * 0.85 / (1.0 + d2 / (900.0 * 900.0));
        float3 h = normalize(L + v);
        float dent = step(0.5, id) * step(id, 1.5);
        col += float3(0.55, 0.72, 0.86) * I * ao * (alb * saturate(dot(n, L)) + dent * (spec * 0.22 * pow(saturate(dot(n, h)), brill) + 0.10 * pow(1.0 - saturate(dot(n, v)), 2.5)));
    }
    // 2. lueur qui monte du fond de la gorge
    if (p.z < 8200.0) {
        float3 L = gouffre_chemin(p.z + 1200.0) - p;
        float d2 = dot(L, L);
        L *= rsqrt(d2);
        float I = (1.0 - zc) * 0.30 * g_ss(-200.0, 1800.0, p.z);
        float3 h = normalize(L + v);
        col += chaud * I * ao * (alb * saturate(0.15 + 0.85 * dot(n, L)) + spec * 0.45 * pow(saturate(dot(n, h)), brill));
    }
    if (p.z > 7000.0) {
        // occlusion vers la lumiere principale : rai pale dans la caverne, fente au-dela
        float3 Lf = float3(800.0, G_YLAC + 3200.0, G_ZMUR - 250.0) - p;
        float df2 = dot(Lf, Lf);
        Lf *= rsqrt(df2);
        float3 Lp = float3(-0.5, 0.866, 0.0);
        float wp = g_ss(7800.0, 9400.0, p.z) * g_ss(17500.0, 14500.0, p.z) * (1.0 - a);
        float3 Lo = wp > 0.5 ? Lp : Lf;
        float oc = saturate(g_carte(p + n * 8.0 + Lo * 500.0, temps, u, confort).x / 240.0);
        float ocf = wp > 0.5 ? 0.6 + 0.4 * oc : oc;
        float ocp = wp > 0.5 ? oc : 1.0;
        // 3. la fente
        float I = zc * 2.2 / (1.0 + df2 / (3400.0 * 3400.0));
        float3 h = normalize(Lf + v);
        float lis = pow(1.0 - saturate(dot(n, v)), 3.0) * saturate(0.35 + 0.65 * dot(n, Lf));
        col += chaud * I * ocf * (alb * saturate(dot(n, Lf)) + spec * 0.5 * pow(saturate(dot(n, h)), brill) + lisere * lis);
        // 4. braises du sol de la caverne, par-dessous
        float hb = p.y - (G_YLAC + 420.0);
        float Ib = g_ss(7400.0, 9000.0, p.z) * g_ss(19500.0, 15500.0, p.z) * exp(-max(hb, 0.0) / 2200.0) * eteint;
        col += float3(1.0, 0.30, 0.10) * 0.020 * Ib * ao * alb * (0.55 - 0.45 * n.y);
        // 5. le rai pale
        h = normalize(Lp + v);
        col += G_PALE * 0.42 * wp * ocp * (alb * saturate(dot(n, Lp)) + spec * 0.4 * pow(saturate(dot(n, h)), brill));
        float distTrone = length(p - G_TRONE);
        if (u > 0.65f && distTrone < 7000.0f) {
            float3 Lside = normalize(float3(1.0, 0.36, -0.62));
            float side = g_ss(0.65f, 0.82f, u) * g_ss(7000.0f, 5500.0f, distTrone);
            col += float3(0.95f, 0.55f, 0.35f) * 0.24f * side * ao * (alb * saturate(dot(n, Lside)) + 0.25f * pow(saturate(dot(n, normalize(Lside + v))), 24.0f));
        }
        // 6. le lac renvoie un peu de rouge par-dessous
        float Il = g_ss(16500.0, 20000.0, p.z) * exp(-max(p.y - G_YLAC, 0.0) / 3000.0) * (0.3 + 0.7 / (1.0 + df2 / (7000.0 * 7000.0)));
        float3 lac = mix(float3(0.50, 0.075, 0.035), float3(0.20, 0.24, 0.28), froid);
        col += lac * 0.040 * dessous * Il * ao * alb * (0.6 - 0.4 * n.y);
    }
    return col + emis;
}

static float g_marcher(float3 ro, float3 rd, float tmax, int pas, float temps, float u, float confort, thread float& id) {
    float t = 4.0;
    id = -1.0;
    for (int i = 0; i < pas; i++) {
        float2 h = g_carte(ro + rd * t, temps, u, confort);
        if (h.x < 0.0028 * t + 0.4) { id = h.y; return t; }
        t += h.x;
        if (t > tmax) return tmax;
    }
    id = -2.0;                                           // a bout de pas : on rend la brume du fond, pas un mur noir
    return tmax;
}

static float3 g_normale(float3 p, float e, float temps, float u, float confort) {
    float2 k = float2(1.0, -1.0);
    return normalize(k.xyy * g_carte(p + k.xyy * e, temps, u, confort).x + k.yyx * g_carte(p + k.yyx * e, temps, u, confort).x +
                     k.yxy * g_carte(p + k.yxy * e, temps, u, confort).x + k.xxx * g_carte(p + k.xxx * e, temps, u, confort).x);
}

static float4 gouffre_couleur(float3 rayon, float u, float a, float temps, float confort) {
    float3 ro;
    float3x3 B;
    gouffre_camera(u, temps, ro, B);
    float3 rd = normalize(B * rayon);
    float tmax = 46000.0;
    bool lacPossible = false;
    if (rd.y < -1e-4 && ro.z > 6000.0) {
        float tl = (G_YLAC - ro.y) / rd.y;
        if (tl < tmax) { tmax = tl; lacPossible = true; }
    }
    float id;
    float t = g_marcher(ro, rd, tmax, 80, temps, u, confort, id);
    float3 c = float3(0.0);
    if (id > -0.5) {
        float3 p = ro + rd * t;
        float3 n = g_normale(p, max(1.2, 0.0012 * t), temps, u, confort);
        c = g_ombrer(p, n, rd, id, t, temps, u, a, confort);
    } else if (lacPossible && id > -1.5) {                            // le lac de sang : sombre, epais, il reflete
        float3 p = ro + rd * t;
        float2 w = p.xz * 0.0021;
        float3 n = normalize(float3(0.012 * sin(w.x * 1.7 + temps * 0.35 + 2.0 * sin(w.y * 0.6)) + 0.005 * sin(w.y * 5.3 - temps * 0.5),
                                    1.0,
                                    0.030 * sin(w.y * 1.3 - temps * 0.28 + 2.0 * sin(w.x * 0.8)) + 0.012 * sin(w.x * 4.7 + temps * 0.4)));
        float3 rr = reflect(rd, n);
        rr.y = abs(rr.y) + 0.002;
        rr = normalize(rr);
        float id2;
        float t2 = g_marcher(p + float3(0.0, 2.0, 0.0), rr, 30000.0, 40, temps, u, confort, id2);
        float3 cr = float3(0.0);
        if (id2 > 6.5) {                                 // dans le reflet, seule la fente est ombree : le reste se decoupe en noir
            float3 p2 = p + rr * t2;
            float3 n2 = g_normale(p2, max(1.5, 0.002 * t2), temps, u, confort);
            cr = g_ombrer(p2, n2, rr, id2, t2, temps, u, a, confort);
        }
        cr = g_brume(cr, p, rr, t2, a, confort);
        float fr = 0.06 + 0.94 * pow(1.0 - saturate(dot(-rd, n)), 5.0);
        float3 teinte = confort > 0.5 ? float3(0.75, 0.85, 0.95) : float3(0.95, 0.50, 0.42);
        float3 fond = confort > 0.5 ? float3(0.0015, 0.002, 0.0025) : float3(0.0045, 0.0005, 0.0004);
        c = cr * teinte * fr * 1.5 + fond;
    }
    c = g_brume(c, ro, rd, t, a, confort);
    float l = dot(c, float3(0.2126, 0.7152, 0.0722));
    c = mix(c, float3(l) * float3(0.92, 1.0, 1.08), 0.85 * a);   // l'atterrissage vide les couleurs
    return float4(c, t);
}


static float3 gouffre_ton(float3 c) {
    c *= 1.35;
    return 1.0 - exp(-c * (1.0 + 0.6 * c));
}

// ═════════════════════════════════════════════════════════════════════════════
// LES FONCTIONS DU JEU
// ═════════════════════════════════════════════════════════════════════════════
constant float3 ENFER_LAMPE=float3(.74f,.88f,1.f);  // la lumière de la boule : froide
constant float  ENFER_FORCE=4.1f;                   // sa force
constant float  ENFER_PORTEE=1000.f;                 // au-delà, rien n'est éclairé (cm)
constant float3 ENFER_AUBE=float3(.150f,.176f,.200f);
// Quand le joueur avance, la lanterne quitte ce qui passe tout près de l'œil, en cm : arches et plis y battaient plus de
// trois fois par seconde (ECLAIRS.md). x : là où il n'en reste que « reste » ; y : au-delà, rien ne change.
constant float2 ENFER_PRES_ARCHE=float2(700.f,1400.f),ENFER_PRES_MUR=float2(600.f,1300.f);
static float enferPres(float d,float2 pres,float reste,float allure){return 1.f-(1.f-reste)*allure*smoothstep(pres.y,pres.x,d);}

static float enferPortee(float d){return smoothstep(ENFER_PORTEE,230.f,d)/(1.f+d*d/(300.f*300.f));}
// Repère des murs : y vers le haut, z continu d'une section à l'autre.
static float3 enferM(float3 q,float2 demi,float chemin){return float3(q.x*MC_L/demi.x,-q.y*MC_H/demi.y,q.z+chemin);}
// Repère de la Chose et des fantômes : y vers le haut, la vitre en z = 0.
static float3 enferV(float3 q,constant TripU& t){return float3(q.x,-q.y,q.z-t.vitre.z);}

// La lanterne sur une matière. v : du point vers l'œil ; L : vers la boule ; d : jusqu'à sa surface.
static float3 enferEclairer(MC_Matiere m,float3 v,float3 L,float d,float force){
    const float3 n=m.normale;
    const float3 lum=ENFER_LAMPE*(force*enferPortee(d));
    const float nl=dot(n,L),dr=saturate(nl);
    // La chair laisse passer un peu de rouge à la limite de l'ombre.
    const float3 dif=mix(float3(dr),pow(float3(saturate((nl+.32f)/1.32f)),float3(1.25f,2.2f,2.5f)),m.chair*.7f);
    const float3 h=normalize(L+v);
    const float nh=saturate(dot(n,h)),nv=saturate(dot(n,v))+.05f;
    const float fr=pow(1.f-saturate(dot(v,h)),5.f);
    const float a=max(m.rugosite*m.rugosite,.02f),a2=a*a;
    float dn=nh*nh*(a2-1.f)+1.f,el=a/saturate(a+20.f/max(d,20.f));
    float sp=.04f*a2/(dn*dn*3.14f)*el*el*(1.f+6.f*fr);
    float b=.12f+.35f*m.rugosite*m.rugosite;b*=b;const float b2=b*b;
    dn=nh*nh*(b2-1.f)+1.f;el=b/saturate(b+20.f/max(d,20.f));
    sp+=m.mouille*(.035f+.6f*fr)*b2/(dn*dn*3.14f)*el*el;
    sp*=dr/max(4.f*mix(dr*nv,1.f,.35f),.1f)*3.f;
    const float creux=.10f+.90f*m.creux;
    const float bete=m.oeil*pow(saturate(dot(v,L)),8.f);    // l'œil renvoie la lanterne quand elle revient
    return lum*(m.couleur*dif*creux+sp/(1.f+.45f*sp)*creux+bete*float3(.22f,.17f,.06f));
}

// ── Les murs ─────────────────────────────────────────────────────────────────
// Ils sont dessinés par « présence », en demi-définition : la chair, trop chère sur chaque pixel d'un grand
// écran, s'y paie quatre fois moins, et l'argent gagné va dans un relief suivi pas à pas et de vraies pentes.
// La surface elle-même ne rend que du noir (la nuit), plus un gris d'aube quand la lanterne est éteinte.
// Rend la lumière à AJOUTER au couloir sous ce pixel.
static float3 enferMur(TripVue v,float n,float feu,float3 q,float3 pente,constant TripU& t){
    const float2 dehors=abs(q.xy)-v.demi;
    const bool coque=max(dehors.x,dehors.y)>-5.f;
    const float3 boule=enferM(t.boule.xyz,v.demi,t.chemin),oeil=enferM(v.oeil,v.demi,t.chemin);
    float3 m=enferM(coque?float3(clamp(q.xy,-v.demi,v.demi),q.z):q,v.demi,t.chemin);
    const float dc=distance(m,boule);
    if(dc>ENFER_PORTEE-40.f)return float3(0.f);
    if(!coque)for(int i=0;i<int(t.choc.w);++i) // un obstacle a sa propre matière (Murs.metal)
        if(all(abs(q-t.solides[i][0].xyz)<t.solides[i][1].xyz))return float3(0.f);
    const float3 V=normalize(oeil-m);
    MC_Lieu l;
    if(coque)l=mc_lieu(m,dehors.x>dehors.y?(q.x<0.f?0:1):(q.y<0.f?3:2));
    else{
        float3 f=float3(0.f,0.f,-1.f);
        if(abs(q.z-t.cloison[0].z)>4.f&&abs(q.z-t.cloison[1].z)>4.f){
            f=float3(pente.x,-pente.y,pente.z);
            const float3 g=abs(f);
            f=g.z>max(g.x,g.y)?float3(0,0,1):g.x>g.y?float3(1,0,0):float3(0,1,0);
            f*=dot(f,V)<0.f?-1.f:1.f;
        }
        l=mc_lieu_face(m,f);
    }
    const int paroi=l.paroi;
    const float temps=t.horloge,ci=max(dot(V,l.n),.10f);
    const float pas=v.pixel*v.distance/max(ci,.16f)*.75f;
    // Le relief glisse avec le regard : ce qui dépasse se déplace, comme un vrai volume. Un seul pas, et moins de
    // biais, où il ferait des marches ; borné aux coins du couloir.
    if(coque&&ci>.12f&&pas<7.f&&dc<640.f){
        const float3 glisse=(V-l.n*dot(V,l.n))/max(ci,.55f)*smoothstep(.12f,.50f,ci);
        m+=glisse*(clamp(mc_relief(l,n,temps,boule)*.8f,-14.f,30.f)*smoothstep(640.f,480.f,dc));
        m.xy=clamp(m.xy,-float2(MC_L,MC_H),float2(MC_L,MC_H));
        l=mc_lieu(m,paroi);
    }
    // Au niveau 4, un cercle est gravé au sol tous les vingt-huit mètres.
    const float zc=paroi==2&&n>3.f?(floor(m.z/2800.f)+.5f)*2800.f:-1.f;
    // Le point et deux voisins, pour la pente. Une boucle plutôt que trois copies : le même calcul, un nuanceur
    // bien plus court.
    const float e=max(.7f,.8f*pas),s=paroi==0||paroi==3?-1.f:1.f;
    MC_Brut b;float2 voisins=float2(0.f);
    for(int i=2;i>=0;--i){
        MC_Lieu li=l;
        if(i==1){li.u.x+=e;li.a.x+=e;li.m+=l.tz*e;}
        else if(i==2){li.a.y+=e;li.u.y+=s*e;li.m+=l.ta*e;}
        b=mc_brut(li,mc_forme(li,n,temps,boule),n,temps,pas,zc);
        if(i==1)voisins.x=b.h;else if(i==2)voisins.y=b.h;
    }
    const float hx=voisins.x,hy=voisins.y;
    const float3 no=normalize(l.n-l.tz*clamp((hx-b.h)/e,-2.4f,2.4f)-l.ta*clamp((hy-b.h)/e,-2.4f,2.4f));
    const MC_Matiere q2=mc_teindre(l,b,no,n,temps,pas,zc);
    const float3 L=boule-(m+l.n*b.h);
    const float d=max(length(L),1.f);
    return enferEclairer(q2,V,L/d,max(d-t.boule.w,0.f),ENFER_FORCE*feu);
}

// ── 1. Couleur, 2. Matière : la surface pleine définition. ───────────────────
float3 enferCouleur(TripPoint p,float3 jeu){
    const float l=tripLum(jeu);
    // Sans lanterne (la nuit qui tombe, le retour) : le couloir n'est plus qu'une forme dans la brume.
    const float jour=(1.f-p.lanterne)*mix(.30f,1.f,saturate(p.niveau-1.f))*(p.horloge==20.f?1.f:1.f-smoothstep(3.f,4.f,p.niveau));
    float3 c=ENFER_AUBE*(jour*(.55f+.9f*saturate(l*1.6f)));
    if(p.horloge==20.f&&p.lanterne>.001f&&p.rayon>0.f){       // Confort (horloge figée) : « présence » n'y dessine pas les murs
        const float3 vers=p.boule-p.repos;const float d=length(vers);
        const float r=tripNuage(tripPlan(p)*.012f),g=tripNuage(tripPlan(p)*.055f);
        c+=ENFER_LAMPE*(ENFER_FORCE*p.lanterne*p.feu*enferPortee(max(d-p.rayon,0.f)))*(.045f+.10f*r)*(.55f+.75f*g)
           *(.35f+.65f*saturate(dot(p.normale,vers/max(d,1.f))));
    }
    return c;
}
float3 enferMatiere(TripPoint p,float3 couleur,texture2d<float> hdr){return couleur;}
// ── 3. Relief : le couloir se bombe entre les arches, comme un thorax vu du dedans, et respire. ──
float2 enferRelief(float3 repos,float2 demi,float temps,float battement){
    const float souffle=.5f+.5f*sin(temps*.55f+repos.z*.0011f);
    const float cote=.5f-.5f*cos(repos.z*(6.28318f/420.f)+.9f*sin(repos.y/demi.y*1.4f));
    const float bosse=.5f+.5f*sin(repos.z*.0083f+repos.x*.006f+1.7f*sin(repos.y*.009f+repos.z*.0027f));
    return float2(.105f,.085f)*(cote*cote*(.62f+.18f*souffle)+.30f*bosse);
}
// ── 4. Lieu : la chair reste fermée ; l'autre monde est au bout du couloir. ──
TripLieu enferLieu(TripPoint p,float k){return tripLieuFerme();}

// ── 5. Envol ─────────────────────────────────────────────────────────────────
// La gueule, à « loin » cm devant l'œil. dir : y vers le haut. Rend la couleur ; a : 1 si le rayon la touche.
static float3 enferGueule(float3 dir,float loin,float temps,float eclat,thread float& a){
    a=0.f;
    // Plus loin qu'une section de couloir : rien. Ce test évite de la chercher sur toute l'image.
    // Elle se perd dans le noir en s'éloignant de l'axe : pas de bord, et rien à chercher au-delà.
    if(dir.z<.05f)return float3(0.f);
    const float ouvre=1.f+3.f*smoothstep(1500.f,200.f,loin);
    const float noir=smoothstep(1.f,.45f,length(dir.xy/dir.z*max(loin,1.f)/(float2(760.f,560.f)*ouvre)));
    if(noir<=.002f)return float3(0.f);
    const float3 o=float3(0.f,-10.f,-loin);
    float s=max(0.f,(loin-150.f)/dir.z);
    const float fin=(loin+520.f)/dir.z;
    for(int i=0;i<40&&s<fin;++i){
        const float h=mc_gueule(o+dir*s,0.f,temps,4.f);
        if(h<.25f+.0012f*s){a=1.f;break;}
        s+=h;
    }
    if(a<.5f)return float3(0.f);
    const float3 m=o+dir*s;
    const float2 e=float2(1.f,-1.f);
    const float px=max(1.f,.0012f*s);
    const float3 n=normalize(e.xyy*mc_gueule(m+e.xyy*px,0.f,temps,4.f)+e.yyx*mc_gueule(m+e.yyx*px,0.f,temps,4.f)+
                             e.yxy*mc_gueule(m+e.yxy*px,0.f,temps,4.f)+e.xxx*mc_gueule(m+e.xxx*px,0.f,temps,4.f));
    const MC_Matiere q=mc_matiere_gueule(m,n,0.f,temps);
    // Deux lueurs froides devant elle, et le noir dedans.
    const float3 L=float3(-120.f,170.f,-330.f)-m;
    const float d=length(L);
    float3 c=enferEclairer(q,-dir,L/d,.55f*d,ENFER_FORCE*eclat);
    return c*(noir*smoothstep(330.f,20.f,m.z));
}
float3 enferEnvol(float3 regard,float envol,float retour,float temps,float battement,float mesure,float pixel){
    const float3 dir=float3(regard.x,-regard.y,regard.z);
    if(temps<=0.f)                                              // Confort : une nuit de brume, immobile
        return mix(float3(.050f,.060f,.072f),float3(.125f,.150f,.176f),
                   exp(-abs(regard.y)*4.f)*(.65f+.7f*tripNuage(regard.xy*float2(2.2f,5.f)/max(regard.z,.2f)+3.f)));
    if(retour>0.f)return ENFER_AUBE*(.62f+.15f*dir.y);
    if(envol>0.f)return float3(.0010f,.0011f,.0013f);           // le vol est dessiné par « présence », en demi-définition
    return float3(.0010f,.0011f,.0013f);                       // la gueule aussi
}

// ── 6. Acier poli, avec la lumière froide de la lanterne. ───────────────
// La sphère projette toujours la même lumière autour d'elle. Son reflet
// suit la direction de vue et le couloir, y compris derrière la vitre.
float3 enferBoule(float3 jeu,float3 n,float3 v,constant TripU& t){
    const float3 r=reflect(-v,n);
    const float bord=1.f-saturate(dot(n,v));
    const float3 froid=float3(.28f,.73f,1.f);
    const float horizon=r.y-.13f*r.x;
    const float ciel=1.f-smoothstep(-.35f,.018f,horizon);
    const float3 acier=mix(float3(.009f,.019f,.046f),float3(.082f,.16f,.245f),ciel);
    const float3 h=normalize(v+normalize(v+float3(-.95f,-1.15f,0.f)));
    const float reflet=smoothstep(.978f,.995f,dot(n,h));
    const float3 chant=froid*(bord*bord*.83f+.29f*(1.f-smoothstep(.012f,.056f,abs(horizon+.46f))));
    return jeu*float3(.88f,.95f,1.f)+acier+chant+float3(.83f,.95f,1.f)*reflet;
}

// ── 7. Ce qui rôde ───────────────────────────────────────────────────────────
// Un gardien ou une trouvaille : dessinés dans la passe du monde (rencontres/), les murs ne s'y peignent pas.
static bool enferObjet(float3 point,float2 demi,constant TripU& t){
    if(any(abs(point.xy)>demi-7.f))return false;                 // le sol et les murs restent au lieu : une dalle nue se voyait sous le gardien
    for(int i=0;i<int(t.rencontre.x);++i)if(all(abs(point-t.objets[i][0].xyz)<t.objets[i][1].xyz))return true;
    return false;
}
// Le vol : la gueule avale l'œil, puis le gouffre ; au retour, l'aube grise se lève et s'efface.
static float4 enferVol(TripVue v,constant TripU& t){
    const float3 point=v.oeil+v.regard*v.distance;
    const bool pose=t.phase<1.5f&&tripAvant(t)==3;
    float a=pose?tripQuitte(point,v.oeil.z,t):max(smoothstep(4.55f,5.f,tripNiveau(point,v.oeil.z,t,150.f).x),astralLointain(v.distance)*smoothstep(0.f,.05f,t.envol));
    if(!pose){
        a=max(a,smoothstep(.055f,.125f,t.envol));                // l'onde s'éloigne : le bout du couloir est avalé aussi
        if(t.phase>2.5f)a=1.f-smoothstep(.10f,.34f,t.retour);
    }
    // La boule, le cadre de la vitre et un objet qui vient (matière Bonus) restent devant.
    const float3 vb=t.boule.xyz-v.oeil;
    const float le=dot(vb,v.regard);
    if(t.boule.w>0.f&&le>0.f&&length(vb-v.regard*le)<t.boule.w*1.1f&&v.distance<le+t.boule.w)return float4(0.f);
    const bool surVitre=abs(point.z-t.vitre.z)<14.f&&all(abs(point.xy-t.vitre.xy)<t.vitre.w+14.f);
    if(surVitre)a*=1.f-t.baie[0].w; // elle s'efface au sommet
    else if(t.phase>1.5f&&t.phase<2.5f&&t.envol>.18f&&point.z>v.oeil.z+30.f&&point.z<t.vitre.z+2750.f&&all(abs(point.xy)<v.demi-8.f)){
        bool decor=false;
        for(int i=0;i<2;++i)if(t.cloison[i].w>-.5f&&point.z>=t.cloison[i].z-4.f&&point.z<=t.cloison[i].z+t.baie[i].z+4.f)decor=true;
        for(int i=0;i<int(t.choc.w);++i)if(all(abs(point-t.solides[i][0].xyz)<t.solides[i][1].xyz))decor=true;
        if(!decor)return float4(0.f);
    }
    if(a<=.002f)return float4(0.f);
    const float3 dir=float3(v.regard.x,-v.regard.y,v.regard.z);
    float3 c=float3(0.f);
    float touche=0.f;
    const float u=t.envol,aube=(t.phase>2.5f||pose)?saturate(t.retour/.30f):0.f;
    const float avale=smoothstep(0.f,.18f,u);
    if(u<.18f&&t.phase<2.5f&&!pose)c=enferGueule(dir,mix(2600.f,-420.f,avale),t.temps,.55f*(1.f-smoothstep(.030f,.132f,u)),touche);
    if(touche<.5f&&u>.035f)
        c=gouffre_ton(gouffre_couleur(dir,saturate((u-.035f)/.965f),aube,t.horloge,0.f).rgb)*(t.phase<2.5f&&!pose?smoothstep(.035f,.17f,u):1.f);
    // La gorge est de la chair mouillée, pas de la lave : ses reflets redeviennent froids.
    const float gorge=smoothstep(.40f,.28f,u);
    c=mix(c,tripLum(c)*float3(.92f,1.f,1.10f),.55f*gorge)*(1.f+.9f*gorge*smoothstep(.10f,.18f,u));
    if(t.phase<2.5f&&!pose)c*=1.f+1.5f*smoothstep(.13f,.24f,u)*smoothstep(.74f,.54f,u)+.35f*smoothstep(.54f,.74f,u); // le gouffre se devine, il ne se noie pas
    return float4(c*a,a);
}
static float4 enferCouloir(TripVue v,constant TripU& t,float3 pente);
// La vitre est la main du joueur : son cadre reste devant tout ce qui rôde. Une arche de côtes entre l'œil et
// elle en cachait le bord haut (niveau 4). Rend ce que ce pixel montre du cadre, 0..1 (il s'efface au sommet).
// On suit le regard jusqu'au plan de la vitre : pendant qu'il franchit une cloison, elle passe devant la vitre,
// transparente, et c'est sa profondeur à elle qui est écrite.
static float enferCadre(TripVue v,constant TripU& t){
    const float loin=(t.vitre.z-v.oeil.z)/max(v.regard.z,.05f);
    if(v.distance>loin+3.f)return 0.f;                        // le bord même du cadre : ce pixel montre le décor
    const float2 d=abs(v.oeil.xy+v.regard.xy*loin-t.vitre.xy);
    const float bord=max(d.x,d.y)-t.vitre.w;                  // le montant fait 7 cm, vers l'intérieur
    return bord<.3f&&bord>-7.3f?t.baie[0].w:0.f;
}
// Les trois bad trips : la chair (0), la messe noire (1), l'asile au datura (2). La passe du voile est préparée pour un seul.
#ifdef LIEU_ENFER1
namespace lieu_enfer1 {static float4 enfer1Couloir(TripVue v,constant TripU& t,float3 pente);static float4 enfer1Vol(TripVue v,constant TripU& t);}
#endif
#ifdef LIEU_ENFER2
namespace lieu_enfer2 {static float4 enfer2Couloir(TripVue v,constant TripU& t,float3 pente);static float4 enfer2Vol(TripVue v,constant TripU& t);}
#endif
static float4 enferCouloirDe(int varie,TripVue v,constant TripU& t,float3 pente){
#ifdef LIEU_ENFER1
    if(varie==1)return lieu_enfer1::enfer1Couloir(v,t,pente);
#endif
#ifdef LIEU_ENFER2
    if(varie==2)return lieu_enfer2::enfer2Couloir(v,t,pente);
#endif
    return enferCouloir(v,t,pente);
}
static float4 enferVolDe(int varie,TripVue v,constant TripU& t){
#ifdef LIEU_ENFER1
    if(varie==1)return lieu_enfer1::enfer1Vol(v,t);
#endif
#ifdef LIEU_ENFER2
    if(varie==2)return lieu_enfer2::enfer2Vol(v,t);
#endif
    return enferVol(v,t);
}
float4 enferPresence(TripVue v,constant TripU& t,thread float& prof){
    // Les quatre pixels du groupe doivent encore participer au calcul de la
    // normale. Après le masque de la vitre, un voisin peut être absent.
    const float3 point=v.oeil+v.regard*v.distance;
    const float3 pente=avecChair?cross(dfdx(point),dfdy(point)):float3(0.f);
    if(t.confort>.5f){                                       // Confort : la messe et l'asile sans rien qui y rôde, immobiles ; ailleurs, une brume basse
        if(!tripEnfer(t))return float4(0.f);
        const int lieu=enferFixe?kEnferVariante:tripVariante(t);
        if(avecChair&&lieu>0){                               // il se défait à la fin de l'envol, avant de partir
            const float part=(1.f-enferCadre(v,t))*(t.phase<1.5f?1.f:t.phase<2.5f?1.f-smoothstep(.80f,1.f,t.envol):0.f);
            return part>.001f?enferCouloirDe(lieu,v,t,pente)*part:float4(0.f);
        }
        const float ici=saturate(t.niveau)*(1.f-v.astral);
        const float a=ici*.10f*smoothstep(.0f,.5f,v.regard.y)*saturate(v.distance/900.f)*tripDegage(v.oeil,v.regard,t);
        return float4(float3(.030f,.038f,.046f)*a,a);
    }
    if(t.phase>1.5f&&t.phase<3.5f||tripAvant(t)==3){
        const bool enPose=t.phase<1.5f;
        // Le vol gagne le couloir avec l'onde : ce qui n'est pas encore avalé reste éclairé.
        const float4 vol=avecGouffre?enferVolDe(enferFixe?kEnferVariante:enPose?tripVarianteAvant(t):tripVariante(t),v,t):float4(0.f);
        if(!avecChair||(enPose&&!tripEnfer(t))||t.phase>2.5f||(!enPose&&t.envol>.16f)||vol.a>.995f)return vol;
        const float4 sol=enferCouloirDe(enferFixe?kEnferVariante:tripVariante(t),v,t,pente);
        return sol*((1.f-vol.a)*(1.f-enferCadre(v,t)))+vol;
    }
    if(avecChair&&(t.phase>.5f&&t.phase<1.5f||t.chose>.004f)){
        if(enferCadre(v,t)>.999f)return float4(0.f);
        return enferCouloirDe(enferFixe?kEnferVariante:tripVariante(t),v,t,pente);
    }
    return float4(0.f);
}
// Le couloir hanté : arches, Chose, fantômes, murs, gueule au loin.
static float4 enferCouloir(TripVue v,constant TripU& t,float3 pente){
    const float3 point=v.oeil+v.regard*v.distance;
    const float np=tripNiveau(point,v.oeil.z,t,150.f).x;
    const bool enPose=tripAvant(t)>0;
    if(enPose&&tripFrontPose(v.oeil.z,t)-v.oeil.z>12200.f)return float4(0.f);
    const float temps=t.horloge;
    const float3 oeil=enferV(v.oeil,t),dir=float3(v.regard.x,-v.regard.y,v.regard.z);
    const float feu=t.boule.w>0.f?t.lanterne*t.feu.x:0.f;
    float3 boule=enferV(t.boule.xyz,t);
    float tmax=v.distance;
    float3 c=float3(0.f);float opaque=0.f;
    const float tb=dot(boule-oeil,dir),rb=length(boule-oeil-dir*tb);   // la boule, vue de ce pixel
    // La boule et le cadre de la vitre : on n'y dessine pas les murs.
    const float2 cadre=abs(point.xy-t.vitre.xy);
    const bool devant=t.boule.w>0.f&&rb<t.boule.w*1.04f&&abs(v.distance-tb)<t.boule.w*1.2f||
                      abs(point.z-t.vitre.z)<12.f&&max(cadre.x,cadre.y)<t.vitre.w+10.f||enferObjet(point,v.demi,t);

    // Les arches de côtes, là où la lanterne porte (niveau 4).
    const float nb=tripNiveau(float3(0.f,0.f,t.boule.z),v.oeil.z,t,460.f).x;
    if(nb>3.02f&&feu>.002f){
        const float3 om=enferM(v.oeil,v.demi,t.chemin),bm=enferM(t.boule.xyz,v.demi,t.chemin);
        const float3 ob=om-bm;
        const float bb=dot(ob,dir),ds=bb*bb-dot(ob,ob)+760.f*760.f;
        if(ds>0.f){
            float s=max(-bb-sqrt(ds),60.f);const float s1=min(tmax+60.f,-bb+sqrt(ds));
            bool ok=false;
            for(int i=0;i<30&&s<s1;++i){
                const float h=mc_cotes(om+dir*s,nb);
                if(h<.35f+.0011f*s){ok=true;break;}
                s+=h;
            }
            if(ok){
                const float3 m=om+dir*s;const float2 e=float2(1.f,-1.f);const float px=1.3f+.0008f*s;
                const float3 n=normalize(e.xyy*mc_cotes(m+e.xyy*px,nb)+e.yyx*mc_cotes(m+e.yyx*px,nb)+
                                         e.yxy*mc_cotes(m+e.yxy*px,nb)+e.xxx*mc_cotes(m+e.xxx*px,nb));
                const float3 L=bm-m;const float d=length(L);
                c=enferEclairer(mc_matiere_os(m,n,temps),-dir,L/d,max(d-t.boule.w,0.f),ENFER_FORCE*feu);
                const float partA=enPose?1.f-tripQuitte(v.oeil+v.regard*s,v.oeil.z,t):1.f;
                opaque=smoothstep(1.02f,1.5f,rb/max(t.boule.w,1.f)+(s<tb?0.f:9.f))*partA;
                c*=opaque*enferPres(s,ENFER_PRES_ARCHE,.15f,t.choc.z);if(partA>.5f)tmax=min(tmax,s);
            }
        }
    }
    // Derrière la peau tendue du demi-tour (Murs.metal), on ne devine plus que des ombres.
    const float peau=t.rideau.y>.002f?(t.rideau.x-v.oeil.z)/max(v.regard.z,.05f):1e5f,voilee=1.f-.80f*t.rideau.y;
    // La Chose.
    if(t.chose>.004f&&t.loge.z>0.f){
        const bool rate=t.effroi>=0.f;
        // En chemin elle ne se jette sur la vitre qu'à la toute fin ; après un raté elle recule d'un trait régulier.
        const float ou=t.chose>.75f?.75f+.25f*pow(saturate((t.chose-.75f)*4.f),rate?1.f:2.2f):t.chose;
        const float3 axeChose=normalize(t.axeChose.xyz);
        const float3 origineChose=chose_repere(t.oeilChose.xyz,axeChose)+float3(0.f,0.f,t.loge.w);
        const float3 rayonChose=chose_repere(float3(v.regard.x,-v.regard.y,v.regard.z),axeChose);
        const float limiteChose=min(tmax-2.f,t.rideau.y>.9f?peau:1.e5f);
        ChosePose P=chose_pose(ou,0.f,temps,t.niveau,t.loge.xy);
        // Au raté la boule n'est plus là : une lueur froide et basse, de notre côté de la vitre, la montre.
        const float lueur=rate?smoothstep(.50f,.86f,t.effroi)*(1.f-smoothstep(1.15f,2.1f,t.effroi)):0.f;
        const float3 lampe=rate?mix(float3(-150.f,-215.f,-130.f),boule,feu):boule;
        const float force=max(feu,1.15f*lueur);
        float tc=-1.f;
        const float visible=t.loge.z*smoothstep(.01f,.06f,t.chose);
        if(force>.004f&&chose_eclairee(P,lampe)){
            const ChoseEnveloppe E=chose_enveloppe(P);
            tc=chose_trace(origineChose,rayonChose,limiteChose,P,E);
            if(tc>0.f){
                const float3 q=origineChose+rayonChose*tc;
                const float3 n=chose_normale(q,P,tc);
                const ChoseMatiere M=chose_matiere(q,n,P);
                const float om=t.chose<.80f?chose_ombre(q+n*1.2f*P.echelle,lampe,P,E):1.f;
                float a=visible*(tc>peau?voilee:1.f)*(enPose?1.f-tripQuitte(v.oeil+v.regard*tc,v.oeil.z,t):1.f);
                // La boule passe derrière elle : la chair s'ouvre et la laisse voir.
                if(t.boule.w>0.f&&tb>tc)a*=smoothstep(1.15f,1.75f,rb/t.boule.w);
                // On ne la montre jamais toute : la lumière tient au visage et aux épaules, le reste se perd.
                const float montre=mix(.16f,1.f,smoothstep(230.f,45.f,distance(q,P.tete)/P.echelle));
                const float3 k=4.2f*force*montre*chose_lumiere(q,rayonChose,M,lampe,om);
                c=c*(1.f-a)+k*a;opaque=opaque*(1.f-a)+a;
                if(a>.5f)tmax=tc;
            }
        }
        const float libre=t.boule.w>0.f?smoothstep(1.1f,1.8f,rb/t.boule.w):1.f;
        const float partY=enPose?1.f-tripQuitte(tc>0.f?v.oeil+v.regard*tc:float3(0.f,0.f,P.tete.z+t.vitre.z),v.oeil.z,t):1.f;
        c+=(P.tete.z+t.vitre.z>t.rideau.x?voilee:1.f)*chose_yeux(origineChose,rayonChose,tc>0.f?tc:limiteChose-4.5f*P.echelle,v.pixel,P,feu>.01f?boule:lampe)*visible*libre*partY*(rate?lueur+.12f:1.f)*(1.f-t.noir);
    }
    // Les fantômes : ils longent les murs, du fond jusqu'à la vitre, et ne sont nets que près de la boule.
    const float ng=tripNiveau(float3(0.f,0.f,t.vitre.z+700.f),v.oeil.z,t,460.f).x;
    if(ng>2.55f&&feu>.002f&&t.effroi<0.f){
        const float3 lum=ENFER_LAMPE*(4.4f*feu);
        const int nombre=ng>3.6f?2:1;
        for(int i=0;i<nombre;++i){
            const float u0=temps/27.f+.5f*float(i)+.13f,tour=floor(u0),u=u0-tour;
            const float graine=float(i)+tour;
            const float cote=(int(tour)+i)%2==0?1.f:-1.f;
            const float vie=smoothstep(0.f,.10f,u)*smoothstep(1.f,.90f,u)*smoothstep(2.55f,3.f,ng);
            if(vie<.01f)continue;
            const float3 pos=float3(cote*(250.f+46.f*sin(temps*.23f+graine)),86.f+22.f*sin(temps*.41f+graine*2.f),mix(1900.f,170.f,u+.018f*sin(u*18.85f)));
            // Colonne qui l'enveloppe : on ne prépare rien ailleurs.
            const float tz=(pos.z-oeil.z)/max(dir.z,.05f);
            if(abs(oeil.x+dir.x*tz-pos.x)>210.f||tz-190.f>tmax)continue;
            const Fantome f=fantomePreparer(graine,pos,-cote*.18f,0.f,boule,temps,min(ng,4.f));
            float tg;
            float4 g=fantomeRayon(oeil,dir,tmax,f,boule,lum,tg);
            g*=vie*(tg>peau?voilee:1.f)*(tg<tb?smoothstep(1.1f,3.f,rb/max(t.boule.w,1.f)):1.f)*(enPose?1.f-tripQuitte(v.oeil+v.regard*tg,v.oeil.z,t):1.f);
            c=c*(1.f-g.a)+g.rgb;opaque=opaque*(1.f-g.a)+g.a;
        }
    }
    // Les murs, puis la gueule au bout : ce qui est devant les cache.
    float pointeM=0.f;
    const float ecartM=enPose?tripEcartPose(point,v.oeil.z,v.demi,t,pointeM):1e5f;
    const float partM=enPose?smoothstep(4.f,120.f,ecartM):1.f;
    if(opaque<.98f&&!devant&&feu>.002f){
        const float k=saturate(np)*partM;
        if(k>.002f&&v.distance<6000.f)c+=enferMur(v,clamp(np,1.f,4.6f),feu,point,pente,t)*(k*(1.f-opaque)*enferPres(v.distance,ENFER_PRES_MUR,.35f,t.choc.z));
    }
    if(opaque<.98f&&np>3.f&&v.distance>3000.f){
        const float k=saturate(np-3.f)*astralLointain(v.distance)*(enPose?smoothstep(-10.f,10.f,ecartM):1.f)*(t.phase>1.5f?1.f-smoothstep(0.f,.05f,t.envol):1.f);
        float a;
        const float3 g=enferGueule(dir,2600.f,t.temps,.55f,a);
        c+=g*(k*(1.f-opaque));opaque+=(1.f-opaque)*a*k;
    }
    return float4(c,opaque);
}

// ── 8. Dernière main : le noir du raté, puis l'étalonnage de la nuit. ────────
// L'étalonnage du jeu coupe tout ce qui est sous 3 % et sature : dans le noir, un brun devient rouge vif
// et les ombres se bouchent. On calcule ici l'image voulue, puis ce qu'il faut lui donner pour l'obtenir.
static float3 enferFilm(float3 c){return (c*(2.51f*c+.03f))/(c*(2.43f*c+.59f)+.14f);}
static float3 enferEnvers(float3 f){                         // l'inverse de l'étalonnage du jeu
    // L'exposition du jeu change selon la section (de -0,20 à +0,34) sans qu'on la connaisse ici :
    // on vise le milieu, pour que le noir ne se bouche pas dans un cas et ne blanchisse pas dans l'autre.
    f=clamp((f+.0310f)/1.2f,.020f,.80f);
    const float3 A=2.43f*f-2.51f,B=.59f*f-.03f,C=.14f*f;
    float3 c=(-B-sqrt(max(B*B-4.f*A*C,0.f)))/(2.f*A);
    const float l=tripLum(c);
    return max(float3(l)+(c-l)/1.16f,0.f)*1.03f;
}
float3 enferVoile(TripVue v,float3 image,texture2d<float> vue,constant TripU& t){
    const float3 point=v.oeil+v.regard*min(v.distance,8000.f);
    const float n=t.phase>1.5f&&t.phase<2.5f?5.f:tripNiveau(point,v.oeil.z,t,150.f).x;
    const int avant=tripAvant(t);
    const float q=avant>0?tripQuitte(point,v.oeil.z,t):0.f;
    const float k=avant==3?(tripEnfer(t)?1.f:q):t.phase>2.5f&&t.phase<3.5f?1.f-smoothstep(.12f,.52f,t.retour):saturate(n)*(1.f-q);
    if(k>.001f){
        float3 f=enferFilm(max(image,0.f));
        // Les ombres tirent vers un gris-bleu froid ; le rouge ne prend jamais toute la place.
        const float l=tripLum(f);
        f=mix(f,float3(l)*float3(.90f,1.f,1.10f),.30f*smoothstep(.10f,.0f,l));
        const float trop=max(0.f,f.r-.62f*(f.r+f.g+f.b));
        f.gb+=trop*.8f;
        // Un grain fixe par pixel contre les bandes dans le noir. Les petites
        // différences d’interpolation des UV ne changent plus le tirage.
        const int2 pixel=int2(v.uv*float2(vue.get_width(),vue.get_height()));
        f+=(mc_h(pixel)-.5f)*(.004f+.010f*sqrt(l));
        image=mix(image,enferEnvers(max(f,0.f)*(1.f-saturate(t.noir))),k);
    }
    // Avant l'étalonnage inversé, le noir descend tout droit : pas de rouge qui reste quand le reste s'éteint.
    // Finition : fondu continu entre les deux lois, au lieu d'un seuil à k = 0,001. Quand un raté
    // défait le trip, k traîne longtemps près de zéro derrière le front (élargi) : le noir s'y
    // levait d'un coup, du noir au couloir clair en deux images.
    return image*(1.f-saturate(mix(t.noir,smoothstep(.9f,1.f,t.noir),saturate(k))));
}
