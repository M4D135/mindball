// Les niveaux, correctifs et règles de progression sont chargés par Ferro.
#include "RicocheyLevelData.h"
#include "Cordes.hpp"
#include "Infini.hpp"
#include "DemoCronus.hpp"
#include "LootEnVol.hpp"
#include <exception>
#include <cstdlib>
#include "ObstacleTrip.hpp"

namespace {
struct FfiStr {
    const char* ptr;
    std::size_t len;
};
struct ThemeVue {
    float teinte, saturation, valeur;
    bool arc_en_ciel;
    FfiStr sol, lumiere, mur;
    bool galerie_abyssale, atelier_magnetique, arcade_fantome, baie_spatiale;
    int32 atelier_musical;
};
struct TrouVue {
    FfiStr forme, mode, axe;
    float rotation, x, y, largeur, hauteur, periode, amplitude, phase, ouverture, fermeture, transition;
    bool contour;
};
struct PorteVue {
    FfiStr id, habillage, couleur;
    float z, x, y, largeur, hauteur, epaisseur;
    int32 vies;
    bool opaque, cassable;
};
struct ObstacleVue {
    FfiStr id, genre, mode, forme, butin, couleur;
    float z, x, y, x2, y2, largeur, hauteur, profondeur, amplitude, vitesse, phase, angle, rotation_x, rotation_y, trajet, pause;
    int32 vies;
    bool cube, verrouille, cassable;
};
struct BonusVue {
    FfiStr id, genre;
    float z, x, y;
};
struct AimantVue {
    FfiStr id;
    float z;
    int32 cote;
    float x, y, rotation_x, rotation_y, rotation_z, taille, epaisseur, portee, force;
    bool verrouille;
};
struct ArriveeVue {
    FfiStr id;
    float z;
    bool verrouillee;
};
struct SectionVue {
    FfiStr nom, statut, orientation, conseil;
    float temps_auteur, longueur;
    ThemeVue theme;
};
struct FfiRappels {
    void (*titre)(void*, FfiStr);
    void (*section)(void*, const SectionVue*);
    void (*porte)(void*, const PorteVue*);
    void (*trou)(void*, const TrouVue*);
    void (*obstacle)(void*, const ObstacleVue*);
    void (*bonus)(void*, const BonusVue*);
    void (*aimant)(void*, const AimantVue*);
    void (*arrivee)(void*, const ArriveeVue*);
};

struct PlanCapsules {
    const FRicocheyStageData* stage;
    size_t portes,obstacles,bonus;
    float longueur;
    void (*porte)(const FRicocheyStageData*,size_t,float*);
    void (*bloc)(const FRicocheyStageData*,size_t,float*);
    BonusVue (*objet)(const FRicocheyStageData*,size_t);
};
static_assert(sizeof(PlanCapsules)==64 && offsetof(PlanCapsules,porte)==40);
extern "C" bool ferro_cloison_demo(const FfiRappels*,void*);
extern "C" bool ferro_placer(const PlanCapsules&,uint64_t,uint64_t,int,int,const FfiRappels*,void*);
struct CouleurFerro { float r,g,b,a; };
extern "C" {
bool ferro_infini_secteur(uint64_t,uint64_t,bool,const FfiRappels*,void*);
bool ferro_pack_arcade(int*,bool,const FfiRappels*,void*);
bool ferro_pack_niveaux_charger(int32, const FfiRappels*, void*);
bool ferro_pack_niveaux_episode_present(int32);
int32 ferro_budget_trous(int32);
int32 ferro_budget_obstacles(int32);
CouleurFerro ferro_couleur_theme(float,float,float);
CouleurFerro ferro_couleur_hex(const char*,size_t,CouleurFerro);
}
FString Texte(FfiStr v){return v.len ? FString(v.ptr,v.len) : FString{};}
using Episode = FRicocheyLevelPack;
void titre(void* ctx, FfiStr nom) noexcept {
    static_cast<Episode*>(ctx)->Title = Texte(nom);
}
void section(void* ctx, const SectionVue* Vue) noexcept {
    auto& pack=*static_cast<Episode*>(ctx);
    FRicocheyStageData& Stage = pack.Stages.AddDefaulted_GetRef();
    Stage.Name = Texte(Vue->nom);
    Stage.Status = Texte(Vue->statut);
    Stage.OrientationPreference = Texte(Vue->orientation);
    Stage.OrientationHint = Texte(Vue->conseil);
    Stage.AuthorTime = Vue->temps_auteur;
    Stage.Span = Vue->longueur;
    Stage.Theme.Hue = Vue->theme.teinte;
    Stage.Theme.Saturation = Vue->theme.saturation;
    Stage.Theme.ValueScale = Vue->theme.valeur;
    Stage.Theme.bRainbow = Vue->theme.arc_en_ciel;
    Stage.Theme.Floor = Texte(Vue->theme.sol);
    Stage.Theme.Light = Texte(Vue->theme.lumiere);
    Stage.Theme.Wall = Texte(Vue->theme.mur);
    Stage.Theme.GalerieAbyssale = Vue->theme.galerie_abyssale;
    Stage.Theme.AtelierMagnetique = Vue->theme.atelier_magnetique;
    Stage.Theme.ArcadeFantome = Vue->theme.arcade_fantome;
    Stage.Theme.BaieSpatiale = Vue->theme.baie_spatiale;
    Stage.Theme.AtelierMusical = Vue->theme.atelier_musical;
}
void porte(void* ctx, const PorteVue* Vue) noexcept {
    auto& pack=*static_cast<Episode*>(ctx);
    FRicocheyGateData& Gate = pack.Stages.back().Gates.AddDefaulted_GetRef();
    Gate.Id = Texte(Vue->id);
    Gate.Cover = Texte(Vue->habillage);
    Gate.Color = Texte(Vue->couleur);
    Gate.Z = Vue->z;
    Gate.X = Vue->x;
    Gate.Y = Vue->y;
    Gate.Width = Vue->largeur;
    Gate.Height = Vue->hauteur;
    Gate.Thickness = Vue->epaisseur;
    Gate.HitPoints = Vue->vies;
    Gate.bOpaque = Vue->opaque;
    Gate.bBreakable = Vue->cassable;
}
void trou(void* ctx, const TrouVue* Vue) noexcept {
    auto& pack=*static_cast<Episode*>(ctx);
    FRicocheyHoleData& Hole = pack.Stages.back().Gates.back().Holes.AddDefaulted_GetRef();
    Hole.Shape = Texte(Vue->forme);
    Hole.Mode = Texte(Vue->mode);
    Hole.Axis = Texte(Vue->axe);
    Hole.Rotation = Vue->rotation;
    Hole.X = Vue->x;
    Hole.Y = Vue->y;
    Hole.Width = Vue->largeur;
    Hole.Height = Vue->hauteur;
    Hole.Period = Vue->periode;
    Hole.Amplitude = Vue->amplitude;
    Hole.Phase = Vue->phase;
    Hole.OpenTime = Vue->ouverture;
    Hole.CloseTime = Vue->fermeture;
    Hole.TransitionTime = Vue->transition;
    Hole.bContourEntier = Vue->contour;
}
void obstacle(void* ctx, const ObstacleVue* Vue) noexcept {
    auto& pack=*static_cast<Episode*>(ctx);
    FRicocheyObstacleData& Ob = pack.Stages.back().Obstacles.AddDefaulted_GetRef();
    Ob.Id = Texte(Vue->id);
    Ob.Kind = Texte(Vue->genre);
    Ob.Mode = Texte(Vue->mode);
    Ob.Shape = Texte(Vue->forme);
    Ob.Drop = Texte(Vue->butin);
    Ob.Color = Texte(Vue->couleur);
    Ob.Z = Vue->z;
    Ob.X = Vue->x;
    Ob.Y = Vue->y;
    Ob.X2 = Vue->x2;
    Ob.Y2 = Vue->y2;
    Ob.Width = Vue->largeur;
    Ob.Height = Vue->hauteur;
    Ob.Depth = Vue->profondeur;
    Ob.Amplitude = Vue->amplitude;
    Ob.Speed = Vue->vitesse;
    Ob.Phase = Vue->phase;
    Ob.Angle = Vue->angle;
    Ob.RotationX = Vue->rotation_x;
    Ob.RotationY = Vue->rotation_y;
    Ob.TravelTime = Vue->trajet;
    Ob.PauseTime = Vue->pause;
    Ob.HitPoints = Vue->vies;
    Ob.bCube = Vue->cube;
    Ob.bLocked = Vue->verrouille;
    Ob.bBreakable = Vue->cassable;
}
void bonus(void* ctx, const BonusVue* Vue) noexcept {
    auto& pack=*static_cast<Episode*>(ctx);
    FRicocheyPowerUpData& Power = pack.Stages.back().PowerUps.AddDefaulted_GetRef();
    Power.Id = Texte(Vue->id);
    Power.Kind = Texte(Vue->genre);
    Power.Z = Vue->z;
    Power.X = Vue->x;
    Power.Y = Vue->y;
}
void aimant(void* ctx, const AimantVue* Vue) noexcept {
    auto& pack=*static_cast<Episode*>(ctx);
    FRicocheyMagnetData& Magnet = pack.Stages.back().Magnets.AddDefaulted_GetRef();
    Magnet.Id = Texte(Vue->id);
    Magnet.Z = Vue->z;
    Magnet.Side = Vue->cote;
    Magnet.X = Vue->x;
    Magnet.Y = Vue->y;
    Magnet.RotationX = Vue->rotation_x;
    Magnet.RotationY = Vue->rotation_y;
    Magnet.RotationZ = Vue->rotation_z;
    Magnet.Size = Vue->taille;
    Magnet.Thickness = Vue->epaisseur;
    Magnet.Reach = Vue->portee;
    Magnet.Strength = Vue->force;
    Magnet.bLocked = Vue->verrouille;
}
void arrivee(void* ctx, const ArriveeVue* Vue) noexcept {
    auto& pack=*static_cast<Episode*>(ctx);
    FRicocheyFinishData& Finish = pack.Stages.back().Finishes.AddDefaulted_GetRef();
    Finish.Id = Texte(Vue->id);
    Finish.Z = Vue->z;
    Finish.bLocked = Vue->verrouillee;
}
const FfiRappels rappels{titre,section,porte,trou,obstacle,bonus,aimant,arrivee};
} // namespace

FRicocheyStageData democronus::secteurCloison(){
    Episode pack;
    if(!ferro_cloison_demo(&rappels,&pack)||pack.Num()!=1)std::terminate();
    return std::move(pack.Stages.front());
}

void lootvol::placer(FRicocheyStageData& s,uint64_t graine,uint64_t section,Mode mode,int largeur){
    const PlanCapsules plan{&s,s.Gates.size(),s.Obstacles.size(),s.PowerUps.size(),s.Span,
        [](const auto* s,size_t i,float* v){const auto& g=s->Gates[i];v[0]=g.Z;v[1]=g.Thickness;},
        [](const auto* s,size_t i,float* v){
            const auto& b=s->Obstacles[i];v[0]=b.Z;v[1]=b.Width;v[2]=b.Height;v[3]=b.Depth;
        },
        [](const auto* s,size_t i)->BonusVue{
            const auto& b=s->PowerUps[i];
            return {{b.Id.data(),b.Id.size()},{b.Kind.data(),b.Kind.size()},b.Z,b.X,b.Y};
        }};
    Episode pack;
    if(!ferro_placer(plan,graine,section,int(mode),largeur,&rappels,&pack)||pack.Num()!=1)std::terminate();
    s.PowerUps=std::move(pack.Stages.front().PowerUps);
}

FRicocheyStageData infini::secteur(uint64_t index,uint64_t graine,bool syncope) {
    FRicocheyLevelPack charge;
    if(!ferro_infini_secteur(index,graine,syncope,&rappels,&charge) || charge.Num()!=1)
        std::terminate();
    return std::move(charge.Stages.front());
}

bool FRicocheyLevelPack::chargerArcade(std::array<int,7>* ancres){
    bool sansTrame=false;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    sansTrame=std::getenv("RICOCHEY_QA_TRAME_TEMOIN")!=nullptr;
#endif
    FRicocheyLevelPack charge;
    if(!ferro_pack_arcade(ancres?ancres->data():nullptr,sansTrame,&rappels,&charge))return false;
    *this=std::move(charge);
    return true;
}

bool FRicocheyLevelPack::LoadBundledEpisode(int32 numero) {
    FRicocheyLevelPack charge;
    if(!ferro_pack_niveaux_charger(numero,&rappels,&charge))return false;
    *this=std::move(charge);
    return true;
}
bool FRicocheyLevelPack::IsEpisodeAvailable(int32 numero) {
    return ferro_pack_niveaux_episode_present(numero);
}
int32 RicocheyMovingHoleBudget(int32 n){return ferro_budget_trous(n);}
int32 RicocheyMovingObstacleBudget(int32 n){return ferro_budget_obstacles(n);}
FLinearColor FRicocheyStageTheme::MainColor(float valeur) const {
    const auto c=ferro_couleur_theme(Hue,Saturation,valeur);
    return {c.r,c.g,c.b,c.a};
}
FLinearColor FRicocheyLevelPack::ParseHexColor(const FString& s,const FLinearColor& repli) {
    const auto c=ferro_couleur_hex(s.data(),s.size(),{repli.R,repli.G,repli.B,repli.A});
    return {c.r,c.g,c.b,c.a};
}
float FRicocheyLevelPack::StageStart(int32 index) const {
    float z=0;
    for(int32 i=0;i<FMath::Clamp(index,0,Stages.Num());++i)z+=Stages[i].Span;
    return z;
}
float FRicocheyLevelPack::TotalSpan() const { return StageStart(Stages.Num()); }
FRicocheyHoleData FRicocheyLevelPack::EffectiveOpening(const FRicocheyHoleData& h,float t) {
    return EffectiveOpening(h,t,{360,480});
}

// Les chaînes des packs s'arrêtent ici. Les transformations en centimètres et
// les tests de contact sont partagés avec les objets dans semis/src/passages.rs.
namespace {
using cordes::Ouverture;
using obstacle_trip::Obstacle;
struct PointPassage { double x, y; };
static_assert(sizeof(Ouverture)==56 && offsetof(Ouverture,entiere)==52);
static_assert(sizeof(PointPassage)==16);
extern "C" {
    float trip_coin(float,float);
    PointPassage trip_centre_passage(bool,float,float,float,float);
    void trip_confort_passage(Ouverture&,int,bool,bool);
    void trip_ouverture(Ouverture&,float,float,float);
    bool trip_admet(int,float,float,float,float,float,float,float);
    float trip_distance_rectangle(float,float,float,float,float);
    PointPassage trip_centre_obstacle(const Obstacle&,float,float,float);
    bool trip_touche_obstacle(bool,float,float,float,float,float,float);
}
using obstacle_trip::est;
int mouvement(const FString& mode) {
    if(mode=="fixed")return 0;
    if(est(mode,"elevator")||est(mode,"iris"))return 1;
    if(est(mode,"slider")||est(mode,"slide"))return 2;
    if(est(mode,"double_guillotine"))return 3;
    if(est(mode,"grow"))return 4;
    if(est(mode,"porte")||est(mode,"door"))return 5;
    return 0;
}
bool rectangleArrondi(const FString& forme) {
    return forme.empty()||est(forme,"rect")||est(forme,"rectangle");
}
Ouverture geometrie(const FRicocheyHoleData& h, int mode) {
    const char axeLu=h.Axis.size()==1?FString::Lower(h.Axis.front()):0;
    const int axe=axeLu=='x'?1:axeLu=='y'?2:0;
    return {h.X,h.Y,h.Width,h.Height,h.Amplitude,h.Rotation,h.Period,h.Phase,
                h.OpenTime,h.CloseTime,h.TransitionTime,axe,mode,h.bContourEntier};
}
FRicocheyHoleData decoupe(const FRicocheyHoleData& h, FVector2D monde, float temps, int mode) {
    auto o=geometrie(h,mode);
    trip_ouverture(o,float(monde.X),float(monde.Y),temps);
    auto r=h;
    r.X=o.x;r.Y=o.y;r.Width=o.largeur;r.Height=o.hauteur;r.Amplitude=o.amplitude;
    return r;
}
}

FRicocheyHoleData FRicocheyLevelPack::AdaptOpeningToWorld(const FRicocheyHoleData& h, const FVector2D& monde) {
    return decoupe(h,monde,0.f,0);
}

FRicocheyHoleData FRicocheyLevelPack::EffectiveOpening(const FRicocheyHoleData& h, float temps, const FVector2D& monde) {
    return decoupe(h,monde,temps,mouvement(h.Mode));
}

float FRicocheyLevelPack::OpeningCornerRadius(const FRicocheyHoleData& h) {
    return rectangleArrondi(h.Shape)?trip_coin(h.Width,h.Height):0.f;
}


namespace cordes {
Trou lire(const FRicocheyHoleData& h){
    return {geometrie(h,mouvement(h.Mode)),FRicocheyLevelPack::OpeningShape(h),rectangleArrondi(h.Shape)};
}

// La géométrie seule circule entre les deux moteurs, même quand
// plusieurs instants du même mouvement sont examinés.
Decoupes::Decoupes(const TArray<FRicocheyHoleData>& trous):n(trous.size()){
    if(n>std::size(pile))autres.resize(n);
    auto* donnees=autres.empty()?pile:autres.data();
    for(std::size_t i=0;i<n;++i)donnees[i]=lire(trous[i]);
}

}

FVector2D FRicocheyLevelPack::OpeningPassCenter(const FRicocheyHoleData& h) {
    const auto p=trip_centre_passage(est(h.Shape,"triangle"),h.X,h.Y,h.Height,h.Rotation);
    return {p.x,p.y};
}

void FRicocheyLevelPack::ApplyPassageComfort(FRicocheyStageData& section) {
    for(auto& mur:section.Gates)for(auto& h:mur.Holes){
        // Les réglages de confort des packs visaient les graphies exactes.
        // La géométrie des contacts reconnaît aussi les autres casses.
        Ouverture o{h.X,h.Y,h.Width,h.Height,h.Amplitude,h.Rotation};
        o.mode=h.Mode=="slider"?2:0;
        o.axe=h.Axis=="y"?2:1;
        const bool rectangle=rectangleArrondi(h.Shape);
        trip_confort_passage(o,OpeningShape(h),rectangle,h.Shape=="triangle");
        h.X=o.x;h.Y=o.y;h.Width=o.largeur;h.Height=o.hauteur;h.Amplitude=o.amplitude;
    }
}

float FRicocheyLevelPack::OpeningRectDistance(const FRicocheyHoleData& h, float x, float y) {
    return trip_distance_rectangle(h.Width,h.Height,OpeningCornerRadius(h),x,y);
}

int FRicocheyLevelPack::OpeningShape(const FRicocheyHoleData& h) {
    const auto& s=h.Shape;
    return s=="rect"?0:est(s,"round")?1:est(s,"triangle")?2:
           (est(s,"losange")||est(s,"diamond"))?3:0;
}

bool FRicocheyLevelPack::OpeningAdmits(const FRicocheyHoleData& h, const FVector2D& p, float rayon) {
    const int forme=OpeningShape(h);
    return trip_admet(forme,h.Width,h.Height,forme?0.f:OpeningCornerRadius(h),
                      h.Rotation,float(p.X-h.X),float(p.Y-h.Y),rayon);
}

FVector2D FRicocheyLevelPack::EffectiveObstacleCenter(const FRicocheyObstacleData& b,float temps,const FVector2D& monde) {
    const int mode=obstacle_trip::modeCentre(b);
    const auto o=obstacle_trip::donnees(b,mode);
    const auto p=trip_centre_obstacle(o,float(monde.X),float(monde.Y),temps);
    return {p.x,p.y};
}

bool FRicocheyLevelPack::ObstacleContainsBall(const FRicocheyObstacleData& b,const FVector2D& p,
                                             float temps,const FVector2D& monde,float rayon) {
    const auto c=EffectiveObstacleCenter(b,temps,monde);
    const bool rond=obstacle_trip::arrondi(b);
    return trip_touche_obstacle(rond,b.Width,b.Height,b.Angle,float(p.X-c.X),float(p.Y-c.Y),rayon);
}

bool FRicocheyLevelPack::LoadBundledEpisodeOne() { return LoadBundledEpisode(1); }
bool FRicocheyLevelPack::LoadDraftOrBundled() { return LoadBundledEpisodeOne(); }
