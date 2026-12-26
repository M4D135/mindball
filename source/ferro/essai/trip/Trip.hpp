// Règle commune de l'essai « Trip » : un seul long voyage.
// Un objet pris ouvre un trip. Chaque vrai renvoi remplit l'élan, et le monde monte doucement avec lui. Quand l'élan
// est plein et que le palier a assez duré, le renvoi lance une onde depuis le point touché sur la vitre : le niveau
// d'après. Un raté ôte un peu d'élan ; deux ratés de suite défont un niveau. Au sommet : l'envol, où l'on ne peut rien
// perdre. Seule la prise d'un produit ouvre un décor. Si on les laisse passer, le couloir commun revient.
#pragma once
#include "Nom.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>

namespace trip {

enum class Genre : int { Aucun = 0, Prisme = 1, Dub = 2, Enfer = 3 }; // Enfer : le bad trip
enum class Phase : int { Sobre = 0, Montee = 1, Envol = 2, Retour = 3, Penombre = 4, Fin = 5 };
// Au bout d'un trip, un gardien se montre avant le vol (PartieRencontre.inl). La : le voyage l'attend, rien ne monte ni ne descend.
enum class Gardien : int { Non = 0, Attendu = 1, La = 2, Fait = 3 };

inline constexpr int kDelires = 3; // chaque produit a trois façons de faire voir le monde
inline constexpr float kSommet = 5.f;         // niveau qui déclenche l'envol
// Les ondes sont rares : une toutes les vingt-cinq secondes environ, quatre par trip. Avant (un demi-niveau par renvoi) il
// en partait une toutes les quatre secondes et demie, et un envol toutes les quarante : « super beau mais trop fréquent ».
inline constexpr float kRenvois = 10.f, kRenvoisPremier = 7.f;          // vrais renvois pour remplir l'élan ; dans le premier trip
inline constexpr float kDureePalier = 27.f, kDureePalierPremier = 14.f; // s : un palier dure au moins cela
inline constexpr float kMonte = .45f;         // ce que le monde gagne entre deux ondes, en part de niveau
inline constexpr float kMonteVite = .05f, kMonteTombe = .12f; // par seconde : il monte et redescend sans qu'on le voie bouger
inline constexpr float kPerte = .15f;         // ce qu'un raté ôte à l'élan : un renvoi et demi. Avant (.35, douze renvois), qui en rate une sur cinq ne montait plus
// La main tendue : quand l'envol se fait attendre, chaque renvoi compte davantage, chaque raté coûte moins. Une bonne main ne la voit jamais.
inline constexpr float kPeine = 110.f, kPeinePleine = 90.f; // s sans envol avant qu'elle vienne ; puis pour qu'elle soit entière
inline constexpr float kElanGarde = .5f;      // l'élan qui reste quand deux ratés de suite ont défait un niveau
inline constexpr float kNiveauPose = 2.f;     // niveau du trip dans lequel on se pose
inline constexpr int kTableaux[4] = {1, 4, 4, 3}; // combien de lieux différents a chaque trip (Prisme, Dub, Enfer)
inline constexpr float kVitesseOnde = 3500.f; // cm/s : toujours devant la boule
inline constexpr float kPortee = 9000.f;      // cm : au-delà, le front est rangé
inline constexpr float kRepos = .75f;         // s au moins entre deux renvois qui comptent : pas de mitraille
inline constexpr float kChoixVol = .20f;     // part du vol où paraît le choix du trip suivant ; la vitre revient avec lui
inline constexpr float kRetour = 3.f;         // s d'atterrissage dans le couloir nu, si aucun trip ne suit
inline constexpr int kFronts = 4;

// Hors de son corps : l'ouverture, la fin, et le raté en Enfer.
// L'ouverture est un seul film, de 0 à 1 : d'abord chez lui, pour de vrai, jusqu'à kChezLui ; puis il crie, sort de son corps
// et arrive dans le couloir. Accélérer cette seconde partie, même un peu, faisait passer trop de clair et de sombre au même
// endroit en une seconde : plus de trois éclairs (outils/eclairs.sh).
inline constexpr float kChezLui = .30f, kDureeChezLui = 3.6f, kDureeSortie = 3.5f; // s
inline constexpr float film(float q) { return q < kChezLui ? q / kChezLui * kDureeChezLui : kDureeChezLui + (q - kChezLui) / (1.f - kChezLui) * kDureeSortie; } // s depuis son début
inline constexpr float kSortie = film(1.f);   // s : au premier départ
inline constexpr float kDepartCourt = .205f;  // où il commence quand on recommence, 0..1 : un coup d'œil chez lui
inline constexpr float kSortieCourte = film(1.f) - film(kDepartCourt); // s : 4,6
inline constexpr float kAirOuvre = .53f;      // 0..1 : le couloir paraît, l'air s'ouvre (son::tripOuverture)
inline constexpr float kSortiePassee = .45f;  // s : ce qui reste quand un clic la passe
inline constexpr float kFin = 2.f;            // s : aspiré en arrière jusqu'au noir, puis le panneau
inline constexpr float kMatin = 14.f;         // s : la nuit est gagnée, il se retrouve chez lui au petit jour
inline constexpr float kPanneauMatin = .40f;  // 0..1 : le panneau paraît, le matin continue derrière lui
inline constexpr float kChoc = .86f;          // part de la fin où il retombe dans son corps (coup sourd)
inline constexpr float kNoir = .5f;           // s : raté en Enfer, noir complet
inline constexpr float kEffroi = 2.4f;        // s : le noir, la Chose contre la vitre, puis elle a reculé

// On se pose dans le trip suivant : le ciel de l'ancien se retire, de la vitre vers le fond. Sortir de la nuit d'Enfer
// prend plus longtemps : l'aube grise doit se lever sans éblouir.
inline constexpr float dureePose(Genre avant) { return avant == Genre::Enfer ? 2.6f : 1.6f; }
inline constexpr float dureeEnvol(Genre g) { return g == Genre::Dub ? 10.f : g == Genre::Enfer ? 9.f : 8.f; }

// Onde partie d'un point : tout ce qu'elle a dépassé est au niveau « vers ».
struct Front {
    float x = 0, y = 0, z = 0; // origine, cm, repère de la simulation (celui de la boule)
    float rayon = -1;          // cm ; négatif : place libre
    float vers = 0;
};

struct Etat {
    Genre genre = Genre::Aucun;
    Phase phase = Phase::Sobre;
    float niveau = 0;   // niveau montré : 0 sobre, 1 couleur, 2 matière, 3 forme, 4 lieu, 5 envol ; il monte un peu entre deux ondes
    float palier = 0;   // niveau atteint, entier : seules les ondes le changent
    float elan = 0;     // 0..1 : ce que les renvois ont rempli de ce palier
    float monte = 0;    // ce que l'image a déjà gagné sur le palier (kMonte au plus)
    float palierDepuis = 0; // s depuis que ce palier est atteint
    int ratesDeSuite = 0;   // ratés depuis le dernier renvoi
    float peine = 0;        // s passées depuis le dernier envol, une fois le premier objet pris
    float base = 0;     // niveau déjà installé partout, devant tous les fronts
    float envol = 0, retour = 0; // progressions 0..1 ; en montée, elles ne servent qu'à se poser (avant)
    int variante = 0;       // lequel des lieux de ce trip (kTableaux)
    int delire = 0, delireAvant = 0; // laquelle des trois façons de voir de ce produit (Perception.metal) ; celle du trip qu'on quitte
    Genre avant = Genre::Aucun; int varianteAvant = 0; // on se pose : le trip qu'on quitte, tant que son ciel est encore là
    std::array<int, 4> visites{}; // combien de fois chaque trip a commencé dans la partie
    int decalage = 0;       // premier lieu de la partie : deux parties ne commencent pas pareil
    bool lieuImpose = false; // prise de vue déterministe du banc
    float penombre = 0; // 0..1, lissée sur une seconde environ
    float temps = 0;    // s depuis la prise de l'objet
    float depuisPas = 1e9f;
    float sortie = 1;      // ouverture : 0 dans son corps, 1 dans le couloir
    bool courte = false;   // on recommence : elle part de kDepartCourt
    bool passee = false;   // un clic l'abrège
    int scene = 0;         // où il est vraiment : 0 sa chambre, 1 la forêt, 2 la plage, 3 le cercle de bougies, 4 la salle de bains
    Genre dernier = Genre::Aucun; // le dernier trip commencé
    bool matin = false;    // la nuit est gagnée : la fin le montre chez lui, au petit jour
    float fin = 0;         // 0..1 : la fin, du second raté au noir
    float effroi = -1;     // s depuis un raté en Enfer ; négatif : rien
    float presence = 0;    // place de la Chose, lissée : 0 au fond, 1 contre la vitre
    float lueur = 0;       // 0..1 : la boule devient la lanterne, puis cesse de l'être, en fondu
    float feu = 1;         // 0..1 : la lumière que porte la boule ; une nouvelle boule s'allume en 0,7 s
    bool boule = true;     // le jeu l'écrit : une boule est là, sur la vitre ou en vol
    float nuit = 0;        // 0..1 : Enfer est là, envol compris (le verre de la vitre s'éteint)
    bool eclairee = false; // le jeu l'écrit : la boule part vers le fond et la tient en respect
    float horloge = 0;     // s depuis le départ, ne s'arrête ni ne recule jamais pendant la partie
    float chemin = 0;      // cm : longueur des sections déjà quittées (la profondeur repart de zéro)
    int voyages = 0, renvois = 0, rates = 0;
    int aube = 0;                       // au bout de combien de trips la nuit finit (0 : jamais, pour les essais et les photos)
    bool gardiens = false;              // la partie en met un au bout de chaque trip ; sinon, le vol part tout seul
    Gardien gardien = Gardien::Non;
    std::array<Front, kFronts> fronts{}; // du plus ancien au plus récent, places libres à la fin
};

// L'état unique de la partie : le jeu l'écrit, l'image et le son le lisent.
inline Etat& courant() { static Etat e; return e; }

// Ce que chaque lieu fait prendre au joueur : la forme de l'objet et la perception en dépendent.
enum class Produit { Buvard, Champignons, Neon, Herbe, Datura };
inline constexpr Produit produit(Genre g, int variante) {
    return g == Genre::Dub ? Produit::Herbe : g == Genre::Enfer ? Produit::Datura
         : variante == 2 ? Produit::Champignons : variante == 3 ? Produit::Neon : Produit::Buvard;
}
// Le moteur C++ conserve le même état pour le rendu et le son. La progression
// et les ondes évoluent directement dans cet état dans semis/src/progression.rs.
static_assert(sizeof(Front) == 20 && sizeof(Etat) == 268 && alignof(Etat) == 4);
static_assert(offsetof(Etat, visites) == 68 && offsetof(Etat, penombre) == 92 &&
              offsetof(Etat, scene) == 112 && offsetof(Etat, horloge) == 156 &&
              offsetof(Etat, gardien) == 184 && offsetof(Etat, fronts) == 188);
extern "C" {
    int trip_lieuVoulu(const Etat&, int);
    void trip_atterrir(Etat&, int, int);
    bool trip_derniere(const Etat&);
    bool trip_prendre(Etat&, int, float, float, float, int);
    float trip_mainTendue(const Etat&);
    float trip_renvoisVoulus(const Etat&);
    float trip_dureeVoulue(const Etat&);
    int trip_ratesPermis(const Etat&);
    bool trip_renvoi(Etat&, float, float, float);
    void trip_elancer(Etat&, float);
    void trip_rate(Etat&, float, float, float);
    float trip_choseVisee(const Etat&);
    bool trip_lanterne(const Etat&);
    void trip_pas(Etat&, float);
}
inline int lieuVoulu(const Etat& e, Genre g) { return trip_lieuVoulu(e, int(g)); }
// Les disponibilités servent à la mise en jeu, jamais à modifier un objet en vol.
inline std::array<std::atomic<unsigned>, 4>& lieuxPrets() { static std::array<std::atomic<unsigned>, 4> p{~0u, ~0u, ~0u, ~0u}; return p; }
inline bool lieuPret(Genre g, int v) { return (lieuxPrets()[size_t(g)].load() & (1u << v)) != 0; }
inline int lieuSuivant(const Etat& e, Genre g) { return lieuVoulu(e, g); }
inline void atterrir(Etat& e, Genre g, int lieu = -1) { trip_atterrir(e, int(g), lieu); }
inline bool derniere(const Etat& e) { return trip_derniere(e); }
inline bool prendre(Etat& e, Genre g, float x, float y, float z, int lieu = -1) {
    return trip_prendre(e, int(g), x, y, z, lieu);
}
inline float mainTendue(const Etat& e) { return trip_mainTendue(e); }
inline float renvoisVoulus(const Etat& e) { return trip_renvoisVoulus(e); }
inline float dureeVoulue(const Etat& e) { return trip_dureeVoulue(e); }
inline int ratesPermis(const Etat& e) { return trip_ratesPermis(e); }
inline bool renvoi(Etat& e, float x, float y, float z) { return trip_renvoi(e, x, y, z); }
inline void elancer(Etat& e, float part) { trip_elancer(e, part); }
inline void rate(Etat& e, float x, float y, float z) { trip_rate(e, x, y, z); }
inline float choseVisee(const Etat& e) { return trip_choseVisee(e); }
inline bool lanterne(const Etat& e) { return trip_lanterne(e); }
inline void pas(Etat& e, float dt) { trip_pas(e, dt); }

inline void recommencer(Etat& e) { const bool g = e.gardiens; const int a = e.aube, s = e.scene, d = e.decalage; const bool fixe = e.lieuImpose; e = {}; e.lieuImpose = fixe; e.gardiens = g; e.aube = a; e.scene = s; e.decalage = d; } // directement dans le couloir (essais, photos)
// Départ d'une partie : par la sortie du corps, plus courte quand on recommence.
inline float depart(const Etat& e) { return e.courte ? kDepartCourt : 0.f; }
inline void poser(Etat& e, bool courte) { e.courte = courte; e.sortie = depart(e); e.horloge = film(e.sortie); } // l'horloge aussi : c'est le même film
inline void partir(Etat& e, bool encore) { e = {}; poser(e, encore); }
// La durée à donner au son, qui ouvre l'air à kAirOuvre de ce qu'on lui dit : au moment où le couloir paraît à l'image.
inline float dureeSon(const Etat& e) { return e.sortie >= 1.f ? 0.f : (film(kAirOuvre) - film(depart(e))) / kAirOuvre; }
// Où il est quand la nuit commence : là où l'on prend ce que donne le premier objet. Après une nuit finie dans un bad trip : la salle
// de bains. Une scène que la carte graphique prépare encore (tout premier lancement) laisse la place à une qui est prête.
inline constexpr int kScenes = 5;
inline std::atomic<unsigned>& scenesPretes() { static std::atomic<unsigned> p{~0u}; return p; }
inline int chezLui(const Etat& e, Genre premier, bool mauvais) {
    const Produit p = produit(premier, lieuVoulu(e, premier));
    const int voulu = mauvais ? 4 : p == Produit::Champignons ? 1 : p == Produit::Herbe ? 2 : p == Produit::Neon ? 3 : 0;
    const unsigned pretes = scenesPretes();
    for (int k = 0; k < kScenes; ++k) if (pretes >> (voulu + k) % kScenes & 1u) return (voulu + k) % kScenes;
    return voulu;
}
// Derrière le panneau, le matin continue de vivre alors que la partie est arrêtée.
inline void vivreMatin(Etat& e, float dt) { if (e.phase == Phase::Fin && e.matin) { e.horloge += dt; e.fin = std::min(1.f, e.fin + dt / kMatin); } }
// Un clic passe l'ouverture : ce qui reste défile vite, jamais d'un coup. Faux s'il n'y a rien à passer.
inline bool passer(Etat& e) { if (e.sortie >= 1.f) return false; e.passee = true; return true; }
// Recul de la caméra pendant la fin, en cm : un souffle en avant, puis 62 m en arrière
// le long de la corde (même courbe que sortieFinRecul de l'étude « sortie »).
inline float recul(float fin) {
    const float t = std::clamp((fin - .14f) / .72f, 0.f, 1.f), a = std::clamp(fin / .2f, 0.f, 1.f);
    return 6200.f * std::pow(t, 2.3f) - 16.f * std::sin(3.14159265f * a);
}
inline bool horsJeu(const Etat& e) { return e.sortie < 1.f || e.phase == Phase::Fin; } // ouverture ou fin : on regarde
inline bool finie(const Etat& e) { return e.phase == Phase::Fin && e.fin >= (e.matin ? kPanneauMatin : 1.f); } // le noir est là, ou le jour : le panneau

// Niveau installé en un point : référence pour le nuanceur (qui adoucit le bord).
inline float niveauAu(const Etat& e, float x, float y, float z) {
    float n = e.base;
    for (const auto& f : e.fronts) {
        if (f.rayon < 0) break;
        const float dx = x - f.x, dy = y - f.y, dz = z - f.z;
        if (dx * dx + dy * dy + dz * dz < f.rayon * f.rayon) n = f.vers;
    }
    return n;
}

// --- Ce que chaque trip change à jouer : une seule chose. ---
// Dub : le temps ralentit. Prisme : la vitre a des jumelles en miroir.
// Enfer : il fait noir, la boule est la seule lumière, et la Chose du fond
// avance quand la boule ne l'éclaire pas.
inline float facteurBoule(const Etat& e) {
    if (e.phase == Phase::Penombre) return .85f;
    if (e.phase != Phase::Montee) return 1.f;
    const float n = std::clamp(e.niveau, 0.f, 4.f);
    if (e.genre == Genre::Enfer) return .92f; // dans le noir, un peu de temps en plus
    return e.genre == Genre::Dub ? 1.f - .095f * n : 1.f + .02f * n; // Dub : 0,905 au cran 1, 0,62 au cran 4
}
inline int vitres(const Etat& e) { // vitres qui renvoient : symétriques par rapport au centre du couloir
    if (e.genre != Genre::Prisme || e.phase != Phase::Montee) return 1;
    return e.niveau >= 3.f ? 4 : 2;  // 2 : miroir gauche-droite ; 4 : et haut-bas
}

inline float chose(const Etat& e) { return std::clamp(e.presence, 0.f, 1.f); } // où elle est vraiment
inline float noir(const Etat& e) { // raté en Enfer : 1 pendant une demi-seconde, puis la lumière revient
    if (e.effroi < 0) return 0.f;
    const float a = std::clamp(e.effroi / .10f, 0.f, 1.f), b = std::clamp((e.effroi - .10f - kNoir) / .35f, 0.f, 1.f);
    return a * a * (3 - 2 * a) * (1 - b * b * (3 - 2 * b));
}

// --- Ce que l'image reçoit : 160 octets, alignés sur 16. ---
struct alignas(16) Uniformes {
    float genre, phase, base, niveau;
    float envol, retour, penombre, temps;
    float battement, confort, voyages, libre; // voyages : le lieu du trip, et celui qu'on quitte (uniformes)
    float vers[kFronts];
    float fronts[kFronts][4]; // xyz origine (cm, repère de la simulation), w rayon (négatif : libre)
    float sortie, fin, effroi, horloge;   // ouverture et fin 0..1 ; s depuis un raté en Enfer (négatif : rien) ; s depuis le départ
    float lanterne, chose, noir, chemin;  // Enfer : la boule éclaire (0..1, en fondu), place de la Chose, noir du raté ; cm déjà parcourus
};
inline Uniformes uniformes(const Etat& e, float battement, bool confort) {
    Uniformes u{};
    u.genre = float(int(e.genre)); u.phase = float(int(e.phase)); u.base = e.base; u.niveau = e.niveau;
    u.envol = e.envol; u.retour = e.retour; u.penombre = e.penombre; u.temps = e.temps;
    u.battement = battement; u.confort = confort ? 1.f : 0.f;
    u.voyages = float(e.variante + 4 * int(e.avant) + 16 * e.varianteAvant); // Trip.metal : tripVariante, tripAvant, tripVarianteAvant
    for (int i = 0; i < kFronts; ++i) {
        const auto& f = e.fronts[i];
        u.vers[i] = f.vers; u.fronts[i][0] = f.x; u.fronts[i][1] = f.y; u.fronts[i][2] = f.z; u.fronts[i][3] = f.rayon;
    }
    u.sortie = e.sortie; u.fin = e.phase == Phase::Fin ? e.fin : 0.f; u.effroi = e.effroi; u.horloge = e.horloge;
    u.lanterne = e.lueur; u.chose = chose(e); u.noir = noir(e); u.chemin = e.chemin;
    return u;
}
static_assert(sizeof(Uniformes) == 160);

} // namespace trip
