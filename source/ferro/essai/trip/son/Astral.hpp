// Les instruments du voyage astral et du bas astral (Enfer) : souffles, voix,
// crypte (réverbération longue et sombre), bande qui ralentit ou recule,
// bourdon, grondement de la Chose, chant des sphères, vibration de la sortie du
// corps. Le traitement est calculé dans ferro-arcade, espace.rs ; les tampons
// restent la propriété de l'hôte (pris une fois, avant le rappel audio).
#pragma once
#include "Espace.hpp"

namespace tripson {

struct Hasard;
struct Bosse;
struct Air;
struct Souffle;
struct Gorge;
struct Voix;
struct Chant;
struct CrypteEtat;
struct BandeEtat;
struct Bourdon;
struct Grondement;
struct Vibration;

extern "C" {
float ferro_espace_hasard_pas(Hasard*);
float ferro_espace_hasard_unite(Hasard*);
void ferro_espace_bosse_regler(Bosse*, float, float);
float ferro_espace_bosse_pas(Bosse*, float);
void ferro_espace_souffle_lancer(Souffle*, const Air*);
float ferro_espace_souffle_pas(Souffle*);
void ferro_espace_voix_lancer(Voix*, const Gorge*);
float ferro_espace_voix_pas(Voix*);
void ferro_espace_chant_lancer(Chant*, float, float, float, float, int);
float ferro_espace_chant_pas(Chant*);
void ferro_espace_crypte_init(CrypteEtat*);
void ferro_espace_crypte_vider(CrypteEtat*, float*, size_t);
void ferro_espace_crypte_pas(CrypteEtat*, float*, size_t, float, Stereo*);
void ferro_espace_bande_vider(BandeEtat*, Stereo*, size_t);
void ferro_espace_bande_ecrire(BandeEtat*, Stereo*, size_t, const Stereo*);
void ferro_espace_bande_saisir(BandeEtat*);
void ferro_espace_bande_repartir(BandeEtat*);
void ferro_espace_bande_lire(BandeEtat*, const Stereo*, size_t, float, Stereo*);
float ferro_espace_bourdon_pas(Bourdon*);
float ferro_espace_grondement_pas(Grondement*);
float ferro_espace_vibration_pas(Vibration*);
}

struct Hasard { // bruit blanc, de -1 à 1
    uint32_t s = 0x9E3779B9u;
    float pas() { return ferro_espace_hasard_pas(this); }
    float unite() { return ferro_espace_hasard_unite(this); }
};

// Passe-bande stable à toute fréquence ; gain 1 au centre.
struct Bosse {
    float i1 = 0, i2 = 0, a1 = 0, a2 = 0, a3 = 0, k = 1;
    void regler(float f, float amorti) { ferro_espace_bosse_regler(this, f, amorti); }
    float pas(float x) { return ferro_espace_bosse_pas(this, x); }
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
    void lancer(const Air& a) { ferro_espace_souffle_lancer(this, &a); }
    float pas() { return ferro_espace_souffle_pas(this); }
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
    void lancer(const Gorge& g) { ferro_espace_voix_lancer(this, &g); }
    float pas() { return ferro_espace_voix_pas(this); }
};

// Chant des sphères : une voix presque pure qui enfle, glisse sur sa note et s'éteint.
struct Chant {
    bool actif = false;
    int retard = 0, age = 0, duree = 1;
    float ph = 0, phV = 0, f = 440, force = 0, pG = 0, pD = 0;
    void lancer(float hauteur, float intensite, float pan, float secondes, int attente = 0) {
        ferro_espace_chant_lancer(this, hauteur, intensite, pan, secondes, attente);
    }
    float pas() { return ferro_espace_chant_pas(this); }
};

struct CrypteEtat {
    std::array<float, 8> sourd{}, garde{};
    float hx = 0; int w = 0, calme = 0;
    const float aigu = pole(2100.f), bas = pole(48.f);
};

// Crypte : huit retards qui se répondent, sept secondes, chaque tour plus sourd.
struct Crypte : CrypteEtat {
    static constexpr int N = 8192, M = N - 1;
    static constexpr int kLignes[8] = {2657, 3163, 3607, 4153, 4717, 5333, 6007, 6803};
    std::vector<float> t;
    Crypte() : t(size_t(N) * 8, 0.f) { ferro_espace_crypte_init(static_cast<CrypteEtat*>(this)); }
    void vider() { ferro_espace_crypte_vider(static_cast<CrypteEtat*>(this), t.data(), t.size()); }
    Stereo pas(float x) {
        Stereo y{};
        ferro_espace_crypte_pas(static_cast<CrypteEtat*>(this), t.data(), t.size(), x, &y);
        return y;
    }
};

struct BandeEtat {
    struct Tete { double retard = 0; float gain = 0; bool monte = false; } tetes[2];
    int w = 0; // dernière place écrite
};

// Bande : les dernières secondes de la musique du jeu, relues à une autre allure.
// Ralentie, la musique tombe dans le grave ; à l'envers, elle est aspirée.
// Deux têtes : l'une prend la suite de l'autre en fondu, sans clic.
struct Bande : BandeEtat {
    static constexpr int N = 1 << 18, M = N - 1;
    std::vector<Stereo> t;
    Bande() : t(size_t(N)) {}
    void vider() { ferro_espace_bande_vider(static_cast<BandeEtat*>(this), t.data(), t.size()); }
    void ecrire(Stereo x) { ferro_espace_bande_ecrire(static_cast<BandeEtat*>(this), t.data(), t.size(), &x); }
    // Prend la musique exactement où elle en est : au premier échantillon, rien ne change.
    void saisir() { ferro_espace_bande_saisir(static_cast<BandeEtat*>(this)); }
    // L'autre tête repart du présent ; appelée sur la barre, la musique ralentie reste en mesure.
    void repartir() { ferro_espace_bande_repartir(static_cast<BandeEtat*>(this)); }
    Stereo lire(float allure) { // allure 1 : normale ; 0,5 : une octave plus bas ; négative : à l'envers
        Stereo y{};
        ferro_espace_bande_lire(static_cast<BandeEtat*>(this), t.data(), t.size(), allure, &y);
        return y;
    }
};

// Bourdon : la note grave du bas astral. Le triton et la seconde mineure s'y
// ajoutent avec le niveau. Ne s'arrête jamais pendant le trip, même au raté.
struct Bourdon {
    std::array<float, 5> ph{};
    float gain = 0, cible = 0, f = 55, cibleF = 55, faux = 0, cibleFaux = 0, ouvert = 0, l1 = 0, l2 = 0, a = .02f, phL = 0;
    float pas() { return ferro_espace_bourdon_pas(this); }
};

// La Chose du fond : un râle très grave, irrégulier, qui passe dans une gorge.
struct Grondement {
    Hasard h{};
    float gain = 0, cible = 0, ph = 0, phR = 0, lent = 0, g1 = 0, g2 = 0;
    Bosse b1{}, b2{};
    unsigned n = 0;
    float pas() { return ferro_espace_grondement_pas(this); }
};

// L'état vibratoire : un bourdonnement qui tremble. Sert à l'ouverture (il monte
// puis se dissout) et à la fin (il remonte pendant l'aspiration).
struct Vibration {
    float ph1 = 0, ph2 = 0, phT = 0, gain = 0, cible = 0, f = 55, coupe = 300, tremble = 8, l1 = 0, l2 = 0;
    float pas() { return ferro_espace_vibration_pas(this); }
};

static_assert(std::is_standard_layout_v<Hasard>);
static_assert(sizeof(Hasard) == 4);
static_assert(alignof(Hasard) == 4);
static_assert(offsetof(Hasard, s) == 0);

static_assert(std::is_standard_layout_v<Bosse>);
static_assert(sizeof(Bosse) == 24);
static_assert(alignof(Bosse) == 4);
static_assert(offsetof(Bosse, i1) == 0);
static_assert(offsetof(Bosse, i2) == 4);
static_assert(offsetof(Bosse, a1) == 8);
static_assert(offsetof(Bosse, a2) == 12);
static_assert(offsetof(Bosse, a3) == 16);
static_assert(offsetof(Bosse, k) == 20);

static_assert(std::is_standard_layout_v<Air>);
static_assert(sizeof(Air) == 76);
static_assert(alignof(Air) == 4);
static_assert(offsetof(Air, duree) == 0);
static_assert(offsetof(Air, attaque) == 4);
static_assert(offsetof(Air, relache) == 8);
static_assert(offsetof(Air, courbe) == 12);
static_assert(offsetof(Air, f1a) == 16);
static_assert(offsetof(Air, f1b) == 20);
static_assert(offsetof(Air, f2a) == 24);
static_assert(offsetof(Air, f2b) == 28);
static_assert(offsetof(Air, amorti) == 32);
static_assert(offsetof(Air, force) == 36);
static_assert(offsetof(Air, panA) == 40);
static_assert(offsetof(Air, panB) == 44);
static_assert(offsetof(Air, sec) == 48);
static_assert(offsetof(Air, crypte) == 52);
static_assert(offsetof(Air, syllabes) == 56);
static_assert(offsetof(Air, plafond) == 60);
static_assert(offsetof(Air, attente) == 64);
static_assert(offsetof(Air, graine) == 68);
static_assert(offsetof(Air, proche) == 72);

static_assert(std::is_standard_layout_v<Souffle>);
static_assert(sizeof(Souffle) == 208);
static_assert(alignof(Souffle) == 4);
static_assert(offsetof(Souffle, actif) == 0);
static_assert(offsetof(Souffle, retard) == 4);
static_assert(offsetof(Souffle, age) == 8);
static_assert(offsetof(Souffle, duree) == 12);
static_assert(offsetof(Souffle, attaque) == 16);
static_assert(offsetof(Souffle, relache) == 20);
static_assert(offsetof(Souffle, reste) == 24);
static_assert(offsetof(Souffle, r) == 28);
static_assert(offsetof(Souffle, h) == 104);
static_assert(offsetof(Souffle, b1) == 108);
static_assert(offsetof(Souffle, b2) == 132);
static_assert(offsetof(Souffle, g1) == 156);
static_assert(offsetof(Souffle, g2) == 160);
static_assert(offsetof(Souffle, l1) == 164);
static_assert(offsetof(Souffle, l2) == 168);
static_assert(offsetof(Souffle, aP) == 172);
static_assert(offsetof(Souffle, pG) == 176);
static_assert(offsetof(Souffle, pD) == 180);
static_assert(offsetof(Souffle, syl) == 184);
static_assert(offsetof(Souffle, cible) == 188);
static_assert(offsetof(Souffle, m1) == 192);
static_assert(offsetof(Souffle, m2) == 196);
static_assert(offsetof(Souffle, c1) == 200);
static_assert(offsetof(Souffle, c2) == 204);

static_assert(std::is_standard_layout_v<Gorge>);
static_assert(sizeof(Gorge) == 68);
static_assert(alignof(Gorge) == 4);
static_assert(offsetof(Gorge, duree) == 0);
static_assert(offsetof(Gorge, attaque) == 4);
static_assert(offsetof(Gorge, relache) == 8);
static_assert(offsetof(Gorge, fa) == 12);
static_assert(offsetof(Gorge, fb) == 16);
static_assert(offsetof(Gorge, fc) == 20);
static_assert(offsetof(Gorge, sommet) == 24);
static_assert(offsetof(Gorge, voyelleA) == 28);
static_assert(offsetof(Gorge, voyelleB) == 32);
static_assert(offsetof(Gorge, force) == 36);
static_assert(offsetof(Gorge, pan) == 40);
static_assert(offsetof(Gorge, sec) == 44);
static_assert(offsetof(Gorge, crypte) == 48);
static_assert(offsetof(Gorge, vibrato) == 52);
static_assert(offsetof(Gorge, rauque) == 56);
static_assert(offsetof(Gorge, attente) == 60);
static_assert(offsetof(Gorge, graine) == 64);

static_assert(std::is_standard_layout_v<Voix>);
static_assert(sizeof(Voix) == 196);
static_assert(alignof(Voix) == 4);
static_assert(offsetof(Voix, actif) == 0);
static_assert(offsetof(Voix, retard) == 4);
static_assert(offsetof(Voix, age) == 8);
static_assert(offsetof(Voix, duree) == 12);
static_assert(offsetof(Voix, attaque) == 16);
static_assert(offsetof(Voix, relache) == 20);
static_assert(offsetof(Voix, r) == 24);
static_assert(offsetof(Voix, h) == 92);
static_assert(offsetof(Voix, b) == 96);
static_assert(offsetof(Voix, ph) == 168);
static_assert(offsetof(Voix, dt) == 172);
static_assert(offsetof(Voix, phV) == 176);
static_assert(offsetof(Voix, phR) == 180);
static_assert(offsetof(Voix, trem) == 184);
static_assert(offsetof(Voix, pG) == 188);
static_assert(offsetof(Voix, pD) == 192);

static_assert(std::is_standard_layout_v<Chant>);
static_assert(sizeof(Chant) == 40);
static_assert(alignof(Chant) == 4);
static_assert(offsetof(Chant, actif) == 0);
static_assert(offsetof(Chant, retard) == 4);
static_assert(offsetof(Chant, age) == 8);
static_assert(offsetof(Chant, duree) == 12);
static_assert(offsetof(Chant, ph) == 16);
static_assert(offsetof(Chant, phV) == 20);
static_assert(offsetof(Chant, f) == 24);
static_assert(offsetof(Chant, force) == 28);
static_assert(offsetof(Chant, pG) == 32);
static_assert(offsetof(Chant, pD) == 36);

static_assert(std::is_standard_layout_v<CrypteEtat>);
static_assert(sizeof(CrypteEtat) == 84);
static_assert(alignof(CrypteEtat) == 4);
static_assert(offsetof(CrypteEtat, sourd) == 0);
static_assert(offsetof(CrypteEtat, garde) == 32);
static_assert(offsetof(CrypteEtat, hx) == 64);
static_assert(offsetof(CrypteEtat, w) == 68);
static_assert(offsetof(CrypteEtat, calme) == 72);
static_assert(offsetof(CrypteEtat, aigu) == 76);
static_assert(offsetof(CrypteEtat, bas) == 80);

static_assert(std::is_standard_layout_v<BandeEtat::Tete>);
static_assert(sizeof(BandeEtat::Tete) == 16);
static_assert(alignof(BandeEtat::Tete) == 8);
static_assert(offsetof(BandeEtat::Tete, retard) == 0);
static_assert(offsetof(BandeEtat::Tete, gain) == 8);
static_assert(offsetof(BandeEtat::Tete, monte) == 12);

static_assert(std::is_standard_layout_v<BandeEtat>);
static_assert(sizeof(BandeEtat) == 40);
static_assert(alignof(BandeEtat) == 8);
static_assert(offsetof(BandeEtat, tetes) == 0);
static_assert(offsetof(BandeEtat, w) == 32);

static_assert(std::is_standard_layout_v<Bourdon>);
static_assert(sizeof(Bourdon) == 64);
static_assert(alignof(Bourdon) == 4);
static_assert(offsetof(Bourdon, ph) == 0);
static_assert(offsetof(Bourdon, gain) == 20);
static_assert(offsetof(Bourdon, cible) == 24);
static_assert(offsetof(Bourdon, f) == 28);
static_assert(offsetof(Bourdon, cibleF) == 32);
static_assert(offsetof(Bourdon, faux) == 36);
static_assert(offsetof(Bourdon, cibleFaux) == 40);
static_assert(offsetof(Bourdon, ouvert) == 44);
static_assert(offsetof(Bourdon, l1) == 48);
static_assert(offsetof(Bourdon, l2) == 52);
static_assert(offsetof(Bourdon, a) == 56);
static_assert(offsetof(Bourdon, phL) == 60);

static_assert(std::is_standard_layout_v<Grondement>);
static_assert(sizeof(Grondement) == 84);
static_assert(alignof(Grondement) == 4);
static_assert(offsetof(Grondement, h) == 0);
static_assert(offsetof(Grondement, gain) == 4);
static_assert(offsetof(Grondement, cible) == 8);
static_assert(offsetof(Grondement, ph) == 12);
static_assert(offsetof(Grondement, phR) == 16);
static_assert(offsetof(Grondement, lent) == 20);
static_assert(offsetof(Grondement, g1) == 24);
static_assert(offsetof(Grondement, g2) == 28);
static_assert(offsetof(Grondement, b1) == 32);
static_assert(offsetof(Grondement, b2) == 56);
static_assert(offsetof(Grondement, n) == 80);

static_assert(std::is_standard_layout_v<Vibration>);
static_assert(sizeof(Vibration) == 40);
static_assert(alignof(Vibration) == 4);
static_assert(offsetof(Vibration, ph1) == 0);
static_assert(offsetof(Vibration, ph2) == 4);
static_assert(offsetof(Vibration, phT) == 8);
static_assert(offsetof(Vibration, gain) == 12);
static_assert(offsetof(Vibration, cible) == 16);
static_assert(offsetof(Vibration, f) == 20);
static_assert(offsetof(Vibration, coupe) == 24);
static_assert(offsetof(Vibration, tremble) == 28);
static_assert(offsetof(Vibration, l1) == 32);
static_assert(offsetof(Vibration, l2) == 36);

// ---------------- Ce que jouent le voyage astral et Enfer ----------------
// Sphères : la gamme de la mineur sans demi-ton, qui va avec les quatre accords du jeu.
inline constexpr int8_t kSpheres[8] = {31, 27, 36, 34, 29, 39, 31, 24};
inline constexpr int8_t kOuvre[6] = {12, 19, 24, 27, 31, 38}; // l'air s'ouvre : la mineur et sa neuvième
// Glas d'Enfer : un cran plus bas à chaque demi-niveau, par demi-tons faux.
inline constexpr int8_t kGlas[9] = {11, 9, 7, 6, 4, 3, 1, 0, -5};
// Chœur en grappe : des notes qui se frottent, deux grappes en alternance.
inline constexpr int8_t kGrappe[2][4] = {{0, 1, 6, 13}, {-2, 3, 5, 11}};

} // namespace tripson
