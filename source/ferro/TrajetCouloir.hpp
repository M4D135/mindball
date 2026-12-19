#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <numbers>
#include <stdexcept>
#include <vector>

// Un prototype de plongement en volume, sans changer l'espace physique FERRO.
// Coordonnées en cm. X droite, Y haut, S vers le fond (longueur de la ligne
// centrale, pas la coordonnée Z du monde).
namespace trajet_couloir {
struct V {
    double x{},y{},z{};
    constexpr V operator+(V v)const{return {x+v.x,y+v.y,z+v.z};}
    constexpr V operator-(V v)const{return {x-v.x,y-v.y,z-v.z};}
    constexpr V operator*(double k)const{return {x*k,y*k,z*k};}
    constexpr double dot(V v)const{return x*v.x+y*v.y+z*v.z;}
    constexpr V croix(V v)const{return {y*v.z-z*v.y,z*v.x-x*v.z,x*v.y-y*v.x};}
    double norme()const{return std::sqrt(dot(*this));}
};
struct Repere {
    V centre{}, droite{1,0,0}, haut{0,1,0}, avant{0,0,1};
    V monde(double x,double y)const{return centre+droite*x+haut*y;}
};
enum class Sens { droit,gauche,droite,haut,bas };
struct Curseur { std::size_t section{}; double s{}; };
struct Mouvement { Curseur arrivee; double reste{}; };
struct Local { double x{},y{},s{}; };

class Trajet {
    struct Section {Repere entree; double depart{}, longueur{}, angle{}; Sens sens{};};
    std::vector<Section> sections;
    Repere bout;
    double total{},demiX,demiY;
    static constexpr double douceur(double u){return u*u*u*(10.+u*(-15.+6.*u));}
    static constexpr double margeJacobian=.45; // garde un domaine tubulaire large
    static bool horizontal(Sens s){return s==Sens::gauche||s==Sens::droite;}
    static Repere etat(const Section& q,double s){
        const double u=s/q.longueur;
        if(q.angle==0.)return {q.entree.centre+q.entree.avant*s,q.entree.droite,q.entree.haut,q.entree.avant};
        const auto transversal=horizontal(q.sens)?q.entree.droite:q.entree.haut;
        // Sixteen-point Gauss–Legendre. Integrating a unit tangent (dθ/ds
        // nul aux bouts) defines arc-length without a chord/angle alias.
        constexpr std::array<double,8> noeuds{{.09501250983763744,.2816035507792589,.4580167776572274,.6178762444026437,
                                               .755404408355003,.8656312023878317,.9445750230732326,.9894009349916499}};
        constexpr std::array<double,8> poids{{.1894506104550685,.1826034150449236,.1691565193950025,.1495959888165767,
                                              .1246289712555339,.0951585116824928,.0622535239386479,.0271524594117541}};
        double f=0.,t=0.;
        for(std::size_t k=0;k<noeuds.size();++k)for(double signe:{-1.,1.}){
            const double angle=q.angle*douceur(u*.5*(1.+signe*noeuds[k]));
            f+=poids[k]*std::cos(angle);t+=poids[k]*std::sin(angle);
        }
        const double theta=q.angle*douceur(u), c=std::cos(theta), b=std::sin(theta);
        Repere r{q.entree.centre+(q.entree.avant*f+transversal*t)*(s*.5),
                 q.entree.droite,q.entree.haut,q.entree.avant*c+transversal*b};
        if(horizontal(q.sens))r.droite=transversal*c-q.entree.avant*b;
        else r.haut=transversal*c-q.entree.avant*b;
        return r;
    }
public:
    explicit Trajet(double demiLargeur,double demiHauteur):demiX(demiLargeur),demiY(demiHauteur){
        if(!std::isfinite(demiX)||!std::isfinite(demiY)||demiX<=0.||demiY<=0.)
            throw std::invalid_argument("Demi-dimensions de couloir invalides");
    }
    void ajouter(double longueur,Sens sens,double angleDeg=0.){
        if(!std::isfinite(longueur)||longueur<=0.||!std::isfinite(angleDeg)||
           !std::isfinite(total+longueur)||total+longueur<=total||
           (sens==Sens::droit?angleDeg!=0.:(angleDeg<=0.||angleDeg>90.)))
            throw std::invalid_argument("Section de couloir invalide");
        const double angle=angleDeg*std::numbers::pi/180.;
        const double demi=horizontal(sens)?demiX:demiY;
        // ∂ monde / ∂s = (1 - coordonnée * θ') Avant. La dérivée
        // maximale du profil quintique est 15/8; éviter un mur intérieur
        // replié ou un volume singulier avant même d'ajouter la section.
        if(1.875*angle/longueur*demi>margeJacobian)
            throw std::invalid_argument("Virage trop serré pour sa section");
        const double signe=sens==Sens::gauche||sens==Sens::bas?-1.:1.;
        Section q{bout,total,longueur,signe*angle,sens};
        const auto fin=etat(q,longueur);
        sections.push_back(q);bout=fin;total+=longueur;
    }
    std::size_t nombre()const{return sections.size();}
    double courbureMax()const{
        double k=0.;
        for(const auto& section:sections)k=std::max(k,1.875*std::abs(section.angle)/section.longueur);
        return k;
    }
    double longueur()const{return total;}
    double longueur(std::size_t section)const{return sections.at(section).longueur;}
    double abscisse(Curseur c)const{
        const auto& q=sections.at(c.section);
        if(!std::isfinite(c.s)||c.s<0.||c.s>q.longueur)throw std::invalid_argument("Curseur hors section");
        return q.depart+c.s;
    }
    Repere repere(Curseur c)const{(void)abscisse(c);return etat(sections[c.section],c.s);}
    Curseur situer(double s)const{
        if(sections.empty()||!std::isfinite(s)||s<0.||s>total)throw std::invalid_argument("Abscisse hors trajet");
        if(s==total)return {sections.size()-1,sections.back().longueur};
        const auto it=std::upper_bound(sections.begin(),sections.end(),s,
            [](double a,const Section& b){return a<b.depart;});
        const auto i=std::size_t(it-sections.begin()-1);
        return {i,s-sections[i].depart}; // à un raccord, section suivante
    }
    Mouvement avancer(Curseur depuis,double delta)const{
        const auto demande=abscisse(depuis)+delta;
        if(!std::isfinite(demande))throw std::invalid_argument("Pas de couloir invalide");
        const auto arrivee=std::clamp(demande,0.,total);
        return {situer(arrivee),demande-arrivee};
    }
    // Ne jamais choisir arbitrairement une portion d'un circuit qui revient
    // près de lui-même. L'appelant fournit la section et une fenêtre déjà
    // connues (par ex. entre deux poses d'une balle). En dehors : pas de pose.
    std::optional<Local> local(V monde,std::size_t section,double bas,double haut)const{
        const auto& q=sections.at(section);
        if(!std::isfinite(monde.x)||!std::isfinite(monde.y)||!std::isfinite(monde.z)||
           !std::isfinite(bas)||!std::isfinite(haut)||bas<0.||haut>q.longueur||bas>haut)return {};
        auto ecart=[&](double s){
            const auto r=etat(q,s);
            return (monde-r.centre).dot(r.avant);
        };
        constexpr double eps=1e-7;
        if(ecart(bas)<-eps||ecart(haut)>eps)return {};
        for(int i=0;i<48;++i){
            const auto s=(bas+haut)*.5;
            if(ecart(s)>0)bas=s;else haut=s;
        }
        const double s=(bas+haut)*.5;
        const auto r=etat(q,s);
        const auto v=monde-r.centre;
        const double x=v.dot(r.droite), y=v.dot(r.haut);
        if(std::abs(x)>demiX+eps||std::abs(y)>demiY+eps||std::abs(v.dot(r.avant))>eps)return {};
        return Local{x,y,s};
    }
};
}
