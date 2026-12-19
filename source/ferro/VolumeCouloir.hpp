#pragma once
#include "Portes.hpp"
#include "TrajetCouloir.hpp"
#include <cmath>

namespace volumecouloir {
struct Point {
    double x,y,z;
    constexpr Point operator+(Point b)const{return {x+b.x,y+b.y,z+b.z};}
    constexpr Point operator-(Point b)const{return {x-b.x,y-b.y,z-b.z};}
    constexpr Point operator*(double k)const{return {x*k,y*k,z*k};}
    constexpr bool operator==(const Point&)const=default;
};
constexpr double dot(Point a,Point b){return a.x*b.x+a.y*b.y+a.z*b.z;}
constexpr Point croix(Point a,Point b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline Point unitaire(Point p){return p*(1./std::sqrt(dot(p,p)));}
struct Repere {
    Point origine,x,y;
    Point placer(double u,double v)const{return origine+x*u+y*v;}
};
inline constexpr double vitesseBanc=500.;
inline constexpr double finBanc=6700.;
inline constexpr double portesBanc[]{870.,1650.,2750.,3900.,5230.};
inline constexpr double raccordsBanc[]{900.,2500.,3100.,4600.};
inline constexpr double epaisseurBanc=108.;
inline TArray<FRicocheyHoleData> ouvertureBanc(std::size_t i,float w,float h){
    FRicocheyHoleData ouverture;
    ouverture.Shape=i%2==1?"round":"rect";
    ouverture.Width=w*1.50f;ouverture.Height=h*1.72f;
    return {ouverture};
}
enum class DirectionBanc { droite, gauche, monte, descend, combine, ligne };
inline Point transposer(trajet_couloir::V p){return {p.x,-p.y,p.z};}
struct PoseBanc {
    trajet_couloir::Trajet trajet;
    explicit PoseBanc(double w,double h,DirectionBanc direction=DirectionBanc::combine):trajet(w,h){
        using S=trajet_couloir::Sens;
        const auto gauche=direction==DirectionBanc::gauche||direction==DirectionBanc::combine;
        const auto virage=gauche||direction==DirectionBanc::droite;
        const auto monte=direction==DirectionBanc::monte||direction==DirectionBanc::combine;
        const auto pente=monte||direction==DirectionBanc::descend;
        trajet.ajouter(900,S::droit);
        trajet.ajouter(1600,virage?(gauche?S::gauche:S::droite):S::droit,virage?22.:0.);
        trajet.ajouter(600,S::droit);
        trajet.ajouter(1500,pente?(monte?S::haut:S::bas):S::droit,pente?16.:0.);
        trajet.ajouter(2100,S::droit);
    }
    Repere operator()(double s)const{
        const double dedans=std::clamp(s,0.,trajet.longueur());
        const auto f=trajet.repere(trajet.situer(dedans));
        // FERRO dessine le haut vers Y négatif. L'extrapolation droite
        // au-delà des deux extrémités sert uniquement au nez de caméra.
        return {transposer(f.centre+f.avant*(s-dedans)),transposer(f.droite),transposer(f.haut)*-1.};
    }
};
inline std::vector<double> coupesBanc(){
    std::vector<double> s{-500.,0.,finBanc};
    for(double p:portesBanc){s.push_back(p);s.push_back(p+epaisseurBanc);}
    for(double p:raccordsBanc)s.push_back(p);
    std::sort(s.begin(),s.end());
    return s;
}
inline Point avant(Repere f){return croix(f.x,f.y);}
inline Point enVue(Repere f,Point p){
    const auto d=p-f.origine;
    return {dot(d,f.x),dot(d,f.y),dot(d,avant(f))};
}
template<class Trajet> Point placer(const Trajet& trajet,Point local){
    return trajet(local.z).placer(local.x,local.y);
}
template<class Trajet> Point normale(const Trajet& trajet,Point local,Point n){
    const auto f=trajet(local.z);
    const auto z=(placer(trajet,local+Point{0,0,.25})-placer(trajet,local-Point{0,0,.25}))*2.;
    // Normal = inverse transpose du Jacobien (à un facteur positif près).
    return unitaire(croix(f.y,z)*n.x+croix(z,f.x)*n.y+croix(f.x,f.y)*n.z);
}
inline std::array<float,4> versGPU(Point p,float w=0){return {float(p.x),float(p.y),float(p.z),w};}
struct Sommet {std::array<float,4> p,n;};
static_assert(sizeof(Sommet)==32);
// Convention des faces : gauche, droite, plafond, sol. L'origine du
// corridor est la même pour les deux sections ; aucun recalage local.
template<class Trajet>
std::array<std::vector<Sommet>,4> peau(const Trajet& trajet,float w,float h,const std::vector<double>& coupes){
    std::array<std::vector<Sommet>,4> tubes;
    constexpr Point normales[]={{1,0,0},{-1,0,0},{0,1,0},{0,-1,0}};
    for(std::size_t j=1;j<coupes.size();++j){
        const auto debut=coupes[j-1],fin=coupes[j];
        const int n=std::max(1,int(std::ceil((fin-debut)/44.)));
        for(int rayon=0;rayon<n;++rayon){
            const auto a=std::lerp(debut,fin,double(rayon)/n);
            const auto b=std::lerp(debut,fin,double(rayon+1)/n);
            const Point c[][2]={{{-w,h,0},{-w,-h,0}},{{w,-h,0},{w,h,0}},
                                {{-w,-h,0},{w,-h,0}},{{w,h,0},{-w,h,0}}};
            constexpr int l[]={0,1,1,0,0,1},profondeur[]={0,1,0,0,1,1};
            for(int face=0;face<4;++face)
                for(int i=0;i<6;++i){
                    auto p=c[face][l[i]];p.z=profondeur[i]?b:a;
                    // Le sol conserve son damier en coordonnées (X, arc S),
                    // sans reprojeter le motif dans le plan mondial XZ.
                    const float u=face==3?float(p.x):0.f,v=face==3?float(p.z):0.f;
                    tubes[face].push_back({versGPU(placer(trajet,p),u),versGPU(normale(trajet,p,normales[face]),v)});
                }
        }
    }
    return tubes;
}
template<class Trajet>
std::vector<portes::Sommet> porte(const Trajet& trajet,float w,float h,float e,double s,const TArray<FRicocheyHoleData>& trous){
    auto mesh=portes::maillage(w,h,e,trous);
    for(auto& sommet:mesh){
        const auto p=sommet.p,n=sommet.n,t=sommet.t;
        const Point local={p[0],p[1],s+p[2]};
        sommet.p=versGPU(placer(trajet,local),p[3]);
        sommet.n=versGPU(normale(trajet,local,{n[0],n[1],n[2]}),n[3]);
        const auto delta=Point{t[0],t[1],t[2]}*.25;
        sommet.t=versGPU(unitaire(placer(trajet,local+delta)-placer(trajet,local-delta)),t[3]);
    }
    return mesh;
}
}
