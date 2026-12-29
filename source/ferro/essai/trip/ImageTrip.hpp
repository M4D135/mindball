// Ce que l'image lit de trip::courant() et envoie aux nuanceurs à chaque image.
// Le jeu écrit l'état (Trip.hpp) ; ici on ne fait que le lire, sauf lirePose(),
// qui sert aux photos d'essai (--poses) et remplit l'état à la place du jeu.
#pragma once
#include "Trip.hpp"
#include "Souplesse.hpp"
#include "../semis/include/semis.h"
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
    const auto t = souplesse::ferro_plafonner(uint32_t(largeur),uint32_t(hauteur),pleine);
    return {t.largeur,t.hauteur};
}

// Le filtre de Composition.metal mesure ses distances en pixels du halo.
// Une même grille garde aux reflets leur largeur sur les deux moteurs.
constexpr unsigned long coteHalo(unsigned long scene) { return std::max(1ul, scene / 4); }

// En Enfer, une fois la nuit installée partout, le sol est noir et ne reflète plus rien : inutile de
// dessiner son miroir. Il revient dès qu'un raté lance un front vers un niveau plus bas que 1.
extern "C" bool trip_image_sol_noir(const trip::Etat& e, bool confort);
inline bool solNoir(const trip::Etat& e, bool confort) { return trip_image_sol_noir(e, confort); }

// Le trip est installé partout, plus rien du voyage astral à l'image.
// Chez lui, au début et au petit matin : des programmes à part (Ouverture.metal), et le couloir ne se voit pas.
// En Confort, on ne le voit que chez lui : puis un fondu au noir, et le couloir se lève (astralOuverture).
extern "C" bool trip_image_ouverture(const trip::Etat& e, bool confort);
inline bool ouverture(const trip::Etat& e, bool confort) { return trip_image_ouverture(e, confort); }
extern "C" bool trip_image_matin(const trip::Etat& e);
inline bool matin(const trip::Etat& e) { return trip_image_matin(e); }
extern "C" bool trip_image_couloir_cache(const trip::Etat& e, bool confort);
inline bool couloirCache(const trip::Etat& e, bool confort) { return trip_image_couloir_cache(e, confort); }
extern "C" bool trip_image_astral_couvert(const trip::Etat& e);
inline bool astralCouvert(const trip::Etat& e) { return trip_image_astral_couvert(e); }
// Ce que la passe des présences a à dessiner : le plus petit pipeline qui rend la même image (NuanceursTrip.hpp).
enum class Presences : int { Astral, AstralEtChair, Chair, ChairEtGouffre, AstralEtGouffre, Tout, Nombre };
extern "C" Presences trip_image_genre_presences(const trip::Etat& e, bool confort);
inline Presences genrePresences(const trip::Etat& e, bool confort) { return trip_image_genre_presences(e, confort); }
// Les présences (la chair, la Chose, les fantômes, le gouffre) sont dessinées à demi-définition. Seul le
// gouffre d'Enfer descend plus bas : 0,62 de cette demi-image de chaque côté quand la gueule, le
// gouffre et le couloir sont dessinés ensemble au début du sommet, 0,85 à la fin du vol, 0,72 quand il se
// perd dans l'aube. Toujours en rampe, jamais d'un coup ; aux niveaux 1 à 4, rien ne change.
extern "C" float trip_image_part_presences(const trip::Etat& e, bool confort);
inline float partPresences(const trip::Etat& e, bool confort) { return trip_image_part_presences(e, confort); }

// +nu retire l'effet astral. Seule la pose technique « sobre » rappelle
// l'ancien cockpit du Mac. L'horloge des poses reste fixe, même après l'aube.
struct VuePose { bool astral, sobre; };
inline std::optional<VuePose>& vuePose() { static std::optional<VuePose> v; return v; }
extern "C" bool trip_vue_pose(const VuePose&, bool, bool, bool);
inline bool astral(bool enPartie) { return trip_vue_pose(vuePose().value_or(VuePose{}),vuePose().has_value(),enPartie,false); }
inline bool cockpit(bool enPartie) { return trip_vue_pose(vuePose().value_or(VuePose{}),vuePose().has_value(),enPartie,true); }
inline void avancerMatin(float dt) {
    if (!vuePose()) trip::vivreMatin(trip::courant(), dt);
}
// La focale s'ouvre pendant que la fin l'aspire en arrière.
extern "C" float trip_image_ouverture_fin(const trip::Etat& e, bool confort);
inline float ouvertureFin(const trip::Etat& e, bool confort) { return trip_image_ouverture_fin(e, confort); }
// Ce que les deux passes plein écran (Voile.metal) ont à dessiner : rien pendant un trip
// installé, sauf en Enfer ; inutile alors de les lancer.
extern "C" bool trip_image_voile(const trip::Etat& e, bool astral);
inline bool voile(const trip::Etat& e, bool astral) { return trip_image_voile(e, astral); }

extern "C" bool trip_image_en_trip(const trip::Etat& e);
inline bool enTrip(const trip::Etat& e) { return trip_image_en_trip(e); }
// Un film écrit d'avance : l'ouverture, la fin (Garde.hpp). L'envol et l'atterrissage se jouent, et leurs lieux défilent vite : la garde y veille ;
// de même quand le couloir arrive, à la fin de l'ouverture : la vitre, la boule et les objets y traversent l'image.
extern "C" bool trip_image_film_pose(const trip::Etat& e);
inline bool film(const trip::Etat& e) { return trip_image_film_pose(e); }
extern "C" bool trip_image_actif(const trip::Etat& e);
inline bool actif(const trip::Etat& e) { return trip_image_actif(e); }
// Niveau le plus haut présent quelque part dans le couloir.
extern "C" float trip_image_sommet(const trip::Etat& e);
inline float sommet(const trip::Etat& e) { return trip_image_sommet(e); }
// Le relief demande les maillages fins ; le lieu demande le fond lointain (ainsi que la pose depuis un envol).
// Les Blue Mountains ont leur profondeur dans leurs couches de feuilles : leurs murs restent plats, et un maillage fin y coûterait 3 ms.
extern "C" bool trip_image_plat(const trip::Etat& e);
inline bool plat(const trip::Etat& e) { return trip_image_plat(e); }
extern "C" bool trip_image_relief(const trip::Etat& e);
inline bool relief(const trip::Etat& e) { return trip_image_relief(e); }
extern "C" bool trip_image_lieu(const trip::Etat& e);
inline bool lieu(const trip::Etat& e) { return trip_image_lieu(e); }
// Ce qui reste de la vitre, 0..1 : au sommet elle s'efface en 0,6 s, revient quand paraît le choix du vol
// pour attraper le trip suivant ; entière pendant la pose.
extern "C" float trip_image_reste_vitre(const trip::Etat& e);
inline float resteVitre(const trip::Etat& e) { return trip_image_reste_vitre(e); }
// Envol installé partout : il ne reste que l'autre monde, la boule et la vitre.
// Le couloir n'a plus à être dessiné (il rendrait partout la même couleur que le fond).
extern "C" bool trip_image_envol_plein(const trip::Etat& e, bool confort);
inline bool envolPlein(const trip::Etat& e, bool confort) { return trip_image_envol_plein(e, confort); }

// Le reflet doit disparaître sur les deux cartes dès que le sol n'est plus visible.
extern "C" bool trip_image_reflet_sol(const trip::Etat& e, bool confort);
inline bool refletSol(const trip::Etat& e, bool confort) { return trip_image_reflet_sol(e, confort); }

// Pulsation de la basse pour l'image. Prisme bat sur chaque temps ; Dub joue à
// demi-temps : deux temps de basse par mesure.
struct Battement { float pulsation = 0, mesure = 0; };
// Photos d'essai : valeur imposée, sinon l'horloge de la musique.
inline std::optional<Battement>& battementImpose() { static std::optional<Battement> b; return b; }
extern "C" void trip_image_battement(float, float, float, int, Battement&);
inline Battement battement(float temps, float mesure, float presence, trip::Genre g) {
    if (battementImpose()) return *battementImpose();
    Battement b{};
    trip_image_battement(temps, mesure, presence, int(g), b);
    return b;
}

extern "C" void trip_image_tampon(const trip::Etat&, const Battement&, bool, const float*, const float*, float, bool, float, Tampon&);
// pixel : taille d'un pixel en tangente de l'angle de vue (2 × demi-hauteur du
// couloir / (focale × hauteur de l'image en pixels)). Les nuanceurs des trips
// s'en servent pour adoucir leurs bords sans dérivées d'écran.
inline Tampon tampon(const trip::Etat& e, Battement b, bool confort, const float boule[4], const float vitre[4], float pixel,
                     bool astral = false, float format = 1.f) {
    Tampon t{};
    trip_image_tampon(e, b, confort, boule, vitre, pixel, astral, format, t);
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
//   dub:pose:0.4+dprisme   pose dans dub depuis l'envol de prisme (0 à 1)
// Suffixes : +confort, +b0.8 (battement imposé), +m0.3 (place dans le temps de
// basse), +t12 (secondes depuis la prise de l'objet), +h30 (secondes depuis le départ),
// +chose0.5 ou +c0.5 (place de la Chose), +z18000 (cm déjà parcourus : teinte des chakras),
// +dprisme (trip quitté : prisme, dub ou enfer), +vN (variante du genre), +wN (variante quittée),
// +nu (le trip posé sur le couloir nu du jeu, sans rien d'astral).
// Options : +g3@4@1 (rencontre, secondes, rang), +charmes0.5 (offre 0 et 5),
// +b (butin), +l14 (trouvaille), +k3 (plein cœur), +x0 (secret), +n3.5_2 (heure, souffles).
// L'ancien +c1.2 reste une offre de charmes au-delà de 1. Dans [0,1], +c règle la Chose.
// (vx, vy, vz) : centre de la vitre, dans le repère des fronts (y vers le bas).
// --poses uniquement. Plat sert de témoin sans la diffusion du décor.
enum class Panneau { Aucun, Verre, Opaque, Plat };
struct Pose {
    trip::Etat etat;
    bool confort = false, astral = true;
    Panneau panneau = Panneau::Aucun;
    ParametresPose parametres{};
    VuePose vue() const { return {astral, parametres.mode==PoseSobre}; }
};
static_assert(sizeof(ParametresPose) == 92);
static_assert(sizeof(Pose) == 368 && offsetof(Pose,parametres) == 276);
extern "C" bool trip_image_pose(const uint8_t*, size_t, float, float, float, Pose&);
inline bool lirePose(const std::string& texte, float vx, float vy, float vz, Pose& p) {
    p = {};
    battementImpose().reset();
    if (!trip_image_pose(reinterpret_cast<const uint8_t*>(texte.data()), texte.size(), vx, vy, vz, p)) return false;
    const auto& q = p.parametres;
    if (q.pulsation >= 0 || q.mesure >= 0)
        battementImpose() = Battement{std::max(q.pulsation, 0.f), std::max(q.mesure, 0.f)};
    return true;
}
} // namespace imagetrip
