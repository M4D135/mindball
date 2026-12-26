// Le bouc. Tete : a gueule, b colère, c et d regard. Corne : b de quel côté. Cierge : a flamme. Braise : une boule de feu sombre.
#define RC_FREIN .85f
static float bo_cierge(float3 p, float R, float h, float feu, float t, thread int& id) { // debout, son pied en bas ; la mèche en haut à -h
    float d = rc_cylindreY(p, R, h, 3.f); const float an = atan2(p.z, p.x + 1e-5f); const float coule = R + 1.8f; d = rc_unir(d, max(length(float2(length(p.xz) - R, 0)) - 2.6f - 1.5f * sin(an * 5.f), max(-h - p.y, p.y + h * (.1f + .5f * sin(an * 5.f + 2.f)))), 3.f); (void)coule; id = 5;
    if (feu > .02f) { float3 f = p + float3(0, h + 15.f * feu, 0); f.x += .10f * f.y * sin(6.f * t) * .5f; const float k = rc_ellipse(f, float3(6.5f, (f.y < 0.f ? 18.f : 10.f), 6.5f) * feu); if (k < d) { d = k; id = 6; } }
    return d;
}
static float bo_tete(float3 p, thread const RcCtx& c, thread int& id) {
    const float3 q = float3(abs(p.x), p.yz); const float G = c.a;
    float d = rc_ellipse(p - float3(0, -46, 4), float3(66, 62, 60)); id = 1;
    d = rc_unir(d, rc_cone(p, float3(0, -24, -26), float3(0, 66, -70), 47.f, 30.f), 22.f);
    d = rc_unir(d, rc_capsule(q, float3(18, -52, -54), float3(60, -38 + 8.f * c.b, -34), 12.f), 12.f);          // l'arcade
    float3 g = p - float3(0, 20, -20); g.yz = rc_tour(g.yz, -.42f * G); d = rc_unir(d, rc_cone(g, float3(0, 20, 0), float3(0, 74, -40), 26.f, 17.f), 10.f); // la mâchoire
    const float gorge = rc_ellipse(p - float3(0, 74 + 5.f * G, -74), float3(19, 2.5f + 15.f * G, 34)); if (-gorge > d) { d = -gorge; id = 7; }
    float3 o = q - float3(64, -44, 6); o.xy = rc_tour(o.xy, -.48f); const float e = max(rc_ellipse(o - float3(40, 0, 0), float3(46, 17, 13)), -rc_ellipse(o - float3(42, 0, -11), float3(36, 10, 10))) * .8f; d = rc_unir(d, e, 9.f);
    if (d < 12.f) d += 4.2f * rc_bruit(float3(p.x * .24f, p.y * .07f, p.z * .22f)) - 2.1f;                          // le poil, en longues mèches
    const float os = rc_cone(p, float3(0, -40, -62), float3(0, 44, -98), 17.f, 12.f) + 1.2f * rc_bruit(p * .16f); if (os < d) { d = os; id = 2; } // l'os du chanfrein
    const float y = rc_sphere(q - float3(47, -26, -46), 14.5f); if (y < d) { d = y; id = 3; }
    const float na = rc_ellipse(q - float3(11, 56, -101), float3(5, 7, 6)); if (-na > d) { d = -na; id = 7; }
    const float br = (rc_cone(p, float3(0, 92 + 12.f * G, -56), float3(6.f * sin(c.temps), 172, -40), 23.f, 3.f) + 5.f * rc_bruit(float3(p.x * .30f, p.y * .05f, p.z * .3f)) - 2.f) * .75f; if (br < d) { d = br; id = 4; }
    int i2; const float ci = bo_cierge(p - float3(0, -124, -8), 9.f, 22.f, 1.f, c.temps, i2); if (ci < d) { d = ci; id = i2; }
    return d * .92f;
}
static float carte(float3 p, thread const RcCtx& c, thread int& id) {
    if (c.genre == 1) return bo_tete(p, c, id);
    if (c.genre == 2) { // une corne en lyre : un arc qui s'amincit, annelé
        id = 8; float3 q = p; q.x *= c.b; q -= float3(-10, 6, 0); const float an = atan2(-q.y, -q.x + 1e-5f), s = saturate((an + .95f) / 3.5f); // du front vers la pointe
        const float R = 66.f - 8.f * s, r = mix(20.f, 4.f, s); float d = length(float2(length(q.xy * float2(1.f, .92f)) - R, q.z + 26.f * s * s - 8.f)) - r - 1.8f * abs(sin(an * 15.f)) * (1.f - s);
        if (an < -.95f) d = max(d, length(q - float3(-66.f * cos(.95f), 66.f * sin(.95f), 0)) - 24.f); if (an > 2.55f) d = max(d, 8.f); return d * .7f;
    }
    if (c.genre == 3) { float d = bo_cierge(p - float3(0, 8, 0), 15.f, 36.f, c.a, c.temps + 9.f * c.graine, id); const float so = min(rc_toreY(p - float3(0, 44, 0), 19.f, 3.5f), rc_ellipse(p - float3(0, 47, 0), float3(20, 6, 20))); if (so < d) { d = so; id = 9; } return d * .85f; }
    id = 10; const float t = c.calme ? 0.f : c.age; return (rc_sphere(p, 33.f) + 12.f * (rc_nuage(p * .05f + float3(0, 2.2f * t, 1.6f * t)) - .5f)) * .7f;
}
static void matiere(float3 p, float3 n, int id, thread const RcCtx& c, thread RcMat& m) {
    if (id == 1 || id == 4) { const float b = rc_bruit(float3(p.x * .5f, p.y * .10f, p.z * .5f)); m.couleur = mix(float3(.045f, .042f, .055f), float3(.17f, .145f, .145f), b * b); m.brillant = .38f; m.peau = .15f; if (id == 1 && abs(p.x) > 74.f && n.z < -.3f && p.y > -60.f) m.couleur = mix(m.couleur, float3(.36f, .24f, .22f), .6f); }
    else if (id == 2) { const float f = smoothstep(.05f, .0f, abs(rc_nuage(p * .045f) - .5f)); m.couleur = float3(.78f, .72f, .58f) * (.62f + .5f * rc_bruit(p * .3f)) * (1.f - .75f * f); m.brillant = .35f; }
    else if (id == 3) { const float2 e = p.xy - float2(p.x > 0.f ? 47.f : -47.f, -26.f) - float2(4.5f * c.c, 3.5f * c.d); const float pu = smoothstep(1.1f, .8f, max(abs(e.x) / 8.f, abs(e.y) / 2.9f)); m.couleur = mix(float3(1.f, .68f, .18f) * (.75f + .25f * sin(length(e) * 1.4f)), float3(.02f), pu); m.lueur = (.5f + 1.2f * c.b) * (1.f - pu); m.brillant = .95f; }
    else if (id == 5) { m.couleur = float3(.90f, .83f, .66f); m.peau = .85f; m.brillant = .45f; m.lueur = .22f * smoothstep(20.f, -60.f, p.y); }
    else if (id == 6) { m.couleur = float3(1.f, .74f, .30f); m.lueur = 2.6f; }
    else if (id == 7) { const float f = c.a * rc_nuage(p * .08f + float3(0, 1.6f * c.temps, 0)); m.couleur = mix(float3(.05f, .03f, .03f), float3(1.f, .62f, .18f), smoothstep(.2f, .6f, f)); m.lueur = 2.f * f; m.brillant = .5f; }
    else if (id == 8) { float3 q = p; q.x *= c.b; const float an = atan2(-(q.y - 6.f), -(q.x + 10.f) + 1e-5f); m.couleur = mix(float3(.36f, .29f, .20f), float3(.10f, .085f, .075f), saturate((an + .4f) / 3.f)) * (.65f + .5f * abs(sin(an * 15.f))); m.brillant = .55f; }
    else if (id == 9) { m.couleur = float3(.46f, .38f, .24f); m.metal = .9f; m.brillant = .6f; }
    else { const float f = rc_nuage(p * .055f + float3(0, 2.2f * c.age, 1.6f * c.age)); m.couleur = mix(float3(.10f, .06f, .05f), mix(float3(1.f, .62f, .18f), float3(1.f, .90f, .52f), smoothstep(.55f, .7f, f)), smoothstep(.40f, .54f, f)); m.lueur = 1.7f * smoothstep(.40f, .60f, f); m.brillant = .1f; }
}
