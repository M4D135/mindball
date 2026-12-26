// PrismeB.metal : l'hyperespace (Neon) — deuxième scène du trip « Prisme ».
// Couleurs pures en grands aplats cloisonnés sur laque obsidienne :
// turquoise électrique, magenta équilibré (sans rouge vif), or poli, vert acide, violet profond.
// Tout identifiant créé commence par dm_. Aucune texture, aucune macro, ni fwidth/dfdx/dfdy.

static constant float dm_PI = 3.14159265f;
static constant float dm_TAU = 6.28318530f;

// Palette de base (aplats nets, magenta contenu pour garder R/(R+V+B) << 0.55).
static constant float3 dm_OBSIDIAN  = float3(0.011f, 0.008f, 0.022f);
static constant float3 dm_VIOLET    = float3(0.115f, 0.026f, 0.255f);
static constant float3 dm_TURQUOISE = float3(0.000f, 0.680f, 0.740f);
static constant float3 dm_GOLD      = float3(0.920f, 0.630f, 0.145f);
static constant float3 dm_MAGENTA   = float3(0.560f, 0.055f, 0.720f);
static constant float3 dm_ACID      = float3(0.220f, 0.780f, 0.095f);
static constant float3 dm_IVORY     = float3(0.860f, 0.800f, 0.690f);

// --- Utilitaires mathématiques et bruit ---

static float dm_hash1(float n) {
    return fract(sin(n * 127.1f + 311.7f) * 43758.5453f);
}

static float dm_hash2(float2 p) {
    return tripHash(p);
}

static float2 dm_rot2(float2 p, float a) {
    const float c = cos(a), s = sin(a);
    return float2(p.x * c - p.y * s, p.x * s + p.y * c);
}

static float dm_smin(float a, float b, float k) {
    const float h = clamp(0.5f + 0.5f * (b - a) / max(k, 1e-4f), 0.0f, 1.0f);
    return mix(b, a, h) - k * h * (1.0f - h);
}

static float dm_sdBox2(float2 p, float2 b) {
    const float2 d = abs(p) - b;
    return length(max(d, 0.0f)) + min(max(d.x, d.y), 0.0f);
}

static float dm_sdBox3(float3 p, float3 b) {
    const float3 d = abs(p) - b;
    return length(max(d, 0.0f)) + min(max(d.x, max(d.y, d.z)), 0.0f);
}

static float dm_sdOct2(float2 p, float r) {
    p = abs(p);
    return max(max(p.x, p.y), (p.x + p.y) * 0.70710678f) - r;
}

static float dm_sdCapsule(float3 p, float3 a, float3 b, float r) {
    const float3 pa = p - a, ba = b - a;
    const float h = clamp(dot(pa, ba) / max(dot(ba, ba), 1e-5f), 0.0f, 1.0f);
    return length(pa - ba * h) - r;
}

static float dm_sdEllipsoid(float3 p, float3 r) {
    const float k0 = length(p / max(r, float3(1e-4f)));
    const float k1 = length(p / max(r * r, float3(1e-4f)));
    return k0 * (k0 - 1.0f) / max(k1, 1e-4f);
}

static float dm_line(float d, float w, float aa) {
    return 1.0f - smoothstep(max(0.0f, w - aa), w + aa + 1e-4f, abs(d));
}

// Sélection d'une couleur pure par identifiant de zone (jamais d'arc-en-ciel uniforme).
static float3 dm_zoneAccent(float h) {
    const float s = fract(h);
    if (s < 0.28f) return dm_TURQUOISE;
    if (s < 0.54f) return dm_MAGENTA;
    if (s < 0.78f) return dm_ACID;
    return dm_GOLD;
}

// Variation lente sur > 100 m (10 000 cm) pour éviter toute répétition visible.
static float dm_macroPhase(float zAbs) {
    return 0.5f + 0.5f * sin(zAbs * 0.00043f) * cos(zAbs * 0.00019f + 1.1f);
}

// Éclairage de surface métallique/laquée par deux sources (boule + zénith temple).
static float3 dm_shadeMetal(float3 albedo, float3 N, float3 V, float3 pos,
                            float3 boule, float rayon, float metallic, float rough,
                            float3 skyTint) {
    const float ndv = max(dot(N, V), 0.02f);
    const float f0 = mix(0.045f, 0.85f, metallic);
    const float fresnel = f0 + (1.0f - f0) * pow(max(1.0f - ndv, 0.0f), 4.2f);
    const float3 diffCol = albedo * (1.0f - metallic * 0.78f);
    const float3 specCol = mix(float3(0.95f, 0.92f, 0.88f), albedo * 1.15f + 0.08f, metallic);

    // Lumière zénithale du temple (froide-turqoise en haut, or doux en biais).
    const float3 L1 = normalize(float3(0.32f, -0.82f, -0.47f));
    const float ndl1 = max(dot(N, L1), 0.0f);
    const float3 H1 = normalize(L1 + V);
    const float shin = mix(64.0f, 10.0f, rough);
    const float sp1 = pow(max(dot(N, H1), 0.0f), shin) * (0.28f + 0.72f * (1.0f - rough));

    float3 col = diffCol * (skyTint * (0.14f + 0.30f * ndl1)) + specCol * skyTint * (sp1 * 0.42f);

    // Lumière chaude-froide venant de la boule (donne du volume immédiat).
    if (rayon > 0.0f) {
        const float3 toB = boule - pos;
        const float dB = max(length(toB), 20.0f);
        const float3 LB = toB / dB;
        const float att = 1.0f / (1.0f + dB * dB * 0.0000024f);
        const float ndlB = max(dot(N, LB), 0.0f);
        const float3 HB = normalize(LB + V);
        const float spB = pow(max(dot(N, HB), 0.0f), shin * 0.9f);
        const float3 bCol = float3(0.76f, 0.88f, 1.00f);
        col += diffCol * bCol * (ndlB * att * 0.58f) + specCol * bCol * (spB * att * 0.85f);
    }

    // Rebond bas turquoise/violet discret et Fresnel de laque.
    const float3 L2 = normalize(float3(-0.45f, 0.65f, -0.60f));
    col += diffCol * dm_VIOLET * (max(dot(N, L2), 0.0f) * 0.60f + 0.14f);
    col += skyTint * fresnel * (0.22f * (1.0f - 0.5f * rough));
    return col;
}

// --- Motifs inventés (aztèque, mauresque, circuit, peau de serpent, broderie) ---

// Distance au tracé d'un motif géométrique dans le repère normalisé u in [-1, 1]^2.
// Retourne x : masque de ligne d'or (0..1), y : masque d'aplat émaillé (0..1), z : hauteur relief.
static float3 dm_motifPattern(float2 u, float seed, float aa, float motifKind) {
    // Symétrie octogonale / miroir exacte.
    float2 q = abs(u);
    const float r = length(q);
    float goldLine = 0.0f;
    float inlay = 0.0f;
    float h = 0.0f;

    if (motifKind < 0.34f) {
        // Motif aztèque en gradins : grecques et marches carrées.
        const float st1 = dm_sdBox2(q, float2(0.76f, 0.76f));
        const float st2 = dm_sdBox2(q, float2(0.50f, 0.50f));
        const float notch = dm_sdBox2(q - float2(0.62f, 0.0f), float2(0.16f, 0.18f));
        const float notch2 = dm_sdBox2(q - float2(0.0f, 0.62f), float2(0.18f, 0.16f));
        const float greca = min(abs(st1), abs(st2));
        const float steps = min(abs(q.x - q.y), abs(max(q.x, q.y) - 0.30f));
        const float inner = dm_sdOct2(q, 0.24f);
        goldLine = max(dm_line(greca, 0.036f, aa), dm_line(inner, 0.032f, aa));
        goldLine = max(goldLine, dm_line(min(abs(notch), abs(notch2)), 0.028f, aa) * step(0.30f, max(q.x, q.y)));
        goldLine = max(goldLine, dm_line(steps, 0.020f, aa) * step(0.28f, r) * step(r, 0.78f));
        inlay = (1.0f - smoothstep(-aa, aa, inner - 0.02f)) * 0.9f
              + (1.0f - smoothstep(0.0f, aa * 1.5f, abs(st2) - 0.08f)) * 0.7f;
        h = 0.45f * step(0.0f, -inner) + 0.30f * step(0.0f, -st2) + 0.45f * goldLine;
    } else if (motifKind < 0.67f) {
        // Motif mauresque : étoile entrelacée à 8 pointes (girih).
        const float2 r45 = dm_rot2(u, dm_PI * 0.25f);
        const float sqA = dm_sdBox2(u, float2(0.56f));
        const float sqB = dm_sdBox2(r45, float2(0.56f));
        const float star = min(sqA, sqB);
        const float starIn = max(sqA, sqB);
        const float outerOct = dm_sdOct2(q, 0.80f);
        const float core = length(u) - 0.22f;
        goldLine = max(dm_line(sqA, 0.032f, aa), dm_line(sqB, 0.032f, aa));
        goldLine = max(goldLine, dm_line(outerOct, 0.034f, aa));
        goldLine = max(goldLine, dm_line(core, 0.028f, aa));
        // Petits entrelacs diagonaux.
        const float crossA = abs(q.x - q.y) * 0.7071f;
        goldLine = max(goldLine, dm_line(crossA, 0.022f, aa) * step(0.22f, r) * step(r, 0.80f));
        inlay = (1.0f - smoothstep(-aa, aa, starIn + 0.03f)) * 0.85f
              + (1.0f - smoothstep(-aa, aa, core - 0.02f));
        h = 0.55f * (1.0f - smoothstep(-0.04f, 0.04f, star)) + 0.35f * goldLine;
    } else {
        // Motif circuit sacré : pistes orthogonales + diamants + pastilles.
        const float rail1 = dm_sdBox2(q, float2(0.72f, 0.72f));
        const float diag = abs((q.x + q.y) - 0.92f) * 0.7071f;
        const float busX = abs(q.x - 0.30f) * step(0.25f, q.y) * step(q.y, 0.74f)
                         + 10.0f * (1.0f - step(0.25f, q.y) * step(q.y, 0.74f));
        const float busY = abs(q.y - 0.30f) * step(0.25f, q.x) * step(q.x, 0.74f)
                         + 10.0f * (1.0f - step(0.25f, q.x) * step(q.x, 0.74f));
        const float pad1 = length(q - float2(0.30f, 0.30f)) - 0.085f;
        const float pad2 = length(q - float2(0.72f, 0.24f + 0.16f * fract(seed * 3.7f))) - 0.065f;
        const float core = (q.x + q.y) * 0.7071f - 0.26f;
        goldLine = max(dm_line(rail1, 0.028f, aa), dm_line(diag, 0.024f, aa));
        goldLine = max(goldLine, dm_line(min(busX, busY), 0.026f, aa));
        goldLine = max(goldLine, dm_line(pad1, 0.024f, aa));
        goldLine = max(goldLine, dm_line(pad2, 0.022f, aa));
        goldLine = max(goldLine, dm_line(core, 0.032f, aa));
        inlay = (1.0f - smoothstep(-aa, aa, pad1)) + (1.0f - smoothstep(-aa, aa, core));
        h = 0.28f * (1.0f - smoothstep(-aa, aa, core)) + 0.45f * goldLine + 0.32f * (1.0f - smoothstep(-aa, aa, pad1));
    }

    return float3(saturate(goldLine), saturate(inlay), saturate(h));
}

// Écailles de peau de serpent / broderie lissée selon le pixel.
static float dm_snakeskin(float2 uv, float freq, float fade) {
    if (fade <= 0.01f) return 0.5f;
    const float2 q = uv * freq;
    const float row = floor(q.y);
    const float2 f = fract(float2(q.x + 0.5f * fmod(row, 2.0f), q.y)) - 0.5f;
    const float d = length(float2(f.x, f.y * 1.15f + 0.10f));
    const float scale = smoothstep(0.54f, 0.24f, d);
    return mix(0.5f, scale, fade);
}

// --- Repère de tuile continu sur la coque, les portes et les obstacles ---

struct dm_Tile {
    float2 local;   // cm, centre 0
    float2 moitie;  // demi-taille cm
    float2 id;      // identifiant continu (z + chemin)
    float3 T, B;    // axes dans l'espace
    float  bord;    // distance au bord, cm
    float  h1, h2;  // graines 0..1
    float  zAbs;    // profondeur absolue cm
};

static dm_Tile dm_makeTile(TripPoint p) {
    dm_Tile s;
    s.zAbs = p.repos.z + p.chemin;
    float2 q, pas;
    if (p.sorte == 3 && abs(p.normale.z) > 0.6f) {
        // Porte percée : secteurs radiaux pleins autour de l'axe.
        const float r = max(length(p.repos.xy), 1.0f);
        const float ang = atan2(p.repos.y, p.repos.x);
        const float nSeg = 12.0f;
        const float uAng = ang * (nSeg / dm_TAU);
        const float ring = floor(r / 120.0f);
        const float seg = floor(uAng + 0.5f * fmod(ring, 2.0f));
        s.id = float2(abs(seg + 0.5f), ring + floor(s.zAbs * 0.001f));
        s.local = float2((fract(uAng + 0.5f * fmod(ring, 2.0f)) - 0.5f) * r * (dm_TAU / nSeg),
                         r - (ring + 0.5f) * 120.0f);
        s.moitie = float2(max(r * (dm_PI / nSeg), 18.0f), 60.0f);
        s.B = float3(p.repos.xy / r, 0.0f);
        s.T = float3(-s.B.y, s.B.x, 0.0f);
    } else {
        // Variation douce de la longueur de travée selon la zone (> 100 m).
        const float pasZ = 270.0f;
        if (p.sorte == 0) {
            q = float2(p.repos.y, s.zAbs);
            pas = float2(p.demi.y, pasZ);
            s.T = float3(0.0f, 1.0f, 0.0f);
            s.B = float3(0.0f, 0.0f, 1.0f);
        } else if (p.sorte <= 2) {
            q = float2(p.repos.x, s.zAbs);
            pas = float2(p.demi.x * 0.5f, pasZ);
            s.T = float3(1.0f, 0.0f, 0.0f);
            s.B = float3(0.0f, 0.0f, 1.0f);
        } else if (abs(p.normale.z) > 0.6f) {
            q = p.repos.xy;
            pas = float2(92.0f, 92.0f);
            s.T = float3(1.0f, 0.0f, 0.0f);
            s.B = float3(0.0f, 1.0f, 0.0f);
        } else if (abs(p.normale.x) > 0.6f) {
            q = float2(p.repos.y, s.zAbs);
            pas = float2(92.0f, 110.0f);
            s.T = float3(0.0f, 1.0f, 0.0f);
            s.B = float3(0.0f, 0.0f, 1.0f);
        } else {
            q = float2(p.repos.x, s.zAbs);
            pas = float2(92.0f, 110.0f);
            s.T = float3(1.0f, 0.0f, 0.0f);
            s.B = float3(0.0f, 0.0f, 1.0f);
        }
        const float2 cell = floor(q / pas);
        s.local = q - (cell + 0.5f) * pas;
        s.moitie = 0.5f * pas;
        // Miroir strict gauche-droite, continu en z.
        const float mirX = abs(cell.x + 0.5f);
        s.id = float2(mirX, cell.y);
    }
    s.h1 = dm_hash2(s.id + float2(float(min(p.sorte, 3)) * 5.7f, 1.3f));
    s.h2 = dm_hash2(s.id * 1.37f + float2(13.1f, float(p.sorte) * 2.9f));
    const float2 edge = s.moitie - abs(s.local);
    s.bord = min(edge.x, edge.y);
    return s;
}

// Plis en arches de chrysanthème pour prismeBRelief (toujours >= 0).
static float dm_chrysFold(float3 repos, float2 demi, float temps) {
    const float2 nxy = repos.xy / max(demi, float2(1.0f));
    const float theta = atan2(nxy.y, nxy.x + 1e-5f);
    // 8 pétales autour du couloir, décalés d'un anneau à l'autre.
    const float zStep = 560.0f;
    const float zRing = floor(repos.z / zStep);
    const float zF = fract(repos.z / zStep);
    const float phase = 0.5f * fmod(abs(zRing), 2.0f);
    const float petalAng = abs(fract(theta * (8.0f / dm_TAU) + phase) - 0.5f) * 2.0f;
    // Arches douces au bord (le pétale se soulève vers l'intérieur au creux, reste plat sur la nervure).
    const float across = smoothstep(0.14f, 0.92f, petalAng);
    const float along = sin(dm_PI * zF);
    const float bloom = 0.88f + 0.12f * sin(temps * 0.42f + repos.z * 0.0014f);
    return across * along * along * bloom;
}

// --- 1. Niveau 1 : lignes d'or et de turquoise traçant un pavage qui se plie ---

float3 prismeBCouleur(TripPoint p, float3 jeu) {
    const float l = tripLum(jeu);
    const float zAbs = p.repos.z + p.chemin;
    const float macro = dm_macroPhase(zAbs);
    const dm_Tile s = dm_makeTile(p);
    const float petit = min(s.moitie.x, s.moitie.y);
    const float g = max(p.grain, 0.4f);
    const float aa = clamp((g * 1.1f) / max(petit, 1.0f), 0.014f, 0.35f);
    const float lisible = (1.0f - smoothstep(0.08f, 0.28f, g / max(petit, 1.0f))) * (1.0f - 0.55f * p.file);

    const float2 u = s.local / max(s.moitie, float2(1.0f));
    const float foldAng = 0.18f * sin(p.temps * 0.38f + s.id.y * 0.45f + s.id.x * 0.7f);
    const float2 uf = dm_rot2(u, foldAng * 0.22f);
    // Mélange de motifs selon la case et la grande zone (> 100 m).
    const float motifKind = fract(s.h1 * 0.85f + macro * 0.40f + floor(s.id.y * 0.12f) * 0.31f);
    const float3 pat = dm_motifPattern(uf, s.h2, aa, motifKind);

    // Onde lente d'apparition des lignes qui se tracent (période > 6 s).
    const float traceWave = smoothstep(-0.35f, 0.75f,
        sin(zAbs * 0.0022f - p.temps * 0.55f + abs(u.x) * 1.4f + s.h2 * 1.8f));
    const float lineGold = pat.x * (0.45f + 0.55f * traceWave) * lisible;
    const float edgeTurq = dm_line(dm_sdBox2(u, float2(0.94f)), 0.036f, aa) * lisible;

    // Effet de pliure géométrique : facettes alternées prenant la lumière différemment.
    const float foldTri = (abs(u.x) - abs(u.y));
    const float foldShade = 0.78f + 0.22f * smoothstep(-0.12f, 0.12f, foldTri)
                          * (0.65f + 0.35f * sin(p.temps * 0.35f + s.id.y * 0.6f));
    const float3 baseTint = mix(dm_OBSIDIAN, dm_VIOLET * 0.65f, 0.35f + 0.45f * macro);
    // Garde le clair-obscur du jeu : la teinte change, la hiérarchie lumineuse reste.
    float3 c = baseTint * (0.35f + 1.10f * l) * foldShade;

    // Grands aplats colorés séparés à l'intérieur du pavage.
    const float3 tileAccent = dm_zoneAccent(s.h2 * 0.75f + macro * 0.25f);
    c = mix(c, tileAccent * (0.10f + 0.34f * l), pat.y * 0.62f * lisible);
    // Lignes turquoise électrique et or poli nettement découpées.
    c = mix(c, dm_TURQUOISE * (0.38f + 0.78f * l), edgeTurq * 0.85f);
    c = mix(c, dm_GOLD * (0.42f + 0.88f * l), lineGold * 0.90f);

    // Rail (sorte 5) : conduit or et turquoise discret.
    if (p.sorte == 5) {
        const float railGlow = 0.35f + 0.65f * l;
        return mix(jeu, dm_OBSIDIAN * 0.6f + dm_GOLD * 0.28f * railGlow + dm_TURQUOISE * 0.16f * railGlow, 0.78f);
    }
    // Légère respiration sur la mesure (très douce, jamais de flash).
    c *= 0.96f + 0.04f * cos(dm_TAU * (p.mesure - 0.15f));
    // Rebond de la couleur du jeu tout près de la boule.
    c += float3(0.008f, 0.012f, 0.024f) + jeu * 0.06f;
    return c;
}

// ── Le regard des êtres. q : en demi-largeurs de l'œil ; vise : où il regarde ; rend la couleur et la part couverte. ─────
static float4 dm_oeil(float2 q, float ouvert, float2 vise, float3 teinte, float aa) {
    if (abs(q.x) > 1.12f || abs(q.y) > .85f) return float4(0.f);
    const float b = abs(q.y) - .60f * max(1.f - q.x * q.x, 0.f) * ouvert, dedans = (1.f - smoothstep(0.f, aa * 1.5f + .01f, b)) * step(abs(q.x), 1.f);
    const float2 i = q - vise * .20f; const float r = length(i), an = atan2(i.y, i.x), fib = .5f + .5f * sin(an * 34.f + 3.f * sin(an * 7.f + r * 11.f));
    float3 g = mix(float3(.560f, .540f, .620f), float3(.130f, .070f, .260f), smoothstep(.35f, 1.f, length(q)));
    g = mix(g, teinte * (.25f + 1.05f * fib * smoothstep(.14f, .42f, r)) * (1.3f - 1.1f * smoothstep(.28f, .47f, r)), 1.f - smoothstep(.46f - aa, .47f + aa, r));
    g = mix(g, float3(.003f, .002f, .008f), 1.f - smoothstep(.18f - aa, .19f + aa, r));
    g += float3(1.f) * (1.f - smoothstep(.045f, .055f + aa * 1.5f, length(i - float2(-.15f, -.16f))));
    g *= .40f + .60f * smoothstep(0.f, .24f, -b); // l'ombre de la paupière
    const float trait = exp(-b * b / (.0022f + aa * aa * 2.f)) * smoothstep(1.10f, .96f, abs(q.x)); // la paupière : un trait de lumière
    return float4(mix(g * dedans, mix(teinte, float3(1.f, .80f, .42f), .55f), trait), max(dedans, trait));
}
static float2 dm_vise(float temps) { return float2(sin(temps * .55f), .6f * sin(temps * .41f + 1.f)); } // tous regardent au même endroit, ensemble

// ── Un être : un visage d'or, gravé de lignes d'énergie. q : 0 au centre du visage, 1 au menton. ─────
static float dm_modele(float2 q) {
    const float x = abs(q.x), w = .68f * (1.f - .34f * smoothstep(.05f, 1.f, q.y)), k2 = q.x * q.x / (w * w) + q.y * q.y * 1.06f;
    float h = .62f * sqrt(max(1.f - k2, 0.f));
    h += .150f * exp(-x * x / .0052f) * smoothstep(-.42f, -.10f, q.y) * smoothstep(.27f, .20f, q.y) + .055f * exp(-(x - .075f) * (x - .075f) / .0030f - (q.y - .205f) * (q.y - .205f) / .0030f);
    const float ys = q.y + .205f + .26f * (x - .10f) - .30f * (x - .30f) * (x - .30f); h += .062f * exp(-(x - .25f) * (x - .25f) / .030f - ys * ys / .0022f);
    h -= .085f * exp(-(x - .26f) * (x - .26f) / .026f - (q.y + .10f) * (q.y + .10f) / .011f);
    h += .040f * exp(-(x - .38f) * (x - .38f) / .020f - (q.y - .12f) * (q.y - .12f) / .024f);
    const float bl = q.y - .470f + .020f * cos(x * 26.f) * step(x, .16f); h += .050f * exp(-x * x / .022f - bl * bl / .0014f) + .058f * exp(-x * x / .016f - (q.y - .545f) * (q.y - .545f) / .0016f);
    return h;
}
static float4 dm_visage(float2 q, float ouvert, float trois, float3 teinte, float temps, float aa, float lignes, float3 metal, float2 vise, float3 L) {
    const float w = .68f * (1.f - .34f * smoothstep(.05f, 1.f, q.y)), k = sqrt(q.x * q.x / (w * w) + q.y * q.y * 1.06f);
    if (k > 1.02f + aa) return float4(0.f);
    const float e = .006f, h = dm_modele(q); const float3 n = normalize(float3(-(dm_modele(q + float2(e, 0.f)) - h) / e, -(dm_modele(q + float2(0.f, e)) - h) / e, 1.f));
    const float lum = saturate(dot(n, L)), contre = saturate(dot(n, normalize(float3(.80f, .30f, .30f)))), dos = saturate(1.f - n.z), bord = dos * dos, sp = pow(saturate(dot(n, normalize(L + float3(0.f, 0.f, 1.f)))), 26.f);
    float3 c = mix(float3(.055f, .020f, .110f), metal, lum) + dm_MAGENTA * contre * .22f + teinte * bord * .42f + float3(1.f, .90f, .66f) * sp * .42f;
    // Des lignes de lumière épousent le relief et montent vers le troisième œil.
    const float g = h * lignes + q.y * 2.2f + temps * .22f, li = abs(fract(g) - .5f) * 2.f, fin = clamp(aa * 34.f, .10f, .9f);
    c = mix(c, teinte * (1.15f + .5f * sin(g * 1.7f)), (1.f - smoothstep(.10f, .10f + fin, li)) * .72f * smoothstep(.9f, .25f, fin));
    const float4 o = dm_oeil(float2(abs(q.x) - .26f, q.y + .10f) / .175f, ouvert, vise * float2(q.x < 0.f ? -1.f : 1.f, 1.f), dm_TURQUOISE, aa / .175f); c = mix(c, o.rgb, o.a);
    const float4 o3 = dm_oeil(float2(q.y + .52f, q.x) / .150f, trois, float2(0.f), dm_MAGENTA * 1.5f, aa / .150f); c = mix(c, o3.rgb, o3.a);
    c *= mix(.30f, 1.f, smoothstep(.0f, .030f, abs(q.y - .505f - .012f * cos(q.x * 24.f)) + smoothstep(.12f, .20f, abs(q.x)))); // la bouche, close
    c *= 1.f - .55f * smoothstep(.62f, 1.f, k); // le volume : les joues tournent dans l'ombre
    return float4(c, 1.f - smoothstep(1.f - aa * 1.5f, 1.f + aa, k));
}

// ── Niveaux 2 et 3 : des murs d'yeux qui s'ouvrent au passage de la boule ; puis des masques géants, en relief. ─────
// Repère d'une paroi : u en travers, v vers le menton. Rend la case, le point dans la case, et les deux axes.
struct dm_Case { float2 id, local; float3 T, B; };
static dm_Case dm_paroi(TripPoint p, float2 pas, float quinconce) {
    const float z = p.repos.z + p.chemin; float2 q; dm_Case c;
    if (p.sorte == 1 || (p.sorte > 2 && abs(p.normale.y) > .6f && p.normale.y > 0.f)) { q = float2(p.repos.x + .5f * pas.x, z); c.T = float3(1.f, 0.f, 0.f); c.B = float3(0.f, 0.f, 1.f); }
    else if (p.sorte == 2 || (p.sorte > 2 && abs(p.normale.y) > .6f)) { q = float2(p.repos.x + .5f * pas.x, -z); c.T = float3(1.f, 0.f, 0.f); c.B = float3(0.f, 0.f, -1.f); }
    else if (p.sorte > 2 && abs(p.normale.z) > .6f) { q = p.repos.xy + .5f * pas; c.T = float3(1.f, 0.f, 0.f); c.B = float3(0.f, 1.f, 0.f); }
    else { q = float2(z, p.repos.y + p.demi.y); c.T = float3(0.f, 0.f, 1.f); c.B = float3(0.f, 1.f, 0.f); }
    const float rang = floor(q.y / pas.y); q.x += quinconce * .5f * pas.x * fmod(abs(rang), 2.f);
    c.id = float2(floor(q.x / pas.x), rang); c.local = (fract(q / pas) - .5f) * pas; return c;
}
static float3 dm_mursYeux(TripPoint p, float3 N, float3 V) {
    const float2 pas = p.sorte > 2 ? float2(118.f, 78.f) : float2(212.f, p.sorte == 0 ? p.demi.y * 2.f / 3.f : 132.f); const dm_Case s = dm_paroi(p, pas, 1.f);
    const float large = min(pas.x * .47f, pas.y * .74f), h = dm_hash2(s.id + float(min(p.sorte, 4)) * 17.f), aa = clamp(p.grain / large * 1.2f, .004f, .5f), fin = smoothstep(.40f, .06f, aa);
    const float2 q = s.local / large; const float3 centre = p.repos - s.T * s.local.x - s.B * s.local.y, d = p.boule - centre; const float loin = length(d);
    const float pres = p.rayon > 0.f ? exp(-loin * loin / 620000.f) : .35f, cligne = 1.f - .96f * smoothstep(.972f, .988f, sin(p.temps * .8f + h * 50.f));
    const float ouvert = max(mix(.30f + .30f * h, 1.05f, pres) * cligne, .02f); const float2 vise = p.rayon > 0.f ? float2(dot(d, s.T), dot(d, s.B)) / (loin * .75f + 60.f) : dm_vise(p.temps);
    const float3 teinte = h < .34f ? dm_TURQUOISE : h < .67f ? dm_MAGENTA * 1.35f : dm_ACID * .95f;
    // Autour de l'œil : des paupières gravées, or sur laque, jusqu'au joint.
    const float b = abs(q.y) - .60f * max(1.f - q.x * q.x, -.6f) * ouvert, onde = b * 5.2f - p.temps * .10f, li = abs(fract(onde) - .5f) * 2.f, larg = clamp(aa * 9.f, .08f, .95f), trait = (1.f - smoothstep(.16f, .16f + larg, li)) * fin;
    const float2 pente = float2(1.2f * q.x * ouvert, q.y < 0.f ? -1.f : 1.f) * (sin(onde * dm_TAU) * .55f * fin + .55f * exp(-b * b * 26.f) * sign(b)); const float3 n = normalize(N - s.T * pente.x * .5f - s.B * pente.y * .5f);
    const float bord = min(pas.x * .5f - abs(s.local.x), pas.y * .5f - abs(s.local.y)), joint = 1.f - smoothstep(2.f, 5.f + p.grain * 1.5f, bord), cadre = smoothstep(4.f, 6.f + p.grain, bord) * (1.f - smoothstep(10.f, 12.f + p.grain * 1.5f, bord));
    float3 base = mix(dm_OBSIDIAN * 2.2f, mix(dm_VIOLET, teinte * .32f, .45f), .5f + .5f * sin(onde * 1.7f + h * 9.f)); base = mix(base, dm_GOLD, max(trait * .85f, cadre * .9f));
    float3 c = dm_shadeMetal(base, n, V, p.repos, p.boule, p.rayon, .35f + .5f * max(trait, cadre), .24f, mix(dm_TURQUOISE, dm_VIOLET, .5f) * .7f) + base * .16f;
    const float4 o = dm_oeil(q, ouvert, vise, teinte, aa); c = mix(c, o.rgb * (.62f + .75f * pres), o.a) + teinte * exp(-dot(q, q) * 1.8f) * .09f * pres;
    return c * (1.f - .85f * joint);
}
static float3 dm_mursMasques(TripPoint p, float3 N) {
    const float2 pas = p.sorte == 0 ? float2(318.f, p.demi.y * 2.f) : float2(p.demi.x, 372.f); dm_Case s = dm_paroi(p, pas, 0.f);
    const float T = min(pas.x * .60f, pas.y * .455f), h = dm_hash2(s.id * 1.7f + float(p.sorte) * 11.f), aa = p.grain / T * 1.3f;
    const float3 centre = p.repos - s.T * s.local.x - s.B * s.local.y, d = p.boule - centre; const float loin = length(d), pres = p.rayon > 0.f ? exp(-loin * loin / 900000.f) : .4f;
    float2 q = s.local / T; q.y += .02f;
    const float2 vue = float2(dot(p.regard, s.T), dot(p.regard, s.B)) / max(-dot(p.regard, N), .30f); q += vue * (dm_modele(q) - .30f) * .30f; // le relief glisse avec le regard : le masque sort du mur
    const float3 teinte = mix(dm_zoneAccent(h), dm_TURQUOISE, .45f), metal = h < .45f ? dm_GOLD * .66f : h < .75f ? mix(dm_TURQUOISE, dm_VIOLET, .35f) * .62f : mix(dm_MAGENTA, dm_VIOLET, .4f) * .95f;
    const float3 vers = p.rayon > 0.f ? p.boule - p.repos : float3(0.f, -200.f, 0.f); const float3 L = normalize(float3(dot(vers, s.T), dot(vers, s.B), abs(dot(vers, N)) + 60.f) + float3(-.15f, -.55f, .35f) * length(vers) * .6f);
    // Autour du masque, la coiffe : des rayons d'or et de laque, et le cadre.
    const float a = atan2(q.x, -q.y), r = length(q * float2(1.25f, 1.f)), nr = 30.f, raie = .5f + .5f * cos(a * nr + 2.f * sin(r * 5.f - p.temps * .35f)), net = smoothstep(.35f, .05f, aa * nr / max(r, .3f) * .25f);
    const float tr = mix(.42f, smoothstep(.45f, .62f, raie), net), bord = min(pas.x * .5f - abs(s.local.x), pas.y * .5f - abs(s.local.y)), cadre = smoothstep(5.f, 7.f + p.grain, bord) * (1.f - smoothstep(15.f, 17.f + p.grain, bord));
    float3 c = mix(dm_OBSIDIAN * 1.7f + metal * .10f, metal * .62f, tr) * (.30f + .55f * smoothstep(1.7f, .95f, r)) + teinte * exp(-pow(max(r - 1.f, 0.f) * 4.2f, 2.f)) * (.10f + .30f * pres);
    c = mix(c, dm_GOLD * (.30f + .75f * pres), cadre * .85f);
    const float2 vise = p.rayon > 0.f ? float2(dot(d, s.T), dot(d, s.B)) / (loin * .72f + 80.f) : dm_vise(p.temps); const float cligne = 1.f - .96f * smoothstep(.975f, .99f, sin(p.temps * .7f + h * 60.f));
    const float4 v = dm_visage(q, (.42f + .58f * pres) * cligne, max(.04f, smoothstep(.45f, .9f, pres)), teinte, p.temps + h * 20.f, aa, 13.f, metal, vise, L);
    c = mix(c, v.rgb * (.50f + .85f * pres), v.a);
    return c * (1.f - .9f * (1.f - smoothstep(1.5f, 4.5f + p.grain, bord)));
}
float3 prismeBMatiere(TripPoint p, float3 couleur, texture2d<float> hdr) {
    if (p.sorte == 5) return mix(couleur, dm_GOLD * .32f + dm_TURQUOISE * .10f, .6f);
    const float3 N = dot(p.regard, p.normale) > 0.f ? -p.normale : p.normale, V = -p.regard; const float k = p.sorte <= 2 ? smoothstep(2.10f, 2.90f, p.niveau) : 0.f;
    float3 c = float3(0.f); if (k < 1.f) c = dm_mursYeux(p, N, V); if (k > 0.f) c = mix(c, dm_mursMasques(p, N), k);
    return c * .84f * (.96f + .04f * cos(dm_TAU * (p.mesure - .15f)));
}

// --- 3. Niveau 3 : relief en arches de chrysanthème (jamais négatif) ---

float2 prismeBRelief(float3 repos, float2 demi, float temps, float battement) {
    const float fold = dm_chrysFold(repos, demi, temps);
    const float pulse = 1.0f + 0.03f * battement;
    // Recul nul sur les nervures des pétales, profond dans les courbes entre pétales.
    return max(float2(0.24f, 0.36f) * (fold * pulse), float2(0.0f));
}

// --- 4. Niveau 4 : grand dôme temple, gradins, couronnes et êtres sculptés ---

// Distance signée des êtres assis sur les gradins.
// kind : 0 bouffon mécanique, 1 mante bijoutée, 2 visage aux nombreux yeux.
static float dm_sdEntity(float3 p, float kind, float headYaw, float headPitch,
                         float seed, thread float& matId) {
    // Symétrie exacte gauche-droite sur le corps et le visage.
    const float3 ps = float3(abs(p.x), p.y, p.z);
    // Torse/collerette fixe sur le gradin (y positif = vers le bas).
    float body = dm_sdEllipsoid(p - float3(0.0f, 118.0f, 0.0f), float3(82.0f, 88.0f, 52.0f));
    // Épaulettes / collerette.
    const float shoulder = dm_sdEllipsoid(ps - float3(78.0f, 56.0f, -8.0f), float3(34.0f, 24.0f, 34.0f));
    body = dm_smin(body, shoulder, 18.0f);

    // Repère de la tête, tournée vers la boule !
    float3 hp = p - float3(0.0f, -20.0f, -12.0f);
    hp.xz = dm_rot2(hp.xz, headYaw);
    hp.yz = dm_rot2(hp.yz, headPitch);
    const float3 hps = float3(abs(hp.x), hp.y, hp.z);

    float head = 1e5f;
    float ornament = 1e5f;
    float eyes = 1e5f;

    if (kind < 0.34f) {
        // Bouffon mécanique à double bonnet pointu et collerette découpée.
        head = dm_sdEllipsoid(hp, float3(54.0f, 66.0f, 50.0f));
        // Nez/menton ciselé.
        head = dm_smin(head, dm_sdEllipsoid(hp - float3(0.0f, 10.0f, -44.0f), float3(10.0f, 20.0f, 16.0f)), 6.0f);
        // Double bonnet pointu recourbé.
        const float3 hornA = float3(38.0f, -72.0f, 4.0f);
        const float3 hornTip = float3(92.0f, -155.0f, 36.0f);
        ornament = dm_sdCapsule(hps, float3(22.0f, -52.0f, 0.0f), hornA, 22.0f);
        ornament = dm_smin(ornament, dm_sdCapsule(hps, hornA, hornTip, 11.0f), 8.0f);
        // Grelot d'or au bout du bonnet.
        ornament = min(ornament, length(hps - hornTip) - 16.0f);
        // Collerette à pointes.
        const float ruff = length(float2(length(p.xz) - 72.0f, (p.y - 36.0f) * 1.6f)) - 22.0f;
        ornament = min(ornament, ruff);
        eyes = length(hps - float3(22.0f, -8.0f, -42.0f)) - 11.5f;
    } else if (kind < 0.67f) {
        // Mante géante couverte de bijoux : tête triangulaire, antennes d'or, pattes jointes.
        head = dm_sdEllipsoid(hp, float3(62.0f, 44.0f, 36.0f));
        head = dm_smin(head, dm_sdEllipsoid(hp - float3(0.0f, 34.0f, -12.0f), float3(24.0f, 34.0f, 22.0f)), 14.0f);
        // Grands yeux composés aux angles de la tête triangulaire.
        eyes = length(hps - float3(48.0f, -10.0f, -22.0f)) - 21.0f;
        // Antennes balayées couronnant la tête.
        ornament = dm_sdCapsule(hps, float3(18.0f, -38.0f, -8.0f), float3(76.0f, -135.0f, 28.0f), 5.5f);
        ornament = min(ornament, dm_sdCapsule(hps, float3(76.0f, -135.0f, 28.0f), float3(112.0f, -162.0f, 52.0f), 3.8f));
        // Pattes ravisseuses repliées devant le torse.
        const float arm1 = dm_sdCapsule(ps, float3(58.0f, 70.0f, -18.0f), float3(88.0f, 128.0f, -52.0f), 13.0f);
        const float arm2 = dm_sdCapsule(ps, float3(88.0f, 128.0f, -52.0f), float3(34.0f, 82.0f, -76.0f), 10.5f);
        ornament = min(ornament, min(arm1, arm2));
        // Bijou frontal en losange.
        ornament = min(ornament, dm_sdBox3(hp - float3(0.0f, -24.0f, -34.0f), float3(11.0f, 16.0f, 9.0f)));
    } else {
        // Visage monumental aux trop nombreux yeux (5 yeux + diadème en soleil).
        head = dm_sdEllipsoid(hp, float3(66.0f, 84.0f, 52.0f));
        // Diadème en couronne étagée.
        const float crownBand = dm_sdBox3(hp - float3(0.0f, -72.0f, -12.0f), float3(62.0f, 14.0f, 40.0f));
        const float spike = dm_sdCapsule(hps, float3(26.0f, -80.0f, -18.0f), float3(40.0f, -142.0f, 2.0f), 9.0f);
        const float spikeC = dm_sdCapsule(hp, float3(0.0f, -84.0f, -22.0f), float3(0.0f, -162.0f, -2.0f), 11.0f);
        ornament = min(crownBand, min(spike, spikeC));
        // 5 yeux sculptés (paire centrale, paire haute, troisième œil frontal).
        const float e1 = length(hps - float3(26.0f, -12.0f, -45.0f)) - 11.0f;
        const float e2 = length(hps - float3(42.0f, 22.0f, -36.0f)) - 9.5f;
        const float e3 = length(hp - float3(0.0f, -42.0f, -46.0f)) - 12.0f;
        eyes = min(min(e1, e2), e3);
        // Légère variation d'aura/collier.
        if (seed > 0.5f) {
            const float collar = length(float2(length(p.xz) - 76.0f, p.y - 54.0f)) - 14.0f;
            ornament = min(ornament, collar);
        }
    }

    float d = body;
    matId = 0.0f; // laque/émail
    if (head < d) { d = head; matId = 1.0f; }
    if (ornament < d) { d = ornament; matId = 2.0f; } // or poli
    if (eyes < d) { d = eyes; matId = 3.0f; }         // œil/gemme lumineuse
    return d;
}

static float3 dm_entityNormal(float3 p, float kind, float yaw, float pitch, float seed) {
    float m;
    const float e = 2.2f;
    const float2 k = float2(1.0f, -1.0f);
    return normalize(
        k.xyy * dm_sdEntity(p + k.xyy * e, kind, yaw, pitch, seed, m) +
        k.yyx * dm_sdEntity(p + k.yyx * e, kind, yaw, pitch, seed, m) +
        k.yxy * dm_sdEntity(p + k.yxy * e, kind, yaw, pitch, seed, m) +
        k.xxx * dm_sdEntity(p + k.xxx * e, kind, yaw, pitch, seed, m)
    );
}

// Intercepte les deux travées les plus proches pour afficher les êtres sur les gradins.
static bool dm_hitNearestEntity(float3 ro, float3 rd, float3 ballAbs, float temps,
                                thread float& hitT, thread float3& hitCol, thread float& hitKind) {
    const float bayLen = 860.0f;
    const float baseBay = floor(ro.z / bayLen);
    const float side = rd.x >= 0.0f ? 1.0f : -1.0f;
    bool found = false;
    hitT = 1e6f;

    for (int i = 0; i < 3; ++i) {
        const float bay = baseBay + float(i);
        const float zC = (bay + 0.5f) * bayLen;
        if (zC + 220.0f < ro.z && rd.z >= 0.0f) continue;
        const float h = dm_hash2(float2(bay * 0.73f, side * 3.1f + 7.4f));
        const float3 ePos = float3(side * 555.0f, 18.0f + (h - 0.5f) * 32.0f, zC);
        const float3 oc = ro - ePos;
        const float b = dot(oc, rd);
        const float radB = 225.0f;
        const float disc = b * b - (dot(oc, oc) - radB * radB);
        if (disc <= 0.0f) continue;
        const float t0 = max(0.0f, -b - sqrt(disc));
        const float t1 = -b + sqrt(disc);
        if (t1 < 0.0f || t0 >= hitT) continue;

        // Rotation de la tête vers la boule (ou l'origine si pas de boule).
        const float3 toBall = ballAbs - ePos;
        // Repère local : +z vers l'intérieur du couloir (x = 0 -> dir = -side).
        const float localFwd = -side * toBall.x;
        const float localRight = -side * toBall.z;
        const float yaw = clamp(atan2(localRight, max(abs(localFwd), 120.0f)) * 0.72f, -0.78f, 0.78f);
        const float pitch = clamp(-atan2(toBall.y, max(length(toBall.xz), 160.0f)) * 0.55f, -0.42f, 0.42f);
        const float kind = fract(bay * 0.37f + (side > 0.0f ? 0.0f : 0.33f));

        float t = t0;
        float matId = 0.0f;
        for (int s = 0; s < 16; ++s) {
            const float3 w = ro + rd * t - ePos;
            // Oriente l'être vers le couloir (-side en x).
            const float3 lp = float3(-side * w.z, w.y, side * w.x);
            const float d = dm_sdEntity(lp, kind, yaw, pitch, h, matId);
            if (d < 3.0f) {
                if (t < hitT) {
                    const float3 nl = dm_entityNormal(lp, kind, yaw, pitch, h);
                    const float3 nw = normalize(float3(side * nl.z, nl.y, -side * nl.x));
                    const float3 hitP = ro + rd * t;
                    float3 albedo = dm_VIOLET * 0.62f;
                    float metallic = 0.32f;
                    float rough = 0.24f;
                    if (matId > 2.5f) {
                        albedo = kind < 0.34f ? dm_TURQUOISE : (kind < 0.67f ? dm_ACID : dm_TURQUOISE);
                        metallic = 0.15f;
                        rough = 0.08f;
                    } else if (matId > 1.5f) {
                        albedo = dm_GOLD;
                        metallic = 0.94f;
                        rough = 0.14f;
                    } else if (matId > 0.5f) {
                        albedo = kind < 0.34f ? mix(dm_IVORY * 0.85f, dm_MAGENTA * 0.7f, step(0.0f, lp.x))
                               : kind < 0.67f ? mix(dm_ACID * 0.68f, dm_TURQUOISE * 0.68f, 0.5f + 0.5f * sin(lp.y * 0.08f))
                                              : mix(dm_OBSIDIAN * 2.0f, dm_GOLD * 0.75f, smoothstep(0.6f, 0.95f, abs(sin(lp.y * 0.06f + lp.x * 0.05f))));
                        metallic = 0.48f;
                        rough = 0.20f;
                    } else {
                        // Étoffe brodée du corps : damier/rayures or, magenta, turquoise.
                        const float pat = smoothstep(-0.15f, 0.15f, sin(lp.x * 0.085f + lp.y * 0.065f) * cos(lp.y * 0.085f - lp.x * 0.045f));
                        albedo = mix(dm_VIOLET * 0.68f, h > 0.5f ? dm_MAGENTA * 0.68f : dm_TURQUOISE * 0.62f, pat);
                        metallic = 0.38f;
                        rough = 0.28f;
                    }
                    const float3 skyTint = mix(dm_TURQUOISE * 0.5f + dm_MAGENTA * 0.3f, dm_GOLD * 0.9f, 0.35f);
                    float3 c = dm_shadeMetal(albedo, nw, -rd, hitP, ballAbs, 30.0f, metallic, rough, skyTint);
                    // Les yeux portent une lueur interne nette et calme.
                    if (matId > 2.5f) c += albedo * 0.42f;
                    // Brume d'or et violet selon la distance dans le temple.
                    const float fog = 1.0f - exp(-t * 0.00028f);
                    hitCol = mix(c, dm_VIOLET * 0.22f + dm_GOLD * 0.06f, fog);
                    hitT = t;
                    hitKind = kind;
                    found = true;
                }
                break;
            }
            t += d * 0.92f;
            if (t > t1) break;
        }
    }
    return found;
}

TripLieu prismeBLieu(TripPoint p, float k) {
    TripLieu l = tripLieuFerme();
    const float k1 = saturate(k);
    const float k2 = saturate(k - 1.0f);

    // Murs percés (sorte 3) et obstacles (sorte 4) restent 100% pleins et solides !
    if (p.sorte > 2) {
        if (k1 <= 0.02f) return l;
        const float r = length(p.repos.xy);
        const float ang = atan2(p.repos.y, p.repos.x + 1e-5f);
        const float aa = clamp(p.grain * 0.015f, 0.01f, 0.3f);
        const float rings = dm_line(fract(r / 110.0f) - 0.5f, 0.08f, aa);
        const float spokes = dm_line(fract(ang * (12.0f / dm_TAU)) - 0.5f, 0.06f, aa);
        float3 col = mix(dm_OBSIDIAN * 1.5f, dm_VIOLET * 0.48f, smoothstep(0.0f, 320.0f, r));
        col = mix(col, dm_TURQUOISE * 0.65f, spokes * 0.65f);
        col = mix(col, dm_GOLD * 0.92f, rings * 0.88f);
        l.couleur = col * 0.72f;
        l.part = k1 * 0.78f;
        l.ciel = 0.0f;
        return l;
    }

    const float front = lieuFront(p.distance, k1);
    const float zAbs = p.repos.z + p.chemin;
    const float3 ro = float3(p.repos.xy, zAbs);
    const float3 rd = normalize(p.regard);
    const float3 ballAbs = float3(p.boule.xy, p.boule.z + p.chemin);
    const float g = max(p.grain, 0.5f);

    // Sol (sorte 2) : allée de cérémonie en laque noire et chevrons d'or.
    if (p.sorte == 2) {
        const float gx = abs(p.repos.x) / max(p.demi.x, 1.0f);
        const float chev = abs(fract((zAbs * 0.0022f) + gx * 1.1f) - 0.5f);
        const float aa = clamp(g * 0.008f, 0.01f, 0.25f);
        const float goldLine = dm_line(chev - 0.25f, 0.045f, aa) * (1.0f - p.file * 0.55f);
        const float rail = smoothstep(0.76f, 0.92f, gx);
        float3 floorCol = dm_OBSIDIAN * 1.2f + dm_VIOLET * 0.22f * (1.0f - gx);
        floorCol = mix(floorCol, dm_TURQUOISE * 0.45f, rail * 0.55f);
        floorCol = mix(floorCol, dm_GOLD * 0.82f, goldLine * 0.75f);
        const float fog = 1.0f - exp(-p.distance * 0.00024f);
        l.couleur = mix(floorCol, dm_VIOLET * 0.22f + dm_TURQUOISE * 0.08f, fog * 0.75f);
        l.part = front * 0.92f;
        // Au lointain et pendant l'envol, le sol s'ouvre aussi sur la coupole.
        l.ciel = max(smoothstep(4200.0f, 8200.0f, p.distance) * front, k2);
        l.verre = mix(dm_VIOLET * 0.45f + dm_GOLD * 0.35f, float3(1.0f), k2);
        return l;
    }

    if (max(front, k2) < 0.002f) return l;
    // Dôme cylindrique immense autour du couloir (rayon ~920 cm).
    const float R = max(p.demi.x, p.demi.y) * 3.0f;
    const float aC = max(dot(rd.xy, rd.xy), 1e-5f);
    const float bC = dot(ro.xy, rd.xy);
    const float cC = dot(ro.xy, ro.xy) - R * R;
    const float disc = max(bC * bC - aC * cC, 0.0f);
    const float tDome = max(0.0f, (-bC + sqrt(disc)) / aC);
    const float3 hitD = ro + rd * tDome;
    const float dAng = atan2(hitD.y, hitD.x + 1e-5f);
    const float dZ = hitD.z;

    // 1. Coupole et couronnes tournantes en sens contraire sur la paroi du dôme.
    const float tierZ = dZ / 430.0f;
    const float tierId = floor(tierZ);
    const float tierF = fract(tierZ);
    const float spinDir = fmod(abs(tierId), 2.0f) < 0.5f ? 1.0f : -1.0f;
    const float crownU = dAng * (16.0f / dm_TAU) + p.temps * 0.14f * spinDir + tierId * 0.25f;
    const float crownTri = abs(fract(crownU) - 0.5f) * 2.0f;
    const float crownMask = step(tierF, 0.42f + 0.36f * crownTri);
    const float crownTrim = 1.0f - smoothstep(0.0f, 0.09f, abs(tierF - (0.42f + 0.36f * crownTri)));
    const float isWindow = (1.0f - crownMask) * smoothstep(0.08f, 0.25f, abs(dAng + dm_PI * 0.5f));

    // Gradins latéraux (y > -120 cm) en blocs d'obsidienne, or et turquoise.
    const float isGradin = smoothstep(-40.0f, 120.0f, hitD.y);
    const float stepBands = fract(hitD.y * 0.012f + 0.2f * sin(dZ * 0.002f));
    const float stepGold = 1.0f - smoothstep(0.0f, 0.12f, abs(stepBands - 0.5f));

    const float3 crownCol = mix(dm_VIOLET * 0.58f,
                                dm_zoneAccent(dm_hash2(float2(tierId, 2.3f))),
                                0.38f + 0.25f * step(0.55f, crownTri));
    float3 domeCol = mix(crownCol, dm_GOLD * 0.96f, crownTrim * 0.92f);
    domeCol = mix(domeCol,
                  mix(dm_OBSIDIAN * 1.4f, dm_TURQUOISE * 0.45f, stepBands) + dm_GOLD * (stepGold * 0.42f),
                  isGradin * 0.72f);
    // Arches fines du couloir (cadrage de premier plan).
    const float archF = abs(fract(zAbs / 860.0f) - 0.5f);
    const float archMask = smoothstep(0.45f, 0.495f, archF) * (1.0f - p.file * 0.5f);
    domeCol = mix(domeCol, dm_GOLD * 0.85f + dm_VIOLET * 0.25f, archMask * 0.82f);

    const float domeFog = 1.0f - exp(-tDome * 0.00024f);
    domeCol = mix(domeCol, dm_VIOLET * 0.24f + dm_TURQUOISE * 0.08f, domeFog);

    // 2. Intercepte les êtres assis sur les gradins devant le dôme.
    float entT = 1e6f;
    float3 entCol = float3(0.0f);
    float entKind = 0.0f;
    const bool hasEnt = dm_hitNearestEntity(ro, rd, ballAbs, p.temps, entT, entCol, entKind);

    float3 finalCol = hasEnt && entT < tDome ? entCol : domeCol;
    float openSky = 0.0f;
    if (!hasEnt || entT >= tDome) {
        // Ouverture vers la coupole / l'envol par les fenêtres des couronnes et le fond.
        const float oculus = smoothstep(3200.0f, 6800.0f, p.distance) * (1.0f - archMask);
        openSky = max(isWindow * (1.0f - isGradin) * 0.78f * (1.0f - archMask), oculus);
    }

    // Assombrit légèrement le niveau 4 pour laisser la boule dominer l'image.
    l.couleur = finalCol * 0.88f;
    l.part = front;
    l.ciel = max(openSky * front, k2);
    l.verre = mix(mix(dm_TURQUOISE * 0.65f, dm_GOLD * 0.95f, 0.5f), float3(1.0f), k2);
    return l;
}

// --- 5. Envol : 4 actes sur 8 secondes (+ coupole à envol = 0) ---

// Acte 0 (0..0.25) et fond de coupole : couronnes tournantes et chrysanthème de lames.
static float3 dm_envolChrys(float2 ecran, float r0, float u, float temps, float pixel) {
    // Progression de plongée dans la fleur.
    const float dive = 0.25f * temps + 4.4f * u * u + 2.2f * u;
    const float rings = 1.95f;
    const float rho = log2(max(r0, 0.001f)) * rings + dive;
    const float base = floor(rho);
    float3 col = float3(0.0f);
    float rest = 1.0f;

    for (int i = 2; i >= -3 && rest > 0.02f; --i) {
        const float n = base + float(i);
        const float scale = exp2((n - dive) / rings);
        const float spin = (fmod(abs(n), 2.0f) < 0.5f ? 1.0f : -1.0f) * (0.14f * temps + 0.35f * u);
        const float2 q = dm_rot2(ecran / max(scale, 0.002f), spin + n * 0.19f);
        const float r = max(length(q), 0.001f);
        const float t = log2(r) * rings / 2.15f;
        if (t <= 0.0f || t > 1.2f) continue;

        const float nPetals = 16.0f + 8.0f * fmod(abs(n), 2.0f);
        const float ang = atan2(q.y, q.x + 1e-5f);
        const float tour = ang * (nPetals / dm_TAU);
        const float x = fract(tour) - 0.5f;
        const float halfW = 0.48f * pow(max(t, 0.0f), 0.58f) * (1.0f - 0.38f * t * t);
        const float px = clamp(pixel * 1.1f / max(scale * r, 0.001f) * (nPetals / dm_TAU), 0.002f, 0.3f);
        const float edge = halfW - abs(x);
        const float m = smoothstep(0.0f, px * 1.6f + 0.003f, edge);
        if (m <= 0.001f) continue;

        // Lame de pétale facettée (deux plans vifs séparés par une arête d'or).
        const float side = x >= 0.0f ? 1.0f : -1.0f;
        const float facet = 0.55f + 0.45f * side * (0.7f * sin(ang + n) + 0.3f);
        const float midRib = 1.0f - smoothstep(0.0f, 0.05f + px * 1.2f, abs(x));
        const float rimGold = 1.0f - smoothstep(0.0f, 0.06f + px * 1.4f, abs(edge));
        const float3 faceCol = fmod(abs(n), 3.0f) < 1.0f ? dm_TURQUOISE
                             : (fmod(abs(n), 3.0f) < 2.0f ? dm_MAGENTA : dm_VIOLET * 1.4f);
        // Vers l'extérieur (t -> 1), laque noire ; vers la pointe, couleur pure vive.
        float3 pCol = mix(faceCol * (0.35f + 0.65f * facet), dm_OBSIDIAN * 2.0f, smoothstep(0.45f, 1.05f, t));
        pCol = mix(pCol, dm_GOLD * 1.05f, max(midRib * 0.85f, rimGold * 0.92f));
        // Ombre portée du rang supérieur et brume violet-or entre les plans.
        const float depthShade = smoothstep(1.1f, 0.2f, t);
        const float planeFog = smoothstep(-2.5f, 2.5f, float(i));
        pCol = mix(pCol * (0.40f + 0.60f * depthShade), dm_VIOLET * 0.35f + dm_GOLD * 0.14f, planeFog * 0.32f);

        col += pCol * (m * rest);
        rest *= (1.0f - m * 0.96f);
    }

    // Fond profond : cœur de la coupole dorée et ciel indigo-turquoise.
    const float3 heart = mix(dm_OBSIDIAN * 2.0f + dm_VIOLET * 0.55f, dm_GOLD * 0.95f, exp(-r0 * 5.0f));
    return col + heart * rest;
}

// ── Acte 2 : un tunnel d'yeux. Ils s'ouvrent tour à tour, du fond vers nous, et nous suivent. ─────
static float3 dm_tunnelYeux(float2 ecran, float r0, float u, float temps, float pixel) {
    const float N = 10.f, k = N / dm_TAU, a = atan2(ecran.y, ecran.x) + .10f * sin(log(r0) * 1.6f - temps * .25f), v = log(r0) * k - u * 7.f - temps * .16f;
    const float rang = floor(v), x = a * k + .5f * fmod(abs(rang), 2.f), col = floor(x); const float2 q = float2(fract(x) - .5f, fract(v) - .5f);
    const float h = dm_hash2(float2(fmod(col + 40.f, N), rang)), aa = clamp(pixel / max(r0, .004f) * k * 1.4f, .004f, .5f);
    const float3 teinte = mix(dm_zoneAccent(fract(rang * .31f + .1f)), dm_TURQUOISE, .25f);
    // Le filigrane d'or entre les yeux : losanges, perles, écailles.
    const float los = abs(q.x) + abs(q.y), perle = length(abs(q) - .5f);
    float3 c = mix(dm_OBSIDIAN * 1.5f, dm_VIOLET * .55f, smoothstep(.7f, .2f, los)) + teinte * .06f * (.5f + .5f * sin(los * 60.f - temps * 1.3f)) * smoothstep(.5f, .02f, aa * 6.f);
    c += dm_GOLD * (dm_line(los - .50f, .012f, aa) * .85f + dm_line(los - .435f, .005f, aa) * .55f) + mix(dm_GOLD, teinte, .5f) * (1.f - smoothstep(.055f, .06f + aa, perle)) * .9f;
    const float eveil = smoothstep(.05f + .45f * h, .30f + .45f * h, u * 1.15f + .12f), cligne = 1.f - .96f * smoothstep(.965f, .985f, sin(temps * .9f + h * 40.f));
    const float2 p = float2(q.x, -q.y) / .40f; const float4 o = dm_oeil(p, max(eveil * cligne, .02f), dm_vise(temps), teinte, aa / .40f);
    c = mix(c, o.rgb, o.a) + teinte * exp(-dot(p, p) * 1.6f) * .10f * eveil;
    c *= .35f + .75f * smoothstep(-.02f, .55f, r0);
    return mix(c, mix(dm_GOLD, float3(1.f, .92f, .80f), .4f) * .85f, exp(-r0 * r0 * 90.f)); // la lumière au bout
}

// ── Acte 3 : le cercle des êtres penchés sur nous ; puis le plus grand, dont le troisième œil s'ouvre et nous avale. ─────
static float3 dm_cercle(float2 ecran, float r0, float u, float temps, float pixel) {
    const float a = atan2(ecran.y, ecran.x), plonge = smoothstep(.58f, 1.f, u);
    // La roue de lumière derrière eux.
    const float p1 = .5f + .5f * cos(a * 16.f + temps * .20f + 2.2f * sin(r0 * 5.f - temps * .5f)), p2 = .5f + .5f * cos(a * 32.f - temps * .13f - r0 * 9.f), anneau = .5f + .5f * sin(r0 * 17.f - temps * 1.4f - u * 9.f);
    float3 c = dm_OBSIDIAN * 1.4f + mix(dm_VIOLET, dm_TURQUOISE * .42f, p1) * (.20f + .55f * pow(p2, 3.f)) + dm_GOLD * pow(p1, 9.f) * anneau * .34f + dm_MAGENTA * pow(1.f - p1, 8.f) * (1.f - anneau) * .22f;
    c *= smoothstep(-.1f, .5f, r0) * (1.f - .45f * smoothstep(.8f, 1.9f, r0));
    // Huit visages en rond, le front vers le centre : ils se penchent sur nous.
    const float N = 8.f, tourne = temps * .035f, s = (a + tourne) * N / dm_TAU, id = floor(s), h = dm_hash1(fmod(id + 32.f, N) + 3.f), da = (fract(s) - .5f) * dm_TAU / N;
    const float R = mix(1.60f, .88f, smoothstep(0.f, .36f, u)) * (1.f + 1.1f * plonge) + .030f * sin(temps * .7f + h * 9.f), T = .33f * (1.f + .6f * plonge);
    const float2 q8 = float2(sin(da) * r0, cos(da) * r0 - R) / T;
    const float4 v8 = dm_visage(q8, (.55f + .45f * smoothstep(.1f, .5f, u)) * (1.f - .95f * smoothstep(.97f, .99f, sin(temps * .8f + h * 30.f))), 0.05f, mix(dm_zoneAccent(h), dm_TURQUOISE, .3f), temps + h * 9.f, pixel / T * 1.4f, 7.f, (h < .5f ? mix(dm_TURQUOISE, dm_VIOLET, .45f) * .55f : mix(dm_MAGENTA, dm_VIOLET, .35f) * .85f), dm_vise(temps), normalize(float3(-.35f, -.60f, .72f)));
    c = mix(c, v8.rgb * mix(float3(.62f, .58f, .85f), float3(.85f), smoothstep(.2f, .9f, r0)), v8.a);
    // Le grand visage vient à nous, puis on plonge dans son troisième œil.
    const float Tb = mix(.10f, .74f, smoothstep(.12f, .60f, u)), T0 = Tb * exp2(plonge * plonge * 5.2f); const float2 centre = float2(0.f, .52f * T0 - .52f * Tb * (1.f - plonge) - .03f * (1.f - plonge));
    const float2 q0 = (ecran - centre) / T0; const float ouvre3 = smoothstep(.40f, .62f, u);
    const float aur = exp(-pow(max(length(q0 * float2(1.35f, 1.f)) - .92f, 0.f) * 3.2f, 2.f)); c = mix(c, mix(dm_GOLD, dm_MAGENTA, .5f + .5f * sin(atan2(q0.y, q0.x) * 24.f + temps)) * .55f, aur * .55f * (1.f - plonge));
    const float4 v0 = dm_visage(q0, .30f + .70f * smoothstep(.25f, .45f, u), max(ouvre3, .03f), dm_TURQUOISE, temps, pixel / T0 * 1.4f, 15.f, dm_GOLD * .66f, dm_vise(temps), normalize(float3(-.35f, -.60f, .72f)));
    c = mix(c, v0.rgb, v0.a);
    if (plonge > 0.f) { // l'iris du troisième œil, fibre par fibre ; dans sa pupille, un puits de lumière
        const float2 p3 = float2(q0.y + .52f, q0.x) / .150f; const float r3 = length(p3), an = atan2(p3.y, p3.x);
        if (r3 < .475f) {
            const float k = saturate((r3 - .19f) / .28f), f1 = .5f + .5f * sin(an * 56.f + 4.f * sin(an * 9.f + r3 * 17.f)), f2 = .5f + .5f * sin(an * 131.f - 6.f * sin(r3 * 26.f + an * 5.f)), f3 = .5f + .5f * sin(an * 23.f + 3.f * sin(r3 * 31.f));
            float3 ir = mix(dm_GOLD * 1.1f, dm_MAGENTA * .85f, smoothstep(.06f, .34f, k)); ir = mix(ir, dm_TURQUOISE * .75f, smoothstep(.42f, .82f, k + .16f * (f3 - .5f)));
            ir *= .16f + .62f * pow(f1, 1.5f) + .34f * f2 * f1; ir += dm_GOLD * smoothstep(.82f, 1.f, f3 * f1) * .55f * (1.f - k); ir *= 1.f - .92f * smoothstep(.84f, 1.f, k); ir *= smoothstep(-.02f, .10f, k);
            const float rp = r3 / .19f, v = log(max(rp, .002f)) * 3.4f - temps * .55f - plonge * 5.f, x8 = an * 16.f / dm_TAU + .5f * floor(v), los = abs(fract(x8) - .5f) + abs(fract(v) - .5f);
            float3 puits = mix(dm_VIOLET * .30f, dm_TURQUOISE * .22f, .5f + .5f * sin(floor(v) * 2.1f)) * smoothstep(.0f, .8f, rp) + mix(dm_GOLD, dm_TURQUOISE, .5f + .5f * sin(floor(v) * 1.3f + an)) * exp(-pow((los - .5f) / .055f, 2.f)) * .75f + float3(1.f, .90f, .66f) * exp(-rp * rp * 9.f) * .9f;
            puits *= 1.f - smoothstep(.93f, 1.f, rp);
            const float fin = smoothstep(.10f, .45f, plonge) * saturate(ouvre3); c = mix(c, r3 < .19f ? puits * smoothstep(.15f, .7f, plonge) : ir, fin * (1.f - smoothstep(.455f, .475f, r3)));
        }
    }
    return c;
}

float3 prismeBEnvol(float3 regard, float envol, float retour, float temps, float battement, float mesure, float pixel) {
    const float3 d = normalize(regard); const float2 ecran = d.xy / max(d.z, .10f); const float r0 = max(length(ecran), .0008f);
    const float versYeux = smoothstep(.23f, .31f, envol), versCercle = smoothstep(.56f, .63f, envol);
    float3 col = float3(0.f);
    if (versYeux < 1.f) col = dm_envolChrys(ecran, r0, clamp(envol / .25f, 0.f, 1.f), temps, pixel);
    if (versYeux > 0.f && versCercle < 1.f) col = mix(col, dm_tunnelYeux(ecran, r0, saturate((envol - .23f) / .38f), temps, pixel), versYeux);
    if (versCercle > 0.f) col = mix(col, dm_cercle(ecran, r0, saturate((envol - .57f) / .43f), temps, pixel), versCercle);
    col *= .975f + .025f * cos(dm_TAU * (mesure - .18f)) + .01f * battement;
    const float exces = max(0.f, col.r - .54f * (col.r + col.g + col.b)); // pas de grande zone rouge
    col.gb += exces * 1.15f;
    return max(col, 0.f);
}
