#pragma once
#include "VolumeBrique.hpp"

// La corde est exprimée dans les axes de la caisse. Repasser en cm
// avant de mesurer les distances pour garder une bille sphérique.
namespace bille_tenue {
using namespace volume_brique;
inline P plus(P a,P b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
inline P fois(P p,double k){return {p.x*k,p.y*k,p.z*k};}
inline double carre(P p){return produit(p,p);}
inline double pointSegment(P p,P a,P d){
    const P w=moins(p,a);
    const double t=carre(d)>0.?std::clamp(produit(w,d)/carre(d),0.,1.):0.;
    return carre(moins(w,fois(d,t)));
}
// Distance de deux segments. Le minimum est sur une extrémité ou sur
// la perpendiculaire commune lorsque ses deux pieds sont intérieurs.
inline bool procheArete(P a,P b,P u,P v,double r2){
    const P d=moins(b,a),e=moins(v,u);
    if(pointSegment(a,u,e)<r2||pointSegment(b,u,e)<r2||
       pointSegment(u,a,d)<r2||pointSegment(v,a,d)<r2)return true;
    const P n=croise(d,e),w=moins(u,a);
    const double k=carre(n);
    if(k<=0.)return false;
    const double s=produit(croise(w,e),n),t=produit(croise(w,d),n);
    return s>0.&&s<k&&t>0.&&t<k&&produit(w,n)*produit(w,n)<r2*k;
}
inline bool procheFace(P a,P b,const Face& f,double r2){
    const P n=croise(f.u,f.v);
    const double k=carre(n);
    const auto projection=[&](P p){
        const P w=moins(p,f.a);
        if(k<=0.||produit(w,n)*produit(w,n)>=r2*k)return false;
        const double s=produit(croise(w,f.v),n),t=produit(croise(f.u,w),n);
        return s>=0.&&t>=0.&&s+t<=k;
    };
    if(projection(a)||projection(b))return true;
    const double t=intersection(a,moins(b,a),f);
    if(t>=0.&&t<=1.)return true;
    const P u=plus(f.a,f.u),v=plus(f.a,f.v);
    return procheArete(a,b,f.a,u,r2)||procheArete(a,b,u,v,r2)||procheArete(a,b,v,f.a,r2);
}
inline bool longe(const FRicocheyObstacleData& o,P a,P b,double rayon){
    // Garder les tirs licites devant ou derrière la dalle. Seule la
    // partie du trajet à hauteur de la matière est contrôlée ici.
    if(std::max(a.z,b.z)<-.5||std::min(a.z,b.z)>.5)return false;
    if(a.z>b.z)std::swap(a,b);
    const P d=moins(b,a),depart=a;
    if(a.z<-.5)a=plus(depart,fois(d,(-.5-depart.z)/d.z));
    if(b.z>.5)b=plus(depart,fois(d,(.5-depart.z)/d.z));
    const auto cm=[&](P p){return P{p.x*o.Width,p.y*o.Height,p.z*o.Depth};};
    a=cm(a);b=cm(b);
    if(std::min(a.x,b.x)>o.Width*.5+rayon||std::max(a.x,b.x)<-o.Width*.5-rayon||
       std::min(a.y,b.y)>o.Height*.5+rayon||std::max(a.y,b.y)<-o.Height*.5-rayon)return false;
    const double limite=rayon-.0001; // tangence libre, arrondi de la visée float
    for(const auto& f:maillage())
        if(procheFace(a,b,{cm(f.a),cm(f.u),cm(f.v)},limite*limite))return true;
    return false;
}
}
