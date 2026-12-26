// DubKingston.metal : Kingston, la nuit. Une rue de tôles peintes et de fresques, des ampoules, un mur d'enceintes, la foule qui
// danse. En vol : on quitte la rue, on passe au-dessus de la fête jusqu'au caisson, on rase le sillon d'un disque géant, et le
// jour se lève sur les toits. Couloir en centimètres, y vers le bas ; dehors en mètres, y vers le haut.
// Le garde-fou du rouge blanchit ce qui a r > 0,55 (r+v+b) : les chauds restent autour de (1, 0,65, 0,2).
constant float kg_tau = 6.2831853f;
constant float3 kg_Or = float3(.980f, .640f, .160f), kg_Vert = float3(.060f, .470f, .160f), kg_Braise = float3(.800f, .400f, .260f), kg_Lampe = float3(1.000f, .690f, .320f);
constant float3 kg_Peintures[6] = {float3(.050f, .420f, .430f), float3(.760f, .530f, .140f), float3(.620f, .300f, .330f), float3(.110f, .420f, .170f), float3(.090f, .210f, .500f), float3(.620f, .550f, .420f)};
static float2 kg_rot(float2 p, float a) { const float c = cos(a), s = sin(a); return float2(c * p.x - s * p.y, s * p.x + c * p.y); }
static float kg_seg(float2 p, float2 a, float2 b) { const float2 v = p - a, w = b - a; return length(v - w * saturate(dot(v, w) / dot(w, w))); }
// L'indice est entier. Une division flottante par trois peut changer la couleur après troncature sous Direct3D.
static float3 kg_rasta(float k) { const int i = int(abs(k)) % 3; return i == 0 ? kg_Vert : i == 1 ? kg_Or * .85f : kg_Braise * .85f; }
static float kg_etoile(float2 p) { const float a = atan2(p.x, -p.y), s = kg_tau / 5.f, b = abs(fract(a / s + .5f) - .5f) * s; return length(p) * (cos(b) + 1.45f * sin(b)); } // 1 au bout des branches

// ── Les enceintes ───────────────────────────────────────────────────────────
// Un haut-parleur de face. q : en rayons ; pousse : le mouvement de la membrane ; L : vers la lumière, z vers nous.
static float4 kg_membrane(float2 q, float pousse, float3 L, float3 teinte, float px) {
    const float r = length(q); if (r > 1.f + px) return float4(0.f);
    const float2 u = q / max(r, 1e-3f); float3 n, base; float ao = 1.f, lisse = .10f;
    if (r > .90f) { n = float3(u * (r - .95f) * 16.f, 1.f); base = mix(float3(.200f, .190f, .210f), teinte, .45f); lisse = .45f; }
    else if (r > .75f) { n = float3(u * (r - .825f) * 17.f, 1.f); base = float3(.040f, .038f, .046f); lisse = .22f; }
    else if (r > .27f) { n = float3(-u * (.95f - .45f * pousse), 1.f); base = mix(float3(.075f, .066f, .064f), teinte * .34f, .5f) * (1.f + .22f * sin(r * 95.f) * smoothstep(.03f, .006f, px)); ao = mix(.38f, 1.f, smoothstep(.27f, .75f, r)) * (1.f + .30f * pousse); }
    else { n = float3(u * r * 4.2f, 1.f); base = teinte * .80f; lisse = .45f; }
    n = normalize(n); const float spec = pow(saturate(dot(n, normalize(L + float3(0.f, 0.f, 1.f)))), 24.f);
    return float4(base * ao * (.24f + 1.20f * saturate(dot(n, L))) + float3(.90f, .80f, .65f) * spec * lisse, 1.f - smoothstep(1.f - px, 1.f + px, r));
}
// Un mur de caissons peints : un rang de graves, un rang de médiums par deux, un rang de pavillons.
static float3 kg_enceintes(float2 p, float2 pas, float pousse, float3 L, float grain) {
    const float2 k = floor(p / pas), f = (fract(p / pas) - .5f) * pas; const float petit = min(pas.x, pas.y), h = tripHash(k + 5.f), b = min(pas.x * .5f - abs(f.x), pas.y * .5f - abs(f.y));
    const int sorte = (int(abs(k.y)) + 8) % 3; const float3 t = kg_rasta(k.x + k.y); const float usure = tripBruit(p * (9.f / petit) + h * 31.f);
    float3 c = mix(t * .52f, float3(.026f, .023f, .027f), h > .5f ? .80f : .08f) * (.35f + .75f * L.z) * (.72f + .40f * usure);
    c = mix(c, float3(.170f, .125f, .085f), smoothstep(.055f * petit, .015f * petit, b) * smoothstep(.45f, .70f, usure)); // les arêtes, usées par les tournées
    float4 m;
    if (sorte == 0) m = kg_membrane(f / (petit * .455f), pousse, L, t, grain / (petit * .455f));
    else if (sorte == 1) { const float R = min(pas.x * .225f, pas.y * .42f); m = kg_membrane(float2(abs(f.x) - pas.x * .245f, f.y) / R, pousse * .6f, L, kg_Or, grain / R); }
    else {
        const float w = pas.x * .25f; const float2 q = float2((fract(f.x / w) - .5f) * w, f.y) / float2(w * .42f, pas.y * .34f); const float d = max(abs(q.x), abs(q.y)), px = grain / (w * .42f);
        m = float4(mix(float3(.600f, .540f, .440f) * (.22f + .75f * saturate(.5f + q.y * .5f)), float3(.005f), smoothstep(1.f, .30f, d)), 1.f - smoothstep(1.f - px, 1.f + px, d));
    }
    c = mix(c, m.rgb, m.a);
    return c * (1.f - .93f * (1.f - smoothstep(petit * .006f, petit * .020f + grain, b)));
}

// ── La foule ────────────────────────────────────────────────────────────────
// De dos, bras levés, sur le temps. p : mètres, y depuis le sol ; rend la distance, négative dedans.
static float kg_foule(float2 p, float graine, float t) {
    if (p.y > 2.70f) return p.y - 2.55f;
    float d = 1e3f; const float k0 = floor(p.x / .68f);
    for (int i = -1; i <= 1; ++i) {
        const float k = k0 + float(i), a = tripHash(float2(k, graine)), b = tripHash(float2(k + 9.f, graine * 1.7f)), bat = t * 1.16667f + a * .14f;
        const float penche = .10f * sin(kg_tau * .5f * bat + a * 2.f), H = 1.36f + .26f * b + .080f * abs(sin(kg_tau * .5f * bat));
        const float2 q = p - float2((k + .5f + .28f * (a - .5f)) * .68f, 0.f), tete = float2(penche * .7f, H + .14f);
        d = min(d, length((q - tete) * float2(1.08f, .92f)) - .112f);
        if (a > .58f) d = min(d, length((q - tete - float2(0.f, .095f)) * float2(.78f, 1.05f)) - .135f); // le bonnet
        else if (b > .45f) for (int j = 0; j < 3; ++j) { const float w = float(j) - 1.f; d = min(d, kg_seg(q - tete, float2(w * .07f, .06f), float2(w * .15f + penche * .5f, -.34f)) - .030f); } // les dreadlocks
        d = min(d, min(kg_seg(q, float2(penche * .5f - .14f, H - .16f), float2(penche * .5f + .14f, H - .16f)) - .080f, kg_seg(q, float2(penche * .4f, H - .24f), float2(0.f, .3f)) - .185f));
        for (int j = 0; j < 2; ++j) {
            const float s = j ? 1.f : -1.f; if (fract(a * 7.3f + float(j) * .43f) < .42f) continue;
            const float v = .13f * sin(kg_tau * .5f * bat + b * 5.f); const float2 ep = float2(penche * .5f + s * .19f, H - .14f), coude = ep + float2(s * .15f + v * .4f, .20f), main = coude + float2(-s * .05f + v, .33f);
            d = min(d, min(min(kg_seg(q, ep, coude) - .046f, kg_seg(q, coude, main) - .036f), length(q - main) - .052f));
        }
    }
    return d;
}

// ── Le ciel et la ville ─────────────────────────────────────────────────────
constant float3 kg_Lune = float3(-.4213f, .4715f, .7748f);
static float3 kg_ciel(float3 rd, float temps, float aube, float pixel) {
    const float y = max(rd.y, 0.f), az = atan2(rd.x, rd.z), nuages = tripNuage(rd.xz / (y + .17f) * 1.05f + temps * .010f);
    float3 c = mix(float3(.150f, .088f, .100f), float3(.012f, .022f, .066f), smoothstep(0.f, .40f, y)) + float3(.120f, .078f, .066f) * smoothstep(.45f, .85f, nuages) * exp(-y * 3.2f);
    const float2 q = float2(az, rd.y) * 52.f, k = floor(q); const float h = tripHash(k + 17.f), r = length(q - k - .5f - (float2(fract(h * 71.f), fract(h * 37.f)) - .5f) * .6f), large = max(.050f, pixel * 52.f);
    c += float3(.75f, .80f, 1.f) * step(.80f, h) * exp(-r * r / (large * large)) * .9f * smoothstep(.10f, .32f, y) * (1.f - smoothstep(.4f, .7f, nuages));
    const float m = acos(clamp(dot(rd, kg_Lune), -1.f, 1.f)); c += float3(.62f, .60f, .52f) * (1.f - smoothstep(.036f, .036f + pixel * 2.f, m)) * (.72f + .28f * tripBruit(rd.xy * 90.f)) + float3(.070f, .080f, .110f) * exp(-m * 5.5f);
    if (aube > 0.f) {
        const float s = acos(clamp(dot(rd, normalize(float3(.05f, .175f, 1.f))), -1.f, 1.f)); float3 j = mix(float3(.780f, .440f, .230f), float3(.070f, .190f, .400f), smoothstep(.02f, .50f, y));
        j = mix(j, float3(.880f, .500f, .330f) * .9f, smoothstep(.42f, .78f, nuages) * exp(-y * 1.6f) * .75f) + float3(1.f, .74f, .36f) * (1.8f * (1.f - smoothstep(.040f, .044f, s)) + .50f * exp(-s * 6.f)); c = mix(c, j, aube);
    }
    const float crete = .050f + .110f * tripNuage(float2(az * 2.1f + 4.f, 1.f)) + .018f * tripNuage(float2(az * 11.f, 7.f)); // les Blue Mountains, piquées de lumières
    const float mont = 1.f - smoothstep(crete - pixel, crete + pixel, rd.y);
    if (mont > 0.f) {
        const float2 g = float2(az * 95.f, rd.y * 120.f), kg = floor(g); const float hg = tripHash(kg + 3.f), rg = length(g - kg - .5f), lg = max(.16f, pixel * 100.f);
        c = mix(c, mix(float3(.024f, .032f, .062f), float3(.120f, .135f, .230f), aube) + kg_Lampe * step(.72f + 3.2f * max(rd.y, 0.f), hg) * exp(-rg * rg / (lg * lg)) * .75f * (1.f - aube), mont);
    }
    return c;
}
// Distance à la ville. mat : 0 sol, 1 façade, 2 tôle, 3 manguier, 4 citerne, 5 poteau ; maison : le point dans sa parcelle, son numéro, sa hauteur.
static float kg_ville(float3 p, thread int& mat, thread float4& maison) {
    float d = p.y; mat = 0; const float cote = p.x < 0.f ? -1.f : 1.f, ax = abs(p.x) - 5.2f; const float2 pas = float2(11.f, 10.f);
    const float2 q = float2(max(ax, .01f), p.z + cote * 3.1f), k = floor(q / pas), f = float2(ax, q.y) - (k + .5f) * pas; const float h = tripHash(k + cote * 37.f), h2 = fract(h * 61.7f), h3 = fract(h * 17.3f);
    const float limite = max(max(min(ax < 0.f ? 1e3f : pas.x * .5f - abs(f.x), pas.y * .5f - abs(f.y)) + .70f, .95f - ax), p.y - 7.9f), // au milieu de la rue et au-dessus des toits, rien : grands pas
        haut = 2.9f + 2.7f * step(.66f, h2) + .5f * h3; maison = float4(f, h, haut);
    if (h < .20f) {
        const float3 c = float3(f.x, p.y - 4.4f, f.y); const float a = (min(length(c * float3(1.f, 1.25f, 1.f)) - 2.7f, length(c - float3(1.5f, -.6f, 1.1f)) - 1.8f) + .55f * (tripBruit(p.xy * 1.9f + p.z) + tripBruit(p.zy * 2.1f + 7.f) - 1.f)) * .74f, tronc = max(length(f) - .20f, p.y - 4.f);
        if (min(a, tronc) < d) { d = min(a, tronc); mat = 3; }
    } else {
        const float2 demi = float2(3.5f + .9f * h2, 3.3f + .8f * h3); const float3 b = float3(abs(f.x) - demi.x, p.y - haut, abs(f.y) - demi.y);
        const float mur = length(max(b, 0.f)) + min(max(b.x, max(b.y, b.z)), 0.f); if (mur < d) { d = mur; mat = 1; }
        if (h2 < .66f) { const float t = max(max((p.y - haut - max((demi.x + .5f - abs(f.x)) * .34f, 0.f)) * .94f, haut - .12f - p.y), max(b.x - .5f, b.z - .4f)); if (t < d) { d = t; mat = 2; } }
        else { const float c = max(length(f - float2(1.2f, -.8f)) - .78f, abs(p.y - haut - .85f) - .85f); if (c < d) { d = c; mat = 4; } }
    }
    const float poteau = max(length(float2(ax + .55f, (fract(p.z / 20.f + .25f * cote) - .5f) * 20.f)) - .11f, p.y - 7.6f); if (poteau < d) { d = poteau; mat = 5; }
    return min(d, limite);
}
// Guirlandes d'ampoules et fanions tendus d'un toit à l'autre. rgb : lumière et tissu ; a : ce que le tissu cache.
static float4 kg_guirlandes(float3 o, float3 rd, float tMax, float temps, float pixel, float nuit) {
    float3 c = float3(0.f); float vu = 1.f; if (rd.z < .05f) return float4(0.f);
    const float k0 = floor(o.z / 7.f) + 1.f;
    for (int i = 0; i < 9; ++i) {
        const float k = k0 + float(i), t = (k * 7.f - o.z) / rd.z; if (t > tMax) break;
        const float a = tripHash(float2(k, 3.f)), x = o.x + rd.x * t, y = o.y + rd.y * t; if (abs(x) > 5.6f || y < 3.4f || y > 7.6f) continue;
        const float yc = 4.55f + 1.1f * a + .050f * x * x + .05f * sin(temps * .8f + k), g = t * pixel, brume = exp(-t * .012f);
        const float fil = (1.f - smoothstep(.012f, .012f + g * 1.5f, abs(y - yc))) * saturate(.02f / max(g, .005f)); c += vu * fil * float3(.010f); vu *= 1.f - fil;
        if (fract(a * 5.f) > .45f) { // fanions vert, or, noir
            const float u = x / .46f, ku = floor(u), b = yc - y, l = (.20f * (1.f - b / .42f)) - abs(u - ku - .5f + .10f * b * sin(temps * 1.7f + ku)) * .46f; const float m = smoothstep(-g, g, l) * step(0.f, b); const int s = int(abs(ku)) % 3;
            c += vu * m * (s == 0 ? kg_Vert : s == 1 ? kg_Or * .8f : float3(.022f)) * mix(.95f, .22f + .30f * (1.f - b / .42f), nuit) * brume; vu *= 1.f - m;
        } else {
            const float u = x / .80f, ku = floor(u), r = length(float2((u - ku - .5f) * .80f, y - yc + .10f)), h = tripHash(float2(ku, k)), rb = .060f + g * .9f;
            const float3 teinte = h < .55f ? kg_Lampe : h < .72f ? kg_Vert * 1.7f : h < .88f ? kg_Or : float3(.35f, .55f, .95f);
            c += vu * teinte * nuit * (2.6f * exp(-r * r / (rb * rb)) * (.0036f / (rb * rb)) + .15f * exp(-r * 4.6f)) * brume;
        }
    }
    return float4(c, 1.f - vu);
}
static float3 kg_rue(float3 d, float3 oeil, float temps, float aube, float pixel) {
    const float3 rd = normalize(float3(d.x, -d.y, d.z)); const float fin = 170.f, nuit = 1.f - aube; float t = .25f; int mat = 0; float4 m = float4(0.f); bool touche = false;
    if (oeil.y > 8.f) t = rd.y > -.004f ? fin + 1.f : (oeil.y - 8.f) / -rd.y;
    for (int i = 0; i < 40 && t < fin; ++i) {
        const float3 p = oeil + rd * t; if (p.y > 8.1f && rd.y > 0.f) { t = fin + 1.f; break; }
        const float e = kg_ville(p, mat, m); if (e < .010f + t * pixel * .9f) { touche = true; break; } t += max(e * .95f, t * .0030f);
    }
    float3 c = float3(0.f); if (!touche) c = kg_ciel(rd, temps, aube, pixel); const float3 brume = mix(float3(.090f, .060f, .076f), float3(.520f, .330f, .240f), aube);
    if (touche) {
        const float3 p = oeil + rd * t; const float2 e = float2(1.f, -1.f) * (.012f + t * pixel * .6f); int r = 0; float4 rm;
        float3 n = normalize(e.xyy * kg_ville(p + e.xyy, r, rm) + e.yyx * kg_ville(p + e.yyx, r, rm) + e.yxy * kg_ville(p + e.yxy, r, rm) + e.xxx * kg_ville(p + e.xxx, r, rm));
        float3 base = float3(.05f), lueur = float3(0.f); const float net = smoothstep(.05f, .008f, t * pixel);
        if (mat == 1) { // façade peinte, soubassement, jalousies éclairées
            const int i = int(m.z * 97.f) % 6; const float2 w = float2(abs(n.x) > abs(n.z) ? m.y : m.x, p.y), cel = float2(2.35f, 2.80f), kw = float2(floor(w.x / cel.x + .5f), floor(w.y / cel.y)), fw = float2(w.x - kw.x * cel.x, w.y - (kw.y + .5f) * cel.y - .12f);
            base = kg_Peintures[p.y < .85f ? (i + 2) % 6 : i] * (.62f + .30f * tripNuage(w * 1.7f)); const float hw = tripHash(kw + m.z * 53.f), f = max(abs(fw.x) - .46f, abs(fw.y) - .58f);
            if (f < .09f && n.y < .5f) { base = f > 0.f ? float3(.480f, .450f, .390f) : float3(.030f, .034f, .040f); if (f < 0.f && hw > .36f) lueur = mix(kg_Lampe, float3(.45f, .75f, .85f), step(.90f, hw)) * (.62f + .30f * sin(fw.y * 42.f) * net) * (1.05f - .6f * abs(fw.x)) * nuit; }
        } else if (mat == 2) { // tôle ondulée, rouillée par endroits
            n = normalize(n + float3(0.f, 0.f, .55f * sin(m.y * 33.f) * net)); base = mix(float3(.300f, .330f, .380f), float3(.300f, .190f, .135f), smoothstep(.46f, .70f, tripNuage(p.xz * .75f + m.z * 9.f))) * (.8f + .3f * step(.5f, fract(m.x * .55f)));
        } else if (mat == 3) base = mix(float3(.018f, .062f, .024f), float3(.070f, .130f, .036f), tripBruit(p.xy * 3.1f) * .5f + tripBruit(p.zy * 3.3f) * .5f);
        else if (mat == 4) base = float3(.022f, .023f, .028f); else if (mat == 5) base = float3(.090f, .065f, .048f);
        else base = abs(p.x) < 4.5f ? float3(.036f, .034f, .038f) * (.8f + .4f * tripBruit(p.xz * 6.f)) : mix(float3(.105f, .078f, .052f), float3(.045f, .075f, .026f), smoothstep(.45f, .62f, tripNuage(p.xz * .5f)));
        const float ao = .35f + .65f * saturate(kg_ville(p + n * .55f, r, rm) / .55f);
        // Les lampadaires, un tous les vingt mètres de chaque côté ; la lune ; ou le soleil levant.
        const float cote = p.x < 0.f ? -1.f : 1.f; const float3 v = float3(cote * 3.9f, 6.2f, (floor(p.z / 20.f + .25f * cote) + .5f - .25f * cote) * 20.f) - p; const float r2 = dot(v, v);
        float3 lum = nuit * (float3(.110f, .150f, .300f) * (.35f + 1.35f * saturate(dot(n, kg_Lune))) + kg_Lampe * 3.4f * saturate(dot(n, v) / sqrt(r2) * .8f + .2f) / (1.f + .085f * r2) + kg_Lampe * .20f * exp(-abs(p.x) * .15f) * exp(-p.y * .12f));
        if (aube > 0.f) lum += aube * (float3(1.f, .660f, .360f) * 1.5f * saturate(dot(n, normalize(float3(.05f, .30f, .95f)))) + float3(.180f, .230f, .360f) * (.55f + .45f * n.y) + float3(.12f, .075f, .05f));
        c = base * lum * ao + lueur;
        if (mat == 0 && abs(p.x) < 4.6f) { // la chaussée mouillée renvoie les ampoules
            const float flaque = smoothstep(.36f, .60f, tripNuage(p.xz * float2(.42f, .22f) + 3.f)); const float3 rr = normalize(reflect(rd, normalize(float3(.030f * (tripBruit(p.xz * 5.f) - .5f), 1.f, .05f * (tripBruit(p.xz * 5.f + 9.f) - .5f)))));
            const float fr = .06f + .94f * pow(1.f - saturate(-rd.y), 5.f); c += (kg_ciel(rr, temps, aube, .01f) * .8f + (t < 45.f ? kg_guirlandes(p, rr, 30.f, temps, pixel * 3.f + .012f, nuit).rgb : float3(0.f))) * mix(.25f, 1.f, flaque) * (fr + .18f);
        }
        c = mix(brume, c, exp(-t * mix(.0095f, .0060f, aube)));
    }
    // On danse dans la rue, sous les ampoules.
    if (rd.z > .02f && aube < .5f) for (int i = 5; i >= 0; --i) {
        const float k = floor(oeil.z / 8.f) + 1.f + float(i), u = (k * 8.f + 3.f * tripHash(float2(k, 5.f)) - oeil.z) / rd.z; if (u > t || u < 1.2f) continue;
        const float2 w = oeil.xy + rd.xy * u; const float cote = tripHash(float2(k, 8.f)) < .5f ? -1.f : 1.f; if (w.y > 2.7f || w.y < 0.f || abs(w.x) > 4.6f || w.x * cote < .9f) continue; // le milieu reste libre
        const float f = kg_foule(float2(w.x + k * 3.1f, w.y), k, temps), px = u * pixel, m = (1.f - smoothstep(-px, px, f)) * smoothstep(1.2f, 2.6f, u);
        c = mix(c, float3(.016f, .013f, .020f) + kg_Lampe * exp(min(f, 0.f) * 20.f) * smoothstep(.8f, 1.9f, w.y) * .24f + brume * .35f * (1.f - exp(-u * .012f)), m);
    }
    // Les fils électriques, le long des poteaux.
    if (rd.y > -.05f) for (int i = 0; i < 6; ++i) {
        const float x = (i < 3 ? -1.f : 1.f) * (4.65f + .22f * float(i % 3)), u = (x - oeil.x) / (abs(rd.x) < 1e-4f ? 1e-4f : rd.x); if (u < 0.f || u > min(t, 120.f)) continue;
        const float z = oeil.z + rd.z * u, y = 7.3f - .16f * float(i % 3) - .55f * (1.f - pow(2.f * fract(z / 20.f + (i < 3 ? -.25f : .25f) + .5f) - 1.f, 2.f)), g = u * pixel;
        c = mix(c, mix(float3(.006f), float3(.10f, .08f, .08f), aube), (1.f - smoothstep(.014f, .014f + g * 1.4f, abs(oeil.y + rd.y * u - y) * length(rd.xz))) * saturate(.03f / max(g, .005f)) * .8f);
    }
    const float4 g = kg_guirlandes(oeil, rd, min(t, fin), temps, pixel, nuit); return c * (1.f - g.a) + g.rgb;
}

// ── En vol ──────────────────────────────────────────────────────────────────
// Le sound system : on passe au-dessus de la foule, droit vers le caisson géant.
static float3 kg_fete(float3 d, float s, float temps, float basse, float pixel) {
    const float3 rd = normalize(float3(d.x, -d.y, d.z)); const float Zm = 36.f, e = smoothstep(0.f, 1.f, s); const float3 o = float3(.6f * sin(temps * .4f) * (1.f - e), mix(2.35f, 6.75f, smoothstep(.15f, .95f, s)), 31.6f * s * s * (1.7f - .7f * s)), L = normalize(float3(-.30f, .62f, .80f));
    float3 c = kg_ciel(rd, temps, 0.f, pixel); float tFond = 120.f;
    if (rd.z > .02f) {
        const float t = (Zm - o.z) / rd.z, grain = t * pixel * 1.1f; const float2 w = o.xy + rd.xy * t, g = w - float2(0.f, 6.75f);
        if (w.y > 0.f && w.y < 13.5f && abs(w.x) < 16.5f) {
            tFond = t;
            if (max(abs(g.x), abs(g.y)) < 4.5f) {
                const float b = 4.5f - max(abs(g.x), abs(g.y)); const float4 m = kg_membrane(g / 4.2f, basse, L, kg_Or, grain / 4.2f);
                c = mix(kg_Vert * .40f, kg_Or * .55f, smoothstep(.02f, .04f, .16f - abs(b - .30f))) * (.7f + .3f * tripBruit(w * 2.f)); c = mix(c, kg_membrane((abs(g) - 3.85f) / .36f, 0.f, L, kg_Braise, grain / .36f).rgb, 1.f - smoothstep(.34f, .36f + grain, length(abs(g) - 3.85f)));
                c = mix(c * smoothstep(0.f, .08f, b), m.rgb, m.a);
            } else c = kg_enceintes(float2(w.x + 1.5f, w.y), float2(3.f, 2.25f), basse, L, grain);
            c *= .60f + .75f * exp(-abs(w.y - 8.f) * .16f);
        }
    }
    if (rd.y < -.001f && -o.y / rd.y < tFond) { tFond = -o.y / rd.y; c = float3(.022f, .018f, .020f); }
    // Projecteurs et fumée.
    float3 lum = float3(0.f);
    for (int i = 0; i < 5; ++i) {
        const float fi = float(i) - 2.f; const float3 a = float3(fi * 6.4f, 14.0f, Zm - 1.2f), u = normalize(float3(.42f * sin(temps * .5f + fi * 1.9f) - fi * .05f, -.55f, -1.f)), w0 = o - a;
        const float b = dot(rd, u), dd = dot(rd, w0), ee = dot(u, w0), den = max(1.f - b * b, .002f), tr = (b * ee - dd) / den, ta = (ee - b * dd) / den; if (ta < 0.f || tr < 0.f) continue;
        const float dist = length(w0 + rd * tr - u * ta), l = .22f + .095f * ta; const float3 teinte = i == 0 || i == 3 ? kg_Vert * 1.5f : i == 2 ? kg_Lampe : i == 1 ? kg_Or : kg_Braise;
        lum += teinte * exp(-dist * dist / (l * l)) * (1.f / (1.f + .075f * ta)) * smoothstep(-1.f, 3.f, tFond - tr) * min(.35f / sqrt(den), 1.3f);
    }
    const float fumee = tripNuage(rd.xy * 4.2f + float2(temps * .05f, -temps * .035f)); c = mix(c, float3(.090f, .070f, .062f), .16f + .22f * fumee) + lum * (.40f + 1.1f * fumee) * .62f;
    // La foule, du fond vers nous.
    if (rd.z > .02f) for (int i = 0; i < 10; ++i) {
        const float t = (Zm - 3.f - 2.5f * float(i) - o.z) / rd.z; if (t < 1.1f) break;
        const float2 w = o.xy + rd.xy * t; if (w.y > 2.7f || w.y < 0.f) continue;
        const float f = kg_foule(float2(w.x + float(i) * 3.7f, w.y), float(i) + 2.f, temps), px = t * pixel, m = (1.f - smoothstep(-px, px, f)) * smoothstep(1.1f, 2.2f, t);
        c = mix(c, float3(.014f, .011f, .017f) + (mix(kg_Or, kg_rasta(floor(w.x / 2.3f) + float(i)), .5f) * .45f + lum * .5f) * exp(min(f, 0.f) * 16.f) * smoothstep(.9f, 2.05f, w.y) * .62f + float3(.085f, .066f, .054f) * smoothstep(6.f, 34.f, t), m);
    }
    return c;
}
// Le disque : on rase le sillon jusqu'à l'étiquette, puis on plonge dans le trou de l'axe.
static float3 kg_disque(float3 d, float s, float temps, float basse, float pixel) {
    float3 rd = normalize(float3(d.x, -d.y, d.z)); const float plonge = smoothstep(.52f, .98f, s), h = mix(1.30f, 5.6f, smoothstep(.30f, .85f, s)) * mix(1.f, .16f, smoothstep(.86f, 1.f, s)), zc = mix(27.f, 0.f, smoothstep(0.f, .92f, s));
    rd.yz = kg_rot(rd.yz, mix(.10f, 1.5708f, plonge)); float3 c = mix(float3(.060f, .034f, .030f), float3(.012f, .012f, .026f), smoothstep(-.05f, .5f, rd.y)); float tSol = 1e3f;
    { // au fond, le mur d'enceintes éclairé
        const float t = (zc + 40.f) / max(rd.z, .01f); const float2 w = float2(rd.x * t, h + rd.y * t); if (rd.z > .05f && w.y > -3.f && w.y < 24.f) c = kg_enceintes(w + float2(2.5f, 3.f), float2(5.f, 4.f), basse, normalize(float3(-.3f, .5f, .8f)), t * pixel) * .55f * exp(-abs(w.x) * .018f); }
    if (rd.y < -.002f) {
        const float t = -h / rd.y; tSol = t; const float2 q = rd.xz * t - float2(0.f, zc); const float r = length(q), a = atan2(q.y, q.x), px = t * pixel * mix(1.f, 1.f / max(-rd.y, .04f), abs(q.y) / max(r, .1f));
        const float3 V = -rd; const float2 qt = kg_rot(q, temps * 1.1f);
        if (r < 6.f) { // l'étiquette : rayons vert et or, étoile noire, filets
            const float u = r / 6.f, ray = smoothstep(-.10f, .10f, cos(atan2(qt.y, qt.x) * 14.f)); c = mix(kg_Vert * .62f, kg_Or * .78f, ray); c = mix(c, float3(.020f, .017f, .018f), smoothstep(.70f, .71f + px, u) * (1.f - smoothstep(.80f, .81f + px, u))); c = mix(c, kg_Or * .8f, smoothstep(.93f, .94f + px, u));
            c = mix(c, float3(.020f, .017f, .018f), 1.f - smoothstep(.62f, .63f + px, kg_etoile(qt / 6.f))); c = mix(c, kg_Or * .9f, (1.f - smoothstep(.20f, .21f + px, u)));
            c = c * (.62f + .55f * saturate(.5f - q.y * .05f)) * (.88f + .18f * tripBruit(qt * 5.f)); c = mix(c, float3(1.f, .800f, .480f) * 1.5f, 1.f - smoothstep(.070f, .080f + px, u)); c += kg_Lampe * .55f * exp(-u * u * 40.f);
        } else if (r < 21.f) { // le vinyle : deux faisceaux qui tournent dans les sillons
            const float3 T = float3(-sin(a), 0.f, cos(a)); const float k1 = dot(T, normalize(normalize(float3(.75f, .55f, .60f)) + V)), k2 = dot(T, normalize(normalize(float3(-.80f, .50f, .35f)) + V)), k3 = dot(T, normalize(normalize(float3(.05f, .35f, 1.f)) + V));
            const float onde = (.030f + .080f * basse) * sin(atan2(qt.y, qt.x) * 90.f + r * 3.f) + .05f * sin(atan2(qt.y, qt.x) * 37.f - r * 5.f), sil = .5f + .5f * sin((r + onde) * 26.f), net = smoothstep(.10f, .02f, px), plage = smoothstep(.10f, .06f, abs(fract(r / 3.7f) - .5f) * 3.7f);
            const float gr = mix(.5f, sil, net); c = float3(.012f, .012f, .017f) + (kg_Or * .95f * pow(max(1.f - k1 * k1, 0.f), 70.f) + float3(.10f, .62f, .42f) * pow(max(1.f - k2 * k2, 0.f), 60.f) + float3(.55f, .42f, .60f) * .7f * pow(max(1.f - k3 * k3, 0.f), 90.f)) * (.18f + 1.05f * gr) * mix(1.f, .25f, plage);
            c += float3(.050f, .045f, .060f) * gr * net * (.4f + .6f * saturate(1.f - t * .05f));
        } else if (r < 22.6f) c = mix(float3(.130f, .125f, .130f), kg_Lampe * .85f, step(.45f, cos(atan2(qt.y, qt.x) * 170.f)) * step(abs(r - 21.8f), .42f)) * .7f; // les points du plateau
        else c = mix(float3(.050f, .030f, .022f), float3(.110f, .066f, .042f), tripNuage(q * float2(.12f, 1.4f))) * exp(-r * .012f);
    }
    // Le bras, sa cellule, et la pointe qui brille.
    const float3 A = float3(17.f, 4.6f - h, zc + 15.f), B = float3(9.4f, .75f - h, zc + 1.2f), u = B - A, w0 = -A; const float lu = dot(u, u), b = dot(rd, u), den = max(lu - b * b, .01f), sa = saturate((dot(u, w0) - b * dot(rd, w0)) / den), tr = max(b * sa - dot(rd, w0), 0.f), dist = length(w0 + rd * tr - u * sa), R = mix(.34f, .62f, smoothstep(.86f, .90f, sa));
    if (tr < tSol && dist < R + tr * pixel) { const float v = dist / R; c = mix(c, float3(.300f, .290f, .310f) * (.20f + .9f * pow(max(1.f - v * v, 0.f), .7f)) + kg_Lampe * .5f * pow(max(1.f - abs(v - .35f) * 2.4f, 0.f), 6.f), 1.f - smoothstep(R - tr * pixel, R + tr * pixel, dist)); }
    const float3 pointe = B - float3(0.f, .55f, 0.f); const float tp = max(dot(pointe, rd), 0.f), rp = length(pointe - rd * tp); return c + kg_Lampe * .9f * exp(-rp * rp * 5.f) * step(1.f, tp);
}
float3 dubBEnvol(float3 regard, float envol, float retour, float temps, float battement, float mesure, float pixel) {
    const float3 d = normalize(regard); const float actes[3] = {.29f, .55f, .81f}, basse = battement * .8f - .15f; float3 c;
    if (envol < actes[0]) { const float s = envol / actes[0]; c = kg_rue(d, float3(.5f * sin(temps * .21f), 1.80f + 22.f * s * s * (1.4f - .4f * s), temps * .9f + 46.f * s * s), temps, 0.f, pixel); }
    else if (envol < actes[1]) c = kg_fete(d, saturate((envol - actes[0]) / (actes[1] - actes[0])), temps, basse, pixel);
    else if (envol < actes[2]) c = kg_disque(d, saturate((envol - actes[1]) / (actes[2] - actes[1])), temps, basse, pixel);
    else { const float s = (envol - actes[2]) / (1.f - actes[2]); c = kg_rue(d, float3(.5f * sin(temps * .21f), 27.f - 23.f * smoothstep(0.f, 1.f, s), 300.f + temps * .9f + 34.f * s), temps, 1.f, pixel); }
    // D'une scène à l'autre, un nuage de fumée.
    float nuee = 0.f; for (int i = 0; i < 3; ++i) nuee = max(nuee, smoothstep(actes[i] - .040f, actes[i] - .004f, envol) * (1.f - smoothstep(actes[i] + .004f, actes[i] + .050f, envol)));
    if (nuee > .002f) { const float n = tripNuage(d.xy * 2.6f + float2(temps * .07f, temps * .16f)); c = mix(c, mix(float3(.110f, .092f, .080f), envol > .7f ? float3(1.f, .720f, .420f) : float3(.400f, .330f, .230f), smoothstep(.20f, .85f, n)), smoothstep(0.f, 1.f, nuee * 1.8f - (1.f - n) * .8f)); }
    return c;
}

// ── Le couloir ──────────────────────────────────────────────────────────────
constant float kg_kBaie = 640.f;
static float2 kg_plan(TripPoint p) { return p.sorte == 0 ? float2(p.repos.z + p.chemin, p.repos.y) : p.sorte <= 2 ? float2(p.repos.x, p.repos.z + p.chemin) : tripPlan(p); }
// Les fresques, peintes à la main. q : -1 à 1 en hauteur, y vers le bas ; a : la part peinte.
static float3 kg_fresque(float2 q, int sujet, float px) {
    const float a = atan2(q.y, q.x), r = length(q); float3 c;
    if (sujet == 0) { // le soleil derrière le palmier, sur la mer
        const float2 s = q - float2(0.f, .30f); const float b = atan2(s.x, -s.y); c = mix(kg_Vert * .8f, kg_Or, smoothstep(-.06f - px, .06f + px, sin(b * 13.f))); c = mix(c, kg_Braise, 1.f - smoothstep(.46f, .46f + px, length(s))); c = mix(c, kg_Or * 1.05f, 1.f - smoothstep(.36f, .36f + px, length(s)));
        c = mix(c, mix(float3(.040f, .240f, .400f), float3(.500f, .620f, .600f), smoothstep(.75f, .85f, sin(q.x * 9.f + sin(q.y * 31.f) * 1.2f + q.y * 40.f))), smoothstep(.32f, .32f + px, q.y));
        const float x = q.x - .74f + .22f * pow(saturate((.75f - q.y) / 1.3f), 2.f); float t = max(abs(x) - .035f, max(q.y - .75f, -.52f - q.y)); const float2 f = q - float2(.55f, -.55f);
        for (int i = 0; i < 6; ++i) { const float2 g = kg_rot(f, -(-.35f + float(i) * .72f)); t = min(t, max(abs(g.y - .55f * g.x * g.x) - .075f * (1.f - g.x / .58f) * smoothstep(0.f, .12f, g.x), -g.x)); } c = mix(c, float3(.018f, .022f, .020f), 1.f - smoothstep(0.f, px, t));
    } else if (sujet == 1) { // le disque et l'étoile, sur trois bandes
        c = kg_rasta(floor((q.x + q.y) * 1.5f + 30.f)); c = mix(c, float3(.020f, .019f, .024f) + .030f * smoothstep(.4f, .6f, sin(r * 74.f)) * smoothstep(.05f, .01f, px) + .10f * pow(abs(cos(a - .8f)), 26.f), 1.f - smoothstep(.80f, .80f + px, r)); c = mix(c, kg_Or, 1.f - smoothstep(.33f, .33f + px, r)); c = mix(c, kg_Vert * .75f, 1.f - smoothstep(.27f, .27f + px, kg_etoile(q))); c = mix(c, float3(.02f), 1.f - smoothstep(.035f, .035f + px, r));
    } else if (sujet == 2) { // le lion couronné
        const float2 m = float2(abs(q.x), q.y - .10f); const float rm = length(m), am = atan2(m.x, -m.y); c = kg_Vert * .75f; c = mix(c, kg_Or, (1.f - smoothstep(0.f, px * 3.f, abs(fract(am * 5.1f) - .5f) - .22f)) * .35f);
        c = mix(c, float3(.230f, .125f, .070f), 1.f - smoothstep(0.f, px, rm - .74f - .09f * cos(am * 21.f))); c = mix(c, float3(.620f, .360f, .120f), 1.f - smoothstep(0.f, px, rm - .60f - .08f * cos(am * 17.f + 1.f))); c = mix(c, float3(.800f, .540f, .220f), 1.f - smoothstep(0.f, px, length(m * float2(1.15f, .95f)) - .43f));
        c = mix(c, float3(.900f, .760f, .500f), 1.f - smoothstep(0.f, px, length((m - float2(.09f, .24f)) * float2(1.f, 1.2f)) - .13f)); c = mix(c, float3(.03f, .02f, .02f), 1.f - smoothstep(0.f, px, min(max(m.x * 1.1f + (m.y - .17f) * .9f - .045f, .08f - m.y), min(abs(m.x) + step(m.y, .17f) + step(.30f, m.y) - .012f, kg_seg(m, float2(0.f, .30f), float2(.13f, .35f)) - .012f))));
        c = mix(c, float3(.940f, .860f, .620f), 1.f - smoothstep(0.f, px, length((m - float2(.17f, -.07f)) * float2(.75f, 1.5f)) - .062f)); c = mix(c, float3(.03f, .02f, .02f), 1.f - smoothstep(0.f, px, min(length(m - float2(.17f, -.07f)) - .036f, kg_seg(m, float2(.07f, -.10f), float2(.27f, -.17f)) - .018f)));
        const float2 k = q - float2(0.f, -.60f); c = mix(c, kg_Or * 1.05f, 1.f - smoothstep(0.f, px, max(max(abs(k.x) - .34f - k.y * -.18f, k.y - .13f), -k.y - .05f - .17f * abs(fract(k.x * 4.4f + .5f) * 2.f - 1.f))));
    } else { // l'oiseau-docteur, le colibri à longue traîne
        c = kg_Or * .92f; const float2 fl = float2(q.x + .55f, q.y - .45f); const float af = atan2(fl.y, fl.x); c = mix(c, float3(.740f, .330f, .330f), 1.f - smoothstep(0.f, px, length(fl) - .30f - .07f * cos(af * 5.f))); c = mix(c, float3(.950f, .820f, .400f), 1.f - smoothstep(0.f, px, length(fl) - .075f)); c = mix(c, kg_Vert * .7f, 1.f - smoothstep(0.f, px, abs(fl.x + .10f * sin(fl.y * 6.f)) - .022f + step(fl.y, .28f)));
        const float2 b = kg_rot(q - float2(.22f, -.12f), .62f); float o = length(b * float2(1.f, 2.3f)) - .27f; o = min(o, length(b - float2(-.29f, -.03f)) - .105f); const float bec = kg_seg(b, float2(-.38f, -.03f), float2(-.76f, .03f)) - .012f, tr = max(min(abs(b.y - .10f - .55f * (b.x - .2f) * (b.x - .2f)), abs(b.y + .02f - .35f * (b.x - .2f) * (b.x - .2f))) - .020f, max(.2f - b.x, b.x - .98f));
        const float2 w = kg_rot(b - float2(-.02f, -.06f), 1.05f); const float aile = max(length((w - float2(-.02f, 0.f)) * float2(1.f, 3.4f) + float2(.36f, 0.f)) - .40f, -1.f); c = mix(c, float3(.020f, .024f, .030f), 1.f - smoothstep(0.f, px, min(tr, length(b - float2(-.31f, -.08f)) - .09f))); c = mix(c, float3(.030f, .420f, .260f), 1.f - smoothstep(0.f, px, o)); c = mix(c, float3(.050f, .200f, .260f) + .10f * step(.5f, fract(w.y * 11.f)), 1.f - smoothstep(0.f, px, aile)); c = mix(c, kg_Braise, 1.f - smoothstep(0.f, px, bec)); c = mix(c, float3(.95f), 1.f - smoothstep(0.f, px, length(b - float2(-.31f, -.05f)) - .018f));
    }
    return c;
}
// Une façade du quartier : parpaings peints, jalousies éclairées, porte à rideau de perles, bandeau peint au-dessus.
static float3 kg_facade(float2 q, float h, float temps, float px, thread float3& lueur) {
    const int i = int(h * 97.f) % 6; const float2 bl = float2(q.x / 40.f + .5f * floor(q.y / 20.f), q.y / 20.f), fb = abs(fract(bl) - .5f) * float2(40.f, 20.f); const float joint = smoothstep(1.6f + px, .4f, 10.f - fb.y) + smoothstep(1.6f + px, .4f, 20.f - fb.x);
    float3 c = kg_Peintures[q.y > 78.f ? (i + 3) % 6 : i] * (.72f + .30f * tripNuage(q * .030f)) * (1.f - .28f * saturate(joint));
    const float2 f = float2(abs(q.x) - 165.f, q.y + 28.f); const float w = max(abs(f.x) - 52.f, abs(f.y) - 58.f), porte = max(abs(q.x) - 48.f, -q.y - 70.f), bande = max(abs(q.y + 128.f) - 22.f, abs(q.x) - 250.f);
    if (w < 9.f) { c = w > 0.f ? float3(.560f, .510f, .420f) : float3(.022f); if (w < 0.f) { const float lame = .5f + .5f * sin(f.y * .52f); lueur += mix(kg_Lampe, float3(.95f, .62f, .30f), h) * (.20f + .75f * lame * smoothstep(3.f, .6f, px)) * (1.f - .35f * abs(f.x) / 52.f); } }
    if (porte < 8.f) { c = porte > 0.f ? kg_Peintures[(i + 1) % 6] : float3(.016f); if (porte < 0.f) { const float x = q.x + 2.5f * sin(q.y * .020f + temps * .9f), k = floor(x / 6.f), g = length(float2(fract(x / 6.f) - .5f, fract(q.y / 7.f + .5f * fmod(abs(k), 2.f)) - .5f)); lueur += kg_Lampe * .16f + kg_rasta(floor((k + floor(q.y / 28.f)))) * (1.f - smoothstep(.30f, .46f, g)) * .75f; } }
    if (bande < 0.f) { c = float3(.030f, .028f, .032f); const float u = q.x / 21.f, k = floor(u), e = max(abs(fract(u) - .5f) - .20f - .16f * tripHash(float2(k, h * 9.f)), abs(q.y + 128.f) / 24.f - .30f - .22f * tripHash(float2(k, h * 5.f))); c = mix(c, kg_rasta(floor(k / 5.f)), (1.f - smoothstep(0.f, .05f + px * .05f, e)) * step(.16f, fract(k / 5.f))); c = mix(c, kg_Or, smoothstep(-3.f, -1.f, bande)); } // un mot peint, illisible de loin comme de près
    return c;
}
// Une paroi du couloir, éclairée. ouvre : 0 mur plein, 1 les enceintes sont sorties.
static float3 kg_paroi(TripPoint p, float ouvre, float pousse) {
    const float2 q = kg_plan(p); const float z = p.repos.z + p.chemin, k = floor(z / kg_kBaie), dz = z - (k + .5f) * kg_kBaie, cote = p.repos.x < 0.f ? 0.f : 7.f, h = tripHash(float2(k, cote + 2.f)), px = max(p.grain, .5f);
    float3 c, lueur = float3(0.f); const float3 V = -p.regard, N = dot(p.regard, p.normale) > 0.f ? -p.normale : p.normale; float3 n = N; float brillant = .05f;
    if (p.sorte == 0) {
        const float H = max(p.demi.y, 1.f), y = p.repos.y;
        if (h < .55f) { // clôture de tôle ondulée : une fresque dessus
            const float tole = floor(dz / 92.f), ond = dz * (kg_tau / 11.f), net = smoothstep(4.f, 1.2f, px); n = normalize(N + float3(0.f, 0.f, .60f * cos(ond) * net)); const float rouille = smoothstep(.50f, .78f, tripNuage(q * .016f + h * 40.f) + .22f * smoothstep(.45f, 1.f, y / H));
            c = kg_fresque(float2(dz, y) / (H * .98f), int(h * 7.27f) & 3, px / H * 1.3f) * (.88f + .20f * tripHash(float2(tole, k))); if (abs(dz) > H * 1.32f) c = kg_rasta(tole + k) * .62f;
            c = mix(c, mix(float3(.260f, .155f, .105f), float3(.330f, .350f, .380f), tripBruit(q * .09f)), rouille * .85f) * (1.f - .45f * smoothstep(2.5f + px, .5f, abs(fract(dz / 92.f + .5f) - .5f) * 92.f)); brillant = .35f;
        } else c = kg_facade(float2(dz, y), h, p.temps, px, lueur);
        const float pile = 178.f * ouvre; // la pile d'enceintes
        if (ouvre > .01f && abs(dz) < pile + 6.f) { const float3 L = normalize(float3(p.repos.x < 0.f ? .35f : -.35f, .55f, .8f)); const float3 e = kg_enceintes(float2(dz + 178.f, H - y), float2(178.f, H * .5f), pousse, L, px) * 1.9f; const float m = 1.f - smoothstep(pile - px, pile + px, abs(dz)); c = mix(c * (1.f - .6f * smoothstep(40.f, 0.f, abs(dz) - pile)), e, m); lueur *= 1.f - m; n = normalize(mix(n, N, m)); }
        const float pot = abs(abs(dz) - kg_kBaie * .5f); if (pot < 15.f) { const float u = (abs(dz) - kg_kBaie * .5f) / 15.f; c = kg_rasta(floor((y + 400.f) / 46.f)) * (.35f + .65f * sqrt(max(1.f - u * u, 0.f))); lueur = float3(0.f); }
    } else if (p.sorte == 1) { // au-dessus : la nuit, des fils, des fanions, des ampoules
        c = mix(float3(.012f, .018f, .046f), float3(.062f, .044f, .066f), tripNuage(q * .0035f)); const float pas = 165.f, kz = floor(z / pas), fz = z - (kz + .5f) * pas - 26.f * (1.f - pow(p.repos.x / max(p.demi.x, 1.f), 2.f)), u = p.repos.x / 34.f, ku = floor(u), hh = tripHash(float2(ku, kz));
        if (fmod(abs(kz), 2.f) < .5f) { const float b = fz / 44.f, l = .46f * (1.f - b) - abs(u - ku - .5f); c = mix(c, (int(abs(ku)) % 3 == 2 ? float3(.030f) : kg_rasta(ku)) * (.50f + .45f * (1.f - b)), smoothstep(-px / 34.f, px / 34.f, l) * step(0.f, b)); }
        else { const float r = length(float2((u - ku - .5f) * 34.f, fz)), rb = 5.f + px; lueur += (hh < .6f ? kg_Lampe : hh < .8f ? kg_Vert * 1.6f : kg_Or) * (1.5f * exp(-r * r / (rb * rb)) + .20f * exp(-r * .045f)); }
        c = mix(c, float3(.006f), (1.f - smoothstep(1.f, 1.f + px * 1.3f, abs(fz))) * .8f);
    } else if (p.sorte == 2) { // la chaussée mouillée, où les lumières s'étirent
        const float g = tripNuage(q * float2(.0070f, .0038f)), flaque = smoothstep(.40f, .60f, g); c = float3(.040f, .037f, .042f) * (.7f + .6f * tripBruit(q * .30f)); const float kz = floor(z / 330.f); brillant = mix(.05f, .5f, flaque);
        for (int i = -1; i <= 1; ++i) { const float a = tripHash(float2(kz + float(i), 21.f)), x = (a - .5f) * 1.7f * p.demi.x, e = (z - (kz + float(i) + .5f) * 330.f) / 210.f, w = (p.repos.x - x) / 26.f + .8f * (tripBruit(q * float2(.02f, .05f)) - .5f); lueur += (a < .4f ? kg_Lampe : a < .7f ? kg_Vert * 1.4f : kg_Or) * exp(-w * w - e * e * 2.f) * (.08f + .50f * flaque); }
        c = mix(c, kg_Or * .5f, (1.f - smoothstep(5.f, 5.f + px, abs(p.repos.x))) * step(fract(z / 300.f), .45f) * step(.35f, tripBruit(q * .06f)) * .8f);
    } else c = float3(.10f);
    // La lumière : une ampoule tous les 160 cm en haut des murs, la boule, la nuit bleue.
    const float pool = .55f + .45f * cos(z * (kg_tau / 160.f)), haut = p.sorte == 0 ? exp(-(p.repos.y + p.demi.y) / 210.f) : .35f; float3 lum = float3(.110f, .120f, .190f) + kg_Lampe * (1.15f * haut * (.55f + .45f * pool)) * (.55f + .45f * saturate(dot(n, normalize(N + float3(0.f, -.9f, .25f)))));
    if (p.rayon > 0.f) { const float3 v = p.boule - p.repos; const float r2 = dot(v, v); lum += float3(1.f, .86f, .62f) * (.25f + .75f * saturate(dot(n, v) / sqrt(r2))) * (1.35f / (1.f + r2 / 62000.f)); lueur += float3(1.f, .85f, .6f) * brillant * pow(saturate(dot(normalize(v / sqrt(r2) + V), n)), 40.f) * .5f / (1.f + r2 / 120000.f); }
    return c * lum * .98f + lueur * .72f;
}
float3 dubBCouleur(TripPoint p, float3 jeu) {
    const float l = tripLum(jeu); if (p.sorte > 2) return mix(jeu, kg_rasta(floor((p.repos.y + 900.f) / 58.f)) * (.12f + 1.6f * l), .55f);
    const float2 q = kg_plan(p); const float tole = floor(q.x / 92.f), px = max(p.grain, .5f);
    if (p.sorte == 0) { const float ond = .72f + .28f * cos(q.x * (kg_tau / 11.f)) * smoothstep(4.f, 1.2f, px); const float3 c = tripHash(float2(tole, 4.f)) < .55f ? kg_rasta(tole) * .75f : kg_Peintures[int(tripHash(float2(tole, 9.f)) * 5.99f)] * .8f; return c * ond * (.10f + 1.9f * l) * (.8f + .4f * tripNuage(q * .02f)) + kg_Lampe * exp(-pow((p.repos.y + p.demi.y * .86f) / 9.f, 2.f)) * smoothstep(9.f, 4.f, abs(fract(q.x / 80.f) - .5f) * 80.f) * .9f; }
    return p.sorte == 1 ? mix(float3(.014f, .020f, .050f), float3(.080f, .056f, .078f), tripNuage(q * .004f)) * (.5f + 2.2f * l) : float3(.090f, .080f, .076f) * (.25f + 2.6f * l) * (.7f + .5f * tripBruit(q * .2f));
}
float3 dubBMatiere(TripPoint p, float3 couleur, texture2d<float> hdr) {
    if (p.sorte > 2) return couleur * 1.1f;
    const float3 c = kg_paroi(p, smoothstep(2.05f, 2.85f, p.niveau), p.battement * .8f - .15f); return mix(c, float3(.090f, .066f, .074f), .6f * (1.f - exp(-p.distance / 6500.f)));
}
// 3. Entre les poteaux, le mur recule : la place des enceintes.
float2 dubBRelief(float3 repos, float2 demi, float temps, float battement) {
    const float b = abs(fract(repos.z / kg_kBaie) - .5f) * kg_kBaie, creux = 1.f - smoothstep(kg_kBaie * .36f, kg_kBaie * .47f, b); const float2 u = abs(repos.xy) / max(demi, float2(1.f));
    return float2(.26f, .16f) * creux * (.92f + .08f * battement) * smoothstep(.0f, .13f, 1.f - min(u.x, u.y));
}
// 4. Autour des enceintes, la rue ; au-dessus, la nuit de Kingston.
TripLieu dubBLieu(TripPoint p, float k) {
    TripLieu l = tripLieuFerme(); if (p.sorte > 2) return l;
    const float k1 = saturate(k), k2 = saturate(k - 1.f), g = max(p.grain, .5f), z = p.repos.z + p.chemin, dz = z - (floor(z / kg_kBaie) + .5f) * kg_kBaie, ouvre = lieuFront(p.distance, k1);
    if (p.sorte == 0) {
        const float pile = mix(178.f, 40.f, k2), pot = kg_kBaie * .5f - mix(17.f, 6.f, k2), bas = p.demi.y * mix(.62f, 1.4f, smoothstep(.1f, .7f, k1)); // un muret, puis plus rien
        l.ciel = ouvre * smoothstep(pile - g, pile + g, abs(dz)) * (1.f - smoothstep(pot - g, pot + g, abs(dz))) * (1.f - smoothstep(bas - g, bas + g, p.repos.y));
    } else if (p.sorte == 1) {
        const float pas = 165.f, kz = floor(z / pas), fz = z - (kz + .5f) * pas - 26.f * (1.f - pow(p.repos.x / max(p.demi.x, 1.f), 2.f)), u = p.repos.x / 34.f, ku = floor(u), b = fz / 44.f; const bool toile = fmod(abs(kz), 2.f) < .5f;
        const float m = max((1.f - smoothstep(1.4f, 1.4f + g, abs(fz))), toile ? smoothstep(-g / 34.f, g / 34.f, .46f * (1.f - b) - abs(u - ku - .5f)) * step(0.f, b) : 1.f - smoothstep(6.f, 7.f + g, length(float2((u - ku - .5f) * 34.f, fz))));
        l.ciel = ouvre * (1.f - m * (1.f - k2));
    } else l.ciel = smoothstep(-.03f, .03f, tripNuage(float2(p.bord, z) * .010f) - mix(.98f, -.05f, k2)) * step(.001f, k2);
    l.ciel = max(l.ciel, smoothstep(0.f, 60.f + g, p.distance - mix(7800.f, 2300.f, k1)) * smoothstep(0.f, .1f, k1));
    l.verre = float3(1.f); return l;
}
