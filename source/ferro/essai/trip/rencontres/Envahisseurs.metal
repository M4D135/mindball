// Ils descendent. Bete : a le pas (0 ou 1), b sorte (0 méduse-lampion, 1 scarabée à clé, 2 œil ailé). Goutte. Mere : la soucoupe du fond.
#define RC_DECOR
static float ev_carte(float3 p, thread const RcCtx& c, thread int& id);
static float carte(float3 p, thread const RcCtx& c, thread int& id) { return c.genre == 1 ? 1.2f * ev_carte(p / 1.2f, c, id) : ev_carte(p, c, id); }
static float ev_carte(float3 p, thread const RcCtx& c, thread int& id) {
    const float a = c.a * 2.f - 1.f; const float3 q = float3(abs(p.x), p.yz);
    if (c.genre == 2) { p.xy = rc_tour(p.xy, 5.f * c.age); const float an = atan2(p.y, p.x + 1e-4f); id = 6; return min(length(float2(length(p.xy) - 15.f, p.z)) - 6.f - 2.4f * sin(3.f * an + 9.f * c.age), rc_sphere(p, 9.f)) * .8f; }
    if (c.genre == 3) { float d = rc_ellipse(p - float3(0, 4, 0), float3(72, 12, 38)); d = rc_unir(d, rc_toreY(p - float3(0, 4, 0), 54.f * 1.f, 6.f) , 4.f); id = 1; const float v = max(rc_ellipse(p - float3(0, -2, 0), float3(33, 28, 27)), p.y + 2.f); if (v < d) { d = v; id = 7; } float3 h = p; const float an = atan2(h.z, h.x + 1e-4f); const float k = 6.2831853f / 9.f; const float w = (fract(an / k + .5f) - .5f) * k; const float R = length(h.xz * float2(1.f, 1.85f)); const float l = rc_sphere(float3(R * cos(w) - 60.f, h.y - 9.f, R * sin(w)), 6.f) * .6f; if (l < d) { d = l; id = 8; } const float an2 = rc_unir(rc_capsule(p, float3(0, -28, 0), float3(4.f * sin(5.f * c.age), -46, 0), 1.6f), rc_sphere(p - float3(4.f * sin(5.f * c.age), -46, 0), 4.5f), 1.f); if (an2 < d) { d = an2; id = 8; } return d * .7f; }
    if (c.b < .5f) { // une méduse-lampion : quatre franges qui alternent
        float d = rc_ellipse(p - float3(0, -8, 0), float3(34, 24, 27)); d = max(d, p.y - 2.f); d = rc_unir(d, rc_toreY(p - float3(0, 1, 0), 28.f, 5.f), 4.f) + .8f * sin(atan2(p.z, p.x + 1e-4f) * 10.f) * smoothstep(-34.f, 0.f, p.y); id = 2;
        for (int k = 0; k < 2; ++k) { const float x = k ? 24.f : 9.f, s = (k ? 1.f : -1.f) * a; const float b = rc_unir(rc_capsule(q, float3(x, 3, -6), float3(x + 5.f * s, 18, -8), 4.6f), rc_capsule(q, float3(x + 5.f * s, 18, -8), float3(x - 3.f * s, 32, -6), 3.6f), 2.f); if (b < d) { d = b; id = 3; } }
        const float o = rc_ellipse(q - float3(11, -9, -23), float3(6, 8, 6)); if (o < d) { d = o; id = 4; } const float cr = rc_sphere(p - float3(0, -34, 0), 5.f); if (cr < d) { d = cr; id = 8; } return d * .82f;
    }
    if (c.b < 1.5f) { // un scarabée de fer-blanc, sa clé
        float d = rc_ellipse(p - float3(0, 2, 2), float3(33, 23, 25)); d = max(d, -(max(abs(p.x) - 1.f, -p.y - 3.f) )); id = 1; const float t = rc_ellipse(p - float3(0, 9, -19), float3(19, 13, 13)); if (t < d) { d = t; id = 2; } const float o = rc_sphere(q - float3(11, 4, -28), 6.5f); if (o < d) { d = o; id = 4; }
        const float m = rc_unir(rc_cone(q, float3(11, 15, -26), float3(19.f - 4.f * a, 24, -30), 4.f, 2.6f), rc_cone(q, float3(19.f - 4.f * a, 24, -30), float3(9.f - 4.f * a, 28, -33), 2.8f, 1.2f), 1.5f); if (m < d) { d = m; id = 3; }
        for (int k = 0; k < 3; ++k) { const float z = -13.f + 13.f * float(k), s = (k == 1 ? -a : a); const float l = rc_unir(rc_capsule(q, float3(26, 7, z), float3(38, -1.f - 7.f * s, z), 2.6f), rc_capsule(q, float3(38, -1.f - 7.f * s, z), float3(41, 23.f - 7.f * s, z - 3.f), 2.2f), 1.f); if (l < d) { d = l; id = 3; } }
        float3 k = p - float3(0, -25, 6); k.xz = rc_tour(k.xz, 3.f * c.age); const float cl = min(rc_capsule(k, float3(0, 6, 0), float3(0, -3, 0), 2.2f), rc_toreZ(float3(abs(k.x) - 6.5f, k.y + 5.f, k.z), 5.5f, 1.9f)); if (cl < d) { d = cl; id = 5; } return d * .8f;
    }
    float d = rc_sphere(p - float3(0, 0, -2), 23.f); id = 2; const float pa = max(rc_sphere(p - float3(0, 0, -2), 24.6f), -max(abs(p.y + 1.f) - 11.f, p.z + 4.f)); if (pa < d) { d = pa; id = 1; } // un œil, deux ailes de papier plissé
    float3 w = q - float3(20, -4, 4); w.xy = rc_tour(w.xy, -.42f * a); const float pl = 3.f * abs(fract(w.x / 9.f) - .5f) * 2.f; const float ai = max(abs(w.z - pl + 1.5f) - 1.5f, max(max(-w.x, w.x - 31.f), abs(w.y + 2.f) - 15.f * sin(saturate((w.x + 6.f) / 42.f) * 2.6f) - 2.f)); if (ai * .7f < d) { d = ai * .7f; id = 3; }
    const float pi = rc_unir(rc_capsule(q, float3(8, 20, 0), float3(9.f + 5.f * a, 31, -2), 2.4f), rc_capsule(q, float3(9.f + 5.f * a, 31, -2), float3(15.f + 5.f * a, 33, -7), 2.f), 1.f); if (pi < d) { d = pi; id = 5; } return d * .8f;
}
static float3 ev_bande(float y) { // les bandes de cellophane collées sur l'écran des vieilles bornes
    return y < -118.f ? float3(1.f, .42f, .66f) : y < -20.f ? float3(1.f, .74f, .26f) : y < 80.f ? float3(.34f, .90f, .96f) : float3(.46f, .98f, .48f);
}
static void matiere(float3 p, float3 n, int id, thread const RcCtx& c, thread RcMat& m) {
    if (c.genre == 1) p /= 1.2f;
    const float3 k = c.genre == 1 ? (c.b < .5f ? float3(1.f, .42f, .66f) : c.b < 1.5f ? float3(1.f, .72f, .24f) : float3(.34f, .90f, .96f)) : c.genre == 3 ? float3(.74f, .52f, 1.f) : c.b < .5f ? float3(1.f, .42f, .66f) : c.b < 1.5f ? float3(1.f, .72f, .24f) : float3(.34f, .90f, .96f); const float flash = exp(-4.f * c.choc);
    if (id == 1) { m.couleur = mix(k, float3(.95f, .96f, 1.f), .18f) * (.75f + .3f * rc_bruit(p * .25f)); m.metal = .75f; m.brillant = .85f; m.lueur = .14f + flash; if (c.genre == 1 && c.b > .5f && c.b < 1.5f && length(float2(abs(p.x) - 17.f, p.y - 2.f)) < 6.5f) m.couleur = float3(.12f, .08f, .20f); }
    else if (id == 2) { m.couleur = c.genre == 1 && c.b > 1.5f ? float3(.97f, .96f, .90f) : k; m.lueur = c.b < .5f ? .60f : .20f; m.brillant = .8f; m.peau = .8f; if (c.b > 1.5f) { const float2 e = p.xy - 5.f * float2(sin(.9f * c.age), .6f); const float r = length(e); m.couleur = r < 5.5f ? float3(.04f, .03f, .08f) : r < 12.f ? mix(float3(.10f, .52f, .60f), float3(.50f, .98f, .90f), rc_bruit(float3(atan2(e.y, e.x) * 4.f, r * .3f, 1.f))) : m.couleur; if (length(e + float2(3, 4)) < 2.6f) { m.couleur = float3(1.f); m.lueur = .8f; } } }
    else if (id == 3) { m.couleur = k * (.70f + .35f * step(.5f, fract(p.x * .11f))); m.lueur = .24f; m.brillant = .4f; m.peau = .7f; }
    else if (id == 4) { const float2 e = float2(abs(p.x) - 11.f, p.y - (c.b < .5f ? -8.f : 5.f)); m.couleur = length(e) < 3.4f ? float3(.05f, .03f, .09f) : float3(.98f, .97f, .90f); m.lueur = length(e) < 3.4f ? 0.f : .45f; m.brillant = 1.f; }
    else if (id == 5) { m.couleur = float3(.96f, .82f, .46f); m.metal = 1.f; m.brillant = .85f; } else if (id == 6) { m.couleur = mix(k, float3(1.f), .3f); m.lueur = 1.1f; m.peau = .7f; }
    else if (id == 7) { m.couleur = float3(.52f, .96f, .86f); m.lueur = .40f; m.brillant = 1.f; m.peau = 1.f; } else { m.couleur = float3(1.f, .90f, .56f); m.lueur = 1.2f; }
}
static float3 ev_sol(float2 u) { float ht = 0.f; float2 g = float2(0); for (int k = 0; k < 3; ++k) { const float e = k == 0 ? 256.f : k == 1 ? 128.f : 64.f; const float2 v = u / e, i = floor(v), o = v - i - .5f - .22f * (float2(rc_hash2(i + 9.f), rc_hash2(i + 21.f)) - .5f); const float R = length(o) / (.18f + .16f * rc_hash2(i + 3.f)); const float s = R < 1.f ? (R * R - 1.f) : 0.f, b = exp(-pow((R - 1.02f) * 6.f, 2.f)); ht += s * .5f + b * .4f; g += normalize(o + 1e-4f) * (R < 1.f ? 1.5f * R : 0.f) - normalize(o + 1e-4f) * b * (R > 1.02f ? 1.6f : -1.f) * .6f; } const float3 N = normalize(float3(-g.x * .55f, 1.f, -g.y * .55f)); const float l = saturate(dot(N, normalize(float3(-.62f, .42f, .40f)))); return mix(float3(.30f, .30f, .42f), float3(.66f, .62f, .68f), rc_bruit(float3(u * .09f, 1.f))) * (.14f + 1.05f * l) * (1.f - .25f * saturate(-ht)); }
// Fixer la place des étoiles dans leur case et la hauteur des maisons.
// Une infime variation du sinus entre cartes déplaçait des étoiles entières.
static uint ev_graine(int2 caseCiel) {
    uint n = uint(caseCiel.x) * 40503u + uint(caseCiel.y) * 30011u + 7919u;
    n ^= n >> 16;
    n *= 0x7feb352du;
    n ^= n >> 15;
    n *= 0x846ca68bu;
    return n ^ (n >> 16);
}
static float3 decor(float3 p, float3 n, float3 r, thread const RcCtx& c) { // une lune, un ciel de velours, notre petite ville sous ses cloches
    const float z = p.z + c.a, t = c.temps; const float h = -r.y / max(length(r.xz), .05f), az = atan2(r.x, r.z); float3 col = mix(float3(.055f, .035f, .13f), float3(.012f, .010f, .040f), saturate(h * 1.1f)); col += float3(.22f, .10f, .34f) * .55f * pow(saturate(rc_nuage(float3(az * 2.6f, h * 3.f, 4.f)) * 1.5f - .35f), 2.f);
    for (int k = 0; k < 2; ++k) {
        const float e = k ? 34.f : 19.f;
        const float2 u = float2(az, h) * e, i = floor(u);
        const float s = rc_hash2(i + 5.f * float(k));
        if (s > .86f) {
            const uint g = ev_graine(int2(i) + int2(5 * k));
            const float2 place = float2(float(g & 1023u), float((g >> 10) & 1023u)) * (1.f / 1024.f);
            const float3 teinte = mix(float3(1.f, .86f, .70f), float3(.72f, .86f, 1.f), float(g >> 20) * (1.f / 4096.f));
            col += teinte * smoothstep(.16f, .02f, length(u - i - .3f - .4f * place)) * (.55f + .45f * sin(1.4f * t + s * 60.f));
        }
    }
    { const float2 u = float2(az + .52f, h - .40f); const float R = length(u) / .27f; if (R < 1.f) { const float3 s = float3(u / .27f, sqrt(1.f - R * R)); const float g = rc_nuage(float3(s.x * 1.4f + .02f * t, s.y * 4.6f, 2.f) + .5f * rc_nuage(s * 2.f)); col = mix(mix(float3(.96f, .54f, .34f), float3(.98f, .86f, .62f), smoothstep(.35f, .65f, g)), float3(.62f, .26f, .52f), smoothstep(.55f, .8f, g)) * (.10f + .95f * saturate(dot(s, normalize(float3(.72f, .30f, .55f))))); } else col += float3(.80f, .44f, .54f) * .16f * exp(-(R - 1.f) * 7.f); const float2 a = rc_tour(u, -.38f) / .27f; const float A = length(a * float2(1.f, 4.4f)); if (A > 1.30f && A < 2.05f && (R > 1.f || a.y < 0.f)) col = mix(col, mix(float3(.92f, .78f, .60f), float3(.50f, .42f, .62f), rc_bruit(float3(A * 15.f, 1.f, 1.f))), .72f * step(abs(A - 1.72f), .32f)); }
    const float cr = .055f + .035f * rc_nuage(float3(az * 6.f, 0, 7.f)) + .025f * rc_bruit(float3(az * 25.f, 0, 1.f)); if (h < cr) col = float3(.13f, .13f, .21f) * (.55f + .8f * smoothstep(cr - .05f, cr, h));
    if (h <= 0.f && r.y > .003f) { const float s = max(0.f, (257.f - p.y) / r.y), d = length((p + r * s).xz); col = mix(ev_sol(float2(p.x + r.x * s, z + r.z * s)), float3(.20f, .18f, .30f), smoothstep(900.f, 5200.f, d)); }
    if (abs(n.x) > .5f && p.y > 60.f) { const float i = floor(z / 256.f), f = (fract(z / 256.f) - .5f) * 256.f; const float2 u = float2(f, p.y - 257.f); const float R = length(u * float2(1.f, 1.12f)) - 98.f; if (R < 0.f) { const float b = floor(f / 16.f), H = 26.f + 58.f * (float(ev_graine(int2(int(b), int(i))) >> 16) * (1.f / 65536.f)) * smoothstep(96.f, 20.f, abs(f)); float3 v = float3(.05f, .08f, .15f) + float3(.12f, .30f, .36f) * smoothstep(-40.f, 0.f, R); if (-u.y < H) { v = float3(.10f, .10f, .20f); const float2 w = float2(fract(f / 16.f) * 3.f, -u.y / 9.f), wi = floor(w), wf = fract(w); if (all(wf > .25f) && all(wf < .75f) && rc_hash2(wi + b * 7.f) > .35f) v = mix(float3(1.f, .78f, .38f), float3(.50f, .94f, 1.f), step(.7f, rc_hash2(wi + b))); } col = v + float3(.60f, .92f, 1.f) * (.55f * smoothstep(-5.f, 0.f, R) + .25f * smoothstep(9.f, 0.f, abs(length(u - float2(-38, -58)) - 12.f))); } }
    if (n.z < -.5f) { const float2 b = p.xy - float2(0, -232); const float d = rc_nombre(b / 13.f, int(c.b), 6) * 13.f; col = mix(col, float3(.96f, .98f, 1.f), smoothstep(1.f, -1.f, d)); col += float3(.40f, .60f, 1.f) * .16f * exp(-max(d, 0.f) / 12.f); }
    const float2 e = p.xy / float2(459, 257); const float ec = n.z < -.5f ? 1.f : 0.f; col = mix(col, col * (.55f + .75f * ev_bande(p.y)), .55f); col *= 1.f - .10f * ec * step(.5f, fract(p.y / 6.f)); (void)e; return col;
}
