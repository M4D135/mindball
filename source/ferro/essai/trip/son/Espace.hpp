// L'espace des trips : écho à bande, réverbération à ressort, filtres du
// bureau de mixage. Le traitement est calculé dans ferro-arcade, espace.rs ;
// les tampons restent la propriété de l'hôte (alloués une fois, hors du rappel audio).
#pragma once
#include "Instruments.hpp"
#include <type_traits>
#include <vector>

namespace tripson {

struct EchoEtat;
struct RessortEtat;
struct Filtre;

extern "C" {
void ferro_espace_echo_vider(EchoEtat*, float*, size_t, float*, size_t);
void ferro_espace_echo_changer_doux(EchoEtat*, float, float, float, float, float, float);
void ferro_espace_echo_pas(EchoEtat*, float*, size_t, float*, size_t, float, float, Stereo*);
void ferro_espace_ressort_vider(RessortEtat*, float*, size_t, float*, size_t);
void ferro_espace_ressort_pas(RessortEtat*, float*, size_t, float*, size_t, float, Stereo*);
void ferro_espace_filtre_regler(Filtre*, float, float);
void ferro_espace_filtre_bas(Filtre*, const Stereo*, Stereo*);
}

struct EchoEtat {
    int w = 0;
    float lg = 0, ld = 0, hg = 0, hd = 0, phW = 0;
    float retard = 30000, retour = .5f, croise = 0, aigu = .25f, grave = .025f, pleurage = 0;
    // Transition douce entre deux réglages (sans clic ni mélange de deux tempos).
    bool change = false;
    float fondu = 1.f;
    float cRetard = 30000, cRetour = .5f, cCroise = 0, cAigu = .25f, cGrave = .025f, cPleurage = 0;
};

// Écho à bande : deux lignes, filtre et légère saturation dans la boucle,
// pleurage lent. « croise » à 1 : les répétitions passent d'un côté à l'autre.
struct Echo : EchoEtat {
    static constexpr int N = 65536, M = N - 1;
    std::vector<float> g, d;
    Echo() : g(N, 0.f), d(N, 0.f) {}
    void vider() {
        ferro_espace_echo_vider(static_cast<EchoEtat*>(this), g.data(), g.size(), d.data(), d.size());
    }
    void changerDoux(float nRetard, float nRetour, float nCroise, float nAigu, float nGrave, float nPleurage) {
        ferro_espace_echo_changer_doux(static_cast<EchoEtat*>(this), nRetard, nRetour, nCroise, nAigu, nGrave, nPleurage);
    }
    Stereo pas(float entreeG, float entreeD) {
        Stereo y{};
        ferro_espace_echo_pas(static_cast<EchoEtat*>(this), g.data(), g.size(), d.data(), d.size(), entreeG, entreeD, &y);
        return y;
    }
};

struct RessortEtat {
    int w = 0;
    std::array<float, 6> xa{}, ya{}, xb{}, yb{};
    float la = 0, lb = 0, he = 0;
};

// Ressort : deux boucles courtes, chacune suivie d'une chaîne de filtres
// passe-tout qui étale les fréquences dans le temps (le « boïng » du ressort).
struct Ressort : RessortEtat {
    static constexpr int N = 8192, M = N - 1;
    std::vector<float> a, b;
    Ressort() : a(N, 0.f), b(N, 0.f) {}
    void vider() {
        ferro_espace_ressort_vider(static_cast<RessortEtat*>(this), a.data(), a.size(), b.data(), b.size());
    }
    Stereo pas(float x) {
        Stereo y{};
        ferro_espace_ressort_pas(static_cast<RessortEtat*>(this), a.data(), a.size(), b.data(), b.size(), x, &y);
        return y;
    }
};

// Passe-bas à deux pôles, stable à toute fréquence, pour les deux canaux.
struct Filtre {
    float i1g = 0, i2g = 0, i1d = 0, i2d = 0, a1 = 0, a2 = 0, a3 = 0;
    float reglage = -1.f;
    void regler(float coupure, float q = .75f) {
        ferro_espace_filtre_regler(this, coupure, q);
    }
    Stereo bas(Stereo x) {
        Stereo y{};
        ferro_espace_filtre_bas(this, &x, &y);
        return y;
    }
};

static_assert(std::is_standard_layout_v<EchoEtat>);
static_assert(sizeof(EchoEtat) == 80);
static_assert(alignof(EchoEtat) == 4);
static_assert(offsetof(EchoEtat, w) == 0);
static_assert(offsetof(EchoEtat, lg) == 4);
static_assert(offsetof(EchoEtat, ld) == 8);
static_assert(offsetof(EchoEtat, hg) == 12);
static_assert(offsetof(EchoEtat, hd) == 16);
static_assert(offsetof(EchoEtat, phW) == 20);
static_assert(offsetof(EchoEtat, retard) == 24);
static_assert(offsetof(EchoEtat, retour) == 28);
static_assert(offsetof(EchoEtat, croise) == 32);
static_assert(offsetof(EchoEtat, aigu) == 36);
static_assert(offsetof(EchoEtat, grave) == 40);
static_assert(offsetof(EchoEtat, pleurage) == 44);
static_assert(offsetof(EchoEtat, change) == 48);
static_assert(offsetof(EchoEtat, fondu) == 52);
static_assert(offsetof(EchoEtat, cRetard) == 56);
static_assert(offsetof(EchoEtat, cRetour) == 60);
static_assert(offsetof(EchoEtat, cCroise) == 64);
static_assert(offsetof(EchoEtat, cAigu) == 68);
static_assert(offsetof(EchoEtat, cGrave) == 72);
static_assert(offsetof(EchoEtat, cPleurage) == 76);

static_assert(std::is_standard_layout_v<RessortEtat>);
static_assert(sizeof(RessortEtat) == 112);
static_assert(alignof(RessortEtat) == 4);
static_assert(offsetof(RessortEtat, w) == 0);
static_assert(offsetof(RessortEtat, xa) == 4);
static_assert(offsetof(RessortEtat, ya) == 28);
static_assert(offsetof(RessortEtat, xb) == 52);
static_assert(offsetof(RessortEtat, yb) == 76);
static_assert(offsetof(RessortEtat, la) == 100);
static_assert(offsetof(RessortEtat, lb) == 104);
static_assert(offsetof(RessortEtat, he) == 108);

static_assert(std::is_standard_layout_v<Filtre>);
static_assert(sizeof(Filtre) == 32);
static_assert(alignof(Filtre) == 4);
static_assert(offsetof(Filtre, i1g) == 0);
static_assert(offsetof(Filtre, i2g) == 4);
static_assert(offsetof(Filtre, i1d) == 8);
static_assert(offsetof(Filtre, i2d) == 12);
static_assert(offsetof(Filtre, a1) == 16);
static_assert(offsetof(Filtre, a2) == 20);
static_assert(offsetof(Filtre, a3) == 24);
static_assert(offsetof(Filtre, reglage) == 28);

} // namespace tripson
