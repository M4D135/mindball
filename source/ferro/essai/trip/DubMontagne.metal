// DubMontagne.metal : les Blue Mountains, au lever du jour. Un sentier sous une tonnelle de bambou, entre fougères arborescentes,
// bananiers et cases peintes ; puis un pont au-dessus de la brume. En vol : les crêtes bleues derrière un colibri, une grotte aux
// gravures taïnos où l'on joue du tambour, la rivière aux lucioles sur un radeau, et un lion de nuages devant le soleil.
// Couloir en centimètres ; dehors en mètres. Partout ici, y va vers le HAUT (le couloir du jeu, lui, l'a vers le bas).
// Le garde-fou du rouge blanchit ce qui a r > 0,55 (r+v+b) : les chauds restent autour de (1, 0,65, 0,2).
constant float bm_tau = 6.2831853f, bm_kPas = 400.f, bm_Jour = .50f; // bm_Jour : l'exposition des scènes de plein jour
constant float3 bm_Or = float3(.980f, .640f, .160f), bm_Vert = float3(.060f, .470f, .160f), bm_Braise = float3(.800f, .380f, .240f), bm_Soleil = float3(.2616f, .2429f, .9341f);
static float2 bm_rot(float2 p, float a) { const float c = cos(a), s = sin(a); return float2(c * p.x - s * p.y, s * p.x + c * p.y); }
static float bm_seg(float2 p, float2 a, float2 b) { const float2 v = p - a, w = b - a; return length(v - w * saturate(dot(v, w) / dot(w, w))); }
// L'indice est entier. Une division flottante par trois peut changer la couleur après troncature sous Direct3D.
static float3 bm_rasta(float k) { const int i = int(abs(k)) % 3; return i == 0 ? bm_Vert : i == 1 ? bm_Or * .85f : bm_Braise * .85f; }
static void bm_poser(thread float4& r, float3 c, float a) { a = saturate(a); r = float4(c * a, a) + r * (1.f - a); } // couleurs prémultipliées
static float3 bm_brume(float3 d) { return mix(float3(.130f, .235f, .320f), float3(.860f, .620f, .330f), .05f + .80f * pow(saturate(dot(d, bm_Soleil)), 7.f)); }

// ── Dehors : le ciel et les crêtes ──────────────────────────────────────────
static float3 bm_ciel(float3 d, float temps) {
    const float h = max(d.y, 0.f), s = saturate(dot(d, bm_Soleil)); float3 c = mix(float3(.640f, .480f, .330f), float3(.125f, .245f, .430f), smoothstep(0.f, .40f, h)); c = mix(c, float3(.028f, .085f, .215f), smoothstep(.30f, .95f, h));
    c += float3(1.f, .64f, .24f) * (.50f * pow(s, 12.f) + .65f * pow(s, 90.f)) + float3(1.f, .90f, .62f) * 1.6f * smoothstep(.99935f, .99970f, s); const float2 q = d.xz / (h + .15f);
    return mix(c, mix(float3(.270f, .265f, .350f), float3(1.f, .720f, .430f), .12f + .85f * pow(s, 3.f)), .62f * smoothstep(.50f, .78f, tripNuage(float2(q.x * 1.5f + temps * .014f, q.y * .75f + 3.f))) * smoothstep(.015f, .18f, h));
}
static float bm_crete(float x, float j) { // hauteur de la crête j, en mètres
    const float a = 1.f - abs(2.f * tripBruit(float2(x * .0017f + j * 3.7f, j * 1.7f)) - 1.f), b = 1.f - abs(2.f * tripBruit(float2(x * .0063f + j, j * 5.1f)) - 1.f); return 26.f + 215.f * a * a + 60.f * b + 9.f * tripBruit(float2(x * .045f, j * 2.3f));
}
static float3 bm_vallee(float3 d, float3 o, float temps, float pixel) { // des crêtes l'une derrière l'autre, une mer de brume entre elles
    const float pas = 270.f, dz = max(d.z, .05f), j0 = floor(o.z / pas) + 1.f; const float3 br = bm_brume(d); float3 c = float3(0.f); float voir = 1.f;
    for (int i = 0; i < 15 && voir > .01f; ++i) {
        const bool fond = i > 11; const float ech = fond ? 2.1f + .65f * float(i - 12) : 1.f, j = fond ? 900.f + float(i) : j0 + float(i), t = (fond ? 4100.f + 1900.f * float(i - 12) : j * pas - o.z) / dz, y = o.y + d.y * t; if (y > 312.f * ech) continue;
        const float x = o.x + d.x * t, h = bm_crete(x / ech, j) * ech, e = h - y, aa = max(pixel * t, .35f), a = smoothstep(-aa, aa, e); if (a < .004f) continue;
        const float ep = tripNuage(float2((x + .35f * e) * .011f / ech, e * .0050f / ech + j)), pres = 1.f - smoothstep(350.f, 1700.f, t); float3 m = mix(float3(.008f, .034f, .036f), float3(.085f, .170f, .055f), smoothstep(.28f, .74f, ep));
        if (pres > .01f) m *= mix(1.f, .30f + 1.35f * tripNuage(float2(x * .17f, e * .21f)), pres);
        const float cafe = fond ? 0.f : pres * smoothstep(.52f, .62f, tripNuage(float2(x * .0055f + 4.f, j * 2.1f + e * .006f))); // les terrasses de café
        if (cafe > .01f) { const float yy = (y + 14.f * ep) / 8.5f, rang = floor(yy), u = x * .30f + tripHash(float2(rang, j)) * 9.f; const float2 b = float2(fract(u) - .5f, (fract(yy) - .42f) * 1.5f); const float v = tripHash(float2(floor(u), rang)), l = length(b); m = mix(m, mix(float3(.115f, .072f, .042f), float3(.050f, .150f, .036f) * (.55f + .9f * v) * (1.25f - 1.1f * l + .8f * b.y), smoothstep(.52f, .40f, l - .10f * v)), cafe * .85f); }
        const float dx = bm_crete((x + 16.f) / ech, j) * ech - h; m += float3(1.f, .68f, .30f) * (.62f * exp(-max(e, 0.f) / (4.5f * ech)) + .13f * exp(-max(e, 0.f) / (34.f * ech))) * saturate(.55f - dx * .035f); // le jour frise la crête
        const float cx = (tripHash(float2(j, 8.f)) - .5f) * 620.f, lar = 2.6f + .030f * max(e, 0.f), l = abs(x - cx - 4.f * sin(e * .05f)); // une cascade
        if (!fond && l < lar && tripHash(float2(j, 3.f)) > .35f) m = mix(m, float3(.72f, .80f, .82f) * (.55f + .75f * tripNuage(float2(x * .9f, y * .055f + temps * 2.3f))), smoothstep(lar, lar * .45f, l) * smoothstep(16.f, 26.f, e));
        const float nappe = smoothstep(98.f, 14.f, y + 46.f * (tripNuage(float2(x * .0055f + temps * .018f, j * 1.3f + y * .013f)) - .5f)); m = mix(m, br * (.92f + .22f * tripNuage(float2(x * .009f - temps * .02f, y * .02f + j))), max(1.f - exp(-t / 4300.f), nappe * .96f));
        c += voir * a * m; voir *= 1.f - a;
    }
    if (voir > .01f) c += voir * mix(bm_ciel(d, temps), br, .75f * smoothstep(.10f, -.02f, d.y)); return c;
}
// Le colibri-docteur, l'oiseau de l'île : vert de scarabée, bec de corail, deux longues plumes. De profil, tourné vers la droite.
static float4 bm_colibri(float2 p, float temps, float px) {
    float4 r = float4(0.f); const float2 b = bm_rot(p, -.62f); if (abs(p.x) > 2.1f || abs(p.y) > 1.6f) return r;
    for (int i = 0; i < 2; ++i) { const float x = -.20f - p.x, s = x / (1.55f - .22f * float(i)); if (s < 0.f || s > 1.f) continue; const float y = -.30f - .78f * pow(s, .8f) + (.05f + .10f * s) * sin(s * 6.f - temps * 2.6f + float(i) * 1.1f) + .05f * float(i), w = .026f + .003f * sin(x * 70.f) + .016f * smoothstep(.70f, .95f, s) * smoothstep(1.f, .96f, s);
        bm_poser(r, float3(.014f, .020f, .024f) + float3(.10f, .22f, .20f) * smoothstep(w, 0.f, abs(p.y - y) + .010f), smoothstep(-px, px, (w - abs(p.y - y)) * .8f)); }
    { const float2 e = p - float2(.02f, .10f); const float a = atan2(e.y, e.x), l = length(e); // l'aile du fond, un éventail de vitesse
      const float f = smoothstep(.35f, .60f, a) * smoothstep(2.35f, 1.95f, a) * smoothstep(.98f, .55f, l); bm_poser(r, float3(.075f, .095f, .100f), .42f * f); }
    const float fus = .165f * pow(saturate(1.f - pow((b.x - .06f) / .50f, 2.f)), .62f) * (.74f + .55f * smoothstep(-.45f, .25f, b.x)), corps = abs(b.y) - fus, v = b.y / max(fus, 1e-3f); const float2 ec = float2(b.x * 40.f + .5f * fmod(abs(floor(b.y * 52.f)), 2.f), b.y * 52.f); const float ecaille = length(fract(ec) - float2(.5f, .35f));
    float3 c = mix(float3(.006f, .070f, .040f), float3(.070f, .560f, .170f), smoothstep(-.9f, .75f, v)) * (1.12f - .55f * ecaille); c += float3(.42f, .85f, .30f) * .55f * exp(-pow((v - .45f) / .24f, 2.f)) * (.6f + .8f * tripBruit(b * 14.f + temps * .5f)); c = mix(c, float3(.020f, .030f, .034f), smoothstep(-.22f, -.40f, b.x)); bm_poser(r, c, smoothstep(-px, px, -corps));
    const float2 t = p - float2(.36f, .37f); bm_poser(r, float3(.012f, .016f, .022f) + float3(.05f, .10f, .16f) * smoothstep(.03f, .10f, t.y), 1.f - smoothstep(.135f - px, .135f + px, length(t * float2(.92f, 1.05f)) - .016f * smoothstep(-.05f, -.13f, t.x) * sin(t.y * 60.f)));
    { const float2 g = (t - float2(-.050f, -.090f)) * float2(1.f, 1.15f); const float l = length(g); bm_poser(r, float3(.010f, .150f, .070f) + float3(.16f, .78f, .26f) * exp(-dot(g - float2(.030f, .030f), g - float2(.030f, .030f)) * 260.f) * (.6f + .7f * tripHash(floor(g * 62.f))), smoothstep(-px, px, .118f - l)); } // la gorge
    const float bec = bm_seg(p, float2(.47f, .385f), float2(.98f, .455f)); bm_poser(r, mix(float3(.86f, .36f, .24f), float3(.05f), smoothstep(.80f, .92f, p.x)), 1.f - smoothstep(.020f, .020f + px, bec + .010f * smoothstep(.6f, 1.f, p.x)));
    bm_poser(r, float3(.005f), 1.f - smoothstep(.026f, .026f + px, length(t - float2(.050f, .020f)))); bm_poser(r, float3(1.f), 1.f - smoothstep(.008f, .008f + px, length(t - float2(.058f, .030f))));
    { const float2 e = p - float2(.06f, .06f); const float a = atan2(e.y, e.x), l = length(e), va = .30f * sin(temps * 19.f); // l'aile proche
      const float f = smoothstep(.70f + va, 1.05f + va, a) * smoothstep(2.75f + va, 2.20f + va, a) * smoothstep(1.10f, .50f, l); bm_poser(r, float3(.045f, .062f, .070f) + float3(.16f, .21f, .20f) * smoothstep(.55f, 1.05f, l) + .05f * sin(a * 19.f), (.34f + .40f * smoothstep(1.05f, .30f, l)) * f); }
    return r;
}

// ── La forêt, en couches qui glissent l'une sur l'autre ─────────────────────
static float4 bm_bambous(float2 q, float pas, float R0, float graine, float px, float temps) {
    float4 r = float4(0.f); const float k0 = floor(q.x / pas);
    for (int i = -1; i <= 1; ++i) {
        const float k = k0 + float(i), h = tripHash(float2(k, graine)), h2 = tripHash(float2(k, graine + 3.7f)); if (h2 < .20f) continue;
        const float R = R0 * (.65f + .7f * h), e = (q.x - (k + .5f + .55f * (h - .5f)) * pas - ((h2 - .6f) * .20f + .010f * sin(temps * .7f + k)) * q.y) / R; if (abs(e) > 1.f + 2.f * px / R) continue;
        const float L = R * 5.5f, an = L * .5f - abs((fract(q.y / L + h * 7.f) - .5f) * L), rond = sqrt(saturate(1.f - e * e)); float3 c = mix(float3(.150f, .270f, .055f), float3(.520f, .430f, .130f), smoothstep(.45f, .9f, h)) * (.20f + .62f * rond + .30f * saturate(e));
        c += float3(.55f, .50f, .25f) * .35f * exp(-pow((e - .48f) / .15f, 2.f)); c *= 1.f - .62f * exp(-pow(an / (R * .16f), 2.f)); c += float3(.30f, .30f, .18f) * .35f * rond * exp(-pow((an - R * .32f) / (R * .14f), 2.f)); bm_poser(r, c, 1.f - smoothstep(1.f - px / R, 1.f + px / R, abs(e)));
    }
    return r;
}
static float2 bm_palme(float2 e, float L, float N, float chute, float tourne, thread float& qui) { // autour d'une souche : place le long de la palme, écart à sa nervure (cm)
    float r = length(e); e.y += chute * r * r / L; r = length(e); const float pas = bm_tau / N, a = atan2(e.y, e.x + 1e-4f) / pas + tourne; qui = round(a); return float2(r / L, (a - qui) * pas * r);
}
static float4 bm_fougere(float2 q, float pas, float L, float V, float graine, float px, float temps, float basse) { // la fougère arborescente
    const float k = floor(q.x / pas), h = tripHash(float2(k, graine)), h2 = tripHash(float2(k, graine + 5.f)); float4 r = float4(0.f); if (h2 < .16f) return r;
    const float2 e = q - float2((k + .5f + .20f * (h - .5f)) * pas, V * (.72f + .56f * h)); const float R = 10.f + 6.f * h2, u = (e.x + 7.f * sin(e.y * .013f + k)) / R;
    if (e.y < 8.f) bm_poser(r, mix(float3(.055f, .040f, .028f), float3(.165f, .115f, .070f), tripBruit(float2(u * 2.f, e.y * .16f))) * (.35f + .75f * sqrt(saturate(1.f - u * u))), 1.f - smoothstep(1.f - px / R, 1.f + px / R, abs(u)));
    for (int j = 0; j < 2; ++j) {
        float i; const float l0 = L * (j ? 1.f : .84f); const float2 f = bm_palme(e, l0, 11.f, .58f, h * 3.f + float(j) * .5f + .035f * (1.f + 1.5f * basse) * sin(temps * .8f + k + float(j)), i); if (f.x > 1.f) continue;
        const float s = f.x, l = abs(f.y), W = l0 * .165f * pow(max(sin(3.1416f * pow(s, .60f)), 0.f), .75f), dent = l0 * .036f, t = abs(fract((s * l0 + l * .62f) / dent) - .5f) * 2.f, bord = smoothstep(-px, px, W - l);
        float a = bord * smoothstep(-px / dent, px / dent, .28f + .52f * sqrt(1.f - saturate(l / max(W, 1e-3f))) - t); a = mix(a, .60f * bord, smoothstep(.12f, .45f, px / dent)); a = max(a, (1.f - smoothstep(1.3f, 1.3f + px, l)) * smoothstep(1.f, .96f, s));
        const float3 c = mix(float3(.026f, .110f, .030f), float3(.380f, .540f, .095f), saturate(.10f + .58f * s + .40f * (tripHash(float2(fmod(i + 44.f, 11.f), k)) - .35f))) * (.72f + .42f * step(0.f, f.y)) * (j ? 1.f : .60f); bm_poser(r, mix(c, float3(.340f, .280f, .095f), 1.f - smoothstep(.8f, 1.5f + px, l)), a);
    }
    return r;
}
static float4 bm_bananier(float2 q, float pas, float L, float graine, float px, float temps, float basse) {
    const float k = floor(q.x / pas), h = tripHash(float2(k, graine)), h2 = tripHash(float2(k, graine + 5.f)); float4 r = float4(0.f); if (h2 < .26f) return r;
    const float2 e = q - float2((k + .5f + .24f * (h - .5f)) * pas, 40.f + 90.f * h); const float u = e.x / 14.f; if (e.y < 14.f) bm_poser(r, mix(float3(.170f, .230f, .070f), float3(.330f, .260f, .120f), tripBruit(float2(u * 1.5f, e.y * .05f))) * (.30f + .80f * sqrt(saturate(1.f - u * u))), 1.f - smoothstep(1.f - px / 14.f, 1.f + px / 14.f, abs(u)));
    for (int j = 0; j < 2; ++j) {
        float i; const float l0 = L * (j ? 1.f : .80f); const float2 f = bm_palme(e, l0, 8.f, .44f, h * 4.f + float(j) * .5f + .030f * (1.f + 1.5f * basse) * sin(temps * .7f + k * 1.7f + float(j)), i); if (f.x > 1.f || f.x < .09f) continue;
        const float s = (f.x - .09f) / .91f, l = abs(f.y), hi = tripHash(float2(fmod(i + 32.f, 8.f), k)), W = l0 * .160f * pow(max(sin(3.1416f * pow(s, .72f)), 0.f), .60f) * (1.f - .50f * smoothstep(.58f, .72f, tripBruit(float2(s * 17.f + hi * 40.f, f.y > 0.f ? 3.f : 8.f))));
        float3 c = mix(float3(.045f, .180f, .040f), float3(.460f, .620f, .120f), saturate(.18f + .42f * s + .50f * (hi - .4f))); c *= (1.f - .24f * smoothstep(.55f, .95f, .5f + .5f * cos((s * l0 - l * .45f) * .55f)) * smoothstep(5.f, 1.5f, px)) * (f.y > 0.f ? 1.12f : .70f) * (.70f + .35f * l / max(W, 1.f));
        bm_poser(r, mix(c, float3(.60f, .66f, .28f), 1.f - smoothstep(1.4f, 2.4f + px, l)), smoothstep(-px, px, W - l));
    }
    return r;
}
static float4 bm_heliconia(float2 q, float pas, float graine, float px) { // la pince de homard : vert, or, rouge, elle pousse toute seule aux couleurs de l'île
    const float k = floor(q.x / pas), h = tripHash(float2(k, graine)); float4 r = float4(0.f); const float2 e = q - float2((k + .5f + .3f * (h - .5f)) * pas, 330.f + 110.f * (h - .5f)); const float y = -e.y, ax = 4.f * sin(y * .15f); if (h < .34f || abs(e.x) > 56.f || y < -60.f || y > 214.f) return r;
    bm_poser(r, float3(.52f, .26f, .13f), 1.f - smoothstep(2.4f, 2.4f + px, abs(e.x - ax))); const float n0 = floor(y / 21.f);
    for (int j = -1; j <= 2; ++j) { const float n = n0 + float(j); if (n < 0.f || n > 8.f) continue; const float L = 46.f * (1.f - .055f * n), x = (e.x - ax) * (fmod(n, 2.f) < .5f ? 1.f : -1.f); if (x < 0.f || x > L) continue; const float w = 12.f * (1.f - x / L) * (.35f + .65f * smoothstep(0.f, .20f, x / L)), dy = y - (n + .9f) * 21.f + .46f * x, f = w - abs(dy);
        float3 c = mix(bm_Braise, bm_Or, smoothstep(.50f, .85f, x / L)) * (.78f + .30f * dy / max(w, 1.f)); c = mix(c, float3(.16f, .46f, .10f), smoothstep(4.5f, 2.f, f) * step(dy, 0.f)); bm_poser(r, c, smoothstep(-px, px, f)); }
    return r;
}
static float4 bm_case(float2 p, float px, thread float3& lueur) { // une case de planches peintes ; p : cm depuis le sol, centrée
    float4 r = float4(0.f); const float ax = abs(p.x); lueur = float3(0.f); if (ax > 300.f || p.y > 380.f) return r; const float net = smoothstep(6.f, 2.f, px);
    if (ax < 236.f && p.y < 262.f) {
        const float pl = floor(p.x / 24.f), hp = tripHash(float2(pl, 3.f)); float3 c = bm_rasta(floor(p.y / 88.f)) * (.50f + .32f * hp); c = mix(c, float3(.250f, .190f, .135f), .75f * smoothstep(.48f, .74f, tripNuage(p * float2(.055f, .013f) + pl))); c *= 1.f - .65f * net * smoothstep(1.8f, .5f, abs(fract(p.x / 24.f + .5f) - .5f) * 24.f);
        const float2 po = abs(p - float2(-118.f, 98.f)) - float2(48.f, 98.f), fe = abs(p - float2(92.f, 156.f)) - float2(62.f, 42.f); const float dp = max(po.x, po.y), df = max(fe.x, fe.y);
        if (dp < 0.f) { const float g = fract(p.x / 7.f) - .5f, b = length(float2(g * 7.f, (fract(p.y / 9.f + tripHash(float2(floor(p.x / 7.f), 1.f))) - .5f) * 9.f)); c = float3(.120f, .075f, .030f); c = mix(c, bm_rasta(floor(p.x / 7.f) + floor(p.y / 60.f)) * .9f, net * (1.f - smoothstep(2.6f, 3.2f, b))); lueur = float3(.50f, .30f, .10f) * .35f; }
        if (df < 0.f) { c = float3(.05f); lueur = float3(1.f, .66f, .26f) * (.62f + .30f * smoothstep(60.f, 0.f, length(p - float2(92.f, 140.f)))) * step(3.5f, min(abs(p.x - 92.f), abs(p.y - 160.f))); }
        c = mix(c, float3(.62f, .55f, .36f), net * max(smoothstep(9.f, 7.f, abs(dp - 4.f)), smoothstep(9.f, 7.f, abs(df - 4.f))) * step(0.f, min(dp, df))); bm_poser(r, c * (.45f + .55f * smoothstep(262.f, 190.f, p.y)), 1.f);
    }
    const float toit = 252.f + 108.f * (1.f - ax / 292.f); if (p.y > 246.f && p.y < toit && ax < 292.f) bm_poser(r, mix(float3(.300f, .325f, .335f), float3(.330f, .170f, .095f), smoothstep(.42f, .70f, tripNuage(p * .021f + 5.f))) * (.62f + .38f * cos(p.x * .42f) * net), 1.f);
    return r;
}
static float bm_feuille(float2 f, float w) { return w * (1.f - pow(abs(f.x) / .42f, 2.f)) - abs(f.y); }
static float4 bm_feuillage(float2 q, float pas, float graine, float px, float seuil) { // la voûte : des feuilles longues, et des trous
    float4 r = float4(0.f); const float dens = tripBruit(q * .0042f + graine);
    for (int j = 0; j < 3; ++j) { const float2 g = bm_rot(q, float(j) * 1.1f + .4f) / pas + float(j) * .37f, id = floor(g); const float h = tripHash(id + graine + float(j) * 7.f), h2 = tripHash(id * 1.7f + graine + 3.f); if (dens + .45f * h2 < seuil) continue;
        const float2 f = bm_rot(fract(g) - .5f, h * bm_tau); bm_poser(r, mix(float3(.040f, .135f, .025f), float3(.440f, .560f, .100f), h2) * (f.y > 0.f ? 1.10f : .72f), smoothstep(-px / pas, px / pas, bm_feuille(f, .120f + .05f * h2))); }
    return r;
}
// La tonnelle : poteaux, lisses, ligatures vert, or et braise. C'est elle qui montre le mur où la boule rebondit.
static float3 bm_canne(float e, float long_, float R, float3 L) { const float rond = sqrt(saturate(1.f - e * e)), an = abs(fract(long_ / (R * 6.f)) - .5f) * R * 6.f; float3 c = mix(float3(.430f, .330f, .115f), float3(.640f, .540f, .200f), tripBruit(float2(long_ * .02f, e))) * (.25f + .60f * rond + .25f * saturate(e * L.x)); c += float3(.60f, .52f, .28f) * .30f * exp(-pow((e - .4f) / .18f, 2.f)); return c * (1.f - .55f * exp(-pow(an / (R * .15f), 2.f))); }
static float4 bm_treille(float2 q, float H, float px) {
    float4 r = float4(0.f); const float u = q.x - round(q.x / bm_kPas) * bm_kPas;
    for (int j = 0; j < 2; ++j) { const float y = (j ? H - 30.f : 92.f) + 3.f * sin(q.x * .0071f + float(j) * 2.f), e = (q.y - y) / 7.f; bm_poser(r, bm_canne(e, q.x, 7.f, float3(1.f)), 1.f - smoothstep(1.f - px / 7.f, 1.f + px / 7.f, abs(e))); }
    const float e = u / 11.f; bm_poser(r, bm_canne(e, q.y + 40.f * round(q.x / bm_kPas), 11.f, float3(1.f)), 1.f - smoothstep(1.f - px / 11.f, 1.f + px / 11.f, abs(e)));
    for (int j = 0; j < 2; ++j) { const float v = q.y - (j ? H - 30.f : 92.f), a = smoothstep(-px, px, min(16.f - abs(u), 15.f - abs(v))); if (a > 0.f) bm_poser(r, bm_rasta(floor((v + 15.f) / 10.f)) * (.55f + .55f * sqrt(saturate(1.f - u * u / 256.f))) * (.75f + .25f * cos((v + u * .4f) * 1.9f)), a); }
    return r;
}
static float4 bm_arceau(float2 q, float px) { // au-dessus : une canne en travers à chaque poteau, deux en long. q : travers, chemin
    float4 r = float4(0.f); for (int j = 0; j < 2; ++j) { const float e = (abs(q.x) - (j ? 150.f : 330.f)) / 6.f; bm_poser(r, bm_canne(e, q.y, 6.f, float3(1.f)) * .8f, 1.f - smoothstep(1.f - px / 6.f, 1.f + px / 6.f, abs(e))); }
    const float e = (q.y - round(q.y / bm_kPas) * bm_kPas) / 11.f; bm_poser(r, bm_canne(e, q.x + 900.f, 11.f, float3(1.f)) * .85f, 1.f - smoothstep(1.f - px / 11.f, 1.f + px / 11.f, abs(e))); return r;
}
static float4 bm_planches(float2 q, float px) { // le tablier du pont. q : travers, chemin
    const float k = floor(q.y / 58.f), h = tripHash(float2(k, 6.f)), dz = (fract(q.y / 58.f) - .5f) * 58.f - (h - .5f) * 3.f, a = smoothstep(-px, px, 23.f - abs(dz)); const float g = tripBruit(float2(q.x * .035f + h * 50.f, dz * .35f)); float3 c = mix(float3(.150f, .098f, .060f), float3(.370f, .265f, .165f), .6f * g + .4f * h) * (1.f - .4f * smoothstep(18.f, 23.f, abs(dz)));
    float4 r = float4(0.f); bm_poser(r, c, a); const float e = (abs(q.x) - 250.f) / 7.f; bm_poser(r, bm_rasta(floor(q.y / 19.f)) * .55f * sqrt(saturate(1.f - e * e)), 1.f - smoothstep(1.f - px / 7.f, 1.f + px / 7.f, abs(e))); return r;
}
static float3 bm_sentier(float2 q, float3 d, float px, float temps) { // terre rouge, dalles, mousse, feuilles tombées, flaques
    const float n = tripNuage(q * .021f); float3 c = mix(float3(.150f, .088f, .052f), float3(.285f, .175f, .098f), n); float2 g = q / float2(158.f, 124.f); g.x += .5f * fmod(abs(floor(g.y)), 2.f); const float2 id = floor(g), f = abs(fract(g) - .5f); const float h = tripHash(id);
    const float e = .455f - .05f * h - .05f * tripBruit(q * .045f) - pow(pow(f.x, 5.f) + pow(f.y, 5.f), .2f), dalle = smoothstep(-.012f, .012f, e) * step(.22f, h) * smoothstep(345.f, 300.f, abs(q.x)); c = mix(c, mix(float3(.150f, .150f, .130f), float3(.330f, .305f, .235f), .55f * n + .45f * h) * (.75f + .35f * smoothstep(0.f, .10f, e)), dalle); c *= 1.f - .55f * exp(-pow(e / .028f, 2.f)) * step(.22f, h);
    c = mix(c, float3(.070f, .165f, .035f) * (.6f + .9f * tripBruit(q * .14f)), max(smoothstep(.55f, .72f, tripNuage(q * .009f + 3.f)), smoothstep(270.f, 430.f, abs(q.x)))); const float4 fe = bm_feuillage(q, 62.f, 41.f, px, 1.02f); c = c * (1.f - fe.a) + fe.rgb * float3(1.35f, .75f, .8f);
    const float flaque = smoothstep(.605f, .640f, tripNuage(q * .0062f + 7.f)); const float3 r = normalize(float3(d.x + .05f * sin(q.y * .05f + temps), max(-d.y, .03f), d.z)); return mix(c, bm_ciel(r, temps) * (.35f + .65f * smoothstep(.38f, .60f, tripNuage(q * .012f + r.xz * 2.f))) * .75f, flaque * (.25f + .70f * pow(1.f - saturate(-d.y), 3.f)));
}
static float bm_tache(float2 q, float temps) { return smoothstep(.44f, .66f, tripNuage(q * .0056f + float2(temps * .012f, 0.f))); } // le soleil à travers la voûte
static void bm_empiler(thread float4& acc, float4 f, float t, float3 br, float F) { const float k = 1.f - exp(-t / F); acc += (1.f - acc.a) * float4(mix(f.rgb, br * f.a, k), f.a); }

static float3 bm_paroi(TripPoint p) {
    const float H = 2.f * p.demi.y, pix = min(p.grain / max(p.distance, 1.f), .0045f), temps = p.horloge, basse = p.battement, nu = smoothstep(3.02f, 3.70f, p.niveau); const float3 o = float3(p.oeil.x, p.demi.y - p.oeil.y, p.oeil.z), d = float3(p.regard.x, -p.regard.y, p.regard.z), br = bm_brume(d);
    const float3 P = float3(p.repos.x, p.demi.y - p.repos.y, p.repos.z + p.chemin); const float px = max(pix * p.distance, .3f); float3 c;
    if (p.sorte == 0) {
        float4 acc = float4(0.f); bm_empiler(acc, bm_treille(P.zy, H, px), p.distance, br, 5200.f); const float cote = p.repos.x < 0.f ? -1.f : 1.f, dx = max(cote * d.x, 1e-3f), decal = cote * 730.f; const float ecarts[5] = {34.f, 150.f, 330.f, 600.f, 980.f};
        for (int i = 0; i < 5 && acc.a < .985f && nu < .99f; ++i) { // au niveau 4, la tonnelle seule : le reste est ouvert
            const float t = (p.demi.x + ecarts[i] - cote * o.x) / dx; const float2 q = float2(o.z + d.z * t + p.chemin + decal + float(i) * 1310.f, o.y + d.y * t); if (t > 14000.f || q.y < 0.f) break; const float g = max(pix * t, .3f), part = 1.f - nu * (i < 2 ? .92f : .55f + .3f * step(tripHash(float2(floor(q.x / 900.f), 4.f)), .5f)); float4 f = float4(0.f); float3 lu = float3(0.f);
            if (i == 0) { f = bm_bananier(q, 610.f, 300.f, 3.f + cote, g, temps, basse); const float4 e = bm_heliconia(q + float2(260.f, 0.f), 560.f, 7.f + cote, g); f = e + f * (1.f - e.a); }
            else if (i == 1) { const float kc = floor(q.x / 2900.f), xc = q.x - (kc + .5f) * 2900.f; if (tripHash(float2(kc, 9.f + cote)) > .30f && abs(xc) < 300.f) f = bm_case(float2(xc, q.y), g, lu); if (f.a < .5f) { const float4 e = bm_fougere(q, 470.f, 232.f, 190.f, 12.f + cote, g, temps, basse); f = abs(xc) < 380.f ? f : f + e * (1.f - f.a); } }
            else if (i == 2) f = bm_bambous(q, 92.f, 12.f, 21.f + cote, g, temps);
            else if (i == 3) { f = bm_fougere(q, 560.f, 275.f, 380.f, 31.f + cote, g, temps, basse); const float4 e = bm_bambous(q, 130.f, 15.f, 34.f + cote, g, temps); f += e * (1.f - f.a); }
            else f = bm_bambous(q, 170.f, 22.f, 44.f + cote, g, temps);
            const float s = bm_tache(q + float(i) * 311.f, temps); f.rgb = f.rgb * mix(float3(.27f, .43f, .50f), float3(1.62f, 1.30f, .70f), s) + lu * f.a; bm_empiler(acc, f * part, t, br, 5600.f);
        }
        c = acc.rgb; if (acc.a < .985f && nu < .99f) { // derrière : le sous-bois, ou la vallée
            const float ts = d.y < -1e-3f ? -o.y / d.y : 1e6f; float3 fond;
            if (ts < 5000.f) { const float2 q = float2(o.x + d.x * ts, o.z + d.z * ts + p.chemin); fond = mix(float3(.035f, .080f, .028f), float3(.130f, .185f, .055f), tripNuage(q * .03f)) * mix(float3(.6f, .8f, .9f), float3(1.6f, 1.3f, .75f), bm_tache(q, temps)); fond = mix(fond, br, 1.f - exp(-ts / 5600.f)); } else fond = mix(bm_vallee(d, float3(0.f, 205.f, temps * 1.5f), temps, pix), br, .15f * (1.f - nu));
            c += (1.f - acc.a) * fond;
        }
    } else if (p.sorte == 1) {
        float4 acc = float4(0.f); bm_empiler(acc, bm_arceau(P.xz, px), p.distance, br, 5200.f); const float hauts[3] = {30.f, 150.f, 330.f};
        for (int i = 0; i < 3 && acc.a < .985f && nu < .99f; ++i) { const float t = (H + hauts[i] - o.y) / max(d.y, 1e-3f); if (t > 12000.f) break; const float2 q = float2(o.x + d.x * t, o.z + d.z * t + p.chemin); float4 f = bm_feuillage(q + float(i) * 517.f, 74.f + 34.f * float(i), 5.f + float(i) * 9.f, max(pix * t, .3f), .60f + .40f * exp(-pow(q.x / 150.f, 2.f)) + .8f * nu); f.rgb *= mix(float3(.38f, .55f, .55f), float3(1.9f, 1.65f, .85f), bm_tache(q * 1.4f + float(i) * 91.f, temps)); bm_empiler(acc, f, t, br, 6500.f); }
        c = acc.rgb + (1.f - acc.a) * mix(bm_ciel(d, temps), br, .35f * (1.f - saturate(d.y * 3.f)));
    } else {
        c = nu < .99f ? bm_sentier(P.xz, d, px, temps) * mix(float3(.40f, .55f, .62f), float3(2.1f, 1.65f, .95f), bm_tache(P.xz, temps)) : float3(0.f); const float4 pl = bm_planches(P.xz, px); c = mix(c, pl.rgb * float3(1.25f, 1.10f, .85f) + (1.f - pl.a) * br * .6f, nu); c = mix(c, br, 1.f - exp(-p.distance / 7500.f));
    }
    // Les rais : la poussière s'allume là où la voûte laisse passer le soleil.
    float rai = 0.f; for (int i = 0; i < 5; ++i) { const float t = min(p.distance, 4200.f) * (float(i) + .3f + .4f * tripHash(p.repos.xy + float(i))) / 5.f; const float3 q = o + d * t; rai += bm_tache(float2(q.x, q.z + p.chemin) + bm_Soleil.xz / bm_Soleil.y * (H + 160.f - q.y) * .35f, temps); }
    c += float3(1.f, .74f, .36f) * .032f * rai * (.35f + 1.2f * pow(saturate(dot(d, bm_Soleil)), 2.f)) * (1.f - .5f * nu) * smoothstep(0.f, 1500.f, p.distance);
    if (p.rayon > 0.f) { const float3 v = p.boule - p.repos; c *= 1.f + .85f / (1.f + dot(v, v) / 42000.f); }
    return c * bm_Jour;
}

// ── En vol, 2 : la grotte aux gravures ──────────────────────────────────────
static float bm_glyphe(float2 p, int g) { // gravures taïnos : distance au trait
    const float r = length(p), a = atan2(p.y, p.x + 1e-4f); const float2 q = float2(abs(p.x), p.y);
    if (g == 0) { const float s = bm_tau / 12.f; float d = min(abs(r - .50f), abs(length(q - float2(.19f, .10f)) - .080f)); d = min(d, abs(length((p - float2(0.f, -.20f)) * float2(.70f, 1.35f)) - .115f)); return min(d, length(float2(max(abs(r - .72f) - .10f, 0.f), (fract(a / s + .5f) - .5f) * s * r))); }
    if (g == 1) return max(abs(fract(r / .150f - a / bm_tau) - .5f) * .150f, r - .72f);
    if (g == 2) { float d = min(bm_seg(p, float2(0.f, .30f), float2(0.f, -.18f)), abs(length(p - float2(0.f, .46f)) - .15f)); d = min(d, min(bm_seg(q, float2(0.f, .20f), float2(.31f, .12f)), bm_seg(q, float2(.31f, .12f), float2(.35f, .52f)))); d = min(d, min(bm_seg(q, float2(.35f, .52f), float2(.26f, .66f)), bm_seg(q, float2(.35f, .52f), float2(.46f, .65f)))); d = min(d, min(bm_seg(q, float2(0.f, -.18f), float2(.27f, -.34f)), bm_seg(q, float2(.27f, -.34f), float2(.20f, -.72f)))); return min(d, bm_seg(q, float2(.20f, -.72f), float2(.38f, -.74f))); }
    float d = min(bm_seg(p, float2(0.f, .30f), float2(0.f, -.30f)), abs(length(p - float2(0.f, .42f)) - .12f)); d = min(d, q.y > -.12f ? abs(length(q - float2(.36f, -.12f)) - .36f) : 1e3f); return min(d, min(bm_seg(q, float2(0.f, -.30f), float2(.20f, -.62f)), bm_seg(p, float2(0.f, -.30f), float2(0.f, -.66f))));
}
static float3 bm_flamme(float2 p, float temps) { // p : mètres depuis le foyer
    const float n = tripNuage(float2(p.x * 2.4f + 3.f, p.y * 1.7f - temps * 1.5f)), n2 = tripNuage(float2(p.x * 5.f, p.y * 3.6f - temps * 2.4f)), l = .86f * pow(saturate(1.f - p.y / 2.0f), 1.1f) * smoothstep(-.30f, .30f, p.y) * (.55f + .95f * n), f = saturate(1.f - abs(p.x + .35f * (n - .5f) * p.y) / max(l, 1e-3f)) * smoothstep(.10f, .50f, n2 + .55f - .28f * p.y) * step(-.2f, p.y);
    return mix(float3(.62f, .28f, .07f), float3(1.f, .78f, .36f), smoothstep(.20f, .90f, f)) * .66f * smoothstep(.02f, .50f, f);
}
static float4 bm_tambour(float2 p, float g, float frappe, float temps, float aa) { // un joueur assis de face, dreadlocks et bonnet, son tambour devant lui. p : mètres depuis le sol
    float4 r = float4(0.f); if (abs(p.x) > .8f || p.y > 1.75f || p.y < -.05f) return r; const float cote = p.x < 0.f ? -1.f : 1.f, ax = abs(p.x), leve = .24f * saturate(cote * frappe); p.x += .02f * sin(temps * .9f + g * 5.f) * p.y;
    const float3 peau = float3(.190f, .115f, .078f), habit = g < .35f ? float3(.42f, .37f, .27f) : g < .7f ? float3(.13f, .27f, .17f) : float3(.36f, .22f, .13f);
    float f = min(bm_seg(float2(ax, p.y), float2(.10f, .34f), float2(.46f, .30f)) - .105f, bm_seg(float2(ax, p.y), float2(.46f, .30f), float2(.36f, .02f)) - .075f); bm_poser(r, habit * .55f * smoothstep(.02f, -.10f, f), smoothstep(aa, -aa, f));
    f = (length((p - float2(0.f, .74f)) / float2(.245f, .36f)) - 1.f) * .245f; bm_poser(r, habit * (.45f + .75f * sqrt(saturate(-f / .245f))), smoothstep(aa, -aa, f));
    for (int i = -3; i <= 3; ++i) { const float x = float(i); f = bm_seg(p, float2(.040f * x, 1.27f), float2(.078f * x + .02f * sin(temps * 1.1f + x), .86f + .04f * abs(x))) - .030f; bm_poser(r, float3(.080f, .052f, .036f) * (.7f + .5f * sin(p.y * 70.f + x * 2.f)), smoothstep(aa, -aa, f)); }
    f = (length((p - float2(0.f, 1.27f)) / float2(.115f, .145f)) - 1.f) * .115f; bm_poser(r, peau * (.55f + .95f * sqrt(saturate(-f / .115f))), smoothstep(aa, -aa, f)); bm_poser(r, float3(.03f), smoothstep(aa, -aa, bm_seg(float2(ax, p.y), float2(.028f, 1.295f), float2(.066f, 1.30f)) - .008f)); bm_poser(r, float3(.070f, .048f, .035f), smoothstep(aa, -aa, (length((p - float2(0.f, 1.165f)) / float2(.080f, .075f)) - 1.f) * .075f));
    f = max((length((p - float2(.01f, 1.41f)) / float2(.175f, .150f)) - 1.f) * .150f, 1.335f - p.y); bm_poser(r, bm_rasta(floor((p.y - 1.335f) / .062f)) * (.55f + .6f * sqrt(saturate(-f / .15f))), smoothstep(aa, -aa, f));
    const float w = .225f - .10f * (p.y - .05f); f = max(ax - w, max(p.y - .60f, .02f - p.y)); bm_poser(r, bm_rasta(floor((p.y - .02f) / .195f)) * (.35f + .85f * sqrt(saturate(1.f - ax * ax / (w * w)))) * (1.f - .5f * smoothstep(.02f, .008f, abs(fract(p.y / .195f - .1f) - .5f) * .195f)), smoothstep(aa, -aa, f));
    f = (length((p - float2(0.f, .60f)) / float2(.205f, .045f)) - 1.f) * .045f; bm_poser(r, float3(.62f, .53f, .38f), smoothstep(aa, -aa, f)); const float2 m = float2(.13f, .66f + leve), c = float2(.36f, .70f + .3f * leve);
    f = min(bm_seg(float2(ax, p.y), float2(.21f, 1.00f), c) - .052f, bm_seg(float2(ax, p.y), c, m) - .040f); bm_poser(r, mix(habit, peau, smoothstep(.34f, .30f, ax) * step(p.y, .92f)) * .95f, smoothstep(aa, -aa, f)); bm_poser(r, peau * 1.25f, smoothstep(aa, -aa, length(float2(ax, p.y) - m) - .052f)); return r;
}
static float3 bm_grotte(float3 d, float s, float temps, float battement, float mesure, float pixel) {
    const float dz = max(d.z, .08f), feu = .86f + .10f * sin(temps * 2.1f) + .05f * sin(temps * 3.7f); const float3 o = float3(.4f * sin(s * 5.f), 1.75f, 41.4f * pow(smoothstep(0.f, .92f, s), .85f)), chaud = float3(1.f, .62f, .25f); float3 c = float3(0.f); float voir = 1.f; const float j0 = floor(o.z / 4.6f) + 1.f;
    for (int i = 0; i < 8 && voir > .01f; ++i) { // des arches de roche, l'une derrière l'autre, frisées par le feu du fond
        const float j = j0 + float(i), Z = j * 4.6f; if (Z > 37.f) break; const float t = (Z - o.z) / dz; const float2 P = o.xy + d.xy * t - float2(.8f * sin(j * 1.3f), 2.15f + .25f * sin(j * 2.f)); const float r = length(P * float2(.80f, 1.f)), a = atan2(P.y, P.x + 1e-4f), n = tripNuage(float2(cos(a), sin(a)) * 2.1f + j * 5.3f);
        const float dent = 2.f * smoothstep(0.f, 1.4f, P.y) * pow(tripBruit(float2(P.x * 2.3f + j * 9.f, j)), 5.f), e = r - (2.45f + 2.f * n - dent), aa = pixel * t * 1.2f, roche = smoothstep(-aa, aa, e); if (roche < .003f) continue; const float g = tripNuage(P * 1.7f + j * 3.f), pres = 1.f - smoothstep(37.f, 0.f, Z) * .55f;
        float3 m = mix(float3(.016f, .016f, .024f), float3(.085f, .062f, .052f), g * g * 1.6f) * (.55f + .9f * tripBruit(P * 7.f)); m += chaud * feu * pres * (.62f * exp(-max(e, 0.f) / .07f) + .15f * exp(-max(e, 0.f) / .45f)) * (.35f + .85f * g);
        const float pa = bm_tau / 9.f, ia = floor(a / pa), hg = tripHash(float2((ia < -4.f ? ia + 9.f : ia) + 20.f, j)); if (hg > .20f && sin((ia + .5f) * pa) > -.25f && e < 3.f) { const float2 u = bm_rot(float2(-(a - (ia + .5f) * pa) * r, e - 1.05f), (hg - .5f) * .5f) / (.62f + .25f * hg); const float dg = bm_glyphe(u, int(hg * 40.f) & 3), q = pow(.5f + .5f * cos(bm_tau * (mesure - .16f * j)), 3.f); m += float3(1.f, .74f, .30f) * ((1.f - smoothstep(.026f, .026f + aa * 1.6f, dg)) * (.30f + 1.25f * q) + .16f * exp(-dg * 11.f) * (.25f + q)); }
        c += voir * roche * mix(m, float3(.085f, .046f, .026f), 1.f - exp(-t / 40.f)); voir *= 1.f - roche;
    }
    if (voir > .01f) { // la salle du fond : le feu, cinq joueurs, leurs ombres sur la paroi
        const float t = (47.5f - o.z) / dz; const float2 P = o.xy + d.xy * t; float3 m = mix(float3(.105f, .062f, .042f), float3(.200f, .118f, .072f), tripNuage(P * .55f)) * feu * (.30f + 1.2f * exp(-length(P - float2(0.f, 1.f)) * .24f)); if (P.y < 0.f) m = float3(.120f, .078f, .052f) * exp(-abs(P.x) * .12f) * feu;
        for (int i = 0; i < 5; ++i) { const float x = float(i) - 2.f; const float2 q = (P - float2(x * 3.7f, -.2f)) / 3.1f; if (abs(q.x) < .8f && q.y < 1.75f && q.y > 0.f) m *= 1.f - .72f * bm_tambour(q, .2f, sin(temps * 3.665f + x * 2.f), temps, .06f).a; }
        const float t2 = (44.8f - o.z) / dz; const float2 Q = o.xy + d.xy * t2; for (int i = 0; i < 5; ++i) { const float x = float(i) - 2.f; const float4 b = bm_tambour(Q - float2(x * 1.30f, .10f * abs(x) - .05f), tripHash(float2(x, 2.f)), mix(sin(temps * 3.665f + x * 2.f), battement * 2.f - 1.f, i == 2 ? .7f : 0.f), temps, pixel * t2); m = m * (1.f - b.a) + b.rgb * chaud * .60f * feu * (1.15f - .16f * abs(x)); }
        const float t3 = (43.4f - o.z) / dz; const float2 F = o.xy + d.xy * t3; m += bm_flamme(F, temps) + chaud * .20f * feu * exp(-length(F - float2(0.f, .7f)) * .95f); for (int i = 0; i < 9; ++i) { const float h = tripHash(float2(float(i), 6.f)), v = fract(temps * (.16f + .10f * h) + h * 7.f); m += chaud * 1.3f * (1.f - v) * exp(-dot(F - float2((h - .5f) * 1.1f + .3f * sin(v * 9.f + h * 30.f), .5f + 3.4f * v), F - float2((h - .5f) * 1.1f + .3f * sin(v * 9.f + h * 30.f), .5f + 3.4f * v)) * 900.f); }
        const float2 B = (F - float2(0.f, .02f)); if (abs(B.y) < .13f && abs(B.x) < .62f) m = mix(m, float3(.09f, .055f, .035f), smoothstep(.10f, .06f, min(bm_seg(B, float2(-.52f, -.03f), float2(.40f, .07f)), bm_seg(B, float2(.52f, -.03f), float2(-.40f, .07f)))));
        c += voir * m;
    }
    return c;
}

// ── En vol, 3 : la rivière aux lucioles, sur un radeau de bambou ────────────
static float3 bm_rive(float3 o, float3 d, float temps, float pixel) { // ce qu'on voit au-dessus de l'eau
    const float h = max(d.y, 0.f); const float3 L = normalize(float3(-.30f, .34f, 1.f)); const float s = dot(d, L); float3 c = mix(float3(.052f, .135f, .150f), float3(.008f, .022f, .060f), smoothstep(0.f, .65f, h)); c += float3(.50f, .62f, .58f) * (.16f * pow(saturate(s), 40.f) + .10f * pow(saturate(s), 6.f));
    const float2 l = (d.xy / max(d.z, .05f) - L.xy / L.z) / .098f; const float r = length(l); if (r < 1.f) c = mix(c, float3(.92f, .90f, .74f) * (.62f + .42f * tripNuage(l * 2.6f + 4.f)), smoothstep(1.f, .96f, r)); else { const float2 g = d.xy / max(d.z, .2f) * 46.f; const float st = tripHash(floor(g)); c += float3(.7f, .85f, 1.f) * .75f * step(.965f, st) * exp(-dot(fract(g) - .5f, fract(g) - .5f) * 60.f) * smoothstep(.05f, .4f, h); }
    const float x = d.x / max(d.z, .08f); c = mix(c, float3(.022f, .066f, .080f), smoothstep(.004f, -.004f, d.y / max(d.z, .08f) - .10f - .15f * tripNuage(float2(x * 2.2f + 3.f, 1.f)))); c = mix(c, float3(.012f, .040f, .046f), smoothstep(.004f, -.004f, d.y / max(d.z, .08f) - .045f - .10f * tripNuage(float2(x * 4.f, 7.f)) - .012f * tripBruit(float2(x * 40.f, 1.f))));
    const float cote = d.x < 0.f ? -1.f : 1.f, dx = max(cote * d.x, 1e-3f); float4 acc = float4(0.f); const float3 br = float3(.030f, .078f, .082f);
    for (int i = 0; i < 4 && acc.a < .985f; ++i) { const float t = (5.6f + 1.7f * float(i) + .8f * float(i * i) - cote * o.x) / dx; if (t > 160.f) break; const float2 q = float2(o.z + d.z * t, o.y + d.y * t) * 100.f + float2(cote * 730.f + float(i) * 1310.f, 0.f); if (q.y < 0.f) break; const float g = max(pixel * t * 100.f, .4f); float4 f = i == 0 ? bm_bananier(q, 640.f, 310.f, 53.f + cote, g, temps, 0.f) : i == 2 ? bm_bambous(q, 105.f, 13.f, 62.f + cote, g, temps) : bm_fougere(q, 600.f, 290.f, i == 1 ? 210.f : 470.f, 57.f + cote + float(i), g, temps, 0.f);
        if (q.y < 60.f + 50.f * tripNuage(float2(q.x * .012f, float(i)))) { f.rgb = mix(f.rgb, float3(.05f, .10f, .05f) * (.5f + tripBruit(q * .08f)), 1.f); f.a = 1.f; } bm_empiler(acc, float4(f.rgb * float3(.22f, .42f, .40f), f.a), t, br, 42.f); }
    c = c * (1.f - acc.a) + acc.rgb; const float3 lu = float3(.80f, 1.f, .30f);
    for (int i = 0; i < 6; ++i) { const float Z = (floor(o.z / 2.2f) + 1.f + float(i) * 1.6f) * 2.2f, t = (Z - o.z) / max(d.z, .06f); const float2 P = o.xy + d.xy * t, id = floor(P / 1.15f); const float hh = tripHash(id + Z * 1.7f), h2 = tripHash(id * 2.3f + Z); if (hh < .45f || P.y < .1f || P.y > 5.f || t > 60.f) continue; // les lucioles
        const float2 e = P - (id + .5f + .28f * float2(sin(temps * (.5f + hh) + hh * 40.f), cos(temps * (.4f + h2) + h2 * 40.f))) * 1.15f; const float v = pow(saturate(.5f + .5f * sin(temps * (1.2f + 1.3f * h2) + hh * 60.f)), 3.f), R = .016f + pixel * t * 1.3f; c += lu * v * (1.7f * exp(-dot(e, e) / (R * R)) + .10f * exp(-dot(e, e) / .030f)) * exp(-t / 30.f); }
    return c;
}
static float3 bm_riviere(float3 d, float s, float temps, float battement, float pixel) {
    const float3 o = float3(.9f * sin(s * 4.f), 1.42f, 34.f * s + 1.2f * temps); d.xy = bm_rot(d.xy, .035f * sin(temps * .8f)); d.y -= .045f; d = normalize(d); float3 c;
    if (d.y > -.004f) c = bm_rive(o, d, temps, pixel); else {
        const float t = min(-o.y / d.y, 260.f); const float2 P = o.xz + d.xz * t; const float w = 1.f / (1.f + t * .045f), sil = length(P - o.xz - float2(0.f, 1.4f)); float2 n = float2(tripNuage(P * float2(1.3f, .55f) + temps * .22f), tripNuage(P * float2(1.3f, .55f) + 9.f - temps * .19f)) - .5f; n += normalize(P - o.xz + 1e-3f) * .30f * sin(sil * 5.f - temps * 3.f) * exp(-sil * .55f) * (.7f + .5f * battement);
        const float3 r = normalize(float3(d.x + .055f * w * n.x, -d.y + .17f * w * abs(n.y), d.z + .05f * w * n.x)); const float F = .16f + .84f * pow(1.f - saturate(-d.y), 4.f); c = bm_rive(float3(P.x, .02f, P.y), r, temps, pixel * 1.5f) * F * .92f + float3(.004f, .022f, .022f);
        const float2 g = P / 1.7f, id = floor(g); const float h = tripHash(id + 3.f); if (h > .62f && abs(P.x) > 1.7f) { const float2 e = bm_rot(fract(g) - .5f - .12f * (h - .8f) * 5.f, h * 40.f); const float l = length(e), a = abs(atan2(e.y, e.x)); const float f = min(.30f - l, l * (a - .16f)); c = mix(c, float3(.026f, .092f, .050f) * (.6f + .6f * step(.5f, fract(a * 4.f))) + float3(.10f, .15f, .13f) * smoothstep(.02f, 0.f, f), smoothstep(0.f, pixel * t, f)); } // les nénuphars
    }
    if (d.y < -.05f) { // l'avant du radeau
        const float t = (.34f - o.y) / d.y; const float2 P = float2(d.x, d.z) * t; const float k = floor(P.x / .235f), e = (fract(P.x / .235f) - .5f) * 2.f, bout = 2.75f + .28f * tripHash(float2(k, 5.f)) - .5f * pow(P.x / .95f, 2.f), a = smoothstep(-.02f, .02f, bout - P.y) * step(abs(k + .5f), 4.f);
        if (a > 0.f) { const float rond = sqrt(saturate(1.f - e * e)), nd = abs(fract(P.y / .58f + tripHash(float2(k, 2.f))) - .5f) * .58f; float3 m = mix(float3(.105f, .115f, .065f), float3(.200f, .195f, .120f), tripBruit(float2(P.y * 3.f, k))) * (.18f + .85f * rond) * (1.f - .6f * exp(-pow(nd / .016f, 2.f))) + float3(.16f, .21f, .19f) * pow(saturate(rond - .25f * e), 9.f) * .55f;
            for (int i = 0; i < 2; ++i) { const float y = P.y - (i ? 2.22f : 1.32f); if (abs(y) < .085f) m = bm_rasta(floor((y + .085f) / .057f)) * (.12f + .30f * rond); } c = mix(c, m, a); }
    }
    return c;
}

// ── En vol, 4 : le lion de nuages devant le soleil ──────────────────────────
static float bm_lion(float2 p) { // le relief de la tête, de face
    const float ax = abs(p.x), e = 1.f - pow(p.x / (.80f - .16f * smoothstep(.0f, -.9f, p.y)), 2.f) - pow((p.y - .02f) / 1.f, 2.f); float h = .80f * sqrt(max(e, 0.f));
    h += .17f * exp(-pow((ax - .30f) / .16f, 2.f) - pow((p.y - .37f + .22f * ax) / .085f, 2.f)) - .27f * exp(-pow((ax - .32f) / .135f, 2.f) - pow((p.y - .20f) / .080f, 2.f)); h += .26f * exp(-pow(p.x / .15f, 2.f)) * smoothstep(-.42f, -.10f, p.y) * (1.f - smoothstep(.10f, .75f, p.y));
    h += .20f * exp(-pow(p.x / .17f, 2.f) - pow((p.y + .24f) / .085f, 2.f)) + .36f * exp(-pow((ax - .165f) / .175f, 2.f) - pow((p.y + .46f) / .155f, 2.f)) + .20f * exp(-pow(p.x / .20f, 2.f) - pow((p.y + .80f) / .11f, 2.f)) + .11f * exp(-pow((ax - .50f) / .15f, 2.f) - pow((p.y + .06f) / .20f, 2.f));
    h -= .22f * exp(-pow(p.x / .030f, 2.f)) * smoothstep(-.60f, -.52f, p.y) * smoothstep(-.28f, -.36f, p.y) + .24f * exp(-pow((p.y + .62f - .16f * ax - .10f * cos(ax * 9.f) * .4f) / .032f, 2.f)) * smoothstep(.46f, .30f, ax); return h;
}
static float3 bm_meches(float3 c, float2 p, float r, float a, int j, float temps, float battement, float pixel) { // un rang de dreadlocks, à contre-jour
    const float N = 46.f - 7.f * float(j), dec = .37f * float(j), u = (a / bm_tau + .5f) * N + dec + (.45f + .1f * float(j)) * sin(r * 4.2f - temps * .55f + 2.5f * sin(a * 2.f) + float(j) * 2.f) * smoothstep(.6f, 1.7f, r), k = floor(u), h = tripHash(float2(fmod(k + N * 4.f, N), 3.f + float(j))), e = (fract(u) - .5f) * 2.f, bout = (2.25f - .46f * float(j)) * (.80f + .38f * h) * (1.f + .02f * battement); if (r > bout || r < .40f) return c;
    const float gros = sqrt(saturate((bout - r) / .30f)), x = e / max(gros, 1e-3f); if (abs(x) > 1.f) return c; const float rond = sqrt(1.f - x * x), corde = tripBruit(float2(r * 26.f + h * 40.f + x * 1.3f, x * 1.6f + k)), loin = smoothstep(.75f, 2.1f, r);
    float3 m = mix(float3(.070f, .034f, .018f), float3(.62f, .36f, .115f), .15f + .45f * h + .40f * loin) * (.22f + .85f * rond * saturate(.55f - .45f * x)) * (.50f + .85f * corde); m += float3(1.f, .74f, .32f) * (.10f + .85f * loin) * pow(1.f - rond, 1.6f); m = mix(m, mix(bm_Vert, bm_Or, step(.5f, h)) * .9f, .75f * step(.72f, tripHash(float2(k, 8.f + float(j)))) * smoothstep(.050f, .035f, abs(r - bout * .80f))); // un anneau de couleur, par endroits
    m *= .35f + .65f * smoothstep(.70f, 1.15f, r); return mix(c, m, smoothstep(1.f, 1.f - .10f - 14.f * pixel, abs(x)));
}
static float3 bm_lionSoleil(float3 d, float s, float temps, float battement, float pixel) {
    const float z = mix(.245f, .50f, smoothstep(0.f, 1.f, s)) + 2.0f * pow(saturate((s - .74f) / .26f), 3.f); float2 p = (d.xy / max(d.z, .15f) - float2(0.f, mix(.05f, .02f, s))) / z; p.y += .55f * pow(saturate((s - .74f) / .26f), 2.f); p += .018f * (float2(tripNuage(p * 3.f + temps * .05f), tripNuage(p * 3.f + 7.f - temps * .04f)) - .5f); const float r = length(p - float2(0.f, -.05f)), a = atan2(p.x, p.y + .05f);
    float3 c = mix(float3(.92f, .56f, .24f), float3(.050f, .150f, .300f), smoothstep(.9f, 3.8f, r)); const float ray = a * 9.f / bm_tau + 4.5f + temps * .03f; const float3 bande = mix(bm_rasta(floor(ray)), bm_rasta(floor(ray) + 1.f), smoothstep(.80f, 1.f, fract(ray))); c = mix(c, bande * (.75f + .25f * tripNuage(float2(a * 5.f, r * .9f - temps * .08f))), .62f * smoothstep(1.3f, 2.2f, r)); c += float3(1.f, .70f, .32f) * .55f * exp(-max(r - 1.5f, 0.f) * 1.5f); // le ciel en vert, or, braise
    c = bm_meches(c, p, r, a, 0, temps, battement, pixel / z); c = bm_meches(c, p, r, a, 1, temps, battement, pixel / z); const float2 q = float2(abs(p.x), p.y);
    { const float2 e = (q - float2(.60f, .80f)) * float2(1.f, .90f); const float o = length(e); c = mix(c, mix(float3(.060f, .030f, .020f), float3(.66f, .40f, .16f) * (.45f + 1.5f * saturate(e.y + .15f)), smoothstep(.10f, .22f, o + .05f * tripNuage(e * 30.f))), smoothstep(.255f, .235f, o)); }
    c = bm_meches(c, p, r, a, 2, temps, battement, pixel / z); const float bord = 1.f - pow(p.x / (.80f - .16f * smoothstep(.0f, -.9f, p.y)), 2.f) - pow((p.y - .02f) / 1.f, 2.f);
    if (bord > -.10f) {
        const float E = .012f; const float2 fl = p - float2(0.f, -.22f); const float poil = tripNuage(float2(atan2(fl.x, fl.y) * 26.f, length(fl) * 5.f)), h = bm_lion(p), hx = bm_lion(p + float2(E, 0.f)), hy = bm_lion(p + float2(0.f, E)); const float3 n = normalize(float3(h - hx, h - hy, E * .72f)); const float jour = saturate(dot(n, normalize(float3(-.50f, .62f, .60f)))), ciel = .5f + .5f * n.y;
        float3 m = float3(.60f, .355f, .150f) * (.62f + .70f * poil); m = mix(m, float3(.86f, .72f, .50f) * (.75f + .45f * poil), saturate(1.1f * exp(-pow((q.x - .165f) / .20f, 2.f) - pow((p.y + .48f) / .17f, 2.f)) + .8f * exp(-pow((q.x - .30f) / .13f, 2.f) - pow((p.y - .075f) / .045f, 2.f)) + .9f * exp(-pow(p.x / .22f, 2.f) - pow((p.y + .80f) / .14f, 2.f)))); m *= 1.f - .62f * exp(-pow((q.x - .165f - .25f * max(.10f - p.y, 0.f) * 0.f) / .022f, 2.f)) * smoothstep(-.22f, .02f, p.y) * smoothstep(.17f, .10f, p.y); // la larme noire, du coin de l'œil au nez
        m *= float3(.13f, .11f, .15f) + float3(1.35f, 1.12f, .80f) * pow(jour, 1.25f) + float3(.10f, .09f, .10f) * ciel; m += float3(1.f, .70f, .30f) * .55f * pow(saturate(1.f - n.z), 4.f);
        const float nez = max(abs(p.x) - .155f + .75f * max(-.20f - p.y, 0.f), max(p.y + .165f, -.345f - p.y)); m = mix(m, float3(.110f, .052f, .044f) * (.6f + .9f * jour) + .35f * pow(jour, 9.f), smoothstep(.012f, -.012f, nez)); m *= 1.f - .85f * smoothstep(.022f, .010f, abs(length((q - float2(.070f, -.275f)) * float2(1.f, 1.5f)) - .010f)); for (int i = 0; i < 6; ++i) { const float2 w = q - float2(.13f + .062f * float(i % 3), -.42f - .050f * float(i / 3)); m *= 1.f - .65f * smoothstep(.014f, .006f, length(w)); }
        const float ouvre = smoothstep(.16f, .36f, s) * (1.f - .9f * exp(-pow((s - .62f) / .018f, 2.f))); const float2 y = bm_rot(q - float2(.315f, .205f), -.20f); const float oeil = (.066f * ouvre + .004f) * (1.f - pow(y.x / .125f, 2.f)) - abs(y.y); // les yeux s'ouvrent
        float3 iris = mix(float3(1.f, .76f, .20f), float3(.42f, .24f, .035f), smoothstep(.022f, .066f, length(y))) * (.80f + .35f * tripNuage(float2(atan2(y.y, y.x) * 9.f, 1.f))); iris = mix(iris, float3(.008f), smoothstep(.027f, .021f, length(y))) + 1.1f * smoothstep(.013f, .006f, length(y - float2(-.020f, .022f))); iris *= smoothstep(.074f, .066f, length(y)) * .92f + .08f; iris *= .45f + .55f * smoothstep(0.f, .035f, oeil); m = mix(m, float3(.026f, .015f, .012f), smoothstep(-.034f, -.004f, oeil)); m = mix(m, iris, smoothstep(0.f, .010f, oeil));
        c = mix(c, m, smoothstep(-.08f, .05f, bord + .14f * (tripNuage(float2(a * 24.f, r * 3.f)) - .5f)));
    }
    for (int i = 0; i < 3; ++i) { // la mer de nuages, devant : des bourgeonnements éclairés d'en haut
        const float2 v = float2(d.x / max(d.z, .2f) * (2.0f + 1.1f * float(i)) + temps * (.03f + .025f * float(i)) + float(i) * 9.f, d.y / max(d.z, .2f) * (3.2f + float(i))); const float n = tripNuage(v), n2 = tripNuage(v + float2(-.10f, .22f)), y = d.y / max(d.z, .2f) + .40f + .085f * float(i) - .30f * n; const float3 m = mix(float3(.150f, .135f, .190f), float3(1.f, .70f, .38f), saturate(.42f + 2.6f * (n - n2) + .9f * y)); c = mix(c, m * (1.f - .12f * float(i)), smoothstep(.035f, -.035f, y) * .96f); }
    return mix(c, float3(1.f, .80f, .48f), .85f * smoothstep(.84f, 1.f, s)) * .62f;
}

float3 dubBEnvol(float3 regard, float envol, float retour, float temps, float battement, float mesure, float pixel) {
    float3 d = normalize(float3(regard.x, -regard.y, regard.z)); const float actes[3] = {.31f, .57f, .81f}; float3 c;
    if (envol < actes[0]) {
        const float s = envol / actes[0]; float3 v = d; v.xy = bm_rot(v.xy, .13f * sin(s * 5.5f)); v.y -= .10f * smoothstep(0.f, .5f, s) * (1.f - s); v = normalize(v); c = bm_vallee(v, float3(60.f * sin(s * 3.f), 205.f + 120.f * smoothstep(0.f, .7f, s) - 70.f * smoothstep(.6f, 1.f, s), temps * 1.5f + 1650.f * s * s), temps, pixel) * bm_Jour;
        const float vu = smoothstep(.06f, .16f, s); if (vu > 0.f) { const float2 e = float2(mix(-1.5f, -.12f, smoothstep(.06f, .34f, s)) + 2.2f * smoothstep(.72f, .98f, s) + .10f * sin(temps * 1.3f), .06f + .09f * sin(temps * 1.9f) + .16f * smoothstep(.72f, .95f, s)); const float ta = .34f - .10f * smoothstep(.6f, 1.f, s); const float4 b = bm_colibri((d.xy / max(d.z, .2f) - e) / ta, temps, pixel / ta * 1.4f); c = c * (1.f - b.a) + b.rgb; }
        const float eau = smoothstep(.80f, .98f, s); if (eau > .001f) { const float2 q = d.xy / max(d.z, .2f) * mix(3.f, .9f, eau); const float f = tripNuage(float2(q.x * 9.f, q.y * .9f + temps * 2.6f)), g = tripNuage(float2(q.x * 26.f, q.y * 1.6f + temps * 3.6f)); c = mix(c, mix(float3(.10f, .22f, .27f), float3(.86f, .94f, .92f), smoothstep(.25f, .80f, .6f * f + .4f * g)), smoothstep(0.f, .55f, eau * 1.35f - .55f * f)); } // on traverse la cascade
    } else if (envol < actes[1]) c = bm_grotte(d, saturate((envol - actes[0]) / (actes[1] - actes[0])), temps, battement, mesure, pixel);
    else if (envol < actes[2]) c = bm_riviere(d, saturate((envol - actes[1]) / (actes[2] - actes[1])), temps, battement, pixel);
    else c = bm_lionSoleil(d, saturate((envol - actes[2]) / (1.f - actes[2])), temps, battement, pixel);
    float nuee = 0.f; for (int i = 0; i < 3; ++i) nuee = max(nuee, smoothstep(actes[i] - .030f, actes[i] - .003f, envol) * (1.f - smoothstep(actes[i] + .003f, actes[i] + .040f, envol))); // d'une scène à l'autre : embruns, fumée, brume dorée
    if (nuee > .002f) { const float n = tripNuage(d.xy * 2.6f + float2(temps * .07f, temps * .16f)); const float3 a = envol < .45f ? float3(.105f, .165f, .185f) : envol < .70f ? float3(.120f, .082f, .055f) : float3(.140f, .150f, .150f), b = envol < .45f ? float3(.62f, .74f, .76f) : envol < .70f ? float3(.62f, .42f, .22f) : float3(1.f, .76f, .46f); c = mix(c, mix(a, b, smoothstep(.20f, .85f, n)), smoothstep(0.f, 1.f, nuee * 1.5f - .5f * n)); }
    return c;
}

// ── Le couloir ──────────────────────────────────────────────────────────────
float3 dubBCouleur(TripPoint p, float3 jeu) { // 1. la forêt teinte les murs
    const float l = tripLum(jeu); if (p.sorte > 2) return mix(jeu, float3(.66f, .50f, .18f) * (.10f + 1.5f * l), .60f); const float2 q = p.sorte == 0 ? float2(p.repos.z + p.chemin, p.repos.y) : float2(p.repos.x, p.repos.z + p.chemin); const float t = bm_tache(q, p.horloge), n = tripNuage(q * .011f);
    return (p.sorte == 2 ? mix(float3(.075f, .055f, .035f), float3(.200f, .140f, .080f), n) : mix(float3(.018f, .065f, .040f), float3(.120f, .210f, .060f), n)) * (.35f + 2.6f * l) * mix(float3(.65f, .85f, .95f), float3(1.8f, 1.4f, .8f), t);
}
float3 dubBMatiere(TripPoint p, float3 couleur, texture2d<float> hdr) { // 2. la tonnelle et la forêt ; portes et obstacles : des claies de bambou liées
    if (p.sorte <= 2) return bm_paroi(p); const float2 q = abs(p.normale.z) > .6f ? p.repos.xy : abs(p.normale.x) > .6f ? p.repos.zy : p.repos.xz; const float px = max(p.grain, .4f), k = floor(q.x / 27.f), e = (fract(q.x / 27.f) - .5f) * 2.f, y = q.y + 900.f, kl = floor(y / 150.f), dy = y - (kl + .5f) * 150.f; const float3 V = -p.regard, N = dot(p.regard, p.normale) > 0.f ? -p.normale : p.normale;
    float3 c = bm_canne(e, y + 37.f * k, 13.5f, float3(1.f)) * (.75f + .4f * tripHash(float2(k, 5.f))); if (abs(dy) < 17.f) c = bm_rasta(floor((dy + 17.f) / 11.4f)) * (.40f + .65f * sqrt(saturate(1.f - e * e))) * (.8f + .2f * cos((q.y + e * 4.f) * 1.7f)); c = mix(c, float3(.42f, .34f, .15f), smoothstep(5.f, 14.f, px)); float lum = .75f + .25f * saturate(dot(N, V));
    if (p.rayon > 0.f) { const float3 v = p.boule - p.repos; const float r2 = dot(v, v); lum += .9f * saturate(dot(N, v) / sqrt(r2)) / (1.f + r2 / 52000.f); } return mix(c * lum * float3(1.05f, 1.f, .92f), bm_brume(float3(p.regard.x, -p.regard.y, p.regard.z)), .8f * (1.f - exp(-p.distance / 9000.f))) * .62f;
}
float2 dubBRelief(float3 repos, float2 demi, float temps, float battement) { return float2(0.f); } // 3. la profondeur est dans les couches de feuilles
TripLieu dubBLieu(TripPoint p, float k) { // 4. la forêt s'écarte : un pont suspendu au-dessus de la brume
    TripLieu l = tripLieuFerme(); if (p.sorte > 2) return l; const float k1 = saturate(k), k2 = saturate(k - 1.f), g = max(p.grain, .5f), ouvre = lieuFront(p.distance, k1), fond = smoothstep(0.f, 60.f + g, p.distance - mix(7800.f, 2600.f, k1)) * smoothstep(0.f, .1f, k1); if (max(ouvre, fond) < .002f) return l; const float3 P = float3(p.repos.x, p.demi.y - p.repos.y, p.repos.z + p.chemin); const float m = p.sorte == 0 ? bm_treille(P.zy, 2.f * p.demi.y, g).a : p.sorte == 1 ? bm_arceau(P.xz, g).a : bm_planches(P.xz, g).a;
    l.ciel = ouvre * (1.f - m * (1.f - k2)); l.ciel = max(l.ciel, fond); l.verre = float3(1.f); return l;
}
