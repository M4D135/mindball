// L'œil kaléidoscope. Oeil : a paupières fermées, b il va pleurer, c et d regard. Petale : un cristal, c sa teinte. Larme : une goutte de lumière.
#define RC_FREIN .85f
static float3 pr_axe(thread const RcCtx& c) { return normalize(float3(.42f * c.c, .36f * c.d, -1.f)); }
static float carte(float3 p, thread const RcCtx& c, thread int& id) {
    if (c.genre == 2) { id = 5; const float3 a = abs(p); return max(dot(a, float3(.80f, .42f, .42f)) - 31.f, max(a.x * .94f + a.z * .34f - 30.f, a.z - 15.f)) * .9f; }
    if (c.genre == 3) { id = 6; const float3 q = p + float3(0, 0, -6); return rc_unir(rc_sphere(p, 25.f), rc_cone(q, float3(0, 0, 0), float3(0, 0, 46), 20.f, 1.5f), 12.f) * .9f; }
    const float3 dir = pr_axe(c); float d = rc_unir(rc_sphere(p, 122.f), rc_sphere(p - dir * 58.f, 73.f), 12.f); id = 1;
    // La fleur de verre, derrière : deux rangs de pétales.
    for (int k = 0; k < 2; ++k) { const float pa = 6.2831853f / 11.f, dec = .5f * float(k), s = round(atan2(p.y, p.x + 1e-5f) / pa + dec) - dec; float3 u = p; u.xy = rc_tour(u.xy, -s * pa); u -= float3(154.f - 12.f * float(k), 0, 52.f - 34.f * float(k)); u.z += .0042f * u.x * u.x; const float f = (rc_ellipse(u, float3(58, 33, 9)) - 1.6f * cos(u.y * .32f)) * .78f; if (f < d) { d = f; id = 4; } }
    // Les paupières : deux pétales qui se referment, bordés de cils de cristal.
    const float H = max(-3.f, 98.f * (1.f - c.a) - 3.f) * sqrt(max(.02f, 1.f - p.x * p.x / 19000.f)); const float l = max(max(abs(length(p) - 133.f) - 5.f, H - abs(p.y)), p.z - 34.f) * .85f; if (l < d) { d = l; id = 2; }
    const float cx = clamp(round(p.x / 25.f), -4.f, 4.f) * 25.f, Hc = max(-3.f, 98.f * (1.f - c.a) - 3.f) * sqrt(max(.02f, 1.f - cx * cx / 19000.f)), cz = -sqrt(max(400.f, 135.f * 135.f - cx * cx - Hc * Hc)); const float3 q = float3(p.x, abs(p.y), p.z);
    const float ci = rc_cone(q, float3(cx, Hc, cz), float3(cx * 1.28f, Hc + 24.f + (c.a > .5f ? 6.f : 0.f), cz - 30.f), 4.6f, .8f) * .8f; if (ci < d) { d = ci; id = 3; }
    return d;
}
static float3 pr_kaleido(float2 u, float t) { float3 s = 0.f; for (int i = 0; i < 4; ++i) { u = abs(u) / clamp(dot(u, u), .30f, 1.1f) - float2(.78f + .06f * sin(t), .52f + .07f * cos(.8f * t)); s += rc_arc(.21f * float(i) + .35f * length(u) + .10f * t) * exp(-1.9f * abs(u.x + u.y * .4f)); } return s; }
static void matiere(float3 p, float3 n, int id, thread const RcCtx& c, thread RcMat& m) {
    const float3 iris = rc_arc(.0035f * p.x + .004f * p.y + .35f * n.x + .25f * n.y + .05f * c.temps);
    if (id == 1) {
        const float3 dir = pr_axe(c), dr = normalize(cross(dir, float3(0, 1, 0))), ha = cross(dr, dir), v = normalize(p); const float ro = acos(clamp(dot(v, dir), -1.f, 1.f)), fi = atan2(dot(v, ha), dot(v, dr) + 1e-5f) + 2.4f * c.b * c.b + .06f * c.temps;
        const float pu = .17f + .06f * c.b, bord = .60f; const float vein = smoothstep(.022f, .004f, abs(rc_nuage(p * .036f) - .47f)) * smoothstep(bord, bord + .4f, ro);
        m.couleur = mix(float3(.93f, .92f, .95f) + .08f * iris, float3(.98f, .72f, .28f), vein); m.metal = .8f * vein; m.brillant = .85f; m.peau = .4f;
        if (ro < bord + .03f) { // douze secteurs en miroir
            const float a = abs(fract(fi * 12.f / 6.2831853f) - .5f) * 6.2831853f / 12.f; const float3 k = pr_kaleido(float2(cos(a), sin(a)) * (ro - pu * .5f) * 5.2f + float2(.12f, 0), .22f * c.temps + 1.5f * c.b); m.couleur = mix(pow(clamp(k * .40f, 0.f, 1.f), 1.7f) * 1.25f, float3(.10f, .06f, .26f), smoothstep(bord - .07f, bord, ro)); m.couleur = mix(m.couleur, float3(.98f, .80f, .36f), smoothstep(.018f, .004f, abs(ro - pu - .02f))); m.lueur = .55f + .9f * c.b; m.brillant = .97f; m.metal = 0; m.peau = 0;
            m.couleur = mix(m.couleur, float3(.93f, .92f, .95f), smoothstep(bord, bord + .03f, ro));
            if (ro < pu) { const float2 e = float2(cos(fi), sin(fi)) * ro * 60.f; const float2 g = floor(e), f = fract(e) - .5f; const float h = rc_hash2(g + 31.f); m.couleur = float3(.012f, .010f, .05f) + (h > .72f ? smoothstep(.26f, .0f, length(f)) * (.6f + rc_arc(h * 7.f)) : float3(0)) + float3(.22f, .10f, .42f) * smoothstep(pu, 0.f, ro) * (.3f + .5f * c.b); m.lueur = 1.f; }
        }
    } else if (id == 2) { const float e = sin(length(p.xy) * .32f) * .5f + .5f; m.couleur = mix(float3(.42f, .26f, .72f), iris, .55f) * (.62f + .5f * e); m.brillant = .75f; m.peau = .4f; m.lueur = .10f; const float H = 98.f * (1.f - c.a) - 3.f; m.couleur = mix(float3(1.f, .78f, .34f), m.couleur, smoothstep(1.f, 6.f, abs(p.y) - H * sqrt(max(.02f, 1.f - p.x * p.x / 19000.f)))); }
    else if (id == 3) { m.couleur = float3(.80f, .93f, 1.f); m.brillant = .97f; m.lueur = .35f; }
    else if (id == 4) { const float r = length(p.xy); m.couleur = mix(iris, float3(.12f, .20f, .55f), smoothstep(205.f, 120.f, r)) * (.7f + .4f * sin(atan2(p.y, p.x + 1e-5f) * 66.f)); m.brillant = .95f; m.peau = .7f; m.lueur = .22f; }
    else if (id == 5) { m.couleur = mix(rc_arc(c.c + .3f * n.x), float3(.85f, .93f, 1.f), .30f); m.brillant = .98f; m.lueur = .30f; m.peau = .6f; }
    else { m.couleur = mix(rc_arc(.02f * p.z + .5f * n.y + .8f * c.age), float3(1.f), .25f); m.brillant = .97f; m.lueur = .75f; m.peau = .5f; }
}
