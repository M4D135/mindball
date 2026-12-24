// Règle commune de l'essai « Ricochey Trip ».
// Un objet pris ouvre un trip. Chaque vrai renvoi le fait monter d'un demi-cran
// et lance une onde depuis le point touché sur la vitre ; chaque raté le défait
// d'autant. Au sommet : l'envol, où l'on ne peut rien perdre.
// Aucune dépendance au moteur : se teste seul (tests/Trip.cpp).
#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace trip {

enum class Genre : int { Aucun = 0, Prisme = 1, Dub = 2, Enfer = 3 }; // Enfer : le bad trip
enum class Phase : int { Sobre = 0, Montee = 1, Envol = 2, Retour = 3, Penombre = 4, Fin = 5 };

inline constexpr float kPas = .5f;            // ce que vaut un renvoi, ou un raté
inline constexpr float kSommet = 5.f;         // niveau qui déclenche l'envol
inline constexpr float kVitesseOnde = 3500.f; // cm/s : toujours devant la boule
inline constexpr float kPortee = 9000.f;      // cm : au-delà, le front est rangé
inline constexpr float kRepos = .75f;         // s au moins entre deux montées
inline constexpr float kRetour = 3.f;         // s d'atterrissage après l'envol
inline constexpr int kFronts = 4;

// Hors de son corps : l'ouverture, la fin, et le raté en Enfer.
inline constexpr float kSortie = 4.f;         // s : il sort de son corps, au premier départ
// Quand on recommence : le même film, à la même allure, sans son début dans le noir. L'accélérer, même un peu, faisait passer
// trop de clair et de sombre au même endroit en une seconde : plus de trois éclairs (outils/eclairs.sh).
inline constexpr float kDepartCourt = .30f;   // où il commence, 0..1 : la lumière monte, il va crier
inline constexpr float kSortieCourte = (1.f - kDepartCourt) * kSortie; // s : 2,8
inline constexpr float kAirOuvre = .53f;      // 0..1 : le couloir paraît, l'air s'ouvre (son::tripOuverture)
inline constexpr float kSortiePassee = .45f;  // s : ce qui reste quand un clic la passe
inline constexpr float kFin = 2.f;            // s : aspiré en arrière jusqu'au noir, puis le panneau
inline constexpr float kChoc = .86f;          // part de la fin où il retombe dans son corps (coup sourd)
inline constexpr float kNoir = .5f;           // s : raté en Enfer, noir complet
inline constexpr float kEffroi = 2.4f;        // s : le noir, la Chose contre la vitre, puis elle a reculé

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
    float niveau = 0;   // niveau visé : 0 sobre, 1 couleur, 2 matière, 3 forme, 4 lieu, 5 envol
    float base = 0;     // niveau déjà installé partout, devant tous les fronts
    float envol = 0, retour = 0; // progressions 0..1
    float penombre = 0; // 0..1, lissée sur une seconde environ
    float temps = 0;    // s depuis la prise de l'objet
    float depuisPas = 1e9f;
    float sortie = 1;      // ouverture : 0 dans son corps, 1 dans le couloir
    bool courte = false;   // on recommence : elle part de kDepartCourt
    bool passee = false;   // un clic l'abrège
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
    std::array<Front, kFronts> fronts{}; // du plus ancien au plus récent, places libres à la fin
};

// L'état unique de la partie : le jeu l'écrit, l'image et le son le lisent.
inline Etat& courant() { static Etat e; return e; }

namespace detail {
inline void ranger(Etat& e) { // le front le plus ancien a tout dépassé
    e.base = e.fronts[0].vers;
    for (int i = 1; i < kFronts; ++i) e.fronts[i - 1] = e.fronts[i];
    e.fronts[kFronts - 1] = {};
}
inline void emettre(Etat& e, float x, float y, float z, float vers) {
    if (e.fronts[kFronts - 1].rayon >= 0) ranger(e);
    for (auto& f : e.fronts) if (f.rayon < 0) { f = {x, y, z, 0.f, vers}; return; }
}
inline bool calme(const Etat& e) { return e.niveau == 0 && e.base == 0 && e.fronts[0].rayon < 0; }
}

// Objet attrapé au point (x,y,z) de la vitre. Rend faux s'il ne peut pas être pris.
inline bool prendre(Etat& e, Genre g, float x, float y, float z) {
    if (g == Genre::Aucun || e.phase == Phase::Envol || e.phase == Phase::Retour || e.phase == Phase::Fin) return false;
    if (e.genre != Genre::Aucun && e.genre != g && !detail::calme(e)) return false; // mélange : hors de cet essai
    const bool neuf = e.phase != Phase::Montee;
    e.genre = g; e.phase = Phase::Montee; e.depuisPas = 0;
    if (neuf) e.temps = 0;
    e.niveau = neuf ? 1.f : std::min(kSommet - kPas, e.niveau + 1.f);
    detail::emettre(e, x, y, z, e.niveau);
    return true;
}

// Vrai renvoi sur la vitre (jamais le service ni la colle). Rend vrai si le monde change.
inline bool renvoi(Etat& e, float x, float y, float z) {
    ++e.renvois;
    if (e.phase == Phase::Penombre) { e.phase = Phase::Sobre; return true; }
    if (e.phase != Phase::Montee || e.depuisPas < kRepos) return false;
    e.depuisPas = 0;
    e.niveau = std::min(kSommet, e.niveau + kPas);
    detail::emettre(e, x, y, z, e.niveau);
    if (e.niveau >= kSommet) { e.phase = Phase::Envol; e.envol = 0; }
    return true;
}

// Boule manquée, au point où elle a traversé le plan de la vitre.
inline void rate(Etat& e, float x, float y, float z) {
    ++e.rates;
    switch (e.phase) {
        case Phase::Montee:
            if (e.genre == Genre::Enfer) e.effroi = 0;
            e.niveau -= kPas; e.depuisPas = 0;
            if (e.niveau < 1.f) { e.niveau = 0; e.phase = Phase::Sobre; }
            detail::emettre(e, x, y, z, e.niveau);
            break;
        case Phase::Sobre: e.phase = Phase::Penombre; break;
        case Phase::Penombre: e.phase = Phase::Fin; e.fin = 0; break;
        default: break; // envol, retour : rien à perdre
    }
}

// La Chose du fond d'Enfer : la place que le niveau lui donne.
inline float choseVisee(const Etat& e) { // 0 : tout au fond, invisible ; 1 : contre la vitre
    if (e.genre != Genre::Enfer) return 0.f;
    if (e.phase == Phase::Envol || e.phase == Phase::Retour) return 1.f;
    return e.phase == Phase::Montee ? std::clamp((e.niveau - 1.f) / 4.f, 0.f, 1.f) : 0.f;
}
namespace detail {
// Elle n'avance que quand la boule ne l'éclaire pas. Après un raté elle est
// contre la vitre dans le noir, y reste un instant quand la lumière revient, puis recule.
inline void bougerChose(Etat& e, float dt) {
    float vers = choseVisee(e), vite = .45f;
    if (e.effroi >= 0) {
        e.effroi += dt;
        if (e.effroi < kNoir + .45f) { vers = 1.f; vite = 12.f; } else vite = 1.1f;
        if (e.effroi > kEffroi) e.effroi = -1;
    } else if (vers > e.presence && e.eclairee) return;
    e.presence += std::clamp(vers - e.presence, -(e.effroi >= 0 ? 1.1f : .9f) * dt, vite * dt);
}
}

inline bool lanterne(const Etat& e) { // la boule est la seule lumière du couloir
    return e.genre == Genre::Enfer && e.phase == Phase::Montee;
}

inline void pas(Etat& e, float dt) {
    e.horloge += dt;
    if (e.sortie < 1.f) { // il n'est pas encore là : rien d'autre ne bouge
        e.sortie = std::min(1.f, e.sortie + dt / (e.passee ? kSortiePassee : kSortie));
        return;
    }
    e.temps += dt; e.depuisPas += dt;
    for (auto& f : e.fronts) if (f.rayon >= 0) f.rayon += kVitesseOnde * dt;
    while (e.fronts[0].rayon > kPortee) detail::ranger(e);
    const float sombre = e.phase == Phase::Penombre || e.phase == Phase::Fin ? 1.f : 0.f;
    e.penombre += (sombre - e.penombre) * (1.f - std::exp(-dt / .35f));
    detail::bougerChose(e, dt);
    e.lueur += std::clamp((lanterne(e) ? 1.f : 0.f) - e.lueur, -dt / .8f, dt / .5f);
    e.feu = e.boule ? std::min(1.f, e.feu + dt / .7f) : 0.f;
    e.nuit += std::clamp((e.genre == Genre::Enfer && (e.phase == Phase::Montee || e.phase == Phase::Envol) ? 1.f : 0.f) - e.nuit, -dt / .9f, dt / .5f);
    if (e.phase == Phase::Fin) e.fin = std::min(1.f, e.fin + dt / kFin);
    if (e.phase == Phase::Envol) {
        e.envol += dt / dureeEnvol(e.genre);
        if (e.envol >= 1.f) { e.envol = 1.f; e.retour = 0; e.phase = Phase::Retour; }
    } else if (e.phase == Phase::Retour) {
        e.retour += dt / kRetour;
        if (e.retour >= 1.f) {
            Etat n; // le couloir est sobre ; seuls les comptes, l'horloge et le chemin continuent
            n.voyages = e.voyages + 1; n.renvois = e.renvois; n.rates = e.rates; n.penombre = e.penombre;
            n.horloge = e.horloge; n.chemin = e.chemin; n.sortie = 1;
            e = n;
        }
    }
    if (e.phase != Phase::Montee && e.phase != Phase::Envol && e.phase != Phase::Retour && detail::calme(e)) e.genre = Genre::Aucun;
}

inline void recommencer(Etat& e) { e = {}; } // directement dans le couloir (essais, photos)
// Départ d'une partie : par la sortie du corps, plus courte quand on recommence.
inline float depart(const Etat& e) { return e.courte ? kDepartCourt : 0.f; }
inline void poser(Etat& e, bool courte) { e.courte = courte; e.sortie = depart(e); e.horloge = e.sortie * kSortie; } // l'horloge aussi : c'est le même film
inline void partir(Etat& e, bool encore) { e = {}; poser(e, encore); }
// La durée à donner au son, qui ouvre l'air à kAirOuvre de ce qu'on lui dit : au moment où le couloir paraît à l'image.
inline float dureeSon(const Etat& e) { return e.sortie >= 1.f ? 0.f : (kAirOuvre - depart(e)) * kSortie / kAirOuvre; }
// Un clic passe l'ouverture : ce qui reste défile vite, jamais d'un coup. Faux s'il n'y a rien à passer.
inline bool passer(Etat& e) { if (e.sortie >= 1.f) return false; e.passee = true; return true; }
// Recul de la caméra pendant la fin, en cm : un souffle en avant, puis 62 m en arrière
// le long de la corde (même courbe que sortieFinRecul de l'étude « sortie »).
inline float recul(float fin) {
    const float t = std::clamp((fin - .14f) / .72f, 0.f, 1.f), a = std::clamp(fin / .2f, 0.f, 1.f);
    return 6200.f * std::pow(t, 2.3f) - 16.f * std::sin(3.14159265f * a);
}
inline bool horsJeu(const Etat& e) { return e.sortie < 1.f || e.phase == Phase::Fin; } // ouverture ou fin : on regarde
inline bool finie(const Etat& e) { return e.phase == Phase::Fin && e.fin >= 1.f; }     // le noir est là : le panneau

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
    float battement, confort, voyages, libre;
    float vers[kFronts];
    float fronts[kFronts][4]; // xyz origine (cm, repère de la simulation), w rayon (négatif : libre)
    float sortie, fin, effroi, horloge;   // ouverture et fin 0..1 ; s depuis un raté en Enfer (négatif : rien) ; s depuis le départ
    float lanterne, chose, noir, chemin;  // Enfer : la boule éclaire (0..1, en fondu), place de la Chose, noir du raté ; cm déjà parcourus
};
inline Uniformes uniformes(const Etat& e, float battement, bool confort) {
    Uniformes u{};
    u.genre = float(int(e.genre)); u.phase = float(int(e.phase)); u.base = e.base; u.niveau = e.niveau;
    u.envol = e.envol; u.retour = e.retour; u.penombre = e.penombre; u.temps = e.temps;
    u.battement = battement; u.confort = confort ? 1.f : 0.f; u.voyages = float(e.voyages);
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
