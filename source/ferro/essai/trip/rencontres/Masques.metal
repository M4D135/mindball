// Le bouffon aux trois masques. Masque : a ouvert, b lequel (0 rit, 1 pleure, 2 tire la langue), c éclat de rire. Bonnet : ses trois cornes, derrière.
#define RC_FREIN .85f
static float ma_grelot(float3 p, float R) { return max(rc_unir(rc_sphere(p, R), rc_toreY(p, R, .13f * R), .12f * R), -max(rc_boite(p - float3(0, .6f * R, 0), float3(1.1f * R, .75f * R, .10f * R), .05f * R), -(p.y - .05f * R))); }
static float ma_bouche(float2 q, float genre, float rit) { // négatif : dedans
    const float x = q.x / 40.f; if (genre < .5f) return max(abs(q.y - 46.f + 17.f * x * x + 6.f * rit) - (13.f + 9.f * rit) * sqrt(max(0.f, 1.f - x * x)), abs(q.x) - 40.f);
    if (genre < 1.5f) return max(abs(q.y - 52.f - 15.f * x * x + 6.f * rit) - (10.f + 9.f * rit) * sqrt(max(0.f, 1.f - x * x)), abs(q.x) - 40.f);
    return length((q - float2(0, 50)) * float2(.78f, 1.f)) - 22.f - 5.f * rit;
}
static float ma_oeil(float2 q, float genre) { // des trous en amande
    q = float2(abs(q.x) - 34.f, q.y + 20.f); const float x = q.x / 21.f, s = genre < .5f ? -1.f : genre < 1.5f ? .8f : -.2f;
    return max(abs(q.y - s * 9.f * (x * x - .5f) - (genre > .5f && genre < 1.5f ? 5.f * x : 0.f)) - 8.5f * sqrt(max(0.f, 1.f - x * x)), abs(q.x) - 21.f);
}
static float ma_masque(float3 p, thread const RcCtx& c, thread int& id) {
    const float ouvre = 40.f * c.a; float3 q = p; q.x = p.x > 0.f ? max(p.x - ouvre, 0.f) + min(p.x - ouvre, 0.f) : -(max(-p.x - ouvre, 0.f) + min(-p.x - ouvre, 0.f));
    const float bord = ouvre - abs(p.x); const float3 s = float3(abs(q.x), q.yz);
    float d = rc_ellipse(q, float3(84, 110, 48)); d = max(d, -rc_ellipse(q - float3(0, 0, 16), float3(76, 102, 46))); id = 1;
    d = rc_unir(d, rc_ellipse(s - float3(42, 20, -34), float3(24, 19, 14)), 14.f);                          // les pommettes
    d = rc_unir(d, rc_capsule(s, float3(12, -42, -42), float3(58, c.b > .5f && c.b < 1.5f ? -34 : -52, -24), 6.f), 9.f); // les sourcils
    d = rc_unir(d, rc_cone(q, float3(0, -36, -44), float3(0, 14, -66), 7.f, 13.f), 8.f);                    // le nez
    d = rc_unir(d, rc_toreZ((q - float3(0, -74, -36)) * float3(1, 1, .7f), 12.f, 4.f), 5.f);
    const float trou = min(ma_bouche(q.xy, c.b, c.c), ma_oeil(q.xy, c.b)); d = max(d, -max(trou, q.z + 6.f) * .7f); d = max(d, bord * .8f);
    const float r2 = min(abs(trou) - 2.4f, 9.f); if (r2 < 3.f && p.z < 0.f) { const float l = max(r2, abs(rc_ellipse(q, float3(84, 110, 48))) - 4.f) * .7f; if (l < d) { d = l; id = 2; } } // un liseré d'or
    // Deux petites cornes à grelots, et le col en dents.
    const float3 g = s - float3(84, -118, -4); const float k1 = rc_unir(rc_cone(s, float3(36, -84, 0), float3(76, -112, -4), 24.f, 7.f), 1e4f, 1.f); if (k1 < d) { d = k1; id = 3; } const float k2 = ma_grelot(g, 13.f); if (k2 < d) { d = k2; id = 4; }
    if (c.b > 1.5f) { const float w = 5.f * sin(3.f * c.temps + 1.f); const float la = rc_unir(rc_ellipse(q - float3(0, 62, -46), float3(15, 20, 9)), rc_ellipse(q - float3(w, 88, -56), float3(13, 18, 8)), 12.f); if (la < d) { d = la; id = 6; } }
    if (c.a > .03f) { const float o = rc_sphere(p - float3(0, 0, -4), 36.f * smoothstep(0.f, .5f, c.a)); if (o < d) { d = o; id = 5; } }
    return d * .9f;
}
static float carte(float3 p, thread const RcCtx& c, thread int& id) {
    if (c.genre == 2) { id = 4; float3 q = p; q.xz = rc_tour(q.xz, 3.f * c.age); q.xy = rc_tour(q.xy, .5f * sin(5.f * c.age)); return ma_grelot(q, 32.f) * .9f; }
    if (c.genre == 1) return ma_masque(p, c, id);
    // Le bonnet : trois cornes molles, une par masque, tressées de lumière, et une collerette.
    const float t = c.temps; id = 3; float d = rc_ellipse(p - float3(0, 40, 0), float3(120, 74, 46));
    for (int i = -1; i <= 1; ++i) { const float f = float(i), w = 14.f * sin(.8f * t + 2.f * f); const float3 a = float3(70.f * f, 10, 0), b = float3((200.f + w) * f + (i ? 0.f : w), i ? -96.f : -118.f, 0), e = float3((292.f + w) * f + (i ? 0.f : 60.f + w), i ? 10.f : -112.f, -10);
        d = rc_unir(d, rc_unir(rc_cone(p, a, b, 58.f, 36.f), rc_cone(p, b, e, 36.f, 12.f), 26.f), 22.f); const float g = ma_grelot(p - e - float3(i ? 0.f : 16.f, i ? 18.f : 4.f, 0), 19.f); if (g < d) { d = g; id = 4; } }
    const float an = atan2(p.x, p.z + 1e-4f), col = rc_boite(float3(length(p.xz * float2(.62f, 1.6f)) - 92.f, p.y - 112.f - 12.f * sin(an * 14.f), 0), float3(34, 4, 9), 3.f) * .5f; if (col < d) { d = col; id = 7; }
    return d * .85f;
}
static float3 ma_motif(float2 u, float t, thread float& fil) { // un motif qui se recompose, à deux échelles
    float s = 1.f; fil = 1.f; float v = 0.f; u = abs(u); for (int i = 0; i < 4; ++i) { u = abs(u) / clamp(dot(u, u), .22f, 1.f) - float2(.74f + .05f * sin(.4f * t), .66f); s *= 1.5f; fil = min(fil, abs(u.x) * .9f); v += exp(-2.f * abs(u.y)); } return rc_arc(.16f * v + .06f * t);
}
static void matiere(float3 p, float3 n, int id, thread const RcCtx& c, thread RcMat& m) {
    float fil; const float3 or_ = float3(1.f, .74f, .28f);
    if (id == 1) {
        const float3 base = c.b < .5f ? float3(.08f, .52f, .50f) : c.b < 1.5f ? float3(.20f, .20f, .62f) : float3(.55f, .32f, .62f); const float3 k = ma_motif(p.xy * .019f + .17f * c.b, c.temps, fil);
        const float f = smoothstep(.13f, .05f, fil); m.couleur = mix(mix(base, k * .8f, .42f), or_, f); m.metal = .9f * f; m.brillant = .85f; m.lueur = .10f + .25f * c.a * (1.f - f);
        if (c.b > .5f && c.b < 1.5f) { const float g = length(float2(abs(p.x) - 36.f, max(0.f, abs(p.y - 24.f) - 22.f))); m.couleur = mix(m.couleur, float3(.45f, .88f, 1.f), smoothstep(7.f, 5.f, g)); m.lueur += .5f * smoothstep(7.f, 5.f, g); }
        if (n.z > .35f) { m.couleur *= .25f; m.metal = 0.f; }
    } else if (id == 2 || id == 4) { m.couleur = or_; m.metal = 1.f; m.brillant = .85f; }
    else if (id == 3) { const float2 u = p.xy * .024f; const float3 k = ma_motif(u, c.temps, fil); const float los = step(.5f, fract(.5f * (floor(p.x * .03f + p.y * .03f) + floor(p.x * .03f - p.y * .03f)))); m.couleur = mix(los > .5f ? float3(.34f, .13f, .52f) : float3(.07f, .46f, .46f), k, .30f); const float f = smoothstep(.10f, .03f, fil); m.couleur = mix(m.couleur, or_, f); m.lueur = .16f + .5f * f; m.peau = .35f; m.brillant = .35f; }
    else if (id == 5) { const float2 e = p.xy - clamp(c.boule.xy * .05f, -11.f, 11.f); const float r = length(e); const float3 k = rc_arc(atan2(e.y, e.x + 1e-5f) * .477f + .02f * r - .2f * c.temps); m.couleur = mix(mix(k, float3(1.f, .97f, .86f), smoothstep(20.f, 26.f, r)), float3(.02f), smoothstep(8.5f, 6.5f, r)); m.lueur = 1.5f * smoothstep(6.5f, 9.f, r); m.brillant = .95f; }
    else if (id == 6) { m.couleur = float3(.90f, .50f, .56f); m.brillant = .75f; m.peau = .6f; }
    else { m.couleur = mix(float3(.92f, .90f, .98f), or_, smoothstep(.86f, .92f, length(p.xz * float2(.62f, 1.6f)) / 124.f)); m.peau = .5f; m.brillant = .3f; m.lueur = .12f; }
}
