// Pilote « main humaine » : un robot qui joue comme une personne, pour régler
// la difficulté de Trip. Bibliothèque standard seulement.
//
// AUCUN HUMAIN N'A ÉTÉ MESURÉ. Les valeurs viennent de la note
// « trips-main-humaine.md » (études lues, puis réglages supposés). Le pilote
// sert à classer des réglages, pas à promettre un pourcentage.
//
// Ce qu'il fait, à chaque pas de 1/120 s :
//   - il voit la boule en retard (retard de l'appareil et de l'écran) ;
//   - il met un temps de réaction, tiré au sort, avant de bouger ;
//   - il prévoit où la boule arrivera, avec une erreur de lecture ; le débutant
//     oublie les rebonds sur les parois et se fait surprendre ;
//   - sa main part de là où elle est, par gestes successifs ; un geste pressé
//     est imprécis (loi de Fitts, à l'envers), un geste posé est précis ;
//   - il vise un peu à côté du centre, hésite parfois, et rate parfois une
//     boule par inattention.
// Il ne lit jamais l'avenir du moteur : seulement ce qu'un joueur voit.
// Même graine, même partie.
//
// COMMENT LE BRANCHER (dans le jeu, ou dans un banc) :
//
//   #include "essai/trip/humain/PiloteHumain.hpp"
//   humain::Pilote pilote(humain::profil(humain::Niveau::Debutant,
//                                         humain::Commande::Souris), graine);
//   // à chaque pas fixe, avant StepFixed ; s = Simulation.GetState(),
//   // W,H = demi-monde, r = 40 (rayon de la boule), d = demi-côté de la vitre
//   humain::Vue v;
//   v.bouleX = s.Ball.X * (W - r);            v.bouleY = s.Ball.Y * (H - r);
//   v.profondeur = s.BallDepth;
//   const float k = .52f + s.Speed * .00022f; // échelle de côté du moteur
//   v.vitesseX = s.BallVelocity.X * (W - r) * k;
//   v.vitesseY = s.BallVelocity.Y * (H - r) * k;
//   v.vitesseProfondeur = s.BallDepthVelocity - s.Speed;
//   v.vitreX = s.Paddle.X * (W - d);          v.vitreY = s.Paddle.Y * (H - d);
//   v.murX = .92f * (W - r);                  v.murY = .78f * (H - r);
//   v.courseX = W - d;                        v.courseY = H - d;
//   v.portee = d + r;
//   v.collee = s.bBallStuck;                  v.enJeu = pas d'envol en cours;
//   const humain::Geste g = pilote.pas(v);
//   entree.bPaddleAbsolute = true;
//   entree.PaddleX = g.x / v.courseX;         entree.PaddleY = g.y / v.courseY;
//   entree.bLaunch = g.lancer;
//
// Repère : centimètres, centre du couloir en (0,0), x vers la droite, y vers
// le haut (celui de la simulation). Le pilote rend la place de la vitre, quelle
// que soit la commande : pour le stick « vitesse », il fait lui-même l'intégration.
#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cmath>
#include <cstdint>

namespace humain {

inline constexpr float kPas = 1.f / 120.f;

enum class Niveau : int { Debutant = 0, Habitue = 1 };
enum class Commande : int { Souris = 0, Pouce = 1, StickPosition = 2, StickVitesse = 3 };

inline const char* nom(Niveau n) { return n == Niveau::Debutant ? "débutant" : "habitué"; }
inline const char* nom(Commande c) {
    switch (c) {
        case Commande::Souris: return "souris";
        case Commande::Pouce: return "pouce";
        case Commande::StickPosition: return "stick position";
        default: return "stick vitesse";
    }
}

// Tout est en secondes et en centimètres du couloir.
struct Profil {
    Niveau niveau = Niveau::Debutant;
    Commande commande = Commande::Souris;
    // --- la tête ---
    float reaction = .40f, reactionEcart = .08f; // avant le premier geste
    float lectureBiais = .30f, lectureEcart = .30f; // part du trajet de côté restant mal lue (sous-estimée si > 0)
    bool compteMurs = false;   // prévoit les rebonds sur les parois
    bool anticipe = false;     // se replace dès que la boule repart, sans attendre qu'elle revienne
    float surprise = .6f;      // rebond non prévu : la visée gèle pendant surprise × réaction
    float visee = .35f;        // vise jusqu'à cette part de la portée, à côté du centre
    float inattention = .02f;  // part des boules qu'il ne suit pas du tout
    float hesitation = .12f;   // part des boules où il tarde
    float hesitationMin = .10f, hesitationMax = .35f;
    float reprise = 1.2f, repriseEcart = .4f; // avant de relancer une boule collée
    // --- la main ---
    float debit = 3.f;         // bit/s (Fitts) : vitesse et précision ensemble
    float precision = 8.f;     // cm : écart-type d'un geste posé
    float vitesseMain = 6000.f; // cm/s au plus
    float demiCourses = 0.f;   // stick « vitesse » : demi-courses par seconde au plus (0 = sans objet)
    float retard = .04f;       // appareil et écran
    float correction = .116f;  // temps pour corriger un geste en cours
    float gesteMin = .158f;    // geste le plus court
};

extern "C" void ferro_humain_profil(int,int,Profil&);
inline Profil profil(Niveau n,Commande c){
    Profil p;
    ferro_humain_profil(int(n),int(c),p);
    return p;
}

struct Vue {
    float bouleX = 0, bouleY = 0;     // centre de la boule
    float profondeur = 0;             // distance devant la vitre
    float vitesseX = 0, vitesseY = 0; // cm/s, de côté
    float vitesseProfondeur = 0;      // cm/s ; négative : elle revient
    float vitreX = 0, vitreY = 0;     // centre de la vitre
    float murX = 333, murY = 172;     // le centre de la boule rebondit à ±murX, ±murY
    float courseX = 297, courseY = 155; // le centre de la vitre va de −course à +course
    float portee = 145;               // demi-côté de la vitre + rayon de la boule
    bool collee = false;              // boule tenue sur la vitre : elle attend le lancer
    bool enJeu = true;                // faux pendant l'envol : rien à rattraper
};

struct Geste {
    float x = 0, y = 0;  // place de la vitre, cm
    bool lancer = false; // clic, ou doigt levé
};

class Pilote;
extern "C" {
    void ferro_humain_defaut(Pilote&);
    void ferro_humain_reprendre(Pilote&,const Profil&,std::uint64_t);
    void ferro_humain_pas(Pilote&,const Vue&,Geste&);
    bool ferro_humain_suit(const Pilote&);
}
// L'état appartient à chaque joueur, y compris les copies des poses.
class alignas(8) Pilote {
    std::byte etat[2296];
public:
    Pilote(){ferro_humain_defaut(*this);}
    Pilote(const Profil& p,std::uint64_t graine){reprendre(p,graine);}
    void reprendre(const Profil& p,std::uint64_t graine){ferro_humain_reprendre(*this,p,graine);}
    Geste pas(const Vue& v){Geste g;ferro_humain_pas(*this,v,g);return g;}
    bool suit() const{return ferro_humain_suit(*this);}
};
static_assert(sizeof(Profil)==88 && sizeof(Vue)==56 && sizeof(Geste)==12 && sizeof(Pilote)==2296);
static_assert(offsetof(Profil, surprise)==28 && offsetof(Vue, collee)==52 && offsetof(Geste,lancer)==8);
} // namespace humain
