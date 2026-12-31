// Ce qui flotte jusqu'à la vitre. Genres 1 à 16 : les trouvailles (bonus::Loot + 1) ; 21 à 32 : les charmes d'un gardien vaincu (bonus::Charme + 21),
// chacun dans son anneau d'or ; 40 : un éclat (a : sa place dans la ribambelle). b : le charme est visé par la vitre.
enum { bu_or, bu_chrome, bu_verre, bu_rouge, bu_blanc, bu_feu, bu_rose, bu_miel, bu_nuage, bu_disco, bu_arc, bu_noir, bu_vert, bu_eclat, bu_oeil, bu_sucre, bu_bleu };
static void bu_garder(thread float& d, thread int& id, float n, int quoi) { if (n < d) { d = n; id = quoi; } }
static float bu_cadre(float3 p, float r, float e) { const float2 q = abs(p.xy); const float2 k = float2(max(q.x, q.y) - r, p.z); return length(max(abs(k) - e * .55f, 0.f)) - e * .45f; }
static float bu_fleche(float3 p, float2 vers, float t) { // une pointe qui montre où aller
    const float2 q = float2(dot(p.xy, vers), dot(p.xy, float2(-vers.y, vers.x))); return max(length(float3(max(abs(q.y) + q.x * .8f - t * .8f, 0.f), 0.f, max(abs(p.z) - 3.f, 0.f))) - 1.6f, -q.x - t * .35f);
}
static float bu_aimant(float3 p, thread int& id) {
    p.y -= 4.f; const float arc = max(length(float2(length(p.xy) - 21.f, p.z)) - 8.5f, p.y);
    const float2 q = float2(abs(p.x) - 21.f, p.z); const float jambe = max(length(q) - 8.5f, max(-p.y, p.y - 27.f));
    id = p.y > 15.f ? bu_blanc : bu_rouge; return min(arc, jambe);
}
static float bu_flamme(float3 p, thread const RcCtx& c) {
    const float t = c.calme ? 0.f : c.temps; p.x += 5.f * sin(p.y * .09f + t * 5.f) * saturate(.4f - p.y * .02f); p.y += 4.f;
    const float r = 21.f * sqrt(saturate((28.f - p.y) / 30.f)) * smoothstep(-44.f, 12.f, p.y); return (length(p.xz) - max(r, .5f)) * .55f + max(0.f, abs(p.y + 4.f) - 32.f) * .4f;
}
static float bu_coeur(float3 p) { p.y = -p.y; const float x = abs(p.x); p.y = p.y - x * .62f + 4.f; return (length(float3(x, p.y, p.z * 1.5f)) - 25.f) * .62f; }
static float bu_octa(float3 p, float s) { p = abs(p); return (p.x + p.y * .72f + p.z - s) * .52f; }
static float carte(float3 p, thread const RcCtx& c, thread int& id) {
    if (c.genre == 40) { p.xz = rc_tour(p.xz, c.age * 2.4f + c.a * 5.f); id = bu_eclat; return bu_octa(p, 15.f); }
    if (c.genre == 44) { // le jeton : une pièce de borne, une étoile en relief d'un côté comme de l'autre
        p.xz = rc_tour(p.xz, c.calme ? .4f : c.age * 1.9f); const float r = length(p.xy); float e = max(rc_cylindreZ(p, 48.f, 6.f, 2.f), -rc_cylindreZ(float3(p.xy, abs(p.z) - 7.f), 39.f, 3.f, 1.f)); e = max(e, 1.6f - abs(r - 48.f) - .9f * abs(sin(atan2(p.y, p.x + 1e-4f) * 30.f)) - 1.f);
        float2 q = float2(abs(p.x), -p.y); const float2 k1 = float2(.809f, -.588f), k2 = float2(-.809f, -.588f); q -= 2.f * max(dot(k1, q), 0.f) * k1; q -= 2.f * max(dot(k2, q), 0.f) * k2; q.x = abs(q.x); q.y -= 27.f; const float2 ba = float2(-.588f, .809f) * .42f - float2(0, 1); const float h = clamp(dot(q, ba) / dot(ba, ba), 0.f, 27.f);
        const float s = length(q - ba * h) * sign(q.y * ba.x - q.x * ba.y); id = bu_or; return min(e, max(s, abs(p.z) - 7.5f)) * .8f;
    }
    const bool charme = c.genre > 20; const float k = c.l.x / 50.f; p /= k;
    p.xz = rc_tour(p.xz, .55f * sin(c.age * 1.5f + c.graine * 6.f));
    float d = 1e9f; int m = bu_or;
    if (charme) { bu_garder(d, m, rc_toreZ(p, 45.f, 3.6f + 1.6f * c.b), bu_or); p /= .74f; }
    float s = 1e9f; int q = bu_or; const int g = charme ? c.genre + 20 : c.genre;
    if (g == 1 || g == 41) { s = bu_cadre(p, g == 1 ? 33.f : 30.f, 5.f); q = bu_verre; const float2 a = abs(p.xy); bu_garder(s, q, bu_fleche(float3(a - 9.f, p.z), float2(.7071f), 12.f), bu_or); }
    else if (g == 2) { s = bu_cadre(p, 13.f, 4.f); q = bu_verre; const float2 a = abs(p.xy); bu_garder(s, q, bu_fleche(float3(a - 27.f, p.z), float2(-.7071f), 12.f), bu_rose); }
    else if (g == 3) { s = rc_sphere(p - float3(0, -17, 0), 16.f); s = min(s, rc_sphere(float3(abs(p.x) - 19.f, p.y - 15.f, p.z), 16.f)); q = bu_chrome; }
    else if (g == 4 || g == 44) { s = bu_flamme(p, c); q = bu_feu; }
    else if (g == 5) { s = rc_toreZ(p, 37.f, 4.f); q = bu_vert; const float2 r = abs(fract(p.xy / 14.f + .5f) - .5f) * 14.f; bu_garder(s, q, max(min(length(float2(r.x, p.z)), length(float2(r.y, p.z))) - 1.3f, length(p.xy) - 36.f) * .8f, bu_blanc); }
    else if (g == 6) { const float y = abs(p.y); s = max(length(p.xz) - (4.f + y * .62f), y - 30.f) * .75f; q = p.y > 14.f || (p.y < 0.f && y < 15.f) ? bu_miel : bu_verre; bu_garder(s, q, rc_cylindreY(float3(p.x, y - 32.f, p.z), 25.f, 3.5f, 2.f), bu_or); }
    else if (g == 7) { p.xy = rc_tour(p.xy, -.5f); s = rc_ellipse(p - float3(0, -6, 0), float3(15, 34, 15)); q = p.y < -20.f ? bu_rouge : bu_blanc; const float a = atan2(p.z, p.x), n = round(a / 2.0944f) * 2.0944f; float3 r = p; r.xz = rc_tour(r.xz, -n);
        bu_garder(s, q, rc_boite(r - float3(16, 17, 0), float3(9, 10, 1.6f), 1.5f), bu_rouge); bu_garder(s, q, bu_flamme(float3(p.x, 34.f - p.y, p.z) * 1.7f, c) / 1.7f, bu_feu); bu_garder(s, q, rc_sphere(p - float3(0, -12, -13), 6.f), bu_bleu); }
    else if (g == 8) { s = max(rc_toreZ(p, 24.f, 5.5f), -p.y - 2.f); s = min(s, rc_capsule(float3(p.x - 24.f, p.y, p.z), float3(0), float3(0, -20, 0), 5.5f)); q = bu_rose; bu_garder(s, q, rc_cone(p, float3(-24, 4, 0), float3(-24, -24, 0), 14.f, .5f) * .7f, bu_rose); }
    else if (g == 9) { p.y -= 6.f; s = rc_unir(rc_sphere(p, 24.f), rc_cone(p, float3(0, -4, 0), float3(0, -42, 0), 19.f, 1.f) * .75f, 10.f); q = bu_miel; }
    else if (g == 10 || g == 43) s = bu_aimant(p, q);
    else if (g == 11) { s = rc_sphere(p - float3(5, 3, 0), 32.f); q = bu_chrome; bu_garder(s, q, rc_sphere(p - float3(-31, -26, -8), 8.f), bu_or); }
    else if (g == 12) { s = rc_boite(float3(p.x / (1.f + .011f * p.y), p.y - 10.f, p.z / (1.f + .011f * p.y)), float3(25, 20, 21), 5.f) * .75f; q = bu_noir; bu_garder(s, q, rc_toreZ(p - float3(0, -17, 0), 12.f, 4.f), bu_or); }
    else if (g == 13) { const float r = c.calme ? 0.f : 2.f * sin(c.temps * 1.7f); s = rc_unir(rc_sphere(p - float3(-17, 6, 0), 17.f + r), rc_sphere(p - float3(3, -6, 0), 23.f), 9.f); s = rc_unir(s, rc_sphere(p - float3(23, 7, 2), 15.f - r), 9.f); s += 3.f * (rc_nuage(p * .09f + c.graine * 9.f) - .5f); s *= .8f; q = bu_nuage; }
    else if (g == 14) { s = rc_sphere(p - float3(0, 4, 0), 30.f); q = bu_disco; bu_garder(s, q, rc_cylindreY(p - float3(0, -29, 0), 7.f, 4.f, 1.5f), bu_or); }
    else if (g == 15) { const float2 r = float2(length(p.xy - float2(0, 18)) - 28.f, p.z); s = max(length(max(abs(r) - float2(9, 4), 0.f)) - 2.f, p.y - 18.f); q = bu_arc; bu_garder(s, q, rc_unir(rc_sphere(float3(abs(p.x) - 28.f, p.y - 20.f, p.z), 10.f), rc_sphere(float3(abs(p.x) - 18.f, p.y - 24.f, p.z), 7.f), 5.f), bu_nuage); }
    else if (g == 17) { // Braises, trois éclats incandescents
        s = min(bu_octa(p, 23.f), bu_octa(float3(abs(p.x) - 25.f, p.y - 14.f, p.z), 11.f)); q = bu_feu;
    }
    else if (g == 18) { // Sillage, deux croissants de métal rouge
        s = max(rc_toreZ(p, 27.f, 5.f), p.x - 12.f);
        s = min(s, max(rc_toreZ(p, 14.f, 3.f), p.x - 5.f)); q = bu_rouge;
    }
    else if (g == 16) { s = bu_octa(p - float3(0, -20, 0), 17.f); s = min(s, bu_octa(float3(abs(p.x) - 18.f, p.y - 2.f, p.z - 4.f), 16.f)); s = min(s, bu_octa(p - float3(0, 22, -4), 18.f)); q = bu_eclat; }
    else if (g == 42) { s = rc_boite(p - float3(0, 9, 0), float3(17, 17, 5.f), 5.f); for (int i = 0; i < 4; ++i) { const float x = -13.5f + 9.f * float(i); s = rc_unir(s, rc_capsule(p, float3(x, -8, 0), float3(x * 1.25f, i == 0 || i == 3 ? -26.f : -32.f, 0), 4.2f), 2.5f); } s = rc_unir(s, rc_capsule(p, float3(15, 12, 0), float3(30, -4, 0), 4.8f), 4.f); q = bu_vert; }
    else if (g == 45) { s = rc_sphere(p - float3(-15, 7, 0), 18.f); q = bu_chrome; bu_garder(s, q, rc_sphere(p - float3(17, -8, 4), 18.f), bu_or); }
    else if (g == 46) { for (int i = 0; i < 3; ++i) { const float3 r = p - float3(-8.f + 7.f * float(i), -17.f + 17.f * float(i), 0); s = min(s, rc_capsule(r, float3(-24, 0, 0), float3(12, 0, 0), 3.6f)); s = min(s, max(rc_toreZ(r - float3(12, -8, 0), 8.f, 3.6f), -r.x + 12.f)); } q = bu_bleu; }
    else if (g == 47) { s = bu_coeur(p * (1.f + (c.calme ? 0.f : .06f * sin(c.temps * 5.f)))); q = bu_rose; }
    else if (g == 48) { s = rc_ellipse(p, float3(36, 21, 14)); q = bu_blanc; const float2 r = p.xy; if (p.z < 0.f && length(r) < 14.f) q = length(r) < 6.f ? bu_noir : bu_oeil; bu_garder(s, q, abs(rc_ellipse(p - float3(0, 0, 4), float3(39, 25, 12))) - 1.8f, bu_or); }
    else if (g == 49) { s = min(rc_toreZ(p, 32.f, 2.6f), min(rc_toreZ(p, 21.f, 3.2f), rc_sphere(p, 9.f))); q = bu_bleu; }
    else if (g == 50) { s = rc_cylindreZ(p - float3(0, -9, 0), 24.f, 6.f, 4.f); q = bu_sucre; bu_garder(s, q, rc_capsule(p, float3(0, 12, 0), float3(0, 40, 0), 2.6f), bu_blanc); }
    else if (g == 51) { for (int i = 0; i < 3; ++i) s = min(s, rc_cylindreY(p - float3(i == 1 ? 3 : -2, 22.f - 13.f * float(i), 0), 25.f, 5.f, 2.f)); q = bu_or; bu_garder(s, q, bu_octa(p - float3(0, -23, 0), 15.f), bu_eclat); }
    else if (g == 52) { s = rc_sphere(p - float3(0, 4, 0), 11.f); q = bu_blanc; float3 r = p; r.x = abs(r.x) - 23.f; r.xy = rc_tour(r.xy, .5f); bu_garder(s, q, rc_ellipse(r, float3(19, 10, 4)), bu_blanc); bu_garder(s, q, rc_toreY(p - float3(0, -18, 0), 13.f, 2.4f), bu_or); }
    if (charme) s *= .74f;
    bu_garder(d, m, s, q); id = m; return d * k;
}
static void matiere(float3 p, float3 n, int id, thread const RcCtx& c, thread RcMat& m) {
    const float t = c.temps; const float vise = c.genre > 20 && c.genre < 40 ? c.b : 0.f;
    switch (id) {
        case bu_or: m = {float3(.95f, .52f, .10f), .10f + .55f * vise, .9f, .8f, 0.f}; break;
        case bu_chrome: m = {float3(.92f, .95f, 1.f), .04f, 1.f, .9f, 0.f}; break;
        case bu_verre: m = {float3(.08f, .60f, .92f), .50f, 1.f, .1f, .5f}; break;
        case bu_rouge: m = {float3(.88f, .05f, .05f), .14f, .8f, 0.f, .1f}; break;
        case bu_blanc: m = {float3(.96f, .96f, .92f), .14f, .6f, 0.f, .3f}; break;
        case bu_feu: { const float h = saturate(.5f - p.y / c.l.y * .7f); m = {mix(float3(1.f, .62f, .10f), float3(1.f, .20f, .02f), h), 1.35f, .2f, 0.f, 0.f}; break; }
        case bu_rose: m = {float3(.98f, .14f, .42f), .30f, .8f, 0.f, .4f}; break;
        case bu_miel: m = {float3(.98f, .44f, .02f), .28f, 1.f, 0.f, .8f}; break;
        case bu_nuage: m = {float3(.90f, .94f, 1.f), .22f, .1f, 0.f, .9f}; break;
        case bu_disco: { const float2 a = float2(atan2(n.z, n.x) * 2.55f, n.y * 6.f); const float2 f = floor(a); const float h = rc_hash2(f); m = {.35f + .65f * rc_arc(h + .1f * t), .10f + .5f * step(.8f, fract(h * 7.f + (c.calme ? 0.f : .4f * t))), 1.f, .85f, 0.f}; const float2 b = abs(fract(a) - .5f); if (max(b.x, b.y) > .45f) m.couleur *= .25f; break; }
        case bu_arc: { const float k = c.l.x / 50.f; const float r = (length(p.xy / k - float2(0, 18)) - 18.f) / 20.f; m = {rc_arc(.02f + .78f * saturate(1.f - r)), .75f, .3f, 0.f, 0.f}; break; }
        case bu_noir: m = {float3(.16f, .16f, .20f), .0f, .9f, .4f, 0.f}; break;
        case bu_vert: m = {float3(.10f, .74f, .24f), .26f, .6f, 0.f, .3f}; break;
        case bu_eclat: m = {.10f + .90f * rc_arc(c.a * .6f + c.graine * .3f + (c.calme ? 0.f : .12f * t)), .85f, 1.f, .2f, .3f}; break;
        case bu_oeil: m = {float3(.25f, .75f, .70f), .35f, 1.f, 0.f, 0.f}; break;
        case bu_sucre: { const float k = .74f * c.l.x / 50.f; const float2 q = p.xy / k - float2(0, -9); const float a = atan2(q.y, q.x) / 6.2831853f + length(q) * .045f; m = {fract(a * 2.f) < .5f ? float3(.96f, .12f, .32f) : float3(1.f, .97f, .90f), .20f, 1.f, 0.f, .4f}; break; }
        case bu_bleu: m = {float3(.12f, .36f, .98f), .50f, .8f, 0.f, .3f}; break;
    }
}
