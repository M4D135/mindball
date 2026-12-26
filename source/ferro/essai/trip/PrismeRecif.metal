// Prisme 1, le récif : on respire sous l'eau. Un jardin de corail où chaque polype s'ouvre et se ferme, des bancs de poissons qui
// tournent comme une seule bête ; puis les méduses, une baleine faite de ciel étoilé, et la remontée vers le soleil.
constant float re_tau = 6.2831853f;
constant float3 re_kTeintes[6] = {float3(.560f, .150f, .420f), float3(.640f, .330f, .110f), float3(.340f, .560f, .120f), float3(.060f, .500f, .540f), float3(.330f, .170f, .640f), float3(.640f, .520f, .140f)};
constant float3 re_kEau = float3(.070f, .420f, .500f);

static float2 re_rot(float2 p, float a) { const float c = cos(a), s = sin(a); return float2(c * p.x - s * p.y, s * p.x + c * p.y); }
static float re_smin(float a, float b, float k) { const float h = max(k - abs(a - b), 0.f) / k; return min(a, b) - h * h * k * .25f; }
static float re_tube(float3 p, float3 a, float3 b, float r) { const float3 v = p - a, w = b - a; return length(v - w * saturate(dot(v, w) / dot(w, w))) - r; }
static float3 re_teinte(float h, float temps) { const float x = fract(h + .012f * temps) * 6.f; const int i = int(x); return mix(re_kTeintes[i % 6], re_kTeintes[(i + 1) % 6], smoothstep(.55f, 1.f, x - float(i))); }
static float3 re_garde(float3 c) { const float e = max(0.f, c.r - .54f * (c.r + c.g + c.b)); c.gb += e * 1.1f; return max(c, 0.f); }
static float re_caustique(float2 p, float temps) { // le filet de lumière que la surface pose sur tout ; p en mètres
    const float2 w = float2(tripBruit(p * .9f + temps * .21f), tripBruit(p * .9f + float2(7.f, 3.f) - temps * .17f)); const float a = 1.f - abs(2.f * tripBruit(p * 1.25f + w * 1.5f + temps * .10f) - 1.f), b = 1.f - abs(2.f * tripBruit(p * 1.9f - w * 1.3f - temps * .13f + 5.f) - 1.f);
    return .62f * pow(a, 7.f) + .45f * pow(b, 8.f);
}
static float re_meandre(float2 p) { return smoothstep(.30f, .70f, .5f + .5f * sin(30.f * tripNuage(p))); } // les sillons d'un corail cerveau
static float re_polype(float2 p, float graine, float ouvre, thread float& coeur) { // une peau de petites fleurs à huit pétales
    const int2 k = int2(floor(p)); const float a = mc_h(k + int2(31, 7) * int(round(graine * 256.f))); const float2 f = fract(p) - .5f - (float2(a, fract(a * 41.f)) - .5f) * .22f; const float r = length(f), o = mix(.22f, .42f, saturate(ouvre + .5f * a - .25f));
    coeur = smoothstep(.12f, .05f, r); return smoothstep(o, o - .10f, r * (1.f + .22f * cos(8.f * atan2(f.y, f.x) + a * 6.f)));
}

// ── Le jardin ───────────────────────────────────────────────────────────────
// Une case de sable, un corail. Le rayon saute de case en case et ne marche que dans la boule du corail qu'il traverse.
constant float re_kCase = 3.0f, re_kGrand = 15.f;
struct re_Cas { int quoi; float g, b, R, h, ca, sa, rb, hb; }; // quoi : 1 cerveau, 2 table, 3 tubes, 4 bois de cerf, 5 gorgone (0 sable, 6 massif)
static float re_sol(float2 p) { return .17f * sin(p.x * .61f + 1.3f * sin(p.y * .23f)) + .13f * sin(p.y * .47f + p.x * .19f) + .05f * sin(p.x * 1.7f - p.y * 1.3f); }
static float2 re_centre(float2 k, float2 h) { return (k + .5f + (h - .5f) * .16f) * re_kCase + float2(k.x == 0.f ? .30f : k.x == -1.f ? -.30f : 0.f, 0.f); }
static float re_taille(float2 k, float b) { return abs(k.x + .5f) < 1.f ? .40f * b : b; } // au bord du chemin, plus petits : on passe
static re_Cas re_cas(float g, float b) {
    re_Cas s; s.g = g; s.b = b; s.R = mix(.62f, 1.15f, b); const float k = fract(g * 7.31f) * 5.f; s.quoi = k < 1.25f ? 1 : k < 2.35f ? 2 : k < 3.45f ? 3 : k < 4.35f ? 4 : 5; s.h = s.quoi == 2 ? .60f + 1.05f * b : s.R;
    const float a = s.quoi == 5 ? (g - .5f) * 1.4f : g * 9.f; s.ca = cos(a); s.sa = sin(a); const float R = s.R;
    if (s.quoi == 1) { s.hb = .18f * R; s.rb = 1.09f * R; } else if (s.quoi == 2) { s.hb = .55f * s.h; s.rb = length(float2(min(R * 1.28f, 1.34f) * 1.12f, .55f * s.h + .30f)); } else if (s.quoi == 3) { s.hb = .80f * R; s.rb = 1.28f * R; } else if (s.quoi == 4) { s.hb = .62f * R; s.rb = 1.10f * R; } else { s.hb = 1.02f * R; s.rb = 1.26f * R; }
    return s;
}
static float3 re_pli(float3 q) { q.xz = float2(.7518f * q.x - .6594f * q.z, .6594f * q.x + .7518f * q.z); q.xy = float2(.8678f * q.x - .4969f * q.y, .4969f * q.x + .8678f * q.y); q.zy = float2(.9359f * q.z - .3523f * q.y, .3523f * q.z + .9359f * q.y); return q; }
static float re_tuyau(float2 q, float y, float hh, float R) { const float r = R * (.13f + .055f * saturate(y / hh)), l = length(q); return max(max(l - r, y - hh), y > hh - .45f ? r - .055f - l : -1.f) * .85f; }
__attribute__((noinline)) static float re_corail(float3 p, re_Cas s, float temps) {
    const float R = s.R;
    if (s.quoi == 1) { const float3 e = p - float3(0.f, R * .18f, 0.f); return (length(e * float3(1.f, 1.12f, 1.f)) - R * (1.f + .045f * sin(e.x * 3.1f / R + s.g * 9.f) * sin(e.z * 2.7f / R + 1.f))) * .86f; }
    if (s.quoi == 2) { const float rho = length(p.xz), a = atan2(p.z, p.x), bo = min(R * 1.28f, 1.34f) * (1.f + .08f * sin(a * 5.f + s.g * 20.f)), y = s.h + .20f * rho * rho / (bo * bo); return min(max(abs(p.y - y) - .05f - .09f * saturate(1.f - rho / bo), rho - bo) * .66f, max(rho - mix(.40f, .15f, saturate(p.y / s.h)) - .35f * smoothstep(s.h - .45f, s.h, p.y), p.y - s.h) * .8f); }
    if (s.quoi == 3) { const float rho = length(p.xz), a = atan2(p.z, p.x) + s.g * 20.f, id = round(a / 1.2566371f), al = a - id * 1.2566371f, n = id - 5.f * floor(id / 5.f), hh = R * (.75f + 1.05f * fract(s.g * 13.f + n * .37f)), u = saturate(p.y / hh), ba = .05f * sin(temps * .7f + s.g * 9.f) * u; return min(re_tuyau(float2(rho * cos(al) - .40f * R * (1.f + .50f * u) - ba, rho * sin(al)), p.y, hh, R), re_tuyau(p.xz - ba, p.y, R * 1.35f, R)); }
    if (s.quoi == 4) { float3 q = p / R; q.xz = float2(s.ca * q.x - s.sa * q.z, s.sa * q.x + s.ca * q.z); float e = 1.f, d = re_tube(q, float3(0.f, -.1f, 0.f), float3(0.f, .34f, 0.f), .115f); for (int j = 0; j < 4; ++j) { q.y -= .34f; q.xz = abs(q.xz); q = re_pli(q) * 1.42f; e *= 1.42f; d = min(d, re_tube(q, float3(0.f), float3(0.f, .36f, 0.f), .105f) / e); } return d * R * .82f; }
    float3 q = p; q.xz = float2(s.ca * q.x - s.sa * q.z, s.sa * q.x + s.ca * q.z); q.z += (.10f * sin(q.x * 2.2f + temps * .8f) + .08f * sin(temps * .6f + s.g * 9.f)) * p.y; const float2 e = q.xy - float2(0.f, R * 1.02f);
    return min(max(abs(q.z) - .030f, length(e) - R * (1.12f + .06f * sin(e.x * 6.f / R + s.g * 9.f))) * .72f, re_tube(q, float3(0.f, -.1f, 0.f), float3(0.f, R * .5f, 0.f), .07f));
}
static float re_dome(float3 q, float g) { return length(q) - 1.f - .105f * sin(q.y * 4.6f + g * 9.f + 2.1f * sin(q.x * 3.1f + g * 5.f)) - .060f * sin(q.x * 6.1f + q.z * 3.7f + g * 20.f) * sin(q.y * 7.3f + q.z * 5.f); } // un massif, dans sa boule
static float3 re_eau(float3 d, float temps) {                                      // l'eau au loin ; d.y vers le bas
    const float haut = saturate(-d.y), bas = saturate(d.y); float3 c = mix(float3(.012f, .092f, .165f), float3(.036f, .250f, .320f), pow(haut, .80f)); c = mix(c, float3(.006f, .030f, .085f), smoothstep(0.f, .5f, bas)); c += float3(.040f, .012f, .080f) * exp(-abs(d.y) * 7.f);
    return c + float3(.12f, .25f, .22f) * pow(saturate(dot(d, normalize(float3(.12f, -.62f, .78f)))), 9.f);
}
static float3 re_banc(float2 g, float Z, float sens, int nappe, float temps, float px, thread float& plein) { // une nappe de poissons à Z mètres
    // L'indice du banc et la case fixent chaque poisson. Un arrondi
    // flottant sur h se verrait jusqu'à sa taille (multiplication par 911).
    const float graine = .21f + .23f * float(nappe);
    float2 q = g * Z; q.y += .55f * sin(q.x * .33f + temps * .35f + graine * 9.f); q.x -= sens * temps * (.8f + .5f * graine); const float2 e = float2(.92f, .50f), k = floor(q / e); const float h = mc_h(int2(k) + int2(37, 61) * (nappe + 1)); plein = 0.f;
    if (h > smoothstep(.45f, .80f, tripBruit(k * .13f + graine * 20.f)) * .85f) return float3(0.f);
    float2 f = ((fract(q / e) - .5f) * e - (float2(fract(h * 171.f), fract(h * 431.f)) - .5f) * float2(.30f, .16f)) / (.24f + .10f * fract(h * 911.f)); f.x *= sens; f.y += .10f * sin(temps * 8.f + h * 90.f) * saturate(-f.x); // la tête vers l'avant
    const float a = .04f + 2.f * px * Z / .28f, corps = (length(f * float2(.78f, 1.75f)) - .66f), queue = max(abs(f.y) + (f.x + .72f) * .75f, -f.x - 1.28f) - .02f, nage = max(length((f - float2(-.05f, .30f)) * float2(1.f, 1.6f)) - .30f, -9.f); plein = 1.f - smoothstep(-a, a, min(min(corps, queue), nage));
    if (plein <= 0.f) return float3(0.f);
    const float3 t = re_teinte(graine * 3.f + .16f * step(.8f, h * 2.f), 0.f); float3 c = mix(t * 1.25f, float3(.62f, .66f, .50f), smoothstep(.10f, .06f, abs(f.x - .28f)) + smoothstep(.10f, .06f, abs(f.x + .20f))) * (.62f - .55f * f.y) + float3(.05f, .16f, .18f); c *= 1.f - .9f * smoothstep(.11f + a, .06f, length(f - float2(.52f, -.10f))); return c;
}
static float3 re_paysage(float3 d, float3 oeil, float temps, float vivant, float pixel) {
    const float3 r = float3(d.x, -d.y, d.z); float3 eau = re_eau(d, temps); { const float az = atan2(r.x, r.z); for (int i = 0; i < 2; ++i) { const float h = (i ? -.035f : .055f) + .13f * tripBruit(float2(az * (i ? 5.f : 3.f) + oeil.z * (i ? .012f : .005f) + float(i) * 9.f, 1.f)) - .02f * float(i); eau = mix(eau, i ? float3(.007f, .052f, .096f) : float3(.010f, .078f, .135f), smoothstep(.012f, -.012f, r.y - h) * smoothstep(-.5f, .0f, r.y) * .85f); } } // les récifs du fond
    float tm = 38.f, graine = 0.f; int quoi = -1; float3 loc = float3(0.f); re_Cas s = re_cas(.5f, .5f);
    if (r.y < -.004f) { float t = oeil.y / -r.y; for (int i = 0; i < 4; ++i) t = (oeil.y - re_sol(oeil.xz + r.xz * t)) / -r.y; if (t > 0.f && t < tm) { tm = t; quoi = 0; } }
    const float2 av = float2(r.x > 0.f ? 1.f : 0.f, r.z > 0.f ? 1.f : 0.f), iv = float2(abs(r.x) > 1e-4f ? 1.f / r.x : 1e5f, abs(r.z) > 1e-4f ? 1.f / r.z : 1e5f); float t = .02f; float3 axe = float3(1.f);
    for (int j = 0; j < 5 && t < tm; ++j) { // les massifs
        const float2 m = oeil.xz + r.xz * (t + .02f), k = floor(m / re_kGrand); const float g = tripHash(k + 5.1f), h = mix(3.6f, 9.5f, g), R = mix(3.4f, 4.7f, fract(g * 7.f)); const float2 c = (k + .5f) * re_kGrand + float2((k.x < 0.f ? -1.f : 1.f) * (1.9f + 1.0f * g), 4.f * (fract(g * 17.f) - .5f)); const float3 ax = float3(R, h, R), o = float3(oeil.x - c.x, oeil.y + .5f, oeil.z - c.y) / ax, v = r / ax; const float A = dot(v, v), B = dot(o, v), D = B * B - A * (dot(o, o) - 1.38f);
        if (D > 0.f) { const float q = sqrt(D), fin = min((-B + q) / A, tm); float u = max((-B - q) / A, .02f); for (int i = 0; i < 12 && u < fin; ++i) { const float f = re_dome(o + v * u, g) * min(R, h) * .66f; if (f < .012f + .003f * u) { tm = u; quoi = 6; graine = g; loc = o + v * u; axe = ax; break; } u += f; } }
        const float2 re = (av - (m / re_kGrand - k)) * re_kGrand * iv; t += min(re.x, re.y) + .03f;
    }
    t = .05f; for (int j = 0; j < 17 && t < min(tm, 34.f); ++j) { // les coraux
        const float2 m = oeil.xz + r.xz * (t + .004f), k = floor(m / re_kCase), re = (av - (m / re_kCase - k)) * re_kCase * iv; const float t1 = t + min(re.x, re.y) + .006f; if (min(oeil.y + r.y * t, oeil.y + r.y * t1) > 2.9f) { if (r.y > 0.f) break; t = t1; continue; }
        const float2 h = float2(tripHash(k + 2.3f), tripHash(k + 23.7f)); if (h.x > .10f) {
            const float2 ce = re_centre(k, h); const re_Cas z = re_cas(h.x, re_taille(k, h.y)); const float3 o = oeil - float3(ce.x, re_sol(ce) - .05f, ce.y), m0 = o - float3(0.f, z.hb, 0.f); const float B = dot(m0, r), D = B * B - dot(m0, m0) + z.rb * z.rb;
            if (D > 0.f) { const float q = sqrt(D), fin = min(min(t1, -B + q), tm); float u = max(t, -B - q); for (int i = 0; i < 24 && u < fin; ++i) { const float f = re_corail(o + r * u, z, temps); if (f < .002f + .0022f * u) { tm = u; quoi = z.quoi; s = z; graine = z.g; loc = o + r * u; break; } u += f; } }
        }
        t = t1;
    }
    float3 c = eau; const float loin = quoi < 0 ? 60.f : tm;
    if (quoi >= 0) {
        const float3 p = oeil + r * tm; const float onde = .5f + .5f * sin(tm * .55f - temps * 1.7f), ca = re_caustique(p.xz + p.y * .35f, temps); const float3 T = re_teinte(graine * 5.f, temps), T2 = re_teinte(graine * 5.f + .30f, temps); float3 n, a, lu = float3(0.f); float om = 1.f;
        if (quoi == 0) {
            const float h0 = re_sol(p.xz); n = normalize(float3(h0 - re_sol(p.xz + float2(.1f, 0.f)), .1f, h0 - re_sol(p.xz + float2(0.f, .1f)))); const float ta = tripNuage(p.xz * .42f + 7.f), tapis = smoothstep(.50f, .60f, ta); const float ri = sin((p.z + 1.5f * tripBruit(p.xz * .5f) + .25f * sin(p.x * .7f)) * 7.f);
            a = mix(float3(.190f, .185f, .150f), float3(.330f, .310f, .235f), .5f + .5f * ri) * (.75f + .5f * tripBruit(p.xz * 21.f)); n = normalize(n + float3(0.f, 0.f, .28f * cos(ri * 1.5f)) * exp(-tm * .10f) * (1.f - tapis));
            if (tapis > .01f) { float co; const float m = floor(tripBruit(p.xz * .33f) * 5.f) * .23f; const float3 t1 = re_teinte(m, temps); const float po = re_polype(p.xz * 5.2f, m * 9.f, onde, co); a = mix(a, mix(t1 * .22f, t1 * .95f, po) + co * .18f, tapis); lu = (t1 * po * .05f + float3(.35f, .45f, .36f) * co * .16f * onde) * tapis; } // un tapis de polypes
            const float2 k = floor(p.xz / re_kCase), h = float2(tripHash(k + 2.3f), tripHash(k + 23.7f)), ce = re_centre(k, h); om = h.x > .10f ? .28f + .72f * smoothstep(.35f, 1.15f, length(p.xz - ce) / mix(.62f, 1.15f, re_taille(k, h.y))) : 1.f;
        } else if (quoi == 6) {
            const float2 k = float2(1.f, -1.f) * .012f; n = normalize((k.xyy * re_dome(loc + k.xyy, graine) + k.yyx * re_dome(loc + k.yyx, graine) + k.yxy * re_dome(loc + k.yxy, graine) + k.xxx * re_dome(loc + k.xxx, graine)) / axe); om = saturate(.35f + .5f * (re_dome(loc * 1.12f, graine) - .02f) / .12f) * saturate(.4f + p.y * .5f);
            float co; const float2 q = float2(atan2(loc.x, loc.z) * axe.x, p.y); const float m = floor(tripNuage(q * .30f + graine * 7.f) * 6.f) * .19f; const float3 t1 = re_teinte(m + graine, temps); const float po = re_polype(q * 2.6f, graine * 9.f + m, onde, co); a = mix(t1 * .20f, t1 * 1.0f, po) + co * .20f; lu = t1 * po * .05f + float3(.4f, .5f, .4f) * co * .18f * onde;
        } else {
            const float e = .004f + .0016f * tm; float3 so = float3(0.f, 1e-5f, 0.f); for (int i = 0; i < 4; ++i) { const float3 k = .5773f * (2.f * float3(float(((i + 3) >> 1) & 1), float((i >> 1) & 1), float(i & 1)) - 1.f); so += k * re_corail(loc + k * e, s, temps); } n = normalize(so); om = saturate(.34f + .66f * saturate(loc.y / max(s.h, .5f))) * (.62f + .38f * saturate(.6f + n.y));
            const float rho = length(loc.xz), an = atan2(loc.z, loc.x);
            if (quoi == 1) { const float3 q = loc - float3(0.f, s.R * .18f, 0.f); const float m = re_meandre(float2(an * .75f, acos(clamp(q.y / max(length(q), .01f), -1.f, 1.f))) * 1.36f + graine * 9.f); a = mix(T * .30f, T2 * 1.05f, m); lu = T2 * m * .09f * onde; }
            else if (quoi == 2) { const float u = rho / min(s.R * 1.28f, 1.34f), ra = .5f + .5f * sin(an * 46.f + 5.f * tripBruit(float2(an * 6.f, u * 6.f))), bord = smoothstep(.80f, .95f, u); a = mix(T * .40f, T * 1.10f, ra) + T2 * bord * .7f; lu = T2 * bord * (.14f + .20f * onde); }
            else if (quoi == 3) { const float u = saturate(loc.y / (s.R * 1.45f)); a = mix(T * .35f, T2 * 1.0f, u) * (.75f + .35f * sin(loc.y * 26.f)); lu = T2 * smoothstep(.55f, 1.f, u) * smoothstep(.35f, .9f, n.y) * (.12f + .20f * onde); }
            else if (quoi == 4) { const float u = saturate(length(loc) / (s.R * 1.25f)); a = mix(T * .40f, T2 * 1.05f, smoothstep(.35f, .9f, u)); lu = float3(.40f, .50f, .55f) * smoothstep(.80f, 1.f, u) * (.16f + .30f * onde); }
            else { const float2 q = float2(s.ca * loc.x - s.sa * loc.z, loc.y) * 6.5f; const float f1 = abs(2.f * tripBruit(float2(atan2(q.x, q.y + 1.f) * 5.5f, length(q) * .22f)) - 1.f), f2 = abs(2.f * tripNuage(q * 1.5f) - 1.f), v = max(smoothstep(.30f, .10f, f1), smoothstep(.22f, .08f, f2) * .8f); a = mix(eau * .5f, T * 1.15f, v); lu = T * v * (.05f + .12f * onde); om = 1.f; n = dot(n, r) > 0.f ? -n : n; }
        }
        const float haut = saturate(.5f + .5f * n.y); const float3 soleil = float3(.95f, 1.10f, .92f) * (.34f + 2.1f * ca) * saturate(dot(n, normalize(float3(.18f, .90f, -.35f))) * .85f + .15f);
        c = a * (float3(.050f, .170f, .230f) * (.30f + .70f * haut) * om + soleil * mix(om, 1.f, .25f) * .95f) + lu * (.6f + .8f * vivant) + re_kEau * .06f * pow(1.f - saturate(-dot(n, r)), 3.f);
        c = mix(eau, c, exp(-tm * .024f - tm * tm * .0012f)); c = mix(c, c * float3(.72f, .98f, 1.10f), saturate(tm * .05f));
    }
    if (d.z > .12f) for (int i = 0; i < 4; ++i) { const float Z = i == 0 ? 17.f : i == 1 ? 10.5f : i == 2 ? 6.8f : 4.4f; if (Z > loin * d.z + 1.f) continue; float pl; const float3 f = re_banc(d.xy / d.z + float2(oeil.x / Z, .16f + .05f * float(i)), Z, i & 1 ? 1.f : -1.f, i, temps, pixel, pl); c = mix(c, mix(f, eau, 1.f - exp(-Z * .045f)), pl * .95f); }
    const float rai = tripBruit(float2(atan2(d.x - .14f, .70f - d.y) * 13.f, temps * .13f)); return c + float3(.10f, .26f, .25f) * pow(rai, 3.5f) * smoothstep(.40f, -.45f, d.y) * saturate(d.z) * smoothstep(2.f, 16.f, loin) * .80f;
}

// ── Les méduses ─────────────────────────────────────────────────────────────
static float3 re_meduse(float3 ro, float3 d, float3 C, float R, float graine, float temps) { // une cloche de verre et ses filaments ; y vers le haut
    const float3 m = C - ro; const float b = dot(m, d); if (b < R * .4f) return float3(0.f); const float3 e = d * b - m; if (dot(e, e) > 14.f * R * R) return float3(0.f);
    const float pou = sin(temps * 1.5f + graine * 9.f), l = 1.f + .13f * pou; const float3 T = mix(float3(.10f, .55f, .74f), float3(.66f, .24f, .60f), graine), ax = float3(l, .80f - .10f * pou, l) * R; float3 c = float3(0.f);
    const float3 o = -m / ax, v = d / ax; const float A = dot(v, v), B = dot(o, v), D = B * B - A * (dot(o, o) - 1.f);
    if (D > 0.f) for (int i = 0; i < 2; ++i) { const float t = (-B + (i ? 1.f : -1.f) * sqrt(D)) / A; const float3 q = o + v * t; const float a = atan2(q.z, q.x), jupe = -.16f + .07f * sin(a * 9.f + graine * 5.f); if (t < 0.f || q.y < jupe) continue; const float3 n = normalize(q / ax); const float bo = pow(1.f - abs(dot(n, d)), 2.2f), canal = pow(.5f + .5f * cos(a * 8.f), 9.f) * smoothstep(1.f, .45f, q.y), marge = smoothstep(.10f, .0f, q.y - jupe), go = smoothstep(.10f, .05f, abs(length(abs(re_rot(q.xz, graine * 6.f)) - .30f) - .17f)) * step(.2f, q.y);
        c += (i ? .55f : 1.f) * (T * (.07f + .75f * bo + .38f * canal) + mix(T, float3(.85f, .75f, .55f), .5f) * .60f * marge + float3(.80f, .34f, .56f) * .55f * go); }
    const float2 u = normalize(float2(d.z, -d.x)); const float x = dot(e.xz, u) / R, y = -e.y / R; // les filaments, dans un plan face à nous
    if (y > .05f && y < 4.2f) { const float vie = smoothstep(.05f, .35f, y) * (1.f - smoothstep(1.4f, 4.2f, y)); float s = 0.f; for (int j = 0; j < 7; ++j) { const float xj = (float(j) - 3.f) * .27f * l + .15f * sin(y * 2.1f - temps * 1.6f + float(j) * 1.9f + graine * 9.f) * saturate(y); const bool bras = j > 1 && j < 5; const float w = bras ? .060f + .030f * sin(y * 19.f - temps * 2.f + float(j)) : .020f; const float k = (x - xj) / w; s += (bras ? .55f * step(y, 2.6f) * (1.f - y / 2.6f) : .55f) * exp(-k * k); } c += mix(T, float3(.72f, .60f, .82f), .35f) * s * vie * .62f; }
    return c;
}
static float3 re_essaim(float3 d, float k, float temps, float px) {                // elles montent autour de nous ; la plus grande nous prend sous sa cloche
    const float3 r = float3(d.x, -d.y, d.z), ro = float3(0.f, 0.f, 15.f * k); float3 c = mix(float3(.004f, .016f, .050f), float3(.012f, .060f, .110f), saturate(.5f + .6f * r.y)) + float3(.045f, .012f, .080f) * tripNuage(d.xy * 1.6f + temps * .03f);
    for (int i = 0; i < 12; ++i) { const float a = tripHash(float2(float(i), 3.f)), b = tripHash(float2(float(i), 11.f)), an = float(i) * 2.4f; const float R = mix(.55f, 1.5f, a); const float3 C = float3(cos(an) * (2.3f + 3.6f * b), sin(an) * (1.5f + 2.2f * a) + .5f * sin(temps * .4f + b * 9.f) + 1.6f * k, 4.5f + 1.75f * float(i)); const float z = C.z - ro.z; if (z > 1.f) c += re_meduse(ro, r, C, R, fract(b * 7.f), temps) * exp(-z * .070f) * smoothstep(1.f, 3.f, z); }
    if (d.z > .2f) for (int i = 0; i < 3; ++i) { const float z = fract(k * 2.f + temps * .03f + float(i) / 3.f), e = mix(11.f, 1.6f, z); const float2 q = d.xy / d.z * e + float(i) * 7.f, g = floor(q); const float h = tripHash(g + float(i) * 9.f); const float s = length(fract(q) - .5f - (float2(h, fract(h * 37.f)) - .5f) * .6f); c += step(.55f, h) * mix(float3(.10f, .50f, .56f), float3(.60f, .40f, .70f), fract(h * 9.f)) * exp(-s * s * 420.f) * smoothstep(0.f, .3f, z) * smoothstep(1.f, .7f, z) * 1.1f; }
    const float g = smoothstep(.42f, 1.f, k); // sous la cloche : quatre fers à cheval roses, seize canaux, un rideau de filaments
    if (g > 0.f) { const float2 q = d.xy / max(d.z, .12f) / mix(.16f, 2.6f, g * g); const float ra = length(q), a = atan2(q.y, q.x) + .25f * k, pou = 1.f + .06f * sin(temps * 1.5f), rr = ra * pou; if (rr < 1.35f) {
        const float ondule = 1.f + .045f * sin(a * 16.f), cl = 1.f - smoothstep(.97f * ondule, 1.0f * ondule, rr), canal = pow(.5f + .5f * cos(a * 16.f + .7f * sin(rr * 9.f)), 7.f), fin = pow(.5f + .5f * cos(a * 64.f + 3.f * sin(rr * 7.f - temps * .4f)), 4.f), onde = pow(.5f + .5f * sin(rr * 13.f - temps * 2.2f), 5.f);
        const float2 f = abs(re_rot(q, .25f * k)); const float fer = length(f - .27f), gonade = exp(-pow((fer - .15f) / .034f, 2.f)) * (1.f - .85f * smoothstep(.10f, .02f, length(f - .37f)) );
        float3 b = mix(float3(.040f, .080f, .200f), float3(.070f, .330f, .430f), smoothstep(.1f, 1.f, rr)) * (.55f + .5f * fin) + float3(.16f, .62f, .74f) * canal * smoothstep(.18f, .5f, rr) * (.35f + .55f * onde) + float3(.78f, .34f, .58f) * gonade * (.75f + .35f * onde) + float3(.62f, .44f, .74f) * .5f * exp(-rr * rr * 60.f); b += float3(.30f, .66f, .74f) * smoothstep(.88f, .99f, rr) * .75f;
        c = mix(c, b, cl * smoothstep(0.f, .22f, g) * .96f); c += float3(.22f, .50f, .66f) * (1.f - cl) * pow(.5f + .5f * cos(a * 90.f + 4.f * sin(rr * 6.f + temps)), 6.f) * smoothstep(1.35f, 1.f, rr) * .5f * g; } }
    return c;
}

// ── La baleine : une nuit étoilée qui nage. ─────────────────────────────────
static float re_baleine(float3 q, float temps) {                                   // q en mètres ; la tête vers +x, seize mètres
    const float arr = saturate((6.f - q.x) / 15.f); q.y -= .75f * sin(temps * 1.1f + q.x * .26f) * arr * arr; const float x = q.x; const float r = 2.05f * pow(saturate((x + 9.2f) / 10.5f), .85f) * sqrt(saturate((8.6f - x) / 4.6f)) + .02f;
    float f = (length(float2(q.y * (q.y < 0.f ? .92f : 1.10f) + .12f * r, q.z)) - r) * .58f; f = max(f, abs(x) - 9.4f);
    { const float3 e = float3(x + 8.9f - .42f * abs(q.z), q.y * 5.f, q.z * .40f); f = re_smin(f, (length(e) - .92f) * .22f, .5f); } // la queue
    { const float3 m = float3(x, q.y, abs(q.z)), a = float3(3.6f, -.7f, 1.6f), b = float3(.9f, -2.3f - .7f * sin(temps * 1.1f + 1.f), 5.4f), w = b - a; const float t = saturate(dot(m - a, w) / dot(w, w)); const float3 o = m - a - w * t; f = re_smin(f, (length(o * float3(.62f, 1.9f, 1.f)) - mix(.60f, .22f, t)) * .5f, .55f); } // ses longues ailes
    return re_smin(f, length(float3(x + 3.6f, (q.y - 1.45f) * 1.1f, q.z * 2.2f)) - .42f, .8f);
}
static float3 re_etoiles(float3 d, float temps, float dense) { float3 c = float3(0.f); for (int i = 0; i < 2; ++i) { const float2 q = (d.xy / (abs(d.z) + .55f) + float2(.011f * temps, 0.f)) * (dense * (1.f + .8f * float(i))) + float(i) * 13.f, g = floor(q); const float h = tripHash(g + 3.f * float(i)); const float s = length(fract(q) - .5f - (float2(fract(h * 13.f), fract(h * 71.f)) - .5f) * .7f); c += step(.42f, h) * mix(float3(.45f, .70f, 1.f), float3(1.f, .78f, .52f), fract(h * 33.f)) * (exp(-s * s * 700.f) * 1.4f + .10f * exp(-s * s * 60.f)) * (.6f + .4f * sin(temps * 2.f + h * 60.f)); } return c; }
static float3 re_abysse(float3 d, float k, float temps, float px) {
    const float3 r = float3(d.x, -d.y, d.z); float3 fond = mix(float3(.0030f, .0100f, .0300f), float3(.0100f, .0550f, .1050f), smoothstep(-.5f, .9f, r.y)); fond += float3(.10f, .30f, .36f) * .30f * pow(tripBruit(float2(atan2(d.x + .2f, .6f - d.y) * 9.f, temps * .1f)), 4.f) * smoothstep(.3f, -.6f, d.y);
    const float s = 1.f - (1.f - k) * (1.f - k); const float3 C = mix(float3(-13.f, 3.4f, 21.f), float3(3.4f, .1f, 6.6f), s); const float cap = mix(.95f, .20f, s), roule = .22f * sin(k * 5.f); const float3 u = float3(cos(cap), -.10f, -sin(cap)); const float3 X = normalize(u), Z = normalize(cross(X, float3(0.f, 1.f, 0.f))), Y0 = cross(Z, X), Y = Y0 * cos(roule) + Z * sin(roule), W = cross(X, Y);
    const float3 o = float3(dot(-C, X), dot(-C, Y), dot(-C, W)), v = float3(dot(r, X), dot(r, Y), dot(r, W)); const float b = dot(-o, v); float3 c = fond; float t = max(b - 11.f, .1f); bool ok = false; if (b > -6.f && length(o + v * b) < 10.5f) for (int i = 0; i < 56; ++i) { const float f = re_baleine(o + v * t, temps); if (f < .010f + .0015f * t) { ok = true; break; } t += f; if (t > b + 11.f) break; }
    if (ok) {
        const float3 p = o + v * t; const float e = .02f + .002f * t; const float2 h = float2(1.f, -1.f); const float3 n = normalize(h.xyy * re_baleine(p + h.xyy * e, temps) + h.yyx * re_baleine(p + h.yyx * e, temps) + h.yxy * re_baleine(p + h.yxy * e, temps) + h.xxx * re_baleine(p + h.xxx * e, temps)); const float bo = pow(1.f - saturate(-dot(n, v)), 2.6f), dessus = dot(n, normalize(float3(0.f, .9f, .1f)));
        const float ne = tripNuage(p.xy * .42f + p.z * .2f + 3.f); const float3 nuit = mix(float3(.010f, .016f, .060f), float3(.130f, .050f, .200f), ne) + float3(.030f, .170f, .220f) * pow(ne, 3.f); c = nuit * (.75f + .5f * saturate(dessus)) + re_etoiles(normalize(float3(p.xy * .13f + r.xy * .6f, 1.f)), temps, 13.f) * .95f;
        const float ventre = smoothstep(.1f, -.55f, p.y) * smoothstep(-2.f, 1.5f, p.x); c = mix(c, float3(.100f, .190f, .270f) * (.45f + .55f * smoothstep(.2f, .6f, abs(fract(atan2(p.z, -p.y) * 5.5f) - .5f) * 2.f)), ventre * .8f); c += float3(.16f, .55f, .70f) * bo * .85f + float3(.10f, .30f, .36f) * .40f * saturate(dessus) * (.4f + 1.4f * re_caustique(p.xz * .5f, temps));
        const float2 y = float2(p.x - 5.5f, p.y + .42f); const float ey = length(y * float2(1.f, 1.25f)); if (abs(p.z) > .5f) { c = mix(c, mix(float3(.02f, .015f, .02f), float3(.62f, .44f, .16f), smoothstep(.10f, .15f, ey) * smoothstep(.27f, .20f, ey)), smoothstep(.30f, .25f, ey)); c += smoothstep(.060f, .02f, length(y - float2(.06f, .08f))) * .9f + float3(.30f, .20f, .10f) * exp(-pow((ey - .36f) / .05f, 2.f)) * .6f; } // l'œil, qui nous regarde
        c = mix(fond, c, exp(-t * .032f));
    }
    c += re_etoiles(d, temps, 9.f) * .30f * (ok ? .2f : 1.f); return c;
}

// ── La remontée : la fenêtre de lumière, puis l'air. ────────────────────────
static float3 re_ciel(float3 r) { const float3 so = normalize(float3(.16f, .20f, 1.f)); const float s = saturate(dot(r, so)); float3 c = mix(float3(.400f, .230f, .140f), float3(.045f, .120f, .290f), smoothstep(-.02f, .50f, r.y)); c = mix(c, float3(.330f, .150f, .230f), .55f * exp(-pow((r.y - .20f) / .11f, 2.f))); const float2 q = r.xz / max(r.y + .12f, .06f); c = mix(c, float3(.50f, .31f, .25f), .60f * smoothstep(.48f, .78f, tripNuage(q * .55f + 3.f)) * smoothstep(0.f, .12f, r.y)); return c + float3(.95f, .62f, .32f) * (.26f * pow(s, 30.f) + .85f * smoothstep(.9975f, .9988f, s)); }
static float3 re_surface(float3 d, float k, float temps, float px) {
    const float leve = -.80f * (1.f - smoothstep(.45f, .95f, k)), cl = cos(leve), sl = sin(leve); const float3 w = float3(d.x, cl * d.y + sl * d.z, cl * d.z - sl * d.y), r = float3(w.x, -w.y, w.z); const float H = mix(13.f, -1.7f, smoothstep(0.f, .92f, k)); // H : l'eau au-dessus de nous
    if (H > 0.f && r.y > .004f) { // dessous : on regarde la surface
        const float t = H / r.y; const float2 p = r.xz * t + float2(0.f, temps * .5f); const float e = .05f + .010f * t; float2 g = float2(0.f); for (int i = 0; i < 2; ++i) { const float f = i ? .95f : .33f, a = i ? .10f : .22f; const float2 s = p * f + float2(temps * .32f, -temps * .21f) * (1.f + float(i)); const float n0 = tripBruit(s); g += a * float2(tripBruit(s + float2(e * f, 0.f)) - n0, tripBruit(s + float2(0.f, e * f)) - n0) / (e * f) * f; }
        const float3 n = normalize(float3(-g.x, -1.f, -g.y)); const float3 q = refract(r, n, 1.33f); const float lum = re_caustique(p * .30f, temps); float3 c;
        if (dot(q, q) > .1f) { const float fr = pow(1.f - saturate(q.y), 4.f); c = mix(re_ciel(normalize(float3(q.x, max(q.y, .02f), q.z))), float3(.020f, .180f, .230f), saturate(fr)) * 1.05f; } else c = float3(.008f, .066f, .110f) + float3(.03f, .15f, .16f) * lum;
        c = mix(c, re_eau(w, temps) * .8f, 1.f - exp(-t * .017f)); const float2 so = normalize(float3(.10f, .82f, .62f)).xz / .82f; const float2 z = r.xz / max(r.y, .05f) - so; const float rai = tripBruit(float2(atan2(z.x, z.y) * 6.f, temps * .15f)), l = length(z); return c + float3(.20f, .30f, .22f) * pow(rai, 2.6f) * exp(-l * .9f) * 1.5f + float3(.95f, .80f, .50f) * .55f * exp(-l * l * 9.f);
    }
    if (H > 0.f) { const float rai = tripBruit(float2(atan2(d.x - .1f, .65f - d.y) * 13.f, temps * .14f)); return re_eau(w, temps) + float3(.13f, .32f, .30f) * pow(rai, 3.5f) * smoothstep(.5f, -.3f, d.y); }
    if (r.y > -.003f) return re_ciel(r); const float t = -H / -r.y; const float2 p = r.xz * t; const float at = 1.f / (1.f + t * .055f); float2 g = float2(0.f); for (int i = 0; i < 3; ++i) { const float f = i == 0 ? .42f : i == 1 ? 1.3f : 3.7f, a = i == 0 ? .34f : i == 1 ? .15f : .05f; const float2 s = re_rot(p, float(i) * .9f) * f + temps * float2(.35f, .52f) * (1.f + .5f * float(i)); const float n0 = tripBruit(s); g += re_rot(float2(tripBruit(s + float2(.12f, 0.f)) - n0, tripBruit(s + float2(0.f, .12f)) - n0) / .12f, -float(i) * .9f) * a * at; }
    const float3 n = normalize(float3(-g.x, 1.f, -g.y)), q = reflect(r, n); const float fr = .04f + .96f * pow(1.f - saturate(-dot(r, n)), 5.f); return mix(mix(float3(.015f, .130f, .180f), float3(.050f, .260f, .280f), saturate(-r.y * 2.f)), re_ciel(normalize(float3(q.x, abs(q.y) + .01f, q.z))), saturate(fr + .12f));
}
float3 prismeBEnvol(float3 regard, float envol, float retour, float temps, float battement, float mesure, float pixel) {
    const float3 d = normalize(regard); const float actes[3] = {.31f, .57f, .81f}; float3 c;
    if (envol < actes[0]) { const float s = envol / actes[0]; const float roule = .16f * sin(s * 5.f); float3 e = d; e.xy = re_rot(e.xy, roule); c = re_paysage(e, float3(1.1f * sin(temps * .13f + s * 4.f) * (.3f + s), 2.25f + 1.2f * s + .15f * sin(temps * .5f), temps * .75f + 19.f * s), temps, 1.f, pixel); }
    else if (envol < actes[1]) c = re_essaim(d, (envol - actes[0]) / (actes[1] - actes[0]), temps, pixel);
    else if (envol < actes[2]) c = re_abysse(d, (envol - actes[1]) / (actes[2] - actes[1]), temps, pixel);
    else c = re_surface(d, (envol - actes[2]) / (1.f - actes[2]), temps, pixel);
    float nuee = 0.f; for (int i = 0; i < 3; ++i) nuee = max(nuee, smoothstep(actes[i] - .050f, actes[i] - .006f, envol) * (1.f - smoothstep(actes[i] + .006f, actes[i] + .055f, envol))); // d'un acte à l'autre, un nuage de bulles
    if (nuee > .002f) {
        float3 b = mix(float3(.010f, .060f, .100f), float3(.060f, .330f, .400f), tripNuage(d.xy * 2.4f + float2(0.f, temps * .5f))); if (d.z > .1f) for (int i = 0; i < 3; ++i) { const float e = 3.2f + 3.1f * float(i); const float2 q = d.xy / d.z * e + float2(.3f * sin(temps + float(i)), temps * (1.6f + .5f * float(i))) + float(i) * 5.f, g = floor(q); const float h = tripHash(g + 7.f * float(i)), R = .18f + .22f * fract(h * 19.f); const float2 f = fract(q) - .5f - (float2(h, fract(h * 53.f)) - .5f) * .3f; const float s = length(f) / R; if (h > .3f && s < 1.f) b += float3(.30f, .62f, .66f) * (.12f + .75f * pow(s, 6.f)) + smoothstep(.22f, .10f, length(f / R - float2(-.35f, -.42f))) * .8f; }
        c = mix(c, b, smoothstep(0.f, 1.f, nuee * 1.7f - .35f * (1.f - tripNuage(d.xy * 3.1f + float2(0.f, temps * .7f)))));
    }
    return re_garde(c + float3(.010f, .040f, .045f) * battement * .25f);
}

// ── Le couloir ──────────────────────────────────────────────────────────────
static float2 re_plan(TripPoint p) { return p.sorte == 0 ? float2(p.repos.y, p.repos.z + p.chemin) : p.sorte <= 2 ? float2(p.bord, p.repos.z + p.chemin) : tripPlan(p); }
// 1. L'eau monte : le sable au sol, la roche aux murs, la surface qui danse au plafond, et le filet de lumière sur tout.
static float3 re_fond(TripPoint p, float2 q) {
    const float ca = re_caustique(q * .0072f, p.temps), n = tripNuage(q * .0062f);
    if (p.sorte == 1) { const float2 g = q * .0055f; const float a = tripNuage(g + float2(p.temps * .10f, p.temps * .16f)), b = tripNuage(g * 1.7f - float2(p.temps * .13f, 0.f) + 4.f), f = pow(1.f - abs(a - b), 9.f); return mix(float3(.012f, .105f, .165f), float3(.060f, .340f, .390f), smoothstep(.25f, .8f, a)) + float3(.34f, .52f, .47f) * f * smoothstep(.45f, .75f, b); }
    if (p.sorte == 2) { const float r = .5f + .5f * sin(q.y * .062f + 7.f * n + 1.6f * sin(q.x * .013f)); return mix(float3(.070f, .110f, .115f), float3(.200f, .225f, .180f), r * .75f + .25f * tripBruit(q * .20f)) + float3(.17f, .30f, .27f) * ca; }
    const float haut = saturate(.5f - .5f * p.repos.y / max(p.demi.y, 1.f)), g = tripNuage(q * .019f + n * 2.f); return mix(float3(.010f, .060f, .095f), float3(.045f, .190f, .225f), haut * .7f + .3f * g) * (.65f + .7f * g) + float3(.18f, .42f, .40f) * ca * (.35f + .65f * haut);
}
float3 prismeBCouleur(TripPoint p, float3 jeu) {
    const float2 q = re_plan(p); const float l = tripLum(jeu); if (p.sorte > 2) return mix(jeu, re_fond(p, q) * (1.f + 2.6f * l) + float3(.04f, .11f, .12f) * l, .60f); return re_fond(p, q) * (.60f + 2.3f * l);
}
// 2. Le corail pousse, en trois épaisseurs : cerveaux, étoiles, anémones, éponges, gorgones ; chacun avec son ombre.
static void re_pousse(TripPoint p, float2 q, float cote, float graine, float seuil, thread float3& c) {
    // L'espèce et la position dépendent de la case entière. Un écart d'arrondi
    // entre Metal et Direct3D se verrait jusqu'au choix des tentacules.
    const float2 u = q / cote, k = floor(u);
    const int2 caseCorail = int2(k) + int(graine);
    const float a = mc_h(caseCorail);
    if (a < seuil) return;
    const float b = mc_h(caseCorail + int2(127, 53));
    const float2 f = (u - k - .5f - (float2(b, fract(a * 37.f)) - .5f) * .26f) * cote; const float R = cote * mix(.33f, .46f, b), ang = atan2(f.y, f.x), px = p.grain / R + .012f;
    const float2 bas = p.sorte == 0 ? float2(1.f, 0.f) : float2(.35f, .45f), e = f / R; const float forme = 1.f + .07f * sin(ang * 3.f + a * 20.f) + .04f * sin(ang * 7.f + b * 20.f), rho = length(e) / forme, onde = .5f + .5f * sin(q.y * .0060f - p.temps * 1.6f + a * 2.f); c *= 1.f - .62f * (1.f - smoothstep(.72f, 1.38f, length(e - bas * .24f))); // son ombre
    // L'ombre peut déborder de la plante. Garder les éponges et les bras
    // jusqu'à leur propre limite, puis éviter les détails hors silhouette.
    const float genre = fract(a * 53.f) * 5.f;
    if (genre < 2.5f || genre >= 4.3f) { if (rho >= 1.f + px) return; }
    else if (genre < 3.5f) { if (rho > 1.12f) return; }
    else if (length(e) >= .90f + px) return;
    const float3 T = re_teinte(b * 4.f + graine, p.temps), T2 = re_teinte(b * 4.f + graine + .30f, p.temps); const float3 L = normalize(float3(p.sorte == 0 ? -.78f : -.35f, -.25f, .62f)); const float3 n = float3(e / max(forme, .5f), sqrt(max(1.f - rho * rho, 0.f))); const float dif = .22f + .95f * saturate(dot(n, L));
    float m = 1.f - smoothstep(1.f - px, 1.f + px, rho); float3 s = T;
    if (genre < 1.35f) { const float me = re_meandre(e * .85f + a * 9.f); s = mix(T * .32f, T2 * 1.05f, me) * dif + T2 * me * .10f * onde; }
    else if (genre < 2.5f) { float co; const float po = re_polype(e * 4.6f, a * 31.f, onde, co); s = mix(T * .30f, T * 1.10f, po) * dif + mix(T2, float3(.70f, .72f, .50f), .5f) * co * (.18f + .45f * onde); }
    else if (genre < 3.5f) { // une anémone : ses bras flottent
        const float N = 23.f, bal = .30f * sin(p.temps * 1.1f + rho * 3.f + a * 9.f) * rho, x = ang * N / re_tau + bal, id = floor(x), h = mc_h(caseCorail + int2(int(id), 73)), l = .74f + .30f * h, w = abs(fract(x) - .5f) * 2.f; const float bras = smoothstep(1.f, .45f, w) * smoothstep(l + .02f, l - .03f, rho), bout = smoothstep(.10f, .03f, abs(rho - l + .05f)) * smoothstep(.9f, .3f, w), coeur = smoothstep(.36f, .28f, rho);
        s = mix(T * (.30f + .75f * (1.f - w) + .3f * rho), T2 * .55f * (.6f + .5f * smoothstep(.10f, .05f, abs(rho - .16f))), coeur) * (.65f + .45f * dif) + mix(T2, float3(.75f, .80f, .70f), .45f) * bout * (.35f + .40f * onde); m = max(max(bras, coeur), smoothstep(.62f, .55f, rho) * .85f) * step(rho, 1.12f);
    } else if (genre < 4.3f) { // des éponges, bouche ouverte
        float d = 9.f; float2 o = float2(0.f); float rr = .3f; for (int j = 0; j < 4; ++j) { const float t = float(j) * 1.7f + a * 20.f, r = .27f + .10f * fract(a * 17.f + float(j) * .39f); const float2 z = e - float2(cos(t), sin(t)) * (j ? .52f : .05f); const float x = length(z) - r; if (x < d) { d = x; o = z; rr = r; } } const float r = length(o) / rr, trou = smoothstep(.62f, .54f, r); s = mix(T * (.35f + .95f * saturate(dot(normalize(float3(o / rr, .7f)), L))) + T2 * smoothstep(.12f, .04f, abs(r - .70f)) * (.25f + .30f * onde), T * .06f + float3(.004f, .012f, .02f), trou); m = 1.f - smoothstep(-px, px, d);
    } else { // une gorgone en éventail
        const float2 z = e + bas * .85f; const float r = length(z), an = atan2(z.y, z.x) + .10f * sin(p.temps * .8f + r * 2.f); const float f1 = abs(2.f * tripBruit(float2(an * 7.f + 3.f, r * 1.3f + a * 9.f)) - 1.f), f2 = abs(2.f * tripNuage(e * 5.f + a * 7.f) - 1.f), v = max(smoothstep(.34f, .12f, f1), smoothstep(.22f, .07f, f2)); s = T * (.55f + .75f * v) * (.6f + .5f * dif) + T2 * .14f * v * onde; m *= v * smoothstep(1.0f, .9f, rho);
    }
    if (m <= 0.f) return;
    c = mix(c, s * (.80f + .5f * re_caustique(q * .0072f, p.temps)), saturate(m));
}
float3 prismeBMatiere(TripPoint p, float3 couleur, texture2d<float> hdr) {
    if (p.sorte > 2) return couleur; const float2 q = re_plan(p); const float l = tripLum(couleur); float3 c = couleur;
    if (p.sorte != 1) { const float s = p.sorte == 2 ? .42f : .06f; re_pousse(p, q, 96.f, 11.f, s + .10f, c); re_pousse(p, q + float2(57.f, 91.f), 158.f, 43.f, s + .04f, c); re_pousse(p, q + float2(131.f, 40.f), 236.f, 71.f, s + .22f, c); }
    const float loin = 1.f - exp(-p.distance / 4300.f); return mix(c, float3(.012f, .110f, .165f) + l * .25f, loin * .80f);
}
// 3. Les murs se creusent entre les massifs, et respirent avec la houle.
constant float re_kMassif = 610.f;
float2 prismeBRelief(float3 repos, float2 demi, float temps, float battement) {
    const float creux = .5f - .5f * cos(repos.z * (re_tau / re_kMassif)), houle = .70f + .30f * sin(temps * .80f - repos.z * .0013f), bosse = .16f * sin(repos.z * .021f + repos.y * .017f); const float2 u = abs(repos.xy) / max(demi, float2(1.f)); const float flanc = smoothstep(.02f, .75f, 1.f - min(u.x, u.y));
    return float2(.27f, .22f) * (creux + bosse) * houle * (.40f + .60f * flanc);
}
// 4. Entre les massifs, la mer.
TripLieu prismeBLieu(TripPoint p, float k) {
    TripLieu l = tripLieuFerme(); if (p.sorte > 2) return l; const float k1 = saturate(k), k2 = saturate(k - 1.f), front = lieuFront(p.distance, k1), g = max(p.grain, .5f), z = p.repos.z, dz = abs(fract(z / re_kMassif + .5f) - .5f) * re_kMassif, fond = smoothstep(0.f, 60.f + g, p.distance - mix(7800.f, 2100.f, k1)) * smoothstep(0.f, .1f, k1); if (p.sorte == 0 && max(front, fond) < .002f) return l; const float n = tripNuage(float2(p.bord, z + p.chemin) * .010f);
    if (p.sorte == 0) {
        const float y = p.repos.y / max(p.demi.y, 1.f), w = mix(230.f, 92.f, smoothstep(0.f, 1.f, k1)) * (1.f + .45f * y * y * y * abs(y) + .25f * smoothstep(.3f, 1.f, y)) * (1.f - .7f * k2) + 66.f * (n - .5f) + 14.f * sin(p.repos.y * .035f + z * .01f), x = saturate(dz / max(w, 1.f)); float co; const float2 q = re_plan(p) * .036f; const float onde = .5f + .5f * sin(p.repos.y * .010f - p.temps * 1.5f), po = re_polype(q, 9.f, onde, co); const float cho = fract(floor(z / re_kMassif + .5f) * .37f + .22f * tripNuage(q * .11f)); const float3 T = cho < .5f ? mix(float3(.500f, .110f, .420f), float3(.230f, .130f, .620f), smoothstep(.1f, .4f, cho)) : mix(float3(.030f, .330f, .520f), float3(.560f, .190f, .230f), smoothstep(.6f, .9f, cho));
        l.ciel = smoothstep(w - g, w + g + 2.f, dz) * front; l.couleur = (mix(T * .16f, T * .66f, po) * (.22f + .85f * sqrt(max(1.f - x * x, 0.f))) + float3(.35f, .45f, .36f) * co * (.08f + .26f * onde)) * (.75f + .9f * re_caustique(re_plan(p) * .0072f, p.temps)) + re_kEau * .16f * x * x * x; l.part = (1.f - l.ciel) * front;
    } else if (p.sorte == 1) l.ciel = smoothstep(-.03f, .03f, n - mix(.98f, -.05f, smoothstep(.1f, 1.f, k1))) * step(.001f, k1); // la surface s'ouvre d'abord
    else l.ciel = smoothstep(-.03f, .03f, n - mix(.98f, -.05f, k2)) * step(.001f, k2);
    l.ciel = max(l.ciel, fond); l.verre = mix(float3(.72f, .95f, .98f), float3(1.f), k2); return l;
}
