// Objets.metal : les cinq objets des trips, tracés en champ de distances dans une boîte.
// Ajouté à nuanceurJeu juste après Murs.metal. Repère : x droite, y bas, z profondeur (cm).
// Tous les symboles commencent par ob_.

struct ob_Sortie {
    half4 couleur [[color(0)]];
    float profondeur [[depth(greater)]];
};

struct ob_Ctx {
    int prod;
    int lieu;
    float age;
    float graine;
    float echelle;
    float tpsBal;    // continue même en Confort : balancement seul
    float tpsAnim;   // figée en Confort
    float grain;     // cm par pixel à la distance du centre
    bool calme;
    bool enfer;
};

static float ob_sdBoite(float3 p, float3 b) {
    const float3 q = abs(p) - b;
    return length(max(q, 0.f)) + min(max(q.x, max(q.y, q.z)), 0.f);
}

static float ob_sdBoiteRonde(float3 p, float3 b, float r) {
    return ob_sdBoite(p, b - r) - r;
}

static float ob_sdCapsule(float3 p, float3 a, float3 b, float r) {
    const float3 pa = p - a, ba = b - a;
    const float h = clamp(dot(pa, ba) / max(dot(ba, ba), 1e-6f), 0.f, 1.f);
    return length(pa - ba * h) - r;
}

static float ob_sdOctaedre(float3 p, float s) {
    p = abs(p);
    return (p.x + p.y + p.z - s) * 0.57735027f;
}

static float ob_sdCone(float3 p, float h, float r1, float r2) {
    const float2 q = float2(length(p.xz), p.y);
    const float2 k1 = float2(r2, h);
    const float2 k2 = float2(r2 - r1, 2.f * h);
    const float2 ca = float2(q.x - min(q.x, (q.y < 0.f) ? r1 : r2), abs(q.y) - h);
    const float2 cb = q - k1 + k2 * clamp(dot(k1 - q, k2) / max(dot(k2, k2), 1e-6f), 0.f, 1.f);
    const float s = (cb.x < 0.f && ca.y < 0.f) ? -1.f : 1.f;
    return s * sqrt(min(dot(ca, ca), dot(cb, cb)));
}

static float2 ob_rot2(float2 p, float a) {
    const float c = cos(a), s = sin(a);
    return float2(c * p.x - s * p.y, s * p.x + c * p.y);
}

// La feuille d'herbe : sept folioles dentelées, l'une vers le haut, les autres de plus en plus courtes. Rend la distance
// dans son plan ; fol : le long de la foliole la plus proche (0 à 1), en travers, et les dents.
static float ob_feuille(float2 p, thread float2& fol) {
    const float2 q = float2(abs(p.x), -(p.y - 16.f)); // le cœur de la feuille, un peu sous le centre
    const float4 angles = float4(0.f, .58f, 1.16f, 1.95f), longs = float4(60.f, 53.f, 41.f, 22.f);
    float d = 1e3f; fol = float2(0.f);
    for (int i = 0; i < 4; ++i) {
        const float2 u = float2(sin(angles[i]), cos(angles[i])); const float l = dot(q, u), w = abs(dot(q, float2(u.y, -u.x))), s = saturate(l / longs[i]);
        const float large = longs[i] * .150f * pow(sin(3.14159f * pow(s, .74f)), .85f) + .55f * (1.f - 2.f * abs(fract(l * .19f - w * .10f) - .5f)) * smoothstep(0.f, .2f, s);
        const float e = max((w - large) * .86f, max(-l, l - longs[i]));
        if (e < d) { d = e; fol = float2(s, w / max(large, .5f)); }
    }
    return d;
}
// Le datura : une trompette pendante, évasée en étoile à cinq pointes, un peu vrillée.
static float ob_trompette(float a, float y) {
    const float e = saturate((y + 6.f) / 42.f);
    return 5.f + 5.f * saturate((y + 44.f) / 38.f) + 33.f * pow(e, 2.4f) * (1.f + .24f * cos(5.f * a) * e) + .9f * cos(10.f * a) * (1.f - e);
}
static float3 ob_penche(float3 p) { p.yz = ob_rot2(p.yz, .62f); p.xy = ob_rot2(p.xy, -.30f); return p; }

static float ob_carte(float3 p, ob_Ctx ctx, thread int& id) {
    id = 0;
    if (ctx.prod == 0) {
        // Buvard : une planche de buvard, souple, bords perforés ; il manque un carré, qui s'envole.
        const float3 q = float3(p.xy, p.z + .0060f * p.x * p.x - .0028f * p.y * p.y - 4.f + 3.f * sin(p.x * .07f + ctx.tpsAnim * 1.3f));
        const float2 dent = abs(fract(p.xy / 6.f) - .5f) * 6.f;
        float d = ob_sdBoite(q, float3(48.f, 48.f, 1.5f));
        d = max(d, 1.35f - length(float2(48.f - abs(p.x), dent.y))); d = max(d, 1.35f - length(float2(48.f - abs(p.y), dent.x)));
        d = max(d, -ob_sdBoite(float3(p.x - 40.f, p.y - 40.f, 0.f), float3(16.f, 16.f, 40.f)));
        float3 c = p - float3(43.f, 43.f, -10.f + 3.f * sin(ctx.tpsAnim * 1.7f)); c.xz = ob_rot2(c.xz, .55f); c.xy = ob_rot2(c.xy, .30f);
        const float carre = ob_sdBoite(c, float3(10.5f, 10.5f, 1.4f));
        id = carre < d ? 1 : 0;
        return min(d * .80f, carre);
    } else if (ctx.prod == 1) {
        // Champignons : trois chapeaux pointus, couleur de miel, sur des pieds fins qui se tordent.
        float dPied = 1e3f, dChap = 1e3f;
        const float3 tetes[3] = {float3(2.f, -30.f, 0.f), float3(-27.f, -4.f, 7.f), float3(26.f, 6.f, -5.f)}; const float rayons[3] = {25.f, 17.f, 14.f};
        for (int i = 0; i < 3; ++i) {
            const float s = saturate((50.f - p.y) / (50.f - tetes[i].y)); const float2 axe = mix(float2(tetes[i].x * .35f, 0.f), tetes[i].xz, s) + float2(3.f * sin(s * 5.f + float(i) * 2.f), 0.f);
            dPied = min(dPied, max((length(p.xz - axe) - 3.2f - 2.2f * (1.f - s)) * .85f, max(tetes[i].y - p.y, p.y - 52.f)));
            const float3 q = p - tetes[i]; const float r = rayons[i], h = -q.y / (r * 1.15f), rho = length(q.xz);
            const float dome = (length(float2(rho / r, max(h, 0.f) + .10f * smoothstep(.75f, 1.f, h))) - 1.f) * r * .80f;
            dChap = min(dChap, max(dome, (-q.y * -1.f - r * .16f + 3.f * rho / r - 3.f)));
        }
        id = dChap < dPied ? 1 : 0;
        return min(dPied, dChap);
    } else if (ctx.prod == 2) {
        // Neon : un cristal ambré, taillé, dans une bulle qui tremble.
        float3 q = p; q.xz = ob_rot2(q.xz, ctx.tpsAnim * .5f);
        const float3 a = abs(q); const float cristal = max((a.x + a.z) * .7071f + a.y * .42f - 24.f, max(a.x, a.z) + a.y * .55f - 27.f) * .74f;
        const float bulle = abs(length(p) - 48.f - 1.6f * sin(p.x * .11f + ctx.tpsAnim * 1.7f) * sin(p.y * .13f - ctx.tpsAnim)) - 1.4f;
        id = cristal < bulle ? 1 : 0;
        return min(cristal, bulle * .9f);
    } else if (ctx.prod == 3) {
        // Herbe : la feuille, un peu en coupe, et sa tige.
        float2 fol; const float creux = 9.f * dot(p.xy, p.xy) / 2700.f + 2.f * sin(p.y * .06f + ctx.tpsAnim * 1.1f);
        const float plan = ob_feuille(p.xy, fol), feuille = max(plan, abs(p.z + creux - 5.f - 2.2f * fol.y) - 1.5f) * .82f;
        const float tige = ob_sdCapsule(p, float3(0.f, 14.f, 4.f), float3(4.f, 52.f, 0.f), 1.9f);
        id = tige < feuille ? 1 : 0;
        return min(feuille, tige);
    }
    // Datura : la fleur, son calice, et la pomme épineuse.
    const float3 q = ob_penche(p - float3(-4.f, 2.f, 0.f)); const float a = atan2(q.z, q.x) + q.y * .012f, r = length(q.xz);
    const float fleur = max((abs(r - ob_trompette(a, q.y)) - 1.1f) * .52f, max(-44.f - q.y, q.y - 36.f - 5.f * cos(5.f * a)));
    const float calice = max((r - 8.6f + .10f * (q.y + 50.f)) * .8f, abs(q.y + 38.f) - 11.f);
    const float3 g = p - float3(33.f, -30.f, 6.f), gn = normalize(g + 1e-4f); const float pomme = (length(g) - 11.f - 5.f * pow(saturate(abs(sin(gn.x * 7.f + 1.f) * sin(gn.y * 7.f) * sin(gn.z * 7.f + 2.f))), .45f)) * .5f;
    const float vert = min(calice, pomme);
    id = vert < fleur ? 1 : 0;
    return min(fleur, vert);
}

static float3 ob_normale(float3 p, ob_Ctx ctx, float eps) {
    int r = 0;
    const float2 e = float2(eps, -eps);
    return normalize(
        e.xyy * ob_carte(p + e.xyy, ctx, r) +
        e.yyx * ob_carte(p + e.yyx, ctx, r) +
        e.yxy * ob_carte(p + e.yxy, ctx, r) +
        e.xxx * ob_carte(p + e.xxx, ctx, r));
}

// La silhouette indique le produit. Son reflet annonce la destination, sans
// ajouter de signal animé ou de texte devant la boule.
static float3 ob_teinteHalo(int prod, int lieu) {
    if (prod == 0) return lieu == 1 ? float3(.15f,.64f,1.f) : float3(.95f,.35f,.85f);
    if (prod == 1) return float3(.98f,.58f,.14f);
    if (prod == 2) return float3(.15f,.96f,.86f);
    if (prod == 3) {
        if (lieu == 0) return float3(.12f,.93f,.58f); // mer
        if (lieu == 1) return float3(.26f,.80f,.98f); // montagne
        return lieu == 2 ? float3(1.f,.72f,.12f) : float3(.38f,.90f,.20f);
    }
    if (lieu == 0) return float3(.96f,.20f,.38f);
    return lieu == 1 ? float3(.79f,.25f,.99f) : float3(.51f,.72f,1.f);
}

// La matière au point touché ; lueur : la part qui brille d'elle-même.
static float3 ob_matiere(float3 p, float3 n, int id, ob_Ctx ctx, thread float& lueur) {
    lueur = .12f;
    if (ctx.prod == 0) {
        // Le motif du buvard : un œil-soleil arc-en-ciel, tourbillonnant, imprimé à travers les carrés détachables.
        const float2 q = (id == 1 ? float2(.80f) + (p.xy - 43.f) / 46.f : p.xy / 46.f) * 1.02f; const float r = length(q), a = atan2(q.y, q.x) / 6.2831853f;
        const float3 arc = .5f + .5f * cos(6.2831853f * (r * 1.35f - a * 2.f - ctx.tpsAnim * .10f + float3(0.f, .36f, .66f)));
        const float rayon = smoothstep(.20f, .36f, abs(fract(a * 12.f + r * .9f - ctx.tpsAnim * .06f) - .5f));
        float3 c = mix(arc * float3(.62f, .52f, .80f), float3(.92f, .84f, .58f), rayon * .72f);
        if (ctx.lieu == 1) c = mix(float3(.024f,.11f,.56f), float3(.08f,.96f,.88f),
            .5f + .5f * sin(q.y * 19.f + sin(q.x * 8.f - ctx.tpsAnim) * 2.f));
        c = mix(c, float3(.90f, .88f, .80f), 1.f - smoothstep(.33f, .35f, length(q * float2(.72f, 1.25f))));
        c = mix(c, arc.zxy * .75f, 1.f - smoothstep(.20f, .215f, r)); c = mix(c, float3(.012f), 1.f - smoothstep(.085f, .10f, r));
        const float2 trait = abs(fract(p.xy / 19.2f) - .5f) * 19.2f, trou = abs(fract(p.xy / 3.2f) - .5f) * 3.2f; // les pointillés à détacher
        const float perfo = max((1.f - smoothstep(.5f, 1.f, 9.6f - trait.x)) * smoothstep(.5f, .9f, trou.y), (1.f - smoothstep(.5f, 1.f, 9.6f - trait.y)) * smoothstep(.5f, .9f, trou.x));
        lueur = .42f; return c * (1.f - (id == 1 ? 0.f : .80f * perfo));
    }
    if (ctx.prod == 1) {
        if (id == 0) return mix(float3(.62f, .56f, .44f), float3(.12f, .26f, .40f), smoothstep(22.f, 52.f, p.y) * .7f); // le pied bleuit
        const float strie = .5f + .5f * sin(atan2(p.z, p.x) * 34.f); lueur = .16f;
        return mix(float3(.86f, .57f, .17f), float3(.52f, .27f, .06f), smoothstep(-.9f, .2f, n.y)) * mix(1.f, .55f + .45f * strie, smoothstep(.0f, .55f, n.y + .25f));
    }
    if (ctx.prod == 2) { lueur = id == 1 ? .55f : .20f; return id == 1 ? mix(float3(.95f, .62f, .18f), float3(1.f, .86f, .52f), saturate(-n.y)) : .5f + .5f * cos(6.2831853f * (n.y * .7f + n.x * .5f + float3(.50f, .18f, .0f))); }
    if (ctx.prod == 3) {
        if (id == 1) return float3(.26f, .40f, .12f);
        float2 fol; ob_feuille(p.xy, fol); lueur = .35f;
        const float nerf = 1.f - smoothstep(.05f, .13f, fol.y), cote = smoothstep(.72f, 1.f, abs(sin(fol.x * 34.f - fol.y * 4.f))) * (1.f - fol.y);
        const float3 vert = mix(float3(.018f,.31f,.033f), float3(.21f,.76f,.07f), saturate(fol.y * .6f + fol.x * .4f));
        return mix(vert, ob_teinteHalo(3, ctx.lieu), max(nerf, cote * .68f));
    }
    if (id == 1) return float3(.13f, .30f, .09f);
    const float3 q = ob_penche(p - float3(-4.f, 2.f, 0.f)); const float a = atan2(q.z, q.x) + q.y * .012f, r = length(q.xz), dedans = step(r, ob_trompette(a, q.y)), e = saturate((q.y + 10.f) / 46.f);
    // Datura : gorge sombre, cinq nervures et un liseré qui suit la dentelle du calice.
    const float pli = pow(.5f + .5f * cos(5.f * a), 6.f);
    const float bord = smoothstep(31.f, 36.f, q.y - 5.f * cos(5.f * a));
    const float3 veine = ob_teinteHalo(4, ctx.lieu);
    const float3 petale = mix(float3(.19f,.045f,.28f), float3(.91f,.82f,.95f), e) * (1.f - .65f * dedans);
    lueur = .18f + .42f * bord;
    return mix(petale, veine, max(.62f * pli, bord));
}

static float ob_profondeur(float zHit, float clipZ) {
    const float z = max(zHit, 2.f);
    return clamp((z - 2.f) * (12000.f / 11998.f) / z, clipZ, 1.f);
}

fragment ob_Sortie objetPixel(Sortie v [[stage_in]],
                              constant Pose& p [[buffer(1)]],
                              constant Camera& c [[buffer(2)]],
                              constant TripU& t [[buffer(10)]]) {
    // Faces avant uniquement : chaque pixel du bloc ne trace qu'un rayon.
    if (dot(v.monde - c.oeil.xyz, v.normal) >= 0.f) discard_fragment();

    const float echelle = max(p.matiere.w, 0.01f);
    const float3 centre = p.centre.xyz;
    const float3 demi = 0.5f * p.taille.xyz;
    const float3 oeil = c.oeil.xyz;
    const float3 vers = v.monde - oeil;
    const float distPixel = max(length(vers), 1.f);
    const float3 rdMonde = vers / distPixel;
    const float3 roMonde = oeil - centre;

    const float3 inv = 1.f / select(rdMonde, float3(1e-6f), abs(rdMonde) < 1e-6f);
    const float3 tA = (-demi - roMonde) * inv;
    const float3 tB = ( demi - roMonde) * inv;
    const float3 tMin3 = min(tA, tB);
    const float3 tMax3 = max(tA, tB);
    const float tEnter = max(max(tMin3.x, tMin3.y), tMin3.z);
    const float tExit = min(min(tMax3.x, tMax3.y), tMax3.z);
    if (tExit <= max(tEnter, 0.f)) discard_fragment();

    ob_Ctx ctx;
    ctx.prod = clamp(int(p.matiere.x + 0.5f), 0, 4);
    ctx.lieu = clamp(int(p.ouvertures[0].cadre.y + 0.5f), 0, 3);
    ctx.age = p.matiere.y;
    ctx.graine = p.matiere.z;
    ctx.echelle = echelle;
    ctx.calme = t.confort > 0.5f;
    ctx.enfer = tripEnfer(t);
    ctx.tpsBal = p.ouvertures[0].cadre.x;
    ctx.tpsAnim = ctx.calme ? 0.f : ctx.tpsBal;
    const float distCentre = max(length(centre - oeil), 1.f);
    ctx.grain = t.reglages.y * distCentre;

    // Balancement de +/- 35° (moitié en Confort) et flottement doux hors Confort.
    const float ampYaw = ctx.calme ? 0.3054326f : 0.6108652f; // 17.5° ou 35°
    const float yaw = ampYaw * sin(ctx.tpsBal * 0.72f + ctx.graine * 6.2831853f);
    const float floteY = ctx.calme ? 0.f : 4.f * sin(ctx.tpsAnim * 1.15f + ctx.graine * 6.2831853f);

    float3 ro = (roMonde - float3(0.f, floteY * echelle, 0.f)) / echelle;
    float3 rd = rdMonde;
    ro.xz = ob_rot2(ro.xz, -yaw);
    rd.xz = ob_rot2(rd.xz, -yaw);

    const float t0 = max(tEnter, 0.f) / echelle;
    const float t1 = tExit / echelle;
    float s = t0;
    float dMin = 1e6f;
    bool touche = false;
    int id = 0;
    const float epsBase = max(0.35f, (ctx.grain / echelle) * 0.45f);

    for (int i = 0; i < 56; ++i) {
        if (s > t1) break;
        const float3 q = ro + rd * s;
        const float d = ob_carte(q, ctx, id);
        dMin = min(dMin, d);
        if (d < epsBase) { touche = true; break; }
        s += max(d * 0.92f, epsBase * 0.6f);
    }

    const float3 teinteHalo = ob_teinteHalo(ctx.prod, ctx.lieu);
    const float lissage = max(1.6f, ctx.grain / echelle);
    // Le halo s'éteint avant le bord de sa boîte : jamais de carré.
    const float3 qPres = abs(ro - rd * dot(ro, rd)) / max(demi / echelle, 1.f);
    const float halo = exp(-max(dMin, 0.f) / (10.f + 1.8f * lissage)) * 0.32f * (1.f - smoothstep(.62f, 1.f, max(qPres.x, qPres.y)));

    if (!touche) {
        if (halo < 0.008f) discard_fragment();
        const float tCentre = max(dot(centre - oeil, rdMonde), tEnter);
        const float zHalo = (oeil + rdMonde * tCentre).z - oeil.z;
        const float forceEnfer = (ctx.enfer && ctx.prod == 4) ? 0.55f : 1.f;
        ob_Sortie out;
        out.couleur = half4(half3(teinteHalo * halo * forceEnfer), half(halo * 0.55f));
        out.profondeur = ob_profondeur(zHalo, v.clip.z);
        return out;
    }

    const float3 qHit = ro + rd * s;
    const float3 nLocal = ob_normale(qHit, ctx, max(0.4f, epsBase));
    float3 nMonde = nLocal;
    nMonde.xz = ob_rot2(nMonde.xz, yaw);
    nMonde = normalize(nMonde);

    const float3 L = normalize(float3(-0.48f, -0.62f, -0.62f));
    const float3 V = -rdMonde;
    const float diff = saturate(dot(nMonde, L));
    const float spec = pow(saturate(dot(nMonde, normalize(L + V))), 24.f);
    const float fresnel = pow(1.f - saturate(dot(nMonde, V)), 3.f);

    float lueur = 0.f;
    const float3 base = ob_matiere(qHit, nLocal, id, ctx, lueur);
    float3 col = base * (0.26f + 0.78f * diff + lueur) + float3(0.95f, 0.96f, 1.f) * spec * (ctx.prod == 0 ? 0.06f : ctx.prod == 3 ? 0.16f : 0.35f) + teinteHalo * fresnel * 0.28f;
    if (ctx.enfer && ctx.prod == 4) col += float3(0.28f, 0.24f, 0.38f) * (0.55f + 0.45f * fresnel);

    // Garde-fou rouge (comme Trip.metal) et adoucissement anti-pénombre léger.
    const float exces = max(0.f, col.r - 0.55f * (col.r + col.g + col.b));
    col.gb += exces * 1.1f;

    if (ctx.prod == 2 && id == 0) { // le cristal, vu à travers sa bulle
        float s2 = s + 3.f; int id2 = 0;
        for (int i = 0; i < 22 && s2 < t1; ++i) {
            const float3 q2 = ro + rd * s2; const float d2 = ob_carte(q2, ctx, id2);
            if (length(q2) < 42.f && id2 == 1 && d2 < 0.5f) {
                float l2 = 0.f; const float3 n2 = ob_normale(q2, ctx, 0.5f); const float3 b2 = ob_matiere(q2, n2, 1, ctx, l2);
                col = mix(col * 0.45f, b2 * (0.55f + 0.9f * saturate(dot(n2, L)) + 1.4f * pow(saturate(dot(reflect(rd, n2), L)), 12.f)), 0.80f); break;
            }
            s2 += max(length(q2) < 44.f ? d2 : 2.5f, 0.8f);
        }
    }
    const float aObjet = (ctx.prod == 2 && id == 0) ? 0.72f : 1.f;
    const float aFin = max(aObjet, halo * 0.55f);
    const float3 pMonde = oeil + rdMonde * (s * echelle);
    const float zHit = pMonde.z - oeil.z;

    ob_Sortie out;
    out.couleur = half4(half3(col * aObjet + teinteHalo * halo * (1.f - aObjet)), half(aFin));
    out.profondeur = ob_profondeur(zHit, v.clip.z);
    return out;
}
