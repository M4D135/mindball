#pragma once
#include "BornesMouvement.hpp"
#include <limits>
#include <optional>

namespace sphere_mobile {
using volume_obstacle::P;
struct Contact {double fraction;float temps;P point;FVector2D centre;};
struct Resultat {std::optional<Contact> contact;unsigned intervalles=0;bool bordIncertain=false;};

inline Resultat balayer(const FRicocheyObstacleData& o,FVector2D monde,double zCentre,
                         P a,P b,double t0,double t1,double debut=0.,double fin=1.){
    using namespace volume_obstacle;
    Resultat r;
    const bool horizontal=o.Mode=="move_x",vertical=o.Mode=="move_y",allerRetour=o.Mode=="move_ab";
    if((!horizontal&&!vertical&&!allerRetour)||o.Width<=0.||o.Height<=0.||o.Depth<=0.||t0>t1||debut>fin)return r;
    const auto absolu=[&](double u){return P{std::lerp(a.x,b.x,u),std::lerp(a.y,b.y,u),std::lerp(a.z,b.z,u)};};
    const auto temps=[&](double u){return float(std::lerp(t0,t1,u));};
    const auto centre=[&](double u){return FRicocheyLevelPack::EffectiveObstacleCenter(o,temps(u),monde);};
    const auto interieur=[&](double f){
        const auto point=absolu(f);
        const auto c=centre(f);
        const auto p=local(o,c,zCentre,point);
        if(coupe(Forme::sphere,p,p)){
            r.contact=Contact{f,temps(f),point,c};
            return true;
        }
        return false;
    };
    if(a.x==b.x&&a.y==b.y&&a.z==b.z){
        // Un service est un placement au temps final. Ne pas l'interdire
        // au motif que sa position vide était occupée plus tôt ce tick.
        interieur(fin);
        return r;
    }
    // La scène adapte le mouvement horizontal au gabarit, mais
    // le déplacement vertical garde son amplitude en unités du monde.
    const double amplitude=std::abs(o.Amplitude)*(horizontal&&o.Kind!="brique-prisme"?monde.X/360.:1.);
    const double demiMonde=horizontal?monde.X:monde.Y;
    double vMax=amplitude*std::abs(o.Speed);
    const double plusPetitAxe=std::min({double(o.Width),double(o.Height),double(o.Depth)});
    const double tMax=std::max(std::abs(t0),std::abs(t1));
    double erreur = 24.*std::numeric_limits<float>::epsilon()
        *(amplitude*(1.+std::abs(o.Speed)*tMax+std::abs(o.Phase))+demiMonde+1.);
    if(allerRetour){
        const auto bornes=mouvement::allerRetour(o,monde,tMax);
        if(!bornes)return r;
        vMax=bornes->vitesse;erreur=bornes->erreur;
    }
    // Le déplacement du centre autour du milieu est borné par
    // vMax*dt/2 (+ marge float). La dilatation homothétique contient la
    // vraie forme déplacée : le maillage normalisé contient la boule de
    // rayon 0,499. Seul un vrai point intérieur à son temps peut retirer
    // un rebond; une bande incertaine garde le comportement existant.
    const auto chercher=[&](const auto& soi,double u,double v,unsigned niveau)->bool{
        if(r.intervalles==192){r.bordIncertain=true;return false;}
        ++r.intervalles;
        const double m=(u+v)*.5;
        const auto c=centre(m);
        const double delta=(vMax*(t1-t0)*(v-u)*.5+erreur)/plusPetitAxe;
        const double e=1./(1.+(delta+4.e-6)/.499);
        const auto corde=[&](double f){
            const auto p=local(o,c,zCentre,absolu(f));
            return P{p.x*e,p.y*e,p.z*e};
        };
        if(!coupe(Forme::sphere,corde(u),corde(v)))return false;
        if(interieur(u))return true;
        if(interieur(m)){
            // Affiner un passage confirmé, sans prétendre qu'un coin
            // temporel antérieur non résolu n'aurait pas pu le précéder.
            double gauche=u,droite=m;
            for(int i=0;i<13;++i){
                const double essai=(gauche+droite)*.5;
                if(interieur(essai))droite=essai;
                else gauche=essai;
            }
            return true;
        }
        if(niveau==12){
            if(interieur(v))return true;
            r.bordIncertain=true;
            return false;
        }
        return soi(soi,u,m,niveau+1)||soi(soi,m,v,niveau+1);
    };
    chercher(chercher,debut,fin,0);
    return r;
}
}
