#pragma once
#include "RicocheySimulation.h"
#include "RicocheyOriginalArtSpec.h"
#include <cstddef>
#include <type_traits>

// Même disposition que physique.rs. Les coordonnées restent en double,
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

extern "C" {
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
