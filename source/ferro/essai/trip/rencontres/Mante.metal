// La mante. Tete : a elle opère, c et d regard. Patte : a ouverte, b de quel côté. Solide : une forme qui se retourne. Thorax, Ailes : décor.
#define RC_FREIN .85f
static float ma_solide(float3 p, float R, float t) { p.xz = rc_tour(p.xz, 1.7f * t); p.xy = rc_tour(p.xy, 1.1f * t); const float3 a = abs(p); const float o = (a.x + a.y + a.z - R) * .577f, b = max(a.x, max(a.y, a.z)) - .56f * R; return max(mix(o, b, .5f + .5f * sin(2.3f * t)), -(length(p) - .42f * R)); }
static float carte(float3 p, thread const RcCtx& c, thread int& id) {
    const float3 q = float3(abs(p.x), p.yz); const float t = c.temps;
    if (c.genre == 3) { id = 6; return ma_solide(p, 37.f, c.age) * .8f; }
    if (c.genre == 2) { // une patte ravisseuse, repliée comme en prière
        float3 u = p; u.x *= c.b; const float3 A = float3(20, 108, 12), B = float3(26, -84, 2), C = float3(-12, 58, -14); id = 1;
        float3 w = u; w.z *= 1.5f; float d = rc_cone(w, A, B, 17.f, 12.f); const float y1 = clamp(round((u.y + 0.f) / 15.f), -5.f, 5.f) * 15.f; d = rc_unir(d, rc_cone(u, float3(14, y1, 2), float3(-7, y1 - 6.f, -4), 5.f, .8f), 4.f);
        float e = rc_cone(w, B, C, 13.f, 4.f); const float y2 = clamp(round((u.y + 16.f) / 12.f), -4.f, 4.f) * 12.f - 16.f, k = saturate((y2 + 84.f) / 142.f), x2 = mix(26.f, -12.f, k); e = rc_unir(e, rc_cone(u, float3(x2, y2, -6), float3(x2 + 17.f, y2 + 5.f, -9), 4.f, .7f), 3.f); d = rc_unir(d, e, 7.f);
        const float g = rc_cone(u, C, float3(-20, 82, -20), 4.5f, .8f); if (g < d) { d = g; id = 5; } const float j = rc_sphere(u - B - float3(0, -2, 0), 15.f); if (j < d) { d = j; id = 2; } return d * .82f;
    }
    if (c.genre == 4) { // le corselet, la collerette, l'abdomen
        float d = rc_cone(p, float3(0, -104, 0), float3(0, 10, 0), 17.f, 40.f); d = rc_unir(d, rc_ellipse(p - float3(0, 70, 8), float3(58, 78, 50)), 20.f); d -= 2.4f * abs(sin(p.y * .13f)) * smoothstep(10.f, 40.f, p.y); id = 2;
        const float a = rc_ellipse(q - float3(34, -62, -4), float3(44, 24, 12)); d = rc_unir(d, a, 9.f); const float e = rc_unir(rc_cone(q, float3(40, -24, -8), float3(84, 26, -30), 12.f, 9.f), rc_cone(q, float3(84, 26, -30), float3(74, -40, -58), 9.f, 6.f), 8.f); if (e < d) { d = e; id = 1; } return d * .88f;
    }
    if (c.genre == 5) { // quatre ailes de dentelle
        float d = 1e4f; id = 7; for (int k = 0; k < 2; ++k) { float3 u = q - float3(8, k ? 34.f : -20.f, 6.f * float(k)); u.xy = rc_tour(u.xy, (k ? -.36f : .42f) + .035f * sin(7.f * t + 2.f * float(k))); const float L = k ? 250.f : 300.f, x = u.x / L, h = (k ? 62.f : 58.f) * sqrt(max(0.f, x * (1.f - x))) * 2.f * (.62f + .5f * x);
            const float bord = max(abs(u.y) - h, max(-u.x, u.x - L)); const float2 v = float2(u.x * .042f, u.y * .055f + .25f * sin(u.x * .02f)); const float2 f = abs(fract(v + float2(.5f * floor(v.y), 0)) - .5f); const float cel = min(.5f - f.x, .5f - f.y) * 17.f, ner = min(cel, min(abs(u.y) * .9f + .5f, abs(bord) * .8f));
            d = min(d, max(max(bord, abs(u.z) - 1.6f), ner - 2.3f) * .55f); } return d;
    }
    // La tête : un triangle, deux yeux immenses, des mandibules, des antennes.
    float d = rc_ellipse(p - float3(0, -8, 6), float3(66, 32, 34)); d = rc_unir(d, rc_cone(p, float3(0, -4, 0), float3(0, 54, -16), 33.f, 13.f), 18.f); d = rc_unir(d, rc_ellipse(p - float3(0, -34, -12), float3(20, 12, 16)), 9.f); id = 2;
    const float3 e = q - float3(66, -16, -12); float3 r = e; r.xy = rc_tour(r.xy, .42f); const float o = rc_ellipse(r, float3(29, 43, 31)); if (o < d) { d = o; id = 3; }
    const float oc = rc_sphere(float3(q.x - 9.f, p.y + 41.f, p.z + 25.f), 4.5f); if (oc < d) { d = oc; id = 4; }
    const float mv = 3.f * sin(2.2f * t) * (c.calme ? 0.f : 1.f) + 7.f * c.a, md = rc_unir(rc_cone(q, float3(10, 52, -18), float3(17 + mv, 72, -26), 7.f, 4.f), rc_cone(q, float3(17 + mv, 72, -26), float3(4 + .4f * mv, 84, -30), 4.f, 1.f), 4.f); if (md < d) { d = md; id = 5; }
    const float s1 = 8.f * sin(1.1f * t); const float3 a0 = float3(15, -38, -10), a1 = float3(58, -104, -18), a2 = float3(128 + s1, -134 + .5f * s1, -34); const float an = rc_unir(rc_cone(q, a0, a1, 3.6f, 2.2f), rc_cone(q, a1, a2, 2.2f, 1.1f), 3.f); if (an < d) { d = an; id = 5; }
    const float3 g = p - float3(0, 100, -56); if (c.a > .05f) { const float s = ma_solide(g, 30.f * c.a, c.temps); if (s < d) { d = s; id = 6; } }
    return d * .86f;
}
static float ma_grave(float2 u) { float f = 1.f; u = abs(u); for (int i = 0; i < 4; ++i) { u = abs(u) / clamp(dot(u, u), .25f, 1.f) - float2(.72f, .58f); f = min(f, abs(u.x)); } return smoothstep(.10f, .03f, f); } // des gravures fractales
static void matiere(float3 p, float3 n, int id, thread const RcCtx& c, thread RcMat& m) {
    const float3 jade = float3(.10f, .50f, .34f), or_ = float3(1.f, .74f, .28f);
    if (id == 1 || id == 2) { const float g = ma_grave(float2(abs(p.x), p.y) * .021f + (id == 1 ? .3f : 0.f)); m.couleur = mix(mix(jade, float3(.34f, .70f, .30f), id == 1 ? .55f : .2f + .3f * n.x) * (.75f + .4f * rc_bruit(p * .08f)), or_, g); m.metal = .9f * g; m.brillant = .8f; m.peau = .2f; m.lueur = .06f + .35f * g * c.a; }
    else if (id == 3) { // les facettes : des hexagones, un reflet qui passe du vert au violet
        const float2 u = float2(atan2(n.x, -n.z + 1e-4f), asin(clamp(n.y, -1.f, 1.f))) * 13.f; const float2 a = fract(u * float2(1.f, .577f)) - .5f, b = fract(u * float2(1.f, .577f) + .5f) - .5f; const float l = min(length(a * float2(1.f, 1.732f)), length(b * float2(1.f, 1.732f))); const float v = saturate(.5f + .5f * n.y + .35f * n.x);
        m.couleur = mix(mix(float3(.12f, .78f, .42f), float3(.46f, .20f, .82f), v), float3(.03f, .05f, .06f), .75f * smoothstep(.38f, .52f, l)); const float pu = smoothstep(.40f, .24f, length(n.xy - float2(.45f * c.c + .1f * sign(p.x), .45f * c.d))); m.couleur *= 1.f - .85f * pu; m.brillant = .98f; m.lueur = .22f + .8f * c.a; }
    else if (id == 4) { m.couleur = float3(1.f, .84f, .40f); m.lueur = 1.f; m.brillant = .9f; }
    else if (id == 5) { m.couleur = float3(.80f, .56f, .22f); m.metal = .6f; m.brillant = .7f; }
    else if (id == 6) { m.couleur = mix(rc_arc(.4f * n.x + .35f * n.y + .4f * (c.genre == 3 ? c.age : c.temps)), float3(1.f), .15f); m.lueur = 1.1f; m.brillant = .97f; }
    else { m.couleur = mix(rc_arc(.0021f * length(p.xy) + .3f), float3(.75f, .95f, .80f), .45f); m.lueur = .38f; m.brillant = .8f; m.peau = .8f; }
}
