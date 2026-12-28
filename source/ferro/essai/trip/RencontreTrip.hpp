// Les gardiens, les trouvailles et les charmes dans le vrai jeu : ce que la partie retient. PartieRencontre.inl l'écrit ; l'image (DessinRencontre.hpp),
// l'affichage (AffichageRencontre.hpp) et le son le lisent.
#pragma once
#include "Bonus.hpp"
#include "Nuit.hpp"
#include "Secrets.hpp"
#include "Trip.hpp"
#include "rencontres/Toutes.hpp"
#include <array>
#include <cstddef>
#include <initializer_list>
#include <vector>

namespace jeutrip {
inline constexpr float kCoteCharme = 215.f, kAttenteCharme = 150.f; // cm : les deux charmes, à gauche et à droite, attendent là qu'on en prenne un
inline constexpr float kChoixTombe = 14.f;                          // s : s'il ne choisit pas, le premier vient à lui
inline constexpr int kSoufflesMax = 6;
inline constexpr float kMessage = 2.2f;                             // s à l'écran
inline constexpr int kEclatsHeure = 42;                             // ce que rapporte l'heure pile
inline constexpr float kCoeur = .75f;                               // s : le cercle d'un renvoi plein cœur

// Le tirage dépend des fiches effectivement compilées. Le masque garde les
// numéros du carnet, même si une fiche manque entre deux rencontres.
inline std::uint32_t fichesDisponibles() {
    static const auto masque = [] {
        std::uint32_t bits = 0;
        for (int i = 0; i < rencontre::kNombre; ++i)
            if (rencontre::fiche(i)) bits |= 1u << i;
        return bits;
    }();
    return masque;
}

struct Programme {
    int quoi = -1;
    std::array<int, 5> dernier{-1, -1, -1, -1, -1}; // par produit
    int salle = -1, essais = 0, trips = 0;
    std::uint32_t jouees = 0;
    float jeton = 1e9f; // secondes avant le prochain passage
};
struct PositionJeton { float x, y; };
static_assert(sizeof(PositionJeton) == 8);
struct Debut {
    std::uint32_t fiches;
    int produit, variante, gardien, salle;
    bool enfer, forcerGardien, forcerSalle;
};
static_assert(sizeof(Programme) == 44 && offsetof(Programme, salle) == 24 && offsetof(Programme, jeton) == 40);
static_assert(sizeof(Debut) == 24 && offsetof(Debut, enfer) == 20);
static_assert(rencontre::kNombre == 20 && rencontre::kPremiereSalle == 10 && rencontre::kSalles == 8);
static_assert(int(trip::Produit::Buvard) == 0 && int(trip::Produit::Champignons) == 1
              && int(trip::Produit::Neon) == 2 && int(trip::Produit::Herbe) == 3 && int(trip::Produit::Datura) == 4);

struct Aventure {
    Programme programme;
    bool salleEnAttente=false; // jeton acquis, échange à terminer
    rencontre::Rencontre boss, butin;         // le gardien ou la salle ; ce qui flotte vers lui
    bonus::Etat bonus; bonus::Reglages reglages; bonus::Alliage alliage;
    int salles = 0, reussies = 0;             // pour le bilan
    nuit::Nuit laNuit; int recordAvant = -1; bool comptee = false; // l'heure, les souffles ; le record d'avant cette partie ; elle est écrite dans le livre
    std::uint32_t trip = 0;                   // lequel : pour voir qu'un autre commence
    std::array<int, 2> offre{-1, -1}; float choix = -1; // les deux charmes proposés ; s depuis qu'ils sont là (négatif : aucun)
    float pause = 3, envers = 0, vitre = 1, deuxieme = 0; // s avant la prochaine trouvaille ; commandes à l'envers, 0..1 ; taille de la vitre, lissée ; s avant la prochaine boule jumelle
    struct Percee { int gain=0; unsigned serie=0; float age=2.f; bool objet=false; } percee;
    int ribambelle = 0; float prochaineRibambelle = 0;
    enum Quoi { Rien, Trouve, Garde, Sauve, Paru, Vaincu, Parti, Souffle, Reussi, Finie, Jeton, Releve, Secret, Emporte };
    struct Message { int sorte = 0, quoi = 0; float age = 99; bool neuf = false; } message; // neuf : pour la première fois, à écrire dans le carnet
    int neufs = 0;                            // ce que cette nuit a ajouté au carnet
    int aide = -1;                            // la main tendue à qui perd (Rencontre.hpp) ; -1 : pas encore réglée
    int venus = 0, vaincus = 0, blessures = 0, ramasses = 0, laches = 0; // pour le bilan
    secret::Renvois renvois; int parades=0; secret::Clavier clavier; bool code = false; unsigned trouves = 0; int minuteVue = 0; // les clins d'œil ; un bit par trouvé cette nuit
    struct Coeur { float x = 0, y = 0, age = 99; int rang = 0; } coeur; // le dernier renvoi plein cœur, au plan de la vitre
    bool robot = false, gagne = false;                       // le pilote des essais : ses commandes ne s'inversent pas
    bool occupe() const { return boss.active() || choix >= 0; }
    void dire(int sorte, int q, bool neuf = false) { message = {sorte, q, 0, neuf}; }
};

// Le bit i décrit la boule i de la rencontre. La principale occupe le bit 0.
struct ProjectionArene {
    float largeur, hauteur, rythme, portage;
    int nombre;
    std::array<float, rencontre::kBoules> avance{};
    std::uint32_t versVitre = 0;
};
static_assert(rencontre::kBoules == 6 && sizeof(ProjectionArene) == 48);
static_assert(offsetof(ProjectionArene, avance) == 20 && offsetof(ProjectionArene, versVitre) == 44);
static_assert(rencontre::kCoteX == 520.f && rencontre::kCoteY == 340.f);

inline constexpr int kCycleButin = -2; // la fiche doit terminer le pas
struct PasButin {
    rencontre::Vitre vitre;
    float dt, choix;
    int premier, but, blessures;
    bool bouleArrive, plusRien, attire;
};
static_assert(sizeof(PasButin) == 36 && offsetof(PasButin, dt) == 12 && offsetof(PasButin, bouleArrive) == 32);
// Les indices de garder et de relais désignent les boules supplémentaires
// avant retrait. La principale reste en dehors de ce tableau.
struct SuiteSorties {
    std::uint8_t garder[5],nombre;
    std::int8_t relais;
    bool service;
};
static_assert(rencontre::kBoules==6 && sizeof(SuiteSorties)==8);
static_assert(offsetof(SuiteSorties,nombre)==5 && offsetof(SuiteSorties,relais)==6 && offsetof(SuiteSorties,service)==7);
struct SuiteRate {
    int cause; // -1 si la boule est perdue, -2 pour le filet, sinon le charme
    bool signal, blessure;
};
struct Trouvaille {
    float x, y, z, plan, demiX, demiY;
    int produit;
    unsigned connus, malus;
    bool sure;
};
static_assert(sizeof(SuiteRate)==8 && offsetof(SuiteRate,signal)==4 && offsetof(SuiteRate,blessure)==5);
static_assert(sizeof(Trouvaille)==40 && offsetof(Trouvaille,produit)==24 && offsetof(Trouvaille,sure)==36);
static_assert(rencontre::kCibles==56 && rencontre::butin::kLoot==1);
struct BilanDuel {
    int aide, souffles, vaincus, reussies;
    bool gagne;
};
enum class SuiteDuel : int { Couloir, Revanche, Charmes };
enum class ServiceArene : int { Libre, DernierTir, Retenu };
static_assert(sizeof(BilanDuel)==20 && offsetof(BilanDuel,gagne)==16);
static_assert(Aventure::Vaincu==5 && Aventure::Parti==6 && Aventure::Reussi==8 &&
              Aventure::Finie==9 && Aventure::Emporte==13 && kMessage==2.2f && kSoufflesMax==6);
static_assert(rencontre::butin::kJeton==44 && int(trip::Gardien::Fait)==3 && int(trip::Gardien::Attendu)==1);
extern "C" {
    ServiceArene trip_arene_service(int phase, float choix, bool aLaVitre);
    bool trip_arene_dernier_tir(rencontre::Boule&, float rayon);
    int trip_arene_resultat(bonus::Etat&, BilanDuel&, bool salle, bool victoire);
    bool trip_arene_souffle(bonus::Etat&, int& souffles, float age, bool dernierSouffle);
    SuiteDuel trip_arene_fin(trip::Etat&, bool salle, bool gagne);
    bool trip_butin_jeton(rencontre::Cible*, PositionJeton);
    void trip_butin_offrir(bonus::Etat&, rencontre::Cible*, unsigned connus, int* offre, float& choix);
    std::size_t trip_butin_indice(const rencontre::Dit*, std::size_t, const int* offre, float x);
    void trip_butin_garder(bonus::Etat&, rencontre::Cible*, trip::Etat&, int* offre, float& choix, int id);
    int trip_butin_delai(bonus::Etat&, rencontre::Cible*, trip::Etat&, int* offre, float& choix, float dt);
    void trip_butin_envol(rencontre::Cible*, int& indice, float& attente, float envol, float dt);
    int trip_gardien_de(std::uint32_t fiches, int produit, int variante, int dernier, float hasard);
    void trip_programmer(Programme*, std::uint32_t* graine, const Debut*);
    void trip_jeton_secret(Programme*, std::uint32_t* graine, std::uint32_t fiches);
    bool trip_jeton_passe(Programme*, float niveau, float dt);
    PositionJeton trip_position_jeton(std::uint32_t* graine);
    void trip_salle_ouverte(Programme*);
    void trip_arene_entrer(ProjectionArene*, rencontre::Boule*);
    std::uint32_t trip_arene_revenir(const ProjectionArene*, rencontre::Boule*);
    SuiteRate trip_arene_rate(bonus::Etat&, secret::Renvois&, bool occupe, bool joue);
    bool trip_tenter_butin(bonus::Etat&, float pause, bool sure, bool guirlande);
    bool trip_arene_trouvaille(bonus::Etat&, rencontre::Cible*, float& pause, const Trouvaille&);
    SuiteSorties trip_arene_sorties(rencontre::Boule*, int nombre, std::uint32_t sorties);
    bool trip_arene_jumelle(float* attente, float dt, bool disponible);
    int trip_butin_pas(rencontre::Situation*, rencontre::Cible*, const PasButin*);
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
    const auto& dits = a.butin.dits;
    const auto i = trip_butin_indice(dits.data(), dits.size(), a.offre.data(), x);
    return i < dits.size() ? &dits[i] : nullptr;
}

// Ce dont l'affichage dépend : il n'est redessiné que si une de ces valeurs change (Mac.mm).
inline void marquer(std::vector<double>& m, const Aventure& a, bool horsJeu) {
    m.push_back(nuit::minutes(a.laNuit)); m.push_back(a.laNuit.aube ? 1. : 0.); m.push_back(a.recordAvant);
    if (horsJeu) { m.push_back(-1); return; }
    const auto cran = [](float x, float n) { return double(std::floor(x * n)); };
    m.push_back(a.laNuit.souffles);
    m.push_back(a.percee.age<1.2f ? cran(a.percee.age,30) : -1.);
    m.push_back(a.percee.gain); m.push_back(a.percee.serie); m.push_back(a.percee.objet);
    const auto& b = a.boss;
    const bool jauge = b.active() && b.fiche && b.phase != rencontre::Rencontre::Arrive;
    m.push_back(jauge ? double(b.phase) : -1.);
    if (b.active() && b.duel) {
        m.push_back(b.quoi);
        m.push_back(b.aide);
        m.push_back(b.cibles[rencontre::kCibles-2].toutes);
        m.push_back(cran(std::min(1.6f,b.depuis),30));
    }
    if (jauge) {
        m.push_back(b.phase == rencontre::Rencontre::Joue && b.depuis > .5f ? -1. : cran(b.depuis, 30));
        m.push_back(b.fiche->but > 0 ? double(b.points) : cran(b.vie(), 270)); m.push_back(b.blessures); m.push_back(b.reste < 10.f ? std::ceil(b.reste) : 99.);
    }
    m.push_back(a.choix < 0 ? -1. : cran(std::min(a.choix, 1.3f), 30)); m.push_back(a.offre[0]); m.push_back(a.offre[1]);
    m.push_back(a.message.age < kMessage ? cran(a.message.age, 30) : -1.); m.push_back(a.message.sorte); m.push_back(a.message.quoi); m.push_back(a.bonus.gagnes);
    // Deux ramassages d'une même famille peuvent porter des alliages différents.
    const bool visible=a.message.age<kMessage && a.message.sorte==Aventure::Trouve && a.alliage.objet==a.message.quoi;
    m.push_back(visible ? a.alliage.indice : -1.);
    m.push_back(visible ? cran(a.alliage.intensite(a.bonus),30) : 0.);
    m.push_back(a.message.neuf);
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
inline int gardienDe(trip::Produit p, int variante, int dernier, float hasard) {
    return trip_gardien_de(fichesDisponibles(), int(p), variante, dernier, hasard);
}
}
