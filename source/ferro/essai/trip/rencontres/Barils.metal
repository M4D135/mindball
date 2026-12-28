// Les barils. Ours : a positif pour lever un baril, négatif pour baisser les bras, b derrière sa caisse, c et d regard. Baril, Vol : a roulis, b doré. Poutre : b laquelle.
#define RC_DECOR
static float ba_baril(float3 p, float a, thread int& id, int bois, int fer) { // couché, son axe vers nous
    p.xy = rc_tour(p.xy, -a); const float r = length(p.xy), h = abs(p.z), R = 37.f - 5.f * (p.z / 40.f) * (p.z / 40.f), an = atan2(p.y, p.x + 1e-4f); float d = max(r - R + .8f * smoothstep(.10f, 0.f, abs(fract(an * 1.9099f) - .5f)), h - 38.f); d = max(d, -max(r - R + 5.f, 34.f - h)); id = bois;
    const float c = min(max(r - R - 1.6f, abs(h - 15.f) - 3.2f), max(r - R - 1.6f, abs(h - 33.f) - 3.2f)); if (c < d) { d = c; id = fer; } const float b = max(rc_sphere(p - float3(0, 0, -34), 6.f), -p.z - 39.f); if (b < d) { d = b; id = fer; } return d * .9f;
}
static float carte(float3 p, thread const RcCtx& c, thread int& id) {
    if (c.genre == 2 || c.genre == 3) return ba_baril(p, c.a, id, 1, 2);
    if (c.genre == 4) { // une poutrelle de treillis, ses rivets, ses ampoules
        float d = min(rc_boite(p - float3(0, -9, 0), float3(372, 3.5f, 56), 1.f), rc_boite(p - float3(0, 13, 0), float3(372, 3.5f, 56), 1.f)); const float k = (fract(p.x / 44.f) - .5f) * 44.f; d = min(d, max(max(abs(k + (p.y - 2.f) * 1.7f * (fract(p.x / 88.f) > .5f ? 1.f : -1.f)) - 3.f, abs(p.y - 2.f) - 11.f), abs(abs(p.z) - 30.f) - 2.f) * .55f); id = 3;
        const float r = rc_sphere(float3((fract(p.x / 22.f) - .5f) * 22.f, p.y + 9.f, p.z + 38.f), 2.4f); d = min(d, r); const float a = (fract(p.x / 124.f) - .5f) * 124.f; const float f = rc_sphere(float3(a, p.y - 25.f, p.z + 30.f), 6.f); if (f < d) { d = f; id = 4; } const float g = rc_cylindreY(float3(a, p.y - 18.f, p.z + 30.f), 4.f, 4.f, 1.f); if (g < d) { d = g; id = 2; } return d;
    }
    p /= 0.78f; const float3 q = float3(abs(p.x), p.yz); const float A = abs(c.a), t = c.temps; // l'ours, réduit uniformément
    const float poil = 2.2f * rc_bruit(p * .55f) + 1.6f * rc_bruit(p * 1.2f); float d = rc_ellipse(p - float3(0, 40, 4), float3(56, 52, 44)); d = rc_unir(d, rc_ellipse(p - float3(0, -34, -4), float3(47, 42, 41)), 12.f); id = 5;
    float o = rc_ellipse(q - float3(39, -68, 0), float3(18, 18, 9)); d = rc_unir(d, o, 6.f); d = rc_unir(d, rc_cone(q, float3(30, 72, -6), float3(46, 90, -28), 20.f, 17.f), 9.f);
    const float3 co = mix(float3(70, 36, -14), float3(68, -56, -10), A), ma = mix(float3(52, 58, -88), float3(36, -112, -88), A); d = rc_unir(d, min(rc_cone(q, float3(44, 14, 0), co, 18.f, 15.f), rc_cone(q, co, ma, 15.f, 15.f)), 9.f); d -= poil * .55f;
    const float mu = rc_ellipse(p - float3(0, -20, -40), float3(23, 17, 16)) - poil * .25f; if (mu < d) { d = mu; id = 6; } const float ve = rc_ellipse(p - float3(0, 44, -36), float3(32, 31, 12)) - poil * .3f; if (ve < d) { d = ve; id = 6; } const float pa = rc_ellipse(q - float3(47, 92, -45), float3(11, 12, 5)); if (pa < d) { d = pa; id = 6; }
    const float ne = rc_ellipse(p - float3(0, -29, -55), float3(8, 6, 5)); if (ne < d) { d = ne; id = 7; } const float bo = rc_ellipse(p - float3(0, -9, -55), float3(8.f + 3.f * A, 1.6f + 6.f * A, 8)); if (-bo > d) { d = -bo; id = 7; }
    const float oe = rc_sphere(p - float3(-18, -44, -38), 7.f); if (oe < d) { d = oe; id = 8; } float bt = rc_cylindreZ(p - float3(18, -44, -41), 9.f, 2.4f, 1.f); bt = max(bt, -(length(abs(p.xy - float2(18, -44)) - 2.6f) - 1.3f)); if (bt < d) { d = bt; id = 9; } const float so = rc_unir(rc_capsule(p, float3(-29, -52 , -39), float3(-9, -56.f + 9.f, -45), 3.f), rc_capsule(p, float3(29, -57, -38), float3(9, -51, -45), 3.f), 1.f); if (so < d) { d = so; id = 7; }
    const float3 k = p - float3(0, 3, -42); const float no = min(rc_cone(float3(abs(k.x), k.yz), float3(4, 0, 0), float3(25, 0, 2), 4.f, 12.f) , rc_sphere(k, 7.f)); if (no < d) { d = no; id = 10; }
    const float cou = max(abs(length(p - float3(39, -68, 0)) - 14.f) - 1.f, abs(sin((p.x + p.y) * .55f)) - .5f); if (p.x > 20.f && p.z < 0.f && cou < d && p.y < -56.f) { d = min(d, d); }
    if (c.a > .25f) { int i2; const float3 bc = float3(0.f, (58.f - 170.f * A) * 0.78f - 21.f, -92.f); const float b = ba_baril((p * 0.78f - bc).xyz, .3f * sin(9.f * t), i2, 1, 2); if (b / 0.78f < d) { d = b / 0.78f; id = i2; } }
    if (c.b > .02f) { const float3 h = p - float3(0, 22.f + 150.f * (1.f - c.b), -70); float x = rc_boite(h, float3(74, 70, 9), 2.f); const float fe = abs(fract(h.y / 28.f) - .5f) * 28.f; x = max(x, -max(fe - .9f, h.z + 4.f)); x = min(x, rc_boite(float3(abs(h.x) - 62.f, h.y, h.z + 9.f), float3(9, 72, 4), 1.f)); x = min(x, rc_boite(float3(rc_tour(h.xy, .75f), h.z + 9.f), float3(8, 88, 3), 1.f)); // Le panneau se replie au niveau de la poutre.
        x = max(x, p.y - 89.f);
        if (x < d) { d = x; id = 11; }
    }
    return d * .84f * .78f; // d est calculé dans le repère réduit
}
static void matiere(float3 p, float3 n, int id, thread const RcCtx& c, thread RcMat& m) {
    if (c.genre == 1) p /= .78f;
    if (id == 1) { const float3 q = float3(rc_tour(p.xy, -c.a), p.z); const float g = rc_bruit(float3(q.xy * .5f, q.z * .08f)); m.couleur = mix(float3(.46f, .24f, .09f), float3(.78f, .48f, .20f), g); if (c.genre != 1 && c.b > .5f) { m.couleur = float3(1.f, .74f, .26f); m.metal = .8f; m.brillant = .8f; m.lueur = .25f; } else m.brillant = .4f; }
    else if (id == 2) { m.couleur = c.genre != 1 && c.b > .5f ? float3(.98f, .92f, .70f) : float3(.42f, .44f, .48f); m.metal = 1.f; m.brillant = .65f; }
    else if (id == 3) { const float r = rc_nuage(p * .06f + c.b); m.couleur = mix(float3(.10f, .46f, .58f), float3(.44f, .24f, .12f), smoothstep(.52f, .66f, r)) * (.8f + .3f * rc_bruit(p * .4f)); m.metal = .35f; m.brillant = .45f; }
    else if (id == 4) { m.couleur = float3(1.f, .78f, .36f); m.lueur = 1.5f; }
    else if (id == 5) { const float g = rc_bruit(p * .4f); m.couleur = mix(float3(.62f, .36f, .11f), float3(.96f, .68f, .28f), g * .7f + .3f * rc_nuage(p * .04f)); if (p.x > 22.f && p.y < -52.f) m.couleur = mix(float3(.30f, .46f, .66f), float3(.86f, .88f, .84f), step(.5f, fract((p.x + p.y) * .07f)) * .6f); m.brillant = .1f; m.peau = .5f; }
    else if (id == 6) { m.couleur = float3(.96f, .88f, .70f) * (.75f + .3f * rc_bruit(p * .5f)); m.brillant = .1f; m.peau = .5f; const float cx = abs(abs(p.x) - 0.f); if (p.y > 14.f && p.y < 74.f && cx < 1.2f + 2.6f * step(.62f, fract(p.y * .13f))) m.couleur = float3(.24f, .14f, .08f); }
    else if (id == 7) { m.couleur = float3(.09f, .05f, .05f); m.brillant = .85f; }
    else if (id == 8) { const float2 e = p.xy - float2(-18, -44) - 2.6f * float2(c.c, c.d); m.couleur = length(e + float2(1.8f, 2.2f)) < 1.7f ? float3(1.f) : float3(.07f, .04f, .03f); m.brillant = 1.f; }
    else if (id == 9) { m.couleur = float3(.14f, .56f, .62f); m.brillant = .8f; }
    else if (id == 10) { m.couleur = mix(float3(.20f, .34f, .78f), float3(.97f, .92f, .80f), step(length(fract(p.xy * .11f) - .5f), .24f)); m.brillant = .45f; }
    else { m.couleur = mix(float3(.55f, .34f, .15f), float3(.85f, .60f, .31f), rc_bruit(float3(p.x * .04f, p.y * .5f, p.z * .5f))); m.brillant = .15f; }
}
static float3 decor(float3 p, float3 n, float3 r, thread const RcCtx& c) { // un chantier la nuit, tout en haut ; la ville dessous
    const float z = p.z + c.a, t = c.temps; const float h = -r.y / max(length(r.xz), .05f), az = r.x / max(r.z, .06f);
    float3 col = mix(float3(.98f, .56f, .30f), float3(.10f, .12f, .36f), smoothstep(-.06f, .34f, h)); col = mix(col, float3(.02f, .025f, .10f), smoothstep(.25f, .95f, h)); const float2 lu = float2(az - .72f, h - .52f); col += float3(.72f, .68f, .58f) * smoothstep(.105f, .098f, length(lu)) * (.7f + .15f * rc_nuage(float3(lu * 30.f, 1.f))) + float3(.45f, .42f, .52f) * .18f * exp(-length(lu) * 5.f);
    const float2 ep = float2(az * 26.f, h * 26.f), ei = floor(ep); col += step(.965f, rc_hash2(ei)) * smoothstep(.12f, .03f, length(ep - ei - .5f)) * smoothstep(.2f, .4f, h) * .45f;
    for (int k = 0; k < 3; ++k) { const float f = float(k), e = 4.f + 3.5f * (2.f - f), x = az * e + f * 7.3f, i = floor(x), haut = (.30f - .09f * f) * (.35f + .65f * rc_motif(i + 13.f * f)) - .02f - .10f * f; // trois rangs d'immeubles, leurs fenêtres
        if (h < haut) { col = mix(float3(.16f, .12f, .28f), float3(.035f, .035f, .085f), f * .5f); const float2 w = float2(fract(x) * 7.f, (haut - h) * e * 5.2f), wi = floor(w), wf = fract(w); if (all(wf > .28f) && all(wf < .74f) && wi.x > .5f && wi.x < 5.5f && rc_hash2(wi + float2(i * 17.f, f * 5.f)) > .70f) col += mix(float3(.88f, .62f, .30f), float3(.45f, .62f, .80f), step(.8f, rc_hash2(wi + i))) * (.18f + .072f * f); } }
    const float loin = saturate((p.z + 300.f) / 1240.f);
    if (n.y < -.5f) { const float k = floor(z / 64.f), f = abs(fract(z / 64.f) - .5f) * 64.f, g = rc_bruit(float3(p.x * .03f, z * .5f, k)); col = mix(float3(.30f, .18f, .09f), float3(.60f, .40f, .20f), g) * (.55f + .4f * rc_motif(k)) * smoothstep(32.f, 30.f - c.grain, f); const float2 cl = float2(abs(abs(p.x) - 330.f), 32.f - f - 14.f); col = mix(col, float3(.6f, .62f, .66f), smoothstep(3.4f, 2.2f, length(cl))); const float b = abs(abs(p.x) - 428.f); const float ra = step(.5f, fract((p.x + z) / 64.f)); col = mix(col, mix(float3(.10f, .10f, .12f), float3(1.f, .72f, .18f) * .8f, ra), smoothstep(26.f, 25.f, b)); }
    else if (abs(n.x) > .5f || n.y > .5f) { // l'échafaudage : montants, croix, bâche ; on voit la ville entre
        const float v = abs(n.x) > .5f ? p.y : p.x; const float a = (fract(z / 256.f) - .5f) * 256.f, m = abs(a) - 9.f, l = abs(abs(v) - (abs(n.x) > .5f ? 120.f : 240.f)) - 8.f, cr = abs(abs(a) * .94f - abs(v)) * .70f - 5.f; const float d = min(min(m, l), abs(n.x) > .5f ? cr : 9e3f); const float gal = d < 0.f ? sqrt(saturate(1.f - pow((d == m ? a / 9.f : 0.f), 2.f))) : 0.f; col = mix(col, float3(.066f, .16f, .225f) * (.24f + .38f * gal) * (.8f + .3f * rc_motif(floor(z / 256.f))), smoothstep(c.grain, -c.grain, d));
        const float2 q = float2(a, v - (abs(n.x) > .5f ? -120.f : 0.f)); const float w = length(float2((fract(z / 256.f + .5f) - .5f) * 256.f, v + (abs(n.x) > .5f ? 100.f : 0.f))); col += float3(.85f, .58f, .24f) * (smoothstep(12.f, 9.f, w) * .55f + .12f * exp(-w / 34.f)); (void)q; }
    else { const float d = rc_nombre((p.xy - float2(215, -205)) / 13.f, int(c.b), 6) * 13.f; col = mix(col, float3(.85f, .68f, .34f) * .7f, smoothstep(1.f, -1.f, d)); }
    // Laisser les gestes et le métal ressortir sur les immeubles du fond.
    const float nuit = n.y < -.5f ? .78f : mix(.81f, .46f, loin);
    return col * nuit; (void)t;
}
