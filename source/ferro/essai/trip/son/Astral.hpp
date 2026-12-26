// Les instruments du voyage astral et du bas astral (Enfer) : souffles, voix,
// crypte (réverbération longue et sombre), bande qui ralentit ou recule,
// bourdon, grondement de la Chose, chant des sphères, vibration de la sortie du
// corps. Tout est calculé échantillon par échantillon : aucun fichier son, aucune
// allocation dans le rappel audio (les tampons sont pris une fois, avant).
#pragma once
#include "Espace.hpp"

namespace tripson {

struct Hasard { // bruit blanc, de -1 à 1
    uint32_t s = 0x9E3779B9u;
    float pas() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return float(int32_t(s)) * (1.f / 2147483648.f); }
    float unite() { return .5f + .5f * pas(); }
};

// Passe-bande stable à toute fréquence ; gain 1 au centre.
struct Bosse {
    float i1 = 0, i2 = 0, a1 = 0, a2 = 0, a3 = 0, k = 1;
    void regler(float f, float amorti) {
        const float t = std::tan(kPi * std::clamp(f, 20.f, .42f * kFe) / kFe);
        k = amorti; a1 = 1.f / (1.f + t * (t + k)); a2 = t * a1; a3 = t * a2;
    }
    float pas(float x) {
        const float v3 = x - i2, v1 = a1 * i1 + a2 * v3, v2 = i2 + a2 * i1 + a3 * v3;
        i1 = 2.f * v1 - i1; i2 = 2.f * v2 - i2;
        return k * v1;
    }
};

// Souffle : du bruit dans deux résonances qui glissent. Sert à la respiration,
// au vent, à l'inspiration, à l'air qui s'ouvre et, haché en syllabes au
// hasard, au chuchotement (on n'y comprend jamais un mot).
struct Air {
    float duree = 1, attaque = .3f, relache = .5f, courbe = 1; // courbe > 1 : la montée se retient puis s'élance
    float f1a = 500, f1b = 500, f2a = 1400, f2b = 1400, amorti = .6f;
    float force = .05f; // niveau efficace, pas crête
    float panA = 0, panB = 0;
    float sec = 1, crypte = 0, syllabes = 0; // syllabes par seconde
    float plafond = 0;  // Hz : au-dessus, plus rien (0 : sans plafond). Un souffle grave reste grave.
    int attente = 0; uint32_t graine = 1;
    bool proche = false; // reste entendu pendant le noir d'un raté
};
struct Souffle {
    bool actif = false;
    int retard = 0, age = 0, duree = 1, attaque = 1, relache = 1, reste = 0;
    Air r{};
    Hasard h{};
    Bosse b1{}, b2{};
    float g1 = 0, g2 = 0, l1 = 0, l2 = 0, aP = 0, pG = 0, pD = 0, syl = 1, cible = 1, m1 = 1, m2 = 1, c1 = 1, c2 = 1;
    void lancer(const Air& a) {
        r = a; actif = true; retard = a.attente; age = 0; reste = 0;
        duree = std::max(64, int(a.duree * kFe)); attaque = std::max(32, int(a.attaque * kFe)); relache = std::max(32, int(a.relache * kFe));
        h.s = a.graine * 2654435761u | 1u; b1 = b2 = {}; l1 = l2 = 0.f; aP = a.plafond > 0.f ? pole(a.plafond) : 0.f;
        syl = a.syllabes > 0.f ? 0.f : 1.f; cible = syl; m1 = m2 = c1 = c2 = 1.f;
    }
    float pas() {
        if (retard > 0) { --retard; return 0.f; }
        const float u = float(age) / float(duree);
        if ((age & 31) == 0) {
            if (r.syllabes > 0.f && (reste -= 32) <= 0) {
                // Une syllabe : une force, une voyelle, parfois un sifflement ; parfois un blanc.
                reste = int(kFe / r.syllabes * (.55f + .9f * h.unite()));
                cible = h.unite() < .24f ? 0.f : .45f + .55f * h.unite();
                c1 = .65f + .95f * h.unite(); c2 = h.unite() < .22f ? 2.6f : .75f + .7f * h.unite();
            }
            m1 += .10f * (c1 - m1); m2 += .10f * (c2 - m2);
            const float f1 = r.f1a * std::pow(r.f1b / r.f1a, u) * m1, f2 = r.f2a * std::pow(r.f2b / r.f2a, u) * m2;
            b1.regler(f1, r.amorti); b2.regler(f2, r.amorti);
            // Le niveau ne dépend pas de la largeur de la résonance.
            g1 = .80f / std::sqrt(std::max(1e-5f, f1 * r.amorti * (kPi / 3.f) / kFe));
            g2 = .45f / std::sqrt(std::max(1e-5f, f2 * r.amorti * (kPi / 3.f) / kFe));
            const float p = std::clamp(r.panA + (r.panB - r.panA) * u, -1.f, 1.f);
            pG = std::sqrt(.5f * (1.f - p)); pD = std::sqrt(.5f * (1.f + p));
        }
        syl += .0016f * (cible - syl);
        float e = 1.f;
        if (age < attaque) { e = lisse(float(age) / float(attaque)); if (r.courbe != 1.f) e = std::pow(e, r.courbe); }
        if (duree - age < relache) e *= lisse(float(duree - age) / float(relache));
        const float n = h.pas();
        float x = g1 * b1.pas(n) + g2 * b2.pas(n);
        if (aP > 0.f) { l1 += aP * (x - l1); l2 += aP * (l1 - l2); x = l2; }
        if (++age >= duree) actif = false;
        return x * e * syl * r.force;
    }
};

// Voix : une corde vocale (dent de scie) dans trois résonances de bouche.
// Sert au chœur, à la plainte et aux cris, toujours lointains.
struct Gorge {
    float duree = 2, attaque = .5f, relache = .8f;
    float fa = 220, fb = 220, fc = 220, sommet = .4f; // hauteur au début, au sommet, à la fin ; place du sommet
    float voyelleA = 0, voyelleB = 0;                 // 0 ou, 1 o, 2 a
    float force = .05f, pan = 0, sec = .4f, crypte = .8f, vibrato = .006f, rauque = 0;
    int attente = 0; uint32_t graine = 1;
};
struct Voix {
    bool actif = false;
    int retard = 0, age = 0, duree = 1, attaque = 1, relache = 1;
    Gorge r{};
    Hasard h{};
    std::array<Bosse, 3> b{};
    float ph = 0, dt = 0, phV = 0, phR = 0, trem = 0, pG = 0, pD = 0;
    void lancer(const Gorge& g) {
        r = g; actif = true; retard = g.attente; age = 0; b = {};
        duree = std::max(64, int(g.duree * kFe)); attaque = std::max(32, int(g.attaque * kFe)); relache = std::max(32, int(g.relache * kFe));
        h.s = g.graine * 2654435761u | 1u; ph = h.unite(); phV = h.unite(); phR = 0; trem = 0;
        const float p = std::clamp(g.pan, -1.f, 1.f);
        pG = std::sqrt(.5f * (1.f - p)); pD = std::sqrt(.5f * (1.f + p));
    }
    float pas() {
        if (retard > 0) { --retard; return 0.f; }
        if ((age & 31) == 0) {
            static constexpr float bouche[3][3] = {{320.f, 800.f, 2250.f}, {460.f, 880.f, 2450.f}, {740.f, 1190.f, 2600.f}};
            const float u = float(age) / float(duree);
            float f = u < r.sommet ? r.fa * std::pow(r.fb / r.fa, lisse(u / r.sommet)) : r.fb * std::pow(r.fc / r.fb, lisse((u - r.sommet) / (1.f - r.sommet)));
            phV += 32.f * 5.3f / kFe; phV -= std::floor(phV);
            trem += .06f * (h.pas() - trem); // la hauteur n'est jamais tout à fait tenue
            f *= 1.f + r.vibrato * std::sin(kTau * phV) + .02f * trem;
            dt = f / kFe;
            const float v = std::clamp(r.voyelleA + (r.voyelleB - r.voyelleA) * std::sin(kPi * u), 0.f, 2.f);
            const int i = std::min(1, int(v)); const float m = v - float(i);
            for (size_t k = 0; k < 3; ++k) b[k].regler(bouche[i][k] * (1.f - m) + bouche[i + 1][k] * m, .16f);
        }
        ph += dt; if (ph >= 1.f) ph -= 1.f;
        float x = scie(ph, dt);
        if (r.rauque > 0.f) {
            phR += (71.f + 20.f * trem) / kFe; if (phR >= 1.f) phR -= 1.f;
            x = x * (1.f - r.rauque * (.5f + .5f * std::sin(kTau * phR))) + .5f * r.rauque * h.pas();
        }
        float e = 1.f;
        if (age < attaque) e = lisse(float(age) / float(attaque));
        if (duree - age < relache) e *= lisse(float(duree - age) / float(relache));
        if (++age >= duree) actif = false;
        return (b[0].pas(x) + .55f * b[1].pas(x) + .22f * b[2].pas(x)) * e * r.force * 2.2f;
    }
};

// Chant des sphères : une voix presque pure qui enfle, glisse sur sa note et s'éteint.
struct Chant {
    bool actif = false;
    int retard = 0, age = 0, duree = 1;
    float ph = 0, phV = 0, f = 440, force = 0, pG = 0, pD = 0;
    void lancer(float hauteur, float intensite, float pan, float secondes, int attente = 0) {
        actif = true; retard = attente; age = 0; duree = std::max(480, int(secondes * kFe));
        ph = phV = 0.f; f = hauteur; force = intensite;
        const float p = std::clamp(pan, -1.f, 1.f);
        pG = std::sqrt(.5f * (1.f - p)); pD = std::sqrt(.5f * (1.f + p));
    }
    float pas() {
        if (retard > 0) { --retard; return 0.f; }
        const float u = float(age) / float(duree);
        phV += 4.4f / kFe; if (phV >= 1.f) phV -= 1.f;
        const float glisse = 1.f - .022f * (1.f - lisse(u * 5.f)); // elle arrive par en dessous, comme on chante
        ph += f * glisse * (1.f + .0032f * lisse(u * 3.f) * std::sin(kTau * phV)) / kFe; if (ph >= 1.f) ph -= 1.f;
        const float s = std::sin(kTau * ph), c = std::cos(kTau * ph), e = std::sin(kPi * u);
        if (++age >= duree) actif = false;
        return force * e * e * (s + .20f * 2.f * s * c + .07f * s * (3.f - 4.f * s * s));
    }
};

// Crypte : huit retards qui se répondent, sept secondes, chaque tour plus sourd.
struct Crypte {
    static constexpr int N = 8192, M = N - 1;
    static constexpr int kLignes[8] = {2657, 3163, 3607, 4153, 4717, 5333, 6007, 6803};
    std::vector<float> t;
    std::array<float, 8> sourd{}, garde{};
    float hx = 0; int w = 0, calme = 0;
    const float aigu = pole(2100.f), bas = pole(48.f);
    Crypte() : t(size_t(N) * 8, 0.f) { for (size_t k = 0; k < 8; ++k) garde[k] = std::pow(10.f, -3.f * float(kLignes[k]) / (7.f * kFe)); }
    void vider() { std::fill(t.begin(), t.end(), 0.f); sourd = {}; hx = 0; w = 0; }
    Stereo pas(float x) {
        hx += bas * (x - hx);
        const float entree = (x - hx) * .36f + 1e-20f;
        float v[8], somme = 0.f;
        for (int k = 0; k < 8; ++k) {
            const float y = t[size_t(k * N + ((w - kLignes[k]) & M))];
            sourd[size_t(k)] += aigu * (y - sourd[size_t(k)]);
            v[k] = sourd[size_t(k)] * garde[size_t(k)]; somme += v[k];
        }
        somme *= .25f;
        for (int k = 0; k < 8; ++k) t[size_t(k * N + w)] = v[k] - somme + ((k & 1) ? -entree : entree);
        w = (w + 1) & M;
        return {v[0] + v[2] - v[4] + v[6], v[1] - v[3] + v[5] + v[7]};
    }
};

// Bande : les dernières secondes de la musique du jeu, relues à une autre allure.
// Ralentie, la musique tombe dans le grave ; à l'envers, elle est aspirée.
// Deux têtes : l'une prend la suite de l'autre en fondu, sans clic.
struct Bande {
    static constexpr int N = 1 << 18, M = N - 1;
    std::vector<Stereo> t;
    struct Tete { double retard = 0; float gain = 0; bool monte = false; } tetes[2];
    int w = 0; // dernière place écrite
    Bande() : t(size_t(N)) {}
    void vider() { std::fill(t.begin(), t.end(), Stereo{}); tetes[0] = tetes[1] = {}; w = 0; }
    void ecrire(Stereo x) { w = (w + 1) & M; t[size_t(w)] = x; }
    // Prend la musique exactement où elle en est : au premier échantillon, rien ne change.
    void saisir() { tetes[0] = {0., 1.f, true}; tetes[1] = {}; }
    // L'autre tête repart du présent ; appelée sur la barre, la musique ralentie reste en mesure.
    void repartir() {
        const int i = tetes[0].monte ? 1 : 0;
        tetes[i] = {0., tetes[i].gain, true}; tetes[1 - i].monte = false;
    }
    Stereo lire(float allure) { // allure 1 : normale ; 0,5 : une octave plus bas ; négative : à l'envers
        Stereo y{};
        for (auto& q : tetes) {
            q.gain = std::clamp(q.gain + (q.monte ? 1.f : -1.f) / (.07f * kFe), 0.f, 1.f);
            if (q.gain > 0.f) {
                const double pos = std::clamp(q.retard, 0., double(N - 4));
                const int i = int(pos); const float fr = float(pos - i), g = std::sin(.5f * kPi * q.gain);
                const auto &a = t[size_t((w - i) & M)], &b = t[size_t((w - i - 1) & M)];
                y.g += g * (a.g + fr * (b.g - a.g)); y.d += g * (a.d + fr * (b.d - a.d));
            }
            q.retard += 1. - double(allure);
        }
        return y;
    }
};

// Bourdon : la note grave du bas astral. Le triton et la seconde mineure s'y
// ajoutent avec le niveau. Ne s'arrête jamais pendant le trip, même au raté.
struct Bourdon {
    std::array<float, 5> ph{};
    float gain = 0, cible = 0, f = 55, cibleF = 55, faux = 0, cibleFaux = 0, ouvert = 0, l1 = 0, l2 = 0, a = .02f, phL = 0;
    float pas() {
        gain += (cible - gain) * (cible > gain ? 1.f / (.55f * kFe) : 1.f / (1.2f * kFe));
        if (gain < 1e-5f && cible == 0.f) { gain = 0.f; return 0.f; }
        f += (cibleF - f) * (1.f / (1.1f * kFe)); faux += (cibleFaux - faux) * (1.f / (.9f * kFe));
        const float rapports[5] = {1.f, 1.0058f, 2.0093f, 1.4142f, 2.1189f}, parts[5] = {.9f, .9f, .32f, .50f * faux, .30f * faux};
        float x = 0.f;
        for (size_t k = 0; k < 5; ++k) {
            const float dt = f * rapports[k] / kFe;
            ph[k] += dt; if (ph[k] >= 1.f) ph[k] -= 1.f;
            x += parts[k] * scie(ph[k], dt);
        }
        phL += .083f / kFe; if (phL >= 1.f) phL -= 1.f;
        a = kTau * (190.f + 90.f * (1.f - 4.f * std::abs(phL - .5f)) + 260.f * ouvert) / kFe;
        l1 += a * (x - l1); l2 += a * (l1 - l2);
        return gain * l2;
    }
};

// La Chose du fond : un râle très grave, irrégulier, qui passe dans une gorge.
struct Grondement {
    Hasard h{};
    float gain = 0, cible = 0, ph = 0, phR = 0, lent = 0, g1 = 0, g2 = 0;
    Bosse b1{}, b2{};
    unsigned n = 0;
    float pas() {
        gain += (cible - gain) * (1.f / (.45f * kFe));
        if (gain < 1e-5f && cible == 0.f) { gain = 0.f; return 0.f; }
        if ((n++ & 63u) == 0u) {
            lent += .012f * (h.pas() - lent) ;
            const float v = std::clamp(9.f * lent, -1.f, 1.f);
            b1.regler(150.f * (1.f + .35f * v), .45f); b2.regler(430.f * (1.f - .30f * v), .40f);
        }
        const float v = std::clamp(9.f * lent, -1.f, 1.f), dt = (37.f + 9.f * v) / kFe;
        ph += dt; if (ph >= 1.f) ph -= 1.f;
        phR += (14.f + 6.f * v) / kFe; if (phR >= 1.f) phR -= 1.f;
        const float claque = std::exp(-3.2f * phR) * std::min(1.f, phR * 14.f); // la gorge claque, une quinzaine de fois par seconde
        g1 += .05f * (h.pas() - g1);
        const float x = (scie(ph, dt) + 2.4f * g1) * (.35f + 1.25f * claque);
        return gain * 1.3f * sature(1.7f * (b1.pas(x) + .7f * b2.pas(x) + .22f * x));
    }
};

// L'état vibratoire : un bourdonnement qui tremble. Sert à l'ouverture (il monte
// puis se dissout) et à la fin (il remonte pendant l'aspiration).
struct Vibration {
    float ph1 = 0, ph2 = 0, phT = 0, gain = 0, cible = 0, f = 55, coupe = 300, tremble = 8, l1 = 0, l2 = 0;
    float pas() {
        gain += (cible - gain) * (cible > gain ? 1.f / (.05f * kFe) : 1.f / (.16f * kFe));
        if (gain < 1e-5f && cible == 0.f) { gain = 0.f; return 0.f; }
        ph1 += f / kFe; if (ph1 >= 1.f) ph1 -= 1.f;
        ph2 += f * 1.0091f / kFe; if (ph2 >= 1.f) ph2 -= 1.f;
        phT += tremble / kFe; if (phT >= 1.f) phT -= 1.f;
        const float x = scie(ph1, f / kFe) + scie(ph2, f * 1.0091f / kFe), a = std::min(.9f, kTau * coupe / kFe);
        l1 += a * (x - l1); l2 += a * (l1 - l2);
        return gain * l2 * (.72f + .28f * std::sin(kTau * phT));
    }
};

// ---------------- Ce que jouent le voyage astral et Enfer ----------------
// Sphères : la gamme de la mineur sans demi-ton, qui va avec les quatre accords du jeu.
inline constexpr int8_t kSpheres[8] = {31, 27, 36, 34, 29, 39, 31, 24};
inline constexpr int8_t kOuvre[6] = {12, 19, 24, 27, 31, 38}; // l'air s'ouvre : la mineur et sa neuvième
// Glas d'Enfer : un cran plus bas à chaque demi-niveau, par demi-tons faux.
inline constexpr int8_t kGlas[9] = {11, 9, 7, 6, 4, 3, 1, 0, -5};
// Chœur en grappe : des notes qui se frottent, deux grappes en alternance.
inline constexpr int8_t kGrappe[2][4] = {{0, 1, 6, 13}, {-2, 3, 5, 11}};

} // namespace tripson
