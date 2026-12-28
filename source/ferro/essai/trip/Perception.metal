// Perception.metal : transformation plein écran de la perception selon le produit consommé.
// Ajouté en dernier à la source de nuanceurJeu (après Voile.metal).
// Entrées : voileSommet (Voile.metal), pc_historique (demi-taille), perceptionImage (pleine taille).
// Produits (poids dans pc_U) : 0 herbe, 1 buvard, 2 champignons, 3 neon, 4 datura.

struct pc_U {
    float force, neuf, confort, dt;
    float4 poids0;        // x herbe, y buvard, z champignons, w neon
    float4 poids1;        // x datura, y battementCoeur (0..1), z niveauLisse (0..5), w majHist
    float4 echoAge;       // xyz : âges des 3 échos dub (0..2 s, négatif : inactif) ; w : phaseCoeur (0..1)
    float4 trailUV[8];    // xy : position écran d'une ancienne bille ; z : rayon en hauteurs d'image (<=0 inactif) ; w : âge (s)
    float4 chocUV[4];     // xy : point projeté ; z : âge (s, <0 inactif) ; w : sorte (1 tour, 2 rideau, 3 front)
    float4 delires;       // lequel des trois délires : x herbe, y buvard, z champignons, w neon
    float4 extra;         // x datura ; ce qu'on a ramassé, 0..1 : y disco, z arc-en-ciel, w coton
};

static float pc_forceNiveau(float n) {
    if (n <= 0.f) return 0.f;
    if (n < 1.f) return 0.25f * n;
    if (n < 2.f) return mix(0.25f, 0.50f, n - 1.f);
    if (n < 3.f) return mix(0.50f, 0.80f, n - 2.f);
    if (n < 4.f) return mix(0.80f, 1.00f, n - 3.f);
    return 1.f;
}

static float pc_libreCadre(TripVue v, constant TripU& t) {
    if (v.regard.z <= 0.05f || t.vitre.w <= 1.f) return 1.f;
    const float2 pv = abs(v.oeil.xy + v.regard.xy * ((t.vitre.z - v.oeil.z) / v.regard.z) - t.vitre.xy);
    const float cadre = abs(max(pv.x, pv.y) - t.vitre.w + 3.5f);
    return smoothstep(8.f, 32.f, cadre);
}

static float pc_retenueCentre(float2 uv) {
    const float2 q = abs(uv - 0.5f);
    const float b = max(q.x, q.y);
    const float r = length(q * 2.f);
    return mix(0.5f, 1.f, smoothstep(0.167f, 0.31f, max(b, 0.5f * r)));
}

static float3 pc_boite(float3 oeil, float3 regard, float2 demi, thread int& face) {
    const float2 s = select(float2(-1.f), float2(1.f), regard.xy >= 0.f);
    const float2 rs = select(regard.xy, s * 1e-5f, abs(regard.xy) < 1e-5f);
    const float2 d = (s * demi - oeil.xy) / rs;
    const float dist = clamp(min(d.x, d.y), 0.f, 8600.f);
    face = (d.x < d.y) ? (rs.x > 0.f ? 1 : 0) : (rs.y > 0.f ? 2 : 3);
    return oeil + regard * dist;
}

static float pc_bordCouloir(float3 pos) { return pos.x - pos.y; }

static float2 pc_plierUV(float2 uv) {
    const float2 m = fract(uv * 0.5f) * 2.f;
    return select(m, 2.f - m, m > 1.f);
}

static float3 pc_arcEnCiel(float h) {
    return 0.5f + 0.5f * cos(6.2831853f * (h + float3(0.f, 0.33f, 0.67f)));
}

static float3 pc_paletteNeon(float h) {
    const float3 c0 = float3(0.05f, 0.96f, 0.88f); // turquoise
    const float3 c1 = float3(0.95f, 0.14f, 0.78f); // magenta
    const float3 c2 = float3(1.00f, 0.76f, 0.18f); // or
    const float3 c3 = float3(0.36f, 0.08f, 0.88f); // violet profond
    const float x = fract(h) * 4.f;
    if (x < 1.f) return mix(c0, c1, x);
    if (x < 2.f) return mix(c1, c2, x - 1.f);
    if (x < 3.f) return mix(c2, c3, x - 2.f);
    return mix(c3, c0, x - 3.f);
}

// Fils continus et ramifiés : les lignes de niveau d'un bruit, d'épaisseur constante à l'écran.
static float pc_fils(float2 p, float epais) {
    const float a = tripNuage(p), b = tripNuage(p * 2.3f + 11.7f + 0.8f * a);
    const float da = (a - 0.5f) / (epais * fwidth(a) + 0.004f), db = (b - 0.5f) / (0.7f * epais * fwidth(b) + 0.004f);
    return exp(-da * da) + 0.6f * exp(-db * db);
}

static float2 pc_tourne(float2 p, float a) {
    const float c = cos(a), s = sin(a);
    return float2(c * p.x - s * p.y, s * p.x + c * p.y);
}

static float2 pc_secteursMiroir(float2 p, float n, float rot) {
    const float r = length(p);
    float a = atan2(p.y, p.x) + rot;
    const float seg = 6.2831853f / n;
    a = fract(a / seg) * seg;
    a = abs(a - 0.5f * seg);
    return float2(cos(a), sin(a)) * r;
}

// Garde-fou doux contre les rouges vifs en grande surface.
static float3 pc_limiteRouge(float3 c, float seuil) {
    const float exces = max(0.f, c.r - seuil * (c.r + c.g + c.b));
    c.gb += exces * 0.9f;
    return c;
}

// Un insecte vu de dessus. q : en demi-longueurs, la tête vers +y ; rend la distance, et le reflet de la carapace.
static float pc_brin(float2 p, float2 a, float2 b) { const float2 v = p - a, w = b - a; return length(v - w * saturate(dot(v, w) / dot(w, w))); }
static float pc_insecte(float2 q, float t, thread float& lustre) {
    const float2 a = (q - float2(0.f, -0.32f)) * float2(1.75f, 1.f), c = (q - float2(0.f, 0.42f)) * float2(1.55f, 1.6f), m = float2(abs(q.x), q.y);
    float d = min(min((length(a) - 0.66f) * 0.62f, (length(c) - 0.42f) * 0.66f), length((q - float2(0.f, 0.80f)) * float2(1.f, 1.2f)) - 0.17f);
    lustre = exp(-dot(q - float2(-0.14f, 0.02f), (q - float2(-0.14f, 0.02f)) * float2(60.f, 9.f))) + 0.5f * exp(-dot(q - float2(-0.10f, 0.50f), q - float2(-0.10f, 0.50f)) * 90.f) - 0.35f * (1.f - smoothstep(0.f, 0.03f, abs(q.x))) * step(q.y, 0.2f);
    for (int i = 0; i < 4; ++i) {
        const float k = float(i), pas = 0.13f * sin(t * 9.f + k * 2.2f + (q.x < 0.f ? 3.14159f : 0.f));
        const float2 hanche = float2(0.20f, 0.56f - 0.20f * k), genou = float2(0.78f - 0.05f * k, 0.98f - 0.52f * k + pas), pied = float2(1.32f - 0.06f * k, 0.80f - 0.72f * k + pas * 1.7f);
        d = min(d, min(pc_brin(m, hanche, genou) - 0.045f, pc_brin(m, genou, pied) - 0.026f));
    }
    lustre = saturate(lustre); return min(d, pc_brin(m, float2(0.06f, 0.92f), float2(0.36f + 0.06f * sin(t * 5.f), 1.62f)) - 0.018f);
}

// ── Les délires ─────────────────────────────────────────────────────────────
// Chaque produit en a trois : celui du dessus (0) et deux autres, un par trip (trip::Etat::delire).
// La boule et la vitre restent nettes partout ; rien ne clignote.
constexpr sampler pc_lin(filter::linear, address::clamp_to_edge);
struct pc_Vue { float2 uv, q, e, taille; float format, r, th, f, bord, teinte, niveau, mesure, coeur; float3 pos, intact; }; // teinte : comme bord, mais jusqu'au ras du cadre de la vitre

// L'image prise ailleurs : ni la vitre du joueur ni la boule ne s'y voient une seconde fois.
static float3 pc_ailleurs(thread const pc_Vue& k, float2 uv, constant Camera& c, constant TripU& t, texture2d<float> scene) {
    const float2 w = pc_plierUV(uv);
    const TripVue v = voileVue(w, k.taille, c, t);
    const float propre = pc_libreCadre(v, t) * tripDegage(v.oeil, v.regard, t);
    return mix(k.intact, scene.sample(pc_lin, w).rgb, propre * propre);
}
static float pc_rasCadre(TripVue v, constant TripU& t) {
    if (v.regard.z <= 0.05f || t.vitre.w <= 1.f) return 1.f;
    const float2 p = abs(v.oeil.xy + v.regard.xy * ((t.vitre.z - v.oeil.z) / v.regard.z) - t.vitre.xy);
    return smoothstep(4.5f, 10.f, abs(max(p.x, p.y) - t.vitre.w + 3.5f));
}
static float2 pc_versUV(float2 e, float format) { return 0.5f + 0.5f * e / float2(format, 1.f); }
static float pc_hasard(float2 p) { return fract(sin(dot(p, float2(12.9898f, 78.233f))) * 43758.5453f); }
static float pc_ton(texture2d<float> scene, float2 uv) { return log2(0.035f + tripLum(scene.sample(pc_lin, clamp(uv, 0.f, 1.f)).rgb)); }
static float pc_cercle(float d, float e, float aa) { return 1.f - smoothstep(e, e + aa * 1.5f, abs(d)); }
static float3 pc_vif(float3 c, float s) { const float l = tripLum(c); return max(float3(l) + (c - l) * s, 0.f); }

// Herbe 1, le fou rire : tout tremble comme un flan, les lignes sourient, les pommettes remontent.
static float3 pc_rire(thread const pc_Vue& k, constant Camera& c, constant TripU& t, constant pc_U& u, texture2d<float> scene, texture2d<float> hist) {
    float gelee = 0.f;
    for (int i = 0; i < 3; ++i) { const float a = u.echoAge[i]; if (a >= 0.f) gelee += exp(-1.9f * a) * sin(a * 11.f) * smoothstep(0.f, 0.10f, a); }
    const float2 q = k.q;
    const float flan = sin(q.y * 6.f + k.th * 1.9f) * 0.012f + sin(q.x * 5.f - k.th * 1.6f) * 0.008f;
    const float sourire = q.x * q.x * (0.62f + 0.30f * sin(k.th * 0.5f));
    const float2 d = float2((-0.040f * gelee * q.x + flan) , (0.046f * gelee * q.y + 0.085f * (sourire - 0.24f))) * k.f;
    float3 col = pc_ailleurs(k, k.uv + d, c, t, scene);
    const float3 flou = hist.sample(pc_lin, k.uv).rgb;
    col = pc_vif(col + flou * float3(0.30f, 0.22f, 0.14f) * k.f, 1.f + 0.55f * k.f) * mix(float3(1.f), float3(1.12f, 1.00f, 0.80f), 0.6f * k.f);
    // Les éclats de rire : des traits jaunes qui partent du bord à chaque secousse, comme dans une bande dessinée.
    const float ang = atan2(k.e.y, k.e.x) * 5.4112680f; // 34 rayons
    const float rayon = abs(fract(ang) - 0.5f), h = pc_hasard(float2(floor(ang), 3.f));
    for (int i = 0; i < 3; ++i) {
        const float a = u.echoAge[i]; if (a < 0.f || a > 1.1f) continue;
        const float p = k.r - (0.74f + 0.10f * h + 0.42f * a), L = 0.16f + 0.10f * h;
        const float large = 0.34f * saturate(p / L), trait = (1.f - smoothstep(large - 0.05f, large, rayon)) * step(0.f, p) * (1.f - smoothstep(L - 0.03f, L, p)), cerne = (1.f - smoothstep(large + 0.03f, large + 0.08f, rayon)) * step(-0.012f, p) * (1.f - smoothstep(L, L + 0.03f, p));
        const float env = smoothstep(0.f, 0.12f, a) * (1.f - smoothstep(0.55f, 1.1f, a));
        col = mix(col, float3(0.05f, 0.02f, 0.01f), cerne * env * 0.70f * k.teinte); col = mix(col, mix(float3(1.10f, 0.52f, 0.10f), float3(1.10f, 0.92f, 0.30f), saturate(p / L)), trait * env * 0.95f * k.teinte);
    }
    // Les pommettes : quand on rit, les joues montent dans le champ.
    const float xj = (abs(q.x) - 0.62f) / 0.38f, haut = 1.05f - (0.30f + 0.09f * gelee + 0.03f * sin(k.th * 0.9f)) * exp(-xj * xj), pj = q.y - haut;
    const float joue = smoothstep(-0.07f, 0.07f, pj), rond = exp(-xj * xj * 2.2f);
    const float3 peau = mix(float3(0.34f, 0.125f, 0.075f), float3(0.86f, 0.36f, 0.26f), rond * smoothstep(-0.02f, 0.20f, pj)) * (0.45f + 0.75f * saturate(1.6f * tripLum(flou)));
    return mix(col, peau, joue * 0.94f * k.teinte);
}

// Herbe 2, le coton : de grands ronds de fumée s'ouvrent à chaque contretemps, le pourtour se feutre.
static float3 pc_coton(thread const pc_Vue& k, constant Camera& c, constant TripU& t, constant pc_U& u, texture2d<float> scene, texture2d<float> hist) {
    const float2 q = k.q;
    const float n = tripNuage(k.e * 1.9f + float2(k.th * 0.05f, k.th * 0.12f)), n2 = tripNuage(k.e * 4.6f + n * 2.f - float2(0.f, k.th * 0.18f));
    const float3 flou = hist.sample(pc_lin, clamp(k.uv + (float2(n, n2) - 0.5f) * 0.030f * k.f, 0.f, 1.f)).rgb;
    float3 col = mix(k.intact, flou, 0.85f * k.f * smoothstep(0.22f, 0.85f, k.r));
    col = mix(col, col * float3(1.05f, 1.00f, 0.86f) + float3(0.030f, 0.028f, 0.020f), 0.7f * k.f);
    for (int i = 0; i < 3; ++i) {
        const float a = u.echoAge[i]; if (a < 0.f || a > 2.05f) continue;
        const float av = a / 2.05f, fi = float(i);
        const float2 dv = k.e - float2(0.14f * sin(fi * 2.4f + 1.f), 0.16f - 0.26f * av);
        const float ro = length(dv), an = atan2(dv.y, dv.x);
        const float R = (0.14f + 1.15f * av) * (1.f + 0.06f * sin(an * 3.f + k.th * 0.8f + fi) + 0.16f * (n - 0.5f)), E = 0.045f + 0.115f * av;
        const float x = (ro - R) / E, dens = exp(-x * x) * (0.42f + 0.95f * n2);
        const float clair = saturate(0.5f - 0.42f * dv.y / max(ro, 0.05f) + 0.22f * x);
        const float env = smoothstep(0.f, 0.22f, a) * pow(1.f - av, 0.9f);
        col = mix(col, mix(float3(0.13f, 0.12f, 0.14f), float3(0.92f, 0.86f, 0.70f), clair) * (0.55f + 0.5f * n), saturate(dens * env * 1.05f) * k.bord);
    }
    // La nappe du bas, épaisse, qui monte et se déchire.
    const float nappe = smoothstep(0.30f, 1.15f, q.y + 0.75f * (n - 0.5f) + 0.12f * sin(q.x * 3.f + k.th * 0.3f));
    col = mix(col, mix(float3(0.14f, 0.13f, 0.12f), float3(0.66f, 0.60f, 0.44f), n2), nappe * 0.80f * k.bord);
    const float haut = 1.f - smoothstep(0.02f, 0.26f, k.uv.y - 0.05f - 0.04f * sin(k.th * 0.6f) - 0.32f * (k.uv.x - 0.5f) * (k.uv.x - 0.5f));
    return mix(col, col * 0.22f + float3(0.05f, 0.022f, 0.012f), haut * 0.85f * k.bord);
}

// Buvard 1, les miroirs : une ruche de glaces pousse depuis le bord ; chacune rend le lieu retourné, dans sa couleur.
static float3 pc_miroirs(thread const pc_Vue& k, constant Camera& c, constant TripU& t, texture2d<float> scene, texture2d<float> hist) {
    const float2 onde = float2(sin(k.q.y * 5.f + k.th * 0.8f), sin(k.q.x * 6.f - k.th * 0.7f)) * 0.012f * k.f;
    float3 col = pc_vif(pc_ailleurs(k, k.uv + onde, c, t, scene), 1.f + 0.6f * k.f);
    const float taille = 0.44f;
    // La ruche tourne et glisse ; sa trouée reste au milieu de l'écran : c'est là qu'on joue.
    const float penche = 0.16f * sin(k.th * 0.15f); const float2 glisse = float2(0.f, k.th * 0.05f);
    const float2 P = pc_tourne(k.e, penche) / taille + glisse, rH = float2(1.f, 1.7320508f), h = rH * 0.5f;
    const float2 a = P - rH * floor(P / rH) - h, b = (P - h) - rH * floor((P - h) / rH) - h;
    const float2 g = dot(a, a) < dot(b, b) ? a : b, id = round((P - g) * float2(2.f, 1.1547005f));
    const float h1 = pc_hasard(id), h2 = pc_hasard(id + 7.3f), dist = max(abs(g.x), dot(abs(g), float2(0.5f, 0.8660254f)));
    const float loin = length(pc_tourne(P - g - glisse, -penche) * taille / float2(k.format * 1.02f, 0.96f));
    const float part = smoothstep(0.8f, 4.f, k.niveau), pose = smoothstep(-0.05f, 0.10f, loin - mix(1.05f, 0.64f, part) - 0.10f * (h2 - 0.5f));
    if (pose > 0.003f) {
        const float2 m = pc_secteursMiroir(g, 6.f, (h1 > 0.5f ? 0.16f : -0.16f) * k.th + h1 * 6.28f);
        const float ou = h1 * 6.2831853f + 0.10f * k.th * (h2 - 0.5f);
        const float3 vu = pc_ailleurs(k, pc_versUV(float2(cos(ou) * k.format * 0.72f, sin(ou)) * (0.42f + 0.30f * h2) + m * 0.95f, k.format), c, t, scene);
        const float3 irise = pc_arcEnCiel(h1 + k.r * 0.35f - k.th * 0.05f);
        float3 glace = pc_vif(mix(vu, tripLum(vu) * irise * 2.1f, 0.50f), 1.35f);
        glace *= 1.f + 0.75f * dot(normalize(g + 1e-4f), float2(-0.55f, -0.83f)) * smoothstep(0.30f, 0.46f, dist);
        glace = mix(glace, irise * 0.95f, 0.85f * smoothstep(0.445f, 0.480f, dist));
        glace += irise * 0.07f;
        col = mix(col, glace, pose * k.bord);
    }
    return col;
}

// Buvard 2, le dessin vivant : des couleurs à plat, de l'encre, une trame de points ; le trait respire.
static float3 pc_dessin(thread const pc_Vue& k, constant Camera& c, constant TripU& t, texture2d<float> scene, texture2d<float> hist) {
    const float2 px = 1.f / k.taille;
    const float2 bouge = (float2(tripNuage(k.e * 5.f + k.th * 0.9f), tripNuage(k.e * 5.f + 31.f - k.th * 0.9f)) - 0.5f) * 0.016f * k.f;
    const float2 w = k.uv + bouge, o = px * max(1.f, k.taille.y / 720.f) * 1.7f;
    const float3 net = pc_ailleurs(k, w, c, t, scene), doux = mix(net, hist.sample(pc_lin, clamp(w, 0.f, 1.f)).rgb, 0.60f);
    const float bordX = pc_ton(scene, w + float2(o.x, 0.f)) - pc_ton(scene, w - float2(o.x, 0.f)), bordY = pc_ton(scene, w + float2(0.f, o.y)) - pc_ton(scene, w - float2(0.f, o.y));
    const float contour = smoothstep(0.42f, 1.05f, length(float2(bordX, bordY)));
    const float l = tripLum(doux), g = sqrt(saturate(1.30f * l / (l + 0.30f)));
    const float x = g * 4.f, bande = (floor(x) + smoothstep(0.44f, 0.56f, fract(x))) * 0.25f;
    // Les teintes tournent lentement, une par bande : l'affiche acide.
    float3 teinte = doux / max(l, 1e-3f); teinte = max(1.f + (teinte - 1.f) * 1.9f, 0.f);
    const float3 acide = pc_arcEnCiel(0.62f - 0.70f * bande + k.th * 0.021f + 0.10f * k.r);
    teinte = mix(teinte, acide * 1.7f, 0.46f);
    float3 plat = teinte * (0.045f + 0.62f * bande * bande);
    const float2 tr = pc_tourne(k.e, 0.785f) * 52.f; const float point = length(fract(tr) - 0.5f), gros = 0.50f * saturate(1.06f - 1.25f * g);
    plat = mix(plat, plat * float3(0.16f, 0.22f, 0.62f), 0.70f * (1.f - smoothstep(gros - 0.09f, gros + 0.09f, point)));
    plat = mix(plat, float3(0.010f, 0.007f, 0.026f), 0.96f * contour);
    return mix(k.intact, plat, saturate(1.30f * k.teinte * mix(0.62f, 1.f, smoothstep(0.10f, 0.45f, k.r))));
}

// Champignons 1, trop grand, trop petit : le couloir avale, on grandit, on rapetisse sous des herbes immenses.
static float3 pc_tailles(thread const pc_Vue& k, constant Camera& c, constant TripU& t, texture2d<float> scene, texture2d<float> hist) {
    const float a = sin(k.th * 0.62f), zc = (k.pos.z + t.chemin) * 0.0046f - k.th * 1.25f, gorge = sin(zc);
    const float2 q = k.q, dir = q / max(k.r, 1e-3f);
    const float loin = 1.f - smoothstep(2200.f, 5200.f, k.pos.z);
    const float2 d = q * float2(-0.17f, 0.17f) * a * smoothstep(0.1f, 0.9f, k.r) + dir * (0.085f * gorge * loin * smoothstep(0.12f, 0.80f, k.r) - 0.10f * a * k.r * k.r);
    float3 col = pc_ailleurs(k, k.uv + 0.5f * d * k.f, c, t, scene);
    col *= 1.f + 0.42f * cos(zc) * k.f * loin;
    const float petit = saturate(-a * 1.3f);
    const float maquette = petit * smoothstep(0.30f, 0.80f, abs(q.y)) * k.bord;
    col = mix(col, pc_vif(hist.sample(pc_lin, k.uv).rgb, 1.5f) * 1.12f, 0.90f * maquette);
    col = pc_vif(col, 1.f + 0.30f * k.f) * mix(float3(1.f), float3(1.05f, 1.05f, 0.88f), 0.5f * k.f);
    // Les herbes, floues et traversées de lumière, qui montent quand il devient minuscule.
    if (petit > 0.01f && abs(q.x) > 0.28f) {
        float ombre = 0.f, jour = 0.f;
        for (int i = 0; i < 9; ++i) {
            const float h = pc_hasard(float2(float(i), 1.f)), h2 = pc_hasard(float2(float(i), 5.f)), cote = i & 1 ? 1.f : -1.f;
            const float haut = (0.70f + 0.95f * h) * smoothstep(0.05f + 0.35f * h2, 0.75f + 0.25f * h2, petit), y = (1.06f - q.y) / max(haut, 0.02f);
            if (y < 0.f || y > 1.f) continue;
            const float pied = cote * (0.52f + 0.60f * h2), courbe = pied - cote * (0.30f * h + 0.05f * sin(k.th * 0.8f + h * 9.f)) * y * y;
            const float l = (0.030f + 0.035f * h) * (1.f - y * y * 0.96f), x = (q.x - courbe) / max(l, 0.004f), m = 1.f - smoothstep(0.55f, 1.30f, abs(x));
            if (m > ombre) { ombre = m; jour = (0.35f + 0.65f * y) * (0.75f + 0.45f * x * cote) * (1.f - 0.45f * exp(-x * x * 30.f)); }
        }
        col = mix(col, float3(0.24f, 0.46f, 0.10f) * jour, ombre * 0.95f * k.bord);
    }
    return col;
}

// Champignons 2, des visages partout : ils dorment dans les parois, ouvrent les yeux quand la boule passe et la suivent.
static float3 pc_visages(thread const pc_Vue& k, int face, float3 oeil, constant Camera& c, constant TripU& t, texture2d<float> scene, texture2d<float> hist) {
    const float2 onde = float2(sin(k.q.y * 4.f + k.th * 0.7f), sin(k.q.x * 5.f - k.th * 0.6f)) * 0.010f * k.f;
    float3 col = pc_vif(pc_ailleurs(k, k.uv + onde, c, t, scene), 1.f + 0.25f * k.f);
    const float loin = k.pos.z - oeil.z, vu = smoothstep(120.f, 330.f, loin) * (1.f - smoothstep(3000.f, 4600.f, loin));
    if (vu < 0.01f) return col;
    const bool mur = face < 2; const float L = mur ? 700.f : 860.f, zz = (k.pos.z + t.chemin) / L + float(face) * 0.37f, ci = floor(zz);
    const float h = pc_hasard(float2(ci, float(face) + 2.f)), h2 = pc_hasard(float2(ci, float(face) + 9.f)), h3 = pc_hasard(float2(ci, float(face) + 17.f));
    const float taille = mix(205.f, 265.f, h2) * (1.f + 0.035f * sin(k.th * 0.9f + h * 20.f)), sens = face == 1 ? -1.f : 1.f;
    // Sur les murs, le visage se tient droit ; au sol et au plafond, il nous regarde venir.
    const float2 plan = mur ? float2((fract(zz) - 0.5f) * L * sens, k.pos.y) : float2(k.pos.x, -(fract(zz) - 0.5f) * L);
    const float2 centre = mur ? float2(40.f * (h2 - 0.5f), 30.f * (h3 - 0.5f)) : float2(330.f * (h2 - 0.5f), 0.f);
    const float2 m = (plan - centre) / taille; if (max(abs(m.x), abs(m.y)) > 1.35f) return col;
    const float zv = k.pos.z - (fract(zz) - 0.5f) * L, pres = t.boule.w > 0.f ? exp(-pow((t.boule.z - zv) / 620.f, 2.f)) : 0.f;
    const float veille = saturate(smoothstep(0.10f, 0.75f, pres) + 0.55f * smoothstep(0.35f, 0.9f, sin(k.th * 0.33f + h * 40.f))) * (0.25f + 0.75f * smoothstep(1.f, 2.4f, k.niveau));
    const float2 vers = mur ? float2(clamp((t.boule.z - zv) * sens / 700.f, -1.f, 1.f), clamp((t.boule.y - centre.y) / 300.f, -1.f, 1.f)) : float2(clamp((t.boule.x - centre.x) / 400.f, -1.f, 1.f), clamp((zv - t.boule.z) / 700.f, -1.f, 1.f));
    // Le modelé : pommettes, arcades, nez, bouche, taillés dans la matière du lieu.
    const float2 am = float2(abs(m.x), m.y); float relief = 0.f;
    relief += 0.55f * exp(-dot(am - float2(0.52f, 0.20f), (am - float2(0.52f, 0.20f)) * float2(9.f, 12.f)));
    relief -= 0.90f * exp(-dot(am - float2(0.42f, -0.20f), (am - float2(0.42f, -0.20f)) * float2(8.f, 16.f)));
    relief += 0.60f * exp(-dot(am - float2(0.42f, -0.52f), (am - float2(0.42f, -0.52f)) * float2(7.f, 42.f)));
    relief += 0.55f * exp(-pow(m.x / 0.085f, 2.f)) * smoothstep(-0.42f, 0.02f, m.y) * (1.f - smoothstep(0.10f, 0.20f, m.y));
    relief -= 0.60f * exp(-dot(am - float2(0.13f, 0.20f), (am - float2(0.13f, 0.20f)) * float2(160.f, 260.f)));
    const float tour = length(m * float2(1.f, 0.82f)); relief -= 0.55f * exp(-pow((tour - 1.f) / 0.10f, 2.f));
    const float my = 0.50f + (h3 > 0.5f ? -0.16f : 0.14f) * m.x * m.x * 4.f * 0.5f, ouvre = 0.025f + 0.11f * veille * (0.5f + 0.5f * sin(k.th * 0.7f + h * 11.f));
    const float bouche = (1.f - smoothstep(0.f, 0.030f, abs(m.y - my) - ouvre * max(0.f, 1.f - pow(m.x / 0.40f, 2.f)))) * (1.f - smoothstep(0.38f, 0.42f, abs(m.x)));
    const float dedans = (1.f - smoothstep(1.02f, 1.25f, tour)) * vu * k.bord;
    const float3 matiere = hist.sample(pc_lin, k.uv).rgb; // la peau garde la couleur du lieu, sans ses motifs
    float3 vis = mix(col, matiere * 0.8f + (face == 3 ? float3(0.020f, 0.070f, 0.065f) : face == 2 ? float3(0.035f, 0.075f, 0.018f) : float3(0.110f, 0.055f, 0.022f)), 0.72f);
    vis = vis * max(0.05f, 1.f + 1.25f * relief) + float3(0.075f, 0.090f, 0.040f) * max(relief, 0.f);
    vis *= 0.86f + 0.28f * tripNuage(m * float2(9.f, 3.f) + h * 9.f);
    vis = mix(vis, float3(0.010f, 0.012f, 0.008f), 0.92f * bouche);
    // Les yeux.
    const float2 eo = float2(am.x - 0.42f, m.y + 0.20f), oe = float2(m.x > 0.f ? eo.x : -eo.x, eo.y); const float fente = 0.155f * veille * (1.f - pow(eo.x / 0.27f, 2.f)) - abs(eo.y);
    const float blanc = smoothstep(0.f, 0.022f, fente) * step(abs(eo.x), 0.27f);
    const float di = length(oe - vers * float2(0.095f, 0.055f));
    float3 globe = float3(0.80f, 0.86f, 0.58f) * (0.62f - 0.9f * abs(eo.x));
    globe = mix(globe, mix(float3(0.95f, 0.52f, 0.10f), float3(0.10f, 0.80f, 0.62f), step(0.5f, h2)) * (0.55f + 2.2f * di), 1.f - smoothstep(0.110f, 0.125f, di));
    globe *= smoothstep(0.045f, 0.060f, di); globe += 0.9f * (1.f - smoothstep(0.014f, 0.026f, length(oe - vers * float2(0.095f, 0.055f) + float2(0.035f, 0.040f))));
    vis = mix(vis, globe, blanc);
    vis *= 1.f - 0.75f * (1.f - blanc) * exp(-pow(abs(eo.y - 0.155f * veille * (1.f - pow(eo.x / 0.27f, 2.f)) * -1.f) / 0.030f, 2.f)) * step(abs(eo.x), 0.29f);
    return mix(col, vis, dedans);
}

// Neon 1, l'image dans l'image : il tombe dans sa propre vue, qui se répète en spirale.
static float3 pc_droste(thread const pc_Vue& k, constant Camera& c, constant TripU& t, texture2d<float> scene, texture2d<float> hist) {
    const float2 el = float2(1.30f, 1.f); const float2 p = k.e / el; const float rr = max(length(p), 1e-3f), a = atan2(p.y, p.x), S = 1.02f;
    const float l = (log(rr) + S * a / 6.2831853f - k.th * 0.17f) / S, fr = fract(l);
    const float2 es = float2(cos(a), sin(a)) * exp(fr * S - 1.00f) * el;
    float3 vu = pc_vif(pc_ailleurs(k, pc_versUV(es, k.format), c, t, scene), 1.45f);
    const float3 neon = pc_paletteNeon(l + 0.10f);
    vu = mix(vu, tripLum(vu) * neon * 2.4f, 0.30f + 0.18f * sin(6.2831853f * l));
    vu *= 0.62f + 0.75f * smoothstep(0.f, 0.55f, fr);
    const float arete = min(fr, 1.f - fr) * S, fil = exp(-pow(arete / 0.030f, 2.f)) + 0.35f * exp(-pow((arete - 0.075f) / 0.012f, 2.f));
    vu += neon * fil * 1.05f;
    const float3 base = pc_vif(k.intact, 1.f + 0.35f * k.f);
    return mix(base, vu, smoothstep(0.32f, 0.60f, length(k.q * float2(0.86f, 1.02f)) + 0.14f * (smoothstep(1.f, 3.5f, k.niveau) - 1.f)) * k.bord);
}

// Neon 2, la machine : des rouages de lumière avancent vers nous ; chaque roue tient un morceau du lieu.
static float3 pc_machine(thread const pc_Vue& k, constant Camera& c, constant TripU& t, texture2d<float> scene, texture2d<float> hist) {
    const float3 base = pc_vif(k.intact, 1.f + 0.35f * k.f);
    const float dehors = smoothstep(0.36f, 0.62f, length(k.q * float2(0.86f, 1.02f)) + 0.16f * (smoothstep(1.f, 3.5f, k.niveau) - 1.f)) * k.bord;
    if (dehors < 0.003f) return base;
    const float N = 12.f, K = N / 6.2831853f; const float2 p = k.e / float2(1.12f, 1.f); const float rr = max(length(p), 1e-3f), a = atan2(p.y, p.x);
    float2 lp = float2(log(rr) * K - k.th * 0.24f, a * K); const float rang = floor(lp.x); lp.y += 0.5f * fmod(abs(rang), 2.f);
    const float col0 = floor(lp.y), pair = fmod(abs(rang), 2.f) < 0.5f ? 1.f : -1.f; const float2 g = float2(fract(lp.x), fract(lp.y)) - 0.5f;
    const float h = pc_hasard(float2(rang, fmod(col0 + 2.f * N, N))), cran = smoothstep(0.f, 0.30f, k.mesure);
    const float tour = pair * (k.th * 0.45f + 0.5236f * cran), rg = length(g), ag = atan2(g.y, g.x) + tour;
    const float dent = 0.415f + 0.050f * smoothstep(-0.35f, 0.35f, sin(ag * 12.f)), aa = fwidth(rg) + 0.004f;
    const float rc = exp((rang + 0.5f + k.th * 0.24f) / K), ac = (col0 + 0.5f - 0.5f * fmod(abs(rang), 2.f)) / K;
    const float2 centre = float2(cos(ac), sin(ac)) * rc * float2(1.12f, 1.f), loc = pc_tourne(g, -tour) * rc * 1.05f;
    float3 vu = pc_vif(pc_ailleurs(k, pc_versUV(centre * 0.80f + loc, k.format), c, t, scene), 1.4f);
    const float3 neon = pc_paletteNeon(h * 0.55f + rang * 0.13f + k.th * 0.05f), neon2 = pc_paletteNeon(h * 0.55f + rang * 0.13f + 0.42f + k.th * 0.05f);
    vu = mix(vu, tripLum(vu) * neon * 2.2f, 0.42f) * (0.70f + 0.6f * dot(g, float2(-0.6f, -0.8f)) / 0.45f * smoothstep(0.1f, 0.4f, rg));
    float3 roue = vu + neon * (1.05f * pc_cercle(rg - 0.335f, 0.008f, aa) + 0.9f * pc_cercle(rg - 0.115f, 0.010f, aa));
    const float bras = (1.f - smoothstep(0.012f, 0.022f, abs(sin(ag * 3.f)) * rg * 0.33f)) * step(0.115f, rg) * step(rg, 0.335f); roue += neon2 * bras * 0.75f;
    roue += neon * 1.15f * (1.f - smoothstep(0.006f, 0.006f + aa * 1.5f, abs(rg - dent)));
    roue = mix(roue, float3(0.90f, 0.86f, 1.f) * 0.8f, 1.f - smoothstep(0.045f, 0.045f + aa * 2.f, rg));
    const float3 fond = float3(0.030f, 0.008f, 0.060f) + neon2 * 0.10f;
    return mix(base, mix(roue, fond, smoothstep(dent - aa, dent + aa, rg)), dehors * 0.94f);
}

// Datura 1, les absences : le monde se fige, les paupières tombent ; quand elles se rouvrent, quelqu'un s'est rapproché.
static float pc_gel(float th) { const float ph = fract(th / 10.5f); return smoothstep(0.48f, 0.51f, ph) * (1.f - smoothstep(0.78f, 0.82f, ph)); }
static float3 pc_absences(thread const pc_Vue& k, constant Camera& c, constant TripU& t, texture2d<float> scene, texture2d<float> hist) {
    const float ph = fract(k.th / 10.5f), n = floor(k.th / 10.5f + 0.18f), gel = pc_gel(k.th), dehors = smoothstep(0.26f, 0.60f, k.r) * k.bord;
    float3 col = mix(pc_ailleurs(k, k.uv + float2(0.010f * sin(k.th * 0.9f), 0.006f * sin(k.th * 1.3f)) * k.f, c, t, scene), hist.sample(pc_lin, k.uv).rgb, gel * dehors);
    const float l = tripLum(col), rouge = smoothstep(0.16f, 0.52f, (col.r - max(col.g, col.b)) / max(col.r, 1e-3f));
    col = mix(col, mix(l * float3(0.74f, 0.80f, 0.92f), float3(min(col.r * 1.3f, 0.5f), col.g * 0.3f, col.b * 0.3f), rouge * 0.8f), saturate(0.90f * k.teinte * mix(0.55f, 1.f, smoothstep(0.10f, 0.45f, k.r)) + 0.10f * gel)) * (1.f + 0.4f * k.f * (1.f - smoothstep(0.02f, 0.3f, l)));
    // Lui. Toujours d'un autre côté, toujours plus près ; il part pendant que les yeux sont fermés.
    const float h = pc_hasard(float2(n, 4.f)), cote = h > 0.5f ? 1.f : -1.f, pas = fmod(n, 4.f), la = smoothstep(2.f, 2.8f, k.niveau);
    const float g = mix(0.62f, 1.55f, pas / 3.f), x0 = cote * mix(0.66f, 0.80f, pas / 3.f); const float2 p = (k.q * float2(k.format, 1.f) - float2(x0 * k.format, 1.02f - 0.98f * g + 0.012f * sin(k.th * 0.8f))) / g;
    if (la > 0.01f && abs(p.x) < 0.45f) {
        const float2 m = float2(abs(p.x), p.y); const float penche = 0.10f * sin(n * 2.3f);
        const float2 pt = pc_tourne(p - float2(0.f, 0.02f), penche);
        const float tete = length(pt * float2(1.f, 0.72f)) - 0.075f;
        const float corps = max(abs(m.x) - (0.10f + 0.045f * smoothstep(0.10f, 0.30f, m.y) + 0.02f * smoothstep(0.7f, 1.4f, m.y)), 0.12f - m.y);
        const float bras = min(pc_brin(m, float2(0.125f, 0.20f), float2(0.185f, 0.62f)) - 0.026f, pc_brin(m, float2(0.185f, 0.62f), float2(0.150f, 1.04f)) - 0.018f);
        const float cou = pc_brin(m, float2(0.f, 0.05f), float2(0.f, 0.18f)) - 0.035f, d = min(min(tete, cou), min(corps, bras));
        const float flouD = 0.030f + 0.012f * tripNuage(k.e * 9.f + k.th * 0.4f);
        const float sil = (1.f - smoothstep(-flouD, flouD, d)) * la * k.bord;
        const float face = exp(-dot(pt * float2(17.f, 11.f), pt * float2(17.f, 11.f))) * smoothstep(0.f, 0.02f, -tete);
        const float trous = exp(-dot(float2(abs(pt.x) - 0.024f, pt.y + 0.006f) * 105.f, float2(abs(pt.x) - 0.024f, pt.y + 0.006f) * 105.f));
        const float brume = exp(-max(d, 0.f) * 7.f) * smoothstep(-0.03f, 0.05f, d) * smoothstep(1.35f, 0.5f, p.y); // une brume claire derrière lui : on ne voit que son découpage
        col = mix(col, col * 0.6f + float3(0.050f, 0.055f, 0.066f) * (0.6f + 0.8f * tripNuage(k.e * 3.f + k.th * 0.2f)), 0.85f * brume * la * k.bord);
        col = mix(col, float3(0.004f, 0.005f, 0.007f) + float3(0.17f, 0.17f, 0.155f) * face * (1.f - saturate(1.3f * trous)), 0.97f * sil);
    }
    const float coins = smoothstep(0.62f, 1.30f, k.r + 0.10f * k.coeur) * k.bord; col *= 1.f - 0.80f * coins;
    // Les paupières : elles se ferment une fois toutes les dix secondes ; la boule et la vitre restent visibles.
    const float ferme = smoothstep(0.68f, 0.79f, ph) * (1.f - smoothstep(0.83f, 0.93f, ph)), arche = 0.30f * k.q.x * k.q.x;
    const float lid = smoothstep(-0.10f, 0.14f, abs(k.q.y + 0.10f) - (1.18f - 1.16f * ferme - arche * (0.35f + 0.65f * ferme)));
    return mix(col, float3(0.010f, 0.006f, 0.006f), lid * 0.97f * k.bord);
}

// Datura 2, la fièvre : l'air bout, tout jaunit, des veines noires gagnent, la sueur coule devant les yeux.
static float3 pc_fievre(thread const pc_Vue& k, constant Camera& c, constant TripU& t, texture2d<float> scene, texture2d<float> hist) {
    const float n = tripNuage(float2(k.e.x * 3.1f, k.e.y * 1.8f + k.th * 0.85f)), n2 = tripNuage(float2(k.e.x * 7.f + n * 2.4f, k.e.y * 3.6f + k.th * 1.5f));
    float2 d = float2((n2 - 0.5f) * 0.034f + (n - 0.5f) * 0.040f, (n - 0.5f) * 0.026f) * k.f; float eclat = 0.f;
    for (int i = 0; i < 7; ++i) { // les gouttes de sueur, sur les côtés
        const float h = pc_hasard(float2(float(i), 2.f)), v = k.th * (0.035f + 0.05f * h) + h * 7.f, y = fract(v + 0.05f * sin(v * 23.f)), x = (i & 1 ? 1.f : -1.f) * (0.50f + 0.47f * pc_hasard(float2(float(i), floor(v))));
        const float ta = 0.040f + 0.045f * h; const float2 p = (k.q - float2(x + 0.012f * sin(y * 17.f + h * 9.f), y * 2.5f - 1.25f)) * float2(k.format, 1.f) / ta;
        const float2 pg = float2(p.x, p.y > 0.f ? p.y : p.y * 0.62f); const float r = length(pg), dedans = 1.f - smoothstep(0.80f, 1.f, r);
        if (dedans > 0.f) { d = mix(d, -pg * ta * 1.7f / float2(k.format, 1.f), dedans * k.bord); eclat = max(eclat, dedans * (exp(-dot(pg + float2(0.35f, 0.42f), pg + float2(0.35f, 0.42f)) * 16.f) + 0.35f * smoothstep(0.55f, 0.95f, r))); }
        const float filet = exp(-pow(p.x / 0.40f, 2.f)) * smoothstep(0.f, -1.5f, p.y) * smoothstep(-13.f, -1.5f, p.y); d.x += filet * 0.010f * k.bord;
    }
    float3 col = pc_ailleurs(k, k.uv + d, c, t, scene);
    const float l = tripLum(col), g = l / (l + 0.24f), rouge = smoothstep(0.20f, 0.55f, (col.r - max(col.g, col.b)) / max(col.r, 1e-3f));
    float3 malade = g < 0.5f ? mix(float3(0.022f, 0.010f, 0.050f), float3(0.21f, 0.20f, 0.040f), g * 2.f) : mix(float3(0.21f, 0.20f, 0.040f), float3(0.82f, 0.80f, 0.34f), g * 2.f - 1.f);
    malade = mix(malade, float3(0.46f, 0.07f, 0.03f) * (0.4f + 1.4f * g), 0.75f * rouge);
    col = mix(col, malade, 0.90f * saturate(1.10f * k.teinte * mix(0.60f, 1.f, smoothstep(0.10f, 0.45f, k.r)))); col += float3(0.95f, 0.93f, 0.62f) * eclat * 0.75f * k.bord;
    const float force = smoothstep(1.f, 4.f, k.niveau), avance = smoothstep(mix(1.10f, 0.50f, force) - 0.05f * k.coeur, mix(1.45f, 0.95f, force), k.r + 0.50f * (n - 0.5f));
    const float ve = pc_fils(k.e * 1.05f + 0.08f * float2(sin(k.th * 0.2f), cos(k.th * 0.16f)), 2.3f + 1.4f * k.coeur);
    col = mix(col, float3(0.010f, 0.004f, 0.014f), saturate(1.25f * ve) * avance * k.bord);
    return col * (1.f - 0.72f * smoothstep(0.85f, 1.45f, k.r + 0.25f * (n2 - 0.5f)) * k.bord);
}

// ── Les trouvailles qui se voient : la boule à facettes, l'arc-en-ciel, le coton ─────────────
static float3 pc_trouvailles(float3 col, thread const pc_Vue& k, float3 oeil, constant TripU& t, constant pc_U& u) {
    const float disco = u.extra.y * k.bord, arc = u.extra.z * k.bord, coton = u.extra.w, l = tripLum(col);
    const bool mauvais = tripGenre(t) == 3; // dans un bad trip, ces lumières éclairent la matière au lieu de la couvrir : le noir reste noir
    if (disco > 0.003f) { // la lumière d'une boule à facettes, pendue devant : ses taches glissent sur les parois
        float3 d = normalize(k.pos - float3(0.f, -90.f, oeil.z + 820.f)); d.xz = pc_tourne(d.xz, k.th * (t.confort > 0.5f ? 0.10f : 0.30f));
        const float lat = asin(clamp(d.y, -1.f, 1.f)) * 7.f, rang = floor(lat), nb = max(4.f, round(44.f * cos((rang + 0.5f) / 7.f))), lon = (atan2(d.z, d.x) / 6.2831853f + 0.5f) * nb;
        // Une facette garde la même couleur sur les deux moteurs, même quand son reflet glisse.
        const float2 g = float2(fract(lon), fract(lat)) - 0.5f; const float h = mc_h(int2(int(floor(lon)), int(rang))), tache = 1.f - smoothstep(mauvais ? 0.08f : 0.20f, mauvais ? 0.40f : 0.36f, length(g));
        const float3 teinte = mix(float3(1.f, 0.96f, 0.88f), pc_arcEnCiel(h + k.th * 0.03f), 0.80f);
        const float recu = mauvais ? 0.014f + 2.4f * min(l, 0.10f) + 0.70f * clamp(l - 0.10f, 0.f, 0.6f) : 0.10f + 1.15f * min(l, 0.7f);
        col = col * (1.f - (mauvais ? 0.15f : 0.42f) * disco) + teinte * tache * recu * disco * step(0.12f, h);
    }
    if (arc > 0.003f) { // sept couleurs derrière la boule, et qui coulent le long du couloir
        float3 b = pc_arcEnCiel((k.pos.z + t.chemin) * 0.00075f - k.th * 0.16f + 0.0006f * (k.pos.x + k.pos.y));
        b *= mix(1.f, 0.5f / max(tripLum(b), 0.05f), 0.85f); // la vague change la couleur, presque pas la clarté : elle file vite quand il fonce
        const float eclaire = mauvais ? smoothstep(0.015f, 0.11f, l) : 1.f;
        col = mix(col, col * (0.35f + 1.5f * b) + 0.05f * b, 0.55f * arc * eclaire);
        const float2 p = k.uv * float2(k.format, 1.f);
        for (int i = 0; i < 7; ++i) {
            const float4 A = u.trailUV[i], B = u.trailUV[i + 1]; if (A.z <= 0.f || B.z <= 0.f) continue;
            const float2 a = A.xy * float2(k.format, 1.f), v = B.xy * float2(k.format, 1.f) - a; const float L2 = dot(v, v); if (L2 < 1e-7f) continue;
            const float s = saturate(dot(p - a, v) / L2), rayon = mix(A.z, B.z, s), lar = min(rayon * 0.92f, 0.075f), pres = 1.f - smoothstep(0.10f, 0.24f, rayon); // une queue fine, qui s'efface en passant l'œil
            const float2 e = p - a - v * s; const float dist = length(e);
            if (dist > lar || pres <= 0.f) continue;
            const float cote = (v.x * e.y - v.y * e.x) >= 0.f ? 1.f : -1.f, bande = floor(saturate(0.5f + 0.5f * cote * dist / lar) * 5.99f);
            col = mix(col, max(pc_arcEnCiel(0.02f + bande * 0.145f), 0.05f) * 0.95f, 0.90f * arc * pres * (1.f - smoothstep(0.35f, 0.62f, mix(A.w, B.w, s))));
        }
    }
    if (coton > 0.003f) { // du coton entre lui et le fond : on devine la boule, pas les murs
        const float n = tripNuage(k.e * 1.6f + float2(k.th * 0.07f, -k.th * 0.05f)), n2 = tripNuage(k.e * 3.7f + 2.f * n + k.th * 0.06f);
        const float dens = saturate(0.42f + 1.25f * (0.6f * n + 0.4f * n2 - 0.28f)) * smoothstep(120.f, 1500.f, k.pos.z - oeil.z);
        col = mix(col, mix(float3(0.20f, 0.19f, 0.21f), float3(0.74f, 0.71f, 0.64f), saturate(1.7f * n2 - 0.35f)) * (0.6f + 0.25f * k.niveau * 0.2f), dens * coton * (0.35f + 0.65f * k.bord) * 0.88f);
    }
    return col;
}

// ── Passe 1 : historique et flou doux à demi-taille (RGBA16F) ─────────────────
fragment half4 pc_historique(VoileSortie s [[stage_in]],
                             constant Camera& c [[buffer(0)]],
                             constant TripU& t [[buffer(1)]],
                             constant pc_U& u [[buffer(2)]],
                             texture2d<float> scene [[texture(0)]],
                             texture2d<float> histPrev [[texture(1)]]) {
    constexpr sampler pc_lisse(filter::linear, address::clamp_to_edge);
    const float2 px = 1.f / float2(max(histPrev.get_width(), 1u), max(histPrev.get_height(), 1u));
    // Échantillonnage doux (5 lectures) pour servir à la fois de flou, de halo et d'écho.
    const float2 o = px * 1.45f;
    float3 cur = 0.24f * scene.sample(pc_lisse, s.uv).rgb;
    cur += 0.19f * scene.sample(pc_lisse, clamp(s.uv + float2( o.x,  o.y), 0.f, 1.f)).rgb;
    cur += 0.19f * scene.sample(pc_lisse, clamp(s.uv + float2(-o.x,  o.y), 0.f, 1.f)).rgb;
    cur += 0.19f * scene.sample(pc_lisse, clamp(s.uv + float2( o.x, -o.y), 0.f, 1.f)).rgb;
    cur += 0.19f * scene.sample(pc_lisse, clamp(s.uv + float2(-o.x, -o.y), 0.f, 1.f)).rgb;
    cur = clamp(max(cur, 0.f), 0.f, 12.f);

    if (u.neuf > 0.5f || u.confort > 0.5f) {
        return half4(half3(cur), half(tripLum(cur)));
    }

    const float wCan = u.poids0.x;
    const float wBuvard = u.poids0.y;
    const float wDat = u.poids1.x;
    const float f = u.force;

    float3 out = cur;
    if (wCan > 0.002f) {
        // Écho à bande : léger zoom vers nous et dérive vers le haut, teinte dorée décroissante (canaux <= 1).
        const float2 uvE = clamp((s.uv - 0.5f) / (1.f + 0.0038f * f) + 0.5f + float2(0.f, 0.00055f * f), 0.f, 1.f);
        const float3 prev = histPrev.sample(pc_lisse, uvE).rgb * float3(0.985f, 0.925f, 0.785f);
        const float garde = clamp(0.66f * f * wCan * (u.delires.x > 1.5f ? 1.05f : u.delires.x > 0.5f ? 0.35f : 1.f), 0.f, 0.74f);
        out = mix(cur, prev, garde);
    } else if (wBuvard > 0.002f || wDat > 0.002f) {
        const float3 prev = histPrev.sample(pc_lisse, s.uv).rgb;
        const float gel = wDat > 0.5f && abs(u.extra.x - 1.f) < 0.5f ? pc_gel(t.horloge) : 0.f; // les absences : le passé reste dans les yeux
        out = mix(cur, prev, mix(clamp(0.24f * f, 0.f, 0.28f), 0.995f, gel));
    }
    out = clamp(max(out, 0.f), 0.f, 12.f);
    return half4(half3(out), half(tripLum(out)));
}

// ── Passe 2 : perception selon le produit (pleine taille, RGBA16F) ────────────
fragment half4 perceptionImage(VoileSortie s [[stage_in]],
                               constant Camera& c [[buffer(0)]],
                               constant TripU& t [[buffer(1)]],
                               constant pc_U& u [[buffer(2)]],
                               texture2d<float> scene [[texture(0)]],
                               texture2d<float> hist [[texture(1)]]) {
    constexpr sampler pc_lisse(filter::linear, address::clamp_to_edge);
    const float2 taille = float2(scene.get_width(), scene.get_height());
    const uint2 ici = uint2(clamp(s.uv * taille, float2(0.f), taille - 1.f));
    const float3 intact = scene.read(ici).rgb;

    const float wCan = u.poids0.x;
    const float wBuvard = u.poids0.y;
    const float wChp = u.poids0.z;
    const float wNeon = u.poids0.w;
    const float wDat = u.poids1.x;
    const float sommeW = wCan + wBuvard + wChp + wNeon + wDat;
    // Le dernier plan du trône doit rester libre des silhouettes et des échos.
    float trone = 0.f;
    if (u.confort < 0.5f && tripEnfer(t) && tripVariante(t) < 2) {
        if (t.phase > 1.5f && t.phase < 2.5f) trone = smoothstep(0.52f, 0.72f, t.envol);
        else if (t.phase > 2.5f && t.phase < 3.5f) trone = 1.f - smoothstep(0.09f, 0.34f, t.retour);
    }
    if (u.force <= 0.0005f || sommeW <= 0.0005f || trone >= 1.f) {
        return half4(half3(intact), 1.h);
    }

    TripVue v = voileVue(s.uv, taille, c, t);
    int face = 0;
    const float3 pos = pc_boite(v.oeil, v.regard, v.demi, face);
    // La force est portée dans l'espace par les fronts du couloir quand un front avance.
    float forceLoc = u.force;
    if (t.fronts[0].w >= 0.f) {
        const float nPt = tripNiveau(pos, v.oeil.z, t, 280.f).x;
        const float fPt = pc_forceNiveau(nPt);
        forceLoc = mix(fPt, u.force, 0.25f);
    } else if (t.phase > 2.5f && t.phase < 3.5f) {
        const float nPt = tripNiveau(pos, v.oeil.z, t, 280.f).x;
        forceLoc = min(u.force, pc_forceNiveau(nPt));
    }

    const float libreBoule = tripDegage(v.oeil, v.regard, t);
    const float libreCadre = pc_libreCadre(v, t);
    const float libre = libreBoule * libreCadre;
    const float retenue = pc_retenueCentre(s.uv);
    const float f = forceLoc * retenue * libre;
    const float fBord = forceLoc * libre;

    // Mode Confort : aucune déformation, aucun écho, aucune fermeture ; seulement teintes et voile doux au bord à moitié.
    if (u.confort > 0.5f) {
        const float rBord = smoothstep(0.35f, 1.28f, length(v.ecran * float2(1.f / max(v.format, 0.5f), 1.f)));
        const float m = 0.5f * forceLoc * libre * rBord;
        float3 col = intact;
        const float lum = tripLum(intact);
        float3 teinte = float3(0.f);
        if (wCan > 0.002f) teinte += wCan * mix(col * float3(1.12f, 0.96f, 0.72f), float3(0.24f, 0.16f, 0.06f), 0.35f);
        if (wBuvard > 0.002f) teinte += wBuvard * (col * float3(0.95f, 1.05f, 1.15f) + float3(0.06f, 0.04f, 0.10f));
        if (wChp > 0.002f) teinte += wChp * (col * float3(0.88f, 1.08f, 0.94f) + float3(0.04f, 0.08f, 0.06f));
        if (wNeon > 0.002f) teinte += wNeon * (col * float3(0.90f, 1.02f, 1.18f) + float3(0.05f, 0.09f, 0.11f));
        if (wDat > 0.002f) {
            const float rouge = smoothstep(0.08f, 0.30f, col.r - max(col.g, col.b) * 1.1f);
            const float3 grisVert = float3(lum) * float3(0.76f, 0.88f, 0.78f);
            teinte += wDat * mix(grisVert, col, rouge * 0.75f);
        }
        col = mix(col, teinte / max(sommeW, 1e-4f), m);
        if (u.extra.y + u.extra.z + u.extra.w > 0.003f) {
            pc_Vue k; k.uv = s.uv; k.q = v.ecran * float2(1.f / max(v.format, 0.5f), 1.f); k.e = v.ecran; k.taille = taille; k.format = max(v.format, 0.5f); k.r = length(k.q); k.th = t.horloge * 0.5f; k.f = f; k.bord = 0.5f * libre; k.teinte = k.bord; k.niveau = u.poids1.z; k.mesure = 0.f; k.coeur = 0.f; k.pos = pos; k.intact = intact;
            col = pc_limiteRouge(pc_trouvailles(col, k, v.oeil, t, u), 0.62f);
        }
        return half4(half3(clamp(max(col, 0.f), 0.f, 12.f)), 1.h);
    }

    if (libre <= 0.001f || forceLoc <= 0.001f) {
        return half4(half3(intact), 1.h);
    }

    const float tH = t.horloge;
    const float format = max(v.format, 0.5f);
    const float2 qNorm = v.ecran * float2(1.f / format, 1.f);
    const float rEcran = length(qNorm);
    const float niveau = u.poids1.z;
    const float2 px = 1.f / taille;

    float3 acc = float3(0.f);

    // ── 0. CANNABIS : écho à bande dub, halo doré, paupières lourdes, fumée ─
    if (wCan > 0.002f && u.delires.x < 0.5f) {
        float3 col = intact;
        const float3 flou = hist.sample(pc_lisse, s.uv).rgb;
        const float flouLum = tripLum(flou);
        // Lumières douces et dorées, noirs réchauffés.
        const float3 orDoux = float3(1.18f, 0.84f, 0.42f);
        col += flou * orDoux * (0.30f * smoothstep(0.18f, 0.85f, flouLum) * f);
        col = mix(col, col * float3(1.06f, 0.96f, 0.78f) + float3(0.020f, 0.012f, 0.004f), 0.42f * f);

        // Deux ou trois copies chaudes et floues qui s'échappent à chaque contretemps.
        float3 echo = float3(0.f);
        for (int i = 0; i < 3; ++i) {
            const float age = u.echoAge[i];
            if (age < 0.f || age > 2.05f) continue;
            const float k = age / 2.0f;
            const float env = smoothstep(0.f, 0.20f, age) * pow(max(1.f - k, 0.f), 1.55f);
            const float echelle = 1.f + 0.21f * k;
            const float2 uvE = clamp((s.uv - 0.5f) / echelle + 0.5f + float2(0.f, 0.036f * k), 0.f, 1.f);
            const float3 ec = hist.sample(pc_lisse, uvE).rgb;
            const float el = tripLum(ec);
            const float3 chaud = mix(ec, el * float3(1.24f, 0.88f, 0.36f), saturate(0.45f + 0.55f * k));
            echo += chaud * env;
        }
        const float bordEcho = mix(0.45f, 1.f, smoothstep(0.22f, 0.90f, rEcran));
        col += echo * (0.19f * fBord * bordEcho);

        // Traînée de fumée derrière la boule (positions passées réelles).
        float fumeeBoule = 0.f;
        const float nTrainee = tripNuage(s.uv * float2(format, 1.f) * 11.f + float2(tH * 0.14f, tH * 0.55f));
        for (int i = 0; i < 8; ++i) {
            const float4 tr = u.trailUV[i];
            if (tr.z <= 0.f) continue;
            const float age = tr.w;
            const float2 d = (s.uv - tr.xy) * float2(format, 1.f);
            const float2 derive = float2(0.012f * sin(tH * 1.1f + float(i) * 1.4f), -0.045f * age);
            const float r = tr.z * (1.25f + 2.8f * age);
            const float g = exp(-dot(d - derive, d - derive) / max(r * r, 1e-4f));
            fumeeBoule += g * (0.45f + 0.85f * nTrainee) * (1.f - smoothstep(0.05f, 0.72f, age));
        }
        col = mix(col, float3(0.48f, 0.42f, 0.28f) * (0.35f + 0.45f * tripLum(col)), saturate(fumeeBoule * 0.32f * fBord));

        // Fumée épaisse enroulée aux coins du bas.
        const float coinG = exp(-dot(s.uv - float2(0.03f, 1.02f), (s.uv - float2(0.03f, 1.02f)) * float2(9.0f, 8.5f)));
        const float coinD = exp(-dot(s.uv - float2(0.97f, 1.02f), (s.uv - float2(0.97f, 1.02f)) * float2(9.0f, 8.5f)));
        const float coin = max(coinG, coinD);
        if (coin > 0.02f) {
            const float2 pF = s.uv * float2(4.5f, 3.2f) + float2(0.f, tH * 0.22f);
            const float wF = tripNuage(pF + float2(tH * 0.09f, 0.f));
            const float nF = tripNuage(pF * 1.6f + float2(wF * 1.5f - 0.7f, -tH * 0.16f));
            const float volute = saturate(coin * smoothstep(0.24f, 0.78f, nF) * 1.35f);
            const float3 teinteFumee = mix(float3(0.18f, 0.16f, 0.11f), float3(0.56f, 0.44f, 0.24f), nF);
            col = mix(col, teinteFumee, volute * 0.62f * fBord);
        }

        // Paupières lourdes : respiration lente et fermeture à moitié toutes les ~12 s (sur 2 s).
        const float respire = 0.5f + 0.5f * sin(tH * 0.68f);
        const float phaseClig = fract(tH / 12.2f);
        const float clig = smoothstep(0.76f, 0.85f, phaseClig) * (1.f - smoothstep(0.86f, 0.94f, phaseClig));
        // Celle du haut descend plus que celle du bas ; la lumière passe à travers la peau, rousse et chaude.
        const float descente = (0.020f + 0.022f * respire + 0.165f * clig) * forceLoc;
        const float arche = 0.09f * (s.uv.x - 0.5f) * (s.uv.x - 0.5f) * 4.f;
        const float haut = 1.f - smoothstep(-0.09f, 0.10f, s.uv.y - 1.45f * descente - arche);
        const float bas = 1.f - smoothstep(-0.07f, 0.09f, 1.f - s.uv.y - 0.70f * descente - 0.6f * arche);
        const float paupiere = saturate(max(haut, bas)) * fBord;
        const float3 peau = float3(0.070f, 0.027f, 0.013f) * (0.55f + 1.3f * saturate(flouLum));
        col = mix(col, col * 0.26f + peau, 0.90f * paupiere);

        acc += wCan * pc_limiteRouge(col, 0.62f);
    }

    // ── 1. Buvard : murs qui respirent/coulent, kaléidoscope, traînées, ondes ───
    if (wBuvard > 0.002f && u.delires.y < 0.5f) {
        const float bordCouloir = pc_bordCouloir(pos);
        const float zCont = pos.z + t.chemin;
        // Cires et ondulations ancrées aux parois du couloir, glissant vers le bas (+y).
        const float w1 = sin(zCont * 0.0042f - tH * 0.72f + bordCouloir * 0.0031f);
        const float w2 = sin(bordCouloir * 0.014f - tH * 0.55f + zCont * 0.0018f + w1 * 1.4f);
        const float w3 = tripNuage(float2(bordCouloir * 0.0055f, zCont * 0.0026f - tH * 0.24f)) - 0.5f;
        const float fonte = max(0.f, 0.5f + 0.5f * sin(bordCouloir * 0.009f + zCont * 0.002f - tH * 0.40f)) * (0.6f + 0.8f * abs(w3));
        float2 dUV = float2((w1 * 0.011f + w2 * 0.006f + w3 * 0.018f),
                            (-0.018f * fonte + w2 * 0.007f + w3 * 0.012f)) * f;

        // Anneaux de choc (tour, rideau, fronts) pliant l'espace + arc-en-ciel.
        float3 chocTeinte = float3(0.f);
        for (int i = 0; i < 4; ++i) {
            const float4 ch = u.chocUV[i];
            if (ch.z < 0.f || ch.z > 1.05f) continue;
            const float age = ch.z;
            const float2 dc = (s.uv - ch.xy) * float2(format, 1.f);
            const float rc = length(dc);
            const float front = 0.04f + 1.15f * age;
            const float grand = ch.w > 2.5f ? 1.f : ch.w > 1.5f ? 0.7f : 0.34f;
            const float uA = (rc - front) / mix(0.026f, 0.050f, grand);
            const float anneau = exp(-uA * uA) * (1.f - smoothstep(0.15f, 1.0f, age)) * smoothstep(0.f, 0.06f, age);
            if (anneau > 0.002f) {
                dUV += (dc / max(rc, 0.02f)) * float2(1.f / format, 1.f) * (0.040f * mix(0.55f, 1.f, grand) * anneau * sin((rc - front) * 42.f) * f);
                chocTeinte += pc_arcEnCiel((rc - front) * 6.f + age * 0.9f + float(i) * 0.25f) * anneau * 0.42f * grand
                             * smoothstep(0.24f, 0.74f, tripNuage(dc / max(rc, 0.02f) * 2.4f + float2(tH * 0.21f, age * 1.3f + float(i) * 5.f)));
            }
        }

        // Kaléidoscope poussant depuis les bords hors de l'ellipse protectrice.
        const float partKal = clamp(mix(0.0f, 0.46f, smoothstep(1.f, 4.f, niveau)), 0.f, 0.48f);
        const float rayonEll = mix(1.22f, 0.86f, partKal / 0.46f);
        const float ell = length(qNorm * float2(0.86f, 1.04f));
        const float kalM = smoothstep(rayonEll - 0.14f, rayonEll + 0.18f, ell) * smoothstep(0.f, 0.05f, partKal) * fBord;

        const float2 uvW = pc_plierUV(s.uv + dUV * 0.52f);
        // Franges d'arc-en-ciel sur les arêtes.
        const float2 disp = (qNorm * 0.0055f + float2(w2 * 0.003f, w1 * 0.002f)) * f;
        float3 col;
        col.r = scene.sample(pc_lisse, pc_plierUV(uvW + disp)).r;
        col.g = scene.sample(pc_lisse, uvW).g;
        col.b = scene.sample(pc_lisse, pc_plierUV(uvW - disp)).b;

        if (kalM > 0.002f) {
            const float2 kp = pc_secteursMiroir(v.ecran, 8.f, tH * 0.085f);
            const float2 uvK = pc_plierUV(0.5f + 0.5f * kp / float2(format, 1.f) + dUV * 0.6f);
            const float3 kCol = scene.sample(pc_lisse, uvK).rgb;
            const float3 irise = pc_arcEnCiel(atan2(v.ecran.y, v.ecran.x) * 0.477f + rEcran * 0.6f - tH * 0.08f);
            // Le miroir ne doit dédoubler ni la bille ni le cadre du joueur.
            const TripVue miroir = voileVue(uvK, taille, c, t);
            const float propre = pc_libreCadre(miroir, t) * tripDegage(miroir.oeil, miroir.regard, t);
            col = mix(col, kCol * mix(float3(1.f), 0.72f + 0.75f * irise, 0.45f), 0.55f * kalM * propre * propre);
        }

        // Halo doux + saturation vive psychédélique.
        const float3 flou = hist.sample(pc_lisse, uvW).rgb;
        col = mix(col, col + flou * 0.12f, f);
        const float l = tripLum(col);
        col = max(float3(l) + (col - l) * (1.f + 0.65f * f), 0.f);
        col += chocTeinte * fBord;

        // Trois traînées colorées derrière la boule (jamais plus claires qu'elle, strictement derrière).
        for (int i = 0; i < 3; ++i) {
            const float4 tr = u.trailUV[i];
            if (tr.z <= 0.f || tr.w > 0.55f) continue;
            const float2 d = (s.uv - tr.xy) * float2(format, 1.f);
            const float distB = length(d) / max(tr.z, 0.006f);
            if (distB > 1.35f) continue;
            const float disque = (1.f - smoothstep(0.72f, 1.15f, distB)) * (1.f - smoothstep(0.05f, 0.55f, tr.w));
            const float3 teinteB = pc_arcEnCiel(float(i) / 3.f + tH * 0.35f);
            col = mix(col, teinteB * (0.35f + 0.45f * l), disque * 0.32f * fBord);
        }

        acc += wBuvard * pc_limiteRouge(col, 0.60f);
    }

    // ── 2. CHAMPIGNONS : respiration 7s, œil de poisson, bokeh, mycélium ─────
    if (wChp > 0.002f && u.delires.z < 0.5f) {
        // Respiration de 7 secondes (4 à 6 % au bord à pleine force).
        const float resp = sin(tH * (6.2831853f / 7.0f));
        const float ech = 1.f + (0.052f * resp) * f;
        // Déformation œil de poisson douce : les bords fuient.
        const float r2 = dot(qNorm, qNorm);
        const float poisson = 1.f + 0.22f * r2 * f;
        const float2 uvW = pc_plierUV(0.5f + (s.uv - 0.5f) / max(ech * poisson, 0.4f));
        const float propre = pc_libreCadre(voileVue(uvW, taille, c, t), t); // un seul cadre à l'écran
        float3 col = mix(intact, scene.sample(pc_lisse, uvW).rgb, propre);

        // Profondeur de champ très proche : pourtour flou avec gros ronds de lumière.
        const float flouK = smoothstep(0.26f, 0.92f, rEcran) * fBord;
        if (flouK > 0.01f) {
            const float rayon = (0.008f + 0.018f * flouK);
            float3 bokeh = float3(0.f);
            float poidsB = 0.f;
            for (int i = 0; i < 9; ++i) { // neuf prises en spirale : un rond de lumière, pas quatre points
                const float ang = float(i) * 2.39996f + tH * 0.05f;
                const float2 oB = float2(cos(ang), sin(ang)) * rayon * sqrt((float(i) + 0.5f) / 9.f) * float2(1.f / format, 1.f);
                const float3 e = hist.sample(pc_lisse, clamp(uvW + oB, 0.f, 1.f)).rgb;
                const float w = 1.f + 2.8f * pow(saturate(tripLum(e)), 1.6f); // gros ronds lumineux
                bokeh += e * w;
                poidsB += w;
            }
            col = mix(col, bokeh / max(poidsB, 1e-4f), saturate(flouK * 0.92f) * propre * propre);
        }

        // Filaments de mycélium s'allumant au choc et courant sur l'image en 1,5 s.
        for (int i = 0; i < 4; ++i) {
            const float4 ch = u.chocUV[i];
            if (ch.z < 0.f || ch.z > 1.55f) continue;
            const float age = ch.z;
            const float2 d = (s.uv - ch.xy) * float2(format, 1.f);
            const float r = length(d);
            const float a = atan2(d.y, d.x);
            const float porte = 0.05f + 0.95f * smoothstep(0.f, 1.15f, age);
            const float vague = exp(-pow((r - porte * 0.7f) / 0.26f, 2.f)) * smoothstep(porte, 0.f, r);
            const float brin = pow(saturate(0.5f + 0.5f * cos(a * 11.f + sin(r * 16.f + float(i) * 2.f) * 2.8f)), 6.f)
                             + pow(saturate(0.5f + 0.5f * sin(a * 19.f - r * 12.f + tH * 0.8f)), 8.f);
            const float vie = smoothstep(0.f, 0.12f, age) * (1.f - smoothstep(0.55f, 1.5f, age));
            col += float3(0.45f, 0.95f, 0.76f) * brin * vague * vie * (0.20f * fBord);
        }

        // Spores floues passant près de l'œil.
        float spores = 0.f;
        for (int i = 0; i < 3; ++i) {
            const float fi = float(i);
            const float2 centreS = float2(
                fract(0.17f + fi * 0.37f + tH * (0.025f + fi * 0.011f) + 0.08f * sin(tH * 0.31f + fi)),
                fract(0.85f - tH * (0.04f + fi * 0.014f) + fi * 0.29f));
            const float2 ds = (s.uv - centreS) * float2(format, 1.f);
            const float rs = 0.055f + 0.032f * fi;
            const float sDisc = exp(-dot(ds, ds) / (rs * rs));
            spores += sDisc * (0.20f + 0.12f * sin(tH * 0.55f + fi * 2.1f));
        }
        col += float3(0.86f, 0.92f, 0.58f) * spores * (0.26f * fBord * smoothstep(0.15f, 0.55f, rEcran));

        // Teinte organique vivante et chaude.
        col *= mix(float3(1.f), float3(1.06f, 1.04f, 0.88f), 0.35f * f);
        acc += wChp * pc_limiteRouge(col, 0.62f);
    }

    // ── 3. Neon : chrysanthème néon, flou radial, arêtes directionnelles ──────
    if (wNeon > 0.002f && u.delires.w < 0.5f) {
        // Éclosion d'un cran à chaque mesure (courbe douce sans saut brutal).
        const float cran = smoothstep(0.f, 0.25f, t.mesure) - smoothstep(0.85f, 1.f, t.mesure);
        const float eclosion = 0.90f + 0.22f * cran;
        const float nbSect = 14.f;
        const float2 kp = pc_secteursMiroir(v.ecran, nbSect, tH * 0.22f + floor(tH * 0.5f) * 0.0f);

        // Étirement radial vers le centre (4 échantillons).
        const float2 versCentre = (0.5f - s.uv) * (0.055f * f * smoothstep(0.10f, 0.95f, rEcran));
        float3 col = float3(0.f);
        for (int i = 0; i < 4; ++i) {
            const float k = float(i) / 3.f;
            const float2 uvR = clamp(s.uv + versCentre * k, 0.f, 1.f);
            col += (i < 2 ? scene.sample(pc_lisse, uvR).rgb : hist.sample(pc_lisse, uvR).rgb);
        }
        col *= 0.25f;

        // Arêtes du décor en traits de lumière colorés selon leur direction.
        const float lC = tripLum(scene.sample(pc_lisse, s.uv).rgb);
        const float lX = tripLum(scene.sample(pc_lisse, clamp(s.uv + float2(px.x * 2.f, 0.f), 0.f, 1.f)).rgb);
        const float lY = tripLum(scene.sample(pc_lisse, clamp(s.uv + float2(0.f, px.y * 2.f), 0.f, 1.f)).rgb);
        const float2 grad = float2(lX - lC, lY - lC);
        const float mag = length(grad);
        const float ang = mag > 1e-5f ? atan2(grad.y, grad.x) / 6.2831853f : 0.f; // sans contour, pas de direction (sinon : pas un nombre)
        const float3 traitDir = pc_paletteNeon(ang + tH * 0.12f);
        col += traitDir * smoothstep(0.025f, 0.18f, mag) * (0.95f * f);

        // Chrysanthème au pourtour : secteurs miroirs et géométrie néon nette.
        const float ell = length(qNorm * float2(0.84f, 1.02f));
        const float mChry = smoothstep(0.46f, 0.94f, ell) * fBord;
        if (mChry > 0.002f) {
            const float2 uvM = pc_plierUV(0.5f + 0.5f * kp / float2(format, 1.f));
            const float3 miroir = scene.sample(pc_lisse, uvM).rgb;
            const float rK = length(kp) * eclosion;
            const float aK = atan2(kp.y, kp.x);
            const float petale = abs(sin(rK * 11.f - tH * 1.1f + cos(aK * 7.f) * 1.3f));
            const float facette = abs(sin(kp.x * 16.f + kp.y * 16.f - tH * 0.9f));
            const float ligne = exp(-pow(petale / 0.09f, 2.f)) + 0.8f * exp(-pow(facette / 0.08f, 2.f));
            const float3 neon = pc_paletteNeon(rK * 0.85f + aK * 0.6f - tH * 0.18f);
            const float3 chrys = miroir * 0.52f + neon * clamp(ligne, 0.f, 1.4f) * 0.85f;
            col = mix(col, chrys, mChry * 0.88f);
        }

        col = mix(col, col * float3(0.96f, 1.02f, 1.12f), 0.25f * f);
        acc += wNeon * col;
    }

    // ── 4. DATURA (bad trip) : cœur, noir organique, diplopie, silhouettes ───
    if (wDat > 0.002f && u.extra.x < 0.5f) {
        // Effroi (raté) : resserre 2 s puis relâche.
        const float ef = t.effroi;
        const float serreEffroi = ef >= 0.f ? smoothstep(0.f, 0.18f, ef) * (1.f - smoothstep(0.55f, 2.2f, ef)) : 0.f;
        const float bat = u.poids1.y; // 0..1 double battement intégré 50 -> 80 bpm

        // Vision dédoublée sur le côté (fantôme plus sombre, ne trompe pas sur la boule).
        const float ecart = (0.011f + 0.015f * sin(tH * 1.35f) * sin(tH * 0.42f)) * f;
        const float3 base = scene.sample(pc_lisse, s.uv).rgb;
        const float3 doubleG = scene.sample(pc_lisse, clamp(s.uv + float2(ecart, 0.f), 0.f, 1.f)).rgb;
        const float3 flou = hist.sample(pc_lisse, clamp(s.uv - float2(ecart * 0.6f, 0.f), 0.f, 1.f)).rgb;
        float3 col = mix(base, doubleG * 0.72f + flou * 0.28f, 0.34f * f * smoothstep(0.18f, 0.62f, rEcran));

        // Couleurs vidées vers le gris-vert ; seul le rouge reste (sobre, jamais néon).
        const float l = tripLum(col);
        const float rouge = smoothstep(0.16f, 0.52f, (col.r - max(col.g, col.b)) / max(col.r, 1e-3f)) * smoothstep(0.003f, 0.016f, col.r);
        const float3 grisVert = float3(l) * float3(0.79f, 0.85f, 0.76f);
        const float3 sangSobre = float3(min(col.r * 1.45f, 0.62f), col.g * 0.34f, col.b * 0.34f);
        // En vol, le lieu garde ses couleurs et ses noirs : c'est lui qu'on regarde.
        const float enVol = t.phase > 1.5f && t.phase < 2.5f ? 1.f : 0.f;
        col = mix(col, mix(grisVert, sangSobre, rouge), saturate(0.80f * f) * (1.f - 0.78f * enVol)) * (1.f + 0.35f * f * (1.f - smoothstep(0.02f, 0.30f, l)) * (1.f - enVol));
        col = mix(col, max(col - 0.0025f, 0.f) * 1.14f, enVol * f);

        // Silhouettes noires tout au bord (niveau >= 3), apparaissent/disparaissent en ~2 s, jamais vers la boule.
        const float silAct = smoothstep(2.5f, 3.2f, niveau) * fBord;
        if (silAct > 0.01f && abs(qNorm.x) > 0.62f) {
            const float cote = qNorm.x > 0.f ? 1.f : -1.f;
            const float dec = cote > 0.f ? 0.f : 1.1f;
            const float cycle = fract(tH * 0.33f + dec);
            const float app = smoothstep(0.0f, 0.26f, cycle) * (1.f - smoothstep(0.38f, 0.66f, cycle));
            const float xPos = cote * (0.86f + 0.05f * sin(tH * 0.25f + dec));
            const float dx = (qNorm.x - xPos) * 8.5f;
            const float dyTete = (qNorm.y + 0.22f) * 6.5f;
            const float dyCorps = (qNorm.y - 0.32f) * 2.2f;
            const float tete = exp(-(dx * dx + dyTete * dyTete));
            const float epaules = exp(-(dx * dx * 0.42f + max(0.f, -dyCorps) * 8.f)) * smoothstep(1.3f, 0.1f, dyCorps);
            const float sil = saturate(max(tete, epaules)) * app * silAct;
            col *= 1.f - 0.82f * sil;
        }

        // Des insectes courent sur l'image, entrés par les bords : huit pattes de trop, un reflet sur la carapace. Jamais devant la boule.
        const float insAct = smoothstep(2.4f, 3.2f, niveau) * fBord;
        if (insAct > 0.01f && rEcran > 0.42f) {
            for (int i = 0; i < 9; ++i) {
                const float fi = float(i), tour = tH * (0.055f + 0.012f * float(i % 4)) + fi * 0.618f, h = mc_h(int2(int(floor(tour)), i)), h2 = fract(h * 57.31f);
                const float va = fract(tour), arret = va + 0.035f * sin(va * 37.f + fi * 3.f); // il court, s'arrête, repart
                // Une corde le long d'un bord : entre par un côté, longe, ressort.
                const float ang0 = h * 6.2831853f, ouv = 0.75f + 0.6f * h2, sens = h2 > 0.5f ? 1.f : -1.f; const float a1 = ang0 + sens * ouv * (arret - 0.5f) * 1.7f, ray = 1.34f - 0.62f * sin(3.14159f * saturate(arret));
                const float2 pos = float2(cos(a1), sin(a1)) * ray * float2(0.62f * format, 0.62f), tang = normalize(float2(-sin(a1), cos(a1)) * sens * ouv * 1.7f * ray - float2(cos(a1), sin(a1)) * 0.62f * 3.14159f * cos(3.14159f * saturate(arret)));
                const float taille = 0.030f + 0.030f * fract(h * 13.7f); const float2 e0 = ((s.uv - 0.5f) * float2(format, 1.f) - pos) / taille;
                if (dot(e0, e0) > 4.6f) continue;
                const float2 q = float2(dot(e0, float2(tang.y, -tang.x)), dot(e0, tang)); float lustre = 0.f; const float d = pc_insecte(q, t.confort > 0.5f ? 0.f : tH * 1.6f + fi, lustre);
                const float corps = (1.f - smoothstep(-0.03f, 0.05f, d)) * insAct, ombre = exp(-max(d, 0.f) * 5.f) * 0.45f * insAct;
                col *= 1.f - ombre; col = mix(col, float3(0.004f, 0.003f, 0.002f) + float3(0.20f, 0.17f, 0.13f) * lustre * mix(0.12f, 1.f, smoothstep(0.006f, 0.09f, l)), corps * 0.96f);
            }
        }

        // Noir organique irrégulier avançant depuis le bord au rythme du cœur.
        const float bruitBord = tripNuage(qNorm * 2.9f + float2(tH * 0.13f, -tH * 0.11f)) - 0.5f;
        const float rayonNoir = mix(1.26f, 0.90f, saturate(0.75f * forceLoc + 0.45f * serreEffroi)) - 0.24f * serreEffroi
                              + (t.phase > 1.5f && t.phase < 2.5f ? 0.22f : 0.f)
                              - 0.10f * bat * forceLoc + 0.30f * bruitBord;
        const float voileNoir = smoothstep(rayonNoir - 0.14f, rayonNoir + 0.24f, rEcran) * fBord;
        col = mix(col, col * 0.10f + float3(0.012f, 0.014f, 0.012f), saturate(voileNoir * (0.86f + 0.12f * serreEffroi)));
        // Les vaisseaux de l'œil apparaissent au bord à chaque battement du cœur.
        const float sang = pc_fils(v.ecran * 1.25f + 0.10f * float2(sin(tH * 0.21f), cos(tH * 0.17f)), 1.3f);
        const float bord = smoothstep(0.52f, 1.05f, rEcran) * fBord;
        col += float3(0.34f, 0.022f, 0.016f) * sang * bord * (0.10f + 0.62f * bat);

        acc += wDat * pc_limiteRouge(col, 0.68f);
    }

    // ── Les autres délires de chaque produit, et ce qu'on a ramassé ──────────
    pc_Vue k; k.uv = s.uv; k.q = qNorm; k.e = v.ecran; k.taille = taille; k.format = format; k.r = rEcran; k.th = tH; k.f = f; k.bord = fBord; k.teinte = forceLoc * libreBoule * pc_rasCadre(v, t); k.niveau = niveau; k.mesure = t.mesure; k.coeur = u.poids1.y; k.pos = pos; k.intact = intact;
    if (wCan > 0.002f && u.delires.x > 0.5f) acc += wCan * pc_limiteRouge(u.delires.x < 1.5f ? pc_rire(k, c, t, u, scene, hist) : pc_coton(k, c, t, u, scene, hist), 0.62f);
    if (wBuvard > 0.002f && u.delires.y > 0.5f) acc += wBuvard * pc_limiteRouge(u.delires.y < 1.5f ? pc_miroirs(k, c, t, scene, hist) : pc_dessin(k, c, t, scene, hist), 0.60f);
    if (wChp > 0.002f && u.delires.z > 0.5f) acc += wChp * pc_limiteRouge(u.delires.z < 1.5f ? pc_tailles(k, c, t, scene, hist) : pc_visages(k, face, v.oeil, c, t, scene, hist), 0.62f);
    if (wNeon > 0.002f && u.delires.w > 0.5f) acc += wNeon * pc_limiteRouge(u.delires.w < 1.5f ? pc_droste(k, c, t, scene, hist) : pc_machine(k, c, t, scene, hist), 0.62f);
    if (wDat > 0.002f && u.extra.x > 0.5f) acc += wDat * pc_limiteRouge(u.extra.x < 1.5f ? pc_absences(k, c, t, scene, hist) : pc_fievre(k, c, t, scene, hist), 0.62f);

    float3 finalCol = acc / max(sommeW, 1e-4f);
    if (u.extra.y + u.extra.z + u.extra.w > 0.003f) { k.bord = libre; finalCol = pc_limiteRouge(pc_trouvailles(finalCol, k, v.oeil, t, u), 0.62f); }
    // Garder les distorsions en périphérie et une seule trajectoire lisible dans l'axe.
    const float effets = mix(0.16f, 0.74f, smoothstep(0.28f, 1.07f, rEcran));
    finalCol = mix(intact, finalCol, effets * (1.f - trone));
    return half4(half3(clamp(max(finalCol, 0.f), 0.f, 12.f)), 1.h);
}
