// La fringale : un hamburger géant qui a plus faim que nous. a : couches qui restent (6 à 0) ; b : bouche ouverte ; c, d : où il regarde.
// Genre 1 : lui ; 2 : le cornichon qu'il crache.
enum { fr_pain, fr_dessous, fr_viande, fr_fromage, fr_salade, fr_tomate, fr_graine, fr_oeil, fr_langue, fr_bouche, fr_dent, fr_cornichon };
static void fr_garder(thread float& d, thread int& id, float nouveau, int quoi) { if (nouveau < d) { d = nouveau; id = quoi; } }
static float fr_burger(float3 p, thread const RcCtx& c, thread int& id);
static float carte(float3 p, thread const RcCtx& c, thread int& id) {
    if (c.genre == 2) {
        p.xy = rc_tour(p.xy, c.age * 5.f + c.graine * 6.f); p.yz = rc_tour(p.yz, .9f); id = fr_cornichon;
        const float a = atan2(p.y, p.x); return rc_cylindreZ(p, 33.f + 1.3f * sin(a * 18.f), 7.5f, 4.f) * .85f;
    }
    const float k = c.l.x / 148.f; return fr_burger(p / k, c, id) * k; // dessiné pour 148 cm de demi-largeur
}
static float fr_burger(float3 p, thread const RcCtx& c, thread int& id) {
    // Les couches s'écartent quand la bouche s'ouvre ; perdues, elles laissent leur place et tout se tasse.
    const float faim = c.b * 30.f, tasse = (6.f - c.a) * 7.f, respire = c.calme ? 0.f : 2.f * sin(c.temps * 2.6f);
    float d = 1e9f; const float a = atan2(p.z, p.x), r = length(p.xz);
    { // le pain du dessus : une coupole, le dessous plat et grillé
        float3 q = p - float3(0.f, -30.f - .55f * faim + tasse - respire, 0.f);
        const float dome = rc_ellipse(q, float3(138.f, 88.f, 116.f)); const float plat = q.y - 6.f;
        fr_garder(d, id, rc_creuser(dome, -plat, 14.f), q.y > .5f ? fr_dessous : fr_pain);
        // graines de sésame, une par case de la coupole
        if (q.y < -18.f && dome < 12.f) {
            const float3 u = normalize(q / float3(138.f, 88.f, 116.f)); const float2 g = float2(atan2(u.x, -u.z), asin(clamp(-u.y, -1.f, 1.f))) * float2(3.4f, 4.4f);
            const float2 i = floor(g), f = fract(g) - .5f - .28f * (float2(rc_hash2(i), rc_hash2(i + 7.f)) - .5f);
            fr_garder(d, id, max(length(f * float2(36.f * cos(asin(clamp(-u.y, -1.f, 1.f))) + 3.f, 20.f)) - 4.4f, dome - 3.2f) * .7f, fr_graine);
        }
        // Les yeux : posés sur le front, ils suivent la boule.
        const float2 vise = float2(c.c, c.d);
        for (int i = 0; i < 2; ++i) { const float3 o = q - float3(i ? 47.f : -47.f, -40.f, -92.f); fr_garder(d, id, rc_sphere(o, 27.f), fr_oeil); (void)vise; }
    }
    const float bas = 34.f + .45f * faim - tasse * .55f + respire;
    { const float3 q = p - float3(0.f, bas + 18.f, 0.f); fr_garder(d, id, rc_creuser(rc_ellipse(q, float3(134.f, 46.f, 112.f)), q.y + 2.f, 10.f), fr_pain); }
    const float e = float3(138.f, 0.f, 116.f).x / 116.f; const float re = length(float2(p.x, p.z * e)); (void)r;
    if (c.a > 1.5f) { const float y = p.y - bas + 2.f; fr_garder(d, id, (length(max(float2(re - 126.f + 2.5f * rc_bruit(float3(a * 9.f, y * .1f, 3.f)), abs(y) - 11.f), 0.f)) + min(max(re - 126.f, abs(y) - 11.f), 0.f) - 5.f) * .82f, fr_viande); }
    if (c.a > 2.5f) { // le fromage fond en coins qui pendent
        const float pend = 20.f * pow(.5f + .5f * cos(4.f * a + .8f), 3.f) * smoothstep(100.f, 138.f, re); const float y = p.y - bas + 17.f - pend * .5f;
        fr_garder(d, id, max(re - 136.f, abs(y) - 3.5f - pend * .5f) * .72f, fr_fromage);
    }
    if (c.a > 3.5f) { // les tomates : trois tranches qui dépassent
        for (int i = 0; i < 3; ++i) { const float3 q = p - float3(float(i - 1) * 74.f, bas - 25.f, -44.f - 20.f * float(i == 1)); fr_garder(d, id, rc_cylindreY(q, 50.f, 4.5f, 3.f), fr_tomate); }
    }
    if (c.a > 4.5f) { // la salade ondule tout autour
        const float vague = 7.f * sin(a * 11.f + 1.f) + 4.f * sin(a * 23.f + 2.f), y = p.y - bas + 35.f - vague * smoothstep(80.f, 146.f, re);
        fr_garder(d, id, max(re - 146.f - 5.f * sin(a * 7.f), abs(y) - 2.6f) * .55f, fr_salade);
    }
    // La bouche, entre les deux pains : le noir, la langue, deux rangées de dents.
    if (c.b > .05f) {
        const float haut = -24.f - .55f * faim + tasse, milieu = .5f * (haut + bas - 38.f), ouvre = max(3.f, .5f * (bas - 38.f - haut));
        fr_garder(d, id, rc_ellipse(p - float3(0.f, milieu, -30.f), float3(104.f, ouvre + 2.f, 74.f)), fr_bouche);
        fr_garder(d, id, rc_ellipse(p - float3(0.f, milieu + ouvre * .55f, -78.f), float3(46.f, 9.f + 8.f * c.b, 44.f)), fr_langue);
        const float pasDent = 24.f; float3 q = p; const float i = clamp(round(q.x / pasDent), -3.f, 3.f); q.x -= i * pasDent;
        const float fond = -104.f + abs(i) * 7.f;
        fr_garder(d, id, rc_boite(q - float3(0.f, haut + 9.f, fond), float3(9.5f, 11.f * min(1.f, c.b * 1.6f), 5.f), 4.f), fr_dent);
    }
    return d;
}
static void matiere(float3 p, float3 n, int id, thread const RcCtx& c, thread RcMat& m) {
    if (c.genre == 1) p *= 148.f / c.l.x;
    const float a = atan2(p.z, p.x), tache = rc_nuage(p * .05f);
    switch (id) {
        case fr_pain: { // doré, plus cuit sur le dessus, un peu de farine
            const float cuit = saturate(.55f - .55f * n.y + .5f * (tache - .5f)); m.couleur = mix(float3(.86f, .60f, .26f), float3(.60f, .29f, .075f), cuit); m.couleur = mix(m.couleur, float3(.93f, .80f, .56f), smoothstep(.70f, .86f, rc_bruit(p * .11f)) * .3f); m.brillant = .42f; m.peau = .3f; break; }
        case fr_dessous: m.couleur = mix(float3(.95f, .80f, .52f), float3(.62f, .36f, .13f), smoothstep(.45f, .75f, rc_nuage(p * .09f))); m.brillant = .1f; m.peau = .4f; break;
        case fr_graine: m.couleur = float3(.96f, .87f, .64f); m.brillant = .4f; m.peau = .3f; break;
        case fr_viande: m.couleur = mix(float3(.26f, .125f, .055f), float3(.42f, .22f, .10f), rc_bruit(p * .17f)) * (.75f + .5f * tache); m.brillant = .55f; break;
        case fr_fromage: m.couleur = float3(1.f, .66f, .10f); m.brillant = .62f; m.peau = .65f; m.lueur = .05f; break;
        case fr_tomate: { m.couleur = mix(float3(.90f, .26f, .13f), float3(1.f, .52f, .24f), smoothstep(.35f, .65f, rc_bruit(p * .13f))); m.brillant = .75f; m.peau = .6f; break; }
        case fr_salade: m.couleur = mix(float3(.20f, .52f, .08f), float3(.60f, .84f, .24f), saturate(.5f + .5f * sin(a * 11.f + 1.f))); m.brillant = .5f; m.peau = .7f; break;
        case fr_oeil: { // blanc, iris vert, pupille qui se dilate quand il a faim ; il cligne lentement
            const float faim = c.b * 30.f, tasse = (6.f - c.a) * 7.f; const float3 q = p - float3(p.x > 0.f ? 47.f : -47.f, -70.f - .55f * faim + tasse, -92.f);
            const float3 axe = normalize(float3(.62f * c.c, .50f * c.d, -1.f)); const float cote = acos(clamp(dot(normalize(q), axe), -1.f, 1.f)), pupille = .20f + .16f * c.b;
            m.couleur = mix(float3(.93f, .94f, .90f), float3(.16f, .56f, .16f) * (.6f + .8f * rc_bruit(float3(atan2(q.y, q.x) * 7.f, cote * 9.f, 1.f))), 1.f - smoothstep(.56f, .60f, cote));
            m.couleur = mix(m.couleur, float3(.008f), max(1.f - smoothstep(pupille, pupille + .05f, cote), smoothstep(.54f, .57f, cote) * (1.f - smoothstep(.60f, .64f, cote))));
            const float tombe = c.calme ? 0.f : smoothstep(.965f, .99f, sin(c.temps * .9f)) + .45f * smoothstep(.35f, 0.f, c.choc); // la paupière, en pain
            if (q.y < mix(-17.f, 28.f, saturate(tombe))) { m.couleur = float3(.66f, .35f, .11f); m.brillant = .3f; break; }
            m.brillant = .95f; m.lueur = .10f; break; }
        case fr_langue: m.couleur = mix(float3(.86f, .34f, .36f), float3(.62f, .20f, .24f), smoothstep(3.f, 0.f, abs(p.x))); m.brillant = .8f; m.peau = .6f; break;
        case fr_dent: m.couleur = float3(.96f, .93f, .82f); m.brillant = .75f; m.peau = .3f; break;
        case fr_bouche: m.couleur = float3(.055f, .016f, .02f); m.brillant = .2f; break;
        default: { const float r = length(p.xy); m.couleur = mix(float3(.62f, .78f, .26f), float3(.20f, .42f, .07f), smoothstep(25.f, 31.f, r)); m.brillant = .8f; m.peau = .6f; m.lueur = .22f; break; } // le cornichon
    }
}
