// Tables hors ligne. Le lecteur d'origine s'exécute sur une vue en lecture
// seule des valeurs JSON, contrôlées et converties par niveaux.py au build.
#include "RicocheyLevelData.h"
#include "Cordes.hpp"
#include <bit>
#include <optional>
#include <span>
#include <string_view>

namespace {
struct Champ {
    uint16 cle;
    uint16 type; // 0 nombre, 1 chaîne, 2 booléen, 3+n collection de n champs
    uint32 valeur;
};
#include "Packs.inc"

struct Objet {
    std::span<const Champ> contenu;
    bool IsValid() const { return contenu.data() != nullptr; }
    const Champ* trouver(std::string_view nom) const {
        for (const auto& champ : contenu)
            if (nom == textes[champ.cle]) return &champ;
        return nullptr;
    }
};

Objet JsonObject(const Champ& champ) {
    if (champ.type < 3) return {};
    return {std::span(champs).subspan(champ.valeur, champ.type - 3)};
}
Objet ObjectField(Objet objet, const char* nom) {
    const auto* champ = objet.trouver(nom);
    return champ ? JsonObject(*champ) : Objet{};
}
std::optional<std::span<const Champ>> ArrayField(Objet objet, const char* nom) {
    auto liste = ObjectField(objet, nom);
    if (!liste.IsValid()) return std::nullopt;
    return liste.contenu;
}
float Number(Objet objet, const char* nom, float defaut) {
    const auto* champ = objet.trouver(nom);
    return champ && champ->type == 0 ? std::bit_cast<float>(champ->valeur) : defaut;
}
int32 Integer(Objet objet, const char* nom, int32 defaut) {
    return FMath::RoundToInt(Number(objet, nom, static_cast<float>(defaut)));
}
FString String(Objet objet, const char* nom, const FString& defaut = {}) {
    const auto* champ = objet.trouver(nom);
    return champ && champ->type == 1 ? FString(textes[champ->valeur]) : defaut;
}
bool Boolean(Objet objet, const char* nom, bool defaut) {
    const auto* champ = objet.trouver(nom);
    return champ && champ->type == 2 ? champ->valeur != 0 : defaut;
}
} // namespace

// Les méthodes de gameplay, la progression et le réglage des passages sont
// prélevés dans RicocheyLevelData.cpp, sans recopier leurs calculs.
#include "Regles.inc"

// Les chaînes des packs s'arrêtent ici. Les transformations en centimètres et
// les tests de contact sont partagés avec les objets dans semis/src/passages.rs.
namespace {
using cordes::Ouverture;
struct Obstacle {
    float x,y,x2,y2,largeur,hauteur,amplitude,vitesse,phase,trajet,pause;
    int mode;
    bool brique;
};
struct PointPassage { double x, y; };
static_assert(sizeof(Ouverture)==56 && offsetof(Ouverture,entiere)==52);
static_assert(sizeof(Obstacle)==52 && offsetof(Obstacle,brique)==48);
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
// Les noms des packs sont des mots ASCII minuscules. Ne pas construire
// de chaîne temporaire lors de chaque essai d'ouverture ou de collision.
inline bool est(std::string_view valeur,std::string_view nom){
    return valeur.size()==nom.size() && (valeur==nom ||
        std::equal(valeur.begin(),valeur.end(),nom.begin(),[](unsigned char a,char b){
            return FString::Lower(a)==b;
        }));
}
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
extern "C" bool trip_corde(const Corde&,const Trou*,std::size_t);
extern "C" bool trip_sortie(const Sortie&,const Trou*,std::size_t);

// Les ouvertures d'une même porte sont réévaluées à plusieurs instants.
// Lire les noms une seule fois. La plupart des portes tiennent sur la pile.
template<class T>
static bool verifier(const T& test,const TArray<FRicocheyHoleData>& trous,
                     bool (*admet)(const T&,const Trou*,std::size_t)){
    Trou pile[4];
    std::vector<Trou> autres;
    const auto n=trous.size();
    if(n>std::size(pile))autres.resize(n);
    auto* donnees=autres.empty()?pile:autres.data();
    for(std::size_t i=0;i<n;++i){
        const auto& h=trous[i];
        donnees[i]={geometrie(h,mouvement(h.Mode)),FRicocheyLevelPack::OpeningShape(h),
                    rectangleArrondi(h.Shape)};
    }
    return admet(test,donnees,n);
}
bool passage(const Corde& c,const TArray<FRicocheyHoleData>& trous){
    return verifier(c,trous,trip_corde);
}
bool sortie(const Sortie& s,const TArray<FRicocheyHoleData>& trous){
    return verifier(s,trous,trip_sortie);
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
    const int mode=b.Mode=="fixed"?0:est(b.Mode,"move_ab")?1:est(b.Mode,"move_x")?2:est(b.Mode,"move_y")?3:0;
    const Obstacle o{b.X,b.Y,b.X2,b.Y2,b.Width,b.Height,b.Amplitude,b.Speed,b.Phase,
                     b.TravelTime,b.PauseTime,mode,b.Kind=="brique-prisme"};
    const auto p=trip_centre_obstacle(o,float(monde.X),float(monde.Y),temps);
    return {p.x,p.y};
}

bool FRicocheyLevelPack::ObstacleContainsBall(const FRicocheyObstacleData& b,const FVector2D& p,
                                             float temps,const FVector2D& monde,float rayon) {
    const auto c=EffectiveObstacleCenter(b,temps,monde);
    const bool rond=est(b.Shape,"sphere")||est(b.Shape,"cylinder")||est(b.Shape,"cone");
    return trip_touche_obstacle(rond,b.Width,b.Height,b.Angle,float(p.X-c.X),float(p.Y-c.Y),rayon);
}

bool FRicocheyLevelPack::IsEpisodeAvailable(int32 numero) {
    return numero >= 1 && numero <= static_cast<int32>(std::size(episodes));
}
bool FRicocheyLevelPack::LoadBundledEpisodeOne() { return LoadBundledEpisode(1); }
bool FRicocheyLevelPack::LoadDraftOrBundled() { return LoadBundledEpisodeOne(); }
