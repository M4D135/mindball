// Astral.metal : le niveau 0 de l'essai, hors de son corps.
//
// Le couloir du jeu garde ses matières et ses couleurs. Autour de lui : des panneaux s'en vont
// par groupes sur un ciel profond, l'air est plein de poussières qui montent, une clarté tiède
// tient le bout, des figures de verre tournent loin devant et cerclent les ouvertures, la corde
// d'argent part de lui. Puis les moments : la sortie du corps, la grande ondulation du retour,
// la pénombre, la fin le long de la corde.
//
// Ordre du fichier :
//   1. outils et teintes           4. géométrie sacrée et êtres de lumière (préfixe astF_)
//   2. ciel (préfixe astA_)        5. les neuf fonctions appelées par le jeu
//   3. corps, corde, brins (astS_)
// Les parties 2 à 4 viennent des études trips/astral/{ambiance,sortie,figures}. Elles ont y vers
// le HAUT ; le jeu a y vers le bas : astHaut() passe de l'un à l'autre. Ce que les neuf fonctions
// reçoivent et rendent est décrit dans Trip.metal. En Confort t.horloge est figée : tout est fixe,
// l'ouverture et la fin sont de simples fondus.
constant float3 AST_ARGENT=float3(.66f,.80f,1.f);
constant float3 AST_CLARTE=float3(1.f,.86f,.62f);

static float astPas(float a,float b,float x){const float u=saturate((x-a)/(b-a));return u*u*u*(u*(u*6.f-15.f)+10.f);}
static float3 astHaut(float3 p){return float3(p.x,-p.y,p.z);}
// Teinte des sept chakras, un palier tous les 90 m, puis on recommence.
static float3 astChakra(float z){
    const float3 T[7]={float3(.62f,.09f,.10f),float3(.86f,.31f,.07f),float3(.86f,.62f,.15f),float3(.16f,.62f,.28f),
                       float3(.08f,.43f,.88f),float3(.20f,.20f,.80f),float3(.52f,.19f,.86f)};
    const float u=max(z,0.f)/9000.f;const int i=int(u)%7;
    return mix(T[i],T[(i+1)%7],smoothstep(.55f,1.f,fract(u)));
}
static float3 astVive(float3 t){return t/max(max(t.r,t.g),max(t.b,1e-3f));}

// ═════════════════════════════════════════════════════════════════════════════
// 2. LE CIEL (étude « ambiance »)
// ═════════════════════════════════════════════════════════════════════════════
// ── Bruit ────────────────────────────────────────────────────────────────────
static inline uint astA_mele(uint n) { n = (n ^ (n >> 15)) * 2246822519u; n ^= n >> 13; n *= 3266489917u; return n ^ (n >> 16); }
static inline float4 astA_h4(int3 i) {
    uint n = astA_mele(uint(i.x) * 1597334677u ^ uint(i.y) * 3812015801u ^ uint(i.z) * 2798796415u);
    return float4(float(n & 1023u), float((n >> 10) & 1023u), float((n >> 20) & 1023u), float((n * 2654435761u) >> 22)) * (1.0 / 1023.0);
}
static inline float astA_bruit(float3 p) {
    float3 f = floor(p); int3 i = int3(f); f = p - f; f = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
    uint2 x = uint(i.x) * 1597334677u + uint2(0u, 1597334677u), y = uint(i.y) * 3812015801u + uint2(0u, 3812015801u);
    uint z = uint(i.z) * 2798796415u;
    uint4 b = uint4(x.x ^ y.x, x.y ^ y.x, x.x ^ y.y, x.y ^ y.y);
    uint4 m = b ^ z, n = b ^ (z + 2798796415u);
    m = (m ^ (m >> 15)) * 2246822519u; m ^= m >> 13; m *= 3266489917u;
    n = (n ^ (n >> 15)) * 2246822519u; n ^= n >> 13; n *= 3266489917u;
    float4 v = mix(float4(m >> 8), float4(n >> 8), f.z) * (1.0 / 16777216.0);
    float2 w = mix(v.xz, v.yw, f.x); return mix(w.x, w.y, f.y);
}
static inline float3 astA_tourne(float3 p) {   // rotation + doublement entre deux octaves
    return float3(1.60 * p.y + 1.20 * p.z, -1.60 * p.x + 0.72 * p.y - 0.96 * p.z, -1.20 * p.x - 0.96 * p.y + 1.28 * p.z) + 7.13;
}
static inline float astA_fbm(float3 p, int n) {
    float s = 0.0, a = 0.5;
    for (int i = 0; i < n; i++) { s += a * astA_bruit(p); p = astA_tourne(p); a *= 0.5; }
    return s;
}
static inline float astA_lum(float3 c) { return dot(c, float3(0.2126, 0.7152, 0.0722)); }

// ── La lumiere au bout du tunnel ─────────────────────────────────────────────
static inline float3 astA_clarte(float3 d) {
    float s = 1.0 - saturate(d.z), r2 = 2.0 * s;                                   // environ l'angle au carre
    return float3(1.00, 0.86, 0.60) * (0.80 * exp(-r2 / 0.00026) + 0.44 * exp(-r2 / 0.0010))
         + float3(1.00, 0.66, 0.60) * 0.12 * exp(-r2 / 0.0036) + float3(0.46, 0.28, 0.74) * 0.055 * exp(-r2 / 0.035);
}

// ── Le ciel ──────────────────────────────────────────────────────────────────
static inline float3 astA_etoiles(float3 d, float grille, float part, float pas, float eclat) {
    float3 p = d * grille; float3 c = floor(p); float4 h = astA_h4(int3(c) + int(grille));
    if (h.w > part) return float3(0.0);
    float3 s = normalize(c + 0.5 + (h.xyz - 0.5) * 0.5);
    if (any(floor(s * grille) != c)) return float3(0.0);                                  // sinon l'etoile serait coupee
    float a = length(cross(d, s)), m = fract(h.w * 173.0), f = m * m * m * m;
    float r = max(pas * 0.62, 0.00050) * (1.0 + 1.1 * f);
    f *= f;
    float3 t = mix(float3(1.0, 0.76, 0.55), float3(0.66, 0.80, 1.0), smoothstep(0.1, 0.5, h.x));
    return t * eclat * (0.05 + 1.5 * f) * exp(-a * a / (r * r));
}
static inline float3 astA_foyer(float3 d, float3 foyer) {
    float a = 2.0 * (1.0 - dot(d, foyer));
    return float3(1.0, 0.56, 0.22) * (0.85 * exp(-a / 0.000030) + 0.16 * exp(-a / 0.00040) + 0.035 * exp(-a / 0.012));
}
static inline float3 astA_nebuleuse(float3 d, float temps, int fin) {
    float3 q = d * 2.3 + float3(1.3, temps * 0.004, temps * 0.006);
    float w = astA_fbm(q * 0.9 + 3.7, 2) * 1.333, v = astA_bruit(q * 1.2 - 11.0);
    float n = astA_fbm(q * 1.5 + float3(3.4 * w, -2.6 * w, 1.9 * v), fin) + 0.5 * exp2(-float(fin));
    float x = smoothstep(0.285, 0.735, n), voile = smoothstep(0.30, 0.66, w);
    // du noir bleu au bleu, puis violet ou turquoise, puis un coeur rose pale
    float3 c = float3(0.0020, 0.0044, 0.0170) + float3(0.008, 0.034, 0.120) * x * mix(0.35, 1.0, voile);
    float3 gaz = mix(float3(0.010, 0.180, 0.260), float3(0.250, 0.045, 0.300), smoothstep(0.36, 0.62, v));
    c += gaz * x * x * voile * 1.55;
    c += float3(0.75, 0.42, 0.46) * pow(x, 6.0) * voile * voile * 0.70;
    return c * mix(0.30, 1.0, smoothstep(0.0, 0.05, 1.0 - d.z));                              // laisse la place a la clarte
}
 
// ═════════════════════════════════════════════════════════════════════════════
// 3. LE CORPS, LA CORDE, LES BRINS (étude « sortie »)
// ═════════════════════════════════════════════════════════════════════════════
constant float astS_SPI = 3.14159265;
constant float3 astS_S_ARGENT = float3(0.66, 0.80, 1.00);      // la corde
constant float3 astS_S_OR     = float3(1.00, 0.72, 0.40);      // la chaleur du coeur
constant float3 AST_S_BOITE_MIN = float3(-46.0, -2.0, -30.0);
constant float3 AST_S_BOITE_MAX = float3( 46.0, 94.0,  48.0);
constant float3 astS_S_CORPS  = float3(0.0, -1010.0, -190.0);  // ou il est assis (monde)
constant float  astS_S_CAP    = 2.62;                          // trois quarts face : sol, fesses, genoux, dos rond et visage

// Les articulations de l'homme assis, calculees une fois par rayon a partir du temps.
struct astS_Squelette {
    float3 bassin, lombe, thorax, hautDos, coeur, baseCou, tete;
    float3 epauleG, epauleD, coudeG, coudeD, poignetG, poignetD;
    float3 hdD, hdH, hdA;                                      // repere de la tete : cote, sommet, visage
    float3 hancheG, hancheD, genouG, genouD, chevilleG, chevilleD;
    float  souffle, batt, cri, secoue, trembleDoigt;           // cri : 0 recroqueville, 1 tete relevee bouche ouverte
};

struct astS_SortieVue { float3 oeil, droite, haut, avant; float focale; };
struct astS_Corde {
    float3 a, b, c, d;         // courbe de Bezier, du joueur (a) vers le corps (d)
    float rayon, pas;          // cm : grosseur, longueur d'un tour de tresse
    float presence, eclat, masse;  // presence, lumiere propre, opacite (0 : lumiere seule)
    float pouls, onde, temps;  // force des battements, flottement en cm
};

// --- petits outils ----------------------------------------------------------
static float astS_sH(int3 p) { uint3 q = uint3(p) * uint3(1597334673u, 3812015801u, 2798796415u); uint n = (q.x ^ q.y ^ q.z) * 1597334673u; n ^= n >> 15; n *= 2246822519u; return float(n >> 8) * (1.0 / 16777216.0); }
static float astS_sBruit2(float2 x) {
    float2 g = floor(x), f = x - g; f = f * f * f * (f * (f * 6.0 - 15.0) + 10.0); int3 i = int3(int2(g), 7);
    return mix(mix(astS_sH(i), astS_sH(i + int3(1, 0, 0)), f.x), mix(astS_sH(i + int3(0, 1, 0)), astS_sH(i + int3(1, 1, 0)), f.x), f.y);
}
static float astS_sBruit(float3 x) {
    float3 g = floor(x), f = x - g; f = f * f * (3.0 - 2.0 * f); int3 i = int3(g); int2 u = int2(0, 1);
    return mix(mix(mix(astS_sH(i), astS_sH(i + u.yxx), f.x), mix(astS_sH(i + u.xyx), astS_sH(i + u.yyx), f.x), f.y),
               mix(mix(astS_sH(i + u.xxy), astS_sH(i + u.yxy), f.x), mix(astS_sH(i + u.xyy), astS_sH(i + u.yyy), f.x), f.y), f.z);
}
static float astS_sMin(float a, float b, float k) { float h = max(k - abs(a - b), 0.0) / k; return min(a, b) - h * h * k * 0.25; }
static float astS_sMax(float a, float b, float k) { return -astS_sMin(-a, -b, k); }
static float astS_sEll(float3 p, float3 r) { float k = length(p / r); return k * (k - 1.0) / max(length(p / (r * r)), 1e-4); }
static float astS_sCone(float3 p, float3 a, float3 b, float ra, float rb) {
    float3 pa = p - a, ba = b - a; float h = saturate(dot(pa, ba) / dot(ba, ba));
    return length(pa - ba * h) - mix(ra, rb, h);
}
static float astS_sPas(float a, float b, float x) { float t = saturate((x - a) / (b - a)); return t * t * t * (t * (t * 6.0 - 15.0) + 10.0); }
static float2 astS_sTourne(float2 v, float a) { float c = cos(a), s = sin(a); return float2(c * v.x - s * v.y, s * v.x + c * v.y); }
static float3 astS_sVersCorps(float3 w) { w -= astS_S_CORPS; w.xz = astS_sTourne(w.xz, astS_S_CAP); return w; }
static float3 astS_sVersMonde(float3 l) { l.xz = astS_sTourne(l.xz, -astS_S_CAP); return l + astS_S_CORPS; }
static float3 astS_sDirCorps(float3 d) { d.xz = astS_sTourne(d.xz, astS_S_CAP); return d; }

// Le coeur : deux coups rapproches, arrondis, jamais un eclair. 0 a 1.
static float astS_sortieCoeur(float temps, float parMinute) {
    float f = fract(temps * parMinute / 60.0);
    float a = exp(-pow((f - 0.16) / 0.085, 2.0)), b = exp(-pow((f - 0.42) / 0.11, 2.0));
    return a + 0.55 * b;
}

// --- les vues ---------------------------------------------------------------
static astS_SortieVue astS_sVue(float3 oeil, float cap, float site, float roulis, float focale) {
    astS_SortieVue v; float cc = cos(cap), sc = sin(cap), cs = cos(site), ss = sin(site);
    v.avant = float3(sc * cs, ss, cc * cs);
    float3 h = float3(-sc * ss, cs, -cc * ss), d = float3(cc, 0.0, -sc);
    float cr = cos(roulis), sr = sin(roulis);
    v.droite = d * cr + h * sr; v.haut = h * cr - d * sr;
    v.oeil = oeil; v.focale = focale; return v;
}
static float3 astS_sortieDirection(astS_SortieVue v, float2 uv) { return normalize(v.droite * uv.x + v.haut * uv.y + v.avant * v.focale); }

// --- squelette assis en panique (IK analytique 2 os, une fois par rayon) ---
static float3 astS_sRotYZ(float3 v, float a) { float c = cos(a), s = sin(a); return float3(v.x, c * v.y + s * v.z, -s * v.y + c * v.z); }
static float3 astS_sIK(float3 a, float3 b, float la, float lb, float3 pole) {
    float3 ab = b - a;
    float lenAB = length(ab);
    float d = clamp(lenAB, abs(la - lb) + 0.5, la + lb - 0.5);
    float3 u = ab / max(lenAB, 1e-4);
    float x = (la * la - lb * lb + d * d) / (2.0 * d);
    float h = sqrt(max(la * la - x * x, 0.0));
    float3 v = pole - a;
    v -= u * dot(v, u);
    float vl = length(v);
    v = vl > 1e-4 ? v / vl : float3(0.0, 1.0, 0.0);
    return a + u * x + v * h;
}
static float3 astS_sSurCrane(float3 dir, float rExtra) {
    float3 r = float3(7.9, 9.5, 9.3) + rExtra;
    float3 u = normalize(dir);
    return float3(0.0, 1.4, -0.6) + u / max(length(u / r), 1e-4);
}
static float3 astS_sPenche(float l, float a) { return float3(0.0, l * cos(a), l * sin(a)); }   // un os dans le plan avant-arriere
// geste : avancee de l'ouverture en secondes (0 a 4), pour que le cri tombe toujours a la meme image.
static astS_Squelette astS_sSquelette(float temps, float geste) {
    astS_Squelette k;
    // Recroqueville ; vers 1,3 s il releve la tete d'un coup, bouche ouverte, coudes ecartes ; puis il replonge.
    float cri = astS_sPas(1.27, 1.51, geste) * (1.0 - astS_sPas(1.96, 2.26, geste)), apres = astS_sPas(1.95, 2.35, geste);
    float depasse = exp(-pow((geste - 1.54) / 0.07, 2.0));      // la tete part un peu trop loin, puis se cale
    k.cri = cri; k.secoue = max(cri, 0.65 * apres);
    // Il se balance, pas tout a fait regulierement, plus fort apres le cri.
    float ph = temps * (0.82 * 2.0 * astS_SPI) + 0.40 * sin(temps * 1.91 + 0.7);
    float bal = sin(ph) + 0.22 * sin(2.0 * ph + 0.55), amp = mix(0.075, 0.135, apres) * (1.0 - 0.6 * cri);
    k.souffle = 0.5 + 0.5 * sin(temps * 13.0);  // il halete
    k.batt = astS_sortieCoeur(temps, 130.0);
    float tr = 0.26 + 0.12 * cri;                              // tremblement, en cm
    float3 trT = tr * float3(sin(temps * 37.3) + 0.6 * sin(temps * 57.9 + 1.7), 0.7 * sin(temps * 41.7 + 2.1), sin(temps * 33.1 + 1.1));
    k.trembleDoigt = 0.10 * sin(temps * 43.1 + 0.4);
    float a = amp * bal + 0.012 * cri * sin(temps * 13.0 + 0.8), vx = 1.2 * sin(temps * 2.3 + 0.4) + 0.9 * cri * sin(temps * 13.0);   // secoue de la tete aux pieds
    // La colonne : ronde comme un C, redressee par le cri.
    k.bassin  = float3(0.0, 10.0, -9.0);
    k.lombe   = k.bassin + astS_sPenche(15.0, mix(-0.30, -0.20, cri) + 0.5 * a);
    k.thorax  = k.lombe + astS_sPenche(15.5 + 0.8 * cri, mix(0.16, -0.02, cri) + a) + float3(0.4 * vx, 0.0, 0.0);
    k.hautDos = k.thorax + astS_sPenche(13.5 + 0.7 * k.souffle + 1.2 * cri, mix(0.66, 0.16, cri) + 1.2 * a) + float3(0.5 * vx, 0.0, 0.0);
    k.baseCou = k.hautDos + astS_sPenche(4.0, mix(0.80, 0.15, cri) + a);
    k.tete    = k.baseCou + astS_sPenche(12.0 + 1.5 * cri, mix(1.00, 0.02, cri) + 1.3 * a - 0.12 * depasse) + trT;
    k.coeur   = mix(k.thorax, k.hautDos, 0.35) + float3(0.0, 0.0, 5.0);
    float hausse = 1.6 + 1.6 * k.souffle + 1.2 * cri;           // les epaules montent vers les oreilles
    k.epauleG = k.hautDos + float3( 17.6, hausse, mix(3.6, 0.5, cri)); k.epauleD = k.hautDos + float3(-17.6, hausse, mix(3.6, 0.5, cri));
    // La tete : menton rentre, puis visage au ciel, tourne vers nous.
    float pi = mix(0.92, -0.20, cri) - 0.20 * depasse + 1.2 * a, la = 0.10 + 0.40 * cri + 0.08 * cri * sin(temps * 13.0), ro = 0.10 + 0.05 * sin(temps * 1.4 + 1.1) - 0.16 * cri;
    float cp = cos(pi), sp = sin(pi), cy = cos(la), sy = sin(la), cr = cos(ro), sr = sin(ro);
    float3 u0 = float3(sy * sp, cp, cy * sp), r0 = float3(cy, 0.0, -sy);
    k.hdA = float3(sy * cp, -sp, cy * cp); k.hdD = r0 * cr + u0 * sr; k.hdH = u0 * cr - r0 * sr;
    // Les jambes : genoux hauts contre la poitrine, talons pres des fesses.
    k.hancheG = k.bassin + float3( 8.8, 0.0, 3.0); k.hancheD = k.bassin + float3(-8.8, 0.0, 3.0);
    k.chevilleG = float3(12.0, 7.4, 27.5); k.chevilleD = float3(-10.5, 7.4, 24.0);
    k.genouG = astS_sIK(k.hancheG, k.chevilleG, 43.0, 41.5, float3( 14.5 + 0.4 * vx, 90.0, 22.0));
    k.genouD = astS_sIK(k.hancheD, k.chevilleD, 43.0, 41.5, float3(-13.5 + 0.4 * vx, 90.0, 20.0));
    // Les mains tiennent le crane ; les bras suivent, longueurs vraies. Coudes serres devant, puis grands ouverts.
    float az = 0.16 + 0.34 * cri; float3 wg = astS_sSurCrane(float3(cos(az), mix(-0.26, 0.10, cri), sin(az)), 1.6), wd = float3(-wg.x, wg.yz);
    k.poignetG = k.tete + k.hdD * wg.x + k.hdH * wg.y + k.hdA * wg.z; k.poignetD = k.tete + k.hdD * wd.x + k.hdH * wd.y + k.hdA * wd.z;
    float3 dir = mix(float3(0.42, -0.42, 0.80), float3(0.95, -0.55, -0.20), cri) * 60.0, dird = mix(float3(-0.42, -0.42, 0.80), float3(-0.95, -0.55, 0.25), cri) * 60.0;
    k.coudeG = astS_sIK(k.epauleG, k.poignetG, 28.5, 25.5, 0.5 * (k.epauleG + k.poignetG) + dir);
    k.coudeD = astS_sIK(k.epauleD, k.poignetD, 28.5, 25.5, 0.5 * (k.epauleD + k.poignetD) + dird);
    return k;
}

static astS_SortieVue astS_sortieOuvertureVue(float q, float temps, float focale, float confort) {
    // D'abord tout pres de lui, a sa hauteur ; on ne s'en va qu'apres le cri, vers le haut et l'arriere.
    float leve = astS_sPas(0.42, 0.86, q), dresse = smoothstep(0.47, 1.0, q), monte = astS_sPas(0.42, 0.67, q);   // apres 0,67 : les angles d'avant, pour la meme arrivee
    float cap  = mix(0.20, 0.0, astS_sPas(0.40, 0.88, q));
    float site = mix(mix(-0.21, -1.24, monte), 0.0, dresse);
    float roulis = 0.05 * (1.0 - astS_sPas(0.30, 0.66, q));
    astS_SortieVue v = astS_sVue(float3(0.0), cap, site, roulis, focale);
    float recul = mix(128.0 + 12.0 * smoothstep(0.10, 0.50, q), 760.0, leve * leve * 0.70 + leve * 0.30);
    float3 vise = astS_sVersMonde(float3(0.0, mix(41.0, 26.0, monte), mix(4.0, 2.0, monte)));
    v.oeil = mix(vise - v.avant * recul, float3(0.0, 0.0, -512.0), astS_sPas(0.54, 0.98, q));
    // L'etat vibratoire : un a deux pixels, doux, qui s'eteint quand il se decolle.
    float a = 0.0016 * (1.0 - confort) * astS_sPas(0.0, 0.08, q) * (1.0 - astS_sPas(0.16, 0.36, q));
    float2 t = a * float2(sin(temps * 71.0) + 0.6 * sin(temps * 53.0 + 1.0), sin(temps * 64.0 + 2.0) + 0.6 * sin(temps * 47.0));
    v.avant = normalize(v.avant + v.droite * t.x + v.haut * t.y);
    v.droite = normalize(cross(v.haut, v.avant)); v.haut = cross(v.avant, v.droite);
    return v;
}
// Recul de l'oeil pendant la fin, en cm (negatif), et sa vitesse par unite de progression.
static float astS_sortieFinRecul(float p) { float t = saturate((p - 0.14) / 0.72); return -6200.0 * pow(t, 2.3) + 16.0 * sin(astS_SPI * saturate(p / 0.2)); }
static astS_SortieVue astS_sortieFinVue(float p, float temps, float focale, float confort) {
    float v = astS_sPas(0.14, 0.62, p) * (1.0 - confort);
    return astS_sVue(float3(0.0, 0.0, -512.0 + astS_sortieFinRecul(p) * (1.0 - confort)), 0.0, 0.05 * v, 0.16 * v * v, focale * mix(1.0, 0.72, v));
}

// --- la corde d'argent ------------------------------------------------------
static float3 astS_sPoint(thread const astS_Corde& k, float t) {
    float u = 1.0 - t;
    float3 p = u * u * u * k.a + 3.0 * u * u * t * k.b + 3.0 * u * t * t * k.c + t * t * t * k.d;
    float e = k.onde * 4.0 * t * u;
    return p + e * float3(sin(t * 8.5 + k.temps * 0.55), 0.35 * sin(t * 11.0 - k.temps * 0.4), 0.6 * cos(t * 7.0 + k.temps * 0.3));
}
// En jeu. tension 0 : au repos, presque invisible. tension 1 : penombre, elle bat.
static astS_Corde astS_cordeJeu(astS_SortieVue v, float temps, float tension) {
    astS_Corde k; float s = tension;
    k.a = v.oeil - v.haut * (88.0 * 1.42 / v.focale) + v.avant * 88.0;   // juste sous le bord de l'image
    k.d = float3(mix(30.0, 6.0, s), -300.0, v.oeil.z + mix(1260.0, 1420.0, s));
    k.b = mix(v.oeil + float3(-40.0, -126.0, 330.0), mix(k.a, k.d, 0.33), s);
    k.c = mix(v.oeil + float3(-6.0, -196.0, 740.0), mix(k.a, k.d, 0.66), s);
    k.rayon = mix(1.5, 2.1, s); k.pas = mix(36.0, 27.0, s);
    k.presence = mix(0.62, 1.0, s); k.eclat = mix(0.36, 0.52, s); k.masse = mix(0.04, 1.0, s);
    k.pouls = s; k.onde = mix(5.0, 1.2, s); k.temps = temps; return k;
}
static astS_Corde astS_cordeOuverture(astS_SortieVue v, float q, float temps) {
    float m = astS_sPas(0.76, 0.88, q);
    astS_Corde r = astS_cordeJeu(v, temps, 0.0), k = r;
    float g = q * 4.0, cri = astS_sPas(1.27, 1.51, g) * (1.0 - astS_sPas(1.96, 2.26, g)), bal = sin(temps * (0.82 * 2.0 * astS_SPI) + 0.40 * sin(temps * 1.91 + 0.7));
    float3 a = r.a, d = astS_sVersMonde(float3(11.5, 42.9 + 2.5 * cri, -19.4 - 3.2 * cri + 3.0 * bal * (1.0 - 0.6 * cri)));
    float l = length(d - a);
    k.a = a; k.d = d;
    // Elle sort de son dos, a hauteur du coeur, passe derriere lui et revient vers nous : rien devant ses bras ni son visage.
    float large = min(l, 260.0);
    k.c = d - v.droite * large * 0.36 - v.haut * large * 0.02;
    k.b = mix(d, a, 0.62) - v.droite * large * 0.30;
    k.a = mix(k.a, r.a, m); k.b = mix(k.b, r.b, m); k.c = mix(k.c, r.c, m); k.d = mix(k.d, r.d, m);
    k.rayon = mix(1.0, r.rayon, m); k.pas = mix(19.0, r.pas, m);
    k.presence = astS_sPas(0.16, 0.34, q) * mix(1.0 - astS_sPas(0.67, 0.77, q), r.presence, astS_sPas(0.87, 1.0, q)); k.eclat = mix(0.70, r.eclat, m); k.masse = mix(1.0, r.masse, m);
    k.pouls = 0.65 * (1.0 - m); k.onde = mix(l * 0.015, r.onde, m); return k;
}
static astS_Corde astS_cordeFin(astS_SortieVue v, float p, float temps) {
    astS_Corde k = astS_cordeJeu(v, temps, 1.0); float s = astS_sPas(0.02, 0.20, p);
    k.d = mix(k.d, v.oeil + float3(0.0, -92.0, 5200.0), s);
    k.b = mix(k.a, k.d, 0.33); k.c = mix(k.a, k.d, 0.66);
    k.eclat = mix(0.52, 0.70, s); k.rayon = mix(2.1, 2.6, s); k.onde = 1.2 * (1.0 - s);
    k.presence = 1.0 - astS_sPas(0.18, 0.32, p); return k;
}
// Un brin rond vu de face : v de -1 a 1 en travers, s le long (tours). Lumiere de fibre optique.
static float astS_sBrin(float v, float s, float fin) {
    float nz = sqrt(max(1.0 - v * v, 0.0));
    float fibre = 0.5 + 0.5 * sin(asin(clamp(v, -1.0, 1.0)) * 6.0 + s * astS_SPI * 8.0);
    float modele = 0.13 + 0.40 * nz * nz * nz + 0.72 * pow(saturate(nz * 0.83 - v * 0.55), 9.0);
    return modele * mix(0.72, 0.42 + 0.72 * fibre * fibre, fin);
}
// uv : ecran, y en haut, demi-hauteur = 1. prof : profondeur du decor selon v.avant (cm).
// pix : taille d'un pixel en unites uv (2 / hauteur). Rend premultiplie + opacite.
static float4 astS_cordeRayon(astS_SortieVue v, float2 uv, astS_Corde k, float prof, float pix) {
    if (k.presence < 0.003) return float4(0.0);
    const int N = 20;
    float mieux = 1e9, t = 0.0, ou = 0.0, total = 0.0, t0 = 0.0; float3 w0 = float3(0.0), c0 = float3(0.0);
    float seg = 0.0, l0 = 0.0, ta = 0.0, tb = 1.0;
    for (int i = 0; i <= N; i++) {
        float ti = pow(float(i) / float(N), 1.55); float3 w = astS_sPoint(k, ti), r = w - v.oeil;
        float3 c = float3(dot(r, v.droite), dot(r, v.haut), dot(r, v.avant)); c.xy *= v.focale / max(c.z, 1.0);
        if (i > 0) {
            float l = length(w - w0);
            if (c0.z > 4.0 && c.z > 4.0) {
                float2 e = c.xy - c0.xy, q = uv - c0.xy; float h = saturate(dot(q, e) / max(dot(e, e), 1e-9));
                float f = h * c0.z / max(c.z - h * (c.z - c0.z), 1e-3), z = mix(c0.z, c.z, f);
                float d = length(q - e * h) * z;
                if (d < mieux) { mieux = d; t = mix(t0, ti, f); ou = total + l * f; seg = l; l0 = total; ta = t0; tb = ti; }
            }
            total += l;
        }
        w0 = w; c0 = c; t0 = ti;
    }
    if (mieux > k.rayon * 30.0 * v.focale) return float4(0.0);
    float3 c = float3(0.0); float2 e = float2(0.0, 1.0);
    for (int i = 0; i < 3; i++) {                                    // affinage sur la vraie courbe
        float3 r = astS_sPoint(k, t) - v.oeil, s = astS_sPoint(k, t + 0.002) - v.oeil;
        c = float3(dot(r, v.droite), dot(r, v.haut), dot(r, v.avant)); c.xy *= v.focale / max(c.z, 1.0);
        float3 g = float3(dot(s, v.droite), dot(s, v.haut), dot(s, v.avant)); g.xy *= v.focale / max(g.z, 1.0);
        e = (g.xy - c.xy) / 0.002;
        if (i < 2) t = clamp(t + clamp(dot(uv - c.xy, e) / max(dot(e, e), 1e-6), -0.03, 0.03), 0.0, 1.0);
    }
    ou = l0 + seg * (t - ta) / max(tb - ta, 1e-5);
    float2 n = normalize(float2(-e.y, e.x) + float2(1e-7, 0.0));
    float ech = c.z / v.focale, px = pix * ech;                      // cm par unite d'ecran, cm par pixel
    float lat = dot(uv - c.xy, n) * ech, bout = max(abs(dot(uv - c.xy, normalize(e + 1e-7))) * ech - k.rayon, 0.0);
    float R = max(k.rayon, 0.75 * px), maigre = k.rayon / R;
    float fin = 1.0 - smoothstep(0.10, 0.45, px / k.rayon);          // la tresse disparait quand elle est trop petite
    // La lumiere court dans la corde, du corps vers lui, a chaque battement.
    float h = fract(ou / 620.0 + k.temps * 1.05), h2 = fract(h + 0.76);
    float bat = exp(-pow((h - 0.5) / 0.085, 2.0)) + 0.5 * exp(-pow((h2 - 0.5) / 0.10, 2.0));
    float vie = 0.82 + 0.18 * sin(ou * 0.021 + k.temps * 0.9);
    float lum = 1.75 * k.eclat * vie * (1.0 + 1.3 * k.pouls * bat);
    float gonfle = 1.0 + 0.16 * k.pouls * bat;
    float A = R * 0.56 * gonfle, rs = R * 0.47 * gonfle, S = ou / k.pas;
    float haut = -1e3, val = 0.0, couvre = 0.0;
    for (int i = 0; i < 3; i++) {                                    // vraie tresse a trois brins
        float ph = 2.0 * astS_SPI * (S + float(i) / 3.0), x = A * sin(ph), z = 0.45 * rs * sin(2.0 * ph);
        float u = (lat - x) / rs, co = 1.0 - smoothstep(1.0 - 0.6 * px / rs, 1.0 + 0.6 * px / rs, abs(u));
        float zz = z + rs * sqrt(max(1.0 - u * u, 0.0));
        if (co > 0.0 && zz > haut) { haut = zz; val = astS_sBrin(u, S * 1.7 + float(i) * 0.37, fin) * mix(0.42, 1.0, saturate(0.5 + zz / (2.2 * rs))); }
        couvre = max(couvre, co);
    }
    float plein = 1.0 - smoothstep(0.75, 1.2, abs(lat) / (R * 1.05));
    couvre = mix(plein, couvre, fin); val = mix(0.62 * (1.0 - 0.6 * pow(saturate(abs(lat) / R), 2.0)), val, fin);
    // Filaments fins qui flottent autour, a peine.
    float fil = 0.0;
    for (int i = 0; i < 4; i++) {
        float a = float(i) * 2.4, large = R * (1.25 + 0.95 * sin(ou * 0.013 + a + k.temps * 0.23));
        float ph = ou * (0.043 + 0.011 * float(i)) + a - k.temps * 0.35, x = large * sin(ph);
        float w = max(0.10, 0.65 * px);
        fil += exp(-pow((lat - x) / w, 2.0)) * (0.10 / w) * (0.55 + 0.45 * cos(ph));
    }
    float r2 = (lat * lat + bout * bout) / (k.rayon * k.rayon);
    float lueur = (0.050 + 0.045 * k.pouls * (0.4 + bat)) / (1.0 + 0.22 * r2) * exp(-r2 / 260.0);
    float bouts = exp(-bout * bout / (k.rayon * k.rayon + px * px));
    float cache = smoothstep(-6.0, 26.0, prof - c.z);                 // elle s'enfonce doucement dans le sol
    float3 teinte = mix(mix(mix(float3(0.16, 0.34, 1.0), float3(0.50, 0.70, 1.0), smoothstep(0.02, 0.34, val)), float3(0.88, 0.95, 1.0), smoothstep(0.30, 0.95, val)), float3(1.0, 0.94, 0.86), 0.14 * saturate(bat * k.pouls));
    float o = couvre * maigre * bouts * k.presence * cache * 0.94;
    float3 col = teinte * lum * (val * o + (0.42 * fil * fin * bouts * (1.0 - 0.6 * couvre) + lueur) * cache * k.presence);
    return float4(col, o * k.masse);
}
// Lumiere douce de la corde sur une surface (point p, normale n), la ou elle traverse le sol.
static float3 astS_cordeLueur(float3 p, float3 n, astS_Corde k) {
    float3 l = float3(0.0);
    for (int i = 1; i < 7; i++) {
        float3 w = astS_sPoint(k, float(i) / 7.0 * 0.9) - p; float d2 = dot(w, w);
        l += saturate(0.35 + 0.65 * dot(n, w) * rsqrt(d2 + 1.0)) / (1.0 + d2 / 2600.0);
    }
    return astS_S_ARGENT * l * k.eclat * k.presence * 0.20 * step(-300.0, p.y);
}

// --- le corps assis en panique, mains dans la tete ---------------------------
// Repere du corps : +x sa gauche, +y ciel, +z devant lui (vers les genoux/pieds).
// Main enveloppee directement sur le crane (h : repere local de la tete, cote = +1 gauche, -1 droite).
static float3 astS_sDirCrane(float cote, float az, float el) {
    float ce = cos(el);
    return float3(cote * ce * cos(az), sin(el), ce * sin(az));
}
static float astS_sMainCrane(float3 h, float cote, float tremble) {
    float3 b = float3(cote * 8.6, 2.2, 0.8);
    float dB = length(h - b);
    if (dB > 11.5 || h.x * cote < 2.2) return max(dB - 8.5, 2.0);
    // Poignet / talon de la paume colle a la tempe.
    float3 w = astS_sSurCrane(astS_sDirCrane(cote, 0.08, -0.22), 1.55);
    float d = 1e4;
    // Paume courbee sur le cote du crane (doigts ecartes et enfonces dans les cheveux).
    const float azTab[4] = { 0.60, 0.20, -0.18, -0.52 };
    const float tipEl[4] = { 1.22, 1.34,  1.26,  1.08 };
    const float mcpEl[4] = { 0.24, 0.26,  0.24,  0.18 };
    for (int i = 0; i < 4; i++) {
        float az = azTab[i] + tremble * (float(i) - 1.5) * 0.30;
        float3 mcp = astS_sSurCrane(astS_sDirCrane(cote, az, mcpEl[i]), 1.28);
        float3 pip = astS_sSurCrane(astS_sDirCrane(cote, az * 0.95, mix(mcpEl[i], tipEl[i], 0.40)), 1.15);
        float3 dip = astS_sSurCrane(astS_sDirCrane(cote, az * 0.91, mix(mcpEl[i], tipEl[i], 0.74)), 0.78);
        float3 tip = astS_sSurCrane(astS_sDirCrane(cote, az * 0.87, tipEl[i]), 0.28);
        // Paume (entre poignet et phalanges proximales).
        float pRay = astS_sCone(h, w, mcp, 1.70, 1.40);
        d = i == 0 ? pRay : astS_sMin(d, pRay, 1.7);
        // Doigt en 3 phalanges bien marquees qui s'enfoncent dans les cheveux.
        float r0 = (i == 3 ? 0.80 : 0.92);
        float f = astS_sCone(h, mcp, pip, r0, r0 * 0.84);
        f = min(f, astS_sCone(h, pip, dip, r0 * 0.84, r0 * 0.68));
        f = min(f, astS_sCone(h, dip, tip, r0 * 0.68, r0 * 0.50));
        d = astS_sMin(d, f, 0.50);
    }
    // Pouce devant l'oreille, vers la tempe / l'arcade.
    float3 t0 = astS_sSurCrane(astS_sDirCrane(cote, 0.42, -0.14), 1.45);
    float3 t1 = astS_sSurCrane(astS_sDirCrane(cote, 0.72,  0.04), 1.25);
    float3 t2 = astS_sSurCrane(astS_sDirCrane(cote, 0.96,  0.22), 0.78);
    float pouce = astS_sMin(astS_sCone(h, t0, t1, 1.18, 0.96), astS_sCone(h, t1, t2, 0.96, 0.72), 0.45);
    d = astS_sMin(d, astS_sCone(h, w, t0, 1.55, 1.22), 1.2);
    return astS_sMin(d, pouce, 0.85);
}
static float astS_sCapDist(float3 p, float3 a, float3 b, float r) { return astS_sCone(p, a, b, r, r); }
// Ecart entre un rayon et un os [a, b], et la place du plus proche point le long de l'os.
static float2 astS_sRayonOs(float3 o, float3 d, float3 a, float3 b) {
    float3 u = b - a, w = o - a; float uu = dot(u, u), du = dot(d, u);
    float s = saturate((dot(u, w) - du * dot(d, w)) / max(uu - du * du, 1e-4)); float3 r = w - u * s;
    return float2(length(r - d * dot(r, d)), s);
}
// Un bras de chemise : manche courte, coupee net au milieu du bras.
static float astS_sManche(float3 p, float3 e, float3 c) {
    float3 l = normalize(c - e); return max(astS_sCone(p, e, e + l * 20.0, 5.9, 6.1), dot(p - e, l) - 15.0);
}
static float astS_sBras(float3 p, float3 e, float3 c, float3 w) {
    float3 l = normalize(w - c);
    float a = astS_sMin(astS_sCone(p, mix(e, c, 0.35), c, 4.5, 3.3), length(p - c - normalize(c - 0.5 * (e + w)) * 1.5) - 2.3, 1.8);
    return astS_sMin(a, astS_sMin(astS_sCone(p, c, c + l * 9.0, 3.2, 4.0), astS_sCone(p, c + l * 9.0, w, 4.0, 2.4), 1.5), 1.6);
}
static float astS_sJambe(float3 p, float3 h, float3 g, float3 c) {
    float3 l = normalize(c - g);
    float a = astS_sMin(astS_sCone(p, h, g, 9.0, 6.5), max(astS_sCone(p, g, c, 6.4, 5.5), dot(p - g, l) - 35.0), 2.6);
    return astS_sMin(a, length(p - g + l * 0.6) - 6.6, 1.6);
}
static float astS_sPied(float3 p, float3 c, float cap, float cote) {
    float bp = length(p - c - float3(0, -3.5, 5.0)); if (bp > 19.0) return bp - 14.5;
    float3 f = p - float3(c.x, 0.0, c.z); f.xz = astS_sTourne(f.xz, -cap);
    float d = astS_sMin(astS_sCone(f, float3(0, 13.0, -0.6), float3(0, 6.0, -0.4), 3.7, 3.5), astS_sCone(f, float3(0, 3.2, -3.0), float3(0.4 * cote, 2.5, 10.5), 3.2, 2.7), 2.4);
    d = astS_sMin(d, astS_sCone(f, float3(0, 7.0, 0.6), float3(0, 2.8, 9.8), 3.3, 2.5), 2.8);
    d = astS_sMin(d, length(float3(abs(f.x), f.yz) - float3(3.1, 6.6, -0.4)) - 1.0, 1.2);      // malleoles
    for (int j = 0; j < 5; j++) {
        float x = (2.0 - float(j)) * 1.45 * cote, z = 11.6 - 0.35 * float(j * j) * 0.5;
        d = astS_sMin(d, astS_sCone(f, float3(x * 0.92, 1.8, z), float3(x, 1.15, z + 4.0 - 0.45 * float(j)), j == 0 ? 1.35 : 1.0, j == 0 ? 1.1 : 0.78), 0.8);
    }
    return max(d, -f.y);
}
// x : distance, y : matiere (0 peau, 1 chemise, 2 cheveux, 4 pantalon)
static float2 astS_sCorps(float3 p, thread const astS_Squelette& k) {
    // Chemise : le tronc est plus large qu'epais, d'ou l'espace resserre en x.
    float3 e = float3(0.74, 1.0, 1.0), q = p * e; float s0 = 0.7 * k.souffle + 0.8 * k.cri, creux = 1.8 * k.cri;
    float c = astS_sCone(q, k.lombe * e, k.thorax * e, 10.2 - creux, 11.4 + s0);
    c = astS_sMin(c, astS_sCone(q, k.bassin * e + float3(0, 2.0, 0), k.lombe * e, 11.4, 10.2 - creux), 4.0);
    c = astS_sMin(c, astS_sCone(q, k.thorax * e, k.hautDos * e, 11.4 + s0, 8.8), 5.0);
    c = astS_sMin(c, astS_sCone(p, k.epauleD, k.epauleG, 5.4, 5.4), 7.0);
    c = astS_sMin(c, min(astS_sManche(p, k.epauleG, k.coudeG), astS_sManche(p, k.epauleD, k.coudeD)), 3.0);
    float j = min(astS_sJambe(p, k.hancheG, k.genouG, k.chevilleG), astS_sJambe(p, k.hancheD, k.genouD, k.chevilleD));
    j = astS_sMin(j, astS_sEll(p - k.bassin - float3(0, -0.4, 0.5), float3(16.0, 9.8, 12.2)), 3.5);
    float d = min(c, j); float2 r = float2(d, c < j ? 1.0 : 4.0);
    if (d < 5.0) {
        // Plis du tissu : ils tirent des epaules, du ventre, de l'aine et des genoux.
        float3 g1 = p - k.genouG, g2 = p - k.genouD, g3 = p - k.lombe - float3(0, -4, 8), g4 = float3(abs(p.x), p.yz) - k.hautDos - float3(15, -5, 2);
        float zone = exp(-min(min(dot(g1, g1), dot(g2, g2)) / 130.0, min(dot(g3, g3) / 190.0, dot(g4, g4) / 90.0)));
        float pl = astS_sBruit(float3(p.x * 0.17 + p.z * 0.06, p.y * 0.12, p.z * 0.07 - p.x * 0.09)) - 0.5;
        float pg = 1.0 - abs(2.0 * astS_sBruit(float3(p.x * 0.09 + p.z * 0.05, p.y * 0.25 + p.x * 0.05, p.z * 0.20) + 9.0) - 1.0);
        r.x = d + (pl * 1.5 - (pg - 0.55) * (0.5 + 1.6 * zone)) * saturate(1.0 - 0.2 * d);
    }
    // Peau : bras, cou, pieds
    float s = min(astS_sBras(p, k.epauleG, k.coudeG, k.poignetG), astS_sBras(p, k.epauleD, k.coudeD, k.poignetD));
    s = min(s, astS_sMin(astS_sCone(p, k.baseCou - float3(0, 3, 0), k.tete - k.hdH * 5.0 - k.hdA * 1.5, 5.9, 5.3),
                         astS_sCone(p, mix(k.epauleD, k.baseCou, 0.45), mix(k.epauleG, k.baseCou, 0.45), 3.2, 3.2), 5.0));
    s = min(s, min(astS_sPied(p, k.chevilleG, 0.20, 1.0), astS_sPied(p, k.chevilleD, -0.22, -1.0)));
    // La tete, puis les mains et les cheveux entre les doigts
    float3 pt = p - k.tete; float dt = length(pt);
    if (dt > 20.0) s = min(s, dt - 15.5);
    else {
        float3 h = float3(dot(pt, k.hdD), dot(pt, k.hdH), dot(pt, k.hdA)), m = float3(abs(h.x), h.yz);
        float o = smoothstep(0.0, 0.55, k.cri); float3 ma = float3(0.0, -3.0 * o, -1.0 * o);                    // la machoire tombe
        float t = astS_sEll(h - float3(0, 1.4, -0.6), float3(7.5, 9.3, 9.2));
        t = astS_sMin(t, astS_sEll(h - float3(0, -4.6 - 0.8 * o, 3.0), float3(5.6, 7.0 + 0.8 * o, 5.6)), 4.0);
        t = astS_sMin(t, astS_sEll(h - float3(0, -10.4, 6.4) - ma, float3(2.7, 1.9, 2.0)), 3.0);                          // menton
        t = astS_sMin(t, astS_sCone(m, float3(5.2, -5.6, -0.6), float3(1.9, -10.2, 5.6) + ma, 1.4, 1.2), 2.8);              // machoire
        t = astS_sMin(t, astS_sEll(m - float3(4.4, -2.2, 5.3), float3(2.2, 1.6, 1.7)), 2.4);                               // pommettes
        t = astS_sMin(t, astS_sCone(m, float3(0.7, 2.3 + 0.9 * o, 7.9), float3(4.8, 1.9 + 0.3 * o, 6.3), 0.9, 0.7), 2.0);   // arcades
        t = astS_sMax(t, -astS_sEll(m - float3(3.15, 0.0, 9.0), float3(2.0, 1.5 + 0.5 * o, 1.8)), 1.6);                    // orbites
        t = astS_sMin(t, astS_sEll(m - float3(3.1, -0.1, 6.5 + 0.3 * o), float3(1.6, 1.2 + 0.25 * o, 1.15)), 0.5);           // yeux
        t = astS_sMin(t, astS_sCone(h, float3(0, 1.2, 7.8), float3(0, -3.0, 10.3), 0.65, 1.05), 1.5);                       // nez
        t = astS_sMin(t, astS_sEll(m - float3(1.15, -3.4, 8.9), float3(0.95, 0.75, 1.0)), 0.8);
        t = astS_sMin(t, astS_sEll(h - float3(0, -5.7, 8.5), float3(2.4, 0.62, 0.95)), 0.7);                               // levres
        t = astS_sMin(t, astS_sEll(h - float3(0, -7.0, 8.2) - ma, float3(2.0, 0.70, 0.95)), 0.6);
        if (o > 0.03) t = astS_sMax(t, -astS_sEll(h - float3(0, -6.35 - 1.5 * o, 8.6), float3(1.0 + 1.35 * o, 0.1 + 2.9 * o, 4.2)), 0.5);
        t = astS_sMin(t, astS_sEll(m - float3(7.5, -1.2, -0.8), float3(0.9, 3.0, 1.9)), 0.8);                              // oreilles
        s = astS_sMin(s, t, 2.0);
        // Cheveux en bataille, en meches
        float ch = astS_sEll(h - float3(0, 2.6, -1.3), float3(8.8, 10.3, 10.2));
        if (ch < 3.0) {
            float mec = astS_sBruit(float3(h.x * 0.55 + h.z * 0.25, h.y * 0.35, h.z * 0.30 - h.y * 0.2)) + 0.5 * astS_sBruit(float3(h.x * 1.5, h.y * 0.8 + h.z * 0.6, h.z * 0.7));
            ch -= (mec - 0.75) * 1.7 * saturate(1.5 - 0.5 * ch);
        }
        ch = astS_sMax(ch, -astS_sEll(h - float3(0, -3.4, 9.2), float3(6.9, 8.3, 8.4)), 1.2); ch = max(ch, -(h.y + 3.2));
        float3 hg = h, hd = h; hg.xz = astS_sTourne(h.xz, -0.34 * o); hd.xz = astS_sTourne(h.xz, 0.34 * o); hg.xy = astS_sTourne(hg.xy, -0.36 * o); hd.xy = astS_sTourne(hd.xy, 0.36 * o);   // les mains montent vers le front
        float mains = min(astS_sMainCrane(hg, 1.0, k.trembleDoigt), astS_sMainCrane(hd, -1.0, -k.trembleDoigt));
        s = astS_sMin(s, mains, 0.8);
        if (ch < s) { s = ch; if (s < r.x) return float2(s, 2.0); }
    }
    return s < r.x ? float2(s, 0.0) : r;
}
// Le corps en quelques capsules, pour la lumiere qu'il pose sur le drap. xyz : direction qui s'en eloigne ; w : distance.
static float4 astS_sFond(float4 g, float3 p, float3 a, float3 b, float r, float k) {
    float3 u = b - a, w = p - a; w -= u * saturate(dot(w, u) / dot(u, u)); float l = length(w), e = l - r, h = saturate(0.5 + 0.5 * (g.w - e) / k);
    return float4(mix(g.xyz, w / max(l, 1e-2), h), mix(g.w, e, h) - k * h * (1.0 - h));
}
static float4 astS_sCorpsDoux(float3 p, thread const astS_Squelette& k) {
    float4 g = astS_sFond(float4(0, 1, 0, 1e3), p, k.bassin, k.thorax, 14.0, 7.0); g = astS_sFond(g, p, k.thorax, k.tete, 11.5, 7.0);
    g = astS_sFond(g, p, k.hancheG, k.genouG, 8.8, 6.0); g = astS_sFond(g, p, k.genouG, k.chevilleG, 6.2, 6.0);
    g = astS_sFond(g, p, k.hancheD, k.genouD, 8.8, 6.0); g = astS_sFond(g, p, k.genouD, k.chevilleD, 6.2, 6.0);
    g = astS_sFond(g, p, k.epauleG, k.coudeG, 5.8, 7.0); return astS_sFond(g, p, k.epauleD, k.coudeD, 5.8, 7.0);
}
// Le drap sombre ou il est assis : plat sous les fesses et les pieds (y = 0), plis doux et arrondis (sans couture).
static float astS_sDrap(float2 q, float detail) {
    float2 qc = q - float2(0.0, 10.0);
    float2 w = qc * 0.017; w += 0.55 * float2(astS_sBruit2(w * 1.3 + 3.0), astS_sBruit2(w * 1.3 + 17.0));
    float a = astS_sBruit2(w * float2(1.7, 1.0) + 5.0) * 2.0 - 1.0, b = astS_sBruit2(w.yx * float2(2.6, 1.3) + 31.0) * 2.0 - 1.0;
    a = sqrt(a * a + 0.030); b = sqrt(b * b + 0.040);
    float r = max(length(qc / float2(28.0, 32.0)) - 1.0, 0.0) * 30.0;
    float ample = smoothstep(0.0, 52.0, r);
    float h = (1.0 - a) * mix(0.5, 16.0, ample) + (1.0 - b) * mix(0.35, 8.0, ample) - 0.45 * (1.0 - ample) - 7.0 * ample;
    if (detail > 0.0) {
        float2 u = w * 4.3 + 0.8 * float2(a, b); float c = astS_sBruit2(u * float2(1.0, 0.55)) * 2.0 - 1.0;
        h += (1.0 - sqrt(c * c + 0.05)) * 1.3 * detail * ample;
    }
    h += 2.2 * exp(-r * r / 420.0) * ample;
    float bord = max(length(qc * float2(0.92, 0.86)) - 118.0, 0.0);
    return h - bord * bord * 0.0036;
}
static float astS_sDiffuse(float3 o, float3 d, float t, float3 l, float e) {       // lueur d'un point dans l'air
    float3 r = o - l; float b = dot(d, r), h = sqrt(max(dot(r, r) + e * e - b * b, 1.0));
    return (atan((t + b) / h) - atan(b / h)) / h;
}
// Son contour en gros. x : ecart du rayon a la silhouette (cm) ; y : de quel cote de l'ecran (-1 a 1).
// Sert deux fois : ne marcher que pres de lui, et dessiner les copies.
static float2 astS_sFOs(float2 g, float3 o, float3 d, float3 droite, float3 a, float3 b, float r) {
    float3 u = b - a, w = o - a; float du = dot(d, u), q = saturate((dot(u, w) - du * dot(d, w)) / max(dot(u, u) - du * du, 1e-3));
    w -= u * q; w -= d * dot(w, d); float l = length(w), e = l - r, h = saturate(0.5 + (g.x - e) / 6.0);
    return float2(mix(g.x, e, h) - 3.0 * h * (1.0 - h), mix(g.y, dot(w, droite) / max(l, 1e-2), h));
}
static float2 astS_sFantome(float3 o, float3 d, thread const astS_Squelette& k) {
    float3 t = normalize(cross(float3(0, 1, 0), d)), c = float3(0, 4, 3); float2 g = float2(99.0, 0.0);
    g = astS_sFOs(g, o, d, t, k.bassin, k.thorax, 11.6); g = astS_sFOs(g, o, d, t, k.thorax, k.hautDos, 12.0);
    g = astS_sFOs(g, o, d, t, k.epauleD, k.epauleG, 6.0); g = astS_sFOs(g, o, d, t, k.tete - k.hdH * 4.0, k.tete + k.hdH * 4.0, 9.6);
    g = astS_sFOs(g, o, d, t, k.hancheG, k.genouG, 8.6); g = astS_sFOs(g, o, d, t, k.hancheD, k.genouD, 8.6);
    g = astS_sFOs(g, o, d, t, k.genouG, k.chevilleG, 6.3); g = astS_sFOs(g, o, d, t, k.genouD, k.chevilleD, 6.3);
    g = astS_sFOs(g, o, d, t, k.chevilleG - c, k.chevilleG + float3(3.0, -5.0, 13.0), 3.2); g = astS_sFOs(g, o, d, t, k.chevilleD - c, k.chevilleD + float3(-3.0, -5.0, 13.0), 3.2);
    g = astS_sFOs(g, o, d, t, k.epauleG, k.coudeG, 5.0); g = astS_sFOs(g, o, d, t, k.epauleD, k.coudeD, 5.0);
    g = astS_sFOs(g, o, d, t, k.coudeG, k.poignetG, 3.7); return astS_sFOs(g, o, d, t, k.coudeD, k.poignetD, 3.7);
}
// Une vague de lumiere douce, au rythme du coeur, qui monte du ventre (u = 0) a la tete (u = 1).
static float astS_sVague(float temps, float u) { float f = fract(temps * (130.0 / 60.0) - 0.95 * u) - 0.5; return exp(-f * f / 0.036); }
// La peau, les tissus, le visage : de la lumiere sous la peau, claire au bord et la ou c'est mince.
static float3 astS_sTeinteCorps(float3 p, float3 d, float t, float mat, thread const astS_Squelette& k, float temps) {
    float e = max(0.13, 0.0012 * t); float3 n = float3(0.0); float mince = 0.0, pres = 0.0;
    for (int i = 0; i < 6; i++) {                                              // quatre points pour la normale, un derriere, un devant : une seule copie du champ
        if (i == 4) n = normalize(n);
        float3 u = float3(i == 0 || i == 3 ? 1.0 : -1.0, i == 2 || i == 3 ? 1.0 : -1.0, i == 1 || i == 3 ? 1.0 : -1.0);
        float c = astS_sCorps(i < 4 ? p + u * e : i == 4 ? p + d * 5.0 : p + n * 3.5, k).x;
        if (i < 4) n += u * c; else if (i == 4) mince = saturate(1.0 + c / 5.0); else pres = c;
    }
    float nv = saturate(-dot(n, d)), bord = pow(1.0 - nv, 2.2), dr = max(astS_sDrap(p.xz, 0.0), 0.0);
    float ao = saturate(0.25 + 0.75 * min(pres, p.y + 3.5 * n.y - dr) / 3.0) * saturate(0.35 + 0.65 * min(astS_sCorpsDoux(p + n * 10.0, k).w, p.y + n.y * 10.0 - dr) / 7.0);
    float3 teint = mat < 0.5 ? float3(0.30, 0.43, 0.82) : mat < 1.5 ? float3(0.17, 0.27, 0.66) : mat < 2.5 ? float3(0.028, 0.042, 0.14) : float3(0.09, 0.17, 0.52);
    float3 w = p * float3(0.16, 0.07, 0.16) - float3(0, temps * 0.5, 0); w += 0.9 * astS_sBruit(w * 0.8 + 5.0);
    float veine = astS_sBruit(w * 1.6) * 2.0 - 1.0; veine = exp(-veine * veine * 34.0);           // la lumiere circule dessous
    float courant = 0.62 + 0.45 * astS_sBruit(w) + 0.60 * veine * smoothstep(0.35, 0.9, nv);
    float cle = saturate(dot(n, normalize(float3(0.75, 0.62, -0.10))));
    float3 col = teint * (0.02 + 0.58 * cle * cle + 0.05 * saturate(n.y)) * ao;
    col += teint * float3(0.9, 1.05, 1.25) * (0.06 + 0.22 * mince * mince) * courant * mix(0.2, 1.0, ao);
    col += astS_S_ARGENT * bord * (mat > 1.5 && mat < 2.5 ? 0.16 : 0.66) * mix(1.0, 0.5, smoothstep(350.0, 900.0, t)) * (0.25 + 0.75 * ao);
    col *= 0.64;
    float3 hc = p - k.coeur, pt = p - k.tete; col += astS_S_OR * exp(-dot(hc, hc) / 420.0) * (0.12 + 0.10 * k.batt) * (0.3 + 0.7 * nv);
    // La montee : la chaleur court le long de la colonne, vue par transparence, et eclot dans la tete.
    float3 o = p - d * 60.0; float2 a = astS_sRayonOs(o, d, k.bassin + float3(0, 9, 3), k.thorax), b = astS_sRayonOs(o, d, k.thorax, k.baseCou), c = astS_sRayonOs(o, d, k.baseCou, k.tete);
    float2 r = float2(a.x, 0.40 * a.y); if (b.x < r.x) r = float2(b.x, 0.40 + 0.38 * b.y); if (c.x < r.x) r = float2(c.x, 0.78 + 0.22 * c.y);
    float v = astS_sVague(temps, r.y);
    float3 chaud = mix(float3(1.0, 0.60, 0.32), float3(1.0, 0.80, 0.64), r.y);
    float tronc = mat > 3.5 ? 0.30 : mat < 0.5 ? 0.40 : mat > 1.5 ? 0.15 : 1.0;
    col += chaud * tronc * (exp(-r.x * r.x / 7.0) * (0.05 + 0.30 * v) + exp(-r.x * r.x / 90.0) * 0.13 * v) * (0.4 + 0.6 * nv);
    float dansTete = exp(-dot(pt, pt) / 170.0);
    col += float3(1.0, 0.84, 0.70) * dansTete * (0.06 + 0.06 * k.cri + 0.03 * astS_sVague(temps, 1.0)) * (mat > 1.5 ? 0.10 : 1.0) * ao * (0.3 + 0.7 * nv);
    // Le visage : yeux ecarquilles, sourcils leves, bouche grande ouverte.
    if (mat < 0.5 && dansTete > 0.2) {
        float3 h = float3(dot(pt, k.hdD), dot(pt, k.hdH), dot(pt, k.hdA)); float2 m = float2(abs(h.x), h.y); float cri = smoothstep(0.0, 0.55, k.cri), feu = smoothstep(0.35, 1.0, k.cri);
        if (h.z > 3.0 && abs(h.x) < 6.2 && h.y < 6.0) {
            float oeil = length((m - float2(3.1, -0.1)) / float2(1.75, 0.18 + (m.y > 0.0 ? 0.66 : 0.50) * cri));
            col *= 1.0 - 0.66 * smoothstep(1.90, 0.95, oeil);                                      // paupieres et cernes
            col += float3(1.0, 0.58, 0.26) * 0.30 * feu * exp(-1.5 * max(oeil - 0.9, 0.0));         // la lueur sur les paupieres
            col = mix(col, mix(float3(1.75, 1.60, 1.30), float3(1.15, 0.62, 0.26), smoothstep(0.15, 1.0, oeil)), smoothstep(1.06, 0.80, oeil) * feu);   // la montee lui sort par les yeux
            float2 s = m - float2(1.0, 3.5 + 1.3 * cri), l = float2(4.0, -0.9 - 0.5 * cri);
            col *= 1.0 - 0.44 * smoothstep(0.95, 0.15, length(s - l * saturate(dot(s, l) / dot(l, l))));
        }
        if (h.z > 0.5 && abs(h.x) < 6.2 && h.y < -2.0) {                                              // la bouche
            float2 b2 = h.xy - float2(0.0, -6.35 - 1.5 * cri); b2.y += 0.10 * b2.x * b2.x * (1.0 - cri); float bo = length(b2 / float2(1.1 + (1.30 - 0.12 * b2.y) * cri, 0.16 + 3.05 * cri));
            col += float3(1.0, 0.52, 0.22) * 0.22 * feu * exp(-2.0 * max(bo - 0.9, 0.0));          // les levres et le menton eclaires du dedans
            float3 gorge = mix(float3(1.70, 1.42, 1.02), float3(0.62, 0.20, 0.10), smoothstep(0.10, 1.0, length((b2 - float2(0.0, -0.5)) / float2(2.1, 2.9))));
            col = mix(col * (1.0 - 0.96 * smoothstep(1.10, 0.90, bo)), gorge, smoothstep(1.04, 0.84, bo) * feu);
        }
    }
    return col;
}
// Le corps, son bord fondu sur un pixel, ses copies. Rend la couleur deja ponderee et l'opacite. Hors ligne, comme le drap :
// le squelette tient beaucoup de place, il ne doit pas encombrer le reste de la passe.
__attribute__((noinline)) static float4 astS_sLui(float3 o, float3 d, float temps, float geste, float vie, float pix) {
    astS_Squelette k = astS_sSquelette(temps, geste);
    float t = 1400.0; float4 r = float4(0.0); float eclaire = 0.35 + 0.65 * vie;
    float2 contour = astS_sFantome(o, d, k);
    float3 iv = 1.0 / (abs(d) + 1e-5) * select(float3(-1.0), float3(1.0), d >= 0.0), ta = (AST_S_BOITE_MIN - o) * iv, tb = (AST_S_BOITE_MAX - o) * iv, ti = min(ta, tb), to = max(ta, tb);
    float e = max(max(ti.x, ti.y), max(ti.z, 0.0)), f = min(min(to.x, to.y), min(to.z, d.y < -1e-3 ? o.y / -d.y : 1e5)), pas = 0.0;
    float2 m = float2(1e3, 0.0), avant = m; bool touche = false; float bordE = 0.0, bordA = 0.0, bordM = 0.0;
    if (contour.x < 5.0) for (int i = 0; i < 44 && e < f; i++) {
        m = astS_sCorps(o + d * e, k); float px = pix * e;
        if (m.x < 0.22 * px) { touche = true; t = e; break; }
        if (i > 0) {
            if (bordA == 0.0 && m.x > avant.x && avant.x < 1.22 * px) { bordE = e - pas; bordA = 1.22 - avant.x / px; bordM = avant.y; }
        }
        avant = m; pas = max(m.x * 0.86, 0.7 * px); e += pas;
    }
    float ecart = (0.8 + 4.2 * k.secoue * (0.66 + 0.34 * sin(temps * 11.0 + 0.6))) * vie;
    if (!touche && ecart > 1.0 && contour.x < 9.0) {
        float2 g = contour; float x = ecart * abs(g.y), fin = max(0.75, 1.4 * pix * length(k.coeur - o)), ec = g.x - x;
        r.rgb += mix(float3(0.66, 0.26, 1.0), float3(0.14, 0.78, 1.0), smoothstep(-0.25, 0.25, g.y)) * (0.18 * exp(-ec * ec / (fin * fin)) + 0.10 * saturate(g.x / max(x, 0.1)) * smoothstep(fin, -fin, ec))
             * smoothstep(0.12, 0.5, abs(g.y)) * smoothstep(1.0, 2.6, ecart) * eclaire;
    }
    if (touche) r = float4(astS_sTeinteCorps(o + d * t, d, t, m.y, k, temps) * eclaire, 1.0);
    // Le bord frole : la clarte du contour, fondue sur un pixel.
    float3 lisere = (bordM > 1.5 && bordM < 2.5 ? float3(0.06, 0.08, 0.18) : float3(0.33, 0.43, 0.62)) * mix(0.75, 0.5, smoothstep(350.0, 900.0, bordE)) * mix(0.38, 1.0, smoothstep(1.0, 9.0, o.y + d.y * bordE));
    if (touche) lisere = min(lisere, 1.6 * r.rgb + 0.03);
    r = mix(r, float4(lisere * eclaire, 1.0), saturate(bordA));
    float feu = smoothstep(0.35, 1.0, k.cri) * eclaire * smoothstep(-0.15, 0.45, -dot(k.hdA, d));
    if (feu > 0.0) {                                                            // la montee lui sort par les yeux et la bouche
        float3 pb = k.tete - k.hdH * 7.6 + k.hdA * 10.0 - o, pg = k.tete + k.hdD * 3.1 + k.hdA * 9.0 - o, pd = k.tete - k.hdD * 3.1 + k.hdA * 9.0 - o;
        float3 q = float3(length_squared(pb - d * dot(pb, d)), length_squared(pg - d * dot(pg, d)), length_squared(pd - d * dot(pd, d)));
        r.rgb += feu * (float3(1.0, 0.72, 0.42) * (0.20 * exp(-q.x / 22.0) + 0.15 * (exp(-q.y / 7.0) + exp(-q.z / 7.0))) + float3(1.0, 0.50, 0.24) * 0.13 * exp(-q.x / 240.0));
    }
    return r;
}
// Le drap ou il est assis. t : sa distance.
__attribute__((noinline)) static float3 astS_sLeDrap(float3 o, float3 d, float temps, float geste, float vie, thread float& t) {
    bool drap = false; float3 col = float3(0.0); float eclaire = 0.35 + 0.65 * vie;
    float e = max((o.y - 14.0) / -d.y, 0.0);
    float av = e, ha = 0.0;
    for (int i = 0; i < 5; i++) {
        float3 p = o + d * e; if (p.y < -90.0 || (dot(p.xz, p.xz) > 57600.0 && dot(p.xz, d.xz) > 0.0)) break;
        float h = p.y - astS_sDrap(p.xz, 0.0);
        if (h < 0.0025 * e || i == 4) { if (h < 0.0 && i > 0) e = mix(av, e, ha / (ha - h)); drap = true; break; }
        av = e; ha = h; e += h / (0.30 - d.y);
    }

    if (!drap) return col;
    t = e; astS_Squelette k = astS_sSquelette(temps, geste); float batt = k.batt * vie;
    float3 p = o + d * t; float kk = max(0.5, 0.00085 * t), h0 = astS_sDrap(p.xz, 1.0);
    float3 n = normalize(float3(h0 - astS_sDrap(p.xz + float2(kk, 0), 1.0), kk, h0 - astS_sDrap(p.xz + float2(0, kk), 1.0))), v = -d, hc = k.coeur - p;
    float nv = saturate(dot(n, v)), dc = length(hc);
    float4 g = astS_sCorpsDoux(p, k); float sd = max(g.w, 0.0);
    float3 l = normalize(-g.xyz + float3(0.0, 0.25, 0.0));
    float dif = saturate(0.18 + 0.82 * dot(n, l)), pres = exp(-sd / 32.0) * 0.8 + 0.5 / (1.0 + sd * sd / 1600.0);
    float ao = saturate(0.12 + 0.88 * max(g.w + 2.5 * g.y, 0.0) / 5.5), soie = pow(saturate(dot(n, normalize(l + v))), 14.0);
    float3 tissu = float3(0.055, 0.075, 0.19);
    col = tissu * (dif * dif * pres * 1.25 + 0.02) * float3(0.85, 1.0, 1.2) * ao;
    col += float3(0.10, 0.16, 0.34) * (soie * 0.42 + pow(1.0 - nv, 3.0) * 0.14) * pres * ao;
    col += tissu * astS_S_OR * 2.4 * exp(-dc / 34.0) * (0.55 + 0.45 * batt) * saturate(dot(n, hc / max(dc, 1.0)) * 0.6 + 0.4) * ao;
    float haut = saturate(dot(n, normalize(float3(0.3, 1.0, 0.2)))); col += tissu * 0.13 * haut * haut * exp(-max(length(p.xz - float2(0, 18)) - 72.0, 0.0) / 70.0);

    return col * eclaire * exp(-pow(max(length((p.xz - float2(0, 18)) * float2(0.92, 0.86)) - 56.0, 0.0) / 86.0, 2.0));
}
// Ce qu'on voit : lui, le drap, l'air qui luit, et en w ce que lui cache du ciel. pix : tangente d'un pixel de cette passe.
static float4 astS_sortieCorpsRayon(float3 oeil, float3 dir, float temps, float geste, float vie, float pix) {
    float3 o = astS_sVersCorps(oeil), d = astS_sDirCorps(dir), ecartC = float3(0, 60, 5) - o; float devant = max(dot(ecartC, d), 0.0), large = length(ecartC - d * devant);
    float marge = 1.0 - smoothstep(190.0, 260.0, large); if (marge <= 0.0) return float4(0.0);   // loin de lui et de son drap : rien
    float eclaire = 0.35 + 0.65 * vie, t = 1400.0;
    float cri = astS_sPas(1.27, 1.51, geste) * (1.0 - astS_sPas(1.96, 2.26, geste));
    float4 a = length(cross(float3(0, 42, 5) - o, d)) < 78.0 ? astS_sLui(o, d, temps, geste, vie, pix) : float4(0.0);
    float3 col = a.rgb, coeur = mix(float3(0, 43.4, -3.0), float3(0, 46.2, -6.4), cri), tete = mix(float3(0, 59.8, 10.5), float3(0, 73.3, -9.0), cri);   // l'air se contente d'une place moyenne
    if (a.w < 1.0 && d.y < -0.005) col += (1.0 - a.w) * astS_sLeDrap(o, d, temps, geste, vie, t);
    if (a.w > 0.5) t = devant;
    // L'air luit autour de lui, et l'aura s'echappe vers le haut.
    float air = astS_sDiffuse(o, d, t, coeur, 34.0) + 0.6 * astS_sDiffuse(o, d, t, tete, 24.0);
    float3 axe = o + d * max(dot(tete - o, d), 0.0); float hp = axe.y - (coeur.y - 5.0);
    float2 dxz = axe.xz - tete.xz + float2(5.5 * sin(hp * 0.055 - temps * 1.6), 0.0);
    float volute = a.w > 0.5 || dot(dxz, dxz) > 3600.0 || hp < -4.0 ? 0.0 : astS_sBruit(float3(axe.x * 0.075, axe.y * 0.036 - temps * 1.1, axe.z * 0.075)), vol2 = volute <= 0.0 ? 0.0 : astS_sBruit(float3(axe.x * 0.15 + 7.0, axe.y * 0.060 - temps * 1.7, axe.z * 0.13));
    float aura = exp(-dot(dxz, dxz) / 900.0) * smoothstep(-4.0, 30.0, hp) * exp(-max(hp - 20.0, 0.0) / 42.0) * smoothstep(0.25, 0.95, 0.6 * volute + 0.5 * vol2) * (a.w > 0.5 ? 0.15 : 1.0);
    col += float3(0.09, 0.16, 0.40) * air * (a.w > 0.5 ? 0.10 : 0.24) * eclaire;
    col += mix(float3(0.22, 0.46, 0.96), float3(0.68, 0.40, 1.0), saturate(hp / 80.0)) * aura * (0.16 + 0.10 * astS_sVague(temps, 1.15) + 0.12 * cri) * eclaire;
    col += float3(1.0, 0.80, 0.62) * astS_sDiffuse(o, d, t, tete, 12.0) * (0.06 + 0.08 * cri + 0.025 * astS_sVague(temps, 1.0)) * (a.w > 0.5 ? 0.4 : 1.0) * eclaire;
    return float4(col, a.w) * marge;
}

// Grains de lumiere en suspension, vrais points dans l'espace. prof : distance du decor.
static float3 astS_sortiePoussiere(float3 o, float3 d, float prof, float temps, float pix) {
    float3 s = float3(0.0);
    for (int i = 0; i < 6; i++) {                                             // tranches le long du rayon
        float t = 70.0 * pow(1.55, float(i)); if (t > prof) break;
        float pas = 26.0 * pow(1.42, float(i)); float3 p = o + d * t; p.y -= temps * 7.0;
        float3 c = floor(p / pas); int3 id = int3(c) + i * 131; float h = astS_sH(id); if (h < 0.80) continue;
        float3 g = (c + 0.25 + 0.5 * float3(astS_sH(id + 3), astS_sH(id + 7), astS_sH(id + 13))) * pas; g.y += temps * 7.0;
        float3 r = g - o; float b = dot(r, d); if (b > prof || b < 30.0) continue;
        float e = length(r - d * b), w = max(0.22 + 0.35 * h * h, 0.7 * pix * b * 0.5), f = 0.22 / w;
        s += mix(astS_S_ARGENT, astS_S_OR, 0.35 * astS_sH(id + 19)) * exp(-e * e / (w * w)) * f * f * smoothstep(0.80, 1.0, h) * smoothstep(30.0, 90.0, b);
    }
    return s * 0.30;
}

// --- l'etat vibratoire : dans le noir, le son range la poussiere en figures --
static float3 astS_sortieVibration(float2 uv, float q, float temps, float confort) {
    float force = astS_sPas(0.0, 0.10, q) * (1.0 - astS_sPas(0.17, 0.33, q)); if (force < 0.002) return float3(0.0);
    float3 s = float3(0.0); float ecarte = 1.0 + 1.6 * pow(astS_sPas(0.13, 0.36, q), 2.0);
    float tremble = (1.0 - confort) * 0.0022;
    for (int i = 0; i < 4; i++) {
        float n = 58.0 + 31.0 * float(i), plan = 1.0 + 0.16 * float(i); float2 p = astS_sTourne(uv / ecarte * plan, 0.35 + 0.8 * float(i));
        p += tremble * float2(sin(temps * (57.0 + 9.0 * float(i)) + p.y * 20.0), sin(temps * (63.0 - 7.0 * float(i)) + p.x * 20.0));
        float2 c = floor(p * n); int3 id = int3(int2(c), i + 40);
        float2 g = (c + 0.27 + 0.46 * float2(astS_sH(id), astS_sH(id + 9))) / n; float r = length(g), a = atan2(g.y, g.x);
        float f = cos(r * 15.0 - 1.1 * q * 6.0) + 0.85 * cos(6.0 * (a - 0.35 - 0.8 * float(i)) + 0.35 * float(i)) * smoothstep(0.05, 0.6, r) + 0.35 * cos(12.0 * (a - 0.35 - 0.8 * float(i))) * smoothstep(0.4, 1.1, r);
        float dens = exp(-f * f * 7.0) + 0.025; float h = astS_sH(id + 5);
        float w = (0.055 + 0.075 * h * h * h) * (1.0 + 0.16 * float(i)) / n, e = length(p - g);
        s += mix(float3(0.30, 0.34, 0.95), float3(0.62, 0.78, 1.0), h) * exp(-e * e / (w * w)) * dens * (0.15 + h * h) * (0.85 - 0.13 * float(i)) * exp(-r * r * 0.9);
    }
    float r = length(uv); float voile = exp(-r * r * 1.6) * (0.75 + 0.25 * cos(r * 15.0 - 6.6 * q));
    return force * (s * 0.62 + float3(0.0050, 0.0045, 0.020) * voile);
}

// --- composer l'ouverture ---------------------------------------------------
// Presence du couloir en un point : il se condense du fond vers le joueur, comme du givre qui prend.
static float astS_sortieCondense(float3 p, float q) {
    float h = 0.55 * astS_sBruit(p * 0.0065 + 3.0) + 0.30 * astS_sBruit(p * 0.021) + 0.15 * astS_sBruit(p * 0.07);
    float2 e = (p.xz - float2(-20.0, -40.0)) / 520.0;                            // le sol se referme en dernier au-dessus du corps
    float retard = 0.62 * exp(-max(p.z + 512.0, 0.0) / 2600.0) + 0.24 * h + 0.20 * exp(-dot(e, e)) * smoothstep(0.0, -200.0, p.y);
    return astS_sPas(0.0, 0.30, saturate((q - 0.53) / 0.47) * 1.38 - retard);
}
// --- composer la fin --------------------------------------------------------
// Les brins de la corde s'ecartent, l'avalent, et filent autour de lui.
static float4 astS_sGaine(float3 o, float3 d, float p, float temps, float pix, float recul) {
    float ouvre = astS_sPas(0.17, 0.50, p), serre = astS_sPas(0.52, 0.86, p); float4 s = float4(0.0);
    if (p < 0.19) return s;
    for (int i = 0; i < 3; i++) {
        float fi = float(i), R = mix(2.2, 74.0 + 58.0 * fi, pow(ouvre, 1.5)), n = 6.0 + 2.0 * fi, sens = i == 1 ? -1.0 : 1.0;
        float2 axe = float2(0.0, mix(-78.0, 0.0, ouvre)), q = -axe; float a = dot(d.xy, d.xy) + 1e-6, b = dot(q, d.xy), c = dot(q, q) - R * R, det = b * b - a * c;
        if (det <= 0.0) continue; float rd = sqrt(det);
        for (int j = 0; j < 2; j++) {
            float t = (j == 0 ? -b - rd : -b + rd) / a; if (t < 6.0) continue;
            float2 h = q + d.xy * t; float z = d.z * t, ang = atan2(h.y, h.x), zm = z + recul;
            zm = z + recul * 0.22; float libre = 0.45 * sin(zm * 0.0011 + fi * 2.0 + temps * 0.3) + 0.22 * sin(zm * 0.0031 + ang + fi);
            float ph = (ang * n + sens * zm * 0.0026 * n + libre * (1.0 + 0.5 * fi)) / (2.0 * astS_SPI), id = floor(ph + 0.5), u = (ph - id) * 2.0;
            int ii = int(id - n * floor(id / n)); float hz = astS_sH(int3(ii, i, 77));
            float large = mix(0.13, 0.46, serre) * (0.45 + 0.75 * hz) * mix(1.6, 1.0, ouvre);
            // largeur d'un pixel dans cette unite : la perspective fait le reste
            float px = pix * 0.62 * n / astS_SPI * t / max(R, 1.0) * max(1.0, 0.0);
            float w = max(large, px), v = u / w, cov = (1.0 - smoothstep(1.0 - min(px / w, 0.9), 1.0 + min(px / w, 0.9), abs(v))) * large / w;
            if (cov <= 0.0) continue;
            float fin = 1.0 - smoothstep(0.08, 0.4, px / w);
            float val = astS_sBrin(clamp(v, -1.0, 1.0), zm * 0.0042 + hz, fin); val *= val * 1.15; val *= mix(1.0, 0.78 + 0.44 * astS_sBruit2(float2(asin(clamp(v, -1.0, 1.0)) * 9.0 + zm * 0.05, zm * 0.012 + hz * 50.0)), fin);
            float onde = 0.55 + 0.45 * sin(zm * 0.0022 + hz * 6.28 + fi * 2.0);         // la lumiere y court, lente
            float loin = exp(-z / 5200.0) * smoothstep(6.0, 70.0, t);
            float lum = 1.5 * (0.34 + 0.62 * onde * onde) * (0.90 - 0.30 * fi) * loin;
            float al = cov * loin * smoothstep(0.19, 0.30, p) * mix(saturate(lum * (0.02 + 1.3 * val)), 0.96, smoothstep(0.05, 0.55, serre));
            float3 cc = mix(float3(0.36, 0.50, 0.95), astS_S_ARGENT * 1.05, 0.35 + 0.5 * val) * val * lum;
            s.rgb += (1.0 - s.a) * al * cc; s.a += (1.0 - s.a) * al;
        }
    }
    return s;
}

// ═════════════════════════════════════════════════════════════════════════════
// 4. GÉOMÉTRIE SACRÉE ET ÊTRES DE LUMIÈRE (étude « figures »)
// ═════════════════════════════════════════════════════════════════════════════
constant float astF_API = 3.14159265;

struct astF_AFigure { float3 centre; float rayon; float3x3 base; float3 teinte, teinte2; float eclat; };
struct astF_ACadre  { float forme; float3 centre; float2 demi; float coin; float3 teinte, teinte2; float eclat; };
struct astF_AEtre   { float3 pied; float hauteur; float2 cap; float bras, presence; float3 teinte, coeur; };

// --- petits outils -----------------------------------------------------------
static float astF_aH3(int3 p) { uint3 q = uint3(p) * uint3(1597334673u, 3812015801u, 2798796415u); uint n = (q.x ^ q.y ^ q.z) * 1597334673u; return float(n >> 8) * (1.0 / 16777216.0); }
static float astF_aBruit(float3 x) {
    float3 g = floor(x), f = x - g; f = f * f * (3.0 - 2.0 * f); int3 i = int3(g); int2 u = int2(0, 1);
    return mix(mix(mix(astF_aH3(i), astF_aH3(i + u.yxx), f.x), mix(astF_aH3(i + u.xyx), astF_aH3(i + u.yyx), f.x), f.y),
               mix(mix(astF_aH3(i + u.xxy), astF_aH3(i + u.yxy), f.x), mix(astF_aH3(i + u.xyy), astF_aH3(i + u.yyy), f.x), f.y), f.z);
}
static float astF_aMin(float a, float b, float k) { float h = max(k - abs(a - b), 0.0) / k; return min(a, b) - h * h * k * 0.25; }
static float astF_aEll(float3 p, float3 r) { float k = length(p / r); return k * (k - 1.0) / max(length(p / (r * r)), 1e-4); }
static float astF_aCone(float3 p, float3 a, float3 b, float ra, float rb) {
    float3 pa = p - a, ba = b - a; float h = saturate(dot(pa, ba) / dot(ba, ba));
    return length(pa - ba * h) - mix(ra, rb, h);
}
// Pose d'une figure : cap (autour de y), tangage (autour de x), roulis (autour de z), en radians.
static float3x3 astF_astralBase(float cap, float tangage, float roulis) {
    float c = cos(cap), s = sin(cap), a = cos(tangage), b = sin(tangage), e = cos(roulis), f = sin(roulis);
    float3x3 Y = float3x3(float3(c, 0, -s), float3(0, 1, 0), float3(s, 0, c));
    float3x3 X = float3x3(float3(1, 0, 0), float3(0, a, b), float3(0, -b, a));
    float3x3 Z = float3x3(float3(e, f, 0), float3(-f, e, 0), float3(0, 0, 1));
    return Y * X * Z;
}
static float2 astF_aSphere(float3 o, float3 d, float r) {   // entree et sortie ; x > y si le rayon la manque
    float b = dot(o, d), c = b * b - dot(o, o) + r * r;
    if (c <= 0.0) return float2(1.0, 0.0);
    c = sqrt(c); return float2(max(-b - c, 0.0), -b + c);
}

// --- ce que le verre reflete : la clarte du bout du couloir, deux longues lueurs
// de cote, un plafond bleu nuit, et beaucoup de noir. Repere du monde.
static float3 astF_aMonde(float3 d) {
    float3 c = mix(float3(0.006, 0.007, 0.022), float3(0.030, 0.040, 0.110), saturate(0.5 + 0.5 * d.y));
    float fond = saturate(d.z);
    float f2 = fond * fond, f8 = f2 * f2 * f2 * f2;
    c += float3(1.60, 1.18, 0.74) * f8 * f2 + float3(0.16, 0.12, 0.13) * f2;
    float ax = max(abs(d.x), 1e-3);
    float2 q = d.yz / ax;
    float bande = smoothstep(0.62, 0.30, abs(q.x - 0.55)) * smoothstep(1.9, 0.6, abs(q.y + 0.4)) * smoothstep(0.2, 0.6, ax);
    c += (d.x > 0.0 ? float3(0.42, 0.50, 1.05) : float3(0.78, 0.46, 1.00)) * bande;
    float2 h = d.xz / max(d.y, 1e-3);
    c += float3(0.60, 0.78, 1.10) * smoothstep(1.0, 0.45, abs(h.x)) * smoothstep(0.9, 0.3, abs(h.y + 0.5)) * smoothstep(0.1, 0.4, d.y);
    return c;
}
static float3 astF_aNacre(float x) { return float3(0.52, 0.42, 0.60) + float3(0.48, 0.34, 0.40) * cos(2.0 * astF_API * (x + float3(0.0, 0.40, 0.72))); }

// --- la matiere : un tube de verre plein avec un fil de lumiere en son coeur.
// v : du fil vers le rayon, au plus pres. r : rayon du tube. px : un pixel, meme unite.
static float4 astF_aTube(float3 v, float r, float px, float3 d, float3x3 base, float3 teinte, float fil) {
    v -= d * dot(v, d);
    float b = length(v), rv = max(r, 0.70 * px);
    float couv = saturate((rv - b) / px + 0.5) * (r / rv);
    if (couv <= 0.0) return float4(0.0);
    float lis = saturate((rv / px - 0.8) / 3.0);                                                   // tube fin : matiere moyennee, rien ne scintille
    float k = min(b / rv, 0.97), kn = k * mix(0.55, 1.0, lis), ca = sqrt(1.0 - kn * kn);
    float3 u = v / max(b, 1e-5), n = u * kn - d * ca;
    float fr = 1.0 - ca; fr = 0.05 + 0.95 * fr * fr * (1.6 - 0.6 * fr);
    float3 refl = astF_aMonde(base * reflect(d, n)) * (1.0 - 0.85 * kn * kn * kn * kn);
    float3 trav = astF_aMonde(base * normalize(d - u * (2.6 * kn * kn)));                              // le tube est une loupe : il renverse le fond
    float3 c = refl * fr * mix(float3(1.0), 0.45 + 1.1 * astF_aNacre(ca * 1.2 + 0.1), 0.6) * 1.5;
    c += trav * mix(teinte, float3(1.0), 0.15 * lis) * mix(0.26, 0.42, lis) * ca * smoothstep(0.10, 0.60, kn + 0.4 * (1.0 - lis));
    c += mix(teinte, float3(1.0), 0.18 * lis) * fil * exp(-k * k * mix(2.5, 34.0, lis)) * mix(0.30, 1.15, lis);   // le fil de lumiere
    c += teinte * fil * 0.10 * ca;
    return float4(c * couv, (0.50 + 0.42 * k * k) * couv);
}

// Une vitre tres mince : presque rien de face, un reflet nacre de biais.
static float4 astF_aVitre(float3 d, float3 n, float3x3 base, float3 teinte, float plein) {
    if (dot(n, d) > 0.0) n = -n;
    float ca = saturate(-dot(n, d)), fr = 0.04 + 0.96 * pow(1.0 - ca, 4.0);
    float3 c = astF_aMonde(base * reflect(d, n)) * fr * (0.30 + 1.3 * astF_aNacre(ca * 1.9 + 0.15)) * 1.5 + teinte * (0.012 + 0.05 * (1.0 - ca));
    return float4(c, 0.16 + 0.5 * fr) * plein;
}
static void astF_aPose(thread float4& acc, float4 c) { acc += c * (1.0 - acc.a); }

// --- champs de fils : le vecteur du fil le plus proche vers q -----------------
struct astF_AFil { float3 v; float r, m, eclat, peau; };   // peau : distance signee a la membrane du tore

// Unite : le rayon d'un anneau. 19 anneaux inclines, donc vraiment enlaces, et deux cercles.
static astF_AFil astF_aFleurChamp(float3 q, float2 pente) {
    astF_AFil f; f.peau = 1.0; f.r = 0.030; f.m = 0.0; f.eclat = 1.0;
    float rho = length(q.xy); float2 u = q.xy / max(rho, 1e-4);
    float2 e = float2(rho - 3.05, q.z + 0.05); float m2 = dot(e, e);
    f.v = float3(u * e.x, e.y); f.r = 0.062; f.m = 1.0; f.eclat = 0.38;
    e = float2(rho - 3.27, q.z - 0.06); float k = dot(e, e);
    if (k < m2) { m2 = k; f.v = float3(u * e.x, e.y); f.r = 0.024; f.eclat = 0.6; }
    if (rho < 3.25) {
        float j = q.y / 0.8660254, i = q.x - 0.5 * j;
        float3 c = float3(i, j, -i - j), g = round(c), h = abs(g - c);
        if (h.x > h.y && h.x > h.z) g.x = -g.y - g.z; else if (h.y > h.z) g.y = -g.x - g.z;
        float2 c0 = float2(g.x + 0.5 * g.y, 0.8660254 * g.y);
        for (int n = 0; n < 6; n++) {
            float2 v = n < 3 ? float2(n == 0 ? 1.0 : (n == 1 ? 0.5 : -0.5), n == 0 ? 0.0 : 0.8660254)
                             : float2(n == 3 ? -1.0 : (n == 4 ? -0.5 : 0.5), n == 3 ? 0.0 : -0.8660254);
            float2 ce = c0 + v; float dc = dot(ce, ce);
            if (dc > 4.1) continue;
            float2 w = q.xy - ce; float l = max(length(w), 1e-4); w /= l;
            float2 a = float2(l - 1.0, q.z - dot(w, pente)); k = dot(a, a);
            if (k < m2) { m2 = k; f.v = float3(w * a.x, a.y); f.r = 0.040; f.m = 0.25 * dc; f.eclat = 1.35 - 0.20 * dc; }
        }
    }
    return f;
}

// Contour d'une ouverture : s = distance au bord (dehors positif), u = longueur le long du bord.
struct astF_ABord { float s, u, tour; float2 es; };
constant float astF_ASR = 17.0;     // u est mesure la ou naissent les petales, a 17 cm du bord
static astF_ABord astF_aBord(float2 p, thread const astF_ACadre& c) {
    astF_ABord b;
    if (c.forme > 1.5) {                                                          // ronde
        float l = max(length(p), 1e-3); b.es = p / l; b.s = l - c.demi.x;
        float r = c.demi.x + astF_ASR; b.u = atan2(p.y, p.x) * r; b.tour = 2.0 * astF_API * r;
    } else if (c.forme > 0.5) {                                                   // arche : u = 0 au sommet
        float r = c.demi.x + astF_ASR, y1 = c.demi.y - c.demi.x, sg = p.x < 0.0 ? -1.0 : 1.0;
        if (p.y > y1) { float2 w = p - float2(0, y1); float l = max(length(w), 1e-3); b.es = w / l; b.s = l - c.demi.x; b.u = -atan2(w.x, w.y) * r; }
        else { b.es = float2(sg, 0); b.s = abs(p.x) - c.demi.x; b.u = -sg * (0.5 * astF_API * r + y1 - p.y); }
        b.tour = 1e5;
    } else {                                                                      // rectangle a coins ronds
        float2 q = abs(p), k = c.demi - c.coin; float r = c.coin + astF_ASR, Q = k.x + k.y + 0.5 * astF_API * r, u; float2 es;
        if (q.x > k.x && q.y > k.y) { float2 w = q - k; float l = max(length(w), 1e-3); es = w / l; b.s = l - c.coin; u = k.y + atan2(w.y, w.x) * r; }
        else if (q.x - c.demi.x > q.y - c.demi.y) { es = float2(1, 0); b.s = q.x - c.demi.x; u = q.y; }
        else { es = float2(0, 1); b.s = q.y - c.demi.y; u = k.y + 0.5 * astF_API * r + k.x - q.x; }
        b.u = p.x >= 0.0 ? (p.y >= 0.0 ? u : 4.0 * Q - u) : (p.y >= 0.0 ? 2.0 * Q - u : 2.0 * Q + u);
        b.es = es * float2(p.x < 0.0 ? -1.0 : 1.0, p.y < 0.0 ? -1.0 : 1.0); b.tour = 4.0 * Q;
    }
    return b;
}
static float astF_aPas(float tour) { return tour > 9e4 ? 58.0 : tour / (4.0 * round(tour / 232.0)); }   // largeur d'un petale

// Unite : le centimetre. z = 0 est la face du mur ; tout avance vers le joueur (z < 0).
// Pied d'un petale a la longueur u : le point (xy) et la direction du dehors (zw). Chaque petale reste rigide.
static float4 astF_aSocle(float u, float tour, thread const astF_ACadre& c) {
    if (c.forme > 1.5) { float r = c.demi.x + astF_ASR, a = u / r; float2 n = float2(cos(a), sin(a)); return float4(n * r, n); }
    if (c.forme > 0.5) {
        float r = c.demi.x + astF_ASR, y1 = c.demi.y - c.demi.x, m = 0.5 * astF_API * r;
        if (abs(u) < m) { float a = -u / r; float2 n = float2(sin(a), cos(a)); return float4(float2(0, y1) + n * r, n); }
        float sg = u < 0.0 ? 1.0 : -1.0; return float4(sg * r, y1 + m - abs(u), sg, 0.0);
    }
    float r = c.coin + astF_ASR, Q = 0.25 * tour, w = u - tour * floor(u / tour); float2 k = c.demi - c.coin, g = float2(1.0), n, p;
    if (w > 3.0 * Q) { w = tour - w; g.y = -1.0; } else if (w > 2.0 * Q) { w -= 2.0 * Q; g = float2(-1.0); } else if (w > Q) { w = 2.0 * Q - w; g.x = -1.0; }
    float m = 0.5 * astF_API * r;
    if (w < k.y) { n = float2(1, 0); p = float2(k.x + r, w); }
    else if (w < k.y + m) { float a = (w - k.y) / r; n = float2(cos(a), sin(a)); p = k + n * r; }
    else { n = float2(0, 1); p = float2(k.x + k.y + m - w, k.y + r); }
    return float4(p * g, n * g);
}
struct astF_APetale { float2 g; float bord, z, sp; };   // g : du bord du petale vers q (xy) ; bord < 0 : dedans ; sp : hauteur
static astF_APetale astF_aPetale(float2 q, float u, float tour, float pas, int rang, float voisin, thread const astF_ACadre& c) {
    // rang 0 : petits petales devant. rang 1 : grandes arches qui se croisent. rang 2 : pointes du fond.
    float dec = rang == 1 ? 0.5 : 0.0, x = u / pas + dec, i = round(x);
    i += (x < i ? -voisin : voisin);
    float4 so = astF_aSocle((i - dec) * pas, tour, c); float2 n = so.zw, tg = float2(-n.y, n.x), w = q - so.xy;
    float sp = dot(w, n), du = dot(w, tg), sg = du < 0.0 ? -1.0 : 1.0;
    float larg = pas * (rang == 0 ? 0.48 : (rang == 1 ? 0.86 : 0.40)), haut = rang == 0 ? 36.0 : (rang == 1 ? 54.0 : 73.0);
    float kk = max((haut * haut - larg * larg) / (2.0 * larg), 0.0), R = larg + kk;
    float2 e = float2(sp, abs(du) + kk), g; float l = max(length(e), 1e-3);
    astF_APetale r; r.bord = l - R; r.sp = sp;
    if (sp < 0.0) { g = float2(sp, abs(du) - larg); r.bord = max(r.bord, -sp); }
    else if (sp * kk > haut * (abs(du) + kk)) { g = float2(sp - haut, abs(du)); r.bord = max(r.bord, length(g)); }
    else g = e * ((l - R) / l);
    r.g = n * g.x + tg * (g.y * sg);
    float h = max(sp, 0.0) / haut;
    r.z = rang == 0 ? -11.0 - 9.0 * h * h : (rang == 1 ? -7.0 - 6.0 * h * h : -2.5);
    return r;
}
static astF_AFil astF_aCadreChamp(float3 q, thread const astF_ACadre& c, float temps) {
    astF_AFil f; f.peau = 1.0; f.eclat = 0.55; f.m = 0.0;
    astF_ABord b = astF_aBord(q.xy, c);
    float pas = astF_aPas(b.tour); float2 v = float2(b.s - 5.5, q.z + 15.0), w;
    f.r = 4.6; float dm = length(v) - f.r, k;                                       // gros jonc de verre
    w = float2(b.s - 14.5, q.z + 13.0); k = length(w) - 1.7; if (k < dm) { dm = k; v = w; f.r = 1.7; f.m = 0.5; f.eclat = 0.8; }
    f.v = float3(b.es * v.x, v.y);
    if (b.s > 9.0) {
        for (int m = 0; m < 4; m++) {
            int n = m == 3 ? 1 : m; astF_APetale a = astF_aPetale(q.xy, b.u, b.tour, pas, n, m == 3 ? 1.0 : 0.0, c);
            float dz = q.z - a.z, r = n == 0 ? 1.5 : (n == 1 ? 1.25 : 0.9);
            k = sqrt(dot(a.g, a.g) + dz * dz) - r;
            if (k < dm) { dm = k; f.v = float3(a.g, dz); f.r = r; f.m = 0.5 * float(n); f.eclat = 0.75 - 0.2 * float(n); }
        }
        float4 so = astF_aSocle(round(b.u / pas) * pas, b.tour, c);                      // perles de verre, a la pointe des petits petales
        float3 g = float3(q.xy - so.xy - so.zw * 36.5, q.z + 20.5); k = length(g) - 3.8;
        if (k < dm) { dm = k; f.v = g; f.r = 3.8; f.m = 0.0; f.eclat = 1.0; }
    }
    return f;
}

// --- la marche : on suit le rayon de fil en fil, et on s'arrete au plus pres de chacun.
// Chaque croisement est lisse au pixel. Le verre laisse voir ce qui est derriere.
static astF_AFil astF_aChamp(int genre, float3 q, float temps, thread const astF_ACadre& c) {
    if (genre == 0) { float a = temps * 0.11; return astF_aFleurChamp(q, 0.24 * float2(cos(a), sin(a))); }
    
    return astF_aCadreChamp(q, c, temps);
}
static float4 astF_aMarche(int genre, float3 o, float3 d, float t0, float t1, float px, float3x3 base,
                      float3 teinte, float3 teinte2, thread const astF_ACadre& c, float temps, int pas, float dmax, thread float& tt) {
    float4 acc = float4(0.0); float t = t0;
    astF_AFil f = astF_aChamp(genre, o + d * t, temps, c); float g = dot(f.v, d);
    for (int i = 0; i < pas; i++) {
        float L = length(f.v), dt = clamp((genre == 1 ? 0.75 : 0.92) * L, 0.7 * f.r, dmax);
        float tn = t + dt;
        astF_AFil h = astF_aChamp(genre, o + d * tn, temps, c); float gn = dot(h.v, d);
        if (g < 0.0 && gn >= 0.0) {
            float ts = t + dt * g / (g - gn); astF_AFil s = astF_aChamp(genre, o + d * ts, temps, c);
            float p = px * ts;
            if (length(s.v) < max(s.r, 0.7 * p) + 0.5 * p) {
                float4 x = astF_aTube(s.v, s.r, p, d, base, mix(teinte, teinte2, s.m), s.eclat);
                if (acc.a < 0.05) tt = ts;
                astF_aPose(acc, x);
            }
        }
        if (genre == 1 && f.peau * h.peau < 0.0) {                                               // la nappe du tore : une bulle de savon a peine visible
            float3 q = o + d * (t + dt * f.peau / (f.peau - h.peau)); float l = max(length(q.xz), 1e-3), k = 1.0 - 0.53 / l;
            float3 nb = normalize(float3(q.x * k, q.y, q.z * k)); float rs = abs(dot(nb, d));
            float4 x = astF_aVitre(d, nb, base, mix(teinte, teinte2, smoothstep(0.5, 0.1, l)), smoothstep(0.02, 0.30, rs));
            astF_aPose(acc, x * float4(float3(0.62), 0.55));
        }
        t = tn; f = h; g = gn;
        if (t > t1 || acc.a > 0.97) break;
    }
    return acc;
}

// =============================================================================
// LES FIGURES
// =============================================================================

// 1. Fleur de vie : 19 anneaux de verre, chacun incline, qui se traversent en nageant.
static float4 astF_figureFleur(float3 oeil, float3 dir, float tmax, float px, float temps, thread const astF_AFigure& a, thread float& t) {
    float e = a.rayon / 3.32; t = tmax;
    float3 o = (oeil - a.centre) * a.base / e, d = dir * a.base;
    float2 s = astF_aSphere(o, d, 3.40); if (s.x >= s.y || s.x * e > tmax) return float4(0.0);
    float iz = 1.0 / (abs(d.z) < 1e-4 ? 1e-4 : d.z), z1 = (-0.32 - o.z) * iz, z2 = (0.32 - o.z) * iz;
    float t0 = max(s.x, min(z1, z2)), t1 = min(min(s.y, max(z1, z2)), tmax / e);
    if (t0 >= t1) return float4(0.0);
    astF_ACadre c; c.forme = 0.0; float tt = 1e9;
    float4 r = astF_aMarche(0, o, d, t0, t1, px, a.base, a.teinte, a.teinte2, c, temps, 34, 0.7, tt);
    float tp = -o.z * iz;                                                         // lames de verre dans les petales
    if (tp > 0.0 && tp * e < tmax) {
        float2 q = o.xy + d.xy * tp; float n = 0.0, p = px * tp / max(abs(d.z), 0.15); float2 bo = float2(0.0);
        float j = round(q.y / 0.8660254);
        for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++) {
            float jj = j + float(y), ii = round(q.x - 0.5 * jj) + float(x); float2 ce = float2(ii + 0.5 * jj, 0.8660254 * jj);
            if (dot(ce, ce) > 4.1) continue;
            float l = length(q - ce), k = saturate((1.0 - l) / p + 0.5); n += k; bo += k * (q - ce) * exp(-7.0 * (1.0 - l));
        }
        float rho = length(q), dans = saturate((3.05 - rho) / p + 0.5);
        float plein = dans * (n < 0.5 ? 0.5 * n : (n > 2.5 && n < 3.5 ? 1.0 : 0.55));
        float3 nn = normalize(float3(-0.05 * q + 1.5 * bo * (d.z > 0.0 ? 1.0 : -1.0), 1.0));
        astF_aPose(r, astF_aVitre(d, nn, a.base, mix(a.teinte2, a.teinte, saturate(1.2 - 0.45 * rho)), plein) * float4(float3(2.6), 1.0));
        r.rgb += mix(a.teinte, a.teinte2, 0.3) * dans * 0.050 * exp(-rho * rho * 0.9) * (1.0 - r.a);
    }
    if (tt < 1e8) t = tt * e;
    return r * float4(float3(a.eclat), min(a.eclat, 1.0));
}

// 2. Double tetraedre : deux blocs de verre qui tournent en sens contraire autour du meme axe.
static float4 astF_figureMerkaba(float3 oeil, float3 dir, float tmax, float px, float temps, thread const astF_AFigure& a, thread float& t) {
    float e = a.rayon; t = tmax;
    float3 o = (oeil - a.centre) * a.base / e, d = dir * a.base;
    float2 s = astF_aSphere(o, d, 1.04); if (s.x >= s.y || s.x * e > tmax) return float4(0.0);
    float4 cou[16]; float pos[16]; int nb = 0;
    float prox = max(length(o + d * max(-dot(o, d), 0.0)), 0.0);
    for (int k = 0; k < 2; k++) {
        float an = temps * (k == 0 ? 0.10 : -0.10) + float(k) * astF_API, ca = cos(an), sa = sin(an), h = k == 0 ? 1.0 : -1.0;
        float3x3 R = float3x3(float3(ca, 0, sa), float3(0, h, 0), float3(-sa, 0, ca));     // vers le repere du tetraedre
        float3 p = R * o, w = R * d; float3x3 B = a.base * transpose(R);
        float3 S[4]; S[0] = float3(0, 1, 0); S[1] = float3(0.942809, -0.333333, 0);
        S[2] = float3(-0.471405, -0.333333, 0.816497); S[3] = float3(-0.471405, -0.333333, -0.816497);
        float3 ta = k == 0 ? a.teinte : a.teinte2;
        float te = -1e9, ts = 1e9; float3 ne = float3(0), ns = float3(0);                    // les quatre faces
        for (int i = 0; i < 4; i++) {
            float3 n = -S[i]; float den = dot(n, w), dis = 0.333333 - dot(n, p);
            if (den < -1e-5) { float x = dis / den; if (x > te) { te = x; ne = n; } }
            else if (den > 1e-5) { float x = dis / den; if (x < ts) { ts = x; ns = n; } }
        }
        if (te < ts && te > 0.0) {
            float ep = ts - te, co = saturate(-dot(ne, w)), fr = 0.05 + 0.95 * pow(1.0 - co, 4.0);
            float3 q1 = p + w * te, q2 = p + w * ts;
            float3 r1 = astF_aMonde(B * normalize(reflect(w, ne) + 0.55 * q1));
            float3 dd = refract(w, ne, 0.64), pt = q1, clair = float3(0.0); float long_ = 0.0, reste = 1.0; int der = -1;
            for (int j = 0; j < 3; j++) {                                                    // la lumiere rebondit de face en face, comme dans un cristal
                float x1 = 1e9; float3 n1 = float3(0); int ici = -1;
                for (int i = 0; i < 4; i++) { float den = dot(-S[i], dd); if (den > 1e-4) { float x = (0.333333 + dot(S[i], pt)) / den; if (x > -1e-3 && x < x1 && i != der) { x1 = max(x, 0.0); n1 = -S[i]; ici = i; } } }
                if (x1 > 1e8) { clair += reste * exp(-long_ * (1.05 - ta) * 1.1) * astF_aMonde(B * dd); break; }
                pt += dd * x1; long_ += x1;
                float3 so = refract(dd, -n1, 1.5); float f1 = dot(so, so) < 0.1 ? 1.0 : 0.12 + 0.6 * pow(1.0 - saturate(dot(dd, n1)), 3.0);
                float bz = exp(-60.0 * pow(1.0 - length(pt), 2.0));
                clair += reste * exp(-long_ * (1.05 - ta) * 1.1) * ((1.0 - f1) * astF_aMonde(B * normalize(so + 0.45 * pt + 1e-4)) + ta * 0.05 * bz + ta * 0.10 * exp(-5.0 * dot(pt, pt)));
                reste *= f1; dd = reflect(dd, n1); der = ici;
            }
            float grad = exp(-4.0 * dot(q1, q1));                                            // la lumiere du coeur gagne les faces
            float3 cf = r1 * fr * (0.35 + 1.2 * astF_aNacre(co * 1.3 + 0.35 * length(q1) + 0.2 * float(k))) * 1.6;
            cf += clair * 0.42 + ta * 0.10 * grad;
            cou[nb] = float4(cf, 0.34 + 0.16 * saturate(ep) + 0.45 * fr); pos[nb++] = te;
                        cou[nb] = float4(ta * (0.008 + 0.05 * exp(-4.0 * dot(q2, q2))), 0.10); pos[nb++] = ts;
        }
        for (int i = 0; i < 6; i++) {                                                        // les six aretes
            int ia = i < 3 ? 0 : (i == 5 ? 2 : 1), ib = i < 3 ? i + 1 : (i == 3 ? 2 : 3);
            float3 A = S[ia], u = S[ib] - A, wo = p - A;
            float uu = dot(u, u), ud = dot(u, w), uo = dot(u, wo), wd = dot(w, wo), den = uu - ud * ud;
            float h1 = saturate(den > 1e-5 ? (uo - ud * wd) / den : 0.0), tr = h1 * ud - wd;
            float3 v = p + w * tr - A - u * h1; float r = 0.0115, pp = px * tr;
            if (tr > 0.0 && dot(v, v) < pow(max(r, pp) + pp, 2.0) && nb < 16) {
                float4 x = astF_aTube(v, r, pp, w, B, ta, 0.22 + 0.8 * exp(-3.0 * dot(p + w * tr, p + w * tr)));
                if (x.a > 0.0) { cou[nb] = x; pos[nb++] = tr; }
            }
        }
    }
    for (int i = 1; i < nb; i++) { float4 c = cou[i]; float x = pos[i]; int j = i - 1; while (j >= 0 && pos[j] > x) { cou[j + 1] = cou[j]; pos[j + 1] = pos[j]; j--; } cou[j + 1] = c; pos[j + 1] = x; }
    float4 r = float4(0.0);
    for (int i = 0; i < nb; i++) if (pos[i] * e < tmax) astF_aPose(r, cou[i]);
    if (nb > 0) t = min(tmax, pos[0] * e);
    float bord = saturate((1.04 - prox) * 6.0);                                              // le coeur : une lueur sans contour
    r.rgb += mix(a.teinte, float3(1.0, 0.93, 0.82), 0.6) * (0.60 * exp(-prox * prox * 70.0) + 0.10 * exp(-prox * prox * 9.0)) * bord * (nb > 0 ? 1.0 : 0.6);
    return r * float4(float3(a.eclat), min(a.eclat, 1.0));
}

// 4. Mandala qui encadre une ouverture : rectangulaire, en arche ou ronde.
static float4 astF_figureCadre(float3 oeil, float3 dir, float tmax, float px, float temps, thread const astF_ACadre& c, thread float& t) {
    t = tmax; float3 o = oeil - c.centre;
    if (dir.z < 1e-3 || o.z > -30.0) return float4(0.0);
    float t0 = (-26.0 - o.z) / dir.z, t1 = min(-o.z / dir.z, tmax);
    if (t0 >= t1) return float4(0.0);
    float2 m = o.xy + dir.xy * (0.5 * (t0 + t1)); float de = 0.5 * (t1 - t0) * length(dir.xy);
    astF_ABord b = astF_aBord(m, c);
    if (b.s < -4.0 - de || b.s > 96.0 + de) return float4(0.0);
    if (c.forme > 0.5 && c.forme < 1.5 && m.y < -c.demi.y - de) return float4(0.0);
    float3x3 id = float3x3(1.0); float tt = 1e9;
    float4 r = astF_aMarche(2, o, dir, t0, t1, px, id, c.teinte, c.teinte2, c, temps, 30, 14.0, tt);
    float tp = (-3.0 - o.z) / dir.z; float2 q = o.xy + dir.xy * tp; b = astF_aBord(q, c);         // lames de verre entre les fils
    float pas = astF_aPas(b.tour), p = px * tp;
    if (b.s > 0.0 && b.s < 92.0 && tp < tmax) {
        float2 eu = float2(-b.es.y, b.es.x);
        for (int m = 0; m < 4; m++) {
            int n = m < 2 ? m : m - 1; astF_APetale a = astF_aPetale(q, b.u, b.tour, pas, n, m == 2 ? 1.0 : 0.0, c); float de2 = saturate(-a.bord / p + 0.5);
            if (de2 <= 0.0) continue;
            float2 g = a.g / max(length(a.g), 1e-3); float cr = exp(a.bord * 0.16);                // bombe comme un petale souffle
            float3 nn = normalize(float3(g * -cr * 1.1 + b.es * 0.012 * (b.s - 40.0) + eu * 0.18 * sin(dot(g, eu) * 3.0), -1.0));
            float3 te = n == 0 ? c.teinte : (n == 1 ? mix(c.teinte, c.teinte2, 0.6) : c.teinte2);
            float4 g4 = astF_aVitre(dir, nn, id, te, de2);
            g4.rgb += te * te * de2 * (0.13 * exp(-(b.s - 17.0) * 0.06) + 0.07 * cr * cr);
            g4.a = max(g4.a, 0.45 * de2); astF_aPose(r, g4);
        }
        r.a = max(r.a, 0.45 * smoothstep(92.0, 40.0, b.s) * smoothstep(0.0, 4.0, b.s));                // ombre douce sur le mur
    }
    if (tt < 1e8) t = tt;
    return r * float4(float3(c.eclat), min(c.eclat, 1.0));
}

// =============================================================================
// L'ETRE DE LUMIERE
// =============================================================================
// Repere du corps : 100 unites de haut, y = 0 au bas du voile, le visage vers -z.
struct astF_ACorps { float3 coude, poignet, dirMain, largMain, dosMain; };
static astF_ACorps astF_aCorpsPose(float bras, float temps) {
    astF_ACorps c; float b = smoothstep(0.0, 1.0, bras), v = 0.35 * sin(temps * 0.4);
    c.coude = mix(float3(11.4, 63.0, 1.4), float3(21.3, 76.3, -2.2), b) + float3(0, v, 0);
    c.poignet = mix(float3(9.0, 50.5, -5.2), float3(34.6, 80.2, -7.0), b) + float3(0.3 * v, 1.6 * v, 0);
    c.dirMain = normalize(mix(float3(-0.42, -0.85, -0.30), float3(0.86, 0.42, -0.30), b));
    float3 paume = normalize(mix(float3(-0.55, 0.05, 0.80), float3(-0.10, 0.45, -1.0), b));
    c.largMain = normalize(cross(c.dirMain, paume)); c.dosMain = cross(c.largMain, c.dirMain);
    return c;
}
static float astF_aMainLum(float3 h) {
    float d = astF_aEll(h - float3(0, 0, 2.4), float3(1.55, 0.62, 2.7));
    for (int i = 0; i < 4; i++) {
        float u = float(i) - 1.5, L = 3.9 - 0.45 * abs(u - 0.2);
        float3 a = float3(u * 0.74, 0.0, 4.2 - 0.15 * u * u), b = a + float3(u * 0.13, -0.10, 1.0) * L * 0.55, c = b + float3(u * 0.03, -0.32, 0.95) * L * 0.48;
        d = astF_aMin(d, astF_aCone(h, a, b, 0.42, 0.34), 0.35); d = astF_aMin(d, astF_aCone(h, b, c, 0.34, 0.16), 0.2);
    }
    return astF_aMin(d, astF_aCone(h, float3(1.0, 0.0, 1.0), float3(2.7, -0.55, 3.9), 0.52, 0.22), 0.7);
}
static float astF_aCorpsDist(float3 q, thread const astF_ACorps& c, bool fin) {
    float3 a = float3(abs(q.x), q.yz);
    float3 t = q - float3(0, 92.4, -0.7); t.x *= 1.0 + 0.045 * max(-t.y, 0.0);                   // tete, plus fine vers le menton
    float d = astF_aEll(t, float3(3.45, 5.2, 4.2));
    d = astF_aMin(d, astF_aCone(q, float3(0, 88.6, 0.3), float3(0, 81.5, 0.7), 1.55, 1.95), 1.8);
    d = astF_aMin(d, astF_aCone(a, float3(0.8, 81.6, 0.8), float3(7.8, 78.0, 0.5), 1.6, 2.05), 3.6);       // epaules
    d = astF_aMin(d, astF_aEll(q - float3(0, 71.5, 0.2), float3(6.9, 11.0, 4.5)), 3.5);                    // buste
    d = astF_aMin(d, astF_aEll(q - float3(0, 56.0, 0.2), float3(5.1, 13.0, 3.9)), 5.0);
    float pl = 0.32 * sin(atan2(q.z, q.x) * 9.0 + q.y * 0.05) * smoothstep(52.0, 25.0, q.y);     // robe de lumiere, plis tres doux
    d = astF_aMin(d, (astF_aCone(q * float3(1, 1, 1.25), float3(0, 50.0, 0.3), float3(0, -2.0, 3.0), 4.7, 8.2) - pl) * 0.85, 5.0);
    float ar = astF_aCone(a, float3(8.6, 77.6, 0.5), c.coude, 2.15, 1.35);
    ar = astF_aMin(ar, astF_aCone(a, c.coude, c.poignet, 1.38, 0.86), 0.9);
    float3 w = a - c.poignet, h = float3(dot(w, c.largMain), dot(w, c.dosMain), dot(w, c.dirMain));
    float mb = length(h - float3(0, 0, 4.0)) - 5.6;
    ar = astF_aMin(ar, fin && mb < 1.5 ? astF_aMainLum(h) : astF_aEll(h - float3(0, 0, 3.6), float3(1.7, 0.8, 4.6)), 0.8);
    return astF_aMin(d, ar, 1.6);
}

static float4 astF_figureEtre(float3 oeil, float3 dir, float tmax, float px, float temps, thread const astF_AEtre& a, thread float& t) {
    float e = a.hauteur * 0.01; t = tmax;
    float3 v = (oeil - a.pied) / e; float2 r = a.cap;                                            // r = (cos, sin) du cap
    float3 o = float3(v.x * r.x - v.z * r.y, v.y, v.x * r.y + v.z * r.x), d = float3(dir.x * r.x - dir.z * r.y, dir.y, dir.x * r.y + dir.z * r.x);
    // Boite du corps, avec la marge de son aura.
    float lx = mix(24.0, 52.0, saturate(a.bras)); float3 bm = float3(-lx, -6.0, -26.0), bM = float3(lx, 106.0, 14.0);
    float3 id = 1.0 / select(d, float3(1e-5), abs(d) < 1e-5), n1 = (bm - o) * id, n2 = (bM - o) * id;
    float3 lo = min(n1, n2), hi = max(n1, n2);
    float t0 = max(max(lo.x, lo.y), max(lo.z, 0.0)), t1 = min(min(hi.x, hi.y), min(hi.z, tmax / e));
    if (t0 >= t1 || a.presence <= 0.0) return float4(0.0);
    float pp = px * t0; bool fin = pp < 0.62; float pres = smoothstep(0.62, 0.34, pp); int pas = fin ? 88 : 30;   // pres : de la clarte unie au loin au detail, sans saut
    astF_ACorps c = astF_aCorpsPose(a.bras, temps);
    float s = t0, dmin = 1e9, sm = t0; float3 lum = float3(0.0); float op = 0.0; bool peau = false;
    float mou = max(0.22, 0.8 * pp);
    for (int i = 0; i < pas && s < t1; i++) {
        float3 q = o + d * s; q.x -= 0.5 * sin(temps * 0.35 + q.y * 0.02) * smoothstep(60.0, 0.0, q.y);
        float D = astF_aCorpsDist(q, c, fin);
        if (D < dmin) { dmin = D; sm = s; }
        float net = smoothstep(2.0, 50.0, q.y);                                                  // le bas se defait en voile
        float dt = clamp(D * (fin && D < 6.0 ? 0.42 : 0.85), fin ? 0.55 : 1.3, 12.0);
        float fib = 0.5, fi = 0.5;
        if (D < 7.0 && fin) {                                                                           // des fils de lumiere qui montent, sans fin
            float mo = max(D, 0.0) * 0.25;
            fib = astF_aBruit(float3(q.x * 0.95, (q.y + mo * q.y * 0.02) * 0.075 - temps * 0.30, q.z * 0.95));
            fib = 0.55 * fib + 0.45 * astF_aBruit(float3(q.x * 2.5 + 9.0, q.y * 0.16 - temps * 0.55, q.z * 2.5));
            fi = mix(0.5, smoothstep(0.36, 0.70, fib), pres);
        }
        lum += a.teinte * exp(-max(D, 0.0) * 0.50) * (0.003 + 0.022 * fi * fi) * dt * smoothstep(-6.0, 30.0, q.y) * (1.0 - op);   // aura
        float D2 = D + (1.0 - net) * 1.6;
        float den = saturate(0.5 - D2 / (2.0 * mou));
        if (den > 0.0) {
            den *= mix(fi * 0.8, 1.0, net) * smoothstep(-4.0, 26.0, q.y);
            if (!peau && den > 0.02 && fin) {                                                           // la peau : une seule fois, a l'entree
                peau = true; float2 h = float2(0.12, -0.12) * max(1.0, 2.0 * pp);
                float3 n = normalize(h.xyy * astF_aCorpsDist(q + h.xyy, c, fin) + h.yyx * astF_aCorpsDist(q + h.yyx, c, fin) + h.yxy * astF_aCorpsDist(q + h.yxy, c, fin) + h.xxx * astF_aCorpsDist(q + h.xxx, c, fin));
                float bo = 1.0 - saturate(-dot(n, d)); float li = bo * bo * bo;
                lum += (a.teinte * (0.02 + 0.42 * li) + float3(0.9, 0.85, 1.0) * 0.16 * li * li + mix(a.teinte, a.coeur, 0.5) * 0.09 * (0.5 + 0.5 * n.y) * (0.5 + 0.5 * n.y)) * net * pres;
                op += (0.22 + 0.40 * li) * net * pres; t = s * e;
            }
            float prof = 0.75;
            float3 dc = (q - float3(0, 73.0, 0)) / float3(5.2, 7.0, 6.0); float coe = exp(-dot(dc, dc));
            float3 dt2 = (q - float3(0, 92.5, 0)) / float3(4.0, 5.0, 6.0); float te = exp(-dot(dt2, dt2));
            float axe = exp(-q.x * q.x * 0.30) * smoothstep(8.0, 70.0, q.y) * smoothstep(96.0, 82.0, q.y);
            float3 L = a.teinte * (0.008 + 0.085 * fi * fi) * (0.35 + 0.9 * prof) + a.coeur * (0.200 * coe + 0.075 * te + 0.022 * axe) * (0.40 + 0.90 * fi);
            float da = saturate(den * dt * 0.11);
            L = mix(L * 1.7 + a.teinte * 0.060 + 0.012, L, pres); if (!fin && op <= 0.0) t = s * e;                  // au loin : une clarte unie
            lum += L * den * dt * (1.0 - op); op += da * (1.0 - op);
            if (op > 0.96) break;
        }
        s += dt;
    }
    float bord = smoothstep(0.0, 6.0, min(min(o.y + d.y * sm + 6.0, 106.0 - o.y - d.y * sm), lx - abs(o.x + d.x * sm)));
    return float4(lum * bord, saturate(op)) * a.presence;
}

// Les trois etres qui veillent. sommet : 0 = ils regardent du fond, 1 = ils sont la et ouvrent les bras.
static astF_AEtre astF_etreVeilleur(int rang, float sommet, float zLoin, float zPres, float temps) {
    astF_AEtre a; float k = smoothstep(0.0, 1.0, saturate(sommet)), x = rang == 0 ? 0.0 : (rang == 1 ? -1.0 : 1.0);
    float recul = rang == 0 ? 0.0 : (rang == 1 ? 210.0 : 270.0);
    a.pied = float3(x * mix(190.0, 318.0, k), -262.0 + 4.0 * sin(temps * 0.3 + float(rang) * 2.1), mix(zLoin, zPres, k) + recul);
    a.hauteur = rang == 0 ? 450.0 : (rang == 1 ? 405.0 : 425.0);
    float cp = -x * mix(0.05, 0.30, k); a.cap = float2(cos(cp), sin(cp));
    a.bras = smoothstep(0.45, 1.0, sommet) * (rang == 0 ? 1.0 : 0.62); a.presence = 1.0;
    a.teinte = rang == 2 ? float3(0.62, 0.60, 1.00) : float3(0.55, 0.68, 1.00); a.coeur = float3(1.0, 0.82, 0.56);
    return a;
}


// ═════════════════════════════════════════════════════════════════════════════
// 5. CE QUE LE JEU APPELLE
// ═════════════════════════════════════════════════════════════════════════════

// ── Le ciel et la clarté du bout. ────────────────────────────────────────────
// La clarté : un coeur doux, puis de longs rayons lents, jamais un disque blanc.
static float3 astClarte(float3 d,float temps){
    const float r2=2.f*(1.f-saturate(d.z));
    const float a=atan2(d.y,d.x);
    const float rayons=.80f+.20f*sin(a*7.f+temps*.050f)*sin(a*11.f-temps*.037f);
    return AST_CLARTE*(.40f*exp(-r2/.00020f)+.27f*exp(-r2/.0011f))
          +float3(1.f,.70f,.52f)*.17f*rayons*exp(-r2/.0045f)
          +float3(.62f,.40f,.72f)*.070f*mix(1.f,rayons,.7f)*exp(-r2/.034f);
}
// Les nuages du ciel : larges, sombres, sans contour dur ni couleur criarde.
static float3 astNuees(float3 d,float temps,int fin){
    const float3 c=astA_nebuleuse(d,temps+200.f,fin);
    const float l=tripLum(c);
    return mix(float3(l),c,.80f)*(1.75f/(1.f+4.f*l))+float3(.0016f,.0030f,.0085f);
}
float3 astralCiel(float3 regard,constant TripU& t){
    const float3 d=astHaut(regard);
    float3 c=astNuees(d,t.horloge,4)*.60f;
    // Le ciel porte la teinte de l'endroit du voyage.
    const float l=tripLum(c);
    const float3 vive=astVive(astChakra(t.chemin+2500.f));
    c=mix(c,vive*l*1.5f,.20f);
    const float voile=1.f-.6f*smoothstep(.02f,.14f,l);
    const float pas=t.reglages.y;
    c+=voile*(astA_etoiles(d,31.f,.42f,pas,1.5f)+astA_etoiles(d.yzx,89.f,.36f,pas,.50f));
    // Très loin en dessous, la petite lumière de l'endroit qu'il a quitté.
    c+=astA_foyer(d,normalize(float3(-.42f,-.36f,.86f)));
    return c+astClarte(d,t.horloge);
}
float astralLointain(float distance){return smoothstep(3400.f,8200.f,distance);}

// ── Le couloir. ──────────────────────────────────────────────────────────────
// Les parois s'en vont panneau par panneau, par groupes : 0 en place, 1 parti. Tout un panneau part
// ensemble : on lit sa distance en son milieu.
static float astParti(float2 k,float2 taille,float graine,float origine){
    const float ouvert=mix(.30f,.74f,smoothstep(700.f,4300.f,(k.x+.5f)*taille.x-origine));
    const float groupe=smoothstep(.18f,.82f,tripBruit((k+.5f)*taille*float2(.0021f,.0040f)+graine*17.3f)),seul=tripHash(k+graine*7.f);
    return smoothstep(0.f,.16f,ouvert*1.10f-.06f-(.86f*groupe+.14f*seul));
}
// x : part du trou à cet endroit, bords adoucis ; y : distance au panneau encore en place le plus proche, cm.
static float2 astTrou(float2 u,float2 taille,float graine,float origine,float grain){
    const float2 k=floor(u/taille),q=u-(k+.5f)*taille;
    const float ici=astParti(k,taille,graine,origine);
    if(ici<=.001f)return float2(0.f,1e3f);
    const float2 cote=select(float2(-1.f),float2(1.f),q>=0.f),b=.5f*taille-abs(q);
    const float px=1.f-astParti(k+float2(cote.x,0.f),taille,graine,origine),py=1.f-astParti(k+float2(0.f,cote.y),taille,graine,origine);
    const float d=min(mix(1e3f,b.x,step(.5f,px)),mix(1e3f,b.y,step(.5f,py)));
    const float net=saturate((d-1.5f)/max(grain,.5f)+.5f);
    return float2(ici*mix(net,1.f,smoothstep(20.f,60.f,grain)),d);
}
// Un panneau parti, vu par le trou : il flotte dehors et tourne lentement. 0 rien ; de 1 à 2 plus clair au bord.
static float astDebris(float2 u,float2 taille,float graine,float origine,float grain,float temps){
    const float2 k=floor(u/taille);
    const float h=tripHash(k+graine*3.7f+41.f);
    if(h>.42f||astParti(k,taille,graine,origine)<.5f)return 0.f;
    const float a=(h/.42f-.5f)*1.5f+temps*(h>.21f?.050f:-.040f);
    float2 w=u-(k+.5f)*taille-7.f*float2(sin(temps*.17f+h*60.f),cos(temps*.13f+h*90.f));
    w=float2(cos(a)*w.x-sin(a)*w.y,sin(a)*w.x+cos(a)*w.y);
    const float2 z=float2(36.f,28.f*(.62f+.38f*sin(temps*.21f+h*70.f)))-abs(w);   // il bascule : sa hauteur change
    const float d=min(z.x,z.y);
    return saturate(d/grain+.5f)*(1.f+exp(-max(d,0.f)/max(1.6f,grain))*min(1.f,1.8f/grain));
}
float3 astralSurface(TripPoint p,float3 jeu,constant TripU& t){
    if(t.sortie<.5f&&t.confort<.5f)return jeu;                      // début de l'ouverture : le couloir ne se voit pas encore
    const float zc=p.repos.z+p.chemin,avance=p.repos.z-t.vitre.z;
    const float3 teinte=astChakra(zc),vive=astVive(teinte);
    // Lumière sans source : la matière du jeu luit par grandes nappes lentes, d'elle-même.
    const float vie=smoothstep(.20f,.80f,astA_bruit(float3(p.repos.xy*.0040f,zc*.0028f)+float3(0.f,.040f,.026f)*t.horloge));
    float3 c=jeu*mix(.92f,1.26f,vie)*mix(float3(1.f),vive,.10f);
    c+=(teinte*.35f+float3(.010f,.020f,.050f))*(.020f+.045f*vie)*exp(-p.distance/5200.f);
    if(p.sorte<=2&&abs(p.normale.z)<.7f){ // pas la tranche d'un mur : au recul, elle ferait un cadre blanc
        const float d=p.sorte==0?p.demi.y-abs(p.repos.y):p.demi.x-abs(p.repos.x);
        // L'arête où deux parois se rejoignent éclaire ses voisines.
        c*=1.f+.55f*exp(-d/38.f);
        const float fil=exp(-max(d-2.f,0.f)/max(1.8f,1.2f*p.grain))*min(1.f,2.2f/max(p.grain,1.f));
        c+=mix(AST_ARGENT,vive,.35f)*(.26f*fil+.022f*exp(-d/60.f))*exp(-p.distance/4600.f);
        float ciel=0.f,cadre=0.f,tranche=0.f,dehors=0.f;
        if(p.sorte<2){
            const float2 taille=float2(115.5f,p.sorte==0?p.demi.y/3.f:p.demi.x*.25f);
            const float2 u=float2(zc,p.sorte==0?p.repos.y+p.demi.y:p.repos.x+p.demi.x);
            const float vers=max(p.sorte==0?abs(p.regard.x):abs(p.regard.y),.05f);
            const float2 fuite=float2(p.regard.z,p.sorte==0?p.regard.y:p.regard.x)/vers;
            const float graine=p.sorte==1?7.f:p.repos.x>0.f?3.f:5.f,origine=t.vitre.z+p.chemin;
            const float2 v=astTrou(u,taille,graine,origine,p.grain);
            ciel=v.x;
            if(ciel>.002f){
                cadre=ciel*exp(-max(v.y-1.5f,0.f)/max(1.1f,.8f*p.grain))*min(1.f,1.6f/max(p.grain,1.f));
                // Les joints de la vitre : un fil très fin tous les panneaux, pour lire le plan où la boule rebondit.
                const float2 j=.5f*taille-abs(u-(floor(u/taille)+.5f)*taille);
                cadre=max(cadre,ciel*.34f*exp(-min(j.x,j.y)/max(.9f,.7f*p.grain))*min(1.f,1.2f/max(p.grain,1.f)));
                if(p.grain<26.f){
                    // La paroi a 12 cm d'épaisseur : le regard qui entre de biais touche la tranche d'un voisin.
                    tranche=(1.f-astTrou(u+fuite*12.f,taille,graine,origine,p.grain).x)*(1.f-smoothstep(12.f,26.f,p.grain));
                    dehors=astDebris(u+fuite*95.f,taille,graine,origine,p.grain*1.3f,t.horloge);
                    if(dehors<=0.f)dehors=.62f*astDebris(u+fuite*310.f,taille,graine+2.f,origine,p.grain*1.9f,t.horloge);
                }
            }
        }else{
            // Le sol ne part pas : au loin, il devient un verre sombre sur le ciel.
            const float n=astA_bruit(float3(p.repos.x*.0060f,zc*.0032f,4.f));
            ciel=mix(.30f+.10f*n,.88f,smoothstep(.25f,.75f,smoothstep(500.f,3600.f,avance)*1.35f-.45f*n));
        }
        if(ciel>.002f){
            float3 vu=astralCiel(p.regard,t);
            if(dehors>0.f)vu=mix(vu,c*.40f+(teinte+AST_ARGENT)*.012f+AST_ARGENT*.17f*max(dehors-1.f,0.f),.95f*min(dehors,1.f));
            // Une vitre mince ferme le trou : la paroi est toujours là, les ondes de la boule y passent.
            const float rasant=pow(1.f-saturate(abs(dot(p.normale,p.regard))),4.f);
            vu=vu*(1.f-.35f*rasant)+c*(p.sorte==2?.16f:.10f+.20f*rasant);
            vu=mix(vu,c*.42f+AST_ARGENT*.030f*(.4f+.6f*vie),tranche);
            c=mix(c,vu,ciel);
        }
        c+=mix(AST_ARGENT,vive,.30f)*(.17f*cadre*exp(-p.distance/3600.f));
        if(p.sorte==2&&t.penombre>.002f&&t.sortie>.99f&&p.distance<1900.f){
            // La corde tendue éclaire le sol où elle s'enfonce.
            const astS_SortieVue s=astS_sVue(float3(p.oeil.x,-abs(p.oeil.y),p.oeil.z-t.vitre.z),0.f,0.f,0.f,1.96f);
            const astS_Corde k=astS_cordeJeu(s,t.horloge,t.penombre);
            c+=astS_cordeLueur(astHaut(p.repos-float3(0.f,0.f,t.vitre.z)),float3(0.f,1.f,0.f),k)*t.penombre*(.10f+1.6f*c);
        }
    }else if(p.sorte<=4){
        // Cloisons et obstacles : un bord clair là où la surface fuit le regard.
        const float fuite=1.f-abs(dot(p.normale,p.regard));
        c+=mix(AST_ARGENT,vive,.35f)*(.15f*pow(fuite,3.f)*exp(-p.distance/4800.f));
        for(int i=0;i<2;++i){
            const float4 o=t.cloison[i];
            if(o.w<-.5f)continue;
            const float fond=p.repos.z-o.z;
            if(fond<-6.f||fond>t.baie[i].z+60.f)continue;
            if(abs(p.normale.z)<.6f){
                // La tranche de l'ouverture : la lumière y entre par l'avant et s'y éteint.
                c+=mix(AST_CLARTE,AST_ARGENT,.6f)*(.16f*exp(-max(fond,0.f)/16.f)+.030f)*exp(-p.distance/5200.f);
                continue;
            }
            // Aura autour de l'ouverture : le passage se voit de loin.
            const float2 q=abs(p.repos.xy-o.xy),b=t.baie[i].xy;
            const float d=o.w>1.5f?max(0.f,(q.x/b.x+q.y/b.y-1.f)*min(b.x,b.y)*.7f):o.w>.5f?max(0.f,(length(q/b)-1.f)*min(b.x,b.y)):
                          length(max(q-b,0.f));
            c*=1.f+.80f*exp(-d/60.f);
            c+=mix(AST_CLARTE,AST_ARGENT,.55f)*(.30f*exp(-d/max(2.4f,1.2f*p.grain))+.035f*exp(-d/40.f))*exp(-p.distance/5200.f);
        }
    }
    // L'air : la clarté du bout y diffuse, la teinte de l'endroit aussi.
    const float air=1.f-exp(-pow(min(p.distance,8000.f)/9500.f,1.35f)),r2=2.f*(1.f-saturate(p.regard.z));
    const float3 brume=teinte*.040f+float3(.005f,.012f,.036f)+float3(1.f,.74f,.56f)*.15f*exp(-r2/.0030f)
                       +float3(.42f,.28f,.62f)*.085f*exp(-r2/.040f);
    return mix(c,brume,air);
}
// ── La pénombre : le couloir pâlit, la couleur s'en va, jamais noir. ─────────
float3 astralPenombre(float3 c,float k,constant TripU& t){
    const float l=tripLum(c);
    const float3 pale=mix(float3(l),c,.20f)*float3(.70f,.79f,.93f)+float3(.030f,.037f,.053f);
    return mix(c,pale,k);
}

// ── Les poussières de lumière, qui montent. y vers le haut. ──────────────────
static float3 astPoussieres(float3 o,float3 d,float loin,float pas,constant TripU& t){
    float3 s=float3(0.f);
    for(int i=0;i<13;++i){
        const bool pres=i<8;const int j=pres?i:i-8;
        const float E=pres?125.f:460.f,C=pres?96.f:130.f;
        const float k=floor((o.z+(pres?0.f:460.f))/E)+1.f+float(j),zc=k*E-o.z;
        if(zc<60.f)continue;
        const float r=zc/d.z;
        if(r>loin)break;
        const float g=fract(k*.6180340f);                           // chaque nappe a son pas : 5 à 14 cm/s
        const float2 p=o.xy+d.xy*r+float2(g*311.f,-t.horloge*(5.f+9.f*g)),m=floor(p/C);
        const float4 h=astA_h4(int3(int2(m),int(k)+(pres?1000:5000)));
        if(h.w>(pres?.40f:.60f))continue;
        const float ph=6.283f*h.z;
        const float2 q=p-(m+.5f+(h.xy-.5f)*.46f)*C-float2(7.f*sin(.23f*t.horloge+ph),0.f);
        const float taille=.42f+1.25f*h.z*h.z*h.z,flou=max(560.f-r,0.f)*.0070f;
        const float R2=taille*taille+pow(pas*r*.75f,2.f)+flou*flou,x=dot(q,q)/R2;
        if(x>30.f)continue;
        const float voile=pres?smoothstep(60.f,230.f,zc)*(1.f-smoothstep(870.f,1000.f,zc))
                              :smoothstep(460.f,920.f,zc)*(1.f-smoothstep(1840.f,2300.f,zc));
        s+=mix(float3(1.f,.86f,.66f),float3(.80f,.89f,1.f),smoothstep(.25f,.75f,h.x))
           *(exp(-x)+.045f*exp(-sqrt(x)*.95f))*(1.5f*pow(taille*taille/R2,.72f))*(.62f+.38f*sin(.41f*t.horloge+ph*3.f))*voile;
    }
    return s*.55f;
}

// ── Les ouvertures : la membrane qu'on traverse. ─────────────────────────────
// Place dans l'ouverture : 0 au centre, 1 au bord, en suivant sa forme.
static float astDans(float2 q,float2 b,float forme){
    const float2 u=abs(q)/max(b,float2(1.f));
    if(forme>1.5f)return u.x+u.y;
    if(forme>.5f)return length(u);
    const float m=max(u.x,u.y);
    return mix(length(u)*.92f,pow(pow(u.x,5.f)+pow(u.y,5.f)+1e-5f,.2f),smoothstep(.35f,1.f,m));
}
// L'âge de l'onde ne dépend que du chemin : elle part quand la vitre arrive, elle est finie quand l'oeil passe.
static float astAge(float z,constant TripU& t){return (t.vitre.z+170.f-z)/600.f;}
static float astOnde(float dans,float petit,float age){
    const float d=(1.f-dans)*petit,front=petit*1.10f*saturate(age),x=(d-front)/(26.f+22.f*age);
    return smoothstep(0.f,.12f,age)*(1.f-smoothstep(.62f,.98f,age))*exp(-x*x)*cos((d-front)*.095f);
}
// Pente de la membrane en un point du plan, xy ; z : elle est là.
static float3 astMembrane(float2 q,float2 b,float forme,float age){
    if(age<=0.f||age>=1.f)return float3(0.f);
    const float n=astDans(q,b,forme);
    if(n>=1.f)return float3(0.f);
    const float petit=min(b.x,b.y),e=2.f,h=astOnde(n,petit,age);
    const float2 g=float2(astOnde(astDans(q+float2(e,0.f),b,forme),petit,age),astOnde(astDans(q+float2(0.f,e),b,forme),petit,age))-h;
    return float3(g*(7.f/e)*smoothstep(0.f,16.f,(1.f-n)*petit),1.f);
}
// Là où la boule fait demi-tour, au loin : une peau de lumière ondule en rond.
static float2 astTour(float2 q,float age){
    age*=2.7f;                                                     // elle est calmée en 0,6 s, comme le voile (Murs.metal)
    if(age<0.f||age>1.7f)return float2(0.f);
    const float r=length(q),onde=30.f+330.f*age*(1.f-.20f*age),x=(r-onde)/(34.f+26.f*age);
    return q/max(r,1.f)*exp(-x*x)*sin((r-onde)*.075f)*exp(-1.9f*age)*smoothstep(0.f,.10f,age)*(1.f-smoothstep(1.2f,1.7f,age));
}
static float3 astNacre(float x){return .5f+.5f*cos(6.2832f*(x+float3(0.f,.33f,.62f)));}

// ── La sortie du corps, en demi-définition : le ciel, lui, resté là-bas. ─────
static float3 astLaBas(TripVue v,constant TripU& t){
    const float q=saturate(t.sortie),temps=t.horloge;
    const astS_SortieVue s=astS_sortieOuvertureVue(q,temps,v.focale,0.f);
    const float3 d=astS_sortieDirection(s,float2(v.ecran.x,-v.ecran.y));
    const float pix=v.pixel*v.focale;
    // Lui d'abord : derriere lui le ciel ne se voit pas, et ne se calcule pas.
    float4 lui=float4(0.f);
    if(q>.125f&&q<.90f){
        lui=astS_sortieCorpsRayon(s.oeil,d,temps,q*4.f,astPas(.13f,.42f,q),v.pixel);
        lui.rgb*=1.35f*exp(-4.2f*(1.f-saturate((q-.08f)/.27f)))*astPas(.09f,.20f,q);   // la lumière monte d'une part égale à chaque image
    }
    float3 c=float3(0.f);
    const float ciel=astPas(.24f,.60f,q)*(1.f-lui.w);
    if(ciel>.001f){
        // La clarté n'apparaît qu'avec le couloir : d'abord il n'y a que la nuit.
        c=(astNuees(d,temps,4)*.46f+astA_etoiles(d,31.f,.26f,.5f*v.pixel,1.1f)+astA_etoiles(d.yzx,89.f,.20f,.5f*v.pixel,.34f))*ciel;
        c+=astClarte(d,temps)*astPas(.55f,.80f,q);
    }
    c+=lui.rgb;
    c+=astS_sortiePoussiere(s.oeil,d,1500.f,temps,pix)*astPas(.2f,.5f,q);
    return c;
}

// 1 : aucune cloison d'ici « z » devant la vitre. Quand la première passe derrière la vitre, la suivante
// prend le relais avant qu'elle ne quitte la liste : aucun saut.
static float astLibre(float z,constant TripU& t){
    float g[2];
    for(int i=0;i<2;++i)g[i]=t.cloison[i].w>-.5f?smoothstep(z,z*1.5f,t.cloison[i].z-t.vitre.z):1.f;
    return t.cloison[0].w>-.5f?mix(g[1],g[0],smoothstep(-420.f,250.f,t.cloison[0].z-t.vitre.z)):1.f;
}

float4 astralPresence(TripVue v,constant TripU& t,thread float& prof){
    // Pendant l'ouverture, cette passe porte le corps et le ciel, à la place de l'image (voir astralOuverture).
    if(t.sortie<.93f&&t.confort<.5f)return float4(astLaBas(v,t),1.f);
    float poids=v.astral*(t.confort>.5f?1.f:astPas(.95f,1.f,t.sortie));
    if(t.phase>4.5f)poids*=1.f-astPas(.05f,.35f,t.fin);
    if(poids<=.002f||v.regard.z<=.05f)return float4(0.f);
    const float3 o=astHaut(v.oeil),d=astHaut(v.regard);
    const float temps=t.horloge,px=v.pixel,zv=t.vitre.z;
    float4 r=float4(0.f);float tt;
    const bool ouverte=t.cloison[0].w>-.5f;
    // Au retour, le lointain appartient encore au trip : rien ne s'y pose avant que le couloir y soit.
    const float loin=t.phase>2.5f&&t.phase<3.5f?smoothstep(.62f,1.f,t.retour):1.f;
    const float tour=smoothstep(-.22f,.22f,cos(temps*.115f));     // la figure du bout et les trois êtres se relaient
    for(int i=0;i<2;++i){
        const float4 k=t.cloison[i];
        const float3 vive=astVive(astChakra(k.z+t.chemin));
        if(k.w>-.5f){
            const float dist=k.z-v.oeil.z,eclat=(1.f-smoothstep(4200.f,6200.f,dist))*smoothstep(60.f,320.f,dist);
            // Le mandala de verre qui cercle l'ouverture. Ovale et losange : la figure ronde ou carrée, étirée.
            // Il fond quand on plonge dedans : ses pétales, tout près de l'œil, défileraient trop vite (tripFile).
            if(eclat>.002f){
                astF_ACadre m;m.eclat=eclat*(1.f-.55f*t.penombre)*(1.f-.85f*tripFile(dist,t));
                m.teinte=mix(float3(1.f,.88f,.76f),vive,.12f);m.teinte2=mix(float3(.58f,.70f,1.f),vive,.12f);
                const float2 b=t.baie[i].xy;
                float3 oo=o-float3(k.x,-k.y,k.z),dd=d;
                if(k.w>1.5f){
                    const float e=sqrt(b.y/b.x);
                    const float2x2 R=float2x2(float2(.70710678f,.70710678f),float2(-.70710678f,.70710678f));
                    oo.xy=R*(oo.xy*float2(e,1.f/e));dd.xy=R*(dd.xy*float2(e,1.f/e));
                    m.forme=0.f;m.demi=float2(sqrt(.5f*b.x*b.y));m.coin=6.f;
                }else if(k.w>.5f){
                    const float e=b.x/b.y;
                    oo.y*=e;dd.y*=e;m.forme=2.f;m.demi=float2(b.x);m.coin=0.f;
                }else{m.forme=0.f;m.demi=b;m.coin=min(34.f,.5f*min(b.x,b.y));}
                m.centre=float3(0.f);
                astF_aPose(r,astF_figureCadre(oo,dd,v.distance+1.f,px,temps,m,tt));
            }
        }
    }
    // Deux figures de verre dans le long couloir vide : une fleur au bout, une étoile plus près.
    // Elles s'effacent quand une cloison arrive : le centre reste à la boule et au passage.
    for(int i=0;i<2;++i){
        const float vu=astLibre(i==0?2700.f:1700.f,t)*(i==0?tour:1.f)*(1.f-.75f*t.penombre)*loin;
        if(vu<=.002f)continue;
        astF_AFigure f;f.eclat=vu;
        f.teinte=float3(1.f,.80f,.58f);f.teinte2=mix(float3(.50f,.62f,1.f),astVive(astChakra(zv+t.chemin+1800.f)),.30f);
        if(i==0){
            f.centre=float3(0.f,6.f,zv+2300.f);f.rayon=215.f;
            f.base=astF_astralBase(.22f*sin(temps*.11f),.14f*sin(temps*.083f+1.f),temps*.045f);
            astF_aPose(r,astF_figureFleur(o,d,v.distance,px,temps,f,tt));
        }else{
            f.centre=float3(-262.f,96.f+7.f*sin(temps*.31f),zv+1330.f);f.rayon=78.f;
            f.base=astF_astralBase(temps*.05f,.16f+.05f*sin(temps*.12f),.10f*sin(temps*.09f));
            astF_aPose(r,astF_figureMerkaba(o,d,v.distance,px,temps,f,tt));
        }
    }
    // Trois êtres de lumière veillent tout au bout.
    if(v.distance>3600.f&&t.penombre<.98f&&tour<.998f)for(int i=0;i<3;++i){
        astF_AEtre e=astF_etreVeilleur(i,0.f,zv+4100.f,zv+4100.f,temps);
        e.pied.y=-v.demi.y+4.f*sin(temps*.3f+float(i)*2.1f);e.presence=.80f*(1.f-t.penombre)*(1.f-tour)*loin;
        astF_aPose(r,astF_figureEtre(o,d,v.distance,px,temps,e,tt));
    }
    const float libre=tripDegage(v.oeil,v.regard,t);
    r*=mix(.35f,1.f,libre);                                        // rien ne gêne la boule
    r.rgb+=astPoussieres(o,d,v.distance,px,t)*mix(.05f,1.f,libre)*(1.f-.5f*t.penombre);
    if(t.confort<.5f){
        // Le film des membranes : nacre où il penche.
        for(int i=0;i<2;++i){
            const float4 k=t.cloison[i];
            if(k.w<-.5f)continue;
            const float e=(k.z-v.oeil.z)/v.regard.z;
            if(e<0.f||e>v.distance)continue;
            const float2 m=v.oeil.xy+v.regard.xy*e-k.xy;
            const float3 p=astMembrane(m,t.baie[i].xy,k.w,astAge(k.z,t));
            const float a=saturate(length(p.xy)*1.6f);
            if(a>.001f){r.rgb+=mix(AST_ARGENT,astNacre(.5f*a+.0016f*(m.x+.6f*m.y)),.55f)*(.030f*a+.13f*a*a*saturate(.5f-p.y))*libre;r.a+=.10f*a*(1.f-r.a);}
        }
        const float e=(t.tour.z-v.oeil.z)/v.regard.z;
        if(t.tour.w>=0.f&&e>0.f&&e<v.distance+60.f&&(!ouverte||t.cloison[0].z>t.tour.z)){
            const float2 m=v.oeil.xy+v.regard.xy*e-t.tour.xy,g=astTour(m,t.tour.w);
            const float a=length(g);
            r.rgb+=mix(AST_ARGENT,astNacre(.7f*a+.0022f*length(m)),.45f)*(.17f*a)*mix(.35f,1.f,libre);
        }
    }
    return float4(r.rgb,saturate(r.a))*poids;
}

// ── Ce qui déforme l'image : la grande ondulation du retour, les membranes. ──
float2 astralOnde(TripVue v,constant TripU& t){
    if(t.confort>.5f||t.sortie<1.f)return float2(0.f);
    const float2 ech=.5f*float2(1.f/max(v.format,.2f),1.f);         // demi-hauteurs vers part de l'image
    float2 s=float2(0.f);
    if(t.phase>2.5f&&t.phase<3.5f){
        // Une goutte retombe dans l'eau : des anneaux partent du centre, larges et lents, et s'apaisent.
        const float k=saturate(t.retour),r=length(v.ecran),front=2.9f*k,force=.068f*smoothstep(0.f,.16f,k)*pow(1.f-k,1.4f);
        const float derriere=smoothstep(front+.30f,front-.35f,r);
        s+=v.ecran/max(r,.05f)*force*derriere*smoothstep(0.f,.25f,r)*sin((r-front)*7.2f);
        s*=smoothstep(1.02f,.78f,abs(2.f*v.uv.x-1.f))*smoothstep(1.02f,.78f,abs(2.f*v.uv.y-1.f)) // les bords ne bougent pas, la boule non plus
          *smoothstep(1.f,2.6f,length(cross(v.regard,normalize(t.boule.xyz-v.oeil)))*length(t.boule.xyz-v.oeil)/max(t.boule.w,1.f));
    }
    if(v.astral>.01f&&v.regard.z>.05f){
        // Ni la boule ni le cadre de la vitre n'ondulent : il franchissait la membrane avec elle, et ses bords se tordaient.
        const float2 pv=abs(v.oeil.xy+v.regard.xy*((t.vitre.z-v.oeil.z)/v.regard.z)-t.vitre.xy);
        const float cadre=abs(max(pv.x,pv.y)-t.vitre.w+3.5f);   // cm jusqu'au milieu du montant
        const float libre=tripDegage(v.oeil,v.regard,t)*v.astral*mix(1.f,smoothstep(5.f,30.f,cadre),t.baie[0].w);
        const float4 k=t.cloison[0];
        if(k.w>-.5f){
            const float age=astAge(k.z,t),e=(k.z-v.oeil.z)/v.regard.z;
            if(age>0.f&&age<1.f&&e>0.f)s-=astMembrane(v.oeil.xy+v.regard.xy*e-k.xy,t.baie[0].xy,k.w,age).xy*.055f*libre;
        }
        const float e=(t.tour.z-v.oeil.z)/v.regard.z;
        if(t.tour.w>=0.f&&e>0.f&&(k.w<-.5f||k.z>t.tour.z))s-=astTour(v.oeil.xy+v.regard.xy*e-t.tour.xy,t.tour.w)*.014f*libre;
    }
    return s*ech;
}

// ── En jeu : la corde ; le retour qui luit ; dans la pénombre la vue se resserre. ──
static astS_SortieVue astVueJeu(TripVue v,constant TripU& t){
    return astS_sVue(astHaut(v.oeil-float3(0.f,0.f,t.vitre.z)),0.f,0.f,0.f,v.focale);
}
float3 astralVoile(TripVue v,float3 image,texture2d<float> vue,constant TripU& t){
    if(t.sortie<.93f&&t.confort<.5f)return image;                    // l'ouverture se sert de l'image telle quelle
    const float pix=v.pixel*v.focale;
    // Le décor se retire un peu derrière la boule.
    if(v.astral>.002f)image*=tripOmbreBoule(v.regard,v.distance,v.oeil,t,.85f*v.astral);
    if(t.phase>2.5f&&t.phase<3.5f&&t.confort<.5f){
        // Les crêtes de l'ondulation prennent la lumière.
        const float k=saturate(t.retour),r=length(v.ecran),front=2.9f*k;
        const float pente=cos((r-front)*7.2f)*smoothstep(front+.30f,front-.35f,r)*smoothstep(0.f,.16f,k)*pow(1.f-k,1.4f);
        image*=1.f+.16f*pente*smoothstep(0.f,.3f,r);
    }
    if(t.penombre>.002f){
        const float bat=t.confort>.5f?0.f:astS_sortieCoeur(t.horloge,72.f);
        const float r=length(v.ecran*float2(1.f/max(1.f,.62f*v.format),1.f));
        const float serre=smoothstep(.46f+.035f*bat,1.45f+.05f*bat,r);
        image=mix(image,image*.30f+float3(.0080f,.0100f,.0160f),t.penombre*serre*.88f);
    }
    const float presence=max(v.astral,t.penombre)*(t.phase>4.5f?1.f-smoothstep(0.f,.06f,t.fin):1.f)
                         *(t.confort>.5f?1.f:smoothstep(.95f,1.f,t.sortie));
    if(presence>.002f&&abs(v.ecran.x)<.34f&&v.ecran.y>.22f){
        const astS_SortieVue s=astVueJeu(v,t);
        astS_Corde k=astS_cordeJeu(s,t.horloge,t.penombre);
        k.presence*=presence;
        const float4 l=astS_cordeRayon(s,float2(v.ecran.x,-v.ecran.y),k,v.distance*v.regard.z,pix);
        image=image*(1.f-l.a)+l.rgb;
    }
    return image;
}

// ── L'ouverture : le noir qui tremble, il se décolle, son corps en bas, le couloir. ──
float3 astralOuverture(TripVue v,float3 image,texture2d<float> vue,constant TripU& t){
    const float q=saturate(t.sortie);
    if(t.confort>.5f)return image*astPas(.05f,1.f,q);
    constexpr sampler lisse(filter::linear,address::clamp_to_edge);
    const float temps=t.horloge,pix=v.pixel*v.focale;
    const float2 uv=float2(v.ecran.x,-v.ecran.y);
    const astS_SortieVue s=astS_sortieOuvertureVue(q,temps,v.focale,0.f);
    float3 c=q<.93f?image:float3(0.f);                              // le corps et le ciel, dessinés par astralPresence
    float fait=0.f,profondeur=1e5f;
    if(q>.50f){
        // Le couloir dessiné par le jeu est vu droit devant : on le relit dans la direction où il regarde.
        const float3 d=astS_sortieDirection(s,uv);
        const float2 e=float2(d.x,-d.y)/max(d.z,.05f)*v.focale;
        const float hors=length(s.avant.xy)/max(s.avant.z,.05f)*v.focale;     // de combien l'image est décalée
        const float2 w=.5f+.5f*e/float2(v.format,1.f)/(1.f+min(hors,.30f));
        const float3 g=astHaut(d);
        const float paroi=min(tripParoi(v.oeil,g,v.demi),9000.f);
        const float3 point=float3(v.oeil.xy,-512.f)+g*paroi;
        profondeur=paroi*max(dot(d,s.avant),.1f);
        const float avance=.53f+.47f*saturate((q-.52f)/.41f);        // tout est là à 0,93 : ensuite la vue finit de se poser
        const float dedans=d.z>.05f?smoothstep(0.f,.10f,min(min(w.x,1.f-w.x),min(w.y,1.f-w.y))+.11f*(1.f-smoothstep(.26f,.36f,hors))):0.f;
        fait=astS_sortieCondense(astHaut(point),avance)*dedans;
        // Il naît sombre et presque gris, puis sa lumière monte d'une part égale à chaque image.
        const float monte=saturate((q-.56f)/.44f);
        float3 couloir=vue.sample(lisse,clamp(w,0.f,1.f)).rgb;
        couloir=mix(couloir,image,astPas(.965f,1.f,q));
        couloir=mix(tripLum(couloir)*float3(.80f,.92f,1.14f),couloir,astPas(.10f,.85f,monte))*exp(-2.6f*(1.f-monte)*(1.f-monte));
        c=mix(c,couloir,fait)+AST_ARGENT*(.030f*4.f*fait*(1.f-fait)*(1.f-monte));
        if(q>=.93f)c=couloir*mix(1.f,fait,1.f-astPas(.93f,1.f,q));
    }
    if(q>.14f&&q<1.f){
        astS_Corde k=astS_cordeOuverture(s,q,temps);
        k.presence*=1.f-smoothstep(.95f,1.f,q);                      // la corde du jeu prend le relais
        const float4 l=astS_cordeRayon(s,uv,k,mix(1e5f,profondeur,smoothstep(.3f,.9f,fait)),pix);
        c=c*(1.f-l.a)+l.rgb;
    }
    return c+astS_sortieVibration(uv,q,temps,0.f)*1.6f;
}

// ── La fin : aspiré en arrière le long de la corde, choc sourd, noir. ────────
float3 astralFin(TripVue v,float3 image,texture2d<float> vue,constant TripU& t){
    const float p=saturate(t.fin);
    if(t.confort>.5f)return image*(1.f-astPas(.10f,.85f,p));
    constexpr sampler lisse(filter::linear,address::clamp_to_edge);
    const float temps=t.horloge,pix=v.pixel*v.focale,serre=astPas(.10f,.84f,p),vite=astPas(.14f,.62f,p);
    const float2 uv=float2(v.ecran.x,-v.ecran.y);
    // Il bascule un peu en partant : l'image tourne avec lui, et le recul file vers le centre.
    const float roulis=.16f*vite*vite,cr=cos(roulis),sr=sin(roulis);
    const float2 e=float2(cr*v.ecran.x-sr*v.ecran.y,sr*v.ecran.x+cr*v.ecran.y);
    const float flou=.13f*astPas(.22f,.75f,p)*(1.f-astPas(.80f,.90f,p));
    if(roulis>.0005f||flou>.002f){
        // Les échantillons viennent de la vue brute : on leur rend l'ombre que la pénombre a posée sur « image ».
        const float ombre=min(1.f,(tripLum(image)+.002f)/(tripLum(vue.sample(lisse,v.uv).rgb)+.002f));
        const float2 w=e/float2(max(v.format,.2f),1.f);
        const float g=tripHash(v.uv*1973.f);
        float3 somme=float3(0.f);
        for(int i=0;i<9;++i)somme+=vue.sample(lisse,.5f+.5f*w*(1.f-flou*(float(i)+g)/9.f)).rgb;
        image=mix(image,somme*(ombre/9.f),saturate(astPas(.12f,.26f,p)));
    }
    float3 c=mix(image,tripLum(image)*float3(.80f,.92f,1.15f),.60f*astPas(0.f,.25f,p));
    // Le couloir n'est plus qu'une fenêtre qui s'éloigne.
    const float r=length(uv),rayon=mix(2.6f,.13f,pow(serre,.75f)),b=r/rayon;
    c*=mix(1.f,exp(-b*b*.9f),astPas(0.f,.30f,p))*mix(1.f,.75f,serre);
    c+=float3(.95f,.88f,.78f)*.20f*serre*exp(-r*r/(.045f*mix(1.f,.25f,serre)));
    // La corde se tend, puis ses brins s'écartent, l'avalent et filent autour de lui.
    astS_SortieVue s=astVueJeu(v,t);s.oeil=float3(0.f,0.f,-512.f+astS_sortieFinRecul(p));
    const float3 d=astS_sortieDirection(s,float2(e.x,-e.y));
    if(p<.34f&&abs(uv.x)<.5f&&uv.y<.1f){
        const float4 l=astS_cordeRayon(s,uv,astS_cordeFin(s,p,temps),v.distance*v.regard.z,pix);
        c=c*(1.f-l.a)+l.rgb;
    }
    const float4 gaine=astS_sGaine(s.oeil,d,p,temps,pix,s.oeil.z);
    // 0,35 : à pleine lumière, les brins clairs qui filent sur le noir faisaient 5,5 éclairs par seconde (outils/eclairs.sh).
    c=c*(1.f-gaine.a)+gaine.rgb*(.35f*(1.f-.66f*astPas(.54f,.80f,p)));
    // Le choc sourd : tout s'éteint vers le centre, sans éclair ; la chaleur du sang, puis le noir.
    const float choc=astPas(.60f,.895f,p),reste=mix(2.6f,.02f,choc);
    c*=mix(1.f,exp(-pow(r/reste,2.f)),astPas(.50f,.78f,p))*(1.f-astPas(.82f,.91f,p));
    const float chair=astPas(.85f,.90f,p)*(1.f-astPas(.91f,1.f,p));
    const float nu=astS_sBruit(float3(uv*1.7f,temps*.4f))*.6f+astS_sBruit(float3(uv*4.1f,3.f))*.4f;
    return c+float3(.026f,.0125f,.0115f)*chair*(.4f+.9f*nu)*exp(-r*r*.55f);
}
