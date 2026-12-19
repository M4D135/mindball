#pragma once
#include <cmath>

namespace windemo {
// Le Y local conserve le signe du tunnel existant. Ce contrat de rendu
// n'accepte ni données de commande, ni état mutable de la Partie.
struct Point {float x=0,y=0,z=0;};
struct alignas(16) Axe {float x=0,y=0,z=0,w=0;};
struct Base {Axe droite{1,0,0,0},verticale{0,1,0,0},avant{0,0,1,0};};
static_assert(sizeof(Base)==48);
struct Plan {Point oeil{};Base base{};float focale=0.f;};
constexpr Point operator-(Point a,Point b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
constexpr float scalaire(Point a,Point b){return a.x*b.x+a.y*b.y+a.z*b.z;}
constexpr Point croix(Point a,Point b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
constexpr Axe axe(Point a,float w=0){return {a.x,a.y,a.z,w};}
constexpr Point xyz(Axe a){return {a.x,a.y,a.z};}
inline bool fini(Point p){return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z);}
inline Point unitaire(Point p){
    const auto n=std::sqrt(scalaire(p,p));
    if(!std::isfinite(n)||n<.001f)return {};
    return {p.x/n,p.y/n,p.z/n};
}
constexpr bool active(const Base& b){return b.droite.w>.5f;}
inline Plan visee(Point oeil,Point cible,Point demi, bool support=false,bool silhouette=false,bool confort=false,float avantMin=.70f){
    if(!support||!silhouette||confort||!fini(oeil)||!fini(cible)||!fini(demi)||
       std::abs(oeil.x)+40.f>=demi.x||std::abs(oeil.y)+40.f>=demi.y)return {};
    const auto avant=unitaire(cible-oeil);
    if(scalaire(avant,avant)<.99f||avant.z<avantMin)return {}; // Refuser segments dégénérés ou non couverts.
    const auto droite=unitaire(croix({0,1,0},avant));
    const auto verticale=croix(avant,droite);
    const bool identite=avant.x==0.f&&avant.y==0.f&&avant.z==1.f;
    if(identite)return {}; // Identité : route originale, y compris le miroir courant.
    return {oeil,{axe(droite,1.f),axe(verticale),axe(avant)}};
}
// Repère de RealisationDemo (cm, radians), signé comme le pilote Metal :
 // +Y monde descend à l'écran par la négation dans le clip.
inline Plan orienter(Point oeil,float lacet,float tangage,float focale,Point demi,
                     bool support,bool silhouette,bool confort,bool viseeControlee=false){
    if(!std::isfinite(lacet)||!std::isfinite(tangage)||!std::isfinite(focale)||focale<=0.f)return {};
    const Point avant{std::sin(lacet)*std::cos(tangage),std::sin(tangage),std::cos(lacet)*std::cos(tangage)};
    auto p=visee(oeil,{oeil.x+800.f*avant.x,oeil.y+800.f*avant.y,oeil.z+800.f*avant.z},
                 demi,support,silhouette,confort,viseeControlee?-.55f:.70f);
    if(active(p.base))p.focale=focale;
    return p;
}
// Deux sondes QA : aucune n'est activée en produit ; l'appelant doit
// prouver séparément silhouette, zone libre et support du rendu externe.
inline Plan fixe(Point ancre,Point cible,Point demi,bool support,bool silhouette,bool confort){
    return visee(ancre,cible,demi,support,silhouette,confort);
}
inline Plan poursuite(Point suivi,Point demi,bool support,bool silhouette,bool confort){
    return visee({suivi.x+120.f,suivi.y-70.f,suivi.z-480.f},suivi,demi,support,silhouette,confort);
}
struct Clip {float x,y,z,w;};
inline Clip clip(Point q,Point oeil,float largeur,float hauteur,float demiH,float focale,
                 bool miroir,float hauteurMiroir,bool confort,const Plan& plan={}){
    float x=q.x-oeil.x,z=q.z-oeil.z;
    float y=(miroir?2.f*hauteurMiroir-q.y:q.y)-oeil.y;
    if(active(plan.base)&&!miroir&&!confort){
        const auto d=q-plan.oeil;
        x=scalaire(d,xyz(plan.base.droite));y=scalaire(d,xyz(plan.base.verticale));z=scalaire(d,xyz(plan.base.avant));
        if(plan.focale>0.f)focale=plan.focale;
    }
    const float aspect=largeur/std::fmax(hauteur,1.f);
    return {x*focale/std::fmax(demiH*aspect,1.f),-y*focale/std::fmax(demiH,1.f),
            (z-2.f)*(12000.f/11998.f),z};
}
}
