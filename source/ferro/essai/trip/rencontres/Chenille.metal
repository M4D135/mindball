// La chenille. Tete : a joues gonflées, b colère, c et d regard. Anneau : a pas des pattes, b rang 0 à 1. Rond : sa fumée. Petit : ce qu'un anneau laisse.
#define RC_FREIN .85f
static float cn_duvet(float3 p, float d) { return d < 9.f ? d + 2.6f * rc_bruit(p * .55f) - 1.3f : d; }
static float cn_chapeau(float3 p, float R, thread int& id, int tete, int pied) { // un petit champignon, l'anneau du chapeau à zéro
    float d = max(rc_ellipse(p, float3(R, .72f * R, R)), p.y - .10f * R - 1.5f); id = tete; const float k = rc_cone(p, float3(0, 0, 0), float3(0, .95f * R, 0), .24f * R, .32f * R); if (k < d) { d = k; id = pied; } return d;
}
static float carte(float3 p, thread const RcCtx& c, thread int& id) {
    if (c.genre == 2) p *= .887f; // dessiné pour 47 cm
    const float3 q = float3(abs(p.x), p.yz);
    if (c.genre == 2) {
        float d = cn_duvet(p, rc_ellipse(p, float3(44, 45, 47))); id = 1; const float s = p.x > 0.f ? 1.f : -1.f, pasP = c.a * s;
        const float3 pied = float3(22, 56 - 5.f * max(pasP, 0.f), -8.f - 11.f * pasP); d = rc_unir(d, rc_capsule(q, float3(17, 34, -4), pied - float3(0, 8, 0), 8.f), 6.f);
        const float b = min(rc_ellipse(q - pied - float3(1, 3, -5), float3(11, 8, 16)), rc_cylindreY(q - pied + float3(0, 6, 0), 10.f, 5.f, 2.f)); if (b < d) { d = b; id = 2; } return d * .9f;
    }
    if (c.genre == 3) { id = 9; const float an = atan2(p.y, p.x + 1e-5f), w = c.calme ? 0.f : c.temps; return (rc_toreZ(p, 31.f, 11.f) + 4.f * sin(an * 6.f + 2.f * w) * sin(p.z * .2f + an * 3.f)) * .62f; }
    if (c.genre == 4) return cn_chapeau(p + float3(0, 6, 0), 25.f * smoothstep(0.f, .35f, c.age), id, 4, 5) * .9f;
    float d = rc_sphere(p, 68.f); d = rc_unir(d, rc_sphere(q - float3(33, 27, -42), 25.f + 11.f * c.a), 14.f); d = cn_duvet(p, d); id = 3;
    // Les yeux, les paupières lourdes, la bouche en rond, les antennes, le chapeau.
    const float3 e = q - float3(29, -16, -52); const float o = rc_sphere(e, 25.f); if (o < d) { d = o; id = 6; }
    float3 k = e; k.xy = rc_tour(k.xy, .30f - .55f * c.b); const float lid = max(rc_sphere(e, 27.f), k.y + 7.f - 5.f * c.b); if (lid < d) { d = lid; id = 7; }
    const float bo = rc_toreZ(p - float3(0, 36, -66 - 5.f * c.a), 8.f + 4.f * c.a, 4.5f); d = rc_unir(d, bo, 5.f); if (bo < d + 1.2f) id = 10;
    const float3 A = float3(24, -62, -20), B = float3(46, -98, -34); const float a1 = rc_unir(rc_cone(q, A, B, 4.f, 2.6f), rc_sphere(q - B, 9.5f), 4.f); if (a1 < d) { d = a1; id = 8; }
    float3 h = p - float3(0, -66, 10); h.yz = rc_tour(h.yz, -.22f); int ih; const float ch = cn_chapeau(h, 46.f, ih, 4, 5); if (ch < d) { d = ch; id = ih; }
    return d * .9f;
}
static void matiere(float3 p, float3 n, int id, thread const RcCtx& c, thread RcMat& m) {
    if (c.genre == 2) p *= .887f;
    if (id == 1 || id == 3 || id == 7) {
        const float rg = id == 1 ? c.b : 0.f; const float3 clair = mix(float3(.62f, .74f, .30f), mix(float3(.10f, .56f, .44f), float3(.30f, .36f, .10f), smoothstep(.45f, 1.f, rg)), smoothstep(0.f, .45f, rg));
        m.couleur = clair * (.62f + .75f * rc_bruit(p * .6f)); m.peau = .55f; m.brillant = .18f;
        if (id == 1) { // une grande tache ocellée de chaque côté, une selle ocre sur le dos
            const float r = length(float2(p.y + 6.f, p.z + 14.f)), v = r + 2.f * rc_bruit(p * .2f); const float cote = smoothstep(18.f, 28.f, abs(p.x));
            m.couleur = mix(m.couleur, float3(.90f, .62f, .20f), smoothstep(-24.f, -34.f, p.y)); m.couleur = mix(m.couleur, float3(.96f, .80f, .34f), cote * smoothstep(19.f, 16.f, v)); m.couleur = mix(m.couleur, float3(.07f, .10f, .24f), cote * smoothstep(13.f, 11.f, v)); m.couleur = mix(m.couleur, float3(.30f, .82f, .92f), cote * smoothstep(6.5f, 4.5f, v));
        } else if (id == 7) m.couleur *= .62f;
        else m.couleur = mix(m.couleur, float3(.93f, .60f, .42f), .55f * smoothstep(26.f, 6.f, length(float2(abs(p.x) - 38.f, p.y - 24.f))) * step(p.z, 0.f));
    } else if (id == 2) { m.couleur = float3(.46f, .25f, .14f) * (.8f + .4f * rc_bruit(p * .2f)); m.brillant = .6f; }
    else if (id == 4) { const float3 g = float3(p.x, p.y, p.z); const float R = c.genre == 4 ? 1.f : .55f; const float2 u = float2(atan2(g.x, g.z + 1e-4f) * 2.2f, g.y * .085f * R + .5f); const float2 f = fract(u) - .5f; const float t = smoothstep(.34f, .27f, length(f) + .12f * rc_hash2(floor(u))); m.couleur = mix(c.genre == 4 ? mix(float3(.55f, .30f, .74f), float3(.90f, .52f, .20f), c.a) : float3(.86f, .50f, .22f), float3(.97f, .92f, .78f), t); if (n.y > .7f) m.couleur = float3(.80f, .66f, .46f) * (.7f + .3f * sin(atan2(p.x, p.z + 1e-4f) * 40.f)); m.brillant = .5f; m.peau = .35f; m.lueur = .10f; }
    else if (id == 5) { m.couleur = float3(.92f, .86f, .70f); m.peau = .6f; m.brillant = .2f; }
    else if (id == 6) { const float2 e = float2(p.x - (p.x > 0.f ? 29.f : -29.f), p.y + 16.f) - float2(9.f * c.c, 8.f * c.d); const float r = length(e); m.couleur = float3(.96f, .95f, .88f); m.couleur = mix(m.couleur, float3(.36f, .24f, .60f) * (.8f + .5f * sin(atan2(e.y, e.x + 1e-5f) * 14.f)), smoothstep(14.5f, 13.f, r)); m.couleur = mix(m.couleur, float3(.02f), smoothstep(8.5f, 7.f, r)); m.couleur = mix(m.couleur, float3(1.f), smoothstep(3.6f, 2.4f, length(e + float2(5, 5)))); m.brillant = .95f; m.lueur = .12f; }
    else if (id == 8) { m.couleur = float3(.94f, .70f, .24f); m.lueur = .45f; m.brillant = .6f; }
    else if (id == 9) { m.couleur = float3(.72f, .90f, .78f) * (.75f + .4f * rc_nuage(p * .06f)); m.lueur = .35f; m.peau = .9f; m.brillant = .05f; }
    else { m.couleur = float3(.40f, .24f, .22f); m.brillant = .5f; m.peau = .4f; }
}
