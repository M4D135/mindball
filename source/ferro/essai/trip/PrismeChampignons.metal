// Prisme 2, les champignons : on devient minuscule. Une forêt de champignons géants, la nuit ; tout respire, tout luit, puis on
// monte sous un chapeau grand comme une cathédrale, les spores deviennent une galaxie, et le jour se lève sur la clairière.
constant float ch_tau = 6.2831853f;
constant float3 ch_kChapeaux[4] = {float3(.300f, .205f, .060f), float3(.026f, .190f, .185f), float3(.130f, .058f, .270f), float3(.290f, .150f, .200f)};
constant float3 ch_kLueur = float3(.120f, .620f, .520f);  // la lumière des lamelles et du mycélium
constant float3 ch_kOr = float3(.780f, .560f, .200f);

static float ch_souffle(float temps) { return .5f + .5f * sin(temps * .8976f); } // une respiration de sept secondes
static float ch_veine(float2 p, float fin) { return pow(1.f - abs(2.f * tripNuage(p) - 1.f), fin); }

// ── La forêt ────────────────────────────────────────────────────────────────
struct ch_Bois { float d; int quoi; float rho, ang, haut, graine, h, r; }; // quoi : 0 pied, 1 dessus du chapeau, 2 lamelles

// Un champignon ; p.y : hauteur au-dessus du sol.
static ch_Bois ch_champignon(float3 p, float h, float r, float graine, float souffle) {
    ch_Bois b;
    const float u = saturate(p.y / h);
    const float2 q = p.xz - (graine - .5f) * 1.3f * u * u * float2(1.f, .5f);
    const float rho = length(q), R = r * (.96f + .08f * souffle);
    const float pied = max((rho - r * (.120f + .110f * exp(-p.y * 1.2f) + .055f * u * u * u)) * .90f, p.y - h);
    const float dome = (length(float2(rho / R, (p.y - h) / (R * .66f))) - 1.f) * R * .62f;
    const float v = saturate(1.f - rho * rho / (R * R));
    const float creux = (h - .10f * R + .30f * R * v - p.y) * .82f; // sous le chapeau : creusé
    const float chapeau = max(dome, creux);
    b.d = min(pied, chapeau); b.quoi = pied < chapeau ? 0 : dome > creux ? 1 : 2;
    b.rho = rho / R; b.ang = atan2(q.y, q.x); b.haut = p.y; b.graine = graine; b.h = h; b.r = R;
    return b;
}
constant float ch_kCase = 5.8f; // un champignon par case ; on avance sur la frontière entre deux rangées
static ch_Bois ch_foret(float3 p, float souffle, thread float2& centre) {
    const float2 c = floor(p.xz / ch_kCase); const float a = tripMotif(int2(c), 37u), b = tripMotif(int2(c), 191u);
    centre = (c + .5f + (float2(a, b) - .5f) * .20f) * ch_kCase;
    return ch_champignon(float3(p.x - centre.x, p.y, p.z - centre.y), mix(2.3f, 8.6f, .55f * a + .45f * b * b), mix(1.05f, 2.45f, b), a, souffle);
}

// aube : 0 la nuit, 1 le lever du jour.
static float3 ch_brume(float3 d, float aube) {
    const float devant = pow(saturate(dot(d, normalize(float3(.05f, -.10f, 1.f)))), 7.f), haut = saturate(-d.y);
    const float3 nuit = mix(float3(.008f, .024f, .040f), float3(.012f, .010f, .046f), haut) + float3(.105f, .125f, .062f) * devant;
    const float3 jour = mix(float3(.215f, .125f, .125f), float3(.050f, .080f, .160f), smoothstep(0.f, .55f, haut)) + float3(.560f, .360f, .165f) * devant;
    return mix(nuit, jour, aube);
}
static float3 ch_paysage(float3 d, float3 oeil, float temps, float aube, float pixel) {
    const float souffle = ch_souffle(temps);
    const float3 r = float3(d.x, -d.y, d.z), brume = ch_brume(d, aube); // r.y vers le haut
    const float tSol = r.y < -.004f ? oeil.y / -r.y : 1e4f, tMax = min(tSol, 46.f);
    float t = .05f; bool touche = false; ch_Bois b; float2 centre = float2(0.f);
    for (int i = 0; i < 38; ++i) {
        const float3 p = oeil + r * t;
        if (p.y > 10.5f && r.y > 0.f) break;
        b = ch_foret(p, souffle, centre);
        if (b.d < .0025f * t + .002f) { touche = true; break; }
        const float2 f = p.xz / ch_kCase, reste = (float2(r.x > 0.f ? 1.f : 0.f, r.z > 0.f ? 1.f : 0.f) - fract(f)) * ch_kCase;
        const float sortie = min(abs(r.x) > 1e-4f ? reste.x / r.x : 1e4f, abs(r.z) > 1e-4f ? reste.y / r.z : 1e4f) + .02f;
        t += min(b.d, sortie);
        if (t > tMax) break;
    }
    const float3 jourF = float3(2.1f, 1.45f, .95f), lune = mix(float3(.55f, .85f, .95f), jourF, aube);
    const float3 L = normalize(mix(float3(.30f, .72f, .62f), float3(.10f, .32f, .94f), aube));
    float3 c = brume; float loin = 1e4f;
    if (touche) {
        loin = t;
        const float3 p = oeil + r * t; const float e = .004f + .0016f * t; const float2 k = float2(1.f, -1.f); float2 cc;
        #define ch_D(o) ch_champignon(p + (o) * e - float3(centre.x, 0.f, centre.y), b.h, b.r / (.96f + .08f * souffle), b.graine, souffle).d
        const float3 n = normalize(k.xyy * ch_D(k.xyy) + k.yyx * ch_D(k.yyx) + k.yxy * ch_D(k.yxy) + k.xxx * ch_D(k.xxx) + float3(0.f, 1e-6f, 0.f));
        #undef ch_D
        const float dif = saturate(dot(n, L)), ciel = .5f + .5f * n.y, bord = pow(1.f - saturate(-dot(n, r)), 3.f);
        const float3 teinte = ch_kChapeaux[int(b.graine * 97.f) & 3];
        if (b.quoi == 1) {
            // Le dessus : une peau humide, plus sombre au sommet, semée de points de lumière.
            const float n1 = tripNuage(float2(b.ang * 3.f, b.rho * 4.f) + b.graine * 20.f);
            c = teinte * mix(.55f, 1.25f, smoothstep(.1f, .95f, b.rho)) * (.75f + .5f * n1) * (ch_kLueur * .30f * ciel + lune * (dif * 1.15f + .10f));
            const float2 q = float2(cos(b.ang), sin(b.ang)) * b.rho * 4.2f, ce = floor(q); const float a = tripHash(ce + b.graine * 57.f);
            const float ro = length(fract(q) - .5f - (float2(a, fract(a * 41.f)) - .5f) * .45f), pt = (1.f - smoothstep(.15f + .10f * a, .21f + .12f * a + 3.f * pixel * t, ro)) * step(.35f, a);
            c = mix(c, (float3(.62f, .56f, .42f) * (.20f + dif) + mix(ch_kLueur, ch_kOr, .5f) * (.25f + .55f * souffle)) * lune.b, pt * .85f);
            c += mix(teinte * 2.2f, ch_kOr, .35f) * bord * (.30f + 1.2f * saturate(dot(r, L))) * .55f; // la lumière traverse le bord
        } else if (b.quoi == 2) {
            // Les lamelles : la lumière vient d'entre elles, et des ondes la parcourent du pied vers le bord.
            const float N = b.rho > .52f ? 72.f : 36.f, f = abs(fract(b.ang * N / ch_tau) - .5f) * 2.f, flou = saturate(N * pixel * t / max(b.rho * b.r, .05f) * .35f);
            const float lam = mix(smoothstep(.18f, .82f, f), .5f, flou), onde = pow(.5f + .5f * sin(b.rho * 9.f - temps * 1.5f + b.graine * 9.f), 5.f);
            const float3 lueur = mix(ch_kLueur, ch_kOr, step(.5f, fract(b.graine * 13.f)) * .75f);
            c = lueur * (.10f + .75f * lam * (.55f + .45f * souffle) + .55f * onde * lam) * (1.15f - .55f * b.rho) + teinte * .12f;
        } else {
            // Le pied : des fibres d'ivoire, bleuies à la base, éclairées d'en haut par les lamelles.
            const float fib = tripBruit(float2(b.ang * 9.f, b.haut * .7f)) * .6f + tripBruit(float2(b.ang * 23.f, b.haut * 2.1f)) * .4f;
            const float3 iv = mix(float3(.120f, .092f, .066f), float3(.310f, .262f, .190f), fib), bleu = float3(.016f, .070f, .130f);
            c = mix(iv, bleu, smoothstep(1.5f, .1f, b.haut + fib)) * (float3(.05f, .09f, .11f) * ciel + lune * dif * .8f + ch_kLueur * 1.1f * exp(-(b.h - b.haut) * .75f)) + ch_kLueur * bord * .10f;
        }
    } else if (tSol < 46.f) {
        // Le sol : une mousse en coussins, des veines de mycélium où court une sève lumineuse, et un rond de sorcière autour de chaque pied.
        loin = tSol; const float3 p = oeil + r * tSol; b = ch_foret(float3(p.x, .02f, p.z), souffle, centre);
        const float m = tripNuage(p.xz * 1.5f), m2 = tripNuage(p.xz * 1.5f + float2(.10f, .14f)), touffe = tripBruit(p.xz * 13.f), rP = length(p.xz - centre);
        c = mix(float3(.010f, .032f, .014f), float3(.070f, .135f, .032f), m * (.55f + .45f * touffe)) * (lune * (.35f + 2.4f * saturate(m - m2 + .12f)) + ch_kLueur * .25f);
        const float veine = ch_veine(p.xz * .62f + 5.f, 24.f) * (1.f - smoothstep(9.f, 24.f, tSol));
        c += ch_kLueur * veine * (.12f + .9f * pow(.5f + .5f * sin(p.z * .8f + p.x * .3f - temps * 1.6f), 4.f)) * (1.f - .6f * aube);
        c += mix(ch_kLueur, ch_kOr, .3f) * exp(-abs(rP - b.r * 1.05f) * 5.f) * (.12f + .22f * souffle) * (1.f - .6f * aube);
        c *= .35f + .65f * smoothstep(0.f, b.r * .9f, rP);
    }
    // La brume, et des rais de lumière qui tombent entre les chapeaux.
    c = mix(c, brume, loin > 999.f ? 1.f : 1.f - exp(-loin * .018f - loin * loin * .0019f));
    const float rai = tripBruit(float2(atan2(d.x - .10f, .62f - d.y) * 11.f, temps * .10f));
    c += mix(float3(.10f, .17f, .11f), float3(.55f, .34f, .16f), aube) * pow(rai, 4.f) * smoothstep(.45f, -.35f, d.y) * saturate(d.z) * .9f * smoothstep(4.f, 16.f, min(loin, 40.f));
    return c;
}

// ── Les spores : quatre nappes qui viennent vers nous. avance : ce qu'on a parcouru. ────────
static float3 ch_spores(float3 d, float avance, float temps, float force) {
    float3 c = float3(0.f);
    if (d.z < .12f) return c;
    for (int i = 0; i < 4; ++i) {
        const float z = fract(avance + float(i) * .25f), e = mix(13.f, 1.5f, z), vie = smoothstep(0.f, .25f, z) * smoothstep(1.f, .72f, z), g = floor(avance + float(i) * .25f) * 7.f + float(i) * 31.f;
        const float2 q = d.xy / d.z * e + float2(.35f * sin(temps * .31f + float(i)), temps * .10f) + g, k = floor(q); const float a = tripHash(k);
        if (a < .42f) continue;
        const float r = length(fract(q) - .5f - (float2(fract(a * 17.f), fract(a * 57.f)) - .5f) * .55f);
        c += mix(ch_kLueur, ch_kOr, step(.62f, fract(a * 91.f))) * (exp(-r * r * 260.f) * 1.5f + exp(-r * r * 38.f) * .20f) * vie * (.45f + .55f * sin(temps * 1.4f + a * 40.f));
    }
    return max(c, 0.f) * force;
}

// ── Sous le grand chapeau : un plafond de lamelles, un pied comme une tour. monte : 0 en bas, 1 contre les lamelles. ───────
static float3 ch_sousChapeau(float3 vue, float monte, float temps, float pixel) {
    const float leve = -.62f * smoothstep(0.f, .45f, monte), cl = cos(leve), sl = sin(leve); // on lève la tête
    const float3 d = float3(vue.x, cl * vue.y + sl * vue.z, cl * vue.z - sl * vue.y);
    const float H = mix(12.f, 1.3f, monte), Z = mix(10.5f, 4.2f, monte), souffle = ch_souffle(temps);
    float3 c = ch_brume(d, 0.f) * .8f; float t = 1e4f;
    if (d.y < -.012f) {
        t = H / -d.y; const float2 q = d.xz * t - float2(0.f, Z); const float rho = length(q), ang = atan2(q.y, q.x);
        if (rho < 34.f) {
            const float N = rho < 4.f ? 44.f : rho < 9.f ? 88.f : rho < 19.f ? 176.f : 352.f, onduleux = .10f * sin(rho * .55f + ang * 3.f + temps * .3f);
            const float x = (ang + onduleux / max(rho, 1.f)) * N / ch_tau, f = abs(fract(x) - .5f) * 2.f, flou = smoothstep(.10f, .40f, N / ch_tau * pixel * t / max(rho, .4f) / max(-d.y, .06f)); // plus fines que l'image : un dégradé
            const float lam = mix(smoothstep(.10f, .95f, f), .48f, flou), fond = mix(1.f - smoothstep(.0f, .30f, f), .15f, flou);
            const float onde = pow(.5f + .5f * sin(rho * .75f - temps * 1.7f), 6.f), fibre = mix(tripBruit(float2(x * 1.7f, rho * 2.6f)), .5f, flou);
            const float3 chair = mix(float3(.034f, .016f, .080f), float3(.330f, .185f, .115f), lam) * (.62f + .55f * fibre);
            const float onde2 = pow(.5f + .5f * sin(rho * .42f + ang * 5.f - temps * 1.1f), 5.f); // des bras qui tournent
            c = chair * (.34f + .26f * souffle) + ch_kLueur * fond * (.40f + 1.9f * onde + .8f * onde2) + mix(ch_kOr, float3(.72f, .24f, .62f), onde2) * lam * (.34f * onde + .20f * onde2);
            c *= .30f + .85f * exp(-rho * .055f);
            c = mix(c, ch_brume(d, 0.f), saturate(1.f - exp(-t * .020f)) * .9f + .1f * smoothstep(28.f, 34.f, rho));
        } else t = 1e4f;
    }
    const float rp = 1.55f, A = dot(d.xz, d.xz), B = -Z * d.z, D = B * B - A * (Z * Z - rp * rp);
    if (D > 0.f) {
        const float tp = (-B - sqrt(D)) / max(A, 1e-4f);
        if (tp > 0.f && tp < t) {
            const float3 p = d * tp; const float2 n = (p.xz - float2(0.f, Z)) / rp; const float ang = atan2(n.x, -n.y), y = p.y + H; // y : sous le plafond
            const float fib = tripBruit(float2(ang * 15.f, y * .55f)) * .6f + tripBruit(float2(ang * 41.f, y * 1.4f)) * .4f, jupe = smoothstep(.35f, 0.f, abs(y - 3.1f - .25f * sin(ang * 9.f)));
            float3 pied = mix(float3(.095f, .072f, .058f), float3(.340f, .285f, .205f), fib) * (.16f + .84f * saturate(-n.y)) * (.20f + 1.5f * exp(-y * .22f));
            pied += ch_kLueur * (.30f * exp(-y * .5f) + .10f * pow(1.f - saturate(-n.y), 2.f)) + float3(.24f, .19f, .13f) * jupe * .7f;
            // Des veines de lumière montent en vrille le long du pied, jusqu'aux lamelles.
            const float vrille = fract(ang / ch_tau * 3.f + .16f * y + .10f * sin(y * .9f + ang * 2.f) + temps * .13f), brin = abs(vrille - .5f), seve = pow(.5f + .5f * sin(y * 1.1f + temps * 2.3f), 3.f);
            pied += mix(ch_kLueur, float3(.80f, .30f, .62f), smoothstep(5.f, .5f, y)) * (smoothstep(.055f, .010f, brin) * (.55f + 1.3f * seve) + .22f * exp(-brin * 9.f)) * exp(-y * .07f);
            c = mix(pied, ch_brume(d, 0.f), 1.f - exp(-tp * .028f));
        }
    }
    return c;
}

// ── La galaxie de spores : le mycélium comme une toile d'étoiles. ───────────
static float3 ch_galaxie(float3 d, float avance, float temps) {
    const float2 q = d.xy / max(d.z, .10f); const float r = length(q);
    const float n = tripNuage(q * 1.4f + 3.f + avance * .4f), m = tripNuage(q * 2.7f - avance * .5f + n * 1.5f);
    float3 c = mix(float3(.006f, .008f, .026f), float3(.060f, .030f, .130f), n) + float3(.020f, .130f, .140f) * smoothstep(.45f, .85f, m) + float3(.240f, .165f, .080f) * pow(m, 3.f) * exp(-r * r * 1.6f);
    for (int i = 0; i < 3; ++i) {
        const float z = fract(avance * .8f + float(i) / 3.f), e = mix(5.6f, .9f, z), vie = smoothstep(0.f, .3f, z) * smoothstep(1.f, .7f, z);
        const float2 u = q * e + 7.3f * float(i) + floor(avance * .8f + float(i) / 3.f) * 3.1f; const float v = ch_veine(u, 30.f);
        c += mix(ch_kLueur, float3(.52f, .36f, .86f), float(i) * .5f) * v * vie * (.22f + 1.1f * pow(.5f + .5f * sin(length(u) * 3.1f - temps * 2.1f), 6.f));
    }
    return c + ch_kOr * exp(-r * r * 26.f) * .55f;
}

float3 prismeBEnvol(float3 regard, float envol, float retour, float temps, float battement, float mesure, float pixel) {
    const float3 d = normalize(regard);
    const float actes[3] = {.34f, .62f, .82f};
    float3 c;
    if (envol < actes[0]) { // minuscule, entre les pieds, puis on décolle
        const float s = envol / actes[0];
        c = ch_paysage(d, float3(.10f * sin(temps * .3f), 1.05f + 2.6f * s * s, temps * .55f + 15.f * s), temps, 0.f, pixel);
    } else if (envol < actes[1]) c = ch_sousChapeau(d, smoothstep(actes[0] - .05f, actes[1] + .02f, envol), temps, pixel);
    else if (envol < actes[2]) c = ch_galaxie(d, (envol - actes[1]) * 9.f + temps * .02f, temps);
    else { // le jour se lève sur la clairière
        const float s = (envol - actes[2]) / (1.f - actes[2]);
        c = ch_paysage(d, float3(0.f, 4.6f - 3.0f * smoothstep(0.f, 1.f, s), temps * .55f + 40.f + 9.f * s), temps, 1.f, pixel);
    }
    // D'un acte à l'autre, on traverse un nuage de spores.
    float nuee = 0.f;
    for (int i = 0; i < 3; ++i) nuee = max(nuee, smoothstep(actes[i] - .045f, actes[i] - .004f, envol) * (1.f - smoothstep(actes[i] + .004f, actes[i] + .055f, envol)));
    if (nuee > .002f) {
        const float n = tripNuage(d.xy * 2.8f + float2(temps * .06f, temps * .19f));
        c = mix(c, mix(float3(.020f, .060f, .050f), float3(.330f, .300f, .130f), smoothstep(.22f, .80f, n)), smoothstep(0.f, 1.f, nuee * 1.8f - (1.f - n) * .8f));
    }
    return c + ch_spores(d, envol * 4.f + temps * .045f, temps, .55f + .9f * nuee + .5f * step(actes[1], envol) * step(envol, actes[2])) + ch_kLueur * battement * .012f;
}

// ── Le couloir ──────────────────────────────────────────────────────────────
// 1. La nuit tombe en forêt : mousse au sol, écorce aux murs, et des points qui s'allument par vagues.
static float3 ch_fond(TripPoint p, float2 q) {
    const float n = tripNuage(q * .0045f), g = tripNuage(q * .021f + n * 2.f);
    if (p.sorte == 2) return mix(float3(.008f, .024f, .014f), float3(.060f, .096f, .030f), g * (.6f + .4f * tripBruit(q * .16f)));
    if (p.sorte == 1) return mix(float3(.008f, .022f, .034f), float3(.030f, .058f, .088f), g);
    const float ecorce = 1.f - abs(2.f * tripNuage(float2(q.y * .030f + g * 1.4f, q.x * .0052f)) - 1.f); // des sillons qui montent
    return mix(float3(.018f, .012f, .022f), float3(.135f, .084f, .058f), ecorce * (.5f + .5f * g));
}
static float2 ch_plan(TripPoint p) { return p.sorte == 0 ? float2(p.repos.y, p.repos.z + p.chemin) : p.sorte <= 2 ? float2(p.bord, p.repos.z + p.chemin) : tripPlan(p); }
static float3 ch_lucioles(float2 q, float temps, float grain) {
    const float2 u = q / 58.f, c = floor(u); const float a = tripHash(c + 71.f);
    if (a < .45f) return float3(0.f);
    const float r = length(fract(u) - .5f - (float2(fract(a * 13.f), fract(a * 47.f)) - .5f) * .6f) * 58.f, vague = pow(.5f + .5f * sin(q.y * .0042f - temps * 1.2f + a), 4.f);
    return mix(ch_kLueur, ch_kOr, step(.75f, fract(a * 29.f))) * (exp(-r * r / (9.f + grain * grain)) + .22f * exp(-r * r / 150.f)) * (.10f + .90f * vague);
}
float3 prismeBCouleur(TripPoint p, float3 jeu) {
    const float2 q = ch_plan(p); const float l = tripLum(jeu);
    if (p.sorte > 2) return mix(jeu, ch_fond(p, q) * (1.f + 3.f * l) + float3(.05f, .10f, .08f) * l, .62f);
    return ch_fond(p, q) * (.55f + 3.0f * l) + ch_lucioles(q, p.temps, p.grain) * .75f;
}
// 2. Les champignons poussent : chapeaux vus d'en haut au sol, lamelles vues d'en dessous au plafond, étagères sur les murs.
static void ch_pousse(TripPoint p, float2 q, float cote, float graine, float souffle, thread float3& c) {
    const float2 u = q / cote, k = floor(u); const float a = tripMotif(int2(k), uint(graine)), b = tripMotif(int2(k), uint(graine) + 77u);
    if (a < .22f) return;
    const float2 f = (u - k - .5f - (float2(b, fract(a * 37.f)) - .5f) * .30f) * cote; const float R = cote * mix(.20f, .35f, b) * (.96f + .08f * souffle), px = p.grain / R + .015f;
    const float3 teinte = ch_kChapeaux[int(a * 97.f) & 3];
    if (p.sorte == 0) {
        const float2 e = float2(f.y / R, f.x / (R * .46f)); const float rho = length(float2(e.x, max(e.y, 0.f) + min(e.y, 0.f) * 2.6f));
        const float ombre = 1.f - smoothstep(.55f, 1.45f, length(float2(e.x * .92f, e.y - .85f)));
        c *= 1.f - .72f * ombre;
        const float m = 1.f - smoothstep(1.f - px, 1.f + px, rho);
        if (m <= 0.f) return;
        const float bande = .5f + .5f * sin(rho * 17.f + 2.f * tripBruit(e * 3.f + a * 9.f)), tranche = smoothstep(.80f, .92f, rho) * step(0.f, e.y);
        float3 s = teinte * (.40f + 1.0f * bande) * (.35f + .85f * saturate(.75f - e.y * .55f));
        s = mix(s, float3(.460f, .390f, .260f) * .8f, tranche * .85f) + mix(ch_kLueur, ch_kOr, a) * tranche * (.10f + .28f * souffle);
        c = mix(c, s, m); return;
    }
    const float rho = length(f) / R;
    c *= 1.f - .65f * (1.f - smoothstep(.75f, 1.40f, length(f / R - float2(.16f, .20f))));
    const float m = 1.f - smoothstep(1.f - px, 1.f + px, rho);
    if (m <= 0.f) return;
    float3 s;
    if (p.sorte == 2) {
        const float3 n = float3(f / R, sqrt(max(1.f - rho * rho, 0.f)));
        const float2 v = f / R * 2.9f, kv = floor(v); const float h = tripMotif(int2(kv), uint(a * 16777216.f)), pt = 1.f - smoothstep(.20f, .28f + px * 2.f, length(fract(v) - .5f - (float2(h, fract(h * 17.f)) - .5f) * .4f));
        s = teinte * (.35f + 1.15f * saturate(dot(n, normalize(float3(-.45f, -.35f, .82f))))) + teinte * pow(rho, 5.f) * .8f;
        s = mix(s, float3(.480f, .420f, .300f), pt * step(.3f, h) * .8f) + mix(ch_kLueur, ch_kOr, .5f) * pt * step(.3f, h) * souffle * .20f;
    } else {
        const float N = 44.f, ang = atan2(f.y, f.x), lam = mix(smoothstep(.15f, .9f, abs(fract(ang * N / ch_tau) - .5f) * 2.f), .5f, saturate(N * p.grain / max(length(f), 1.f) * .3f));
        const float onde = pow(.5f + .5f * sin(rho * 7.f - p.temps * 1.6f + a * 9.f), 5.f), pied = 1.f - smoothstep(.17f, .20f + px, rho);
        s = mix(ch_kLueur * (.16f + .62f * lam * (.4f + .6f * souffle) + .5f * onde * lam) * (1.1f - .6f * rho), float3(.300f, .250f, .180f) * (.5f + .5f * tripBruit(f * .3f)), pied) + teinte * .10f;
    }
    c = mix(c, s, m);
}
float3 prismeBMatiere(TripPoint p, float3 couleur, texture2d<float> hdr) {
    if (p.sorte > 2) return couleur;
    const float2 q = ch_plan(p); const float souffle = ch_souffle(p.temps), l = tripLum(couleur);
    float3 c = couleur;
    ch_pousse(p, q, 118.f, 11.f, souffle, c); ch_pousse(p, q + float2(61.f, 97.f), 205.f, 43.f, souffle, c);
    const float loin = 1.f - exp(-p.distance / 5200.f);
    return mix(c, float3(.016f, .058f, .060f) + l * .3f, loin * .75f) + ch_lucioles(q + 31.f, p.temps, p.grain) * .35f;
}
// 3. Les murs se creusent entre des pieds géants, et respirent.
constant float ch_kPied = 560.f;
float2 prismeBRelief(float3 repos, float2 demi, float temps, float battement) {
    const float creux = .5f - .5f * cos(repos.z * (ch_tau / ch_kPied)), souffle = .72f + .28f * sin(temps * .8976f - repos.z * .0011f);
    const float2 u = abs(repos.xy) / max(demi, float2(1.f)); const float flanc = smoothstep(.02f, .75f, 1.f - min(u.x, u.y));
    return float2(.25f, .33f) * creux * souffle * (.40f + .60f * flanc);
}
// 4. Entre les pieds, la forêt.
TripLieu prismeBLieu(TripPoint p, float k) {
    TripLieu l = tripLieuFerme();
    if (p.sorte > 2) return l;
    const float k1 = saturate(k), k2 = saturate(k - 1.f), g = max(p.grain, .5f), souffle = ch_souffle(p.temps), front = lieuFront(p.distance, k1);
    const float z = p.repos.z, dz = (abs(fract(z / ch_kPied + .5f) - .5f)) * ch_kPied; // 0 au milieu d'un pied (là où le mur ne recule pas)
    const float fond = smoothstep(0.f, 60.f + g, p.distance - mix(7800.f, 2100.f, k1)) * smoothstep(0.f, .1f, k1);
    if (p.sorte < 2 && max(front, fond) < .002f) return l;
    const float n = tripNuage(float2(p.bord, z + p.chemin) * .010f);
    if (p.sorte == 0) {
        const float y = p.repos.y / max(p.demi.y, 1.f), w = mix(150.f, 58.f, smoothstep(0.f, 1.f, k1)) * (1.f + .55f * pow(abs(y), 3.f)) * (1.f - .75f * k2) + 10.f * (n - .5f);
        const float x = saturate(dz / max(w, 1.f)), fib = tripBruit(float2(dz * .10f, p.repos.y * .010f)) * .6f + tripBruit(float2(dz * .27f, p.repos.y * .03f)) * .4f;
        l.ciel = smoothstep(w - g, w + g + 2.f, dz) * front;
        l.couleur = mix(float3(.070f, .055f, .045f), float3(.330f, .275f, .195f), fib) * (.12f + .95f * sqrt(max(1.f - x * x, 0.f))) + ch_kLueur * (.10f * x * x * x + .14f * smoothstep(.2f, -1.f, y) * (.5f + .5f * souffle));
        l.part = (1.f - l.ciel) * front;
    } else if (p.sorte == 1) {
        // Au plafond, le dessous des grands chapeaux, un par paire de pieds ; le ciel de la forêt autour.
        const float2 q = float2(p.repos.x, (fract(z / ch_kPied + .5f) - .5f) * ch_kPied); const float R = mix(330.f, 235.f, k1) * (1.f - .8f * k2), rho = length(q) / max(R, 1.f), ang = atan2(q.y, q.x), N = 84.f;
        const float lam = mix(smoothstep(.12f, .92f, abs(fract(ang * N / ch_tau) - .5f) * 2.f), .5f, saturate(N * g / max(length(q), 1.f) * .3f)), onde = pow(.5f + .5f * sin(rho * 8.f - p.temps * 1.7f), 5.f);
        l.ciel = smoothstep(1.f - g / max(R, 1.f), 1.f + g / max(R, 1.f) + .01f, rho) * front;
        l.couleur = ch_kLueur * (.10f + .60f * lam * (.45f + .55f * souffle) + .60f * onde * lam) * (1.1f - .6f * rho) + float3(.10f, .07f, .05f) * lam;
        l.part = (1.f - l.ciel) * front;
    } else l.ciel = smoothstep(-.03f, .03f, n - mix(.98f, -.05f, k2)) * step(.001f, k2); // la mousse tient jusqu'à l'envol
    l.ciel = max(l.ciel, fond);
    l.verre = mix(float3(.80f, .95f, .92f), float3(1.f), k2);
    return l;
}
