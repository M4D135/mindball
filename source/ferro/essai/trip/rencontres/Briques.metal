// Le casse-briques. Brique : a rangée, b sorte (0 verre, 1 cerclée, 2 poudre, 3 surprise), c colonne, d perçante. Capsule : b lequel.
#define RC_DECOR
#define RC_VERRE
// Une onde courte et son sillage. xy dévie la normale du verre, z
// sépare les crêtes lumineuses des creux. Les deux chocs se superposent.
static float3 br_ride(float3 oeil, float2 pente, float4 choc) {
    if(choc.w>=.55f) return float3(0.f);
    const float2 d=oeil.xy-choc.xy+pente*(choc.z-oeil.z);
    const float r=length(d), front=r-535.f*choc.w;
    const float enveloppe=(1.f-smoothstep(0.f,16.f,front))*
        (1.f-smoothstep(.35f,.55f,choc.w))*exp(-abs(front+10.f)*.018f-1.32f*choc.w);
    const float phase=front*.148f;
    return float3(d/max(1.f,r)*cos(phase),sin(phase+2.6f))*enveloppe;
}
static float3 br_reflet(float3 col, float h) {
    const float crete=saturate(h);
    const float creux=saturate(-h);
    const float3 verre=mix(col,col*float3(.07f,.17f,.27f),creux);
    return verre*(1.f+.32f*crete)+float3(.35f,.83f,1.f)*crete*crete;
}
static float br_etoile(float2 q, float R, float creux) { q = float2(abs(q.x), -q.y); const float2 k1 = float2(.809f, -.588f), k2 = float2(-.809f, -.588f); q -= 2.f * max(dot(k1, q), 0.f) * k1; q -= 2.f * max(dot(k2, q), 0.f) * k2; q.x = abs(q.x); q.y -= R; const float2 ba = float2(.588f, .809f) * creux - float2(0, 1); const float h = clamp(dot(q, ba) / dot(ba, ba), 0.f, R); return length(q - ba * h) * sign(q.y * ba.x - q.x * ba.y); }
static float carte(float3 p, thread const RcCtx& c, thread int& id) {
    if (c.genre == 2) { p.xy = rc_tour(p.xy, .5f * sin(2.f * c.age)); p.yz = rc_tour(p.yz, 1.6f * c.age); float d = rc_capsule(p, float3(-18, 0, 0), float3(18, 0, 0), 21.f); id = p.x < 0.f ? 5 : 6; const float a = rc_boite(float3(rc_tour(p.yz, 0.f), p.x).zxy, float3(3, 22, 22), 1.f); const float an = max(a, length(p.yz) - 22.6f); if (an < d) { d = an; id = 2; } return d; }
    float d = rc_boite(p, float3(51, 27, 28), 7.f); d = max(d, -rc_boite(p - float3(0, 0, -30), float3(41, 17, 5), 3.f)); id = 1; // du verre épais, une face creusée
    if (c.b > .5f && c.b < 1.5f) { const float3 q = abs(p); float f = max(rc_boite(p, float3(53, 29, 30), 3.f), -max(q.x - 44.f, q.y - 20.f)); f = min(f, max(rc_boite(p, float3(5, 29, 31), 2.f), -9.f)); const float ri = rc_sphere(float3(q.x - 47.f, q.y - 23.f, p.z + 30.f), 4.f); f = min(f, ri); if (f < d) { d = f; id = 2; } }
    else if (c.b > 1.5f && c.b < 2.5f) { const float b = rc_sphere(p - float3(0, 1, -25), 13.f); if (b < d) { d = b; id = 3; } const float m = rc_capsule(p, float3(6, -11, -26), float3(15, -19, -30), 2.2f); if (m < d) { d = m; id = 4; } }
    else if (c.b > 2.5f) { const float e = br_etoile(p.xy, 15.f, .5f); const float s = length(max(float2(e + 2.f, abs(p.z + 25.f) - 3.f), 0.f)) - 2.f; if (s < d) { d = s; id = 4; } }
    return d * .92f;
}
static void matiere(float3 p, float3 n, int id, thread const RcCtx& c, thread RcMat& m) {
    if (id == 1) { const float3 k = .10f + .90f * rc_arc(.02f + .165f * c.a); const float bu = rc_bruit(p * .11f + c.graine * 60.f), veine = abs(rc_nuage(p * .035f + c.graine * 30.f) - .5f); m.couleur = mix(k, k * k, .45f) * (.80f + .35f * bu); m.couleur = mix(m.couleur, float3(1.f, .97f, .90f), .30f * smoothstep(.045f, .0f, veine)); m.lueur = .30f + .55f * c.d + 1.2f * exp(-5.f * c.choc); m.brillant = 1.f; m.peau = .85f; }
    else if (id == 2) { m.couleur = mix(float3(.94f, .74f, .38f), float3(.74f, .50f, .22f), rc_bruit(p * .4f)); m.metal = 1.f; m.brillant = .72f; }
    else if (id == 3) { const float k = rc_nuage(p * .16f - float3(0, .8f * c.temps, 0)); m.couleur = mix(float3(.12f, .06f, .08f), float3(1.f, .62f, .16f), smoothstep(.46f, .62f, k)); m.lueur = 1.2f * smoothstep(.46f, .62f, k); m.brillant = .3f; }
    else if (id == 4) { m.couleur = float3(1.f, .86f, .42f); m.lueur = 1.1f; m.brillant = .6f; }
    else if (id == 5) { m.couleur = c.b < .5f ? float3(1.f, .56f, .12f) : float3(.24f, .82f, .62f); m.lueur = .55f; m.brillant = 1.f; m.peau = .6f; } else { m.couleur = float3(.98f, .95f, .86f); m.lueur = .35f; m.brillant = 1.f; m.peau = .5f; }
}
// Un carreau de vitrail : x la distance au plomb, yz un hasard propre au carreau.
static float3 br_carreaux(float2 u) { const float2 i = floor(u), f = u - i; float a = 9.f, b = 9.f; float2 k = float2(0); for (int y = -1; y < 2; ++y) for (int x = -1; x < 2; ++x) { const float2 o = float2(x, y), h = float2(rc_hash2(i + o + 3.f), rc_hash2(i + o + 47.f)); const float d = length(o + .15f + .7f * h - f); if (d < a) { b = a; a = d; k = h; } else b = min(b, d); } return float3(b - a, k); }
static float3 br_image(float2 q, float quelle, float t) { // les trois vitraux cachés derrière le mur
    const float an = atan2(q.y, q.x + 1e-4f), R = length(q); float3 col = mix(float3(.10f, .16f, .50f), float3(.30f, .60f, .86f), saturate(.5f - q.y / 420.f)); col = mix(col, float3(.62f, .80f, .92f), .5f * step(.5f, fract(an * 3.8197f + .1f * t)));
    if (quelle < .5f) { // le papillon
        const float2 s = float2(abs(q.x), q.y); const float2 a = rc_tour(s - float2(96, -46), .55f), b = rc_tour(s - float2(70, 72), -.5f); const float w1 = length(a * float2(.62f, 1.f)) - 72.f + 10.f * sin(3.f * atan2(a.y, a.x)), w2 = length(b * float2(.82f, 1.f)) - 54.f + 8.f * sin(4.f * atan2(b.y, b.x)); const float w = min(w1, w2);
        if (w < 0.f) { col = mix(float3(1.f, .58f, .12f), float3(.96f, .84f, .30f), smoothstep(-62.f, -14.f, w)); col = mix(col, float3(.18f, .74f, .76f), smoothstep(3.f, 0.f, min(length(a - float2(16, 0)) - 20.f, length(b) - 16.f))); col = mix(col, float3(.10f, .05f, .18f), smoothstep(-13.f, -9.f, w)); } if (max(abs(q.x) - 8.f - 4.f * cos(q.y * .03f), abs(q.y) - 92.f) < 0.f) col = float3(.13f, .07f, .20f);
    } else if (quelle < 1.5f) { // la baleine et la lune
        const float lu = length(q - float2(138, -112)) - 44.f; col = mix(col, float3(1.f, .92f, .62f), smoothstep(1.f, -1.f, lu)); const float2 u = q - float2(-26, 22); const float dos = length(u * float2(.52f, 1.f)) - 82.f; const float2 v = u - float2(-172, -36); const float qu = min(length(rc_tour(v, .7f) * float2(.5f, 1.2f)) - 24.f, length(rc_tour(v - float2(-6, 14), -.8f) * float2(.5f, 1.2f)) - 24.f), tr = max(abs(u.y + 6.f + .19f * (u.x + 110.f)) - 24.f - .16f * (u.x + 170.f), max(-u.x - 176.f, u.x + 60.f)); const float b = min(dos, min(qu, tr));
        if (b < 0.f) { col = mix(float3(.10f, .30f, .62f), float3(.20f, .62f, .80f), saturate(.5f - u.y / 120.f)); if (u.y > 16.f + .0012f * (u.x - 40.f) * (u.x - 40.f) * .4f && dos < 0.f) col = mix(float3(.92f, .93f, .86f), float3(.62f, .80f, .86f), step(.5f, fract(u.y / 13.f))); if (length(u - float2(98, 0)) < 8.f) col = float3(.05f, .04f, .12f); } const float mer = q.y - 118.f - 13.f * sin(q.x * .035f + .8f * t); if (mer > 0.f) col = mix(float3(.06f, .36f, .50f), float3(.16f, .70f, .68f), step(.5f, fract(mer / 34.f))); 
    } else { // le soleil et sa fleur
        const float pe = R - 138.f - 34.f * cos(an * 12.f + .2f * t); if (pe < 0.f) col = mix(float3(1.f, .60f, .14f), float3(1.f, .84f, .30f), step(0.f, cos(an * 12.f + .2f * t))); if (R < 96.f + 12.f * cos(an * 8.f)) col = mix(float3(.92f, .30f, .46f), float3(.98f, .60f, .52f), step(0.f, cos(an * 8.f))); if (R < 58.f) { col = float3(1.f, .90f, .52f); const float2 e = float2(abs(q.x) - 20.f, q.y + 8.f); if (length(e * float2(1.f, 1.6f)) < 9.f || (abs(R - 34.f) < 4.f && q.y > 14.f)) col = float3(.36f, .14f, .16f); }
    }
    return col;
}
static float3 br_lancette(float2 u, float graine, float t) { // une fenêtre haute, u.x -64..64, u.y -257..257 ; a : la lumière qu'elle laisse passer
    const float ogive = max(abs(u.x) - 44.f, u.y > -130.f ? u.y - 176.f : length(float2(abs(u.x) + 34.f, u.y + 130.f)) - 78.f); if (ogive > 0.f) return float3(0);
    const float3 v = br_carreaux(u / 27.f + graine * 40.f); float3 k = .06f + .94f * rc_arc(fract(.08f + .30f * graine + .0016f * u.y + .20f * v.y)); const float ro = length(u - float2(0, -96)); if (ro < 36.f) k = mix(float3(1.f, .76f, .24f), float3(.96f, .40f, .30f), step(0.f, sin(atan2(u.y + 96.f, u.x + 1e-4f) * 6.f))); if (ro < 13.f) k = float3(.98f, .94f, .74f);
    const float pl = min(min(v.x * 27.f * .5f, abs(ro - 36.f)), -ogive) - 1.7f; return k * (.62f + .45f * v.z) * smoothstep(-.6f, .8f, pl) * (.92f + .08f * sin(t * .6f + graine * 20.f));
}
static float3 decor(float3 p, float3 n, float3 r, thread const RcCtx& c) { // une nef de verre
    const float z = p.z + c.a, t = c.temps; const float i = floor(z / 128.f), f = (fract(z / 128.f) - .5f) * 128.f; const auto pierre = [&](float2 u) { const float2 b = float2(u.x / 64.f + .5f * step(.5f, fract(u.y / 64.f)), u.y / 32.f), k = floor(b), e = abs(fract(b) - .5f) * float2(64, 32); return mix(float3(.20f, .17f, .26f), float3(.36f, .30f, .40f), .6f * rc_bruit(float3(u * .05f, 3.f)) + .4f * rc_hash2(k)) * smoothstep(0.f, 1.8f + c.grain, min(32.f - e.x, 16.f - e.y)); };
    if (abs(n.x) > .5f) { const float g = rc_motif(i + (n.x > 0.f ? 0.f : 31.f)); float3 col = .55f * pierre(float2(z, p.y)); const float3 v = br_lancette(float2(f, p.y), g, t); const float dedans = dot(v, float3(1)); col = dedans > 0.f || max(abs(f) - 44.f, p.y > -130.f ? p.y - 176.f : length(float2(abs(f) + 34.f, p.y + 130.f)) - 78.f) < 0.f ? v * 1.02f : col; const float co = 64.f - abs(f); if (co < 13.f) col = pierre(float2(p.y, f)) * (.35f + .9f * sqrt(saturate(1.f - pow(co / 13.f, 2.f)))) * 1.2f; col += float3(.20f, .13f, .16f) * exp(-(257.f - p.y) / 90.f) * .4f; return col; }
    if (n.y < -.5f) { // le dallage, et les couleurs des fenêtres qui s'y couchent
        const float2 u = float2(p.x, z); const float2 k = floor(u / 64.f); float3 col = mix(float3(.13f, .11f, .19f), float3(.30f, .25f, .35f), step(.5f, fract((k.x + k.y) * .5f)) * .7f + .3f * rc_bruit(float3(u * .06f, 1.f))) * smoothstep(32.f, 30.5f - c.grain, max(abs(fract(u.x / 64.f) - .5f), abs(fract(u.y / 64.f) - .5f)) * 64.f);
        const float cote = p.x > 0.f ? 1.f : -1.f; const float2 w = float2(f + .10f * (440.f - abs(p.x)), 170.f - (440.f - abs(p.x)) * .92f); const float3 lum = br_lancette(w, rc_motif(i + (cote > 0.f ? 31.f : 0.f)), t); col += lum * .62f * smoothstep(20.f, 90.f, 440.f - abs(p.x)); return col; }
    if (n.y > .5f) { const float a = abs(p.x) / 459.f; float3 col = pierre(float2(p.x, z)) * mix(1.f, .35f, a) * .5f; const float ne = min(64.f - abs(f), abs(abs(p.x) - 1.2f * abs(f) * 3.f)); col = mix(col, float3(.62f, .46f, .30f) * (.4f + .6f * sqrt(saturate(1.f - ne * ne / 100.f))), smoothstep(10.f, 9.f - c.grain, ne)); return col; }
    const float2 q = p.xy; const float3 v = br_carreaux(q / 36.f); const float bord = max(abs(q.x) - 400.f, abs(q.y - 4.f) - 226.f); float3 col = br_image(q * .92f, c.d, t); const float3 a1 = br_image(q * .92f + float2(3, 0), c.d, t), a2 = br_image(q * .92f + float2(0, 3), c.d, t); const float trait = saturate(3.f * (dot(abs(a1 - col), float3(1)) + dot(abs(a2 - col), float3(1))) - .10f); col *= (.70f + .50f * v.y) * smoothstep(.02f, .09f, v.x); col *= 1.f - .92f * trait; col *= 1.f + .25f * exp(-length(q) / 150.f);
    if (bord > -9.f) col = float3(.50f, .36f, .22f) * (.5f + .5f * saturate(-bord / 9.f)); if (bord > 0.f) col = .5f * pierre(q); const float2 b = q - float2(0, 226); if (max(abs(b.x) - 128.f, abs(b.y) - 24.f) < 0.f) { const float d = rc_nombre(b / 13.f, int(c.b), 6) * 13.f; col = float3(.06f, .04f, .10f) + float3(1.f, .78f, .34f) * (smoothstep(1.f, -1.f, d) * 1.2f + .18f * exp(-max(d, 0.f) / 9.f)); }
    return col;
}
