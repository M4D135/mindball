// Le chat qui sourit. Tete : a corps, b sourire et yeux, c clin d'œil, d il va lancer. Faux : seulement le sourire et les yeux.
#define RC_FREIN .8f
static float ch_ligne(float x) { return 58.f - 60.f * (x / 150.f) * (x / 150.f); }
static float ch_sourire(float3 p, float k) { // il se déroule depuis le milieu
    const float L = max(150.f * k, 2.f), u = p.x / 150.f, h = 29.f * sqrt(max(0.f, 1.f - p.x * p.x / (L * L))), ys = ch_ligne(p.x);
    const float2 q = float2(abs(p.y - ys) - h, abs(p.z + 101.f - 52.f * u * u) - 6.f); float d = length(max(q, 0.f)) + min(max(q.x, q.y), 0.f) - 3.f;
    const float f = abs(fract(p.x / 19.f) - .5f), z = p.y - ys - 15.f * (2.f * f - .5f); // deux rangées de dents pointues, l'une dans l'autre
    d += 5.f * smoothstep(4.5f, 0.f, abs(z)) + (z < 0.f ? 3.f * smoothstep(.40f, .5f, f) : 3.f * smoothstep(.10f, 0.f, f)); return max(d, abs(p.x) - L) * .6f;
}
static float ch_yeux(float3 p, float k, float clin, float large) {
    const float3 q = float3(abs(p.x), p.yz) - float3(64, -34, -84); const float R = 34.f * k; const bool ferme = p.x > 0.f && clin > .5f;
    return max(rc_sphere(q, R), -rc_sphere(q - float3(0, ferme ? 6.f : 21.f + 13.f * large, -12), 34.f)) * .85f; // un croissant de lune
}
static float ch_corps(float3 p, thread const RcCtx& c, thread int& id) {
    const float3 q = float3(abs(p.x), p.yz); float d = rc_ellipse(p, float3(162, 130, 98)); id = 1;
    d = rc_unir(d, rc_ellipse(q - float3(76, 44, -38), float3(80, 62, 56)), 34.f);
    d = rc_unir(d, rc_capsule(q, float3(26, -72, -84), float3(92, -78 - 10.f * c.d, -62), 13.f), 20.f);
    float3 o = q - float3(100, -104, 6); o.xy = rc_tour(o.xy, -.34f); float e = rc_cone(o * float3(1, 1, 2.f), float3(0, 26, 0), float3(0, -84, 0), 54.f, 4.f) * .52f;
    e = max(e, -rc_cone((o - float3(0, 8, -20)) * float3(1, 1, 1.3f), float3(0, 26, 0), float3(0, -70, 0), 39.f, 2.f) * .7f); if (p.x > 0.f) e = max(e, 11.f - length(o.xy - float2(33, -34)));
    d = rc_unir(d, e, 13.f); if (d < 14.f) d += 3.4f * rc_bruit(p * float3(.32f, .20f, .32f)) - 1.7f; // le poil
    const float nez = rc_ellipse(p - float3(0, 12, -106), float3(15, 9, 9)); if (nez < d) { d = nez; id = 5; }
    const float i = clamp(round((q.y - 26.f) / 13.f), -1.f, 1.f), m = rc_capsule(q, float3(74, 26 + 13 * i, -92), float3(226, 14 + 40 * i, -62), 1.5f); if (m < d) { d = m; id = 4; }
    if (c.a < .999f) d = max(d, ((1.f - c.a) * 1.4f - .15f - rc_nuage(p * .03f)) * 44.f);
    return d * .85f;
}
static float carte(float3 p, thread const RcCtx& c, thread int& id) {
    if (c.genre == 3) { id = 6; const float3 u = float3(rc_tour(p.xy, 2.f * c.age), p.z), n = u / max(length(u), 1.f); const float s = max(sin(n.x * 21.f + 4.f * n.y), max(sin(n.y * 19.f + 6.f * n.z), sin(n.z * 20.f - 5.f * n.x))); return (rc_sphere(p, 33.f) - 2.2f * s) * .7f; }
    if (c.genre == 4) { id = 7; const float n = c.b, pas = 300.f / n, i = clamp(floor(p.x / pas + .5f * n), 0.f, n - 1.f); const float3 q = p - float3((i + .5f - .5f * n) * pas, 2.f * sin(1.4f * c.temps + i), 0); return max(rc_sphere(q, 11.5f), -rc_sphere(q - float3(6, -3, -5), 10.f)); }
    const float k = c.genre == 2 ? smoothstep(0.f, .5f, c.age) : c.b; float3 q = p; if (c.genre == 2) q /= .78f;
    float d = ch_sourire(q, k); id = 3; const float y = ch_yeux(q, k, c.c, c.d); if (y < d) { d = y; id = 2; }
    if (c.genre == 2) return d * .78f;
    if (c.a > .01f) { int i2; const float b = ch_corps(p, c, i2); if (b < d) { d = b; id = i2; } }
    return d;
}
static void matiere(float3 p, float3 n, int id, thread const RcCtx& c, thread RcMat& m) {
    const float pale = c.genre == 2 ? .55f : 1.f; const float3 q = c.genre == 2 ? p / .78f : p;
    if (id == 1) {
        const float an = atan2(p.y - 10.f, abs(p.x) + 1e-3f), r = length((p.xy - float2(0, 10)) * float2(1.f, 1.15f)), s = smoothstep(-.12f, .22f, sin(r * .098f + 1.5f * sin(an * 4.f + .5f * c.temps) + 1.1f * rc_bruit(p * .05f) - .5f * c.temps));
        m.couleur = mix(float3(.055f, .075f, .32f), float3(.06f, .72f, .46f), s); m.couleur = mix(m.couleur, float3(.42f, .34f, .62f), .75f * smoothstep(74.f, 34.f, length((p.xy - float2(0, 40)) * float2(.55f, 1.f))) * step(p.z, -40.f));
        float3 o = float3(abs(p.x) - 100.f, p.y + 104.f, p.z - 6.f); o.xy = rc_tour(o.xy, -.34f); m.couleur = mix(m.couleur, float3(.60f, .36f, .58f), smoothstep(-22.f, -8.f, -abs(o.x) * 1.f - 4.f) * smoothstep(-6.f, -26.f, o.y) * step(n.z, -.2f) * step(p.y, -112.f));
        m.couleur *= .72f + .56f * rc_bruit(p * float3(.5f, .22f, .5f)); m.brillant = .22f; m.peau = .45f; m.lueur = .10f + .14f * s;
    } else if (id == 2) { const float3 e = float3(abs(q.x) - 64.f, q.y + 34.f, 0); const float2 v = clamp(c.boule.xy * .035f, -11.f, 11.f); const float pu = smoothstep(5.5f, 3.5f, abs(q.x - sign(q.x) * 64.f - v.x)) * smoothstep(30.f, 20.f, abs(e.y + 10.f)); m.couleur = mix(float3(.86f, .98f, .34f), float3(.03f, .05f, .02f), pu) * pale; m.lueur = (1.f + .5f * c.d) * (1.f - pu); m.brillant = .85f; }
    else if (id == 3) { const float f = abs(fract(q.x / 19.f) - .5f), z = q.y - ch_ligne(q.x) - 15.f * (2.f * f - .5f), j = smoothstep(3.2f, .8f, abs(z)); m.couleur = mix(float3(.96f, .95f, .86f), float3(.10f, .05f, .16f), j) * mix(1.f, .62f, 1.f - pale); m.lueur = .55f * pale * (1.f - j); m.brillant = .85f; }
    else if (id == 4) { m.couleur = float3(.85f, .92f, .95f); m.lueur = .3f; m.brillant = .5f; }
    else if (id == 5) { m.couleur = float3(.62f, .36f, .50f); m.brillant = .8f; m.peau = .4f; }
    else if (id == 6) { const float s = sin(p.x * .2f + p.y * .13f + 3.f * c.age); m.couleur = mix(float3(.25f, .95f, .60f), float3(.85f, .45f, .90f), .5f + .5f * s); m.lueur = .6f; m.brillant = .25f; }
    else { const float i = clamp(floor(p.x / (300.f / c.b) + .5f * c.b), 0.f, c.b - 1.f), l = i < c.a ? 1.f : 0.f; m.couleur = mix(float3(.10f, .11f, .18f), float3(.98f, .94f, .72f), l); m.lueur = 1.2f * l; m.brillant = .4f; }
}
