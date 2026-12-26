// Les gardiens, les trouvailles et les charmes dans le vrai jeu : ce que la partie retient. PartieRencontre.inl l'écrit ; l'image (DessinRencontre.hpp),
// l'affichage (AffichageRencontre.hpp) et le son le lisent.
#pragma once
#include "Bonus.hpp"
#include "Nuit.hpp"
#include "Secrets.hpp"
#include "Trip.hpp"
#include "rencontres/Toutes.hpp"
#include <array>
#include <initializer_list>
#include <vector>

namespace jeutrip {
inline constexpr float kVitesseButin = 430.f;                       // cm/s : une trouvaille vient à la vitre
inline constexpr float kPauseButin = 6.5f, kChanceButin = .60f;     // s entre deux trouvailles ; part des obstacles cassés qui en lâchent une
inline constexpr float kCoteCharme = 215.f, kAttenteCharme = 150.f; // cm : les deux charmes, à gauche et à droite, attendent là qu'on en prenne un
inline constexpr float kChoixTombe = 14.f;                          // s : s'il ne choisit pas, le premier vient à lui
inline constexpr float kMessage = 2.2f;                             // s à l'écran
inline constexpr int kEclatsGardien = 25;
inline constexpr float kCarte = 3.4f;                               // s : le nom du lieu où l'on arrive
inline constexpr int kSoufflesMax = 6;
inline constexpr int kEclatsHeure = 42;                             // ce que rapporte l'heure pile
inline constexpr float kCoeur = .75f;                               // s : le cercle d'un renvoi plein cœur

struct Aventure {
    rencontre::Rencontre boss, butin;         // le gardien ou la salle ; ce qui flotte vers lui
    bonus::Etat bonus; bonus::Reglages reglages;
    int salle = -1, essais = 0, trips = 0; unsigned jouees = 0; float jeton = 1e9f; // la salle d'arcade de ce trip, son jeton qui passe (s avant le prochain), celles déjà jouées
    int salles = 0, reussies = 0;             // pour le bilan
    nuit::Nuit laNuit; int recordAvant = -1; bool comptee = false; // l'heure, les souffles ; le record d'avant cette partie ; elle est écrite dans le livre
    struct Carte { int genre = 0, variante = 0; float age = 99; bool neuf = false; int delire = 0; } carte; // le lieu qui se présente en arrivant
    int quoi = -1;                            // le gardien de ce trip, choisi dès son début
    std::uint32_t trip = 0;                   // lequel : pour voir qu'un autre commence
    std::array<int, 5> dernier{-1, -1, -1, -1, -1}; // par produit : le gardien de la dernière fois
    std::array<int, 2> offre{-1, -1}; float choix = -1; // les deux charmes proposés ; s depuis qu'ils sont là (négatif : aucun)
    float pause = 3, envers = 0, vitre = 1, deuxieme = 0; // s avant la prochaine trouvaille ; commandes à l'envers, 0..1 ; taille de la vitre, lissée ; s avant la prochaine boule jumelle
    int ribambelle = 0; float prochaineRibambelle = 0;
    enum Quoi { Rien, Trouve, Garde, Sauve, Paru, Vaincu, Parti, Souffle, Reussi, Finie, Jeton, Releve, Secret, Emporte };
    struct Message { int sorte = 0, quoi = 0; float age = 99; bool neuf = false; } message; // neuf : pour la première fois, à écrire dans le carnet
    int neufs = 0;                            // ce que cette nuit a ajouté au carnet
    int aide = -1;                            // la main tendue à qui perd (Rencontre.hpp) ; -1 : pas encore réglée
    int venus = 0, vaincus = 0, blessures = 0, ramasses = 0, laches = 0; // pour le bilan
    secret::Renvois renvois; secret::Secousse secousse; secret::Clavier clavier; bool code = false; unsigned trouves = 0; int minuteVue = 0; // les clins d'œil ; un bit par trouvé cette nuit
    struct Coeur { float x = 0, y = 0, age = 99; int rang = 0; } coeur; // le dernier renvoi plein cœur, au plan de la vitre
    bool robot = false, gagne = false;                       // le pilote des essais : ses commandes ne s'inversent pas
    bool occupe() const { return boss.active() || choix >= 0; }
    void dire(int sorte, int q, bool neuf = false) { message = {sorte, q, 0, neuf}; }
};

extern "C" {
    void trip_butin_avancer(rencontre::Cible*, const rencontre::Vitre*, float dt, float choix, int premier,
                            bool bouleArrive, bool plusRien, bool attire);
    bool trip_butin_piloter(const rencontre::Cible* boss, const rencontre::Cible* butin, bool actif,
                            float choix, int venus, float tBoule, float* position);
    int trip_butin_choisir(const int* offre, std::uint32_t prises, float x);
}

static_assert(rencontre::butin::kCharme == 21 && rencontre::butin::kEclat == 40 && bonus::kCharmes <= 32);
static_assert(kCoteCharme == 215.f && kAttenteCharme == 150.f && kChoixTombe == 14.f);

// Les deux prises peuvent arriver dans le même pas. Seule la récompense
// du côté visé est attribuée. Les autres objets gardent leur ordre.
inline const rencontre::Dit* charmeRamasse(const Aventure& a, float x) {
    if (a.choix < 0.f || a.butin.dits.empty()) return nullptr;
    constexpr int debut = rencontre::butin::kCharme;
    std::uint32_t prises = 0;
    for (const auto& d : a.butin.dits) {
        if (d.sorte == rencontre::Dit::Prise && d.genre >= debut && d.genre < debut + bonus::kCharmes)
            prises |= std::uint32_t{1} << (d.genre - debut);
    }
    if (!prises) return nullptr;
    const int garde = trip_butin_choisir(a.offre.data(), prises, x);
    if (garde < 0) return nullptr;
    for (const auto& d : a.butin.dits)
        if (d.sorte == rencontre::Dit::Prise && d.genre == debut + garde) return &d;
    return nullptr;
}

// Ce dont l'affichage dépend : il n'est redessiné que si une de ces valeurs change (Mac.mm).
inline void marquer(std::vector<double>& m, const Aventure& a, bool horsJeu) {
    m.push_back(nuit::minutes(a.laNuit)); m.push_back(a.laNuit.aube ? 1. : 0.); m.push_back(a.recordAvant);
    if (horsJeu) { m.push_back(-1); return; }
    const auto cran = [](float x, float n) { return double(std::floor(x * n)); };
    m.push_back(a.laNuit.souffles); m.push_back(a.carte.age < kCarte ? cran(std::max(0.f, a.carte.age), 30) : -1.); m.push_back(a.carte.genre * 32 + a.carte.variante * 4 + a.carte.delire);
    const auto& b = a.boss; m.push_back(b.active() ? double(b.phase) : -1.);
    if (b.active() && b.fiche) {
        m.push_back(b.phase == rencontre::Rencontre::Joue && b.depuis > .5f ? -1. : cran(b.depuis, 30));
        m.push_back(b.fiche->but > 0 ? double(b.points) : cran(b.vie(), 270)); m.push_back(b.blessures); m.push_back(b.reste < 10.f ? std::ceil(b.reste) : 99.);
    }
    m.push_back(a.choix < 0 ? -1. : cran(std::min(a.choix, 1.3f), 30)); m.push_back(a.offre[0]); m.push_back(a.offre[1]);
    m.push_back(a.message.age < kMessage ? cran(a.message.age, 30) : -1.); m.push_back(a.message.sorte); m.push_back(a.message.quoi); m.push_back(a.bonus.gagnes);
    m.push_back(a.coeur.age < kCoeur ? cran(a.coeur.age, 60) : -1.); m.push_back(a.coeur.x);
    for (float l : a.bonus.loots) m.push_back(l <= 0 ? -1. : l < .4f ? 1000. + cran(l, 30) : cran(l, 8));
}

// Le nom de ce qu'il voit : trois délires par produit.
inline const char* nomDelire(trip::Produit p, int d, nuit::Langue l) {
    static const char* const n[5][3][3] = {
        {{"les murs respirent", "breathing walls", "las paredes respiran"}, {"les miroirs", "the mirrors", "los espejos"}, {"le dessin vivant", "the living drawing", "el dibujo vivo"}},
        {{"tout respire", "everything breathes", "todo respira"}, {"trop grand, trop petit", "too big, too small", "muy grande, muy pequeño"}, {"des visages partout", "faces everywhere", "caras por todas partes"}},
        {{"les fleurs de néon", "neon flowers", "flores de neón"}, {"l'image dans l'image", "the picture in the picture", "la imagen en la imagen"}, {"les rouages", "the clockwork", "los engranajes"}},
        {{"l'écho", "the echo", "el eco"}, {"le fou rire", "the giggles", "la risa floja"}, {"les ronds de fumée", "smoke rings", "los anillos de humo"}},
        {{"les ombres", "the shadows", "las sombras"}, {"les absences", "the blackouts", "las ausencias"}, {"la fièvre", "the fever", "la fiebre"}}};
    return n[size_t(p)][size_t(std::clamp(d, 0, 2))][size_t(l)];
}
// La prochaine salle d'arcade : jamais deux fois la même avant de les avoir toutes jouées.
inline int salleDe(unsigned& jouees, float hasard) {
    int n = 0, la[rencontre::kSalles]{};
    for (int tour = 0; tour < 2 && !n; ++tour) { if (tour) jouees = 0; for (int i = 0; i < rencontre::kSalles; ++i) if (rencontre::fiche(rencontre::kPremiereSalle + i) && !(jouees >> i & 1u)) la[n++] = i; }
    if (!n) return -1;
    return rencontre::kPremiereSalle + la[std::min(n - 1, int(hasard * float(n)))];
}
// Les gardiens que ce produit peut réveiller, dans ce lieu. Ceux dont le fichier manque ne viennent pas.
inline int gardienDe(trip::Produit p, int variante, int dernier, float hasard) {
    std::array<int, 2> c{-1, -1};
    switch (p) {
        case trip::Produit::Buvard: c = {2, 3}; break;
        case trip::Produit::Champignons: c = {4, 5}; break;
        case trip::Produit::Neon: c = {6, 7}; break;
        case trip::Produit::Herbe: c = {0, 1}; break;
        case trip::Produit::Datura: c = {variante == 1 ? 18 : variante == 2 ? 9 : 8, 8}; break;
    }
    for (int& q : c) if (q >= 0 && !rencontre::fiche(q)) q = -1;
    if (c[0] < 0 || c[0] == c[1]) return c[1];
    if (c[1] < 0) return c[0];
    if (p == trip::Produit::Datura) return c[0];
    return dernier == c[0] ? c[1] : dernier == c[1] ? c[0] : c[hasard < .5f ? 0 : 1];
}
}
