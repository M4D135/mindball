// Ce que l'image lit de trip::courant() et envoie aux nuanceurs à chaque image.
// Le jeu écrit l'état (Trip.hpp) ; ici on ne fait que le lire, sauf lirePose(),
// qui sert aux photos d'essai (--poses) et remplit l'état à la place du jeu.
#pragma once
#include "Trip.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <optional>
#include <string>

namespace imagetrip {

// trip::Uniformes, puis ce que l'image ajoute. Même disposition que TripU
// dans Trip.metal. Tout y est dans le repère du couloir (x droite, y bas, z
// profondeur dans la section, cm).
struct alignas(16) Tampon {
    trip::Uniformes u;
    float boule[4]{};    // centre de la boule, rayon
    float vitre[4]{};    // centre de la vitre, demi-côté
    float reglages[4]{}; // x : 1 si le trip ou la pénombre agit sur l'image ; y : taille d'un pixel (tangente de l'angle de vue)
                         // z : 1 hors de son corps (l'essai) ; w : largeur / hauteur de l'image
    float tour[4]{0, 0, 0, -1};              // dernier demi-tour de la boule au loin, et secondes depuis (négatif : aucun)
    float cloison[2][4]{{0, 0, 0, -1}, {0, 0, 0, -1}}; // prochaines cloisons : centre de l'ouverture, z avant, forme (négatif : aucune)
    float baie[2][4]{};                      // demi-largeur, demi-hauteur de l'ouverture, épaisseur
    float feu[4]{1, 0, 0, 0};                // x : ce que la boule éclaire, 0..1 ; yzw : le bord de l'ouverture qui arrête le joueur, lueur chaude, lueur froide, passage de la boule (négatif : seconde cloison) ; puis, dans les passes plein écran, zw : taille de l'image des présences, en pixels
    float rideau[4]{0, 0, -1, 0};            // le voile du demi-tour : son plan, présence 0..1, secondes depuis le dernier choc (négatif : aucun), numéro du choc
    float choc[4]{};                         // où la boule l'a touché ; z : allure du joueur, 0..1 ; w : nombre d'obstacles dans « solides »
    float solides[12][2][4]{};               // obstacles proches : centre, demi-taille de leur boîte
    float rencontre[4]{};                    // x : nombre de boîtes dans « objets » ; y : 1 quand un gardien est là ; z : part du carnet déjà trouvée
    float objets[16][2][4]{};                // le gardien et ce qui flotte vers la vitre
    float loge[4]{};                         // intervalle libre, fondu et pivot en cm depuis la vitre
    float oeilChose[4]{}, axeChose[4]{};     // vue dans la tangente de la créature
};
static_assert(sizeof(Tampon) == 1296);

// La taille de l'image du jeu. En plein écran sur un écran Retina, 7,6 millions de pixels ne tiennent pas
// soixante images par seconde : le jeu est dessiné dans au plus 2,3 millions, au même rapport largeur sur
// hauteur, puis agrandi. Des nombres pairs, parce que plusieurs passes travaillent à demi-définition.
constexpr double kPixels = 2.3e6;
struct Taille { unsigned long width, height; };
inline Taille plafonner(unsigned long largeur, unsigned long hauteur, bool pleine) {
    const double k = std::sqrt(kPixels / std::max(1., double(largeur) * double(hauteur)));
    if (pleine || k >= 1.) return {largeur, hauteur};
    const auto pair = [k](unsigned long x) { return std::max(2ul, 2ul * (unsigned long)(double(x) * k * .5 + .5)); };
    return {pair(largeur), pair(hauteur)};
}

// Le filtre de Composition.metal mesure ses distances en pixels du halo.
// Une même grille garde aux reflets leur largeur sur les deux moteurs.
constexpr unsigned long coteHalo(unsigned long scene) { return std::max(1ul, scene / 4); }

// En Enfer, une fois la nuit installée partout, le sol est noir et ne reflète plus rien : inutile de
// dessiner son miroir. Il revient dès qu'un raté lance un front vers un niveau plus bas que 1.
inline bool solNoir(const trip::Etat& e, bool confort) {
    if ((confort && !e.variante) || e.genre != trip::Genre::Enfer || e.base < 1.f || e.lueur < .9995f) return false;
    if (confort && e.phase != trip::Phase::Montee) return false; // Confort : la messe et l'asile se défont à la fin de l'envol
    if (e.phase != trip::Phase::Montee && e.phase != trip::Phase::Envol) return false;
    for (const auto& f : e.fronts) if (f.rayon >= 0.f && f.vers < 1.f) return false;
    return true;
}

// Le trip est installé partout, plus rien du voyage astral à l'image.
// Chez lui, au début et au petit matin : des programmes à part (Ouverture.metal), et le couloir ne se voit pas.
// En Confort, on ne le voit que chez lui : puis un fondu au noir, et le couloir se lève (astralOuverture).
inline bool ouverture(const trip::Etat& e, bool confort) { return e.sortie < (confort ? trip::kChezLui : 1.f); }
inline bool matin(const trip::Etat& e) { return e.phase == trip::Phase::Fin && e.matin; }
inline bool couloirCache(const trip::Etat& e, bool confort) { return (ouverture(e, confort) && e.sortie < .50f) || (matin(e) && e.fin > .12f); }
inline bool astralCouvert(const trip::Etat& e) {
    return e.genre != trip::Genre::Aucun && e.base >= 1.f && e.penombre < .002f && e.sortie >= 1.f &&
           (e.phase == trip::Phase::Montee || e.phase == trip::Phase::Envol) &&
           std::none_of(e.fronts.begin(), e.fronts.end(), [](const auto& f) { return f.rayon >= 0 && f.vers < 1.f; });
}
// Ce que la passe des présences a à dessiner : le plus petit pipeline qui rend la même image (NuanceursTrip.hpp).
enum class Presences : int { Astral, AstralEtChair, Chair, ChairEtGouffre, AstralEtGouffre, Tout, Nombre };
inline Presences genrePresences(const trip::Etat& e, bool confort) {
    if (e.avant == trip::Genre::Enfer && e.genre != trip::Genre::Enfer)
        return confort || e.retour > .83f ? Presences::Astral : Presences::AstralEtGouffre;
    if (e.genre != trip::Genre::Enfer) return Presences::Astral;
    if (confort) return astralCouvert(e) ? Presences::Chair : Presences::AstralEtChair;
    if (e.phase == trip::Phase::Retour) // le gouffre a fini de s'effacer dans l'aube à 0,34
        return e.retour > .345f ? Presences::Astral : Presences::AstralEtGouffre;
    if (e.phase == trip::Phase::Envol) return e.envol > .161f ? Presences::AstralEtGouffre : astralCouvert(e) ? Presences::ChairEtGouffre : Presences::Tout;
    return astralCouvert(e) ? Presences::Chair : Presences::AstralEtChair;
}
// Les présences (la chair, la Chose, les fantômes, le gouffre) sont dessinées à demi-définition. Seul le
// gouffre d'Enfer descend plus bas : 0,62 de cette demi-image de chaque côté quand la gueule, le
// gouffre et le couloir sont dessinés ensemble au début du sommet, 0,85 à la fin du vol, 0,72 quand il se
// perd dans l'aube. Toujours en rampe, jamais d'un coup ; aux niveaux 1 à 4, rien ne change.
inline float partPresences(const trip::Etat& e, bool confort) {
    if (confort) return 1.f;
    const auto rampe = [](float a, float b, float x) { const float t = std::clamp((x - a) / (b - a), 0.f, 1.f); return t * t * (3 - 2 * t); };
    const auto entre = [](float a, float b, float k) { return a + (b - a) * k; };
    if (e.avant == trip::Genre::Enfer && e.genre != trip::Genre::Enfer)
        return entre(entre(.85f, .72f, rampe(0.f, .10f, e.retour)), 1.f, rampe(.74f, .83f, e.retour));
    if (e.genre != trip::Genre::Enfer) return 1.f;
    if (e.phase == trip::Phase::Envol)
        return entre(entre(entre(1.f, .62f, rampe(0.f, .018f, e.envol)), 1.f, rampe(.085f, .16f, e.envol)), .85f, rampe(.60f, .76f, e.envol));
    if (e.phase == trip::Phase::Retour) return entre(entre(.85f, .72f, rampe(0.f, .10f, e.retour)), 1.f, rampe(.36f, .46f, e.retour));
    return 1.f;
}

// Dans Trip, garder la vue sans cockpit, même entre deux prises. Les photos
// (--poses) peuvent l'ôter pour voir le couloir du jeu d'origine.
inline std::optional<bool>& astralImpose() { static std::optional<bool> a; return a; }
inline bool astral(bool enPartieTrip) { return astralImpose().value_or(enPartieTrip); }
// La focale s'ouvre pendant que la fin l'aspire en arrière.
inline float ouvertureFin(const trip::Etat& e, bool confort) {
    if (confort || e.phase != trip::Phase::Fin) return 1.f;
    const float u = std::clamp((e.fin - .14f) / .48f, 0.f, 1.f);
    return 1.f - .28f * u * u * u * (u * (u * 6 - 15) + 10);
}
// Ce que les deux passes plein écran (Voile.metal) ont à dessiner : rien pendant un trip
// installé, sauf en Enfer ; inutile alors de les lancer.
inline bool voile(const trip::Etat& e, bool astral) {
    // Couloir commun : ni corde ni silhouettes dans les ouvertures.
    // L'ouverture et la fin conservent leurs deux passes plein écran.
    if (e.genre == trip::Genre::Aucun && e.avant == trip::Genre::Aucun &&
        e.phase == trip::Phase::Sobre && e.sortie >= 1.f && e.penombre <= 0.f) return false;
    if (e.genre == trip::Genre::Enfer || e.avant == trip::Genre::Enfer) return true;
    return astral && !astralCouvert(e);
}

// Repère des fronts. Le jeu (essai/trip/PartieTrip.inl, atelier « jeu ») écrit
// l'origine de chaque front là où est la boule dans le couloir dessiné : x à
// droite, y VERS LE BAS (x = Ball.X × (demi-largeur − rayon), y = −Ball.Y ×
// (demi-hauteur − rayon)), z = profondeur de la vitre dans la section courante,
// décalée par lui à chaque changement de section. C'est déjà le repère du
// nuanceur : rien à convertir. Si un jour le jeu donnait y vers le haut (le
// repère normalisé de la simulation), mettre -1 ici, et nulle part ailleurs.
inline constexpr float kSigneY = 1.f;

inline bool enTrip(const trip::Etat& e) { return e.genre != trip::Genre::Aucun; }
// Un film écrit d'avance : l'ouverture, la fin (Garde.hpp). L'envol et l'atterrissage se jouent, et leurs lieux défilent vite : la garde y veille ;
// de même quand le couloir arrive, à la fin de l'ouverture : la vitre, la boule et les objets y traversent l'image.
inline bool film(const trip::Etat& e) { const bool arrive = e.sortie > .56f && e.sortie < 1.f; return (trip::horsJeu(e) && !arrive) || e.phase == trip::Phase::Retour; }
inline bool actif(const trip::Etat& e) {
    return enTrip(e) || e.penombre > .0005f || e.phase == trip::Phase::Penombre || e.phase == trip::Phase::Fin;
}
// Niveau le plus haut présent quelque part dans le couloir.
inline float sommet(const trip::Etat& e) {
    float n = std::max(e.base, e.niveau);
    for (const auto& f : e.fronts) if (f.rayon >= 0) n = std::max(n, f.vers);
    return n;
}
// Le relief demande les maillages fins ; le lieu demande le fond lointain (ainsi que la pose depuis un envol).
// Les Blue Mountains ont leur profondeur dans leurs couches de feuilles : leurs murs restent plats, et un maillage fin y coûterait 3 ms.
inline bool plat(const trip::Etat& e) { return e.genre == trip::Genre::Dub && e.variante == 1; }
inline bool relief(const trip::Etat& e) { return enTrip(e) && sommet(e) > 2.f && !plat(e); }
inline bool lieu(const trip::Etat& e) { return enTrip(e) && (sommet(e) > 3.f || e.avant != trip::Genre::Aucun); }
// Ce qui reste de la vitre, 0..1 : au sommet elle s'efface en 0,6 s, revient quand paraît le choix du vol
// pour attraper le trip suivant ; entière pendant la pose.
inline float resteVitre(const trip::Etat& e) {
    const auto lisse = [](float x) { x = std::clamp(x, 0.f, 1.f); return x * x * (3.f - 2.f * x); };
    if (e.phase == trip::Phase::Envol) { // elle s'efface, puis revient dès que paraît le choix du trip suivant
        const float s = e.envol * trip::dureeEnvol(e.genre), choix = s - trip::choixVol(e.genre, e.variante) * trip::dureeEnvol(e.genre);
        return std::max(1.f - lisse(s / .6f), lisse(choix / .4f));
    }
    if (e.phase == trip::Phase::Retour) return lisse((e.retour - .15f) / .40f);
    return 1.f;
}
// Envol installé partout : il ne reste que l'autre monde, la boule et la vitre.
// Le couloir n'a plus à être dessiné (il rendrait partout la même couleur que le fond).
inline bool envolPlein(const trip::Etat& e, bool confort) {
    if (!enTrip(e) || confort || e.phase != trip::Phase::Envol || e.base < trip::kSommet) return false;
    for (const auto& f : e.fronts) if (f.rayon >= 0 && f.vers < trip::kSommet) return false;
    return true;
}

// Le reflet doit disparaître sur les deux cartes dès que le sol n'est plus visible.
inline bool refletSol(const trip::Etat& e, bool confort) {
    return !envolPlein(e, confort) && !solNoir(e, confort);
}

// Pulsation de la basse pour l'image. Prisme bat sur chaque temps ; Dub joue à
// demi-temps : deux temps de basse par mesure.
struct Battement { float pulsation = 0, mesure = 0; };
// Photos d'essai : valeur imposée, sinon l'horloge de la musique.
inline std::optional<Battement>& battementImpose() { static std::optional<Battement> b; return b; }
inline Battement battement(float phaseTemps, float phaseMesure, float presence, trip::Genre g) {
    if (battementImpose()) return *battementImpose();
    float phase = g == trip::Genre::Dub ? phaseMesure * 2.f : phaseTemps;
    phase -= std::floor(phase);
    const float p = std::clamp(presence, 0.f, 1.f);
    return {p * std::exp(-4.5f * phase), p > .01f ? phase : 0.f};
}

// pixel : taille d'un pixel en tangente de l'angle de vue (2 × demi-hauteur du
// couloir / (focale × hauteur de l'image en pixels)). Les nuanceurs des trips
// s'en servent pour adoucir leurs bords sans dérivées d'écran.
inline Tampon tampon(const trip::Etat& e, Battement b, bool confort, const float boule[4], const float vitre[4], float pixel,
                     bool astral = false, float format = 1.f) {
    Tampon t{};
    t.u = trip::uniformes(e, confort ? 0.f : b.pulsation, confort);
    t.u.libre = confort ? 0.f : b.mesure;
    for (auto& f : t.u.fronts) f[1] *= kSigneY;
    for (int i = 0; i < 4; ++i) { t.boule[i] = boule[i]; t.vitre[i] = vitre[i]; }
    t.feu[0] = e.feu * e.feu * (3 - 2 * e.feu);
    if (confort && !ouverture(e, true)) t.u.horloge = 20.f; // Confort : rien ne bouge, sauf chez lui, au départ
    t.reglages[0] = astral || actif(e) ? 1.f : 0.f;
    t.reglages[1] = pixel;
    t.reglages[2] = astral ? 1.f : 0.f;
    t.reglages[3] = format;
    t.baie[0][3] = resteVitre(e);
    return t;
}

// --- Photos d'essai : un état forcé écrit en clair. ---
//   sobre                  le couloir du jeu
//   penombre[:0.6]         la pénombre (1 par défaut)
//   prisme:3               niveau 3 installé partout
//   dub:2>3@0.6            niveau 2 partout, une onde vers 3 partie de la vitre il y a 0,6 s
//   enfer:3, enfer:2>3@0.6 pareil en Enfer ; enfer:rate:0.7 : 0,7 s après un raté au niveau 3
//   astral                 le couloir astral, niveau 0 (« sobre » est le couloir nu du jeu)
//   sortie:0.5             l'ouverture, de 0 (dans son corps) à 1 (dans le couloir)
//   fin:0.5                la fin, de 0 à 1 (noir)
//   matin:0.5              la nuit gagnée : chez lui au petit jour ; +s0 à +s4 : sa chambre, la forêt, la plage, les bougies, la salle de bains
//   prisme:envol:0.4       envol à 40 % ; dub:retour:0.5 : atterrissage à moitié
//   dub:pose:0.4+dPrisme   pose dans dub depuis l'envol de prisme (0 à 1)
// Suffixes : +confort, +b0.8 (battement imposé), +m0.3 (place dans le temps de
// basse), +t12 (secondes depuis la prise de l'objet), +h30 (secondes depuis le départ),
// +c0.5 (place de la Chose), +z18000 (cm déjà parcourus : teinte des chakras),
// +dP (trip quitté : prisme, dub ou enfer), +vN (variante du genre), +wN (variante quittée),
// +nu (le trip posé sur le couloir nu du jeu, sans rien d'astral).
// (vx, vy, vz) : centre de la vitre, dans le repère des fronts (y vers le bas).
// --poses uniquement. Plat sert de témoin sans la diffusion du décor.
enum class Panneau { Aucun, Verre, Opaque, Plat };
struct Pose {
    trip::Etat etat;
    bool confort = false, astral = true;
    Panneau panneau = Panneau::Aucun;
};
inline bool lirePose(std::string texte, float vx, float vy, float vz, Pose& p) {
    p = {};
    battementImpose().reset();
    Battement bat{};
    bool impose = false;
    float temps = 20.f, horloge = 20.f, chemin = 0.f, chose = -1.f;
    int variante = 0, varianteAvant = 0;
    trip::Genre avant = trip::Genre::Aucun;
    const auto lireGenre = [](const std::string& nom) {
        return nom == "prisme" ? trip::Genre::Prisme : nom == "dub" ? trip::Genre::Dub :
            nom == "enfer" ? trip::Genre::Enfer : trip::Genre::Aucun;
    };
    for (auto plus = texte.rfind('+'); plus != std::string::npos; plus = texte.rfind('+')) {
        const auto s = texte.substr(plus + 1);
        texte.erase(plus);
        if (s == "pause") p.panneau = Panneau::Verre;
        else if (s == "opaque") p.panneau = Panneau::Opaque;
        else if (s == "plat") p.panneau = Panneau::Plat;
        else if (s == "confort") p.confort = true;
        else if (s.size() > 1 && s[0] == 'b') { bat.pulsation = std::strtof(s.c_str() + 1, nullptr); impose = true; }
        else if (s.size() > 1 && s[0] == 'm') { bat.mesure = std::strtof(s.c_str() + 1, nullptr); impose = true; }
        else if (s == "nu") p.astral = false;
        else if (s.size() > 1 && s[0] == 'h') horloge = std::strtof(s.c_str() + 1, nullptr);
        else if (s.size() > 1 && s[0] == 'z') chemin = std::strtof(s.c_str() + 1, nullptr);
        else if (s.size() > 1 && s[0] == 'c') chose = std::strtof(s.c_str() + 1, nullptr);
        else if (s.size() > 1 && s[0] == 't') temps = std::strtof(s.c_str() + 1, nullptr);
        else if (s.size() > 1 && s[0] == 'v') variante = std::clamp(std::atoi(s.c_str() + 1), 0, 3);
        else if (s.size() > 1 && s[0] == 'q') p.etat.delire = std::clamp(std::atoi(s.c_str() + 1), 0, trip::kDelires - 1); // le délire
        else if (s.size() > 1 && s[0] == 's') p.etat.scene = std::clamp(std::atoi(s.c_str() + 1), 0, trip::kScenes - 1); // où il est vraiment
        else if (s.size() > 1 && s[0] == 'w') varianteAvant = std::clamp(std::atoi(s.c_str() + 1), 0, 3);
        else if (s.size() > 1 && s[0] == 'd') {
            avant = lireGenre(s.substr(1));
            if (avant == trip::Genre::Aucun) return false;
        }
        else return false;
    }
    if (impose) battementImpose() = bat;
    auto& e = p.etat;
    e.horloge = horloge; e.chemin = chemin;
    if (texte == "sobre") { p.astral = false; return true; }
    if (texte == "astral") return true;
    if (texte.rfind("sortie:", 0) == 0) {
        e.sortie = std::clamp(std::strtof(texte.c_str() + 7, nullptr), 0.f, 1.f);
        e.horloge = trip::film(e.sortie);
        return true;
    }
    if (texte.rfind("matin:", 0) == 0) { // la nuit gagnée, de 0 à 1
        e.phase = trip::Phase::Fin; e.matin = true;
        e.fin = std::clamp(std::strtof(texte.c_str() + 6, nullptr), 0.f, 1.f);
        e.horloge = horloge + e.fin * trip::kMatin;
        return true;
    }
    if (texte.rfind("fin:", 0) == 0) {
        e.phase = trip::Phase::Fin; e.penombre = 1;
        e.fin = std::clamp(std::strtof(texte.c_str() + 4, nullptr), 0.f, 1.f);
        e.horloge = horloge + e.fin * trip::kFin;
        return true;
    }
    if (texte.rfind("penombre", 0) == 0) {
        e.phase = trip::Phase::Penombre;
        e.penombre = texte.size() > 9 ? std::strtof(texte.c_str() + 9, nullptr) : 1.f;
        return true;
    }
    const auto deux = texte.find(':');
    if (deux == std::string::npos) return false;
    const auto genre = texte.substr(0, deux), reste = texte.substr(deux + 1);
    e.genre = lireGenre(genre);
    if (e.genre == trip::Genre::Aucun || reste.empty()) return false;
    e.variante = variante;
    e.phase = trip::Phase::Montee;
    e.temps = temps;
    e.lueur = e.nuit = e.genre == trip::Genre::Enfer ? 1.f : 0.f;
    const auto onde = [&](float de, float vers, float depuis) {
        e.base = de; e.palier = std::floor(vers); e.monte = vers - e.palier; e.niveau = vers;
        const float rayon = trip::kVitesseOnde * depuis;
        if (rayon > trip::kPortee) e.base = vers;
        else e.fronts[0] = {vx, vy, vz, rayon, vers};
        e.presence = chose >= 0 ? chose : trip::choseVisee(e);
    };
    if (reste.rfind("pose:", 0) == 0) {
        if (avant == trip::Genre::Aucun) return false;
        e.phase = trip::Phase::Montee;
        e.avant = avant; e.varianteAvant = varianteAvant;
        e.base = e.palier = e.niveau = trip::kNiveauPose; e.monte = 0;
        e.retour = std::clamp(std::strtof(reste.c_str() + 5, nullptr), 0.f, 1.f);
        e.envol = .66f;
        const float age = e.retour * trip::dureePose(e.avant);
        e.lueur = e.genre == trip::Genre::Enfer ? std::clamp(age / .5f, 0.f, 1.f) : 0.f;
        e.nuit = e.genre == trip::Genre::Enfer ? std::clamp(age / .5f, 0.f, 1.f)
               : e.avant == trip::Genre::Enfer ? std::clamp(1.f - age / .9f, 0.f, 1.f) : 0.f;
        e.temps = temps;
        e.presence = chose >= 0 ? chose : 0.f;
        return true;
    }
    if (reste.rfind("rate:", 0) == 0 && e.genre == trip::Genre::Enfer) {
        // Le vrai enchaînement de la règle : niveau 3 installé, un raté, puis le temps demandé.
        e.base = e.palier = e.niveau = 3; e.monte = 0; e.presence = trip::choseVisee(e); e.renvois = 4;
        trip::rate(e, vx, vy, vz);
        for (float r = std::strtof(reste.c_str() + 5, nullptr); r > 0; r -= 1.f / 120) trip::pas(e, 1.f / 120);
        return true;
    }
    if (reste.rfind("envol:", 0) == 0) {
        e.phase = trip::Phase::Envol;
        e.lueur = 0;
        e.envol = std::clamp(std::strtof(reste.c_str() + 6, nullptr), 0.f, 1.f);
        onde(4.5f, 5.f, e.envol * trip::dureeEnvol(e.genre)); // l'onde du dernier renvoi ouvre le couloir
        e.temps = temps + e.envol * trip::dureeEnvol(e.genre);
        return true;
    }
    if (reste.rfind("retour:", 0) == 0) {
        e.phase = trip::Phase::Retour;
        e.lueur = e.nuit = 0;
        e.envol = 1; e.base = e.palier = e.niveau = 5; e.monte = 0; e.presence = trip::choseVisee(e);
        e.retour = std::clamp(std::strtof(reste.c_str() + 7, nullptr), 0.f, 1.f);
        e.temps = temps + trip::dureeEnvol(e.genre) + e.retour * trip::kRetour;
        return true;
    }
    char* fin = nullptr;
    const float a = std::strtof(reste.c_str(), &fin);
    if (fin == reste.c_str()) return false;
    if (*fin == '>') {
        char* suite = nullptr;
        const float b = std::strtof(fin + 1, &suite);
        const float depuis = *suite == '@' ? std::strtof(suite + 1, nullptr) : .5f;
        onde(a, b, depuis);
        if (b <= 0) e.phase = trip::Phase::Sobre; // un raté tout en bas : le trip se défait
    } else {
        e.base = e.niveau = a; e.palier = std::floor(a); e.monte = a - e.palier;
        e.presence = chose >= 0 ? chose : trip::choseVisee(e);
    }
    if (e.niveau <= 0 && e.base <= 0 && e.fronts[0].rayon < 0) { e = {}; e.horloge = horloge; e.chemin = chemin; }
    return true;
}

} // namespace imagetrip
