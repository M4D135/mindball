// Le médecin de peste. Medecin : a seringue levée, b masque fendu (des fleurs de datura dessous). Lanterne, Corbeau (a : ailes), Seringue.
#define RC_FREIN .85f
static float me_seringue(float3 p, thread int& id) { // couchée le long de z, la pointe vers nous
    float d = rc_cylindreZ(p, 10.f, 21.f, 2.f); id = 6; float k = min(rc_cylindreZ(p - float3(0, 0, -21), 12.f, 3.f, 1.f), rc_cylindreZ(p - float3(0, 0, 21), 12.f, 3.f, 1.f));
    k = min(k, min(rc_cylindreZ(p - float3(0, 0, 33), 3.f, 12.f, 1.f), rc_cylindreZ(p - float3(0, 0, 44), 11.f, 2.5f, 1.f))); k = min(k, rc_cone(p, float3(0, 0, -24), float3(0, 0, -56), 4.5f, .7f)); if (k < d) { d = k; id = 7; } return d;
}
static float me_fleur(float3 p, float3 a, float3 b) { // une trompette blanche, creuse
    const float3 y = b - a; const float L = length(y), h = clamp(dot(p - a, y) / L, 0.f, L), u = h / L; const float3 x = p - a - y / L * h; return (abs(length(x) - 3.f - 15.f * u * u * u * (1.f + .16f * sin(5.f * atan2(x.y, x.x + 1e-5f)))) - 1.3f) * .55f;
}
static float me_corps(float3 p, thread const RcCtx& c, thread int& id) {
    const float an = atan2(p.x, p.z + 1e-4f), h = saturate((p.y + 96.f) / 302.f), R = mix(48.f, 100.f, h * (.55f + .45f * h)) + 5.5f * h * sin(an * 11.f + 2.f * sin(3.f * h) + .5f * sin(1.3f * c.temps)); const float3 q = float3(abs(p.x), p.yz);
    float d = max(max(length(p.xz * float2(1.f, 1.32f)) - R, p.y - 204.f - 3.f * sin(an * 11.f)), -96.f - p.y) * .72f; id = 1;
    d = rc_unir(d, rc_ellipse(p - float3(0, -76, 0), float3(84, 42, 54)), 15.f); const float pele = max(rc_ellipse(p - float3(0, -74, 0), float3(92, 58 + 3.f * sin(an * 9.f), 62)), p.y + 46.f - 4.f * sin(an * 9.f)) * .8f; if (pele < d) { d = pele; id = 2; }
    // Les bras, les gants, les boutons.
    const float3 mg = float3(126, mix(16.f, -118.f, c.a), -78), cg = float3(124, mix(-8.f, -46.f, c.a), -30), md = float3(-96, 22, -96); float b = rc_unir(rc_cone(p, float3(72, -78, -6), cg, 24.f, 19.f), rc_cone(p, cg, mg, 19.f, 15.f), 10.f); b = min(b, rc_unir(rc_cone(p, float3(-72, -78, -6), float3(-116, -10, -34), 24.f, 19.f), rc_cone(p, float3(-116, -10, -34), md, 19.f, 15.f), 10.f)); b += (1.5f * sin(p.y * .30f + 1.4f * sin(p.x * .11f)) + .8f * sin(p.x * .36f + p.z * .21f)) * .8f; if (b < d) id = 1; d = rc_unir(d, b, 9.f); // des manches noires, plissées
    const float ga = min(rc_ellipse(p - mg - float3(0, -6, -10), float3(13, 17, 13)), rc_ellipse(p - md - float3(0, 4, -10), float3(13, 17, 13))); if (ga < d) { d = ga; id = 3; }
    const float by = clamp(round((p.y - 10.f) / 27.f), -2.f, 3.f) * 27.f + 10.f, bz = -mix(48.f, 100.f, saturate((by + 96.f) / 302.f) * .75f) / 1.32f; const float bt = rc_sphere(p - float3(0, by, bz - 3.f), 5.f); if (bt < d) { d = bt; id = 7; }
    if (c.a > .04f) { float3 s = p - mg - float3(0, -42, -12); int i2; const float se = me_seringue(s.xzy * float3(1, 1, 1), i2) * .95f; if (se < d) { d = se; id = i2; } }
    // La tête : capuche, col, masque à bec, lunettes, grand chapeau plat.
    float t = rc_ellipse(p - float3(0, -138, 6), float3(37, 44, 38)); t = min(t, rc_toreY(p - float3(0, -103, 0), 38.f, 10.f)); if (t < d) { d = t; id = 2; }
    float mq = rc_ellipse(p - float3(0, -140, -12), float3(31, 37, 32)); mq = rc_unir(mq, rc_cone(p, float3(0, -132, -34), float3(0, -106, -118), 22.f, 7.f), 9.f); mq = rc_unir(mq, rc_cone(p, float3(0, -106, -118), float3(0, -90, -138), 7.f, 2.f), 5.f);
    if (c.b > .02f) { mq = max(mq, -rc_boite(p - float3(30, -136, -60), float3(29.f * c.b, 40, 84), 3.f) + 3.f * rc_bruit(p * .16f) - 1.5f);
        const float f = min(me_fleur(p, float3(6, -128, -6), float3(27, -146, -58)), min(me_fleur(p, float3(4, -122, -10), float3(31, -112, -54)), me_fleur(p, float3(8, -136, 0), float3(12, -160, -50)))) + 6.f * (1.f - c.b); if (f < d) { d = f; id = 9; } }
    if (mq < d) { d = mq; id = 4; }
    const float3 g = q - float3(19, -147, -40); if (!(p.x > 0.f && c.b > .5f)) { const float l = rc_cylindreZ(g, 13.f, 7.f, 2.f), v = rc_ellipse(g - float3(0, 0, -6), float3(10, 10, 5)); if (l < d) { d = l; id = 7; } if (v < d) { d = v; id = 5; } }
    const float ch = min(rc_ellipse(p - float3(0, -173 + .0016f * p.x * p.x, 0), float3(88, 6, 80)), rc_cylindreY(p - float3(0, -192, 4), 40.f - .12f * (p.y + 192.f), 20.f, 7.f)) * .85f; if (ch < d) { d = ch; id = 8; }
    return d * .92f;
}
static float carte(float3 p, thread const RcCtx& c, thread int& id) {
    if (c.genre == 1) return me_corps(p, c, id);
    if (c.genre == 4) return me_seringue(p, id) * .95f;
    if (c.genre == 3) { // un corbeau, le bec vers nous
        const float3 q = float3(abs(p.x), p.yz); id = 10; float d = rc_unir(rc_ellipse(p, float3(15, 14, 32)), rc_sphere(p - float3(0, -9, -30), 11.f), 8.f); d = rc_unir(d, rc_ellipse(p - float3(0, 2, 38), float3(13, 3.5f, 20)), 8.f);
        float3 w = q - float3(9, -4, 0); w.xy = rc_tour(w.xy, .75f * c.a); const float pl = 26.f - 7.f * abs(sin(w.x * .28f)) - .16f * w.x; d = rc_unir(d, max(rc_ellipse(w - float3(34, 0, 6), float3(42, 4.f, 26)), w.z - pl) * .8f, 5.f);
        const float be = rc_cone(p, float3(0, -8, -38), float3(0, -4, -60), 5.f, 1.f); if (be < d) { d = be; id = 8; } const float o = rc_sphere(q - float3(8, -12, -36), 2.6f); if (o < d) { d = o; id = 5; } return d * .85f;
    }
    // La lanterne : un toit de cuivre, quatre montants, du verre, une flamme, sa chaîne.
    const float3 a = abs(p); float d = min(rc_boite(float3(a.x - 25.f, p.y - 4.f, a.z - 25.f), float3(3.5f, 38, 3.5f), 1.f), rc_boite(p - float3(0, 43, 0), float3(33, 5, 33), 2.f)); d = min(d, max(rc_cone(p, float3(0, -36, 0), float3(0, -70, 0), 38.f, 6.f), p.y + 33.f) * .8f); d = min(d, rc_toreZ(p - float3(0, -82, 0), 9.f, 2.4f)); id = 7;
    const float y = p.y + 104.f, i = clamp(round(y / 13.f), -1.f, 1.f); d = min(d, rc_toreZ(float3(p.x, y - 13.f * i, p.z), 7.f, 2.f)); const float v = rc_boite(p - float3(0, 4, 0), float3(22, 34, 22), 4.f); if (v < d) { d = v; id = 11; } return d * .9f;
}
static void matiere(float3 p, float3 n, int id, thread const RcCtx& c, thread RcMat& m) {
    const float g = rc_nuage(p * .09f);
    if (id == 1 || id == 2) { m.couleur = (id == 1 ? float3(.075f, .066f, .072f) : float3(.17f, .115f, .080f)) * (.6f + .9f * g); m.brillant = .55f + .25f * g; }
    else if (id == 3) { m.couleur = float3(.16f, .105f, .07f); m.brillant = .6f; }
    else if (id == 4) { m.couleur = float3(.62f, .46f, .30f) * (.55f + .7f * g); const float k = min(abs(p.x), abs(abs(p.x) - 13.f)); if (p.z < -46.f) m.couleur *= 1.f - .7f * smoothstep(1.6f, .6f, k) * step(.45f, fract(p.z * .16f)); m.brillant = .5f; } // le cuir cousu
    else if (id == 5) { m.couleur = float3(.96f, .86f, .36f); m.lueur = .9f + .5f * c.a; m.brillant = .95f; }
    else if (id == 6) { const float l = step(-8.f, p.z); m.couleur = mix(float3(.80f, .90f, .92f), float3(.72f, .95f, .28f), l); m.lueur = l * (.6f + .9f * c.a); m.brillant = .95f; }
    else if (id == 7) { m.couleur = mix(float3(.72f, .47f, .24f), float3(.30f, .46f, .38f), smoothstep(.55f, .70f, g)); m.metal = .9f; m.brillant = .65f; }
    else if (id == 8) { m.couleur = float3(.07f, .062f, .068f) * (.7f + .7f * g); m.brillant = .35f; if (c.genre == 1 && p.y > -186.f && p.y < -177.f) { m.couleur = float3(.42f, .28f, .15f); } }
    else if (id == 9) { m.couleur = mix(float3(.72f, .84f, .52f), float3(.97f, .96f, .93f), smoothstep(-20.f, -36.f, p.z)); m.peau = .8f; m.lueur = .30f; m.brillant = .3f; }
    else if (id == 10) { const float f = .5f + .5f * sin(p.z * .5f + abs(p.x) * .35f); m.couleur = mix(float3(.045f, .045f, .07f), float3(.10f, .14f, .26f), f * saturate(-n.y)); m.brillant = .7f; }
    else { const float3 f = float3(p.x, p.y - 14.f, 0); const float l = exp(-dot(f.xy * float2(.10f, .05f), f.xy * float2(.10f, .05f))); m.couleur = mix(float3(.60f, .50f, .24f), float3(1.f, .88f, .46f), l); m.lueur = .55f + 2.2f * l; m.brillant = .9f; }
}
