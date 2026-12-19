#pragma once
#include "AscenseurVolumeRecette.hpp"
#include <limits>

// Qualification isolée : la navette est un œil/coque de sécurité
// sphérique et une vraie raquette orientée de 210×210×8 cm. Ce fichier
// ne change ni l'état ni les événements d'une bille en vol.
namespace navetteascenseur {
using sasmobilemonde::V;
using sasmobilemonde::norme;
using billemonde::Triangle;
using volumecouloir::dot;
using volumecouloir::croix;
inline constexpr double rayonCoque=18., demiRaquette=105., demiEpaisseur=4., decalage=382.;
struct Position {double s{},x{},y{};};
struct Pose {
    V coque{};
    volumecouloir::Repere raquette;
};
inline Pose poser(const volumecouloir::PoseBanc& piste,Position p){
    auto f=piste(p.s+decalage);
    f.origine=f.placer(p.x,p.y);
    return {piste(p.s).origine,f};
}
// Séparateur exact triangle–boîte orientée à une pose donnée. Si une
// direction sépare, sa marge positive est une borne INF de distance
// physique. Une boîte grossie ou enveloppante n'est pas le collider.
inline double margeBoite(const volumecouloir::Repere& r,Triangle m){
    const V dirs[]{r.x,r.y,volumecouloir::avant(r)};
    const V edges[]{m.b-m.a,m.c-m.b,m.a-m.c};
    const V p[]{m.a-r.origine,m.b-r.origine,m.c-r.origine};
    double max=-std::numeric_limits<double>::infinity();
    const auto essayer=[&](V axe){
        const auto n=norme(axe);
        if(n<1.e-12)return;
        axe=axe*(1./n);
        const auto ar=demiRaquette*(std::abs(dot(axe,dirs[0]))+std::abs(dot(axe,dirs[1])))+
            demiEpaisseur*std::abs(dot(axe,dirs[2]));
        const auto a=dot(p[0],axe),b=dot(p[1],axe),c=dot(p[2],axe);
        max=std::max(max,std::max(std::min({a,b,c})-ar,-ar-std::max({a,b,c})));
    };
    for(auto dir:dirs)essayer(dir);
    essayer(croix(edges[0],edges[1]));
    for(auto dir:dirs)for(auto edge:edges)essayer(croix(dir,edge));
    return max;
}
enum class Corps { Coque, Raquette };
struct Mesure {double marge;Corps corps;};
inline Mesure marge(const Pose& p,const std::vector<Triangle>& tris){
    Mesure m{std::numeric_limits<double>::infinity(),Corps::Coque};
    for(const auto& tri:tris){
        const auto coque=norme(sasmobilemonde::procheTriangle(p.coque,tri)-p.coque)-rayonCoque;
        if(coque<m.marge)m={coque,Corps::Coque};
        const auto raquette=margeBoite(p.raquette,tri);
        if(raquette<m.marge)m={raquette,Corps::Raquette};
    }
    return m;
}
enum class Type { Libre, Bord, Pincement, Incertain };
struct Resultat {
    Type type=Type::Libre;Corps corps=Corps::Coque;
    double dernierLibre{},preuve{};
    Position realisee{};
};
inline Resultat avancer(const volumecouloir::PoseBanc& piste,const sasmobilemonde::Ascenseur& porte,
                        Position debut,Position fin,double a,double b){
    const auto valide=[&](Position p){
        return std::isfinite(p.s)&&std::isfinite(p.x)&&std::isfinite(p.y)&&p.s>=0.&&
               p.s+decalage<=piste.trajet.longueur();
    };
    if(!(b>a)||!std::isfinite(a)||!std::isfinite(b)||!valide(debut)||!valide(fin))
        return {Type::Incertain,Corps::Coque,a,a,debut};
    const auto q=[&](double t){
        const auto u=(t-a)/(b-a);
        return Position{std::lerp(debut.s,fin.s,u),std::lerp(debut.x,fin.x,u),std::lerp(debut.y,fin.y,u)};
    };
    const auto d=[&](double t){return marge(poser(piste,q(t)),porte.triangles(t));};
    const auto ds=std::abs(fin.s-debut.s)/(b-a);
    const auto vers=std::hypot(fin.x-debut.x,fin.y-debut.y)/(b-a);
    const auto k=piste.trajet.courbureMax();
    const auto offset=std::max(std::abs(fin.x),std::abs(debut.x))+std::max(std::abs(fin.y),std::abs(debut.y));
    // |v d'un point du plateau| : translation de la ligne centrale,
    // support des deux axes transportés et translation de visée.
    // Les treize axes SAT ne sont utilisés qu'à l'instant échantillonné ;
    // on réutilise leur direction fixe comme certificat en intervalle,
    // avec cette enveloppe de mouvement, jamais leur dérivée.
    const auto L=ds*(1.+k*(offset+2.*demiRaquette+demiEpaisseur))+vers+porte.vitesseMax();
    const auto eps=4.*std::numeric_limits<float>::epsilon()*
        (std::abs(debut.s)+decalage+std::abs(porte.front())+porte.epaisseur()+600.+
         porte.vitesseMax()*std::max(std::abs(a),std::abs(b)));
    if(d(a).marge< -eps||!(L>0.))return {Type::Incertain,Corps::Coque,a,a,debut};
    const auto resolution=eps/L;
    double possible=std::numeric_limits<double>::infinity(),preuve=possible;
    Corps corps=Corps::Coque;
    unsigned noeuds=0;
    auto visiter=[&](auto&& self,double g,double h)->void{
        if(std::isfinite(preuve)||noeuds++>8192)return;
        const auto t=(g+h)*.5;
        auto m=d(t);
        if(m.marge>L*(h-g)*.5+eps)return;
        if(h-g<=resolution){
            possible=std::min(possible,g);
            if(m.marge< -eps){preuve=t;corps=m.corps;}
            else if((m=d(h)).marge< -eps){preuve=h;corps=m.corps;}
            return;
        }
        self(self,g,t);self(self,t,h);
    };
    visiter(visiter,a,b);
    if(noeuds>8192)return {Type::Incertain,corps,a,a,debut};
    if(!std::isfinite(possible))return {Type::Libre,corps,b,b,fin};
    if(!std::isfinite(preuve)||L*(preuve-possible)>.1)
        return {Type::Incertain,corps,a,a,debut};
    // Ne jamais consommer le morceau qui a perdu sa preuve de liberté.
    // Si la porte vient au corps immobile, appeler cela un pincement,
    // pas un échec silencieux ni une avance de l'horloge de jeu.
    const auto cause=ds==0.&&vers==0.?Type::Pincement:Type::Bord;
    return {cause,corps,possible,preuve,q(possible)};
}
enum class Signal { Bord, Perte, Suspendu };
struct Notification {Signal genre;double temps;Position dernierePose;};
// Politique explicite du banc, indépendante de la simulation de bille.
// Bord = commande retenue jusqu'à relâchement. Pincement = perte réelle
// du vaisseau du défi ; aucune réapparition automatique ni téléportation.
class Tentative {
    const volumecouloir::PoseBanc& piste;
    const sasmobilemonde::Ascenseur& porte;
    Position position;
    double heure;
    bool viseEnBut=false,perdue_=false,suspendue_=false;
    std::optional<Notification> signal_;
    bool avantTouteMatiere(Position p)const{
        const auto f=piste(porte.front()),sortie=piste(porte.front()+porte.epaisseur());
        const auto n=volumecouloir::avant(f);
        if(n.x!=0.||n.y!=0.||n.z!=1.)return false;
        const double z=float(f.origine.z);
        for(double x:{-porte.demiLargeur(),porte.demiLargeur()})
        for(double y:{-porte.demiHauteur(),porte.demiHauteur()})
            if(float(sortie.placer(x,y).z)<z)return false;
        const auto v=poser(piste,p);
        const auto r=v.raquette;
        const double extent=demiRaquette*(std::abs(r.x.z)+std::abs(r.y.z))+
             demiEpaisseur*std::abs(volumecouloir::avant(r).z);
        return std::max(v.coque.z+rayonCoque,r.origine.z+extent)<z;
    }
    void appliquerIssue(Resultat impact){
        position=impact.realisee;
        if(impact.type==Type::Pincement){
            perdue_=true;
            signal_=Notification{Signal::Perte,impact.preuve,position};
        }else if(impact.type==Type::Incertain){
            suspendue_=true;
            signal_=Notification{Signal::Suspendu,impact.dernierLibre,position};
        }
    }
public:
    Tentative(const volumecouloir::PoseBanc& p,const sasmobilemonde::Ascenseur& m,Position arrivee,double t)
        :piste(p),porte(m),position(arrivee),heure(t){}
    void pas(bool pousse){pas(pousse,position.x,position.y);}
    void pas(bool pousse,double x,double y){
        signal_.reset();
        const auto debut=heure;heure+=ascenseurrecette::dt;
        if(perdue_||suspendue_)return;
        if(!pousse)viseEnBut=false;
        if(!viseEnBut&&(pousse||x!=position.x||y!=position.y)){
            auto cible=position;cible.s+=double(pousse)*500.*ascenseurrecette::dt;
            cible.x=x;cible.y=y;
            const auto propose=avancer(piste,porte,position,cible,debut,heure);
            if(propose.type==Type::Libre){position=propose.realisee;return;}
            if(propose.type==Type::Bord){
                position=propose.realisee;
                // Un bord fixe devant n'est pas un pincement et ne
                // blesse pas la bille. Sur un bord mobile latéral, il
                // faut aussi certifier le reliquat de ce même pas.
                if(!avantTouteMatiere(position)){
                    const auto reste=avancer(piste,porte,position,position,propose.dernierLibre,heure);
                    appliquerIssue(reste);
                    if(signal_)return;
                }
                viseEnBut=true;
                signal_=Notification{Signal::Bord,propose.preuve,position};
                return;
            }
            appliquerIssue(propose);return;
        }
        // Un joueur déjà arrêté n'est pas invulnérable si la porte
        // continue de fermer sur sa raquette dans le vrai contour.
        if(!avantTouteMatiere(position))
            appliquerIssue(avancer(piste,porte,position,position,debut,heure));
    }
    bool perdue()const{return perdue_;}
    bool suspendue()const{return suspendue_;}
    const auto& signal()const{return signal_;}
    Position pose()const{return position;}
    double temps()const{return heure;}
};

}
