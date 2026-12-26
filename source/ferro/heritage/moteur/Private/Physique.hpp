#pragma once
#include "RicocheySimulation.h"
#include "RicocheyOriginalArtSpec.h"
#include <cstddef>
#include <type_traits>

// Même disposition que physique.rs et frappe.rs. Les coordonnées restent en double,
// la profondeur, les vitesses de progression et les lois de Trip en simple.
namespace physique {
struct Pas {
    FVector2D monde;
    double depuisRenvoi;
    float dt, vitesse, rythme;
    bool actif, seule;
};

struct Choc {
    FVector2D monde;
    double distance;
    float plafond, allure;
    int32 rebonds, renvois;
    bool actif, fond;
};

static_assert(std::is_standard_layout_v<FVector2D> && std::is_trivially_copyable_v<FVector2D>);
static_assert(sizeof(FVector2D)==16 && offsetof(FVector2D,Y)==8);
static_assert(sizeof(Pas)==40 && offsetof(Pas,actif)==36);
static_assert(sizeof(Choc)==48 && offsetof(Choc,actif)==40);
static_assert(FRicocheyOriginalArtSpec::BallGameplayRadius==40.f);
static_assert(FRicocheySimulation::FixedDeltaSeconds==1./120.);

struct Frappe {
    FVector2D monde, decalage, mouvement;
    float demi, vitesse, plafond, lancement, angle;
    int32 renvois;
};

struct Reponse {
    FVector2D vitesse, effet;
    float profondeur, force;
    int32 qualite;
};

static_assert(sizeof(Frappe)==72 && offsetof(Frappe,renvois)==68);
static_assert(sizeof(Reponse)==48 && offsetof(Reponse,qualite)==40);
static_assert(int32(ERicocheyPaddleCatchQuality::Standard)==0);
static_assert(int32(ERicocheyPaddleCatchQuality::CleanCenter)==1);
static_assert(int32(ERicocheyPaddleCatchQuality::ClutchEdge)==2);

// Les retours de structures par valeur exigent un type trivial avec
// l’ABI C. FVector2D possède des constructeurs côté C++.
struct Position { double x, y; };
static_assert(std::is_trivial_v<Position> && sizeof(Position)==16 && offsetof(Position,y)==8);

// Les commandes sont lues une seule fois au début de chaque pas fixe.
struct Commande {
    double limite;
    float x, y, profondeur, vitesseBoule, rythme, croisiere, acceleration;
    int32 difficulte, palier;
    bool absolue, avance, boost, invincible, actif, rapide, ferro;
};

static_assert(sizeof(Commande)==56 && offsetof(Commande,absolue)==44);
static_assert(std::is_standard_layout_v<FRicocheyMouvement>);
static_assert(std::is_trivially_copyable_v<FRicocheyMouvement>);
static_assert(sizeof(FRicocheyMouvement)==88 && offsetof(FRicocheyMouvement,TimeoutCount)==84);
static_assert(offsetof(FRicocheyMouvement,Travel)==32 && offsetof(FRicocheyMouvement,Score)==48);

extern "C" {
    int32 trip_commande(FRicocheyMouvement&, const Commande&);
    float trip_plafond(int32, int32, float);
    float trip_lancement(int32, int32, float);
    float trip_duree_palier(int32);
    void trip_frappe(const Frappe&, Reponse&);
    Position trip_position_service(FVector2D, FVector2D);
    float trip_taille_vitre(FVector2D, float, int32, int32, float, float);
    Position trip_depart(double, float, uint32);
    int32 trip_vol(FVector2D&, FVector2D&, float&, float, FVector2D&, const Pas&);
    void trip_renvoi_simple(FVector2D&, float&, FVector2D, FVector2D, float, float);
    void trip_cloison(FVector2D&, float&, float&, const Choc&);
    void trip_obstacle(float&, float&, const Choc&, bool, bool);
    float trip_proximite(float, double, float);
}

inline Choc choc(const FRicocheySimulation& jeu, FVector2D monde, double centre, bool fond)
{
    const auto& s=jeu.GetState();
#ifdef RICOCHEY_TRIP
    const auto& lois=jeu.loisTrip();
    const float allure=lois.vitesse;
    const bool actif=lois.actif;
#else
    constexpr float allure=0.f;
    constexpr bool actif=false;
#endif
    return {monde,centre-s.Travel,jeu.BallSpeedCap(s.Stage),allure,s.Bounces,s.Volleys,actif,fond};
}
}
