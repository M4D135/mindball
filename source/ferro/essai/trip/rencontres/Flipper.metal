// Le flipper, une table de la fin des années 70. Pare : champignon à ressort. Bande : triangle à élastique. Volet : cible tombante. Lune : elle passe au fond.
#define RC_DECOR
static float fl_tri(float2 p, float2 a, float2 b, float2 c) { const float2 e0 = b - a, e1 = c - b, e2 = a - c, v0 = p - a, v1 = p - b, v2 = p - c; const float2 q0 = v0 - e0 * saturate(dot(v0, e0) / dot(e0, e0)), q1 = v1 - e1 * saturate(dot(v1, e1) / dot(e1, e1)), q2 = v2 - e2 * saturate(dot(v2, e2) / dot(e2, e2));
    const float s = sign(e0.x * e2.y - e0.y * e2.x); const float2 d = min(min(float2(dot(q0, q0), s * (v0.x * e0.y - v0.y * e0.x)), float2(dot(q1, q1), s * (v1.x * e1.y - v1.y * e1.x))), float2(dot(q2, q2), s * (v2.x * e2.y - v2.y * e2.x))); return -sqrt(d.x) * sign(d.y); }
static float fl_etoile(float2 q, float R, float creux) { q = float2(abs(q.x), -q.y); const float2 k1 = float2(.809f, -.588f), k2 = float2(-.809f, -.588f); q -= 2.f * max(dot(k1, q), 0.f) * k1; q -= 2.f * max(dot(k2, q), 0.f) * k2; q.x = abs(q.x); q.y -= R; const float2 ba = float2(.588f, .809f) * creux - float2(0, 1); const float h = clamp(dot(q, ba) / dot(ba, ba), 0.f, R); return length(q - ba * h) * sign(q.y * ba.x - q.x * ba.y); }
static float carte(float3 p, thread const RcCtx& c, thread int& id) {
    const float claque = c.calme ? 0.f : exp(-9.f * c.choc);
    if (c.genre == 1) {
        const float r = length(p.xy), an = atan2(p.y, p.x + 1e-4f); float d = rc_cylindreZ(p - float3(0, 0, 22), 47.f + 1.6f * cos(an * 18.f), 24.f, 3.f); id = 1;
        const float j = max(rc_cone(float3(r, 0, p.z), float3(0, 0, -6), float3(0, 0, -7), 66.f, 66.f), abs(p.z + 4.f - .16f * (r - 40.f)) - 2.f); if (j < d) { d = j; id = 6; }
        const float a = rc_toreZ(p - float3(0, 0, -14.f + 22.f * claque), 64.f, 5.6f); if (a < d) { d = a; id = 2; } for (int k = 0; k < 2; ++k) { const float t = rc_cylindreZ(float3(abs(p.x) - 64.f, p.y, p.z - 12.f), 3.4f, 28.f, 1.f); if (t < d) { d = t; id = 2; } }
        float h = rc_ellipse(p - float3(0, 0, -18), float3(60, 60, 26)); h = max(h, p.z + 16.f); h = rc_unir(h, rc_toreZ(p - float3(0, 0, -17), 57.f, 4.f), 3.f); if (h < d) { d = h; id = 3; } const float b = rc_sphere(p - float3(0, 0, -42), 10.f); if (b < d) { d = b; id = 4; } return d * .9f;
    }
    if (c.genre == 2) {
        const float2 q = float2(p.x * c.b, p.y), A = float2(66, -104), B = float2(66, 104), C = float2(-68, 52); float d = rc_cylindreZ(float3(q - A, p.z), 13.f, 44.f, 3.f); d = min(d, min(rc_cylindreZ(float3(q - B, p.z), 13.f, 44.f, 3.f), rc_cylindreZ(float3(q - C, p.z), 13.f, 44.f, 3.f))); id = 2;
        const float t = fl_tri(q, A, B, C), e = length(float2(t - 13.f - 6.f * claque, p.z + 4.f)) - 7.f; if (e < d) { d = e; id = 5; } const float pl = max(t - 10.f, abs(p.z + 38.f) - 3.f); if (pl < d) { d = pl; id = 7; }
        const float l = rc_sphere(float3(q - float2(24, 18), p.z + 10.f), 16.f); if (l < d) { d = l; id = 4; } return d * .92f;
    }
    if (c.genre == 3) { float d = rc_boite(p, float3(43, 47, 6), 7.f); id = 8; d = rc_unir(d, rc_toreZ(p - float3(0, -4, -6), 30.f, 2.6f), 2.f); const float s = rc_boite(p - float3(0, 40, 6), float3(48, 8, 9), 2.f); if (s < d) { d = s; id = 2; } return d; }
    if (c.genre == 5) {
        // Même enveloppe et même course que les deux batteurs physiques.
        float d = rc_boite(p, float3(58.f,16.f,15.f), 11.f);
        id = 11;
        const float pivot = rc_cylindreZ(p - float3(c.b * 42.f, 0.f, 0.f), 12.f, 18.f, 2.f);
        if (pivot < d) { d = pivot; id = 2; }
        const float ligne = rc_boite(p - float3(-c.b * 9.f, 0.f, -14.f), float3(31.f, 4.f, 2.f), 1.5f);
        if (ligne < d) { d = ligne; id = 4; }
        return d * .92f;
    }
    float d = rc_ellipse(p, float3(62, 62, 22)); float3 q = p; d = rc_unir(d, rc_ellipse(q - float3(-4, 6, -21), float3(9, 13, 9)), 7.f); d = rc_unir(d, rc_ellipse(float3(abs(q.x + 3.f) - 25.f, q.y - 14.f, q.z + 17.f), float3(13, 11, 7)), 8.f); id = 9; // la lune : une face joufflue
    const float2 cr[4] = {float2(-34, -26), float2(28, -34), float2(38, 22), float2(-16, 44)}; for (int i = 0; i < 4; ++i) d = max(d, -(rc_sphere(p - float3(cr[i], -25), 8.f + 2.f * float(i & 1)))); const float m = rc_ellipse(p - float3(-3, 32, -19), float3(17, 2.f + 9.f * c.a, 9)); if (-m > d) { d = -m; id = 10; } return d * .85f;
}
static void matiere(float3 p, float3 n, int id, thread const RcCtx& c, thread RcMat& m) {
    const float flash = exp(-3.6f * c.choc); const float3 creme = float3(.98f, .92f, .74f), sarcelle = float3(.05f, .62f, .64f), ambre = float3(1.f, .62f, .14f), prune = float3(.36f, .14f, .52f), encre = float3(.05f, .04f, .10f);
    if (id == 1) { m.couleur = c.b < .5f ? ambre : c.b < 1.5f ? float3(.30f, .80f, .95f) : float3(.62f, .86f, .24f); m.lueur = .34f + 1.5f * flash; m.peau = .9f; m.brillant = .7f; }
    else if (id == 2) { m.couleur = float3(.90f, .92f, .95f); m.metal = 1.f; m.brillant = .92f; }
    else if (id == 6) { m.couleur = float3(.93f, .90f, .82f); m.brillant = .5f; m.peau = .4f; }
    else if (id == 3) { // le chapeau peint
        const float2 q = p.xy; const float r = length(q), an = atan2(q.y, q.x + 1e-4f), e = c.b < .5f ? fl_etoile(q, 40.f, .45f) : c.b < 1.5f ? min(length(q - float2(12, 10)) - 17.f, max(abs(q.y + .7f * q.x - 2.f) - 8.f * saturate(.9f - (q.x + 40.f) * -.02f) * step(q.x, 10.f), q.x - 10.f)) : min(min(length(q) - 9.f, length(abs(q) - 21.f) - 9.f), 99.f);
        m.couleur = c.b < .5f ? sarcelle : c.b < 1.5f ? prune : creme; m.couleur = mix(m.couleur, c.b > 1.5f ? encre : c.b > .5f ? ambre : creme, smoothstep(.8f, -.8f, e)); m.couleur = mix(m.couleur, encre, smoothstep(2.4f, 1.2f, abs(e)) * .85f); m.couleur = mix(m.couleur, step(0.f, sin(an * 14.f)) > .5f ? ambre : creme, smoothstep(46.f, 47.f, r)); m.brillant = .85f; m.lueur = .16f + .95f * flash; }
    else if (id == 4) { m.couleur = mix(ambre, creme, .4f); m.lueur = .55f + 1.6f * flash; m.brillant = .9f; m.peau = .6f; }
    else if (id == 5) { m.couleur = creme * .92f; m.brillant = .15f; m.peau = .5f; }
    else if (id == 7) { const float2 q = float2(p.x * c.b, p.y); const float t = fl_tri(q, float2(66, -104), float2(66, 104), float2(-68, 52)); const float2 z = q - float2(22, 10); const float ecl = max(abs(z.x + .32f * z.y + 11.f * sign(z.y - z.x * .2f) ) - 9.f * saturate(1.15f - abs(z.y) / 62.f), abs(z.y) - 58.f); // un éclair
        m.couleur = mix(prune, ambre, smoothstep(1.f, -1.f, ecl)); m.couleur = mix(m.couleur, creme, smoothstep(2.6f, 1.6f, abs(t + 1.f))); m.brillant = .95f; m.lueur = .20f + 1.1f * flash; m.peau = .5f; }
    else if (id == 8) { const float r = length(p.xy + float2(0, 4)); const float3 k = rc_arc(.12f + .14f * c.b); m.couleur = mix(creme, .25f + .65f * k, step(fract(r / 20.f), .5f) * step(r, 30.f)); m.brillant = .7f; m.lueur = .22f; }
    else if (id == 9) { m.couleur = mix(creme, float3(.72f, .74f, .90f), saturate(.5f + .012f * (p.x + p.y)) * .6f); const float2 e = float2(abs(p.x + 3.f) - 21.f, p.y + 8.f + 3.f * (1.f - c.a)); m.couleur = mix(m.couleur, encre, smoothstep(1.7f, .7f, abs(length(e * float2(.85f, 1.f)) - 9.f)) * step(c.a > .4f ? e.y : -e.y, 1.f)); m.lueur = .30f + .9f * c.a; m.brillant = .35f; m.peau = .5f; }
    else if (id == 11) { const float actif = c.calme ? 0.f : c.a; m.couleur = mix(sarcelle, ambre, actif); m.lueur = .3f + 1.4f * actif + .6f * flash; m.brillant = .9f; m.peau = .5f; }
    else { m.couleur = encre; }
}
static float3 fl_ampoule(float2 q, float l, float on) { const float d = length(q); return mix(float3(1.f, .70f, .26f), float3(1.f, .93f, .74f), smoothstep(7.f, 2.f, d)) * (smoothstep(8.f, 6.4f, d) * mix(.30f, 1.25f, on) + .22f * on * exp(-d / l)); }
static float3 decor(float3 p, float3 n, float3 r, thread const RcCtx& c) {
    const float z = p.z + c.a, loin = saturate((p.z + 350.f) / 1290.f), t = c.temps; float3 col;
    const auto bois = [&](float2 u, float larg) { const float k = floor(u.x / larg), f = abs(fract(u.x / larg) - .5f) * larg; const float g = rc_bruit(float3(u.x * .35f, u.y * .012f + 9.f * rc_motif(k), k)), g2 = rc_bruit(float3(u.x * 1.7f, u.y * .05f, k + 3.f)); return mix(float3(.50f, .27f, .10f), float3(.86f, .56f, .25f), .25f + .5f * g + .25f * g2) * (.82f + .3f * rc_motif(k + 31.f)) * smoothstep(.5f * larg, .5f * larg - 1.2f - c.grain, f); };
    const auto lampe = [&](float i, float n) { return smoothstep(.34f, .02f, abs(fract(t * .30f - i / n) - .5f)); };
    if (n.y < -.5f) { // le plateau : bois verni, incrustations, flèches qui s'allument l'une après l'autre
        col = .62f * bois(float2(p.x, z), 46.f); const float2 q = float2(p.x, fract(z / 1024.f) * 1024.f - 512.f); const float R = length(q);
        col = mix(col, float3(.10f, .10f, .30f), smoothstep(2.f, 0.f, R - 250.f)); col = mix(col, float3(1.f, .72f, .24f) * .8f, smoothstep(2.f, 0.f, abs(R - 256.f) - 7.f)); const float2 s = rc_tour(q, .5f);
        const float sat = length(s) - 92.f, an = abs(length(s * float2(1.f, 3.1f)) - 168.f) - 16.f; col = mix(col, mix(float3(.96f, .66f, .28f), float3(.40f, .74f, .78f), step(.5f, fract(s.y / 46.f))) * .85f, smoothstep(1.5f, 0.f, sat)); col = mix(col, float3(.96f, .90f, .72f) * .85f, smoothstep(1.5f, 0.f, an) * (sat < 0.f && s.y < 0.f ? 0.f : 1.f));
        const float i = floor(z / 128.f); const float2 f = float2(abs(p.x) - 335.f, fract(z / 128.f) * 128.f - 64.f); const float fl = max(abs(f.x) * 1.2f + .7f * (f.y), -f.y) - 26.f; col = mix(col, mix(float3(.20f, .13f, .05f), float3(1.f, .80f, .30f) * 1.15f, lampe(i, 8.f)), smoothstep(1.2f, -1.f, fl)); col = mix(col, float3(.97f, .92f, .78f) * .7f, smoothstep(1.4f, .4f, abs(fl - 3.f)));
        col += float3(.55f, .62f, .75f) * .16f * pow(1.f - saturate(abs(r.y) * 1.8f), 3.f);
    } else if (abs(n.x) > .5f) { // les flancs : bandeau peint, rail de métal, ampoules
        const float i = floor(z / 64.f); col = .40f * bois(float2(p.y, z), 60.f); const float2 u = float2(fract(z / 256.f) * 256.f - 128.f, p.y + 10.f); col = mix(col, float3(.06f, .30f, .36f), smoothstep(1.5f, 0.f, abs(p.y + 10.f) - 118.f)); const float e = fl_etoile(u, 62.f, .42f); col = mix(col, float3(1.f, .74f, .28f) * .8f, smoothstep(1.5f, 0.f, e)); col = mix(col, float3(.97f, .92f, .76f) * .75f, smoothstep(1.6f, 0.f, abs(e - 9.f) - 3.f));
        for (int k = -1; k < 2; k += 2) { const float y = p.y + 10.f - 142.f * float(k); col = mix(col, float3(.75f, .80f, .88f) * (.25f + .75f * pow(saturate(1.f - abs(y + 5.f) / 13.f), 2.f)), smoothstep(1.f, 0.f, abs(y) - 13.f)); col += fl_ampoule(float2((fract(z / 64.f) - .5f) * 64.f, y), 26.f, lampe(i + 3.f * float(k), 8.f)); }
    } else if (n.y > .5f) { // la glace du dessus : la salle, sombre, s'y reflète
        const float2 u = float2(p.x, z); col = mix(float3(.02f, .03f, .07f), float3(.07f, .10f, .18f), smoothstep(.45f, .55f, fract((u.x + .6f * u.y) / 420.f)) * .7f); const float2 g = float2((fract(z / 1024.f) - .5f) * 1024.f, abs(p.x) - 230.f); col += float3(1.f, .62f, .24f) * .30f * exp(-length(g * float2(.45f, 1.f)) / 80.f) + float3(.98f, .94f, .82f) * smoothstep(16.f, 9.f, length(g)) * .35f; // des lampes rares et douces : elles défilent
    } else { // le fronton : une nuit peinte, le score
        const float2 q = p.xy; col = mix(float3(.96f, .56f, .22f), float3(.10f, .10f, .34f), smoothstep(150.f, -110.f, q.y)); const float2 e = floor(q / 26.f); col += step(.90f, rc_hash2(e + 3.f)) * smoothstep(3.f, 1.f, length(q - (e + .5f) * 26.f)) * step(q.y, 40.f); const float so = length(q - float2(0, 96)) - 118.f; col = mix(col, mix(float3(1.f, .86f, .44f), float3(1.f, .60f, .20f), smoothstep(-20.f, 210.f, q.y)), smoothstep(1.5f, 0.f, so) * step(fract((q.y + 30.f) / 23.f), .70f + .3f * step(q.y, 40.f)));
        const float dune = q.y - 158.f - 22.f * sin(q.x * .012f + 1.f) - 9.f * sin(q.x * .031f); col = mix(col, float3(.24f, .10f, .30f), smoothstep(-1.f, 1.f, dune)); col *= .72f;
        const float2 b = q - float2(0, -196); col = mix(col, float3(.03f, .025f, .05f), smoothstep(1.5f, 0.f, max(abs(b.x) - 190.f, abs(b.y) - 40.f))); const float d = rc_nombre(b / 20.f, int(c.b), 6) * 20.f; col = mix(col, float3(1.f, .70f, .24f) * 1.35f, smoothstep(1.f, -1.f, d)); col += float3(1.f, .55f, .16f) * .22f * exp(-max(d, 0.f) / 12.f) * step(abs(b.x), 190.f) * step(abs(b.y), 40.f);
        for (int i = 0; i < 5; ++i) col += fl_ampoule(q - float2(-88.f + 44.f * float(i), -134.f), 12.f, c.d > float(i) + .5f ? 1.f : 0.f);
    }
    return col * mix(1.f, .62f, smoothstep(.55f, 1.f, loin) * step(abs(n.z), .5f));
}
