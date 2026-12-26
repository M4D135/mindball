// Le mur du son. Caisse : a charge, b abîmée, c couleur + 4 × modèle, d battement ; Lion : a éveil, b charge, d battement.
#define RC_FREIN .85f
static float en_hp(float3 p, float R, float bat, thread float& trou) { // p : depuis le centre de la face ; trou : ce qu'il faut creuser
    const float r = length(p.xy); trou = max(trou, -max(r - R, (p.z - .5f * (R - r) - bat) * .82f));
    return min(rc_toreZ(p, R, 3.8f), rc_ellipse(p - float3(0, 0, .44f * R + bat), float3(.33f * R, .33f * R, .22f * R)));
}
static float en_grille(float3 g, float R) { const float r = length(g.xy); return max(length(float2(min(abs(r - 11.f * round(r / 11.f)), min(abs(g.x), abs(g.y))), g.z)) - 1.3f, r - R - 2.f) * .8f; }
static float en_caisse(float3 p, thread const RcCtx& c, thread int& id) {
    p *= .875f; const float3 l = c.l * .875f; float d = rc_boite(p, l, 5.f); id = 1; if (d > 22.f) return d - 6.f;
    const float bat = (c.calme ? 0.f : -5.f * c.d) + 9.f * c.a; const int modele = int(c.c) / 4; float3 q = p + float3(0, 0, l.z); float trou = -1e4f, h, g;
    const float3 tord = float3(0, 0, 6.f + (c.b > .5f ? 9.f * sin(q.x * .09f + 9.f * c.graine) * cos(q.y * .08f) + 3.f : 0.f));
    if (modele == 0) { h = en_hp(q, 46.f, bat, trou); g = en_grille(q + tord, 46.f); }
    else if (modele == 1) { const float3 k = float3(abs(q.x) - 37.f, q.yz); h = en_hp(k, 31.f, bat, trou); g = en_grille(k + tord, 31.f); }
    else { const float3 k = q + float3(25, 0, 0), w = float3(q.x - 47.f, abs(q.y) - 24.f, q.z); h = min(en_hp(k, 40.f, bat, trou), en_hp(w, 15.f, .4f * bat, trou)); g = en_grille(k + tord, 40.f); }
    d = max(d, trou); if (trou > d - .5f) id = 2;
    if (h < d) { d = h; id = 3; } if (g < d) { d = g; id = 4; }
    const float coin = rc_boite(abs(p) - l + 6.f, float3(9.f), 3.f); if (coin < d) { d = coin; id = 5; }
    return d * 1.14f;
}
static float en_lion(float3 p, thread const RcCtx& c, thread int& id) {
    p *= .9f;
    const float ouvre = saturate(.25f + .55f * c.a + .3f * c.b + (c.calme ? 0.f : .12f * c.d)); const float3 q = float3(abs(p.x), p.yz);
    float d = rc_ellipse(p - float3(0, 0, -6), float3(66, 70, 58)); id = 1;
    d = rc_unir(d, rc_ellipse(p - float3(0, 26, -44), float3(43, 33 + 6.f * ouvre, 32)), 16.f);
    d = rc_unir(d, rc_cone(p, float3(0, -34, -52), float3(0, 4, -78), 11.f, 13.f), 12.f);
    d = rc_unir(d, rc_capsule(q, float3(12, -26, -60), float3(46, -38, -44), 9.f), 8.f);
    d = rc_unir(d, rc_toreZ((q - float3(54, -58, -8)) * float3(1, 1, .8f), 13.f, 8.f), 7.f);
    float trou = -1e4f; const float3 g = (p - float3(0, 36, -76)) * float3(1.f, 1.f / (.35f + .75f * ouvre), 1.f); const float hp = en_hp(g, 27.f, 6.f * c.b, trou) * (.4f + .6f * ouvre); trou *= .4f + .6f * ouvre;
    d = max(d, trou); if (trou > d - .5f) id = 5; if (hp < d) { d = hp; id = 5; }
    const float nez = rc_ellipse(p - float3(0, 4, -88), float3(17, 11, 9)); if (nez < d) { d = nez; id = 4; }
    const float oeil = rc_sphere(q - float3(28, -15, -55), 10.f); if (oeil < d) { d = oeil; id = 3; }
    // La crinière : dix-huit dreadlocks, en deux couronnes décalées.
    for (int k = 0; k < 2; ++k) {
        const float pasA = 6.2831853f / 18.f, dec = .5f * float(k), an = atan2(p.y, p.x + 1e-5f) / pasA + dec, s = round(an);
        float3 u = p; u.xy = rc_tour(u.xy, -(s - dec) * pasA); const float lg = 104.f + 14.f * rc_hash(s + 7.f * float(k)) - 10.f * float(k); u.y += 7.f * sin(u.x * .05f + s * 2.1f + (c.calme ? 0.f : 1.2f * c.temps));
        const float m = (rc_cone(u, float3(54, 0, -14 + 26 * k), float3(lg, 0, 6 + 22 * k), 11.f, 7.f) + .9f * sin(u.x * .75f)) * .72f; if (m < d) { d = m; id = 2; }
    }
    return d;
}
static float carte(float3 p, thread const RcCtx& c, thread int& id) {
    if (c.genre == 1) return en_caisse(p, c, id);
    if (c.genre == 2) return en_lion(p, c, id);
    if (c.genre == 3) { id = 1; const float b = (c.calme ? 0.f : 2.5f * sin(9.f * atan2(p.y, p.x + 1e-5f) + 5.f * c.temps)); const float d2 = rc_toreZ(p - float3(0, 0, 14), 17.f, 5.f), d1 = (rc_toreZ(p, 34.f, 10.f) + b * .5f) * .8f; if (d2 < d1) id = 2; return min(d1, d2); }
    if (c.genre == 4) { id = 1; return max(rc_boite(p, c.l, 4.f) + 1.6f * rc_bruit(p * .12f), -rc_boite(p, float3(c.l.x - 11.f, c.l.y - 11.f, c.l.z + 30.f), 4.f)) * .85f; }
    const float n = clamp(round(p.x / 62.f), -4.f, 4.f), x = p.x - 62.f * n, y = 12.f - 20.f * min(1.f, (x / 31.f) * (x / 31.f)); id = 1;
    float d = max((length(float2(p.y - y, p.z)) - 1.7f) * .62f, abs(p.x) - 278.f); const float a = rc_ellipse(float3(x, p.y - 21.f, p.z), float3(7.5f, 9.f, 7.5f)); if (a < d) { d = a; id = 2 + int(n + 9.f) % 3; }
    return d;
}
static float3 en_teinte(float n) { return n < .5f ? float3(.09f, .40f, .15f) : n < 1.5f ? float3(.86f, .60f, .13f) : float3(.50f, .27f, .15f); }
static void matiere(float3 p, float3 n, int id, thread const RcCtx& c, thread RcMat& m) {
    const float3 bois = mix(float3(.30f, .185f, .085f), float3(.50f, .32f, .15f), rc_nuage(p * float3(.018f, .22f, .05f)));
    if (c.genre == 1) {
        p *= .875f; const float3 l = c.l * .875f; const int teinte = int(c.c) % 4;
        if (id == 1) {
            const float bord = min(l.x - abs(p.x), l.y - abs(p.y)), use = smoothstep(.60f, .68f, rc_nuage(p * .06f + 9.f * c.graine) + .15f * smoothstep(8.f, 0.f, bord));
            float3 k = en_teinte(float(teinte)); if (n.z < -.6f) k = mix(k, en_teinte(float((teinte + 1) % 3)) * 1.1f, smoothstep(1.f, 0.f, abs(bord - 11.f) - 2.2f));
            m.couleur = mix(k, bois, use * .85f); m.brillant = mix(.42f, .15f, use);
        } else if (id == 2) { const float r = length(p.xy); m.couleur = float3(.055f, .055f, .065f) * (1.f + .5f * sin(r * 1.1f)); m.brillant = .3f; m.couleur = mix(m.couleur, float3(1.f, .62f, .2f), .75f * c.a); m.lueur = 1.5f * c.a; }
        else if (id == 3) { m.couleur = mix(float3(.09f, .09f, .10f), float3(1.f, .66f, .22f), .8f * c.a); m.lueur = 1.6f * c.a; m.brillant = .7f; }
        else if (id == 4) { m.couleur = float3(.42f, .43f, .47f); m.metal = 1.f; m.brillant = .7f; }
        else { m.couleur = float3(.62f, .56f, .42f); m.metal = .9f; m.brillant = .62f; }
        if (c.b > .5f) m.couleur *= .55f + .6f * rc_nuage(p * .05f); // la suie
    } else if (c.genre == 2) {
        p *= .9f;
        if (id == 1) { m.couleur = mix(bois * 1.25f, float3(.86f, .60f, .14f), .55f * smoothstep(.45f, .6f, rc_nuage(p * .04f + 3.f))); m.couleur *= .75f + .25f * smoothstep(-.2f, .3f, sin(p.y * .55f + 3.f * rc_bruit(p * .05f))); m.brillant = .4f; }
        else if (id == 2) { const float s = fract(atan2(p.y, p.x + 1e-5f) * 1.4324f); m.couleur = mix(s < .33f ? float3(.10f, .38f, .15f) : s < .66f ? float3(.80f, .56f, .12f) : float3(.46f, .25f, .14f), float3(.16f, .10f, .05f), .35f + .35f * sin(length(p.xy) * .75f)); m.brillant = .2f; }
        else if (id == 3) { const float f = c.a; const float3 q = float3(abs(p.x) - 28.f, p.y + 15.f, 0.f); const float pu = smoothstep(3.6f, 2.4f, length(q.xy - .02f * c.boule.xy / max(1.f, length(c.boule.xy) * .01f))); m.couleur = mix(mix(float3(.16f, .12f, .07f), float3(1.f, .70f, .20f), f), float3(.02f), pu); m.lueur = 1.7f * f * (1.f - pu); m.brillant = .9f; }
        else if (id == 4) { m.couleur = float3(.07f, .05f, .05f); m.brillant = .75f; }
        else { const float r = length(p.xy - float2(0, 36)); m.couleur = mix(float3(.06f, .06f, .07f) * (1.f + .5f * sin(r * 1.1f)), float3(1.f, .62f, .2f), .8f * c.b); m.lueur = 1.6f * c.b; m.brillant = .4f; }
    } else if (c.genre == 3) { m.couleur = id == 1 ? float3(1.f, .70f, .22f) : float3(.55f, .95f, .35f); m.lueur = .75f; m.peau = .5f; m.brillant = .4f; }
    else if (c.genre == 4) { const float b = rc_nuage(p * .09f + float3(0, 0, c.calme ? 0.f : .15f * c.temps)); m.couleur = mix(float3(.055f, .05f, .05f), float3(1.f, .60f, .18f), smoothstep(.58f, .72f, b)); m.lueur = 1.1f * smoothstep(.58f, .72f, b); m.brillant = .15f; }
    else if (id == 1) { m.couleur = float3(.05f); m.brillant = .3f; }
    else { m.couleur = id == 2 ? float3(1.f, .70f, .28f) : id == 3 ? float3(.45f, .95f, .38f) : float3(1.f, .84f, .26f); m.lueur = 1.5f; }
}
