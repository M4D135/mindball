// EnferMesse.metal : la messe noire (variante 1 de l'Enfer).
// Une nef gothique dans le noir ; les arcades s'ouvrent, les fidèles s'avancent avec leurs cierges, la voûte se crève sur un soleil
// noir. En vol : la procession jusqu'à l'idole, la chute dans le puits aux crânes, la mer de cierges sous l'éclipse, les ruines à l'aube.
// Repère : y vers le HAUT, z continu avec le chemin, en centimètres du couloir du jeu.
constant float eb_W = 462.f, eb_H = 260.f, eb_B = 640.f, eb_LOIN = 5200.f, eb_TAU = 6.2831853f;
constant float3 eb_kFeu = float3(1.f, .60f, .25f);
constant float3 eb_kGrappe[5] = {float3(-64.f, 118.f, 6.f), float3(-84.f, 74.f, 30.f), float3(-60.f, 92.f, -34.f), float3(-96.f, 50.f, -6.f), float3(-76.f, 38.f, -52.f)}; // cierges au pied d'un pilier : vers la nef, hauteur, le long

static float eb_h(float a, float b) { return fract(sin(a * 127.1f + b * 311.7f) * 43758.5453f); }
static float2 eb_rot(float2 p, float a) { const float c = cos(a), s = sin(a); return float2(c * p.x - s * p.y, s * p.x + c * p.y); }
static float eb_boite(float3 p, float3 b) { const float3 q = abs(p) - b; return length(max(q, 0.f)) + min(max(q.x, max(q.y, q.z)), 0.f); }
static float eb_tube(float3 p, float3 a, float3 b, float r) { const float3 v = p - a, w = b - a; return length(v - w * saturate(dot(v, w) / dot(w, w))) - r; }
static float eb_seg(float2 p, float2 a, float2 b) { const float2 v = p - a, w = b - a; return length(v - w * saturate(dot(v, w) / dot(w, w))); }
static float3 eb_froid(float3 c) { const float e = max(0.f, c.r - 0.50f * (c.r + c.g + c.b)); c.gb += 0.8f * e; return c; }
static float eb_ogive(float2 p, float l, float R) { p.x = abs(p.x); return p.y > 0.f ? R - length(float2(p.x + R - l, p.y)) : l - p.x; } // une ogive, naissance en y = 0 ; positif dedans
static float eb_pentacle(float2 q) { // traits d'un pentacle renversé dans son cercle de rayon 1
    const float r = length(q); float d = min(abs(r - 1.f), abs(r - 0.88f)); if (r > 0.88f) return d;
    for (int k = 0; k < 5; ++k) { const float a = 1.2566371f * float(k) + 1.5707963f; d = min(d, abs(dot(q, float2(cos(a), sin(a))) - 0.272f)); } return d;
}

struct eb_Vie { float ouvre, viens, brise, leve, temps, ruine; };              // arcades ouvertes, fidèles avancés, voûte crevée, bras levés ; ruines
static float eb_X(thread const eb_Vie& v) { return eb_W + mix(420.f, 34.f, v.viens); }
static float3 eb_main(float leve) { return mix(float3(-47.f, 178.f, 0.f), float3(-36.f, 338.f, 0.f), leve); }
static float eb_corps(float3 c, float graine, float leve) {                    // un fidèle : robe, capuche creuse, bras ; pieds en 0, tourné vers -x
    const float ry = saturate(c.y / 270.f), plis = 3.4f * sin(atan2(c.z, c.x) * 11.f + graine * 6.f) * (1.f - .75f * ry);
    float f = max((length(c.xz * float2(1.18f, 1.f)) - mix(70.f, 28.f, ry * (2.f - ry)) - plis) * .74f, c.y - 264.f);
    const float3 h = c - float3(-9.f, 290.f, 0.f);
    f = mc_smin(f, (length(float3(h.x - .22f * max(h.y, 0.f), h.y * (h.y > 0.f ? .52f : 1.f), h.z)) - 32.f) * .8f, 14.f);
    f = max(f, 21.f - length((h + float3(29.f, 6.f, 0.f)) * float3(1.f, .74f, 1.06f)));
    const float3 m = float3(c.xy, abs(c.z)), a = float3(-2.f, 244.f, 30.f), b = eb_main(leve) + float3(0.f, 0.f, 6.f), w = b - a; const float t = saturate(dot(m - a, w) / dot(w, w));
    return mc_smin(f, (length((m - a - w * t) * float3(1.f, mix(1.f, .62f, t * (1.f - leve)), 1.f)) - mix(10.f, 15.f, t)) * .8f, 8.f);
}

// Matières : 1 mur et vitrail, 2 dalles, 3 voûte, 4 pilier et nervures, 5 fidèle, 6 cire, 7 fer.
static float eb_carte(float3 p, thread const eb_Vie& v, thread int& mat, thread float& extra) {
    const float ax = abs(p.x), s = p.x < 0.f ? -1.f : 1.f, i = floor(p.z / eb_B), dz = p.z - (i + .5f) * eb_B, bord = .5f * eb_B - abs(dz), y = p.y - 300.f, sol = p.y + eb_H;
    mat = y > 0.f ? 3 : 1; extra = 0.f;
    const float a = eb_ogive(float2(p.x, y), eb_W, 640.f), b = eb_ogive(float2(dz, y), 290.f, 420.f);
    float d = max(a, min(min(b, eb_W + 46.f - ax), max(eb_W - ax, y - 24.f)));
    float trou = -1e3f;
    if (v.brise > .01f && y > -60.f) { // la voûte crevée, et dehors au-dessus d'elle
        trou = ((330.f + 420.f * v.ruine) * v.brise * (.50f + .85f * tripNuage(p.xz * .0021f + 3.f)) + 60.f * (tripNuage(p.xz * .012f) - .5f) - abs(p.x - 90.f * sin(p.z * .0017f))) * .62f;
        d = max(d, max(trou, min(-44.f - a, -44.f - b)));
    }
    const float o = eb_ogive(float2(dz, p.y + 40.f), 205.f, 290.f), fond = eb_W + mix(30.f, 620.f, v.ouvre) - ax;
    if (y < 0.f) { const float e = max(min(o, fond), v.ouvre > .02f ? min(min(ax - eb_W - 74.f, fond), 236.f - p.y) : -1e3f); if (e > d) d = e; }
    if (y < 0.f) d = min(d, min(length(float2(o, ax - eb_W)) - 13.f, length(float2(o + 36.f, ax - eb_W)) - 7.f)); // les moulures de l'arc
    if (ax < eb_W + 90.f) { // le faisceau du pilier, son socle, son chapiteau ; les nervures
        const float2 q = float2(ax - eb_W, bord); const float gonfle = 15.f * smoothstep(246.f, 296.f, p.y) + 20.f * smoothstep(-196.f, -214.f, p.y) + 5.f * smoothstep(9.f, 4.f, abs(p.y - 60.f));
        float f = min(length(q - float2(4.f, 0.f)) - 40.f, min(length(q - float2(-37.f, 0.f)) - 14.f, length(q - float2(-12.f, 41.f)) - 13.f)) - gonfle;
        f = max(f, y); if (y > -12.f) { const float n = min(length(float2(a, b)) - 12.f, length(float2(a, bord)) - 17.f); f = min(f, max(n, trou - 26.f)); }
        if (f * .92f < d) { d = f * .92f; mat = 4; }
    }
    if (v.ruine > .5f) { d = max(d, (p.y - 30.f - 620.f * tripNuage(float2(p.z * .0019f + s * 9.f, s * 4.f)) - 60.f * tripNuage(p.zy * .02f)) * .55f); if (sol + 16.f * tripNuage(p.xz * .012f) < d) { d = sol + 16.f * tripNuage(p.xz * .012f) - 8.f; mat = 2; } return d; }
    if (sol < d) { d = sol; mat = 2; }
    if (v.brise > .2f) { // des croix renversées pendent de la voûte
        const float h = eb_h(i, 71.f); float3 q = float3(p.x - (h < .5f ? -1.f : 1.f) * (120.f + 200.f * eb_h(i, 9.f)), p.y - 446.f + 40.f * h, dz - 120.f * (h - .5f)); q.xy = eb_rot(q.xy, .06f * sin(v.temps * .7f + i * 2.f));
        const float g = eb_boite(q - float3(0.f, 180.f, 0.f), float3(66.f, 330.f, 14.f)); if (g < 10.f) { const float f = min(min(eb_boite(q, float3(11.f, 132.f, 9.f)), eb_boite(q + float3(0.f, 76.f, 0.f), float3(62.f, 11.f, 9.f))) - 2.f, max(length(q.xz) - 2.6f, -q.y)); if (f < d) { d = f; mat = 7; } } else d = min(d, g);
    }
    { // les cierges au pied des piliers
        const float3 q = float3(ax - eb_W, sol, p.z - round(p.z / eb_B) * eb_B); const float g = eb_boite(q - float3(-78.f, 60.f, -10.f), float3(24.f, 70.f, 48.f));
        if (g < 12.f) { for (int e = 0; e < 5; ++e) { const float3 x = eb_kGrappe[e]; const float f = max(length(q.xz - x.xz) - 6.f + .8f * sin(q.y * .3f + float(e)), q.y - x.y); if (f < d) { d = f; mat = 6; extra = x.y - q.y; } } } else d = min(d, g);
    }
    if (v.viens > .01f || v.ouvre > .3f) { // un fidèle dans chaque arcade ; derrière lui, la foule
        const float3 q = float3(ax - eb_X(v), sol, dz - 26.f * sin(i * 2.3f + s)); const float g = eb_boite(q - float3(0.f, 200.f, 0.f), float3(80.f, 212.f, 78.f));
        if (g < 16.f) {
            const float gr = eb_h(i, s), f = eb_corps(q, gr, v.leve); if (f < d) { d = f; mat = 5; extra = length((q - float3(-38.f, 284.f, 0.f)) * float3(1.f, .74f, 1.06f)); }
            const float3 m = q - eb_main(v.leve); const float c = max(length(m.xz) - 5.f, abs(m.y - 20.f) - 27.f); if (c < d) { d = c; mat = 6; extra = 47.f - m.y; }
        } else d = min(d, g);
        if (v.ouvre > .6f && ax <= eb_W + 150.f) d = min(d, eb_W + 245.f - ax); else if (v.ouvre > .6f) { const float zc = floor(p.z / 176.f), h = eb_h(zc, s * 5.f); const float3 e = float3(ax - eb_W - 330.f - 90.f * h, sol + 26.f * h, p.z - (zc + .5f) * 176.f); const float f = min(eb_corps(e, h, 0.f), 112.f - abs(e.z)); if (f < d) { d = f; mat = 5; extra = 99.f; } }
    }
    return min(d, bord + 190.f);
}
static float3 eb_normale(float3 p, thread const eb_Vie& v, float e) {
    int m; float x; const float2 k = float2(1.f, -1.f);
    return normalize(k.xyy * eb_carte(p + k.xyy * e, v, m, x) + k.yyx * eb_carte(p + k.yyx * e, v, m, x) + k.yxy * eb_carte(p + k.yxy * e, v, m, x) + k.xxx * eb_carte(p + k.xxx * e, v, m, x));
}

// Le soleil noir, sa couronne, des nuées lentes.
static float3 eb_eclipse(float3 d, float3 so, float R, float time) {
    const float3 u = normalize(cross(float3(0.f, 1.f, 0.f), so)), w = cross(so, u); const float z = dot(d, so); const float2 q = float2(dot(d, u), dot(d, w)) / max(z, .05f) / R; const float r = max(length(q), 1e-3f);
    const float2 n0 = d.xy / max(d.z + .30f, .25f); const float nu = mc_fbm(n0 * 1.9f + float2(time * .016f, time * .006f), 4);
    float3 c = mix(float3(.010f, .008f, .014f), float3(.105f, .062f, .066f), smoothstep(.34f, .82f, nu)) * (.45f + 1.3f * exp(-r * .30f) * step(0.f, z));
    if (z > 0.f) {
        const float raie = tripNuage(q / r * 2.6f + float2(time * .021f, r * .10f)), fil = tripNuage(q / r * 9.f + r * .22f);
        const float cour = 1.15f * exp(-max(r - 1.f, 0.f) * 5.2f) + (.16f + .85f * raie * raie * (.6f + .8f * fil)) * exp(-max(r - 1.f, 0.f) * 1.05f);
        c += float3(1.f, .74f, .52f) * cour * .80f * (1.f - .55f * smoothstep(.45f, .75f, nu) * smoothstep(1.1f, 2.4f, r)); c *= smoothstep(.985f, 1.012f, r);
    }
    return c;
}
// L'idole : un bouc sur son trône, devant une rosace. Sa tête en relief : l'épaisseur, vue de face.
static float eb_bosse(float2 p, float2 c, float2 r, float z) { const float2 e = (p - c) / r; return z * sqrt(max(0.f, 1.f - dot(e, e))); }
static float eb_boucH(float2 p, float bras) {
    const float2 q = float2(abs(p.x), p.y); float h = 0.f;
    h = max(h, eb_bosse(q, float2(0.f, .10f), float2(.200f, .23f), .22f)); h = max(h, eb_bosse(q, float2(0.f, -.20f), float2(.112f, .30f), .27f)); h = max(h, eb_bosse(q, float2(.034f, -.43f), float2(.062f, .070f), .27f));
    h = max(h, eb_bosse(eb_rot(q - float2(.115f, .135f), -.42f), float2(0.f), float2(.105f, .040f), .26f)); h = max(h, eb_bosse(eb_rot(q - float2(.120f, -.02f), .9f), float2(0.f), float2(.10f, .050f), .20f));
    { const float2 o = eb_rot(q - float2(.33f, .05f), .30f); h = max(h, eb_bosse(o, float2(0.f), float2(.175f, .056f), .09f) - .05f * smoothstep(.030f, .0f, abs(o.y)) * smoothstep(.15f, .05f, abs(o.x))); }
    { const float2 e = q - float2(.53f, .31f); const float th = atan2(e.y, -e.x), u = th / 2.55f; if (u > -.10f && u < 1.f && e.y > -.12f) { const float l = mix(.074f, .010f, pow(saturate(u), .8f)), x = (length(e) - .43f) / l; if (abs(x) < 1.f) h = max(h, .05f + l * 1.7f * sqrt(1.f - x * x) * (1.f + .13f * sin(u * 74.f + 2.f * x))); } } // les cornes, annelées
    if (q.y < -.46f) { const float t = (-.46f - q.y) / .40f, l = .075f * (1.f - t * t) * (1.f + .3f * sin(q.y * 30.f)); if (t < 1.f && q.x < l) h = max(h, .17f * sqrt(1.f - q.x * q.x / (l * l)) + .012f * sin(q.x * 190.f)); } // la barbe
    if (q.y < -.30f) { const float l = .30f + .62f * sqrt(max(-.30f - q.y, 0.f)), x = q.x / l; if (x < 1.f) h = max(h, .10f * sqrt(1.f - x * x) + .020f * sin(q.x * 34.f + 5.f * q.y) * x); }
    { const float2 a = float2(.62f, -.72f), b = mix(float2(.80f, -1.05f), float2(1.02f, .06f), bras); h = max(h, sqrt(max(0.f, .0075f - pow(max(eb_seg(q, a, b), 0.f), 2.f))) * 1.2f + step(eb_seg(q, a, b), .0866f) * .05f); } // les bras
    return h;
}
static float3 eb_rosace(float2 q, float rot, float time, float aa) { // le verre d'une rose, éclairé de derrière ; le reste : noir
    const float r = length(q), a = atan2(q.y, q.x) + rot, n = 12.f; const float k = (fract(a / eb_TAU * n) - .5f) * eb_TAU / n; const float2 p = r * float2(cos(k), sin(k));
    const int id = int(floor(a / eb_TAU * n)); // douze pétales : une alternance exacte, même au raccord
    const float pet = .115f - length((p - float2(.60f, 0.f)) * float2(.62f, 1.f)), bouton = .062f - length(p - float2(.86f, 0.f)); const float k2 = (fract(a / eb_TAU * n + .5f) - .5f) * eb_TAU / n; const float2 p2 = r * float2(cos(k2), sin(k2)); const float bou2 = .045f - length(p2 - float2(.775f, 0.f));
    const float coeur = .34f - r, penta = eb_pentacle(q / .325f) * .325f; const float grain = .55f + .9f * tripNuage(q * 9.f), plomb = smoothstep(.0f, .010f + aa, abs(fract(r * 9.f + .3f * sin(a * 5.f)) - .5f) * .11f);
    float3 c = float3(0.f); c += mix(float3(.42f, .10f, .22f), float3(.16f, .07f, .42f), float(id & 1)) * smoothstep(0.f, .012f + aa, pet) * plomb; c += float3(.62f, .36f, .11f) * smoothstep(0.f, .010f + aa, bouton); c += float3(.10f, .22f, .40f) * smoothstep(0.f, .010f + aa, bou2);
    c += float3(.60f, .25f, .13f) * smoothstep(0.f, .010f + aa, coeur) * smoothstep(.006f, .014f + aa, penta) * (1.f - .5f * r / .34f); return c * grain * (.85f + .15f * sin(time * .8f));
}
static float3 eb_autel(float2 q, float bras, float time, float aa) { // la rosace, le bouc devant elle ; une torche brûle entre ses cornes
    const float2 r = q - float2(0.f, .36f); float3 c = eb_rosace(r / 1.08f, .02f * time, time, aa) * .62f;
    const float h = eb_boucH(q, bras), e = .006f + aa; const float2 g = float2(eb_boucH(q + float2(e, 0.f), bras) - h, eb_boucH(q + float2(0.f, e), bras) - h) / e;
    if (h > .001f) {
        const float3 n = normalize(float3(-g, 1.1f)), P = float3(q, h); float3 s = float3(0.f); const float poil = .6f + .8f * tripNuage(float2(q.x * 46.f + 6.f * q.y, q.y * 11.f)); const float x = abs(q.x);
        const float3 T = float3(0.f, .47f, .30f) - P, G = float3(-1.0f, -.95f, .7f) - P, D = float3(1.0f, -.95f, .7f) - P;
        s += eb_kFeu * (.95f * saturate(dot(n, normalize(T))) / (1.f + 7.f * dot(T, T)) + .95f * saturate(dot(n, normalize(G))) / (1.f + 1.2f * dot(G, G)) + .95f * saturate(dot(n, normalize(D))) / (1.f + 1.2f * dot(D, D)));
        c = (q.y < -.32f && h < .16f ? float3(.105f, .070f, .095f) : float3(.30f, .255f, .225f)) * poil * s + float3(.25f, .12f, .20f) * pow(1.f - n.z, 3.f) * .30f;
        const float2 y = eb_rot(float2(x, q.y) - float2(.108f, .066f), -.30f) / float2(.040f, .024f); const float o = length(y); c *= smoothstep(.9f, 1.5f, o); c += mix(float3(.95f, .62f, .16f), float3(.30f, .14f, .04f), smoothstep(.2f, 1.f, o)) * smoothstep(1.f, .85f, o) * smoothstep(.16f, .30f, max(abs(y.y) * 1.1f, abs(y.x) * .45f)); // la pupille est une fente couchée
        c *= 1.f - .8f * smoothstep(.024f, .012f, length((float2(x, q.y) - float2(.040f, -.435f)) * float2(1.f, 1.5f)));
    }
    const float2 t = q - float2(0.f, .47f); const float w = t.x + .020f * sin(t.y * 22.f - time * 5.f) * max(t.y, 0.f) * 4.f; c += eb_kFeu * 1.5f * exp(-w * w * 900.f / (.35f + 1.2f * max(.22f - t.y, 0.f) / .22f)) * smoothstep(-.03f, .02f, t.y) * smoothstep(.24f, .05f, t.y); c += eb_kFeu * .16f * exp(-dot(t, t) * 9.f);
    return c;
}

static float3 eb_vitrail(float2 q, float i) {                                  // une lunette : deux lancettes, un oculus ; q : depuis la naissance
    const float2 l = float2(abs(q.x) - 84.f, q.y - 130.f); const float lan = min(eb_ogive(l, 60.f, 86.f), q.y - 34.f), ocu = 50.f - length(q - float2(0.f, 268.f)), f = max(lan, ocu); if (f < 0.f) return float3(0.f);
    const float2 g = eb_rot(q, .7853982f) / 25.f, u = abs(fract(g) - .5f); const float h = tripMotif(int2(floor(g)), uint(int(i)) + 13u);
    float3 c = h < .34f ? float3(.060f, .120f, .360f) : h < .62f ? float3(.190f, .070f, .320f) : h < .84f ? float3(.060f, .210f, .220f) : float3(.420f, .250f, .080f);
    if (q.y < 230.f) { // un saint cornu, en verre sombre
        const float2 s = float2(abs(l.x), q.y); const float corps = max(s.x - mix(38.f, 13.f, saturate((s.y - 40.f) / 100.f)), s.y - 142.f), tete = length(s - float2(0.f, 156.f)) - 14.f, corne = eb_seg(s, float2(8.f, 166.f), float2(18.f, 190.f)) - 3.f; const float d = min(min(corps, tete), corne);
        c = mix(c, mix(float3(.300f, .110f, .150f), float3(.090f, .050f, .130f), smoothstep(150.f, 60.f, s.y)), smoothstep(1.5f, -1.5f, d)); c *= smoothstep(1.2f, 3.2f, abs(d)); c += float3(.45f, .30f, .10f) * smoothstep(3.f, 1.f, abs(length(s - float2(0.f, 158.f)) - 25.f)) * step(0.f, d);
    }
    return c * smoothstep(.49f, .43f, max(u.x, u.y)) * smoothstep(0.f, 5.f, f);
}
struct eb_Peau { float3 alb, lueur; float brillant; };
static eb_Peau eb_matiere(float3 p, int mat, float extra, float3 n, float n2, float n3, float n4, float time) {
    eb_Peau m; m.alb = float3(.200f, .196f, .215f); m.lueur = float3(0.f); m.brillant = .08f;
    const float ax = abs(p.x), s = p.x < 0.f ? -1.f : 1.f, i = floor(p.z / eb_B), dz = p.z - (i + .5f) * eb_B;
    if (mat == 1 || mat == 3 || mat == 4) {
        if (ax > eb_W + 36.f && p.y > 318.f && mat != 4) { m.alb = float3(.02f); m.lueur = eb_vitrail(float2(dz, p.y - 300.f), i * 2.f + s) * (.26f + .34f * n2); m.brillant = .4f; return m; }
        const float2 q = mat == 3 ? float2(p.z, abs(n.z) > .5f ? p.y : ax * .8f + p.y * .6f) : mat == 4 ? float2(0.f, p.y) : float2(abs(n.z) > .6f ? p.x : p.z, p.y), taille = mat == 3 ? float2(96.f, 34.f) : mat == 4 ? float2(1e5f, 118.f) : float2(108.f, 54.f);
        float2 g = q / taille; g.x += .5f * fmod(abs(floor(g.y)), 2.f); const float2 f = abs(fract(g) - .5f), id = floor(g); const float h = eb_h(id.x, id.y + s * 7.f), joint = max(smoothstep(.5f - 2.4f / taille.x, .5f, f.x), smoothstep(.5f - 2.2f / taille.y, .5f, f.y));
        const float grain = mc_fbm(q * .021f + s * 5.f, 3), sale = mc_fbm(q * .0052f + s * 3.f, 3);
        m.alb = mix(m.alb, (mat == 4 ? float3(.235f, .220f, .215f) : float3(.190f, .182f, .198f)) * (.72f + .50f * h) * (.60f + .75f * grain), n2); m.alb *= 1.f - .62f * joint * n2; m.alb *= .55f + .9f * sale;
        m.alb *= 1.f - .5f * smoothstep(-120.f, -250.f, p.y); m.brillant = .10f + .20f * smoothstep(.55f, .7f, sale);
        const float coule = smoothstep(.56f, .66f, mc_fbm(float2(q.x * .030f, q.y * .0030f + 7.f), 3)) * n4 * (mat == 3 ? 0.f : 1.f); m.alb = mix(m.alb, float3(.058f, .012f, .016f), .88f * coule); m.brillant = mix(m.brillant, .9f, coule); // les murs suintent
    } else if (mat == 2) {
        const float2 g = float2(p.x, p.z) / 128.f, f = abs(fract(g) - .5f), id = floor(g); const float h = eb_h(id.x, id.y), pair = fmod(abs(id.x + id.y), 2.f), v = pow(1.f - abs(2.f * tripNuage(p.xz * .013f + h * 9.f) - 1.f), 14.f);
        float3 c = mix(float3(.022f, .020f, .027f), float3(.150f, .142f, .150f), pair) * (.7f + .5f * h) + v * (pair > .5f ? -.030f : .050f); c *= 1.f - .75f * max(smoothstep(.485f, .496f, f.x), smoothstep(.485f, .496f, f.y));
        const float zc = (floor(p.z / (2.f * eb_B)) + .5f) * 2.f * eb_B; const float2 q = float2(p.x, p.z - zc) / 330.f; const float t = length(q) < 1.05f ? eb_pentacle(q) * 330.f : 99.f, trait = smoothstep(7.f, 5.f, t); // le pentacle, un filet de laiton
        c = mix(c, float3(.42f, .29f, .13f) * (.5f + .8f * tripNuage(p.xz * .05f)), trait * n2); m.lueur = float3(.50f, .20f, .07f) * trait * n4 * (.35f + .25f * sin(time * 1.1f - length(q) * 4.f)) + float3(.10f, .035f, .012f) * exp(-t * .05f) * n4;
        m.alb = mix(m.alb * .5f, c, n2); m.brillant = mix(.35f, .95f, n2);
    } else if (mat == 5) { m.alb = extra < 23.f ? float3(.003f) : float3(.098f, .080f, .108f) * (.6f + .8f * tripNuage(p.yz * .035f)); m.brillant = extra < 23.f ? 0.f : .16f; }
    else if (mat == 6) { m.alb = float3(.50f, .42f, .29f); m.lueur = float3(.95f, .50f, .17f) * .62f * exp(-max(extra, 0.f) / 17.f); m.brillant = .3f; }
    else { m.alb = float3(.060f, .055f, .055f); m.brillant = .7f; }
    return m;
}

// Les flammes et leur halo le long d'un regard.
static float3 eb_flammes(float3 ro, float3 rd, float tmax, thread const eb_Vie& v, float n2, float n3, float pixel) {
    float s = 0.f, w = 0.f; const float j0 = floor(ro.z / eb_B); const float X = eb_X(v); const float3 ma = eb_main(v.leve);
    for (int j = 0; j < 6; ++j) for (int c = 0; c < 2; ++c) {
        const float k = c ? 1.f : -1.f, zp = (j0 + float(j)) * eb_B, i = j0 + float(j), resp = .86f + .14f * sin(v.temps * 2.3f + i * 2.f + k);
        if (n2 > .01f) {
            const float3 m = float3(k * (eb_W - 76.f), -eb_H + 96.f, zp) - ro; const float b = dot(m, rd), r2 = dot(m, m) - b * b; if (b > -60.f) w += n2 * resp * .080f * exp(-r2 / 7000.f) * smoothstep(-160.f, 60.f, tmax - b) * smoothstep(-40.f, 200.f, b);
            if (b > 0.f && r2 < 22000.f) for (int e = 0; e < 5; ++e) { const float3 x = eb_kGrappe[e], q = float3(k * (eb_W + x.x), -eb_H + x.y + 13.f, zp + x.z) - ro; const float t = dot(q, rd); if (t < 4.f || t > tmax + 10.f) continue; const float3 o = q - rd * t; const float u = 1.f / (1.f + pow(pixel * t * .42f, 2.f)); s += n2 * u * exp(-u * (dot(o.xz, o.xz) * .085f + o.y * o.y * .017f)); }
        }
        if (n3 > .01f) {
            const float s1 = i * 2.3f + k; const float3 q = float3(k * (X + ma.x), -eb_H + ma.y + 61.f, zp + .5f * eb_B + 26.f * sin(s1)) - ro; const float t = dot(q, rd), r2 = dot(q, q) - t * t; if (t < 4.f) continue;
            w += n3 * resp * .085f * exp(-r2 / 5200.f) * smoothstep(-120.f, 40.f, tmax - t); if (t < tmax + 12.f) { const float3 o = q - rd * t; const float u = 1.f / (1.f + pow(pixel * t * .42f, 2.f)); s += n3 * 1.2f * u * exp(-u * (dot(o.xz, o.xz) * .060f + o.y * o.y * .012f)); }
        }
    }
    return float3(1.f, .70f, .36f) * 1.35f * s + eb_kFeu * w;
}
// Ce qu'on voit le long d'un regard : la pierre, la boule-lanterne, les cierges, les vitraux couchés sur le sol, la brume.
static float3 eb_voir(float3 ro, float3 rd, float tmax, thread const eb_Vie& v, float n2, float n3, float n4, float3 boule, float feu, float pixel, thread float& tt) {
    float t = 6.f, extra = 0.f; int mat = 0; bool touche = false;
    for (int i = 0; i < 64; ++i) { const float d = eb_carte(ro + rd * t, v, mat, extra); if (d < .35f + .0010f * t) { touche = true; break; } t += d * .93f; if (t > tmax) break; }
    const float3 brume = float3(.0072f, .0058f, .0084f) * (1.f + .8f * n4); tt = min(t, tmax);
    float3 c = brume;
    if (touche || t <= tmax) {
        const float3 p = ro + rd * t; float3 n = eb_normale(p, v, .7f + .0010f * t); if (dot(n, rd) > 0.f) n = -n; const eb_Peau m = eb_matiere(p, mat, extra, n, n2, n3, n4, v.temps);
        int mo; float xo; const float om = saturate(.28f + eb_carte(p + n * 26.f, v, mo, xo) / 34.f) * saturate(.42f + eb_carte(p + n * 74.f, v, mo, xo) / 118.f);
        const float3 r = reflect(rd, n); c = m.alb * float3(.0130f, .0125f, .0175f) * (.6f + .4f * n.y) * om;
        { const float3 L = boule - p; const float d2 = dot(L, L); const float3 l = L / sqrt(d2); const float att = feu / (1.f + d2 / 62000.f);
          c += m.alb * float3(.80f, .88f, 1.f) * 1.6f * att * (.86f * saturate(dot(n, l)) + .14f) * mix(om, 1.f, .35f); c += float3(.76f, .85f, 1.f) * m.brillant * 1.0f * att * pow(saturate(dot(r, l)), 38.f); }
        // les cierges autour du point
        const float j = round(p.z / eb_B), i = floor(p.z / eb_B); float3 chaud = float3(0.f); float ecl = 0.f; const float3 ma = eb_main(v.leve);
        for (int k = 0; k < 4; ++k) {
            const float c1 = k & 1 ? 1.f : -1.f; const bool g = k < 2; const float force = g ? n2 : n3; if (force < .01f) continue; const float zc = g ? j * eb_B : (i + .5f) * eb_B + 26.f * sin(i * 2.3f + c1);
            const float3 q = g ? float3(c1 * (eb_W - 92.f), -eb_H + 122.f, zc) : float3(c1 * (eb_X(v) + ma.x - 6.f), -eb_H + ma.y + 64.f, zc), L = q - p; const float d2 = dot(L, L), resp = .86f + .14f * sin(v.temps * 2.3f + (g ? j : i) * 2.f + c1); const float3 l = L / sqrt(d2);
            const float a = force * resp * (1.f - smoothstep(210.f, 330.f, abs(p.z - zc))) / (1.f + d2 / 11000.f); chaud += a * (.88f * saturate(dot(n, l)) + .12f); ecl += a * pow(saturate(dot(r, l)), 24.f);
        }
        c += m.alb * eb_kFeu * 1.55f * chaud * mix(om, 1.f, .3f) + eb_kFeu * m.brillant * .55f * ecl;
        // la lune à travers les vitraux, couchée sur le sol et le mur d'en face
        if (mat != 5) for (int k = 0; k < 2; ++k) { const float s = k ? 1.f : -1.f, loin = eb_W - s * p.x, dz = p.z - .34f * loin, y = p.y + .98f * loin - 300.f; if (loin < 30.f || y < 34.f || y > 330.f) continue;
            const float iz = floor(dz / eb_B); c += (m.alb + .02f) * eb_vitrail(float2(dz - (iz + .5f) * eb_B, y), iz * 2.f + s) * 2.3f * n2 * saturate(dot(n, normalize(float3(s * .70f, .69f, -.24f)))); }
        if (mat == 2) { // le marbre mouillé rend les flammes, les vitraux et le soleil noir
            const float3 r2 = normalize(r + float3(.020f * (tripNuage(p.xz * .05f) - .5f), 0.f, .05f * (tripNuage(p.xz * .03f + 9.f) - .5f))); const float fr = m.brillant * (.22f + .78f * pow(1.f - saturate(-dot(n, rd)), 4.f));
            c += fr * .55f * eb_flammes(p + n * 2.f, r2, 3200.f, v, n2, n3, pixel * 2.f);
            const float k = ((r2.x > 0.f ? eb_W : -eb_W) - p.x) / (abs(r2.x) < 1e-3f ? 1e-3f : r2.x); const float3 q = p + r2 * k; const float iz = floor(q.z / eb_B); if (k > 0.f && q.y > 330.f && q.y < 640.f) c += fr * .5f * eb_vitrail(float2(q.z - (iz + .5f) * eb_B, q.y - 300.f), iz * 2.f + (r2.x > 0.f ? 1.f : -1.f)) * n2;
        }
        c += m.lueur; c = mix(brume, c, exp(-max(t - 250.f, 0.f) / mix(2500.f, 2100.f, n4)));
    } else if (v.brise > .01f && rd.y > .10f) c = mix(brume, eb_eclipse(rd, normalize(float3(.02f, .40f, 1.f)), .135f, v.temps), v.brise * smoothstep(.12f, .20f, rd.y));
    return c;
}

// Les obstacles et les cloisons : des pierres d'autel, un signe gravé dans chacune.
static float3 eb_pierre(float3 p, float3 n, float3 rd, float3 boule, float feu, float n2, float n3, float bordure, float time) {
    const float2 q = abs(n.z) > .6f ? p.xy : abs(n.x) > .6f ? p.zy : p.xz, taille = float2(134.f, 90.f); float2 g = q / taille; g.x += .5f * fmod(abs(floor(g.y)), 2.f);
    const float2 f = (fract(g) - .5f) * taille, id = floor(g), u = f / 31.f; const float h = eb_h(id.x, id.y), bo = min(.5f * taille.x - abs(f.x), .5f * taille.y - abs(f.y)), k = h * 4.f; float s = 9.f;
    if (length(u) < 1.35f) s = k < 1.f ? eb_pentacle(u) : k < 2.f ? min(eb_seg(u, float2(0.f, -1.f), float2(0.f, 1.f)), eb_seg(u, float2(-.55f, -.45f), float2(.55f, -.45f))) : k < 3.f ? abs(max(length(u) - .95f, .78f - length(u - float2(.42f, .10f)))) : min(abs(max(length(u - float2(0.f, .62f)), length(u + float2(0.f, .62f))) - 1.12f), abs(length(u) - .30f));
    const float trait = smoothstep(3.4f, 1.6f, s * 31.f) * n2, joint = smoothstep(4.5f, 1.5f, bo) * n2; const float2 pente = float2(sign(f.x) * smoothstep(12.f, 3.f, .5f * taille.x - abs(f.x)), sign(f.y) * smoothstep(12.f, 3.f, .5f * taille.y - abs(f.y))) * .5f * n2;
    const float3 nn = normalize(abs(n.z) > .6f ? n + float3(pente, 0.f) : abs(n.x) > .6f ? n + float3(0.f, pente.y, pente.x) : n + float3(pente.x, 0.f, pente.y));
    float3 alb = mix(float3(.23f), float3(.350f, .325f, .315f) * (.72f + .4f * h), n2) * (.50f + .85f * mc_fbm(q * .018f, 3)); alb *= (1.f - .72f * joint) * (1.f - .75f * trait);
    const float3 L = boule - p; const float d2 = dot(L, L); const float3 l = L / sqrt(d2); const float att = feu / (1.f + d2 / 62000.f);
    float3 c = alb * (float3(.015f, .014f, .020f) + eb_kFeu * .030f * n2 + float3(.80f, .88f, 1.f) * 1.6f * att * (.85f * saturate(dot(nn, l)) + .15f)) + .16f * att * pow(saturate(dot(reflect(rd, nn), l)), 26.f);
    return c + float3(.62f, .30f, .10f) * trait * n3 * (.30f + .20f * sin(time * 1.2f + h * 9.f)) + float3(.230f, .165f, .085f) * bordure;
}

// ── 1. Le couloir (niveaux 1 à 4) ───────────────────────────────────────────
static float4 enferBCouloir(TripVue v, constant TripU& t, float3 g) {
    const float3 point = v.oeil + v.regard * v.distance; const float np = tripNiveau(point, v.oeil.z, t, 150.f).x;
    const float nVis = max(np, tripNiveau(float3(0.f, 0.f, v.oeil.z + 500.f), v.oeil.z, t, 300.f).x), time = t.horloge, feu = t.boule.w > 0.f ? t.lanterne * t.feu.x : 0.f;
    const float3 oeilV = enferV(v.oeil, t), dirV = float3(v.regard.x, -v.regard.y, v.regard.z), bouleV = enferV(t.boule.xyz, t);
    const float tb = dot(bouleV - oeilV, dirV), rb = length(bouleV - oeilV - dirV * tb); const float2 cadre = abs(point.xy - t.vitre.xy);
    if ((t.boule.w > 0.f && rb < t.boule.w * 1.04f && abs(v.distance - tb) < t.boule.w * 1.2f) || (abs(point.z - t.vitre.z) < 12.f && max(cadre.x, cadre.y) < t.vitre.w + 10.f) || enferObjet(point, v.demi, t)) return float4(0.f);
    const bool paroi = v.distance >= tripParoi(v.oeil, v.regard, v.demi) * 0.97f; const float n1 = saturate(nVis), n2 = saturate(nVis - 1.f), n3 = saturate(nVis - 2.f), n4 = smoothstep(3.05f, 3.85f, nVis);
    const float3 ech = float3(eb_W / v.demi.x, -eb_H / v.demi.y, 1.f), ro = v.oeil * ech + float3(0.f, 0.f, t.chemin), rd = normalize(v.regard * ech), boule = t.boule.xyz * ech + float3(0.f, 0.f, t.chemin);
    float3 c = float3(0.f); float opaque = 0.f, tmaxLieu = v.distance; const float degage = tripDegage(v.oeil, v.regard, t);
    eb_Vie w; w.ouvre = smoothstep(.10f, 1.f, n2); w.viens = smoothstep(.05f, 1.f, n3); w.brise = n4; w.leve = .92f * n4; w.temps = time; w.ruine = 0.f;
    const bool calme = t.confort > .5f; if (calme) w.viens = w.leve = 0.f; // Confort : la nef et ses cierges, personne ne s'avance
    if (n1 > 0.002f) {
        if (!paroi) {
            float3 n = -rd; float bordure = 0.f;
            for (int i = 0; i < 2; ++i) if (t.cloison[i].w >= 0.f && abs(point.z - t.cloison[i].z) < t.baie[i].z + 24.f) {
                n = float3(0.f, 0.f, -1.f); const float2 e = abs(point.xy - t.cloison[i].xy), b = max(t.baie[i].xy, float2(1.f));
                const float o = t.cloison[i].w < 0.5f ? max(e.x - b.x, e.y - b.y) : t.cloison[i].w < 1.5f ? (length(e / b) - 1.f) * min(b.x, b.y) : (e.x / b.x + e.y / b.y - 1.f) * min(b.x, b.y);
                bordure = max(bordure, smoothstep(26.f, 4.f, abs(o)));
            }
            if (n.z > -0.99f) { if (dot(g, g) > 1e-9f) { n = normalize(g) * float3(1.f, -1.f, 1.f); if (dot(n, rd) > 0.f) n = -n; } }
            c = eb_pierre(point * ech + float3(0.f, 0.f, t.chemin), n, rd, boule, feu, n2, n3, bordure, time); c = mix(float3(.0072f, .0058f, .0084f), c, exp(-max(v.distance - 250.f, 0.f) / 2500.f));
        } else {
            c = eb_voir(ro, rd, eb_LOIN, w, n2, n3, n4, boule, feu, v.pixel, tmaxLieu);
            if (n4 > .02f && tmaxLieu >= eb_LOIN - 1.f && rd.z > .5f && rd.y < .18f) c += n4 * .55f * eb_autel((rd.xy / rd.z * eb_LOIN - float2(0.f, 110.f)) / 640.f, 0.f, time, v.pixel * eb_LOIN / 640.f); // au bout, l'idole attend
        }
        c += eb_flammes(ro, rd, min(tmaxLieu, 3600.f), w, n2, n3, v.pixel) * mix(.35f, 1.f, degage);
        // une fumée basse, de l'encens
        const float nappe = n3 * smoothstep(.02f, -.30f, rd.y) * smoothstep(200.f, 1100.f, tmaxLieu); c = mix(c, float3(.034f, .025f, .024f) * (.4f + 1.2f * tripNuage(float2(rd.x / max(-rd.y, .08f) * 1.3f + time * .04f, (ro.z / 700.f) + .6f / max(-rd.y, .08f)))), .40f * nappe * degage);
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

    c = eb_froid(max(c, 0.f)); const float reste = tripAvant(t) > 0 ? 1.f - tripQuitte(point, v.oeil.z, t) : 1.f; // on se pose : seulement là où le nouveau monde est déjà là
    return float4(c, opaque) * reste;
}

// ── 2. Le vol ───────────────────────────────────────────────────────────────
static float3 eb_volNef(float3 d, float k, float time, float px) {             // la procession : entre deux rangs de bras levés, jusqu'à l'idole
    eb_Vie w; w.ouvre = 1.f; w.viens = 1.f; w.brise = 1.f; w.leve = .92f + .08f * sin(time * 1.3f); w.temps = time; w.ruine = 0.f;
    const float3 ro = float3(34.f * sin(k * 5.f), -40.f + 150.f * k * k, 4700.f * k * (.45f + .55f * k)); float3 rd = d; rd.xy = eb_rot(rd.xy, .16f * sin(k * 4.5f)); float tt; const float3 boule = ro + float3(0.f, -60.f, 330.f);
    const float zA = 5750.f, ta = rd.z > .05f ? (zA - ro.z) / rd.z : 1e5f, tm = min(ta, 5000.f); float3 c = eb_voir(ro, rd, tm, w, 1.f, 1.f, 1.f, boule, .55f, px, tt);
    if (tt >= tm - 1.f && rd.z > .3f) { const float2 q = (ro.xy + rd.xy * ta - float2(0.f, 130.f)) / 640.f; c = mix(c, eb_autel(q, smoothstep(.45f, .95f, k), time, px * ta / 640.f), smoothstep(1.55f, 1.05f, length(q - float2(0.f, .1f))) * mix(.55f, 1.f, smoothstep(5200.f, 1800.f, ta))); }
    return (c + eb_flammes(ro, rd, min(tt, 3600.f), w, 1.f, 1.f, px)) * (1.f + .15f * k);
}
static float eb_crane(float3 q) {                                              // un crâne de 34 cm, tourné vers +z
    const float ax = abs(q.x); float f = (length((q - float3(0.f, 6.f, -5.f)) * float3(1.06f, 1.f, .88f)) - 27.f) * .94f;
    f = mc_smin(f, eb_boite(q - float3(0.f, -16.f, 7.f), float3(10.f, 13.f, 9.f)) - 5.f, 9.f); f = mc_smin(f, length(float3(ax - 17.f, q.y + 7.f, q.z - 8.f)) - 6.5f, 6.f);
    f = max(f, 8.6f - length(float3(ax - 10.6f, (q.y + 1.5f) * 1.06f, (q.z - 23.f) * .62f))); f = max(f, 4.6f - length(float3(q.x * 1.25f, (q.y + 13.f) * .72f, (q.z - 23.f) * .55f)));
    return f + (q.y < -21.f ? 1.1f * smoothstep(.0f, .8f, abs(sin(q.x * .62f)) - .1f) - .5f : 0.f) + 1.3f * smoothstep(1.4f, .3f, abs(q.y + 24.f)) * step(q.y, -20.f);
}
constant float eb_kR = 330.f, eb_kPas = 560.f;
static float eb_puits(float3 p, thread int& mat, thread float& e) {            // le puits : des niches, un crâne dans chacune, une vis de marches
    const float r = length(p.xy), a = atan2(p.y, p.x) / eb_TAU, rang = floor(p.z / 146.f), zl = p.z - (rang + .5f) * 146.f, n = a * 12.f + .5f * fmod(abs(rang), 2.f), x = (fract(n) - .5f) * eb_TAU * r / 12.f, h = eb_h(fmod(floor(n) + 24.f, 12.f), rang);
    mat = 1; e = h; float d = max(eb_kR - r, min(min(50.f - abs(x), 54.f - abs(zl)), eb_kR + 74.f - r) * .9f);
    if (r > eb_kR - 70.f) { float3 q = float3(x, 20.f - zl, eb_kR - r + 26.f); q.xz = eb_rot(q.xz, (h - .5f) * .9f); q.xy = eb_rot(q.xy, (eb_h(h, 3.f) - .5f) * .5f); const float g = length(q) - 38.f; const float f = g < 10.f ? eb_crane(q) : g; if (f < d) { d = f; mat = 4; e = q.z; } } else d = min(d, eb_kR - 58.f - r + 12.f);
    const float m = floor(a * 21.f); float zz = p.z - (m + .5f) / 21.f * eb_kPas; zz -= eb_kPas * round(zz / eb_kPas); const float al = (fract(a * 21.f) - .5f) * eb_TAU * r / 21.f;
    const float s = max(abs(zz) - 11.f, eb_kR - 104.f - r) * .72f; if (s < d) { d = s; mat = 2; e = al; }
    if (fmod(m + 42.f, 3.f) < .5f) { const float f = max(length(float2(al, r - eb_kR + 84.f)) - 5.5f, abs(zz + 30.f) - 20.f) * .9f; if (f < d) { d = f; mat = 3; e = zz + 50.f; } }
    return d;
}
static float3 eb_volPuits(float3 d, float k, float time, float px) {           // la chute, vers le pentacle de feu
    const float3 ro = float3(52.f * cos(k * 4.f), 52.f * sin(k * 4.f), 700.f + 3300.f * k * (.35f + .65f * k)); float3 rd = d; rd.xy = eb_rot(rd.xy, .5f * k + 1.3f * k * k);
    const float zF = 5300.f, tF = rd.z > .03f ? (zF - ro.z) / rd.z : 1e5f, tm = min(tF, 3600.f); float t = 4.f, e = 0.f; int mat = 0; bool ok = false;
    for (int i = 0; i < 72; ++i) { const float g = eb_puits(ro + rd * t, mat, e); if (g < .4f + .0011f * t) { ok = true; break; } t += g * .86f; if (t > tm) break; }
    const float3 brume = float3(.0075f, .0055f, .0075f); float3 c = brume; const float fond = .75f + .25f * sin(time * 1.7f);
    if (ok) {
        const float3 p = ro + rd * t; const float2 k2 = float2(1.f, -1.f) * (.5f + .0008f * t); int m1; float e1;
        float3 n = normalize(k2.xyy * eb_puits(p + k2.xyy, m1, e1) + k2.yyx * eb_puits(p + k2.yyx, m1, e1) + k2.yxy * eb_puits(p + k2.yxy, m1, e1) + k2.xxx * eb_puits(p + k2.xxx, m1, e1)); if (dot(n, rd) > 0.f) n = -n;
        const float r = length(p.xy), om = saturate(.25f + eb_puits(p + n * 22.f, m1, e1) / 29.f), g = tripNuage(float2(atan2(p.y, p.x) * 9.f, p.z * .03f)); const float2 ur = p.xy / r;
        float3 alb = mat == 4 ? float3(.46f, .40f, .30f) * (.55f + .7f * g) * smoothstep(-30.f, 12.f, e) : mat == 2 ? float3(.20f, .185f, .18f) * (.6f + .6f * g) : mat == 3 ? float3(.52f, .43f, .29f) : float3(.150f, .135f, .140f) * (.5f + .8f * g);
        float zz = p.z - atan2(p.y, p.x) / eb_TAU * eb_kPas + 55.f; zz -= eb_kPas * round(zz / eb_kPas); const float3 L = float3(ur * (eb_kR - 84.f - r), -zz); const float d2 = dot(L, L); // la vis de cierges
        const float3 F = float3(0.f, 0.f, 1.f), lu = -rd; c = alb * (eb_kFeu * (1.9f / (1.f + d2 / 9000.f) * (.75f * saturate(dot(n, L / sqrt(d2 + 1.f))) + .25f)) + float3(.80f, .88f, 1.f) * .55f * saturate(dot(n, lu)) / (1.f + t * t / 90000.f) + float3(1.f, .46f, .20f) * .55f * fond * exp(-(zF - p.z) / 1300.f) * (.3f + .7f * saturate(dot(n, F)))) * om;
        if (mat == 3) c += float3(.95f, .50f, .17f) * .55f * exp(-max(e, 0.f) / 15.f); c = mix(brume, c, exp(-t / 1700.f));
    } else if (tF < 3600.f) { const float2 q = (ro.xy + rd.xy * tF) / (eb_kR * .94f); const float s = eb_pentacle(eb_rot(q, .25f * time)); c = (float3(1.f, .56f, .24f) * smoothstep(.030f, .012f, s) + float3(.75f, .30f, .12f) * .55f * exp(-s * 11.f)) * fond * (.6f + .6f * tripNuage(q * 5.f + time * .4f)) * mix(.4f, 1.f, exp(-tF / 2600.f)); }
    float s = 0.f, w = 0.f; const float i0 = floor(ro.z / (eb_kPas / 7.f));
    for (int i = 0; i < 30; ++i) { const float j = i0 + float(i), an = (fmod(j, 7.f) * 3.f + .5f) / 21.f * eb_TAU, z0 = (floor(j / 7.f) * 21.f + fmod(j, 7.f) * 3.f + .5f) / 21.f * eb_kPas - 60.f; const float3 q = float3((eb_kR - 84.f) * cos(an), (eb_kR - 84.f) * sin(an), z0) - ro; const float b = dot(q, rd); if (b < 6.f) continue; const float r2 = dot(q, q) - b * b, u = 1.f / (1.f + pow(px * b * .42f, 2.f));
        w += .045f * exp(-r2 / 1600.f) * smoothstep(-80.f, 30.f, t - b); if (b < t + 8.f) s += u * exp(-u * r2 * .035f) * exp(-b / 2600.f); }
    c += float3(1.f, .70f, .36f) * 1.1f * s + eb_kFeu * w; return c;
}
// La mer : des centaines de fidèles, de l'encre jusqu'aux genoux, tournés vers le soleil noir. Devant lui se dresse le grand prêtre.
static float3 eb_fidelePlace(float2 id, float3 ro, float time) { const float h = eb_h(id.x, id.y); return float3((id.x + .5f + .34f * (h - .5f)) * 250.f, -64.f + 9.f * sin(time * .8f + h * 9.f), (id.y + .5f + .30f * (eb_h(id.y, id.x) - .5f)) * 330.f); }
static float eb_foule(float3 p, float leve, float time, thread float& h) { const float2 id = floor(float2(p.x / 250.f, p.z / 330.f)); h = eb_h(id.x, id.y); const float3 q = p - eb_fidelePlace(id, float3(0.f), time); const float g = eb_boite(q - float3(0.f, 200.f, 0.f), float3(76.f, 214.f, 82.f)); const float2 b = float2(125.f, 165.f) - abs(p.xz - (id + .5f) * float2(250.f, 330.f)); return min(g < 14.f ? eb_corps(float3(-q.z, q.y, q.x), h, leve) : g, max(min(b.x, b.y) + 5.f, 12.f)); }
static float3 eb_volMer(float3 d, float k, float time, float px) {
    const float3 ro = float3(70.f * sin(time * .2f), 470.f + 130.f * k, 1300.f * k + 60.f * time), so = normalize(float3(0.f, .350f, 1.f)); const float fin = smoothstep(.66f, 1.f, k), R = .098f + 2.8f * fin * fin * fin, leve = smoothstep(.22f, .62f, k); const float2 g = d.xy / max(d.z, .10f);
    float3 c = eb_eclipse(d, so, R, time);
    if (d.z > .1f && g.y < .75f && g.y > -.25f) { // le grand prêtre, à contre-jour : ses cornes portent le soleil noir, ses bras s'ouvrent
        const float2 q = float2(abs(g.x), g.y) / .25f; const float bras = smoothstep(.10f, .55f, k);
        float f = mc_smin(max(q.x - (.150f + .46f * pow(saturate((.72f - q.y) / 1.0f), 1.3f) + .008f * sin(q.y * 30.f + q.x * 60.f)), q.y - .72f), eb_seg(q, float2(0.f, .67f), float2(.150f, .640f)) - .080f, .04f); // la chape
        f = mc_smin(f, (length((q - float2(0.f, .895f)) / float2(.082f, .115f)) - 1.f) * .082f, .02f); f = mc_smin(f, (length((q - float2(0.f, .800f)) / float2(.050f, .100f)) - 1.f) * .050f, .02f); f = min(f, eb_seg(q, float2(.06f, .925f), float2(.205f, .880f)) - .026f * smoothstep(.24f, .10f, q.x));
        { const float2 e = q - float2(0.f, 1.40f); const float u = (atan2(e.y, e.x) + 1.5707963f) / 2.70f; if (u < 1.f) f = mc_smin(f, abs(length(e) - .475f) - mix(.050f, .004f, pow(saturate(u), .7f)) * (1.f + .10f * sin(u * 70.f)), .015f); }
        const float2 ep = float2(.155f, .640f), co = mix(float2(.27f, .32f), float2(.50f, .70f), bras), ma = mix(float2(.10f, .18f), float2(.73f, 1.04f), bras); float g1 = mc_smin(eb_seg(q, ep, co) - .062f, eb_seg(q, co, ma) - .040f, .03f);
        for (int i = 0; i < 4; ++i) { const float a = mix(1.2f, .15f, float(i) / 3.f) + .5f * (1.f - bras); g1 = mc_smin(g1, eb_seg(q, ma, ma + .115f * float2(cos(a), sin(a))) - .011f, .012f); }
        { const float x = saturate((q.x - ep.x) / max(co.x - ep.x + .10f, .05f)), haut = mix(ep.y, co.y + .04f, x); g1 = mc_smin(g1, max(abs(q.x - .5f * (ep.x + co.x + .10f)) - .5f * (co.x + .10f - ep.x), max(q.y - haut, haut - q.y - (.12f + .34f * x) * (.4f + .6f * bras) - .015f * sin(q.x * 50.f))), .03f); } f = mc_smin(f, g1, .03f);
        const float aa = .010f + 2.f * px / .25f, dans = 1.f - smoothstep(-aa, aa, f); c = mix(c, float3(.0065f, .0050f, .0080f) + float3(1.f, .72f, .48f) * .34f * smoothstep(-.024f, .004f, f) * smoothstep(-.1f, .9f, q.y), dans * smoothstep(-.14f, .06f, q.y));
        const float y = length((eb_rot(q - float2(.036f, .905f), -.35f)) * float2(1.f, 2.2f)); c += float3(1.f, .66f, .24f) * smoothstep(.36f, .56f, k) * (smoothstep(.022f, .010f, y) + .22f * exp(-y * 30.f)) * dans;
    }
    float t = 60.f, h = 0.f; bool ok = false; const float tE = d.y < -.002f ? ro.y / -d.y : 1e5f, tm = min(tE, 4600.f); const float t0 = d.y < .02f ? max((ro.y - 420.f) / max(-d.y, .004f), 60.f) : 1e5f; t = t0;
    for (int i = 0; i < 60 && t < tm; ++i) { const float f = eb_foule(ro + d * t, leve, time, h); if (f < .5f + .0012f * t) { ok = true; break; } t += f * .90f; }
    const float reste = 1.f - smoothstep(.80f, .96f, k); const float3 loin = float3(.050f, .034f, .036f) * (.5f + .7f * exp(-abs(g.x) * 1.6f));
    if (ok) {
        const float3 p = ro + d * t; const float2 e = float2(1.f, -1.f) * (.8f + .001f * t); float h1; const float3 n = normalize(e.xyy * eb_foule(p + e.xyy, leve, time, h1) + e.yyx * eb_foule(p + e.yyx, leve, time, h1) + e.yxy * eb_foule(p + e.yxy, leve, time, h1) + e.xxx * eb_foule(p + e.xxx, leve, time, h1));
        const float3 q = p - eb_fidelePlace(floor(float2(p.x / 250.f, p.z / 330.f)), ro, time), m = eb_main(leve), F = float3(0.f, m.y + 62.f, 46.f) - q; const float d2 = dot(F, F);
        float3 s = float3(.060f, .050f, .066f) * (float3(1.f, .76f, .55f) * 1.3f * pow(saturate(dot(n, normalize(float3(0.f, .55f, .85f)))), 1.4f) + float3(1.f, .68f, .34f) * 2.0f * (.8f * saturate(dot(n, F / sqrt(d2))) + .2f) / (1.f + d2 / 5200.f)); s += float3(1.f, .72f, .50f) * .16f * pow(1.f - saturate(-dot(n, d)), 3.f) * saturate(n.y + .4f);
        c = mix(loin, s, exp(-t / 2600.f));
    } else if (tE < 1e4f) { // l'encre, et ce qu'elle rend
        const float vg = 1.4f / (1.f + tE * .0011f); const float3 p = ro + d * tE; const float2 u = p.xz * .011f + float2(time * .10f, -time * .16f); const float a = tripNuage(u), b = tripNuage(u + float2(.08f, .0f)), e = tripNuage(u + float2(0.f, .08f)); const float3 r = normalize(reflect(d, normalize(float3((a - b) * vg, 1.f, (a - e) * vg)))); const float fr = .10f + .90f * pow(1.f - saturate(-d.y), 5.f);
        c = mix(loin, float3(.0060f, .0045f, .0070f) + fr * .9f * eb_eclipse(float3(r.x, abs(r.y), r.z), so, min(R, .3f), time), exp(-tE / 4200.f)); t = tE;
    } else t = 1e5f;
    // les cierges : rangée après rangée, avec leur traînée dans l'encre ; au loin, une rangée sur quatre
    float s = 0.f, w = 0.f, tr = 0.f; const float base = floor(ro.z / 330.f); const float3 m = eb_main(leve);
    if (d.z > .1f) for (int j = 0; j < 26; ++j) {
        const float row = j < 14 ? base + float(j) : (floor(base / 4.f) + float(j - 11)) * 4.f + 3.f; const float zj = (row + .5f) * 330.f, tj = (zj - ro.z) / d.z; if (tj < 40.f) continue; const float col = floor((ro.x + d.x * tj) / 250.f);
        const float3 q = eb_fidelePlace(float2(col, row), ro, time) + float3(0.f, m.y + 62.f, 46.f) - ro; const float b = dot(q, d); const float3 o = q - d * b; const float r2 = dot(o, o), u = 1.f / (1.f + pow(px * b * .45f, 2.f)), f = exp(-b / 4200.f) * (j < 14 ? 1.f : .8f * smoothstep(4400.f, 5400.f, b));
        if (b < t + 50.f) s += f * u * exp(-u * (dot(o.xz, o.xz) * .038f + o.y * o.y * .0085f)); w += f * .075f * exp(-r2 / 3600.f); const float3 qm = float3(q.x, -q.y - 2.f * ro.y, q.z); const float bm = dot(qm, d); const float3 om = qm - d * bm; tr += f * .10f * exp(-(om.x * om.x * .006f + om.y * om.y * .00022f)) * step(d.y, 0.f);
    }
    c += (float3(1.f, .74f, .40f) * 1.9f * s + float3(1.f, .66f, .32f) * (w + (ok ? 0.f : tr))) ; c = mix(float3(0.f), c, d.y < .02f || k < .8f ? reste : 1.f);
    return c;
}
// Le matin : la même nef, en ruine depuis longtemps. L'herbe a poussé, la brume se lève, plus rien ne brûle.
static float3 eb_aube(float3 d, float time, float avance) {
    eb_Vie w; w.ouvre = 1.f; w.viens = 0.f; w.brise = 1.f; w.leve = 0.f; w.temps = time; w.ruine = 1.f; const float3 ro = float3(30.f * sin(time * .11f), -84.f + 60.f * avance, 1500.f * avance + 26.f * time + 200.f), so = normalize(float3(.20f, .20f, 1.f));
    const float2 g = d.xy / max(d.z + .15f, .25f); float3 ciel = mix(float3(.390f, .315f, .255f), ENFER_AUBE * 1.25f, smoothstep(-.05f, .62f, d.y)) * (.84f + .32f * mc_fbm(float2(g.x * 1.1f + time * .012f, g.y * 2.6f), 3)); ciel += float3(.42f, .31f, .20f) * exp(-(1.f - dot(d, so)) * 30.f) + float3(.30f, .24f, .17f) * exp(-(1.f - dot(d, so)) * 260.f);
    for (int i = 0; i < 6; ++i) { const float h = eb_h(float(i), 5.f); float2 q = g - float2(-.9f + fract(h + time * .016f) * 1.8f, .30f + .13f * eb_h(float(i), 8.f) + .02f * sin(time * .5f + h * 9.f)); q /= .017f + .012f * h; q.x = abs(q.x); ciel = mix(ciel, float3(.05f, .055f, .06f), .75f * smoothstep(.16f, .05f, abs(q.y - q.x * (.42f + .40f * sin(time * 5.f + h * 30.f)) + .25f * q.x * q.x)) * step(q.x, 1.1f)); } // des martinets
    const float3 horizon = mix(float3(.330f, .280f, .235f), float3(.44f, .34f, .25f), saturate(d.x * .6f + .5f)); float t = 8.f, x = 0.f; int mat = 0; bool ok = false;
    for (int i = 0; i < 60; ++i) { const float f = eb_carte(ro + d * t, w, mat, x); if (f < .5f + .0012f * t) { ok = true; break; } t += f * .90f; if (t > 4600.f) break; }
    if (!ok) return mix(ciel, horizon, smoothstep(.10f, -.12f, d.y) * .8f);
    const float3 p = ro + d * t; float3 n = eb_normale(p, w, .9f + .0014f * t); if (dot(n, d) > 0.f) n = -n; int m1; float x1; const float om = saturate(.30f + eb_carte(p + n * 34.f, w, m1, x1) / 46.f), vert = mc_fbm(float2(p.z + p.x, p.y) * .011f, 3);
    float3 alb = mat == 2 ? mix(float3(.075f, .135f, .036f), float3(.210f, .215f, .075f), tripNuage(p.xz * .09f)) * (.6f + .7f * tripBruit(float2(p.x * .55f, p.z * .16f))) : float3(.300f, .275f, .245f) * (.6f + .6f * tripNuage(float2(p.z + p.x, p.y) * .035f)); if (mat != 2) alb = mix(alb, float3(.052f, .100f, .028f) * (.6f + .8f * tripBruit(p.zy * .16f)), smoothstep(.50f, .60f, vert + .22f * saturate(n.y))); // la pierre, le lierre
    float3 c = alb * (ENFER_AUBE * 2.0f * (.45f + .55f * n.y) * om + float3(1.20f, .84f, .52f) * 1.35f * saturate(dot(n, so) * .75f + .25f) * mix(om, 1.f, .4f)); c += float3(.55f, .40f, .27f) * .35f * pow(1.f - saturate(-dot(n, d)), 3.f) * saturate(dot(d, so)); // le contre-jour
    const float bas = saturate((-150.f - p.y) / 110.f) * (.45f + .7f * tripNuage(float2(p.x * .004f + time * .05f, p.z * .003f))); return mix(c, horizon, saturate(1.f - exp(-max(t - 300.f, 0.f) / 2700.f) + .38f * bas * smoothstep(300.f, 1300.f, t)));
}

// Les deux montants de pierre encadrent la rosace. Les vitraux restent en retrait.
static float3 eb_trone(float2 q, float bras, float time, float aa) {
    const float x = abs(q.x);
    const float2 cote = float2(x - 1.51f, q.y + .80f);
    const float grain = tripNuage(q * 7.f);
    float3 fond = float3(.027f, .017f, .042f) * (.4f + grain) + eb_vitrail(cote * 228.f, 1.f) * .32f;
    const float arcade = abs(eb_ogive(cote - float2(0.f, .90f), .69f, 1.03f));
    fond += float3(.091f, .055f, .064f) * (1.f - smoothstep(.015f, .038f + aa, arcade));
    const float bord = abs(x - .83f) - .065f;
    const float f = max(bord, q.y - .59f + .22f * abs(x - .83f) / .065f);
    const float3 pierre = float3(.22f, .128f, .082f) * (.3f + .5f * grain) * (.7f + .25f * cos(x * 106.f));
    fond = mix(fond, pierre, 1.f - smoothstep(-aa, aa, f));
    fond += float3(.31f, .17f, .072f) * exp(-abs(f) * 112.f);
    float3 idole = eb_autel(q, bras, time, aa);
    const float masque = 1.f - smoothstep(.0f, .006f, eb_boucH(q, bras));
    idole += fond * masque;
    const float accoudoir = max(abs(x - .80f) - .20f, q.y + .85f + .12f * abs(x - .80f));
    return mix(idole, pierre + float3(.36f,.20f,.086f) * exp(-abs(accoudoir) * 60.f), 1.f - smoothstep(-aa, aa, accoudoir));
}

// Les actes se recouvrent brièvement. La lumière de l'aube n'arrive qu'au retour.
static float3 eb_vol(float3 d, float u, float time, float px) {
    float3 c = float3(0.f);
    if (u < .29f) c = eb_volNef(d, u / .29f, time, px);
    if (u > .25f && u < .55f) {
        const float3 puits = eb_volPuits(d, (u - .25f) / .30f, time, px);
        c = mix(c, puits, smoothstep(.25f, .29f, u));
    }
    if (u > .51f && u < .81f) {
        const float3 mer = eb_volMer(d, (u - .51f) / .30f, time, px);
        c = mix(c, mer, smoothstep(.51f, .55f, u));
    }
    if (u > .735f) {
        const float bras = smoothstep(.76f, .925f, u);
        const float zoom = mix(2.62f, 2.40f, bras);
        const float2 q = d.xy / max(d.z, .20f) * zoom - float2(0.f, .08f);
        const float3 autel = eb_trone(q, bras, time, px * zoom);
        c = mix(c, autel, smoothstep(.735f, .81f, u));
    }
    return c;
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
    const float3 c = eb_froid(max(mix(aube < 0.999f ? eb_vol(d, saturate(t.envol), t.horloge, v.pixel) : float3(0.f), aube > 0.001f ? eb_aube(d, t.horloge, 0.f) : float3(0.f), aube), 0.f));
    return float4(c * a, a);
}
