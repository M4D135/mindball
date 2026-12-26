// DubB.metal : « la plage » (herbe, Jamaïque) — deuxième scène du trip Dub.
// Repère du couloir : x à droite, y VERS LE BAS, z profondeur, en centimètres.
// Profondeur continue d'une section à l'autre : z = p.repos.z + p.chemin.
// Aucun fwidth/dfdx/dfdy, aucune texture, aucune macro ; tout identifiant créé commence par dp_.

constant float3 dp_kSoleil = float3(0.600f, -0.220f, 0.769f);        // lumière dorée basse entrant par la droite
constant float3 dp_kSoleilVol = float3(-0.145f, -0.095f, 0.985f);    // soleil énorme en face, légèrement à gauche de la boule
constant float3 dp_kLune = float3(-0.260f, -0.275f, 0.926f);         // lune nocturne au-dessus du lagon
constant float3 dp_kAmpoule = float3(1.00f, 0.72f, 0.36f);           // guirlandes chaudes, fixes

// Palette usée par le sel, calibrée pour l'étalonnage du jeu (ombres riches, rouges retenus).
constant float3 dp_kBoisRouge = float3(0.205f, 0.046f, 0.028f);
constant float3 dp_kBoisOr = float3(0.285f, 0.162f, 0.038f);
constant float3 dp_kBoisVert = float3(0.042f, 0.128f, 0.058f);
constant float3 dp_kBoisTeal = float3(0.034f, 0.138f, 0.142f);
constant float3 dp_kBoisGris = float3(0.105f, 0.095f, 0.080f);
constant float3 dp_kBambou = float3(0.215f, 0.150f, 0.062f);
constant float3 dp_kSable = float3(0.245f, 0.182f, 0.106f);
constant float3 dp_kTurquoise = float3(0.022f, 0.245f, 0.258f);
constant float3 dp_kEauProfonde = float3(0.008f, 0.058f, 0.098f);

constant float dp_kBaie = 320.f;           // cm : largeur d'une travée de la véranda
constant float dp_kPileLarge = 280.f;      // cm : largeur de base d'une pile d'enceintes (niveau 4)
constant float dp_kPi = 3.14159265f;
constant float dp_kTau = 6.2831853f;

// ------------------------------------------------------------------ outils

static float dp_h1(float x) {
    float p = fract(x * 0.1031f);
    p *= p + 33.33f;
    p *= p + p;
    return fract(p);
}

static float2 dp_h2(float2 p) {
    float3 p3 = fract(float3(p.xyx) * float3(0.1031f, 0.1030f, 0.0973f));
    p3 += dot(p3, p3.yzx + 33.33f);
    return fract((p3.xx + p3.yz) * p3.zy);
}

static float dp_bruitD_hash(float2 i) {
    return tripHash(i);
}

// Bruit de valeur 2D et sa pente (x : valeur 0..1, yz : dérivées).
static float3 dp_bruitD(float2 p) {
    const float2 i = floor(p);
    const float2 f = fract(p);
    const float2 u = f * f * (3.f - 2.f * f);
    const float2 du = 6.f * f * (1.f - f);
    const float a = dp_bruitD_hash(i);
    const float b = dp_bruitD_hash(i + float2(1.f, 0.f));
    const float c = dp_bruitD_hash(i + float2(0.f, 1.f));
    const float e = dp_bruitD_hash(i + float2(1.f, 1.f));
    const float k = a - b - c + e;
    return float3(a + (b - a) * u.x + (c - a) * u.y + k * u.x * u.y,
                  du * float2(b - a + k * u.y, c - a + k * u.x));
}

// Bruit de valeur 3D lissé (fumée, nuages, crinière du lion).
static float dp_bruit3(float3 p) {
    const float3 i = floor(p);
    float3 f = fract(p);
    f = f * f * (3.f - 2.f * f);
    const float n00 = mix(tripHash(i.xy + i.z * float2(17.1f, 31.7f)),
                          tripHash(i.xy + float2(1.f, 0.f) + i.z * float2(17.1f, 31.7f)), f.x);
    const float n10 = mix(tripHash(i.xy + float2(0.f, 1.f) + i.z * float2(17.1f, 31.7f)),
                          tripHash(i.xy + float2(1.f, 1.f) + i.z * float2(17.1f, 31.7f)), f.x);
    const float z0 = mix(n00, n10, f.y);
    const float n01 = mix(tripHash(i.xy + (i.z + 1.f) * float2(17.1f, 31.7f)),
                          tripHash(i.xy + float2(1.f, 0.f) + (i.z + 1.f) * float2(17.1f, 31.7f)), f.x);
    const float n11 = mix(tripHash(i.xy + float2(0.f, 1.f) + (i.z + 1.f) * float2(17.1f, 31.7f)),
                          tripHash(i.xy + float2(1.f, 1.f) + (i.z + 1.f) * float2(17.1f, 31.7f)), f.x);
    const float z1 = mix(n01, n11, f.y);
    return mix(z0, z1, f.z);
}

static float dp_nuage3(float3 p) {
    return 0.56f * dp_bruit3(p) +
           0.30f * dp_bruit3(p * 2.07f + float3(5.3f, 11.7f, 2.9f)) +
           0.14f * dp_bruit3(p * 4.13f + float3(1.1f, 3.7f, 19.3f));
}

static float dp_smin(float a, float b, float k) {
    const float h = max(k - abs(a - b), 0.f) / max(k, 1e-4f);
    return min(a, b) - h * h * k * 0.25f;
}

static float dp_smax(float a, float b, float k) {
    return -dp_smin(-a, -b, k);
}

static float2 dp_rot2(float2 p, float a) {
    const float c = cos(a), s = sin(a);
    return float2(c * p.x - s * p.y, s * p.x + c * p.y);
}

static float dp_seg2(float2 p, float2 a, float2 b) {
    const float2 pa = p - a, ba = b - a;
    const float h = saturate(dot(pa, ba) / max(dot(ba, ba), 1e-4f));
    return length(pa - ba * h);
}

static float dp_boite3(float3 p, float3 b) {
    const float3 q = abs(p) - b;
    return length(max(q, 0.f)) + min(max(q.x, max(q.y, q.z)), 0.f);
}

static float dp_ellipsoide(float3 p, float3 r) {
    const float k0 = length(p / r);
    const float k1 = length(p / (r * r));
    return k0 * (k0 - 1.f) / max(k1, 1e-4f);
}

static float dp_capsule3(float3 p, float3 a, float3 b, float r) {
    const float3 pa = p - a, ba = b - a;
    const float h = saturate(dot(pa, ba) / max(dot(ba, ba), 1e-4f));
    return length(pa - ba * h) - r;
}

// Dégage la zone autour de la boule pour que la poussière et la fumée la laissent lisible.
static float dp_degageBoule(TripPoint p) {
    if (p.rayon <= 0.f) return 1.f;
    const float3 vb = p.boule - p.oeil;
    const float le = dot(vb, p.regard);
    if (le <= 0.f) return 1.f;
    const float r = length(vb - p.regard * le) / max(p.rayon, 1.f);
    return smoothstep(1.35f, 4.1f, r);
}

// Profondeur continue d'une section à l'autre.
static float dp_profZ(TripPoint p) {
    return p.repos.z + p.chemin;
}

// ------------------------------------------------------------------ atmosphère & ciel

// Horizon commun entre l'air du couloir et la baie (coucher de soleil profond, velouté).
static float3 dp_horizonBaie(float3 d, float nuit) {
    const float az = saturate(0.5f + 0.65f * dot(normalize(float2(d.x, d.z) + float2(1e-5f, 0.f)),
                                                 normalize(float2(dp_kSoleilVol.x, dp_kSoleilVol.z))));
    const float3 jour = mix(float3(0.165f, 0.088f, 0.125f), float3(0.46f, 0.205f, 0.092f), az * az);
    const float3 soir = mix(float3(0.012f, 0.032f, 0.062f), float3(0.028f, 0.072f, 0.108f), az);
    return mix(jour, soir, nuit);
}

// Vue rapide de la mer turquoise et du couchant derrière les volets à persiennes.
static float3 dp_aperçuMer(float3 d, float temps) {
    const float haut = -d.y;
    const float3 horiz = dp_horizonBaie(d, 0.f);
    if (haut > 0.01f) {
        const float3 ciel = mix(float3(0.48f, 0.195f, 0.105f), float3(0.085f, 0.082f, 0.185f), smoothstep(0.f, 0.36f, haut));
        const float s = saturate(dot(d, dp_kSoleil));
        return mix(horiz, ciel, smoothstep(0.01f, 0.08f, haut)) + float3(0.62f, 0.36f, 0.14f) * pow(max(s, 1e-4f), 18.f) * 0.45f;
    }
    const float dist = 1.f / max(d.y, 0.04f);
    const float ride = sin(dist * 5.2f - temps * 0.9f) * 0.5f + 0.5f;
    const float3 mer = mix(float3(0.028f, 0.34f, 0.36f), float3(0.012f, 0.11f, 0.16f), smoothstep(1.8f, 9.f, dist));
    const float3 reflet = mix(mer, float3(0.55f, 0.32f, 0.13f), (0.18f + 0.16f * ride) * smoothstep(2.5f, 12.f, dist));
    return mix(reflet, horiz, smoothstep(10.f, 26.f, dist));
}

static float3 dp_air(TripPoint p, float3 c, float forceBrume) {
    const float u = p.distance / 6200.f;
    const float loin = 1.f - exp(-u * sqrt(max(u, 0.f)));
    const float3 horiz = mix(float3(0.115f, 0.082f, 0.088f), float3(0.285f, 0.148f, 0.078f),
                             saturate(0.40f + 0.60f * p.regard.x));
    c = mix(c, horiz, loin * 0.80f * forceBrume);
    // Légère chaleur dans l'ombre sans jamais laver l'image.
    const float g = tripLum(c);
    c = mix(float3(g), c, 0.94f);
    return c + float3(0.016f, 0.018f, 0.020f) * exp(-g * 8.f);
}

// Ombre mouvante de palmes + rais de soleil dorés filtrant entre les planches de la véranda droite.
static float dp_ombrePalmes(float3 q, float zCont, float2 demi, float temps, float grain) {
    const float t = max((demi.x - q.x), 0.f) / max(dp_kSoleil.x, 0.18f);
    const float2 h = float2(zCont + dp_kSoleil.z * t, q.y + dp_kSoleil.y * t);
    const float flou = 0.06f + grain / 210.f;
    // Fentes horizontales entre les planches extérieures de la véranda.
    const float fente = abs(fract(h.y / 64.f) - 0.5f);
    float soleil = 1.f - smoothstep(0.28f - flou, 0.34f + flou, fente);
    // Grandes ouvertures de travée qui laissent passer la lumière rasante.
    const float trav = abs(fract(h.x / dp_kBaie) - 0.5f);
    const float ouvert = 1.f - smoothstep(0.32f - flou, 0.42f + flou, trav);
    soleil = max(soleil * 0.45f, ouvert);
    // Silhouettes de palmes qui se balancent très lentement (période > 7 s).
    const float id = floor(h.x / 520.f);
    const float seed = dp_h1(id * 3.17f + 1.9f);
    const float2 local = float2(fract(h.x / 520.f) - 0.5f, (h.y + demi.y * 0.55f) / 360.f);
    const float bal = sin(temps * 0.42f + seed * dp_kTau) * 0.11f;
    const float2 pr = dp_rot2(local, -0.55f + seed * 0.7f + bal);
    const float courbure = pr.x * pr.x * 0.55f;
    const float distTige = abs(pr.y - courbure);
    // Folioles de la palme : très larges et floutées au loin pour ne jamais scintiller.
    const float net = 1.f - smoothstep(5.f, 24.f, grain);
    const float folioles = 0.5f + 0.5f * sin(pr.x * 34.f + sin(temps * 0.55f + seed * 5.f) * 0.3f);
    const float env = (1.f - smoothstep(0.06f, 0.30f + 0.08f * folioles * net, distTige)) *
                      (1.f - smoothstep(0.36f, 0.52f, abs(pr.x)));
    const float tige = 1.f - smoothstep(0.015f, 0.045f, distTige);
    const float feuille2 = tripBruit(h * 0.0046f + float2(temps * 0.045f, -temps * 0.025f));
    const float masquePalme = max(env * (0.48f + 0.52f * folioles * net), tige) *
                              smoothstep(0.32f, 0.65f, 0.55f + 0.45f * feuille2);
    const float loin = smoothstep(7.f, 28.f, grain);
    return mix(soleil * (1.f - 0.80f * masquePalme), 0.44f, 0.70f * loin);
}

// Guirlandes d'ampoules le long des deux rives sous l'auvent.
static float3 dp_guirlande(float3 q, float zCont, float3 n, float2 demi, float grain) {
    const float pasZ = 190.f;
    const float zRel = (fract(zCont / pasZ) - 0.5f) * pasZ;
    const float phase = floor(zCont / pasZ);
    const float fl = sin((zRel / pasZ + 0.5f) * dp_kPi);
    const float yFil = -demi.y + 42.f + 22.f * (1.f - fl * 0.55f) + 6.f * sin(phase * 2.1f);
    const float3 pG = float3(-demi.x + 26.f, yFil, q.z - zRel);
    const float3 pD = float3(demi.x - 26.f, yFil, q.z - zRel);
    const float3 vG = pG - q;
    const float3 vD = pD - q;
    const float a = max(dot(n, vG) + 4.f, 0.f) / (dot(vG, vG) + 1800.f);
    const float b = max(dot(n, vD) + 4.f, 0.f) / (dot(vD, vD) + 1800.f);
    const float vari = 0.78f + 0.22f * dp_h1(phase * 7.3f);
    const float halo = (a + b) * 420.f * vari * (1.f - 0.35f * smoothstep(8.f, 30.f, grain));
    return dp_kAmpoule * halo;
}

static float3 dp_lumiereBar(float3 q, float zCont, float3 n, float2 demi, float soleil, float grain) {
    const float bas = 0.5f + 0.5f * n.y;  // 1 : regarde le sol
    // Ombres profondes de véranda tropicale avec léger rebond turquoise du lagon.
    const float3 amb = mix(float3(0.052f, 0.105f, 0.128f), float3(0.125f, 0.088f, 0.055f), bas);
    const float2 m = min(demi - abs(q.xy), float2(170.f)) / 170.f;
    const float coin = mix(0.38f, 1.f, smoothstep(0.f, 1.f, max(min(m.x, m.y), abs(n.z) > 0.6f ? 0.60f : max(m.x, m.y))));
    float3 e = amb * coin;
    e += float3(2.05f, 1.18f, 0.45f) * (soleil * saturate(dot(n, dp_kSoleil) * 0.94f + 0.06f));
    // Rebond turquoise venant des volets ouverts sur la mer.
    const float cote = saturate(0.5f - 0.5f * n.x);
    e += dp_kTurquoise * (0.34f * cote * (1.f - 0.40f * abs(n.y)));
    e += dp_guirlande(q, zCont, n, demi, grain) * 0.62f;
    return e;
}

// ------------------------------------------------------------------ niveau 1

float3 dubBCouleur(TripPoint p, float3 jeu) {
    const float l = tripLum(jeu);
    const float zCont = dp_profZ(p);
    if (p.sorte == 5) {
        // Rails : laiton salé / bois chaud sombre.
        const float vif = smoothstep(0.32f, 0.80f, l);
        const float3 base = float3(0.085f, 0.068f, 0.044f) * dp_lumiereBar(p.repos, zCont, p.normale, p.demi, 0.25f, p.grain);
        return dp_air(p, mix(jeu, mix(base, dp_kAmpoule * (0.48f + 0.36f * l), vif), 0.94f), 1.f);
    }
    // Véranda ombragée : planches horizontales usées dès le niveau 1, fil du bois apparent, lumière dorée filtrant entre elles.
    const float v = saturate(l / 0.55f);
    const float net = (1.f - smoothstep(1.2f, 5.5f, p.grain)) * (1.f - 0.65f * p.file);
    float3 peau = mix(float3(0.024f, 0.050f, 0.054f), float3(0.118f, 0.088f, 0.056f), smoothstep(0.f, 0.48f, v));
    peau = mix(peau, float3(0.245f, 0.175f, 0.098f), smoothstep(0.45f, 1.f, v));
    float fenteOr = 0.f;
    if (p.sorte == 0 || p.sorte == 3) {
        const float hP = 30.f;
        const float yRel = p.repos.y + p.demi.y;
        const float idP = floor(yRel / hP);
        const float fy = fract(yRel / hP);
        const float idB = floor(zCont / dp_kBaie);
        const float h = dp_h1(idP * 1.9f + idB * 4.3f);
        const float3 teinte = h < 0.30f ? dp_kBoisRouge : h < 0.62f ? dp_kBoisOr : dp_kBoisVert;
        // Grain du bois horizontal et peinture usée par le sel.
        const float uX = p.sorte == 0 ? zCont : p.repos.x;
        const float grainB = tripBruit(float2(uX * 0.008f + h * 11.f, fy * 4.2f));
        const float ecaille = smoothstep(0.48f, 0.62f, tripBruit(float2(uX * 0.022f, yRel * 0.06f) + h * 9.f));
        const float3 bois = mix(teinte * (0.72f + 0.45f * grainB), dp_kBoisGris * (0.75f + 0.38f * grainB), ecaille * 0.65f);
        const float joint = 1.f - smoothstep(0.f, 0.09f + p.grain / hP, min(fy, 1.f - fy));
        peau = mix(peau * 0.55f, bois * (0.78f + 0.55f * v), 0.72f) * mix(1.f, 0.25f, joint * net);
        // Lumière dorée rasante qui passe directement entre les planches côté droit.
        if (p.sorte == 0 && p.repos.x > 0.f) {
            fenteOr = joint * net * smoothstep(0.35f, 0.75f, dp_h1(idP * 7.1f + idB * 2.3f));
        }
    } else if (p.sorte == 2) {
        // Premières planches de terrasse horizontales au sol.
        const float fz = fract(zCont / 34.f);
        const float grainS = tripBruit(float2(p.repos.x * 0.012f, fz * 3.8f));
        const float jointS = 1.f - smoothstep(0.f, 0.08f + p.grain / 34.f, min(fz, 1.f - fz));
        peau *= (0.80f + 0.34f * grainS) * mix(1.f, 0.38f, jointS * net);
    }
    const float sol = dot(p.normale, dp_kSoleil) > -0.1f ? dp_ombrePalmes(p.repos, zCont, p.demi, p.temps, p.grain) : 0.f;
    float3 c = peau * dp_lumiereBar(p.repos, zCont, p.normale, p.demi, sol, p.grain);
    c += float3(0.95f, 0.56f, 0.20f) * fenteOr * 0.85f;
    c += 0.03f * l * float3(0.88f, 0.66f, 0.34f);
    // Fines poussières dorées flottant lentement dans les rais de soleil.
    const float deg = dp_degageBoule(p);
    if (deg > 0.05f && p.distance > 180.f && p.distance < 3200.f) {
        const float2 uv = p.regard.xy / max(p.regard.z, 0.28f);
        float mote = 0.f;
        for (int k = 0; k < 2; ++k) {
            const float sc = k == 0 ? 34.f : 56.f;
            const float2 drift = float2(p.temps * (k == 0 ? 0.16f : -0.11f), p.temps * (k == 0 ? -0.12f : -0.18f));
            const float2 g = uv * sc + drift;
            const float2 id = floor(g);
            const float h = tripHash(id + float(k) * 19.3f);
            if (h > 0.88f) {
                const float2 o = dp_h2(id + 4.1f) * 0.6f + 0.2f;
                const float r = length(fract(g) - o);
                mote += exp(-r * r * 140.f) * (h - 0.88f) * 8.f;
            }
        }
        const float faisceau = smoothstep(-0.15f, 0.55f, p.regard.x) * (1.f - smoothstep(1400.f, 3200.f, p.distance));
        c += float3(0.75f, 0.48f, 0.20f) * mote * deg * faisceau * 0.35f;
    }
    return dp_air(p, c, 1.f);
}

// ------------------------------------------------------------------ matières (niveau 2)

struct dp_Mat {
    float3 teinte;
    float3 n;
    float rude;
    float brillant;
    float3 emission;
    float opaque; // 1 : solide, <1 : laisse voir la mer derrière un volet
};

static dp_Mat dp_matInit(float3 n) {
    dp_Mat m;
    m.teinte = dp_kBoisGris;
    m.n = n;
    m.rude = 0.75f;
    m.brillant = 0.08f;
    m.emission = float3(0.f);
    m.opaque = 1.f;
    return m;
}

// Bois peint écaillé par le sel : le fil court selon uv.x (cm).
static float3 dp_boisPeint(float2 uv, float3 peinture, float graine, float grain, float file,
                           float usureBase, thread float& relief, thread float& ecaillage) {
    const float2 q = uv + float2(graine * 713.f, graine * 293.f);
    const float net = (1.f - smoothstep(1.2f, 4.5f, grain)) * (1.f - 0.75f * file);
    const float fin = (1.f - smoothstep(0.25f, 1.1f, grain)) * (1.f - 0.85f * file);
    const float large = tripBruit(float2(q.x * 0.0052f, q.y * 0.055f));
    const float cerne = q.y * 0.19f + large * 4.4f + 1.1f * tripBruit(float2(q.x * 0.015f, q.y * 0.14f));
    const float dents = fract(cerne);
    const float anneau = mix(0.45f, smoothstep(0.f, 0.7f, dents) * (1.f - smoothstep(0.8f, 1.f, dents)), net);
    const float fibre = fin > 0.02f ? mix(0.5f, tripBruit(float2(q.x * 0.06f, q.y * 2.8f)), fin) : 0.5f;
    // Nœud du bois occasionnel.
    const float2 posN = float2(fract(q.x / 230.f) - 0.5f, (q.y - (dp_h1(floor(q.x / 230.f) + graine) - 0.5f) * 14.f) / 14.f);
    const float rN = length(posN * float2(2.6f, 1.f));
    const float noeud = (1.f - smoothstep(0.08f, 0.24f, rN)) * net * step(0.55f, dp_h1(floor(q.x / 230.f) * 3.1f + graine));
    const float3 boisGris = dp_kBoisGris * (0.76f + 0.36f * anneau + 0.22f * (fibre - 0.5f)) * (1.f - 0.52f * noeud);
    // Peinture écaillée par plaques : plus usée vers le bas (sel et sable).
    const float ec = tripNuage(float2(q.x * 0.026f, q.y * 0.085f) + graine * 17.f);
    ecaillage = smoothstep(0.58f - usureBase * 0.32f, 0.63f - usureBase * 0.32f, ec);
    const float lisiere = smoothstep(0.53f - usureBase * 0.32f, 0.58f - usureBase * 0.32f, ec) * (1.f - ecaillage);
    const float3 pSal = peinture * (0.85f + 0.26f * large + 0.14f * (fibre - 0.5f));
    relief = (anneau - 0.45f) * 0.35f + (fibre - 0.5f) * 0.30f - noeud * 0.5f + (1.f - ecaillage) * 0.35f;
    float3 col = mix(pSal, boisGris, mix(usureBase * 0.45f, ecaillage, net));
    col *= 1.f - 0.28f * lisiere * net;
    return col;
}

static float3 dp_couleurBaie(float idBaie, float idPlanche) {
    // Alternance organique rouge / or / vert / bois brut / rare volet turquoise.
    const float h = dp_h1(idBaie * 2.13f + idPlanche * 0.81f);
    const float style = dp_h1(idBaie * 5.71f + 0.3f);
    if (style < 0.33f) {
        const float r = fmod(abs(idPlanche + floor(style * 9.f)), 3.f);
        return r < 0.5f ? dp_kBoisRouge : r < 1.5f ? dp_kBoisOr : dp_kBoisVert;
    }
    if (style < 0.66f) {
        if (h < 0.26f) return dp_kBoisRouge;
        if (h < 0.52f) return dp_kBoisOr;
        if (h < 0.78f) return dp_kBoisVert;
        return dp_kBoisGris * 1.08f;
    }
    if (h < 0.28f) return dp_kBoisTeal;
    if (h < 0.56f) return dp_kBoisOr;
    if (h < 0.80f) return dp_kBoisVert;
    return dp_kBoisRouge;
}

// Champ de distance d'un poteau de bambou vertical dans une travée (profondeur cm derrière le plan du mur).
static float dp_sdfBambou(float2 local, float prof, float rayon, float h) {
    const float dCyl = length(float2(local.x, prof - rayon * 0.45f)) - rayon;
    // Nœuds caractéristiques du bambou tous les ~52 cm.
    const float ny = (fract((local.y + h) / 52.f) - 0.5f) * 52.f;
    const float noeud = exp(-ny * ny / 12.f) * 1.9f;
    return dCyl - noeud;
}

// Volet à persiennes ouvert ou entrouvert sur le lagon turquoise.
static bool dp_estVolet(float idBaie, float2 local, float2 demi, thread float2& taille, thread float& yCentre, thread float& ouvert) {
    const float h = dp_h1(idBaie * 11.3f + 4.1f);
    if (h > 0.72f) return false;
    const float h2 = dp_h1(idBaie * 3.7f + 9.2f);
    taille = float2(72.f + 36.f * h2, 92.f + 34.f * dp_h1(idBaie * 7.9f));
    yCentre = -28.f + (h2 - 0.5f) * 32.f;
    ouvert = 0.25f + 0.70f * dp_h1(idBaie * 13.7f + 1.3f);
    return abs(local.x) < taille.x && abs(local.y - yCentre) < taille.y;
}

// Feuille de herbe à sept folioles dentelées (SDF 2D normalisée, y vers le haut).
static float dp_feuilleHerbe(float2 p, float echelle) {
    float2 q = p / echelle;
    // Légère courbure de la tige.
    q.y += 0.22f;
    float d = 1e3f;
    for (int i = -3; i <= 3; ++i) {
        const float ai = float(i);
        const float ang = ai * 0.41f;
        const float len = 0.96f - abs(ai) * 0.16f - step(2.5f, abs(ai)) * 0.14f;
        const float w = 0.13f - abs(ai) * 0.015f;
        const float2 r = dp_rot2(q, ang);
        // Foliole fuselée avec dents douces sur le bord.
        const float t = saturate(r.y / max(len, 0.1f));
        const float dent = 1.f + 0.16f * sin(t * 28.f) * smoothstep(0.1f, 0.35f, t) * (1.f - smoothstep(0.85f, 1.f, t));
        const float larg = w * sin(t * dp_kPi) * (1.f - 0.18f * t) * dent;
        const float dl = length(float2(max(abs(r.x) - larg, 0.f), max(0.f, -r.y) + max(0.f, r.y - len)));
        d = min(d, dl);
    }
    // Pétiole.
    d = min(d, dp_seg2(q, float2(0.f, -0.35f), float2(0.f, 0.06f)) - 0.025f);
    return d * echelle;
}

// Feuille de bananier fendue + palme (SDF 2D).
static float dp_feuilleBananier(float2 p, float echelle, thread float& nervure) {
    float2 q = p / echelle;
    const float t = saturate((q.y + 0.8f) / 1.6f);
    const float larg = 0.42f * sin(pow(max(t, 1e-4f), 0.72f) * dp_kPi);
    const float xCurve = q.x - 0.12f * (t - 0.5f) * (t - 0.5f);
    // Fentes typiques du vent dans la feuille de bananier.
    const float fente = smoothstep(0.92f, 0.99f, sin((q.y * 12.f + abs(xCurve) * 2.6f))) * smoothstep(0.12f, 0.32f, abs(xCurve));
    nervure = (1.f - smoothstep(0.f, 0.028f, abs(xCurve))) + 0.35f * (0.5f + 0.5f * cos(q.y * 38.f - abs(xCurve) * 14.f));
    const float d = max(abs(xCurve) - larg, abs(q.y) - 0.8f) + fente * 0.08f;
    return d * echelle;
}

// Mur de la véranda (niveau 2 et feuillage du niveau 3).
static dp_Mat dp_mur(TripPoint p) {
    dp_Mat m = dp_matInit(p.normale);
    const float zCont = dp_profZ(p);
    const float px = p.grain;
    const float idBaie = floor(zCont / dp_kBaie);
    const float localX = (fract(zCont / dp_kBaie) - 0.5f) * dp_kBaie;
    const float cote = sign(p.repos.x);
    const float3 W = float3(-cote, 0.f, 0.f);
    const float net = (1.f - smoothstep(1.5f, 6.f, px)) * (1.f - 0.65f * p.file);

    // 1. Poteau de bambou aux limites de chaque travée (marche courte 10 pas).
    const float dBordBaie = 0.5f * dp_kBaie - abs(localX);
    if (dBordBaie < 28.f) {
        const float pxPoste = localX > 0.f ? localX - 0.5f * dp_kBaie : localX + 0.5f * dp_kBaie;
        const float idPoste = idBaie + (localX > 0.f ? 1.f : 0.f);
        const float rayonB = 11.5f + 3.f * dp_h1(idPoste * 4.3f);
        if (abs(pxPoste) < rayonB + 9.f) {
            const float2 local = float2(pxPoste, p.repos.y);
            const float2 pas = float2(p.regard.z, p.regard.y) / max(abs(p.regard.x), 0.18f);
            float t = 0.f;
            bool touche = false;
            for (int i = 0; i < 8; ++i) {
                const float2 qp = local + pas * t;
                const float dd = dp_sdfBambou(qp, t, rayonB, p.demi.y + dp_h1(idPoste) * 40.f);
                if (dd < 0.35f) { touche = true; break; }
                t += max(dd, 1.8f);
                if (t > 24.f) break;
            }
            if (touche) {
                const float2 qp = local + pas * t;
                const float ny = (fract((qp.y + p.demi.y + dp_h1(idPoste) * 40.f) / 52.f) - 0.5f) * 52.f;
                const float noeud = exp(-ny * ny / 12.f);
                const float corde = (1.f - smoothstep(4.f, 7.f, abs(qp.y + p.demi.y - 34.f))) +
                                    (1.f - smoothstep(4.f, 7.f, abs(qp.y - p.demi.y + 42.f)));
                const float nx = clamp(qp.x / max(rayonB, 1.f), -0.92f, 0.92f);
                m.n = normalize(W * sqrt(max(0.f, 1.f - nx * nx)) + float3(0.f, ny * 0.03f * noeud, nx));
                const float patine = 0.80f + 0.35f * tripBruit(float2(qp.y * 0.06f, idPoste * 3.1f));
                m.teinte = dp_kBambou * patine * (1.f - 0.42f * noeud);
                // Corde de sisal au pied et en tête du poteau.
                if (corde > 0.05f) {
                    const float tresse = 0.72f + 0.28f * sin(qp.y * 2.2f + qp.x * 0.5f) * net;
                    m.teinte = mix(m.teinte, float3(0.28f, 0.21f, 0.13f) * tresse, saturate(corde));
                }
                m.rude = mix(0.42f, 0.88f, saturate(corde));
                m.brillant = mix(0.28f, 0.02f, saturate(corde));
                return m;
            }
        }
    }

    // 2. Volet à persiennes entrouvert ou ouvert sur le turquoise des Caraïbes.
    float2 vTaille = float2(0.f);
    float vCentreY = 0.f, vOuvert = 0.f;
    if (dp_estVolet(idBaie, float2(localX, p.repos.y), p.demi, vTaille, vCentreY, vOuvert)) {
        const float2 qv = float2(localX, p.repos.y - vCentreY);
        const float2 b = vTaille - abs(qv);
        const float bord = min(b.x, b.y);
        const float3 coulVolet = dp_h1(idBaie * 6.1f) < 0.55f ? dp_kBoisTeal : dp_kBoisVert;
        if (bord < 11.f) {
            // Cadre peint écaillé et ombre portée dans l'embrasure.
            float rel, ec;
            m.teinte = dp_boisPeint(abs(qv.x) > abs(qv.y) ? qv.yx : qv.xy, coulVolet * 1.1f, idBaie * 0.7f, px, p.file, 0.34f, rel, ec);
            m.teinte *= mix(0.42f, 1.f, smoothstep(0.f, 2.f + px, bord));
            m.n = normalize(W + float3(0.f, sign(qv.y) * (1.f - smoothstep(0.f, 6.f, 11.f - bord)) * 0.42f, rel * 0.1f));
            m.rude = 0.62f;
            return m;
        }
        // Une travée sur deux laisse un battant ouvert au centre sur la mer turquoise.
        const bool fenetreOuverte = dp_h1(idBaie * 8.9f + 1.1f) > 0.35f;
        const float fenteCentre = fenetreOuverte ? vTaille.x * mix(0.28f, 0.56f, vOuvert) : 0.f;
        const float dansFente = abs(qv.x) < fenteCentre ? 1.f : 0.f;
        // Lames fines horizontales sur les battants latéraux (vrai creux laissant passer la lumière).
        const float pasLame = 17.f;
        const float fLame = fract((qv.y + vTaille.y) / pasLame) - 0.5f;
        const float epLame = mix(0.28f, 0.16f, vOuvert);
        const bool estMontant = abs(abs(qv.x) - fenteCentre) < 7.5f && fenetreOuverte;
        const float lameMask = (1.f - smoothstep(epLame - px / pasLame, epLame + 0.04f + px / pasLame, abs(fLame))) * (1.f - dansFente) * net;
        if (estMontant) {
            float rel, ec;
            m.teinte = dp_boisPeint(qv.yx, coulVolet * 1.05f, idBaie * 1.4f, px, p.file, 0.30f, rel, ec);
            m.n = normalize(W + float3(0.f, 0.f, sign(qv.x) * -0.45f));
            m.rude = 0.62f;
            return m;
        }
        if (lameMask > 0.45f) {
            float rel, ec;
            const float idL = floor((qv.y + vTaille.y) / pasLame);
            m.teinte = dp_boisPeint(float2(qv.x, qv.y * 0.4f), coulVolet * (0.82f + 0.28f * dp_h1(idL + idBaie)), idL * 0.3f, px, p.file, 0.36f, rel, ec);
            m.teinte *= 0.62f + 0.38f * smoothstep(0.f, 14.f, b.y);
            m.n = normalize(W * 0.72f + float3(0.f, -0.68f, rel * 0.08f));
            m.rude = 0.66f;
            return m;
        }
        // Mer turquoise caribéenne + horizon chaud visibles directement par les jours et la fenêtre.
        const float3 mer = dp_aperçuMer(p.regard, p.temps);
        // Feuillage qui passe devant l'ouverture au niveau 3 !
        const float niv3v = saturate(p.niveau - 2.f);
        if (niv3v > 0.02f) {
            const float bal = sin(p.temps * 0.55f + idBaie * 2.3f) * 0.09f;
            const float2 pf = dp_rot2(qv + float2(cote > 0.f ? 14.f : -14.f, 18.f), (dp_h1(idBaie * 17.f) - 0.5f) * 0.9f + bal);
            if (length(pf) < 105.f) {
                float dF = 1e3f, nerv = 0.f;
                const float fType = dp_h1(idBaie * 31.7f + 5.1f);
                if (fType < 0.48f) dF = dp_feuilleHerbe(pf, 68.f);
                else dF = dp_feuilleBananier(pf, 82.f, nerv);
                const float mf = (1.f - smoothstep(-1.5f - px, 2.5f + px, dF)) * niv3v;
                if (mf > 0.02f) {
                    const float3 colF = mix(float3(0.065f, 0.255f, 0.062f), float3(0.32f, 0.46f, 0.11f), cote > 0.f ? 0.72f : 0.38f);
                    m.teinte = float3(0.f);
                    m.emission = mix(mer * 1.15f, colF, mf);
                    m.opaque = 0.f;
                    return m;
                }
            }
        }
        m.teinte = float3(0.f);
        m.emission = mer * mix(0.85f, 1.35f, dansFente) * (0.72f + 0.28f * smoothstep(0.f, 18.f, b.y));
        m.opaque = 0.f;
        return m;
    }

    // 3. Planches horizontales peintes à la main (bandes rouge/or/vert, couches écaillées, clous, nœuds).
    const float hPlanche = 30.f + 4.f * dp_h1(idBaie * 1.9f);
    const float yRel = p.repos.y + p.demi.y;
    const float idPlanche = floor(yRel / hPlanche);
    const float fy = fract(yRel / hPlanche);
    const float decZ = dp_h1(idPlanche * 4.7f + idBaie * 1.3f) * 180.f;
    const float jointZ = abs(fract((zCont + decZ) / 290.f) - 0.5f) * 290.f;
    const float usure = 0.18f + 0.52f * smoothstep(0.55f, 1.f, yRel / (2.f * p.demi.y)); // plus usé près du sable
    const float3 coul = dp_couleurBaie(idBaie, idPlanche);
    float rel = 0.f, ec = 0.f;
    m.teinte = dp_boisPeint(float2(zCont + decZ, fy * hPlanche), coul, idPlanche * 0.37f + idBaie * 0.71f, px, p.file, usure, rel, ec);
    // Rainure entre planches : fente dorée subtile côté soleil (droite).
    const float fente = 1.f - smoothstep(0.f, 0.08f + px / hPlanche, min(fy, 1.f - fy));
    m.teinte *= mix(1.f, 0.24f, fente * net);
    if (cote > 0.f && fente > 0.2f && dp_h1(idPlanche * 9.3f + idBaie) > 0.45f) {
        m.emission += float3(0.55f, 0.34f, 0.14f) * fente * net * 0.45f;
    }
    // Joint vertical de bout de planche + deux têtes de clous rouillés près de chaque poteau.
    const float jV = 1.f - smoothstep(0.f, 2.2f + px, 145.f - jointZ);
    m.teinte *= mix(1.f, 0.30f, jV * net);
    const float dClouX = min(abs(dBordBaie - 24.f), 145.f - jointZ);
    const float dClouY = min(abs(fy - 0.25f), abs(fy - 0.75f)) * hPlanche;
    const float rClou = length(float2(dClouX, dClouY));
    const float clou = (1.f - smoothstep(0.9f, 2.2f + px * 0.5f, rClou)) * net;
    m.teinte = mix(m.teinte, float3(0.085f, 0.052f, 0.036f), clou * 0.85f);
    // Légère inclinaison aléatoire de chaque planche.
    const float incline = (dp_h1(idPlanche * 3.3f + idBaie * 2.1f) - 0.5f) * 0.14f;
    const float chantY = ((fy < 0.09f ? -1.f : fy > 0.91f ? 1.f : 0.f)) * fente * 0.45f;
    m.n = normalize(W + float3(0.f, (incline + chantY) * net + rel * 0.08f, rel * 0.05f));
    m.rude = mix(0.62f, 0.88f, ec);
    m.brillant = mix(0.14f, 0.03f, ec);
    // Ombre de contact sous le toit et à côté du poteau.
    m.teinte *= 0.62f + 0.38f * smoothstep(0.f, 22.f, dBordBaie);
    m.teinte *= 0.66f + 0.34f * smoothstep(0.f, 55.f, yRel);

    // 4. Filets de pêche drapés en guirlande avec flotteurs de liège.
    const float hFilet = dp_h1(idBaie * 19.3f + 2.7f);
    if (hFilet < 0.65f && net > 0.04f && p.repos.y < -p.demi.y + 195.f) {
        const float arcY = -p.demi.y + 100.f + 78.f * cos(localX / (0.5f * dp_kBaie) * 1.45f);
        const float sousArc = p.repos.y - (-p.demi.y);
        if (p.repos.y < arcY + 14.f && sousArc > 18.f) {
            const float2 uvNet = dp_rot2(float2(localX, p.repos.y), 0.7854f) / 13.f;
            const float2 gNet = abs(fract(uvNet) - 0.5f);
            const float maille = 1.f - smoothstep(0.36f, 0.46f + px / 16.f, max(gNet.x, gNet.y));
            const float fil = (1.f - maille) * net * (1.f - smoothstep(arcY - 4.f, arcY + 12.f, p.repos.y));
            m.teinte = mix(m.teinte, float3(0.18f, 0.15f, 0.11f), fil * 0.85f);
            // Flotteurs de liège.
            const float bFloat = length(float2((fract(localX / 48.f) - 0.5f) * 48.f, p.repos.y - arcY));
            const float liege = (1.f - smoothstep(4.5f, 6.4f + px, bFloat)) * net;
            m.teinte = mix(m.teinte, float3(0.34f, 0.19f, 0.08f), liege);
        }
    }

    // 5. Petites enceintes peintes suspendues ou grappes de noix de coco.
    const float hObj = dp_h1(idBaie * 23.1f + 0.9f);
    if (hObj < 0.52f && p.repos.y < -p.demi.y + 160.f) {
        const float2 pS = float2(localX - (hObj - 0.26f) * 140.f, p.repos.y + p.demi.y - 98.f);
        if (abs(pS.x) < 34.f && abs(pS.y) < 40.f) {
            const float rC = length(pS - float2(0.f, 5.f));
            const float cone = 1.f - smoothstep(18.f, 20.f + px, rC);
            const float cadre = smoothstep(26.f, 30.f, max(abs(pS.x), abs(pS.y)));
            const float3 cCad = hObj < 0.26f ? dp_kBoisOr : dp_kBoisRouge;
            float3 cBox = mix(dp_kBoisVert * 0.85f, cCad * 1.15f, cadre);
            cBox = mix(cBox, float3(0.032f, 0.030f, 0.028f) * (1.f + 0.45f * exp(-rC * rC / 55.f)), cone);
            m.teinte = cBox;
            m.n = normalize(W + float3(0.f, pS.y / 42.f * cone, pS.x / 42.f * cone));
        }
    } else if (hObj > 0.62f && p.repos.y < -p.demi.y + 135.f) {
        const float2 pC = float2(localX - 102.f, p.repos.y + p.demi.y - 82.f);
        if (length(pC) < 38.f) {
            for (int k = 0; k < 3; ++k) {
                const float2 off = float2(float(k - 1) * 15.f, float(k == 1 ? 10 : 0));
                const float r = length(pC - off);
                if (r < 14.f) {
                    const float2 e = (pC - off) / 14.f;
                    const float nz = sqrt(max(0.f, 1.f - dot(e, e)));
                    m.teinte = mix(float3(0.095f, 0.065f, 0.032f), float3(0.24f, 0.16f, 0.072f), nz);
                    m.n = normalize(W * nz + float3(0.f, e.y, e.x));
                    m.rude = 0.72f;
                    break;
                }
            }
        }
    }

    // 6. Guirlandes d'ampoules physiques sur fil sombre en chaînette sous l'auvent.
    if (p.repos.y < -p.demi.y + 92.f) {
        const float pasA = 190.f;
        const float zRel = (fract(zCont / pasA) - 0.5f) * pasA;
        const float fl = sin((zRel / pasA + 0.5f) * dp_kPi);
        const float yFil = -p.demi.y + 38.f + 28.f * (1.f - fl * 0.65f);
        const float dFil = abs(p.repos.y - yFil);
        if (dFil < 2.5f + px) {
            m.teinte = mix(m.teinte, float3(0.025f, 0.025f, 0.025f), (1.f - smoothstep(1.2f, 2.5f + px, dFil)) * net);
        }
        const float zAmp = (fract(zCont / 47.5f) - 0.5f) * 47.5f;
        const float rAmp = length(float2(zAmp, p.repos.y - (yFil + 6.f)));
        if (rAmp < 13.f) {
            const float globe = 1.f - smoothstep(4.2f, 5.8f + px * 0.5f, rAmp);
            const float halo = exp(-rAmp * rAmp / 42.f) * 0.55f;
            m.emission += dp_kAmpoule * (globe * 0.92f + halo * 0.42f) * (1.f - 0.55f * p.file);
        }
    }

    // 7. Niveau 3 : grandes feuilles tropicales (herbe 7 folioles, bananier, palmes) débordant des ouvertures, rétro-éclairées.
    const float niv3 = saturate(p.niveau - 2.f);
    if (niv3 > 0.01f) {
        const float bal = sin(p.temps * 0.55f + idBaie * 2.3f) * 0.11f;
        const float fType = dp_h1(idBaie * 31.7f + 5.1f);
        const float2 centreF = float2(localX + (cote > 0.f ? 18.f : -18.f), p.repos.y - vCentreY + 14.f);
        if (abs(centreF.x) < 145.f && abs(centreF.y) < 145.f) {
            const float2 pF = dp_rot2(centreF, (fType - 0.5f) * 0.72f + bal);
            float dF = 1e3f;
            float nerv = 0.f;
            float3 coulF = float3(0.068f, 0.275f, 0.068f);
            if (fType < 0.44f) {
                dF = dp_feuilleHerbe(pF, 118.f);
                coulF = float3(0.088f, 0.295f, 0.062f);
                nerv = 0.55f * (1.f - smoothstep(0.f, 4.f, abs(pF.x)));
            } else if (fType < 0.78f) {
                dF = dp_feuilleBananier(pF, 132.f, nerv);
                coulF = float3(0.068f, 0.305f, 0.078f);
            } else {
                const float2 rp = dp_rot2(pF, 0.35f);
                const float arc = rp.y - rp.x * rp.x * 0.0028f;
                const float foli = 0.5f + 0.5f * sin(rp.x * 0.34f);
                dF = max(abs(arc) - (34.f + 26.f * foli * net), abs(rp.x) - 130.f);
                coulF = float3(0.072f, 0.265f, 0.062f);
            }
            const float masque = (1.f - smoothstep(-1.5f - px, 2.5f + px, dF)) * niv3;
            if (masque > 0.01f) {
                const float trans = (cote > 0.f ? 1.15f : 0.62f) * (0.62f + 0.38f * nerv);
                m.teinte = mix(m.teinte, coulF * (0.95f + 0.50f * nerv), masque);
                m.emission += float3(0.32f, 0.48f, 0.10f) * trans * masque;
                m.rude = mix(m.rude, 0.35f, masque);
                m.opaque = mix(m.opaque, 1.f, masque);
            }
        }
    }

    return m;
}

// Plafond : tôle ondulée rouillée portée par des chevrons et pannes de bambou.
static dp_Mat dp_plafond(TripPoint p) {
    dp_Mat m = dp_matInit(p.normale);
    const float zCont = dp_profZ(p);
    const float px = p.grain;
    const float net = (1.f - smoothstep(1.2f, 5.f, px)) * (1.f - 0.65f * p.file);

    // Pannes de bambou tous les 320 cm (suivent les poteaux).
    const float fBaie = (fract(zCont / dp_kBaie) - 0.5f) * dp_kBaie;
    const float dPanne = 0.5f * dp_kBaie - abs(fBaie);
    if (dPanne < 16.f) {
        const float u = dPanne / 16.f;
        const float noeud = exp(-pow((fract(p.repos.x / 58.f) - 0.5f) * 58.f, 2.f) / 14.f);
        m.teinte = dp_kBambou * (0.78f + 0.25f * tripBruit(float2(p.repos.x * 0.05f, zCont * 0.02f))) * (1.f - 0.45f * noeud);
        m.n = normalize(p.normale + float3(0.f, 0.f, sign(fBaie) * (1.f - u) * 0.85f));
        m.rude = 0.48f;
        return m;
    }

    // Ondulation sinusoïdale de la tôle (période 24 cm).
    const float pasOnde = 24.f;
    const float kOnde = 1.f - smoothstep(3.f, 10.f, px);
    const float phase = p.repos.x / pasOnde * dp_kTau;
    const float onde = sin(phase) * kOnde;
    const float pente = cos(phase) * kOnde;
    // Recouvrement de tôles avec légères variations par panneau.
    const float idTole = floor(p.repos.x / 120.f) + floor(zCont / dp_kBaie) * 13.f;
    const float zincH = dp_h1(idTole * 3.7f);
    const float3 zinc = float3(0.205f, 0.220f, 0.228f) * (0.78f + 0.36f * zincH);
    const float3 rouille = float3(0.255f, 0.118f, 0.058f);
    const float tache = tripNuage(float2(p.repos.x * 0.015f, zCont * 0.008f) + idTole);
    const float mRouille = smoothstep(0.42f - 0.18f * zincH, 0.68f - 0.12f * zincH, tache);
    m.teinte = mix(zinc, rouille, mRouille) * (0.76f + 0.24f * onde);
    // Ombre des pannes de bambou.
    m.teinte *= 0.56f + 0.44f * smoothstep(14.f, 44.f, dPanne);
    // Petits éclats dorés du soleil à travers des trous de clou (très discrets).
    const float hole = smoothstep(0.985f, 0.996f, tripHash(floor(float2(p.repos.x / 90.f, zCont / 140.f)))) * net;
    m.emission = float3(0.55f, 0.38f, 0.18f) * hole * 0.35f;
    m.n = normalize(p.normale + float3(-pente * 0.65f, 0.f, 0.f));
    m.rude = mix(0.36f, 0.88f, mRouille);
    m.brillant = mix(0.35f, 0.02f, mRouille);
    return m;
}

// Sol : planches de plage ensablées (sable blond dans les joints et congères contre les murs).
static dp_Mat dp_sol(TripPoint p) {
    dp_Mat m = dp_matInit(p.normale);
    const float zCont = dp_profZ(p);
    const float px = p.grain;
    const float net = (1.f - smoothstep(1.2f, 5.f, px)) * (1.f - 0.72f * p.file);

    // Planches en travers avec léger décalage (différent du parquet en chevrons de Dub.metal).
    const float pasZ = 32.f;
    const float idRang = floor(zCont / pasZ);
    const float fz = fract(zCont / pasZ);
    const float decX = dp_h1(idRang * 5.13f) * 260.f;
    const float idPlanche = floor((p.repos.x + decX) / 210.f);
    const float fx = fract((p.repos.x + decX) / 210.f);
    const float graine = dp_h1(idRang * 2.1f + idPlanche * 7.7f);
    const float3 teinteBase = graine < 0.18f ? mix(dp_kBoisGris, dp_kBoisOr, 0.35f) :
                              graine < 0.32f ? mix(dp_kBoisGris, dp_kBoisTeal, 0.25f) :
                              dp_kBoisGris * (0.85f + 0.30f * graine);
    float rel = 0.f, ec = 0.f;
    float3 bois = dp_boisPeint(float2(p.repos.x + decX, fz * pasZ), teinteBase, graine, px, p.file, 0.58f, rel, ec);
    const float joint = 1.f - smoothstep(0.f, 0.085f + px / pasZ, min(fz, 1.f - fz));
    const float jointX = 1.f - smoothstep(0.f, 3.2f + px, min(fx, 1.f - fx) * 210.f);
    const float creux = max(joint, jointX) * net;
    bois *= mix(1.f, 0.20f, creux);
    // Clous rouillés sur les extrémités des planches de terrasse.
    const float dClou = length(float2(min(fx, 1.f - fx) * 210.f - 9.f, min(abs(fz - 0.28f), abs(fz - 0.72f)) * pasZ));
    bois = mix(bois, float3(0.045f, 0.032f, 0.025f), (1.f - smoothstep(0.8f, 2.1f + px * 0.5f, dClou)) * net * 0.85f);

    // Sable blond soufflé en congères ondulées le long des murs et glissé dans les joints.
    const float bord = saturate(abs(p.repos.x) / max(p.demi.x, 1.f));
    const float dune = tripNuage(float2(p.repos.x * 0.0085f, zCont * 0.0052f) + 3.1f);
    const float rideSable = sin(zCont * 0.18f + dune * 5.2f) * 0.5f + 0.5f;
    const float3 sable = dp_kSable * (0.82f + 0.26f * dune + 0.16f * rideSable * net);
    const float masqueSable = saturate(smoothstep(0.50f, 0.88f, bord + dune * 0.45f - 0.18f) + creux * 0.65f);

    m.teinte = mix(bois, sable, masqueSable);
    m.n = normalize(p.normale + float3(rel * 0.06f, 0.f, ((fz < 0.12f ? -1.f : fz > 0.88f ? 1.f : 0.f) * creux * 0.42f) +
                                          (rideSable - 0.5f) * 0.24f * masqueSable * net));
    m.rude = mix(0.56f, 0.90f, masqueSable);
    m.brillant = mix(0.24f, 0.04f, masqueSable); // léger vernis de sel humide
    return m;
}

// Porte / cloison percée (`p.sorte == 3`) : façade de bar de plage en planches peintes et cadre bambou.
static dp_Mat dp_porte(TripPoint p) {
    dp_Mat m = dp_matInit(p.normale);
    const float px = p.grain;
    const float net = 1.f - smoothstep(1.5f, 6.f, px);
    if (abs(p.normale.z) < 0.6f) {
        // Épaisseur de l'ouverture : bambou doré clair pour guider l'œil.
        float rel, ec;
        m.teinte = dp_boisPeint(tripPlan(p), dp_kBambou * 1.25f, 0.42f, px, p.file, 0.20f, rel, ec);
        m.rude = 0.55f;
        return m;
    }
    const float yRel = p.repos.y + p.demi.y;
    const float idP = floor(yRel / 34.f);
    const float fy = fract(yRel / 34.f);
    const float r = fmod(abs(idP), 3.f);
    const float3 coul = r < 0.5f ? dp_kBoisOr : r < 1.5f ? dp_kBoisVert : dp_kBoisRouge;
    float rel, ec;
    m.teinte = dp_boisPeint(float2(p.repos.x, fy * 34.f), coul, idP * 0.31f, px, p.file, 0.32f, rel, ec);
    const float joint = 1.f - smoothstep(0.f, 0.07f + px / 34.f, min(fy, 1.f - fy));
    m.teinte *= mix(1.f, 0.30f, joint * net);
    const float2 b = p.demi - abs(p.repos.xy);
    const float bord = min(b.x, b.y);
    const float corde = (1.f - smoothstep(1.f, 6.f, abs(bord - 18.f))) * net;
    m.teinte = mix(m.teinte, dp_kBambou * 1.2f, corde * 0.75f);
    m.n = normalize(p.normale + float3(0.f, rel * 0.06f, 0.f));
    m.rude = 0.68f;
    return m;
}

// Obstacle (`p.sorte == 4`) : caisse en bois peint soleil & turquoise, plus lisible que le fond.
static dp_Mat dp_obstacle(TripPoint p) {
    dp_Mat m = dp_matInit(p.normale);
    const float2 uv = tripPlan(p);
    const float id = floor((p.repos.z + p.chemin) / 140.f);
    const float3 coul = dp_h1(id * 3.7f) < 0.5f ? dp_kBoisOr * 1.25f : dp_kBoisTeal * 1.25f;
    float rel, ec;
    m.teinte = dp_boisPeint(uv, coul, 0.63f + id * 0.1f, p.grain, p.file, 0.25f, rel, ec);
    m.n = normalize(p.normale + float3(rel * 0.04f));
    m.rude = 0.52f;
    m.brillant = 0.16f;
    return m;
}

// Fumée épaisse du niveau 3 : volutes chaudes enroulées en bruit 2D déformé (faible coût GPU).
static float3 dp_fumee(TripPoint p, float3 c) {
    const float niv3 = saturate(p.niveau - 2.f);
    const float deg = dp_degageBoule(p);
    if (niv3 <= 0.01f || deg <= 0.04f || p.distance < 190.f) return c;
    const float t = p.temps * 0.18f;
    const float dMax = smoothstep(190.f, 950.f, p.distance) * (1.f - 0.28f * smoothstep(3200.f, 6800.f, p.distance));
    const float2 uv = p.regard.xy / max(p.regard.z, 0.35f);
    const float2 q1 = uv * float2(2.0f, 2.3f) + float2(t * 0.34f, t * 0.56f);
    const float w1 = tripBruit(q1);
    const float w2 = tripBruit(q1 * 1.85f + float2(w1 * 2.15f - t * 0.22f, w1 * 1.25f + 2.3f));
    const float ruban = smoothstep(0.32f, 0.72f, w1 * 0.42f + w2 * 0.58f);
    // Volutes denses en spirales montant devant nous (dégage toujours le centre de la boule).
    const float cadre = 0.52f + 0.48f * smoothstep(0.14f, 0.78f, length(uv * float2(0.82f, 1.05f)));
    const float dens = ruban * cadre * dMax * niv3 * deg * 0.68f;
    const float3 colFumee = mix(float3(0.155f, 0.165f, 0.195f), float3(0.52f, 0.34f, 0.19f),
                                saturate(0.25f + 0.75f * p.regard.x));
    return mix(c, colFumee, dens);
}

static float3 dp_eclairer(TripPoint p, dp_Mat m, float zCont) {
    if (m.opaque <= 0.01f) return m.emission;
    const float soleil = dot(m.n, dp_kSoleil) > -0.15f ? dp_ombrePalmes(p.repos, zCont, p.demi, p.temps, p.grain) : 0.f;
    float3 lum = dp_lumiereBar(p.repos, zCont, m.n, p.demi, soleil, p.grain);
    if (p.sorte >= 3) {
        const float face = saturate(-dot(p.regard, m.n));
        lum += float3(0.46f, 0.36f, 0.25f) * face * (p.sorte == 4 ? 1.25f : 0.85f);
    }
    float3 c = m.teinte * lum + m.emission;
    if (m.brillant > 0.02f) {
        const float face = saturate(-dot(p.regard, m.n));
        const float f = 0.04f + 0.96f * pow(max(1.f - face, 0.f), 5.f) * (1.f - 0.65f * m.rude);
        const float3 r = reflect(p.regard, m.n);
        const float3 env = dp_aperçuMer(r, p.temps) * 0.48f;
        c += env * f * m.brillant;
    }
    return c;
}

float3 dubBMatiere(TripPoint p, float3 couleur, texture2d<float> hdr) {
    const float w = saturate(p.niveau - 1.f);
    const float zCont = dp_profZ(p);
    // Apparition pièce par pièce : sol/plafond d'abord, puis planches des murs.
    float tour = 0.22f;
    if (p.sorte == 0) {
        tour = 0.42f + 0.42f * dp_h1(floor(zCont / dp_kBaie) * 3.1f + floor((p.repos.y + p.demi.y) / 32.f) * 1.3f);
    } else if (p.sorte == 2) {
        tour = 0.04f + 0.34f * dp_h1(floor(zCont / 32.f) * 2.7f);
    } else if (p.sorte == 1) {
        tour = 0.08f + 0.32f * dp_h1(floor(p.repos.x / 120.f) * 4.1f + floor(zCont / dp_kBaie));
    }
    const float venu = smoothstep(tour, tour + 0.12f, w);
    if (venu <= 0.f) return couleur;

    dp_Mat m;
    if (p.sorte == 0) m = dp_mur(p);
    else if (p.sorte == 1) m = dp_plafond(p);
    else if (p.sorte == 2) m = dp_sol(p);
    else if (p.sorte == 3) m = dp_porte(p);
    else m = dp_obstacle(p);

    float3 c = dp_eclairer(p, m, zCont);
    c = dp_air(p, c, p.sorte == 4 ? 0.35f : (m.opaque < 0.1f ? 0.25f : 0.92f));
    if (p.sorte != 4 && p.niveau > 2.f) c = dp_fumee(p, c);
    return couleur + (c - couleur) * (venu / max(w, 0.001f));
}

// ------------------------------------------------------------------ niveau 3 (relief, jamais négatif)

float2 dubBRelief(float3 repos, float2 demi, float temps, float battement) {
    // Ondulation douce de chaleur et respiration basse, sans jamais tordre les caisses d'enceintes.
    const float souffle = 0.78f + 0.28f * battement;
    if (abs(repos.x) > demi.x * 0.985f) {
        const float fB = abs(fract(repos.z / dp_kBaie) - 0.5f) * 2.f;
        const float entre = 1.f - smoothstep(0.65f, 1.f, fB);
        const float bombe = 0.5f + 0.5f * sin(repos.z * 0.0038f - temps * 0.72f);
        return float2(max(0.f, entre * 0.022f * bombe * souffle), 0.f);
    }
    const float u = repos.x / max(demi.x, 1.f);
    const float bord = (1.f - u * u) * (1.f - u * u * u * u);
    const float vague = 0.5f + 0.5f * sin(repos.z * 0.0040f - temps * 0.70f + sin(u * 2.0f + temps * 0.18f));
    if (repos.y < 0.f) {
        return float2(0.f, max(0.f, bord * (0.026f * vague + 0.010f * battement)));
    }
    return float2(0.f, max(0.f, bord * (0.022f * vague + 0.009f * battement)));
}

// ------------------------------------------------------------------ niveau 4 (sound-system & baie ouverte)

// Profil d'un gros cône / pavillon de sound-system jamaïcain (cm de profondeur sous la façade).
static float dp_profilHp(float r, float pousse) {
    if (r > 1.06f) return 6.f;
    if (r > 0.92f) {
        const float a = (r - 0.99f) / 0.07f;
        return 4.f * a * a;
    }
    if (r > 0.78f) {
        const float a = (r - 0.85f) / 0.07f;
        return 10.f - 7.5f * sqrt(max(0.f, 1.f - a * a));
    }
    const float fond = 54.f - pousse;
    const float haut = 10.f - 0.65f * pousse;
    const float b = (min(r, 0.78f) - 0.26f) / 0.52f;
    if (r > 0.26f) return mix(fond, haut, max(b, 0.f) * (1.18f - 0.18f * b));
    const float a = r / 0.26f;
    return fond - 15.f * sqrt(max(0.f, 1.f - 0.90f * a * a));
}

// Dessine un mur d'enceintes gigantesque en bois peint (haut comme une maison) en vrai relief raymarché.
static float3 dp_soundSystem(TripPoint p, float2 q, float idPile, float cotePile, float px) {
    const float cote = sign(p.repos.x);
    const float3 W = float3(-cote, 0.f, 0.f);
    // Caisson bas (scoop) ou caisson double médium selon la hauteur et la pile.
    const float yNorm = (p.repos.y + p.demi.y) / (2.f * p.demi.y); // 0 en haut, 1 en bas
    const bool estScoop = yNorm > 0.44f;
    const float2 cLoc = estScoop ? float2(q.x, p.repos.y - p.demi.y * 0.44f) : float2(q.x, p.repos.y + p.demi.y * 0.34f);
    const float2 demiBox = estScoop ? float2(118.f, 130.f) : float2(112.f, 94.f);
    const float bord = min(demiBox.x - abs(cLoc.x), demiBox.y - abs(cLoc.y));
    // Les gros cônes avancent et reculent franchement avec la basse (p.battement + pulsation douce).
    const float pulse = saturate(p.battement + 0.22f * (0.5f + 0.5f * sin(p.temps * 2.1f)));
    const float pousse = 21.f * pulse * (estScoop ? 1.15f : 0.70f);
    const float rayonHp = estScoop ? 94.f : 56.f;
    const float2 centreHp = estScoop ? float2(0.f, -8.f) : float2(cLoc.x < 0.f ? -48.f : 48.f, 0.f);

    // Marche courte de 12 pas dans la profondeur du caisson.
    float2 qm = cLoc;
    const float proche = 1.f - smoothstep(4.f, 14.f, px);
    if (proche > 0.02f && bord > 14.f) {
        const float2 pas = float2(p.regard.z, p.regard.y) / max(abs(p.regard.x), 0.18f) * proche;
        float d = 4.f;
        for (int i = 0; i < 12; ++i) {
            const float2 tq = cLoc + pas * d;
            const float rr = length(tq - centreHp) / max(rayonHp, 1.f);
            const float prof = 10.f + dp_profilHp(rr, pousse) * (estScoop ? 1.f : 0.58f);
            if (d >= prof) { qm = tq; break; }
            d += 4.8f;
            qm = tq;
        }
    }

    const float2 v = qm - centreHp;
    const float lr = max(length(v), 0.01f);
    const float r = lr / max(rayonHp, 1.f);
    const float hCol = dp_h1(idPile * 4.9f + (estScoop ? 1.3f : 7.1f));
    const float3 coulBox = hCol < 0.34f ? dp_kBoisRouge : hCol < 0.68f ? dp_kBoisOr : dp_kBoisVert;

    if (bord < 16.f) {
        float rel, ec;
        float3 bois = dp_boisPeint(abs(cLoc.x) > abs(cLoc.y) ? cLoc.yx : cLoc.xy, coulBox, idPile * 0.4f, px, p.file, 0.38f, rel, ec);
        bois *= mix(0.45f, 1.f, smoothstep(0.f, 2.f + px, bord));
        // Bandes peintes contrastées sur le bois du sound-system.
        const float bande = smoothstep(5.f, 8.f, bord) * (1.f - smoothstep(10.f, 13.f, bord));
        bois = mix(bois, dp_kBoisOr * 1.15f, bande * 0.65f);
        const float3 n = normalize(W + float3(0.f, sign(cLoc.y) * 0.25f, sign(cLoc.x) * 0.25f));
        return bois * dp_lumiereBar(p.repos, dp_profZ(p), n, p.demi, 0.35f, px);
    }

    const float pr = px / max(rayonHp, 1.f);
    const float pente = (dp_profilHp(r + 0.015f, pousse) - dp_profilHp(max(r - 0.015f, 0.f), pousse)) / (0.03f * rayonHp);
    const float2 e = v / lr;
    const float3 n = normalize(W + float3(0.f, e.y, e.x) * clamp(pente, -2.5f, 2.5f));
    // Caisson peint sombre / bois foncé, membrane papier nervurée, dôme chaud.
    float rel, ec;
    float3 teinte = dp_boisPeint(qm, coulBox * 0.58f, idPile * 0.9f, px, p.file, 0.45f, rel, ec);
    const float papier = 1.f - smoothstep(0.76f, 0.80f + pr, r);
    const float bague = smoothstep(0.76f - pr, 0.80f, r) * (1.f - smoothstep(0.90f, 0.94f + pr, r));
    const float saladier = smoothstep(0.92f - pr, 0.95f, r) * (1.f - smoothstep(1.04f, 1.07f + pr, r));
    const float dome = 1.f - smoothstep(0.24f, 0.28f + pr, r);
    const float cannele = 1.f - smoothstep(0.015f, 0.06f, pr);
    const float3 cPapier = float3(0.115f, 0.102f, 0.088f) * (1.f - 0.26f * cannele * (0.5f + 0.5f * cos(r * 78.f)));
    teinte = mix(teinte, cPapier, papier);
    teinte = mix(teinte, float3(0.032f, 0.030f, 0.030f), bague);
    teinte = mix(teinte, float3(0.24f, 0.19f, 0.11f), saladier);
    teinte = mix(teinte, mix(dp_kBoisOr, float3(0.32f, 0.22f, 0.11f), 0.5f), dome);
    // Ombre du creux + léger éclat doré au fond quand la basse pousse.
    const float prof = dp_profilHp(r, pousse);
    const float ao = mix(1.f, 0.42f, saturate(prof / 52.f));
    float3 c = teinte * dp_lumiereBar(p.repos, dp_profZ(p), n, p.demi, 0.48f, px) * ao;
    c += float3(0.22f, 0.13f, 0.05f) * (0.12f + 0.48f * p.battement) * exp(-r * r * 4.5f);
    return c;
}

TripLieu dubBLieu(TripPoint p, float k) {
    TripLieu l = tripLieuFerme();
    const float k1 = saturate(k);
    const float k2 = saturate(k - 1.f);
    const float zCont = dp_profZ(p);
    // Le fond s'ouvre sur la baie au soleil couchant.
    const float seuil = mix(8400.f, 3600.f, k1) * (1.f - 0.65f * k2);
    const float loin = smoothstep(seuil * 0.78f, seuil * 1.15f, p.distance);
    l.ciel = loin;
    l.verre = float3(1.f);

    if (p.sorte == 0) {
        // Les parois de la véranda s'ouvrent sur la baie ; de part et d'autre restent deux grands murs d'enceintes peints.
        const float idPile = floor(zCont / dp_kBaie);
        const float localX = (fract(zCont / dp_kBaie) - 0.5f) * dp_kBaie;
        const bool estPile = abs(localX) < 120.f && dp_h1(idPile * 2.9f + (p.repos.x > 0.f ? 5.f : 0.f)) < 0.76f;
        const float hautOuvert = lieuFront(p.distance, k1);
        if (estPile && abs(p.repos.y) < p.demi.y * 0.96f && k2 < 0.85f) {
            const float appara = hautOuvert * (1.f - smoothstep(0.35f, 0.95f, k2));
            const float bordP = min(120.f - abs(localX), p.demi.y * 0.96f - abs(p.repos.y));
            const float masqueP = smoothstep(0.f, 3.f + p.grain, bordP) * appara;
            if (masqueP > 0.01f && loin < 0.99f) {
                float3 ss = dp_soundSystem(p, float2(localX, p.repos.y), idPile, sign(p.repos.x), p.grain);
                l.couleur = dp_air(p, ss, 0.72f);
                l.part = masqueP;
            }
            l.ciel = max(loin, hautOuvert * (1.f - masqueP));
        } else {
            l.ciel = max(loin, hautOuvert);
        }
    } else if (p.sorte == 1) {
        // La tôle s'envole : restent les pannes de bambou ET des guirlandes d'ampoules chaudes entre les poteaux.
        const float fB = (fract(zCont / dp_kBaie) - 0.5f) * dp_kBaie;
        const float estPanne = smoothstep(dp_kBaie * 0.5f - 18.f - p.grain, dp_kBaie * 0.5f - 12.f, abs(fB));
        const float parti = smoothstep(-220.f, 220.f, p.distance - mix(6500.f, -600.f, k1));
        const float finP = smoothstep(-200.f, 200.f, p.distance - mix(8800.f, 200.f, k2));
        const float zRel = (fract(zCont / dp_kBaie) - 0.5f) * dp_kBaie;
        const float sag = sin((zRel / dp_kBaie + 0.5f) * dp_kPi);
        const float xFil = p.demi.x - 28.f - 16.f * (1.f - sag * 0.45f);
        const float dFil = abs(abs(p.repos.x) - xFil);
        const float fAmp = (fract(zCont / 53.3f) - 0.5f) * 53.3f;
        const float rAmp = length(float2(dFil, fAmp));
        if (rAmp < 13.f && k2 < 0.75f && loin < 0.98f) {
            const float globe = 1.f - smoothstep(4.f, 6.2f + p.grain * 0.5f, rAmp);
            const float halo = exp(-rAmp * rAmp / 42.f) * 0.55f;
            const float cord = (1.f - smoothstep(1.2f, 2.8f + p.grain, dFil)) * (1.f - globe);
            l.couleur = mix(float3(0.03f, 0.025f, 0.025f), dp_kAmpoule * 0.95f, saturate(globe + halo * 0.5f));
            l.part = saturate((globe + halo * 0.4f + cord * 0.85f) * (1.f - k2));
            l.ciel = max(loin, mix(parti, finP * step(0.01f, k2), estPanne) * (1.f - l.part));
        } else {
            l.ciel = max(loin, mix(parti, finP * step(0.01f, k2), estPanne));
        }
    } else if (p.sorte == 2) {
        // Berges de sable blond + barques de pêche peintes posées sur les côtés, laissant la mer turquoise au centre.
        const float front = lieuFront(p.distance, k1);
        const float bord = saturate(abs(p.repos.x) / max(p.demi.x, 1.f));
        const float vague = tripNuage(float2(p.repos.x * 0.003f, zCont * 0.0022f - p.temps * 0.06f));
        const float estPlage = smoothstep(0.56f, 0.78f, bord + (vague - 0.5f) * 0.32f) * (1.f - k2 * 0.85f);
        if (estPlage > 0.02f && loin < 0.95f) {
            const float dune = tripBruit(float2(p.repos.x * 0.014f, zCont * 0.011f));
            float3 sand = dp_kSable * (0.76f + 0.36f * dune) * (0.72f + 0.40f * smoothstep(0.56f, 0.92f, bord));
            // Barques peintes tirées sur le sable dans quelques travées.
            const float idB = floor(zCont / (dp_kBaie * 2.f));
            if (dp_h1(idB * 6.3f + (p.repos.x > 0.f ? 3.f : 0.f)) < 0.48f) {
                const float locZ = (fract(zCont / (dp_kBaie * 2.f)) - 0.5f) * dp_kBaie * 2.f;
                const float locX = abs(p.repos.x) - p.demi.x * 0.80f;
                const float qL = (locZ / 135.f);
                const float larg = 38.f * (1.f - qL * qL);
                if (abs(qL) < 1.f && abs(locX) < larg) {
                    const float bordB = 1.f - smoothstep(larg - 8.f, larg, abs(locX));
                    const float3 cBoat = dp_h1(idB * 2.7f) < 0.5f ? dp_kBoisRouge : dp_kBoisTeal;
                    sand = mix(mix(cBoat * 0.85f, dp_kBoisOr, 0.45f), cBoat * 1.1f, bordB);
                }
            }
            l.couleur = dp_air(p, sand, 0.65f);
            l.part = estPlage * front;
        }
        const float ouvert = front * (1.f - estPlage) * smoothstep(0.18f, 0.58f, (1.f - vague) + saturate(p.distance / 2800.f) * 0.65f);
        l.ciel = max(loin * 0.85f, max(ouvert, k2 * 0.9f));
    } else {
        l.ciel = 0.f;
    }
    return l;
}

// ------------------------------------------------------------------ envol (10 secondes en 4 actes)

// Bruit d'océan (vagues + pente analytique) : x hauteur, yz pente.
static float3 dp_vagues(float2 q, float temps, float finesse) {
    float3 h = float3(0.f);
    const float2 d1 = float2(0.18f, 0.98f);
    const float p1 = dot(q, d1) * 0.0085f + temps * 1.15f;
    h += float3(sin(p1) * 28.f, d1 * (cos(p1) * 28.f * 0.0085f));
    const float2 d2 = float2(-0.55f, 0.83f);
    const float p2 = dot(q, d2) * 0.017f + temps * 1.65f;
    h += float3(sin(p2) * 14.f, d2 * (cos(p2) * 14.f * 0.017f));
    if (finesse > 0.04f) {
        const float3 n1 = dp_bruitD(q * 0.012f + float2(temps * 0.25f, temps * 0.65f));
        h += float3((n1.x - 0.5f) * 22.f * finesse, n1.yz * (0.012f * 22.f * finesse));
    }
    if (finesse > 0.40f) {
        const float f2 = (finesse - 0.40f) / 0.60f;
        const float3 n2 = dp_bruitD(q * 0.036f + float2(-temps * 0.35f, temps * 0.95f));
        h += float3((n2.x - 0.5f) * 8.f * f2, n2.yz * (0.036f * 8.f * f2));
    }
    return h;
}

// Côte découpée de l'île (négatif sur terre, positif en mer ; en cm).
static float dp_sdfCote(float2 p) {
    const float w1 = tripBruit(p * 0.00048f + float2(1.7f, 4.3f)) - 0.5f;
    const float w2 = .25f * (sin(p.x * .0047f + p.y * .0013f) + sin(p.y * .0056f - p.x * .0016f + 2.f));
    const float2 pw = p + float2(w1 * 760.f + w2 * 240.f, w2 * 520.f);
    // Deux grands lobes reliés : côte est/nord-ouest découpée + baie intérieure.
    const float lobeA = length((pw - float2(-880.f, 760.f)) * float2(0.82f, 0.96f)) - 1780.f;
    const float lobeB = length((pw - float2(1180.f, 1080.f)) * float2(0.95f, 0.85f)) - 1480.f;
    const float cap = length((pw - float2(-1420.f, -920.f)) * float2(1.05f, 0.85f)) - 960.f;
    return dp_smin(dp_smin(lobeA, lobeB, 680.f), cap, 560.f);
}

// Des arbres : des houppiers ronds serrés, un par case, de tailles et de teintes différentes.
static float dp_arbres(float2 p, thread float& teinte) {
    const float2 q = p / 66.f, i = floor(q), f = q - i;
    float h = 0.f; teinte = .5f;
    for (int y = 0; y < 2; ++y) for (int x = 0; x < 2; ++x) {
        const float2 g = float2(x, y), a = dp_h2(i + g + 17.f), d = g + (a - .5f) * .55f - f;
        const float r = mix(.52f, .82f, a.x), b = sqrt(max(1.f - dot(d, d) / (r * r), 0.f)) * r;
        if (b > h) { h = b; teinte = a.y; }
    }
    return h * 60.f;
}
static float dp_cours(float z) { return 40.f + 150.f * sin(z * .0021f) * smoothstep(1500.f, 700.f, z); } // le lit de la rivière

// L'île sans ses arbres : une côte découpée, deux crêtes, une gorge avec sa rivière, et au fond une grande cascade.
// Rend la hauteur (négative en mer), la distance à la côte, la part de forêt et celle de la cascade.
static float4 dp_ile(float2 p) {
    const float cote = dp_sdfCote(p);
    if (cote > 0.f) return float4(-min(cote * .6f, 90.f), cote, 0.f, 0.f);
    const float terre = saturate(-cote / 920.f);
    const float2 a = (p - float2(-1080.f, 760.f)) * float2(.00094f, .00066f), b = (p - float2(1180.f, 900.f)) * float2(.00096f, .00070f);
    const float2 k = (p - float2(-1320.f, -880.f)) * float2(.00125f, .0010f);
    const float lit = abs(p.x - dp_cours(p.y));
    const float gorge = 1.f - .72f * exp(-lit * lit / 176400.f) * smoothstep(1900.f, 1250.f, p.y);
    float h = sqrt(terre) * 170.f * gorge + (1150.f * exp(-dot(a, a)) + 1080.f * exp(-dot(b, b)) + 560.f * exp(-dot(k, k)) +
              tripBruit(p * .0021f + float2(4.2f, 6.8f)) * 300.f) * gorge * smoothstep(0.f, .25f, terre);
    float chute = 0.f;
    if (p.y > 1230.f) { // la falaise du fond, droite, et sa cascade
        const float2 m = (p - float2(40.f, 2150.f)) * float2(.00060f, .00150f);
        h = max(h, 1260.f * exp(-dot(m, m)) * smoothstep(1280.f, 1560.f, p.y + 90.f * tripBruit(p * .006f)));
        chute = (1.f - smoothstep(62.f, 96.f, abs(p.x - 40.f + 26.f * (tripBruit(float2(p.y * .012f, 3.f)) - .5f)))) * smoothstep(1270.f, 1330.f, p.y) * smoothstep(2300.f, 1900.f, p.y);
    }
    const float eau = (1.f - smoothstep(46.f, 74.f, lit)) * smoothstep(1500.f, 1380.f, p.y) * smoothstep(-1500.f, -900.f, p.y);
    h = mix(h, min(h, 34.f), eau);
    return float4(h, cote, smoothstep(40.f, 110.f, h) * (1.f - chute) * (1.f - eau), chute);
}

// Silhouette naturelle de cocotier penché : tronc fin courbé + 9 palmes arquées et plumeuses.
static float dp_palmierSilhouette(float2 pos, float2 base, float hauteur, float pench, float temps, float pixel) {
    // pos.y vers le HAUT (positive en montant).
    const float aa = max(pixel * 1.35f, 0.0018f);
    const float ty = saturate((pos.y - base.y) / max(hauteur, 0.05f));
    float m = 0.f;
    // Tronc mince légèrement sinueux et courbé vers le large.
    if (pos.y >= base.y - 0.02f && pos.y <= base.y + hauteur + 0.005f) {
        const float xT = base.x + pench * (ty * ty * 0.85f + 0.15f * sin(ty * dp_kPi)) +
                         sin(temps * 0.48f) * 0.004f * ty * ty;
        const float ep = hauteur * mix(0.044f, 0.015f, pow(max(ty, 0.f), 0.72f));
        m = 1.f - smoothstep(ep - aa, ep + aa, abs(pos.x - xT));
    }
    // Sommet du tronc.
    const float2 tete = float2(base.x + pench + sin(temps * 0.48f) * 0.004f, base.y + hauteur);
    const float2 q = pos - tete;
    const float rMax = hauteur * 0.72f;
    if (length(q) < rMax) {
        // Petite grappe de noix de coco sous le cœur.
        m = max(m, 1.f - smoothstep(hauteur * 0.038f - aa, hauteur * 0.038f + aa,
                                    length(q - float2(0.f, -hauteur * 0.026f))));
        // Neuf palmes asymétriques qui s'arquent sous la pesanteur avec folioles pendantes.
        const float brise = sin(temps * 0.55f + base.x * 9.f) * 0.045f;
        for (int i = 0; i < 9; ++i) {
            const float fi = float(i);
            const float cote = (i % 2 == 0) ? 1.f : -1.f;
            const float niveau = floor(fi * 0.5f); // 0..4
            const float len = hauteur * (0.48f + 0.16f * dp_h1(fi * 3.7f + base.x * 5.f));
            const float elev = 0.78f - niveau * 0.36f + brise * cote;
            const float droop = 0.52f + 0.34f * (niveau / 4.f);
            // Abscisse projetée le long de la palme (du sommet vers la pointe).
            const float sx = q.x * cote;
            const float s = saturate(sx / max(len * cos(elev * 0.55f), 0.03f));
            if (sx > -0.01f && s > 0.f && s < 1.f) {
                const float yCurve = sin(elev) * s * len - droop * s * s * len * 0.85f;
                const float dy = q.y - yCurve;
                // Rachis fin.
                const float rachis = 1.f - smoothstep(hauteur * 0.008f, hauteur * 0.008f + aa, abs(dy));
                // Folioles qui tombent vers le bas sous le rachis (et très fines au-dessus).
                const float env = sin(pow(max(s, 1e-4f), 0.65f) * dp_kPi);
                const float frange = 0.55f + 0.45f * sin(s * 34.f + fi * 1.7f);
                const float lBas = len * 0.16f * env * mix(0.65f, 1.f, frange * (1.f - smoothstep(0.006f, 0.020f, pixel * 4.f)));
                const float lHaut = len * 0.042f * env;
                const float dansFeuille = (1.f - smoothstep(lHaut - aa, lHaut + aa, dy)) *
                                          (1.f - smoothstep(lBas - aa, lBas + aa, -dy));
                const float bout = 1.f - smoothstep(0.90f, 1.f, s);
                m = max(m, max(rachis * bout, dansFeuille * bout));
            }
        }
    }
    return saturate(m);
}

// Barque jamaïcaine (pirogue courbe peinte, bande or, petit abri ou mât).
static float dp_barque(float2 p, float echelle, float temps, float seed, thread float& bande) {
    float2 q = p / echelle;
    q.y += sin(temps * 0.85f + seed * 5.f) * 0.018f;
    // Coque arquée effilée à la proue et à la poupe.
    const float larg = 1.0f;
    const float bordHaut = 0.09f + 0.14f * q.x * q.x;
    const float quille = -0.14f + 0.24f * pow(max(abs(q.x), 0.f), 1.85f);
    const float masqueX = 1.f - smoothstep(larg - 0.06f, larg + 0.04f, abs(q.x));
    const float coque = masqueX * step(quille, q.y) * step(q.y, bordHaut);
    // Bande peinte sur le plat-bord.
    bande = smoothstep(bordHaut - 0.09f, bordHaut - 0.04f, q.y) * (1.f - smoothstep(bordHaut - 0.01f, bordHaut + 0.02f, q.y));
    // Petit mât / perche de pêche oblique.
    const float dMat = dp_seg2(q, float2(0.18f, 0.06f), float2(0.32f, 0.52f));
    const float mat = (1.f - smoothstep(0.014f, 0.028f, dMat));
    // Banc / silhouette d'un petit auvent plat.
    const float auv = (1.f - smoothstep(0.22f, 0.25f, abs(q.x + 0.22f))) *
                      (1.f - smoothstep(0.02f, 0.035f, abs(q.y - 0.19f)));
    return saturate(max(coque, max(mat * 0.85f, auv * 0.9f)));
}

// SDF sculptée d'un lion majestueux : face noble (-z vers nous, -y haut) et longue crinière de nuages dans le vent.
// La crinière du lion : des dreadlocks. Séparées au milieu, elles font le tour du crâne puis tombent droit. qui : la mèche ;
// file : où l'on est le long d'elle.
static float dp_locks(float3 p, float temps, bool fin, thread float& qui, thread float& file) {
    const float y0 = -.16f, cx = abs(p.x), cote = p.x < 0.f ? 31.f : 0.f;
    const bool haut = p.y < y0;
    float r = haut ? length(float2(cx, p.y - y0)) : cx;
    const float s = haut ? atan2(cx, y0 - p.y) * r : 1.5708f * r + p.y - y0;
    r -= (.016f + .060f * smoothstep(1.1f, 2.6f, s)) * sin(s * 3.1f + cote - temps * .7f);
    float d = 1e3f; qui = 0.f; file = s;
    for (int rang = 0; rang < 2; ++rang) {
        const float n0 = floor((r - .53f) / .118f - .5f * float(rang));
        for (int j = 0; j < 2; ++j) {
            const float n = clamp(n0 + float(j), 0.f, 6.f), id = n + 10.f * float(rang) + cote, a = dp_h1(id * 7.1f + 3.f), b = fract(a * 57.3f);
            const float onde = sin(s * (4.f + 3.f * a) + 6.28f * b);
            const float ri = .53f + .118f * (n + .5f * float(rang)) + (.014f + .022f * smoothstep(1.1f, 2.4f, s)) * onde;
            const float zi = -.16f + .10f * n + .17f * float(rang) + .06f * (b - .5f) + .02f * onde;
            float gros = (.062f + .016f * a) * smoothstep(-.02f, .12f, s);
            if (fin) gros += (.007f * sin(s * 46.f + id * 5.f) + .009f * sin(s * 19.f + id)) * smoothstep(-.02f, .12f, s);
            const float bout = max(s - (1.5708f * ri + .95f + .50f * a), 0.f);
            const float e = length(float3(r - ri, p.z - zi, bout)) - gros;
            if (e < d) { d = e; qui = id; }
        }
    }
    return d;
}
// Le lion, de face : x à droite, y vers le bas, il regarde vers les z négatifs. trait : ce qui est sombre (truffe, bouche, paupières).
static float dp_sdfLion(float3 p, float temps, bool fin, thread float& estCriniere, thread float& trait, thread float2& meche) {
    float qui = 0.f, file = 0.f;
    const float locks = dp_locks(p, temps, fin, qui, file) * .85f;
    meche = float2(qui, file);
    trait = 0.f; estCriniere = 1.f;
    const float3 q = float3(p.x, p.y * .80f - .02f, p.z), s = float3(abs(q.x), q.y, q.z); // un visage long
    const float autour = length(q - float3(0.f, .05f, -.1f)) - .98f;
    if (autour > .12f) return min(locks, autour + .05f);
    float v = dp_smin(dp_ellipsoide(q - float3(0.f, -.12f, .04f), float3(.45f, .47f, .50f)), dp_ellipsoide(s - float3(.27f, .04f, -.22f), float3(.21f, .22f, .25f)), .14f);
    const float nez = dp_capsule3(q * float3(.86f, 1.f, 1.f), float3(0.f, -.22f, -.40f), float3(0.f, .17f, -.70f), .125f);
    v = dp_smin(v, nez, .09f);
    v = dp_smin(v, dp_ellipsoide(s - float3(.115f, .275f, -.62f), float3(.150f, .115f, .185f)), .060f);
    v = dp_smin(v, dp_ellipsoide(q - float3(0.f, .405f, -.50f), float3(.150f, .105f, .180f)), .055f);
    const float barbe = dp_ellipsoide(q - float3(0.f, .60f, -.44f), float3(.125f, .230f, .130f)) + .016f * sin(q.x * 70.f) * sin(q.y * 16.f + q.x * 9.f);
    v = dp_smin(v, barbe, .07f);
    v = dp_smin(v, dp_capsule3(s, float3(.085f, -.175f, -.475f), float3(.325f, -.235f, -.315f), .070f), .060f);
    const float orbite = dp_ellipsoide(s - float3(.205f, -.085f, -.500f), float3(.108f, .058f, .105f));
    v = dp_smax(v, -orbite, .035f);
    v = min(v, length((s - float3(.200f, -.085f, -.405f)) * float3(1.f, 1.05f, 1.f)) - .078f);  // l'œil dans son orbite
    const float truffe = dp_ellipsoide(q - float3(0.f, .160f, -.805f), float3(mix(.125f, .050f, saturate((q.y - .11f) / .12f)), .070f, .070f));
    v = dp_smin(v, truffe, .025f);
    const float bouche = min(dp_capsule3(q, float3(0.f, .225f, -.810f), float3(0.f, .315f, -.760f), .014f), dp_capsule3(s, float3(0.f, .318f, -.750f), float3(.170f, .372f, -.610f), .018f));
    v = dp_smax(v, -bouche, .022f);
    const float oreille = dp_ellipsoide(s - float3(.440f, -.470f, -.030f), float3(.145f, .135f, .070f));
    v = dp_smin(v, dp_smax(oreille, -(length(s - float3(.445f, -.460f, -.125f)) - .100f), .03f), .05f);
    trait = max(1.f - smoothstep(.004f, .024f, truffe), max(1.f - smoothstep(.002f, .026f, bouche), .85f * (1.f - smoothstep(-.012f, .020f, orbite))));
    estCriniere = smoothstep(-.012f, .012f, v - locks);
    return min(v * .92f, locks);
}

// Ciel étoilé nocturne + lune détaillée (Acte 4).
static float3 dp_cielNuit(float3 d, float pixel) {
    const float haut = max(-d.y, 0.f);
    float3 c = mix(float3(0.024f, 0.062f, 0.108f), float3(0.012f, 0.024f, 0.056f), smoothstep(0.f, 0.65f, haut));
    // Voie lactée douce.
    const float2 vo = d.xy / max(d.z, 0.15f);
    const float axe = dot(vo - float2(0.18f, -0.45f), float2(0.75f, 0.66f));
    const float voie = exp(-axe * axe * 8.f) * smoothstep(0.28f, 0.78f, tripNuage(vo * 3.8f + float2(3.f, 7.f)));
    c += float3(0.022f, 0.042f, 0.062f) * voie * smoothstep(0.05f, 0.35f, haut);
    // Étoiles fixes (aucun clignotement).
    for (int i = 0; i < 2; ++i) {
        const float maille = i == 0 ? 48.f : 108.f;
        const float2 g = vo * maille;
        const float2 id = floor(g);
        const float h = tripHash(id + float(i) * 41.f);
        if (h > 0.89f) {
            const float2 o = dp_h2(id + 2.7f) * 0.6f + 0.2f;
            const float sz = max((i == 0 ? 0.055f : 0.075f), pixel * maille * 0.85f);
            const float e = length(fract(g) - o) / sz;
            const float f = (h - 0.89f) * 9.f;
            c += mix(float3(0.70f, 0.86f, 1.f), float3(1.f, 0.90f, 0.72f), dp_h1(id.x * 3.1f + id.y)) *
                 exp(-e * e * 1.4f) * f * f * (i == 0 ? 0.95f : 0.42f) * smoothstep(0.04f, 0.30f, haut);
        }
    }
    // Lune pleine avec mers grises et halo argent-cyan.
    const float vl = dot(d, dp_kLune);
    c += float3(0.32f, 0.42f, 0.48f) * (pow(max(vl, 1e-4f), 260.f) * 0.32f + pow(max(vl, 1e-4f), 28.f) * 0.09f);
    if (vl > 0.996f) {
        const float3 X = normalize(cross(float3(0.f, 1.f, 0.f), dp_kLune));
        const float3 Y = cross(dp_kLune, X);
        const float2 m = float2(dot(d, X), dot(d, Y)) / 0.062f;
        const float rr = length(m);
        const float bord = 1.f - smoothstep(1.f - pixel * 22.f, 1.f + pixel * 8.f, rr);
        if (bord > 0.f) {
            const float z = sqrt(max(0.f, 1.f - rr * rr));
            const float mers = smoothstep(0.45f, 0.68f, tripNuage(m * 2.4f + float2(3.1f, 1.8f)));
            const float3 sol = mix(float3(0.84f, 0.86f, 0.80f), float3(0.46f, 0.50f, 0.52f), mers);
            c = mix(c, sol * (0.25f + 0.75f * z), bord);
        }
    }
    return c;
}

float3 dubBEnvol(float3 regard, float envol, float retour, float temps, float battement, float mesure, float pixel) {
    const float3 d = normalize(regard);
    const float haut = -d.y;
    // Mode Confort : lavis figé doux.
    if (temps == 0.f && battement == 0.f && mesure == 0.f) {
        return mix(float3(0.38f, 0.25f, 0.16f), float3(0.055f, 0.18f, 0.22f), smoothstep(-0.10f, 0.48f, haut));
    }

    // Poids des quatre actes (fondus propres sans cocotiers fantômes sur l'île ou le lion).
    const float pIle = smoothstep(0.20f, 0.26f, envol) * step(envol, 0.555f);
    const float pLion = step(0.555f, envol) * (1.f - smoothstep(0.76f, 0.82f, envol));
    // De la gorge au lion on traverse la vapeur de la cascade : jamais les deux à calculer.
    const float vapeurChute = smoothstep(0.515f, 0.553f, envol) * (1.f - smoothstep(0.557f, 0.605f, envol));
    const float nuit = smoothstep(0.77f, 0.88f, envol);

    // ---------------- Ciel de fond (coucher de soleil profond orange/rose/indigo → crépuscule du lion → nuit étoilée)
    const float3 horizJour = mix(dp_horizonBaie(d, 0.f), float3(0.24f, 0.095f, 0.088f), pLion * 0.72f);
    const float3 cielMid = mix(float3(0.265f, 0.095f, 0.135f), float3(0.085f, 0.048f, 0.115f), pLion * 0.82f);
    const float3 cielHaut = mix(float3(0.042f, 0.052f, 0.135f), float3(0.018f, 0.022f, 0.068f), pLion * 0.85f);
    float3 ciel = mix(horizJour, cielMid, smoothstep(0.f, 0.19f, max(haut, 0.f)));
    ciel = mix(ciel, cielHaut, smoothstep(0.14f, 0.56f, max(haut, 0.f)));
    // Soleil énorme, incandescent corail-or, légèrement aplati sur l'horizon (attenue derrière l'île et passe en rétro-lueur sous le lion).
    const float vs = dot(d, dp_kSoleilVol);
    const float2 sXY = float2(d.x - dp_kSoleilVol.x, (d.y - dp_kSoleilVol.y) * 1.15f);
    const float disque = (1.f - smoothstep(0.105f - pixel * 2.f, 0.115f + pixel * 2.f, length(sXY))) * (1.f - pLion * 0.85f);
    ciel += float3(0.58f, 0.25f, 0.095f) * (pow(max(vs, 1e-4f), 26.f) * 0.48f + pow(max(vs, 1e-4f), 5.f) * 0.24f) * (1.f - pLion * 0.35f);
    ciel = mix(ciel, float3(0.86f, 0.42f, 0.16f), disque * smoothstep(-0.02f, 0.04f, haut + 0.02f));
    // Nuages roses, pêche et dorés de fin de jour.
    if (haut > 0.01f && nuit < 0.98f) {
        const float2 uc = float2(d.x / (haut + 0.16f), 1.f / (haut + 0.16f));
        const float cn = tripNuage(uc * float2(0.85f, 1.55f) + float2(temps * 0.010f, -envol * 1.4f));
        const float cn2 = tripBruit(uc * float2(2.2f, 3.8f) + float2(-temps * 0.007f, cn * 0.8f));
        const float voile = smoothstep(0.45f, 0.74f, cn * 0.72f + cn2 * 0.28f) *
                            smoothstep(0.01f, 0.10f, haut) * (1.f - smoothstep(0.32f, 0.64f, haut));
        const float3 cNuage = mix(float3(0.28f, 0.105f, 0.145f), float3(0.74f, 0.36f, 0.18f),
                                  pow(max(vs, 1e-4f), 4.f) * 0.85f + 0.15f);
        ciel = mix(ciel, cNuage * (1.f - 0.35f * pLion), voile * 0.72f);
    }
    if (nuit > 0.005f) {
        ciel = mix(ciel, dp_cielNuit(d, pixel), nuit);
    }
    float3 c = ciel;

    // ---------------- Acte 1 (et fond du niveau 4) + Acte 4 (nuit) : Baie, montagnes bleues, cocotiers, barques
    const float pBaie = saturate(1.f - pIle - pLion);
    if (pBaie > 0.01f) {
        float3 colBaie = ciel;
        // Montagnes bleues (Blue Mountains) : deux plans atmosphériques doux.
        if (haut > -0.02f && haut < 0.22f) {
            const float ridge1 = 0.018f + 0.078f * tripNuage(float2(d.x * 3.1f + 1.4f, 2.f)) * smoothstep(0.06f, 0.55f, abs(d.x));
            const float ridge2 = 0.009f + 0.046f * tripNuage(float2(d.x * 5.2f + 7.1f, 5.f)) * smoothstep(0.03f, 0.45f, abs(d.x));
            const float m1 = 1.f - smoothstep(ridge1 - pixel * 2.f, ridge1 + pixel * 2.f, haut);
            const float m2 = 1.f - smoothstep(ridge2 - pixel * 2.f, ridge2 + pixel * 2.f, haut);
            const float3 bLoin = mix(float3(0.088f, 0.082f, 0.168f), float3(0.016f, 0.028f, 0.062f), nuit);
            const float3 bProche = mix(float3(0.038f, 0.046f, 0.095f), float3(0.009f, 0.018f, 0.042f), nuit);
            colBaie = mix(colBaie, bLoin, m1 * (1.f - smoothstep(0.11f, 0.22f, haut)) * 0.90f);
            colBaie = mix(colBaie, bProche, m2 * 0.95f);
        }
        // Cocotiers penchés naturels en silhouette sur les deux pointes de la baie.
        if (abs(d.x) > 0.22f && haut > -0.06f && haut < 0.42f) {
            float palme = dp_palmierSilhouette(float2(d.x, haut), float2(-0.66f, -0.02f), 0.30f, 0.11f, temps, pixel);
            palme = max(palme, dp_palmierSilhouette(float2(d.x, haut), float2(-0.56f, -0.02f), 0.20f, 0.09f, temps + 1.3f, pixel));
            palme = max(palme, dp_palmierSilhouette(float2(d.x, haut), float2(0.68f, -0.02f), 0.32f, -0.12f, temps + 2.1f, pixel));
            palme = max(palme, dp_palmierSilhouette(float2(d.x, haut), float2(0.57f, -0.02f), 0.21f, -0.08f, temps + 0.7f, pixel));
            const float3 sil = mix(float3(0.022f, 0.018f, 0.028f), float3(0.006f, 0.010f, 0.022f), nuit);
            colBaie = mix(colBaie, sil, palme);
        }
        // Mer turquoise → or couchant + plancton bioluminescent bleu électrique la nuit.
        if (haut <= 0.01f) {
            const float alt = mix(220.f, 115.f, smoothstep(0.f, 0.20f, envol)) + 16.f * sin(temps * 0.48f);
            const float tEau = clamp(alt / max(d.y, 0.008f), 0.f, 14000.f);
            const float2 qEau = float2(d.x * tEau, d.z * tEau + temps * 180.f + envol * 6000.f);
            const float finesse = 1.f - smoothstep(1000.f, 5200.f, tEau);
            const float3 v = dp_vagues(qEau, temps, finesse);
            const float3 nEau = normalize(float3(-v.y * 1.65f, -1.f, -v.z * 1.65f));
            const float fres = 0.05f + 0.95f * pow(max(1.f - saturate(-dot(d, nEau)), 0.f), 4.f);
            const float crete = smoothstep(8.f, 34.f, v.x);
            // Jour : mer caribéenne riche turquoise profond → reflets d'or couchant.
            float3 eauJour = mix(dp_kEauProfonde, dp_kTurquoise, 0.35f + 0.55f * crete);
            const float3 rEau = reflect(d, nEau);
            const float specSol = pow(max(dot(rEau, dp_kSoleilVol), 1e-4f), 48.f) * 0.95f +
                                  pow(max(dot(rEau, dp_kSoleilVol), 1e-4f), 9.f) * 0.28f;
            eauJour = mix(eauJour, horizJour, fres * 0.48f) + float3(0.85f, 0.48f, 0.18f) * specSol;
            // Nuit : lagon sombre, reflet d'argent de la lune et PLANCTON BIOLUMINESCENT bleu !
            float3 eauNuit = float3(0.008f, 0.022f, 0.048f);
            const float specLune = pow(max(dot(rEau, dp_kLune), 1e-4f), 46.f) * 0.78f +
                                   pow(max(dot(rEau, dp_kLune), 1e-4f), 10.f) * 0.16f;
            eauNuit += float3(0.58f, 0.76f, 0.88f) * specLune;
            const float mouvement = smoothstep(0.28f, 0.85f, length(v.yz) * 2.5f + crete * 0.65f);
            const float sillage = tripBruit(qEau * 0.0022f + float2(temps * 0.15f, -temps * 0.18f));
            const float bio = mouvement * smoothstep(0.32f, 0.78f, sillage) * (1.f - smoothstep(1800.f, 7500.f, tEau));
            eauNuit += float3(0.05f, 0.58f, 1.02f) * bio * 1.25f;

            float3 eau = mix(eauJour, eauNuit, nuit);
            // Barques de pêche peintes (silhouette courbée + liseré or).
            for (int b = 0; b < 2; ++b) {
                const float side = b == 0 ? -1.f : 1.f;
                const float2 posB = float2(side * (0.29f + 0.09f * float(b)), -0.052f - 0.022f * float(b));
                float bande = 0.f;
                const float coque = dp_barque(float2(d.x - posB.x, haut - posB.y), b == 0 ? 0.072f : 0.056f, temps, float(b) * 2.1f, bande);
                if (coque > 0.01f) {
                    const float3 cB = mix(b == 0 ? dp_kBoisRouge : dp_kBoisTeal, dp_kBoisOr, bande);
                    eau = mix(eau, cB * mix(0.62f, 0.14f, nuit), coque);
                }
            }
            const float brumeEau = 1.f - exp(-tEau / 5400.f);
            colBaie = mix(eau, mix(horizJour, float3(0.014f, 0.036f, 0.068f), nuit), brumeEau * 0.85f);
        }
        c = mix(c, colBaie, pBaie);
    }

    // ---------------- Acte 2 : on longe la côte et le récif turquoise, puis on remonte la gorge jusqu'à la grande cascade.
    if (pIle > 0.01f && haut < 0.62f) {
        const float traj = smoothstep(0.24f, 0.56f, envol);
        const float3 oIle = mix(float3(1650.f, -1040.f, -2650.f), float3(70.f, -440.f, -160.f), traj);
        const float yawCam = mix(-0.34f, 0.0f, smoothstep(0.f, .8f, traj));
        float3 dIle = d;
        dIle.xz = dp_rot2(d.xz, yawCam);
        float t = 60.f, avantT = 60.f, teinte = 0.f, bosse = 0.f;
        bool touche = false;
        float4 ile = float4(0.f);
        // D'abord l'enveloppe des arbres, à grands pas ; puis, dedans, les arbres seuls : le sol y est pris pour une pente droite.
        for (int i = 0; i < 34; ++i) {
            const float3 q = oIle + dIle * t;
            if (q.y > 40.f || (dIle.y < 0.f && q.y < -1420.f) || t > 7600.f) break;
            ile = dp_ile(q.xz);
            const float dy = -(ile.x + 50.f * ile.z) - q.y;
            if (dy < 0.f) { touche = true; break; }
            avantT = t; t += max(dy * .78f, 12.f + t * .046f);
        }
        if (touche) {
            for (int i = 0; i < 5; ++i) { // on revient au ras de l'enveloppe : ni marches ni franges
                const float m = .5f * (avantT + t); const float3 q = oIle + dIle * m; const float4 l = dp_ile(q.xz);
                if (-(l.x + 50.f * l.z) - q.y < 0.f) t = m; else avantT = m;
            }
            ile = dp_ile((oIle + dIle * t).xz);
            const float pas = 3.f + t * .0060f, sol2 = dp_ile((oIle + dIle * (t + 60.f)).xz).x, pente = (sol2 - ile.x) / 60.f;
            if (ile.z > .05f) for (int i = 0; i < 12; ++i) {
                const float3 q = oIle + dIle * (t + pas * float(i));
                bosse = dp_arbres(q.xz, teinte);
                if (-(ile.x + pente * pas * float(i) + bosse * ile.z) - q.y < 0.f || i == 11) { t += pas * (float(i) - (i > 0 ? .5f : 0.f)); break; }
            }
            touche = ile.x > -3.f;
        }
        float3 colIle = ciel;
        const float3 brumeIle = mix(horizJour, float3(0.30f, 0.15f, 0.17f), 0.35f);
        if (touche) {
            const float3 q = oIle + dIle * t;
            const float e = max(7.f, t * .004f), casc = ile.w, coteD = ile.y; float x0 = 0.f;
            const float2 ex = float2(e, 0.f), ez = float2(0.f, e);
            const float hS = dp_ile(q.xz).x, sx = dp_ile(q.xz + ex * 3.f).x, sz = dp_ile(q.xz + ez * 3.f).x;
            bosse = dp_arbres(q.xz, teinte);
            const float bx = dp_arbres(q.xz + ex, x0), bz = dp_arbres(q.xz + ez, x0), hC = hS + bosse * ile.z;
            const float3 nI = normalize(float3((hS - sx) / 3.f + (bosse - bx) * ile.z, -e, (hS - sz) / 3.f + (bosse - bz) * ile.z));
            const float soleil = saturate(dot(nI, normalize(float3(-0.62f, -0.42f, 0.61f))) + .08f), cielI = .5f - .5f * nI.y;
            const float feuilles = tripBruit(q.xz * .16f + q.y * .09f) * .6f + tripBruit(q.xz * .39f - q.y * .21f) * .4f; // le feuillage, de près
            bosse /= 60.f;
            const float creux = smoothstep(.05f, .62f, bosse) * mix(1.f, .30f + 1.25f * feuilles, exp(-t / 1500.f)), plage = 1.f - smoothstep(10.f, 44.f, hC);
            // La jungle : vert profond dans les creux, vert tendre et or sur les têtes, un flamboyant rouge de temps en temps.
            float3 vert = mix(float3(.010f, .046f, .018f), mix(float3(.026f, .115f, .030f), float3(.085f, .150f, .026f), teinte), creux);
            vert = mix(vert, float3(.300f, .050f, .022f), step(.955f, teinte) * creux);
            const float raide = smoothstep(.52f, .80f, 1.f - cielI) * smoothstep(1200.f, 1400.f, q.z);
            const float veines = tripBruit(float2(q.x * .010f + q.z * .004f, q.y * .0045f));
            vert = mix(vert, mix(float3(.040f, .036f, .034f), float3(.120f, .092f, .070f), veines), raide * .85f);
            vert = mix(vert, float3(.340f, .260f, .160f), plage * step(coteD, 0.f) * smoothstep(-420.f, -120.f, coteD));
            colIle = vert * (float3(.42f, .40f, .62f) * cielI * mix(.35f, 1.f, creux) + float3(1.75f, 1.00f, .42f) * soleil);
            colIle += float3(.36f, .20f, .05f) * pow(saturate(1.f - saturate(-dot(nI, dIle))), 3.f) * creux * .35f;
            // La rivière turquoise, puis la cascade et ses embruns.
            const float lit = abs(q.x - dp_cours(q.z));
            const float riv = (1.f - smoothstep(48.f, 70.f, lit)) * smoothstep(1500.f, 1380.f, q.z) * smoothstep(-1500.f, -900.f, q.z);
            const float clapot = tripBruit(float2(q.x * .035f, q.z * .010f + temps * 1.3f));
            colIle = mix(colIle, mix(float3(.012f, .150f, .150f), float3(.42f, .52f, .48f), smoothstep(.62f, .86f, clapot) + smoothstep(1000.f, 1340.f, q.z) * .6f), riv);
            const float filet = tripBruit(float2(q.x * .075f, q.y * .006f - temps * 2.2f)) * .6f + tripBruit(float2(q.x * .190f, q.y * .013f - temps * 3.4f)) * .4f;
            colIle = mix(colIle, mix(float3(.16f, .24f, .30f), float3(.86f, .88f, .84f), smoothstep(.25f, .72f, filet)), casc);
            const float loin = 1.f - exp(-pow(t / 5600.f, 1.5f));
            colIle = mix(colIle, brumeIle, loin * .82f + .22f * exp(-hC / 160.f) * (1.f - loin));
            // Les embruns au pied de la chute, et leur arc-en-ciel.
            const float3 pied = float3(dp_cours(1600.f), -90.f, 1330.f) - oIle; const float surRai = dot(pied, dIle);
            const float ecartP = length((pied - dIle * surRai) * float3(.75f, 1.f, 1.f));
            const float embrun = exp(-ecartP * ecartP / (230.f * 230.f)) * smoothstep(0.f, 420.f, t - surRai + 420.f) * (.8f + .2f * tripBruit(q.xy * .012f + float2(0.f, temps)));
            colIle = mix(colIle, float3(.62f, .56f, .50f), embrun * .85f);
            const float arc = length((d.xy - float2(.03f, .10f)) * float2(1.f, 1.05f)), dansArc = (arc - .235f) / .050f;
            if (abs(dansArc) < 1.f) {
                const float3 prisme = saturate(1.f - abs(float3(dansArc) - float3(.55f, 0.f, -.55f)) * 1.7f);
                colIle += prisme * float3(.30f, .22f, .34f) * smoothstep(.36f, .46f, envol) * (1.f - smoothstep(.02f, .20f, d.y)) * .75f;
            }
        } else if (dIle.y > 0.008f) {
            // Lagons turquoise lumineux sur sable blanc + barrière de corail et son liseré d'écume.
            const float tMer = -oIle.y / max(dIle.y, 0.008f);
            if (tMer > 0.f && tMer < 14000.f) {
                const float2 qM = oIle.xz + dIle.xz * tMer;
                const float dC = max(dp_sdfCote(qM), 0.f);
                const float bancSable = 1.f - smoothstep(0.f, 520.f, dC);
                const float lagon = 1.f - smoothstep(320.f, 1280.f, dC);
                const float tCorail = tripBruit(qM * 0.0028f + float2(temps * 0.04f, 1.9f));
                const float recif = exp(-pow((dC - 980.f + (tCorail - 0.5f) * 180.f) / 72.f, 2.f));
                const float ecume = recif * (0.55f + 0.45f * sin(dC * 0.045f - temps * 1.4f));
                const float rivage = exp(-dC / 65.f) * 0.65f;
                const float3 eauFond = float3(0.008f, 0.052f, 0.118f);
                const float3 eauLag = mix(float3(0.025f, 0.36f, 0.38f), float3(0.14f, 0.52f, 0.46f), bancSable * 0.75f);
                float3 eauL = mix(eauFond, eauLag, lagon);
                eauL = mix(eauL, float3(0.02f, 0.10f, 0.13f), smoothstep(0.55f, 0.85f, tCorail) * lagon * 0.35f);
                eauL = mix(eauL, float3(0.76f, 0.82f, 0.80f), saturate(ecume * 0.88f + rivage));
                const float ride = (1.f - smoothstep(2200.f, 7500.f, tMer)) * 0.06f * sin(qM.y * 0.015f + temps * 1.1f);
                eauL += float3(0.32f, 0.18f, 0.09f) * max(ride, 0.f);
                const float brume = 1.f - exp(-pow(tMer / 7600.f, 1.5f));
                colIle = mix(eauL, horizJour, brume * 0.84f);
            }
        }
        c = mix(c, colIle, pIle);
    }

    // ---------------- Acte 3 : le lion, immense, au-dessus d'une mer de nuages. Il nous regarde venir.
    if (pLion > 0.01f && d.z > 0.20f) {
        const float2 plan = d.xz / max(d.y + .045f, .020f);
        if (haut < .03f) {
            const float2 qn = plan * .42f + float2(temps * .02f, envol * 7.f);
            const float n1 = tripNuage(qn), n2 = tripNuage(qn + float2(-.13f, .20f)), lum = saturate((n1 - n2) * 2.6f + .42f);
            float3 mer = mix(float3(.030f, .018f, .060f), float3(.150f, .060f, .085f), n1);
            mer += float3(.62f, .27f, .085f) * lum * lum * (.30f + .70f * pow(saturate(vs), 6.f)) * smoothstep(.30f, .70f, n1);
            mer = mix(mer, horizJour * 1.15f, exp(-max(d.y, 0.f) * 9.f) * .75f);
            c = mix(c, mer, pLion * smoothstep(.03f, -.015f, haut));
        }
        c += float3(.55f, .24f, .06f) * pLion * exp(-dot(d.xy - float2(-.05f, -.10f), d.xy - float2(-.05f, -.10f)) * 5.f) * .35f; // le soleil derrière lui
        const float3 centreLion = float3(-0.14f, -0.10f, 3.10f);
        const float yaw = mix(0.46f, -0.05f, smoothstep(0.54f, 0.76f, envol)) + .04f * sin(temps * .35f), leve = .06f * sin(temps * .5f);
        const float3 oc = -centreLion;
        const float b = dot(oc, d), discr = b * b - (dot(oc, oc) - 1.85f * 1.85f);
        if (discr > 0.f) {
            float t = max(-b - sqrt(discr), 0.1f), criniere = 0.f, trait = 0.f, pres = 1.f;
            const float tMax = -b + sqrt(discr);
            float2 meche = float2(0.f);
            float3 l = float3(0.f);
            bool hit = false;
            for (int i = 0; i < 38; ++i) {
                l = d * t - centreLion; l.xz = dp_rot2(l.xz, yaw); l.yz = dp_rot2(l.yz, leve);
                const float dd = dp_sdfLion(l, temps, false, criniere, trait, meche);
                pres = min(pres, dd / t);
                if (dd < 0.005f) { hit = true; break; }
                t += dd * .74f;
                if (t > tMax) break;
            }
            if (hit) {
                float x0 = 0.f, x1 = 0.f; float2 x2 = float2(0.f);
                const float e = .006f; const float2 k = float2(1.f, -1.f);
                const float3 n = normalize(k.xyy * dp_sdfLion(l + k.xyy * e, temps, true, x0, x1, x2) + k.yyx * dp_sdfLion(l + k.yyx * e, temps, true, x0, x1, x2) +
                                           k.yxy * dp_sdfLion(l + k.yxy * e, temps, true, x0, x1, x2) + k.xxx * dp_sdfLion(l + k.xxx * e, temps, true, x0, x1, x2) + float3(0.f, 0.f, -1e-5f));
                float3 vue = d; vue.xz = dp_rot2(vue.xz, yaw); vue.yz = dp_rot2(vue.yz, leve);
                const float face = saturate(dot(n, normalize(float3(-.66f, -.38f, -.65f)))), bord = pow(1.f - saturate(-dot(n, vue)), 3.f), dessus = .5f - .5f * n.y;
                const float derriere = saturate(dot(n, normalize(float3(-.70f, -.45f, .55f))) + .25f);
                const float creux = saturate(.35f + dp_sdfLion(l + n * .10f, temps, false, x0, x1, x2) * 8.f);
                float3 mat;
                if (criniere > .5f) {
                    // Une mèche : torsades sombres, pointes dorées par le soleil, et des perles rouge, or, vert.
                    const float a = dp_h1(meche.x * 5.3f + 1.f), torsade = .5f + .5f * sin(meche.y * 46.f + meche.x * 5.f + l.z * 22.f);
                    mat = mix(float3(.022f, .013f, .010f), mix(float3(.105f, .068f, .046f), float3(.225f, .150f, .092f), a), .30f + .70f * torsade);
                    mat = mix(mat, float3(.460f, .335f, .190f), smoothstep(1.4f, 2.6f, meche.y) * .8f);
                    const float rangP = meche.y * 1.35f + a * 3.f, danP = fract(rangP), perle = step(.42f, a) * step(1.25f, meche.y) * (1.f - smoothstep(.085f, .100f, abs(danP - .5f)));
                    const float tour = fract(floor(rangP) * .3333f + a * 2.f);
                    mat = mix(mat, tour < .34f ? float3(.360f, .105f, .060f) : tour < .67f ? float3(.520f, .270f, .018f) : float3(.016f, .180f, .036f), perle);
                } else {
                    // Le pelage : or roux, plus clair sous les yeux et au menton, sombre à la truffe et aux paupières.
                    const float poil = tripBruit(float2(l.x * 46.f, l.y * 19.f + l.z * 14.f));
                    mat = mix(float3(.215f, .146f, .094f), float3(.345f, .236f, .150f), poil);
                    const float clair = saturate(smoothstep(.20f, .34f, l.y) * smoothstep(-.42f, -.56f, l.z) + smoothstep(.08f, .03f, length(float2(abs(l.x) - .20f, (l.y - .02f) * 1.6f))) * .55f);
                    mat = mix(mat, float3(.430f, .345f, .290f), clair * .75f);
                    mat = mix(mat, float3(.018f, .008f, .008f), trait);
                    const float2 oeil = float2(abs(l.x) - .200f, l.y + .080f); const float ro = length(oeil);
                    if (ro < .098f && l.z < -.36f && l.z > -.52f) {
                        const float pupille = 1.f - smoothstep(.018f, .025f, length(oeil - float2(0.f, .012f)));
                        const float3 cOeil = mix(float3(.46f, .30f, .015f), float3(.90f, .66f, .06f), smoothstep(.015f, .055f, ro)) * (1.f - .96f * pupille) * (1.f - .8f * smoothstep(.060f, .080f, ro));
                        const float reflet = 1.f - smoothstep(.007f, .013f, length(l.xy - float2(l.x < 0.f ? -.214f : .186f, -.076f)));
                        // Les paupières tombent à mi-pupille, et se ferment lentement de temps en temps.
                        const float cligne = smoothstep(.93f, 1.f, sin(temps * .55f)) * .085f;
                        const float bordP = l.y + .084f - cligne + .9f * oeil.x * oeil.x / .078f * (l.x < 0.f ? 1.f : 1.f), ouvert = smoothstep(-.003f, .003f, bordP);
                        const float3 paupiere = mix(float3(.150f, .098f, .066f), float3(.012f, .007f, .006f), smoothstep(-.016f, -.005f, bordP));
                        mat = mix(paupiere, cOeil * 1.1f + float3(1.2f, 1.f, .8f) * reflet, ouvert);
                    }
                }
                float3 lionCol = mat * (float3(.30f, .21f, .30f) * (.35f + .65f * dessus) * creux + float3(1.95f, 1.62f, .85f) * face * creux + float3(1.8f, 1.35f, .50f) * derriere * .5f);
                lionCol += float3(1.05f, .72f, .18f) * bord * derriere * (criniere > .5f ? .85f : .50f);
                const float nuage = smoothstep(.56f, 1.02f, l.y + .30f * (tripNuage(float2(l.x * 1.9f + temps * .05f, l.y * 2.3f)) - .5f)); // il sort des nuages
                c = mix(c, lionCol, pLion * (1.f - nuage));
            } else c = mix(c, float3(.72f, .34f, .09f), pLion * .30f * (1.f - smoothstep(0.f, .012f, pres)) * smoothstep(.25f, -.2f, d.y));
        }
    }

    if (vapeurChute > .002f) {
        const float n = tripNuage(d.xy * float2(2.6f, 2.0f) + float2(temps * .05f, temps * .22f));
        c = mix(c, mix(float3(.150f, .075f, .078f), float3(.560f, .345f, .215f), smoothstep(.20f, .80f, n)), smoothstep(0.f, 1.f, vapeurChute * 1.8f - (1.f - n) * .8f));
    }
    return c;
}
