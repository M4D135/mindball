#pragma once
#include "VolumeBrique.hpp"
#include "BornesMouvement.hpp"
#include <optional>

namespace brique_mobile {
using volume_obstacle::P;
using volume_brique::produit;
struct Contact {double fraction;float temps;P point;FVector2D centre;};
struct Resultat {std::optional<Contact> contact;unsigned intervalles=0,parites=0;bool bordIncertain=false;};

inline bool peutContenir(P a,P b,double delta){
    // Plans-support prudents, calculés sur les sommets de la vraie
    // brique. C'est uniquement un rejet rapide, jamais une collision.
    struct Plan {P n;double d;};
    static const auto plans=[](){
        std::array<Plan,26> p{};
        unsigned i=0;
        for(int x=-1;x<=1;++x)for(int y=-1;y<=1;++y)for(int z=-1;z<=1;++z){
            if(!x&&!y&&!z)continue;
            const double k=1./std::hypot(double(x),double(y),double(z));
            const P n{x*k,y*k,z*k};
            double d=-1.;
            for(const auto& v:volume_brique::SommetsBruts)
                d=std::max(d,produit(n,{v[0]*1.e-6,v[1]*1.e-6,v[2]*1.e-6}));
            p[i++]={n,d+4.e-6};
        }
        return p;
    }();
    double lo=0.,hi=1.;
    for(const auto& [n,d]:plans){
        const double x=produit(n,a)-d-delta,y=produit(n,b)-d-delta;
        if(x>0.&&y>0.)return false;
        if(x<=0.&&y<=0.)continue;
        const double t=x/(x-y);
        if(x>0.)lo=std::max(lo,t);else hi=std::min(hi,t);
        if(lo>hi)return false;
    }
    return true;
}

template<class Enveloppe,class Contient>
inline Resultat rechercher(const FRicocheyObstacleData& o,FVector2D monde,double zCentre,
                         P a,P b,double t0,double t1,double debut,double fin,
                         bool fixeAdmis,Enveloppe enveloppe,Contient contient){
    using volume_obstacle::local;
    Resultat r;
    const bool horizontal=o.Mode=="move_x",vertical=o.Mode=="move_y",allerRetour=o.Mode=="move_ab";
    const bool fixe=fixeAdmis&&o.Mode=="fixed";
    if((!horizontal&&!vertical&&!allerRetour&&!fixe)||o.Width<=0.||o.Height<=0.||o.Depth<=0.||!(t0<=t1)||!(debut<=fin))return r;
    const auto absolu=[&](double u){return P{std::lerp(a.x,b.x,u),std::lerp(a.y,b.y,u),std::lerp(a.z,b.z,u)};};
    const auto temps=[&](double u){return float(std::lerp(t0,t1,u));};
    const auto centre=[&](double u){return FRicocheyLevelPack::EffectiveObstacleCenter(o,temps(u),monde);};
    constexpr unsigned maxParites=24,maxIntervalles=64;
    const auto interieur=[&](double f){
        const auto point=absolu(f);
        const auto c=centre(f);
        const auto p=local(o,c,zCentre,point);
        if(!enveloppe(p,p,0.))return false;
        if(r.parites>=maxParites){r.bordIncertain=true;return false;}
        ++r.parites;
        if(!contient(p))return false;
        r.contact=Contact{f,temps(f),point,c};
        return true;
    };
    if(a.x==b.x&&a.y==b.y&&a.z==b.z){
        interieur(fin); // un placement, pas un trajet temporel
        return r;
    }
    const double amplitude=std::abs(o.Amplitude)*(horizontal&&o.Kind!="brique-prisme"?monde.X/360.:1.);
    double vMax=fixe?0.:amplitude*std::abs(o.Speed);
    double e=fixe?0.:24.*std::numeric_limits<float>::epsilon()
        *(amplitude*(1.+std::abs(o.Speed)*std::max(std::abs(t0),std::abs(t1))+std::abs(o.Phase))+(horizontal?monde.X:monde.Y)+1.);
    if(allerRetour){
        const auto bornes=mouvement::allerRetour(o,monde,std::max(std::abs(t0),std::abs(t1)));
        if(!bornes)return r;
        vMax=bornes->vitesse;e=bornes->erreur;
    }
    const double axe=std::min({double(o.Width),double(o.Height),double(o.Depth)});
    if(!std::isfinite(vMax)||!std::isfinite(e))return r;
    const auto chercher=[&](const auto& soi,double u,double v,unsigned niveau)->bool{
        if(r.intervalles>=maxIntervalles||r.parites>=maxParites){r.bordIncertain=true;return false;}
        ++r.intervalles;
        const double m=(u+v)*.5;
        const auto c=centre(m);
        // Lipschitz du déplacement clampé. La rotation inverse conserve les
        // distances avant la mise à l'échelle par la plus petite dimension.
        const double delta=(vMax*(t1-t0)*(v-u)*.5+e)/axe;
        if(!enveloppe(local(o,c,zCentre,absolu(u)),local(o,c,zCentre,absolu(v)),delta))return false;
        if(interieur(u)||interieur(m))return true;
        if(niveau==8){
            if(interieur(v))return true;
            r.bordIncertain=true;return false;
        }
        return soi(soi,u,m,niveau+1)||soi(soi,m,v,niveau+1);
    };
    chercher(chercher,debut,fin,0);
    return r;
}
inline Resultat balayer(const FRicocheyObstacleData& o,FVector2D monde,double zCentre,
                         P a,P b,double t0,double t1,double debut=0.,double fin=1.){
    return rechercher(o,monde,zCentre,a,b,t0,t1,debut,fin,false,peutContenir,volume_brique::dedans);
}

}
