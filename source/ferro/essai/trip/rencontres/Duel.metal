// La Chose. Ombre : a elle lève la main, c et d regard. Porte : a fêlures (1 : fendue, 2 : plus de carreau). Lambeau : un morceau de goudron.
#define RC_FREIN .82f
static float du_main(float3 p, float3 o, float ouvre) { p -= o; float d = rc_ellipse(p, float3(9, 13, 6)); for (int i = 0; i < 4; ++i) { const float a = (float(i) - 1.5f) * .24f * (1.f + ouvre), L = 34.f - 4.f * abs(float(i) - 1.3f); const float3 b = float3(sin(a) * L, -cos(a) * L, -4), e = b + float3(sin(a) * 9.f, -10.f, -11); d = rc_unir(d, min(rc_cone(p, float3(4.f * (float(i) - 1.5f), -6, 0), b, 3.2f, 2.4f), rc_cone(p, b, e, 2.4f, .9f)), 2.5f); } return d; }
static float du_visage(float3 p, float3 o, float R) { p = (p - o) / R; return (length(p * float3(1.25f, 1.f, 1.5f)) - 1.f + .20f * exp(-9.f * dot(p.xy - float2(.28f, -.15f), p.xy - float2(.28f, -.15f)) * 3.f) + .20f * exp(-27.f * dot(p.xy - float2(-.28f, -.15f), p.xy - float2(-.28f, -.15f))) + .24f * exp(-14.f * dot((p.xy - float2(0, .42f)) * float2(1.2f, .7f), (p.xy - float2(0, .42f)) * float2(1.2f, .7f)))) * R * .7f; } // un visage qui affleure, bouche ouverte
static float du_ombre(float3 p, thread const RcCtx& c, thread int& id) {
    const float plie = c.calme ? 0.f : exp(-2.6f * c.choc), t = c.temps; p.x -= 5.f * sin(p.y * .012f + .8f * t); p.z += plie * 46.f * smoothstep(60.f, -190.f, p.y); p.y -= plie * 20.f * smoothstep(60.f, -190.f, p.y);
    const float3 q = float3(abs(p.x), p.yz); const float A = c.a;
    float d = rc_cone(p, float3(0, -112, 0), float3(0, 12, 6), 34.f, 19.f); d = rc_unir(d, rc_cone(p, float3(0, 12, 6), float3(0, 62, 2), 19.f, 25.f), 14.f); d = rc_unir(d, rc_capsule(q, float3(6, -116, 0), float3(46, -106, 2), 13.f), 16.f);
    d = rc_unir(d, rc_cone(p, float3(0, -118, 0), float3(0, -152, -10), 11.f, 9.f), 9.f); d = rc_unir(d, rc_ellipse(p - float3(0, -178, -16), float3(23, 35, 26)), 8.f);
    d = rc_unir(d, min(rc_cone(q, float3(15, 60, 2), float3(25, 132, -8), 15.f, 9.f), rc_cone(q, float3(25, 132, -8), float3(27, 204, 6), 9.f, 6.f)), 9.f); d = rc_unir(d, rc_ellipse(q - float3(29, 206, -10), float3(9, 5, 20)), 6.f);
    const float3 eg = float3(-54, -104, 0), cg = float3(-116, -20, -26), mg = float3(-88, 30, -92), ed = float3(54, -104, 0), cd = mix(float3(118, -24, -26), float3(112, -120, -40), A), md = mix(float3(92, 34, -88), float3(98, -178, -78), A);
    d = rc_unir(d, min(rc_cone(p, eg, cg, 12.f, 8.f), rc_cone(p, cg, mg, 8.f, 5.f)), 9.f); d = rc_unir(d, min(rc_cone(p, ed, cd, 12.f, 8.f), rc_cone(p, cd, md, 8.f, 5.f)), 9.f);
    d = rc_unir(d, min(du_main(p, mg, .2f), du_main(p, md, A)), 5.f);
    if (d < 26.f) { d = rc_unir(d, min(du_visage(p, float3(-9, -78, -24), 17.f), min(du_visage(p, float3(10, -34, -20), 14.f), du_visage(p, float3(3, 36, -17), 15.f))), 7.f); const float an = atan2(p.x, p.z + 1e-4f); d -= 2.6f * smoothstep(.2f, 1.f, sin(an * 5.f + 1.5f * sin(p.y * .03f))) * (.5f + .5f * sin(p.y * .06f - 1.1f * t + 3.f * sin(an * 2.f))); } id = 1; // le goudron coule
    const float o = rc_ellipse(q - float3(9.5f, -182, -39), float3(4.2f, 3.2f, 4)); if (o < d) { d = o; id = 2; } const float b = rc_ellipse(p - float3(0, -160 , -39), float3(12.f, 1.5f + 5.f * A, 6)); if (-b > d) { d = -b; id = 3; }
    return d * .82f;
}
static float carte(float3 p, thread const RcCtx& c, thread int& id) {
    if (c.genre == 1) return du_ombre(p, c, id);
    if (c.genre == 3) { id = 1; float3 q = p; q.xy = rc_tour(q.xy, 2.f * c.age); q.xz = rc_tour(q.xz, 1.6f * c.age); return (rc_ellipse(q, float3(37, 25, 15)) + 11.f * rc_nuage(q * .07f + 2.f * c.age) - 5.f) * .6f; }
    const float3 a = abs(p); float d = min(rc_boite(float3(a.x - 86.f, p.y, p.z), float3(9, 95, 7), 2.f), rc_boite(float3(p.x, a.y - 86.f, p.z), float3(95, 9, 7), 2.f)); id = 4; const float mo = min(rc_boite(p, float3(3.2f, 80, 4), 1.f), rc_boite(p, float3(80, 3.2f, 4), 1.f)); d = min(d, mo) - .5f * rc_bruit(p * .2f);
    const float po = min(rc_sphere(p - float3(72, 14, -13), 5.5f), rc_cylindreZ(p - float3(72, 14, -7), 8.f, 1.5f, .5f)); if (po < d) { d = po; id = 6; }
    if (c.a < 1.5f) { const float v = rc_boite(p - float3(0, 0, 1), float3(80, 80, 1.2f), .4f); if (v < d) { d = v; id = 5; } }
    else { const float e = atan2(p.y, p.x + 1e-5f), r = max(a.x, a.y), sc = 80.f - 26.f * abs(fract(e * 2.6f) - .5f) * (.6f + rc_hash(floor(e * 2.6f))) * 1.6f; const float v = max(rc_boite(p - float3(0, 0, 1), float3(80, 80, 1.2f), .4f), (sc - r) * .7f); if (v < d) { d = v; id = 5; } } // des éclats restent au cadre
    return d * .9f;
}
static void matiere(float3 p, float3 n, int id, thread const RcCtx& c, thread RcMat& m) {
    if (id == 1) { const float g = rc_nuage(p * .05f + float3(0, -.3f * c.temps, 0)); m.couleur = mix(float3(.010f, .010f, .014f), float3(.055f, .055f, .075f), g); m.brillant = .93f; }
    else if (id == 2) { const float v = 1.f - .95f * exp(-2.2f * c.choc); m.couleur = float3(.86f, .92f, .80f); m.lueur = 1.6f * v; m.brillant = .9f; }
    else if (id == 3) { m.couleur = float3(.62f, .66f, .58f) * step(.35f, fract(p.x * .33f)); m.lueur = .5f; }
    else if (id == 4) { const float b = rc_nuage(p * float3(.05f, .02f, .05f) + 4.f), e = smoothstep(.46f, .52f, b); m.couleur = mix(float3(.70f, .74f, .66f), mix(float3(.24f, .16f, .09f), float3(.40f, .27f, .15f), rc_bruit(p * float3(.5f, .05f, .5f))), e) * (.7f + .4f * rc_bruit(p * .2f)); m.brillant = .22f; } // la peinture s'écaille
    else if (id == 5) { const float s = rc_nuage(float3(p.xy * .028f, 3.f)), bord = smoothstep(46.f, 82.f, max(abs(p.x), abs(p.y))); m.couleur = mix(float3(.20f, .30f, .30f), float3(.40f, .38f, .28f), saturate(.25f + s * .7f + .45f * bord)) * .75f; m.brillant = .95f; m.lueur = .10f;
        if (c.a > .5f) { const float2 e = p.xy - float2(18, -22); const float an = atan2(e.y, e.x + 1e-5f) * 2.2f, r = length(e); const float l = min(abs(fract(an + .18f * sin(r * .09f)) - .5f) * r * .9f, abs(fract(r * .035f + .3f * rc_hash(floor(an + .5f))) - .5f) * 30.f + 6.f * step(.5f, rc_hash(floor(an + .5f) + 3.f))); m.couleur = mix(float3(.92f, .97f, .95f), m.couleur, smoothstep(.7f, 1.7f, l)); m.lueur += .5f * (1.f - smoothstep(.7f, 1.7f, l)); } }
    else { m.couleur = float3(.66f, .48f, .24f); m.metal = 1.f; m.brillant = .7f; }
}
