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
static_assert(sizeof(FRicocheyMouvement)==120 && offsetof(FRicocheyMouvement,TimeoutCount)==84);
static_assert(offsetof(FRicocheyMouvement,Travel)==32 && offsetof(FRicocheyMouvement,Score)==48);

static_assert(offsetof(FRicocheyMouvement,Lives)==88 && offsetof(FRicocheyMouvement,bShield)==96);
static_assert(offsetof(FRicocheyMouvement,TwinTime)==100 && offsetof(FRicocheyMouvement,TwinPaddle)==104);
// Ces identifiants sont aussi lus par le moteur de score dans bareme.rs.
using Objet = ERicocheyPowerUpKind;
static_assert(uint8(Objet::Life)==0 && uint8(Objet::Bigger)==1 && uint8(Objet::Smaller)==2);
static_assert(uint8(Objet::X2)==3 && uint8(Objet::Shield)==4 && uint8(Objet::Fog)==5);
static_assert(uint8(Objet::Glue)==6 && uint8(Objet::Slow)==7 && uint8(Objet::Fast)==8);
static_assert(uint8(Objet::Pierce)==9 && uint8(Objet::Multi)==10 && uint8(Objet::Twin)==11);
static_assert(uint8(Objet::Ganja)==13);

// Même ordre et mêmes arrondis que dans multiples.rs.
struct Projectile {
    FVector2D position, vitesse;
    float profondeur, avance;
};
struct Source {
    FVector2D monde;
    Projectile principale;
    float plafond, lancement;
    int32 renvois, presentes, demandee;
    bool tenue, differee, abri;
};
struct Cible { FVector2D position; float profondeur; };
struct Champ { FVector2D monde, balle; double z; float dt; };
static_assert(sizeof(Projectile)==40 && offsetof(Projectile,profondeur)==32);
static_assert(sizeof(Source)==80 && offsetof(Source,tenue)==76);
static_assert(sizeof(Cible)==24 && offsetof(Cible,profondeur)==16);
static_assert(sizeof(Champ)==48 && offsetof(Champ,dt)==40);
static_assert(std::is_standard_layout_v<FRicocheySimMagnet>);
static_assert(sizeof(FRicocheySimMagnet)==24 && offsetof(FRicocheySimMagnet,Side)==12);
static_assert(offsetof(FRicocheySimMagnet,Reach)==16 && offsetof(FRicocheySimMagnet,Strength)==20);

inline Projectile principale(const FRicocheySimulationState& s)
{
    return {s.Ball,s.BallVelocity,s.BallDepth,s.BallDepthVelocity};
}

inline void ajouter(FRicocheySimulationState& s, const Projectile& p)
{
    FRicocheySimExtraBall extra;
    extra.Ball=p.position;
    extra.BallVelocity=p.vitesse;
    extra.BallDepth=p.profondeur;
    extra.BallDepthVelocity=p.avance;
    s.ExtraBalls.Add(extra);
}

static_assert(std::is_standard_layout_v<FRicocheyBille>);
static_assert(std::is_trivially_copyable_v<FRicocheyBille>);
static_assert(sizeof(FRicocheyBille)==64 && offsetof(FRicocheyBille,BallSpin)==32);
static_assert(offsetof(FRicocheyBille,BallDepth)==48 && offsetof(FRicocheyBille,StuckHoldTime)==56);
static_assert(offsetof(FRicocheyBille,bBallStuck)==60 && offsetof(FRicocheyBille,bAdvanceWasHeld)==62);

struct ContactRetour {
    FVector2D monde;
    float demi,plafond,lancement,angle;
    int32 renvois,vitres;
    bool prise,permis,actif,filet,cheminLibre,ferro;
};
enum class Suite : uint8 { Relais, Attente, Service, Bouclier };
enum class Retour : uint8 { Rate,Vitre,Paroi };
struct ResultatRetour {
    float force;
    int32 aux;
    Retour genre;
    bool juste,renvoi,rebond;
};
// Les 56 premiers octets d'une boule supplémentaire sont partagés avec Rust.
// Son indice d'origine et sa place dans le tableau restent sous la responsabilité de l'hôte.
static_assert(offsetof(FRicocheySimExtraBall,Ball)==0 && offsetof(FRicocheySimExtraBall,BallVelocity)==16);
static_assert(offsetof(FRicocheySimExtraBall,BallDepth)==32 && offsetof(FRicocheySimExtraBall,BallDepthVelocity)==36);
static_assert(offsetof(FRicocheySimExtraBall,BallSpin)==40 && sizeof(FRicocheySimExtraBall)>=56);
#ifdef RICOCHEY_TRIP
static_assert(offsetof(FRicocheySimExtraBall,origineTrip)==56);
#endif
static_assert(sizeof(ContactRetour)==48 && offsetof(ContactRetour,prise)==40);
static_assert(sizeof(ResultatRetour)==12 && offsetof(ResultatRetour,genre)==8);
struct Selection {
    FVector2D vitre;
    double distance;
    float demi;
    int32 contact;
    bool differe;
};
static_assert(offsetof(Selection,distance)==16 && offsetof(Selection,contact)==28);
static_assert(sizeof(Selection)==40 && offsetof(Selection,differe)==32);
static_assert(sizeof(FRicocheySimPowerUp)==20 && offsetof(FRicocheySimPowerUp,X)==4);
static_assert(offsetof(FRicocheySimPowerUp,bMasque)==16);
static_assert(uint8(Objet::RealiteRouge)==14 && uint8(Objet::RealiteBleue)==15);
extern "C" {
    int32 trip_prochaine_prise(const Selection&, const FRicocheySimPowerUp*, uint8*, int32, int32);
    void trip_premier_elan(FRicocheyBille&, uint32&);
    Position trip_ecart_palier(uint32&);
    void trip_inflechir(FVector2D&, uint32&, bool);
    bool trip_retour_extra(FRicocheySimExtraBall&, const FRicocheyMouvement&, const ContactRetour&);
    ResultatRetour trip_retour(FRicocheyBille&, FRicocheyMouvement&, const ContactRetour&);
    void trip_poser(FRicocheyBille&, FVector2D, bool);
    bool trip_attendre(FRicocheyBille&, FVector2D, float&, float, bool);
    bool trip_preparer_service(FRicocheyBille&, FVector2D, float, float, bool, bool);
    void trip_brosser_service(FRicocheyBille&, FVector2D);
    void trip_servir(FRicocheyBille&, float, int32, bool, double, float, uint32);
    void trip_replacer(FRicocheyBille&, FVector2D, int32, float);
    Suite trip_relais(FRicocheyBille&, FRicocheyMouvement&, const FRicocheySimExtraBall*,
                      double, bool, bool, FVector2D&);
    Position trip_manque(FVector2D, FVector2D, double, float);
    int32 trip_eventail(const Source&, Projectile (&)[5]);
    int32 trip_eventail_rencontre(const Source&, Projectile (&)[5]);
    Position trip_position_boule(FVector2D, FVector2D);
    Position trip_position_vitre(FVector2D, FVector2D, float);
    bool trip_couvre(FVector2D, FVector2D, float);
    void trip_jumelle(FRicocheyMouvement&, FVector2D, float, float, const Cible*, std::size_t);
    void trip_aimants(FVector2D&, const Champ&, const FRicocheySimMagnet*, std::size_t);
    bool trip_perdre_vie(FRicocheyMouvement&);
    void trip_points_porte(FRicocheyMouvement&, bool);
    void trip_points_frappe(FRicocheyMouvement&, bool, bool);
    void trip_points_brique(FRicocheyMouvement&, bool, bool);
    void trip_points_butoir(FRicocheyMouvement&, bool);
    int32 trip_bonus_temps(float, bool);
    float trip_fin_palier(FRicocheyMouvement&, bool, int32);
    bool trip_ramassage(FRicocheyMouvement&, bool, uint8, bool, float, FVector2D&, float&);
    float trip_delai_palier(int32, int32);
    void trip_repartir(FRicocheyMouvement&, bool);
    int32 trip_commande(FRicocheyMouvement&, const Commande&);
    float trip_plafond(int32, int32, float);
    float trip_lancement(int32, int32, float);
    float trip_duree_palier(int32);
    void trip_frappe(const Frappe&, Reponse&);
    Position trip_point_service(FVector2D, FVector2D, float);
    float trip_taille_vitre(FVector2D, float, int32, int32, float, float);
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
