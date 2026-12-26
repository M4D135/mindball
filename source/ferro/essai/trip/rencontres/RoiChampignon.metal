// Le roi champignon. Roi : a il va cracher, b taille, c et d regard. Cour : a hauteur du saut, b quel visage. Vesse : une grosse vesse-de-loup.
#define RC_FREIN .85f
static float ro_verrues(float3 p, float3 r, float pas, float taille) { // des écailles posées sur un chapeau
    const float an = atan2(p.x, p.z + 1e-4f), h = acos(clamp(-p.y / max(length(p / r) * r.y, 1.f), -1.f, 1.f)), rang = round(h * pas), nb = max(1.f, round(2.6f * pas * sin(rang / pas))); const float f = an / 6.2831853f * nb + .5f * rang, i = round(f);
    const float2 u = float2((f - i) / nb * 6.2831853f * sin(rang / pas) * r.x, (h - rang / pas) * .5f * (r.x + r.y)) + 5.f * (rc_hash(i + 17.f * rang) - .5f); return length(u) - taille * (.6f + .5f * rc_hash(i * 3.1f + rang));
}
static float ro_chapeau(float3 p, float3 r, float fond, thread int& id, int dessus, int dessous) {
    float d = rc_ellipse(p, r); id = dessus; const float c = max(p.y - fond, -rc_ellipse(p - float3(0, fond + .16f * r.y, 0), float3(.93f * r.x, .34f * r.y, .93f * r.z))) ; if (c > d) { d = c; id = p.y > fond - 1.f ? dessous : dessous; } return d;
}
static float ro_roi(float3 p, thread const RcCtx& c, thread int& id) {
    const float3 q = float3(abs(p.x), p.yz); const float t = c.temps, G = c.a;
    float d = rc_cone(p, float3(0, -24, 0), float3(0, 112, 0), 66.f, 78.f); d = rc_unir(d, rc_ellipse(p - float3(0, 134, 0), float3(98, 34, 88)), 18.f); id = 1; // le pied ventru
    d = rc_unir(d, rc_ellipse(p - float3(0, 46, -70), float3(50, 44, 26)), 18.f);
    d += 1.7f * sin(atan2(p.x, p.z + 1e-4f) * 19.f + 1.4f * sin(p.y * .05f)) * smoothstep(40.f, 110.f, p.y);
    const float nez = rc_unir(rc_ellipse(p - float3(0, 40, -106), float3(19, 25, 18)), rc_sphere(p - float3(9, 30, -121), 6.f), 4.f); d = rc_unir(d, nez, 6.f);
    const float bou = rc_ellipse(p - float3(0, 82, -98), float3(24, 2.f + 19.f * G, 22)); if (-bou > d) { d = -bou; id = 9; }
    const float o = rc_sphere(q - float3(29, 14, -86), 12.5f); if (o < d) { d = o; id = 2; }
    const float s = (rc_capsule(q, float3(12, 3, -98), float3(50, -6 - 9.f * G, -80), 9.f) + 5.f * rc_bruit(p * .19f) - 2.5f) * .75f; if (s < d) { d = s; id = 3; }          // les sourcils de mousse
    const float bz = -96.f + .12f * (p.y - 90.f), larg = mix(46.f, 13.f, saturate((p.y - 84.f) / 80.f)); const float ba = (max(rc_boite(p - float3(0, 122, bz), float3(larg, 38, 13), 11.f), 4.f - bou * .6f) + 9.f * rc_bruit(float3(p.x * .17f, p.y * .045f, p.z * .2f)) - 4.f) * .62f; if (ba < d) { d = ba; id = 4; } // la barbe de lichen
    // Le chapeau, ses verrues, la couronne de branches et ses lucioles.
    const float g = 1.f + .09f * G; float3 h = p - float3(0, -30, 4); h.xy = rc_tour(h.xy, .05f * sin(1.3f * t)); int ih; float ch = ro_chapeau(h, float3(152, 116, 138) * g, 8.f, ih, 5, 6);
    if (ih == 5 && ch < 9.f) { const float v = ro_verrues(h, float3(152, 116, 138) * g, 4.4f, 12.f); ch -= 5.f * smoothstep(3.f, -4.f, v); if (v < 0.f) ih = 7; } ch *= .85f; if (ch < d) { d = ch; id = ih; }
    const float3 k = h - float3(0, -84.f * g, 0); const float an = atan2(k.x, k.z + 1e-4f); float cr = length(float2(length(k.xz) - 84.f, k.y + 4.f * sin(an * 5.f))) - 6.f - 1.6f * sin(an * 17.f + k.y * .5f);
    const float n = round(an / .8975979f); float3 w = k; w.xz = rc_tour(w.zx, n * .8975979f).yx; const float pen = 8.f * (rc_hash(n + 5.f) - .5f); cr = min(cr, rc_unir(rc_cone(w, float3(0, 0, 84), float3(pen, -40, 97), 6.f, 3.f), rc_cone(w, float3(pen * .5f, -22, 91), float3(pen + 15.f, -45, 100), 3.6f, 1.6f), 4.f)); if (cr * .8f < d) { d = cr * .8f; id = 8; }
    const float lu = rc_sphere(w - float3(pen, -47, 98), 6.f); if (lu < d) { d = lu; id = 10; }
    return d;
}
static float carte(float3 p, thread const RcCtx& c, thread int& id) {
    if (c.genre == 1) { const float s = c.l.y / 168.f; return ro_roi(p / s, c, id) * s * .92f; }
    if (c.genre == 3) { id = 11; return (rc_sphere(p, 42.f) + 3.5f * rc_bruit(p * .16f + c.graine * 9.f) - 1.2f - 3.f * max(0.f, sin(p.x * .4f) * sin(p.y * .4f) * sin(p.z * .4f))) * .8f; }
    const float3 e = float3(1.f - .12f * (1.f - c.a), 1.f, 1.f), q0 = p * e, q = float3(abs(q0.x), q0.yz); float d = rc_unir(rc_cone(q0, float3(0, -4, 0), float3(0, 32, 0), 19.f, 24.f), rc_ellipse(q - float3(11, 42, -5), float3(10, 6, 15)), 5.f); id = 1;
    const float o = rc_sphere(q - float3(8.5f, 6, -17), 5.2f); if (o < d) { d = o; id = 2; } const float ne = rc_sphere(q0 - float3(0, 14, -23), 3.5f + c.b); d = rc_unir(d, ne, 2.5f);
    int ih; const float3 h = q0 - float3(0, -8, 0); float ch = ro_chapeau(h, c.b < .5f ? float3(43, 36, 43) : c.b < 1.5f ? float3(36, 44, 36) : c.b < 2.5f ? float3(45, 27, 45) : float3(39, 38, 39), 3.f, ih, 5, 6); if (ih == 5 && ro_verrues(h, float3(42, 36, 42), 2.7f, 6.5f) < 0.f) ih = 7; if (ch < d) { d = ch; id = ih; } return d * .85f;
}
static void matiere(float3 p, float3 n, int id, thread const RcCtx& c, thread RcMat& m) {
    if (c.genre == 1) p /= c.l.y / 168.f;
    const float g = rc_nuage(p * .06f);
    if (id == 1) { m.couleur = float3(.90f, .82f, .66f) * (.68f + .45f * g); m.couleur = mix(m.couleur, float3(.92f, .58f, .42f), .45f * smoothstep(24.f, 8.f, length(float2(abs(p.x) - 40.f, p.y - 40.f))) * (c.genre == 1 ? 1.f : 0.f)); if (c.genre == 1) m.couleur = mix(m.couleur, float3(.22f, .40f, .12f), smoothstep(118.f, 158.f, p.y + 40.f * (g - .5f))); m.peau = .6f; m.brillant = .25f; }
    else if (id == 2) { const float2 e = c.genre == 1 ? float2(abs(p.x) - 29.f, p.y - 14.f) - float2(4.f * c.c * sign(p.x), 3.f * c.d) : float2(abs(p.x) - 8.5f, p.y - 6.f); const float r = length(e) * (c.genre == 1 ? 1.f : 2.2f); m.couleur = mix(float3(.97f, .95f, .86f), float3(.03f, .02f, .02f), smoothstep(7.2f, 5.8f, r)); m.couleur = mix(m.couleur, float3(1.f), smoothstep(2.6f, 1.6f, length(e * (c.genre == 1 ? 1.f : 2.2f) + 2.4f))); m.brillant = .95f; }
    else if (id == 3) { m.couleur = float3(.24f, .44f, .12f) * (.5f + .9f * rc_bruit(p * .5f)); m.brillant = .1f; m.peau = .3f; }
    else if (id == 4) { m.couleur = float3(.60f, .72f, .55f) * (.55f + .7f * rc_bruit(float3(p.x * .4f, p.y * .07f, p.z * .4f))); m.brillant = .1f; m.peau = .45f; }
    else if (id == 5) { const float3 k = c.genre == 1 ? mix(float3(.62f, .36f, .16f), float3(.82f, .52f, .20f), g) : c.b < .5f ? float3(.86f, .50f, .24f) : c.b < 1.5f ? float3(.30f, .44f, .78f) : c.b < 2.5f ? float3(.62f, .34f, .72f) : float3(.24f, .62f, .46f); m.couleur = k * (.7f + .5f * rc_bruit(p * .12f)); m.brillant = .62f; m.peau = .3f; m.lueur = .05f; }
    else if (id == 6) { const float an = atan2(p.x, p.z + 1e-4f); m.couleur = float3(.86f, .72f, .50f) * (.45f + .55f * smoothstep(-.4f, .6f, sin(an * (c.genre == 1 ? 74.f : 34.f)))); m.peau = .5f; m.brillant = .1f; m.lueur = .06f; }
    else if (id == 7) { m.couleur = float3(.97f, .92f, .78f) * (.8f + .3f * g); m.brillant = .3f; m.peau = .4f; }
    else if (id == 8) { m.couleur = float3(.34f, .23f, .13f) * (.5f + .9f * rc_bruit(p * float3(.5f, .1f, .5f))); m.brillant = .2f; }
    else if (id == 9) { m.couleur = float3(.12f, .06f, .07f); m.brillant = .4f; }
    else if (id == 10) { m.couleur = float3(.86f, 1.f, .42f); m.lueur = 1.5f + (c.calme ? 0.f : .7f * sin(1.6f * c.temps + p.x)); }
    else { m.couleur = float3(.88f, .80f, .64f) * (.62f + .5f * g); const float t = length(p.xy - float2(6, 4)); if (p.z < 0.f) m.couleur = mix(float3(.30f, .20f, .12f), m.couleur, smoothstep(5.f, 9.f, t)); m.peau = .5f; m.brillant = .2f; m.lueur = .12f; }
}
