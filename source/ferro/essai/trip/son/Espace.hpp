// L'espace des trips : écho à bande, réverbération à ressort, filtres du
// bureau de mixage. Les tampons sont alloués une fois, hors du rappel audio.
#pragma once
#include "Instruments.hpp"
#include <vector>

namespace tripson {

// Écho à bande : deux lignes, filtre et légère saturation dans la boucle,
// pleurage lent. « croise » à 1 : les répétitions passent d'un côté à l'autre.
struct Echo {
    static constexpr int N = 65536, M = N - 1;
    std::vector<float> g, d;
    int w = 0;
    float lg = 0, ld = 0, hg = 0, hd = 0, phW = 0;
    float retard = 30000, retour = .5f, croise = 0, aigu = .25f, grave = .025f, pleurage = 0;
    // Transition douce entre deux réglages (sans clic ni mélange de deux tempos).
    bool change = false;
    float fondu = 1.f;
    float cRetard = 30000, cRetour = .5f, cCroise = 0, cAigu = .25f, cGrave = .025f, cPleurage = 0;
    Echo() : g(N, 0.f), d(N, 0.f) {}
    void vider() {
        std::fill(g.begin(), g.end(), 0.f); std::fill(d.begin(), d.end(), 0.f);
        lg = ld = hg = hd = phW = 0.f; w = 0; change = false; fondu = 1.f;
    }
    void changerDoux(float nRetard, float nRetour, float nCroise, float nAigu, float nGrave, float nPleurage) {
        cRetard = nRetard; cRetour = nRetour; cCroise = nCroise; cAigu = nAigu; cGrave = nGrave; cPleurage = nPleurage;
        change = true;
    }
    Stereo pas(float entreeG, float entreeD) {
        if (change) {
            fondu = std::max(0.f, fondu - 1.f / (.035f * kFe));
            if (fondu <= 0.f) {
                vider();
                retard = cRetard; retour = cRetour; croise = cCroise; aigu = cAigu; grave = cGrave; pleurage = cPleurage;
                fondu = 0.f;
            }
        } else if (fondu < 1.f) {
            fondu = std::min(1.f, fondu + 1.f / (.015f * kFe));
        }
        phW += .63f / kFe; if (phW >= 1.f) phW -= 1.f;
        const float tri = 1.f - 4.f * std::abs(phW - .5f); // triangle lent : pas de sinus par échantillon
        const float pos = float(w) - retard * (1.f + pleurage * tri);
        const float bas = std::floor(pos);
        const int i = int(bas);
        const float fr = pos - bas;
        const float yg = g[size_t(i & M)] * (1.f - fr) + g[size_t((i + 1) & M)] * fr;
        const float yd = d[size_t(i & M)] * (1.f - fr) + d[size_t((i + 1) & M)] * fr;
        lg += aigu * (yg - lg); ld += aigu * (yd - ld);
        hg += grave * (lg - hg); hd += grave * (ld - hd);
        const float fg = lg - hg, fd = ld - hd; // chaque passage perd du grave et de l'aigu
        const float rg = fg * (1.f - croise) + fd * croise, rd = fd * (1.f - croise) + fg * croise;
        g[size_t(w)] = entreeG + 1.6f * sature(retour * rg * .625f) + 1e-20f;
        d[size_t(w)] = entreeD + 1.6f * sature(retour * rd * .625f) + 1e-20f;
        w = (w + 1) & M;
        return {fg * fondu, fd * fondu};
    }
};

// Ressort : deux boucles courtes, chacune suivie d'une chaîne de filtres
// passe-tout qui étale les fréquences dans le temps (le « boïng » du ressort).
struct Ressort {
    static constexpr int N = 8192, M = N - 1;
    std::vector<float> a, b;
    int w = 0;
    std::array<float, 6> xa{}, ya{}, xb{}, yb{};
    float la = 0, lb = 0, he = 0;
    Ressort() : a(N, 0.f), b(N, 0.f) {}
    void vider() {
        std::fill(a.begin(), a.end(), 0.f); std::fill(b.begin(), b.end(), 0.f);
        xa = ya = xb = yb = {}; la = lb = he = 0.f; w = 0;
    }
    Stereo pas(float x) {
        he += .03f * (x - he);
        const float entree = x - he; // pas de grave dans le ressort
        float va = a[size_t((w - 1873) & M)], vb = b[size_t((w - 2411) & M)];
        for (size_t k = 0; k < 6; ++k) {
            const float y = .63f * va + xa[k] - .63f * ya[k]; xa[k] = va; ya[k] = y; va = y;
            const float z = .57f * vb + xb[k] - .57f * yb[k]; xb[k] = vb; yb[k] = z; vb = z;
        }
        la += .30f * (va - la); lb += .26f * (vb - lb);
        a[size_t(w)] = entree + .78f * la + 1e-20f;
        b[size_t(w)] = entree + .75f * lb + 1e-20f;
        w = (w + 1) & M;
        return {la, lb};
    }
};

// Passe-bas à deux pôles, stable à toute fréquence, pour les deux canaux.
struct Filtre {
    float i1g = 0, i2g = 0, i1d = 0, i2d = 0, a1 = 0, a2 = 0, a3 = 0;
    float reglage = -1.f;
    void regler(float coupure, float q = .75f) {
        if (coupure == reglage) return;
        reglage = coupure;
        const float t = std::tan(kPi * std::min(coupure, .44f * kFe) / kFe), k = 1.f / q;
        a1 = 1.f / (1.f + t * (t + k)); a2 = t * a1; a3 = t * a2;
    }
    Stereo bas(Stereo x) {
        const float g3 = x.g - i2g, g1 = a1 * i1g + a2 * g3, g2 = i2g + a2 * i1g + a3 * g3;
        i1g = 2.f * g1 - i1g; i2g = 2.f * g2 - i2g;
        const float d3 = x.d - i2d, d1 = a1 * i1d + a2 * d3, d2 = i2d + a2 * i1d + a3 * d3;
        i1d = 2.f * d1 - i1d; i2d = 2.f * d2 - i2d;
        return {g2 + 1e-20f, d2 + 1e-20f};
    }
};

} // namespace tripson
