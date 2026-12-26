#pragma once
#include "Infini.hpp"
#include <limits>
namespace lootvol {
struct P {double x,y,z;};
inline constexpr double rayonObjet=16.;
inline double premierContact(P a,P b,P item,double rayon){
    const P d{b.x-a.x,b.y-a.y,b.z-a.z}, q{a.x-item.x,a.y-item.y,a.z-item.z};
    const double A=d.x*d.x+d.y*d.y+d.z*d.z,B=q.x*d.x+q.y*d.y+q.z*d.z,
                 C=q.x*q.x+q.y*q.y+q.z*q.z-rayon*rayon;
    if(C<=0.)return 0.;
    const double D=B*B-A*C;
    if(A<=0.||D<0.)return std::numeric_limits<double>::infinity();
    const double t=(-B-std::sqrt(D))/A;
    return t>=0.&&t<=1.?t:std::numeric_limits<double>::infinity();
}
// Une section longitudinale intégralement dégagée ne dépend ni de la
// phase d'ouverture ni des déplacements latéraux. La borne d'une caisse
// inclinée est volontairement plus large que son maillage.
inline bool emplacementLibre(const FRicocheyStageData& s,P p){
    constexpr double marge=68.;
    if(std::abs(p.x)>165.||std::abs(p.y)>165.||p.z<180.||p.z>s.Span-180.)return false;
    for(const auto& g:s.Gates)
        if(p.z>g.Z-marge&&p.z<g.Z+std::clamp(g.Thickness,40.f,700.f)+marge)return false;
    for(const auto& o:s.Obstacles){
        const auto r=.5*std::hypot(o.Width,o.Height,o.Depth);
        if(std::abs(p.z-(o.Z+o.Depth*.5))<r+marge)return false;
    }
    return true;
}
inline void placer(FRicocheyStageData& s,uint64_t graine,uint64_t section){
    infini::Tirage hasard{graine^(0xc605d3ffff09a421ULL+section*0x38f3dffe261906f3ULL)};
    for(int i=0;i<s.PowerUps.Num();){
        auto& b=s.PowerUps[i];
        // Conserver les couples scénarisés entre eux, ailleurs que dans
        // cette expérience Infini ; ne pas inventer une autre polarité.
        bool place=false;
        for(int essai=0;essai<128;++essai){
            const auto z=essai<80?hasard.reel(std::max(220.f,b.Z-400.f),std::min(s.Span-220.f,b.Z+65.f)):
                hasard.reel(220.f,s.Span-220.f);
            const P p{hasard.reel(-105.f,105.f),hasard.reel(-95.f,95.f),z};
            if(!emplacementLibre(s,p))continue;
            bool occupe=false;
            for(int j=0;j<i;++j){
                const auto& a=s.PowerUps[j];
                occupe|=std::hypot(p.x-a.X,p.y-a.Y,p.z-a.Z)<128.;
            }
            if(occupe)continue;
            b.X=float(p.x);b.Y=float(p.y);b.Z=float(p.z);place=true;break;
        }
        if(place)++i;else s.PowerUps.RemoveAt(i);
    }
}
// Contrat de placement Infini : conserver les ravitaillements du premier
// profil ; les capsules nouvelles occupent uniquement le secteur suivant.
// Le tirage du type est indépendant du tirage de géométrie et de position.
inline void placerInfini(FRicocheyStageData& s,uint64_t graine,uint64_t section){
    if(section%6==1&&s.PowerUps.IsEmpty()){
        constexpr const char* types[]={"fog","ganja","shield"};
        infini::Tirage hasard{graine^(0xcf8bb52d160ef3e9ULL+section*0x157e7e9bcac85a61ULL)};
        FRicocheyPowerUpData objet;
        objet.Kind=types[hasard.entier(int(sizeof(types)/sizeof(*types)))];
        objet.Id=FString::Printf("derive-capsule-%s",*objet.Kind);
        objet.Z=935.f;
        s.PowerUps.Add(objet);
    }
    placer(s,graine,section);
}

}
