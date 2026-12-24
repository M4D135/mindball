#pragma once
#include "BalayageBilleMonde.hpp"
#include <limits>
#include <cassert>

// Banc QA : premier lot limité à un seul contour rectangulaire vertical,
// fermé et entièrement inclus dans le cadre. Même loi et maillage que
// le produit, mais transportés par les repères du volume témoin.
namespace sasmobilemonde {
using V=billemonde::V;
using volumecouloir::dot;
using volumecouloir::croix;
using billemonde::Triangle;
inline double norme(V v){return std::sqrt(dot(v,v));}
inline V procheSegment(V p,V a,V b){
    const auto e=b-a;
    const auto n=dot(e,e);
    return n==0.?a:a+e*std::clamp(dot(p-a,e)/n,0.,1.);
}
inline V procheTriangle(V p,Triangle m){
    const auto n=croix(m.b-m.a,m.c-m.a);
    const auto n2=dot(n,n);
    if(n2>0.){
        const auto q=p-n*(dot(p-m.a,n)/n2);
        if(dot(croix(m.b-m.a,q-m.a),n)>=0.&&dot(croix(m.c-m.b,q-m.b),n)>=0.&&
           dot(croix(m.a-m.c,q-m.c),n)>=0.)return q;
    }
    const auto a=procheSegment(p,m.a,m.b),b=procheSegment(p,m.b,m.c),c=procheSegment(p,m.c,m.a);
    const auto a2=dot(a-p,a-p),b2=dot(b-p,b-p),c2=dot(c-p,c-p);
    return a2<=b2&&a2<=c2?a:b2<=c2?b:c;
}
struct Ecart {
    V point;
    double distance=std::numeric_limits<double>::infinity();
};
struct Resultat {
    enum Type { Libre, Contact, Incertain } type=Libre;
    double premierPossible{},premierePreuve{},t{};
    V centre{},point{},normale{};
};

class Ascenseur {
    const volumecouloir::PoseBanc& pose;
    const float w,h;
    const double s;
    const FRicocheyGateData g;
    const FRicocheyHoleData fixe;
    double omega{},vitesseBord{};
    static FRicocheyHoleData compatible(const FRicocheyGateData& g,FVector2D monde){
        if(g.Holes.Num()!=1||g.bBreakable||!g.bOpaque)
            throw std::invalid_argument("Le banc ne reçoit qu'une dalle opaque à contour unique");
        const auto& brut=g.Holes[0];
        if(brut.Shape!="rect"||brut.Mode!="slider"||brut.Axis!="y"||brut.Rotation!=0.f||
           !(brut.Period>0.)||!(std::isfinite(brut.Phase)))
            throw std::invalid_argument("Ce banc ne traite qu'un ascenseur vertical rectangulaire");
        const auto o=FRicocheyLevelPack::AdaptOpeningToWorld(brut,monde);
        if(!(std::abs(o.X)+o.Width*.5<monde.X-1.&&
             std::abs(o.Y)+std::abs(o.Amplitude)+o.Height*.5<monde.Y-1.))
            throw std::invalid_argument("Le contour mobile doit rester entièrement dans la paroi");
        return o;
    }
public:
    Ascenseur(const volumecouloir::PoseBanc& p,float w_,float h_,double s_,FRicocheyGateData porte)
        :pose(p),w(w_),h(h_),s(s_),g(std::move(porte)),fixe(compatible(g,{w,h})){
        omega=2.*std::numbers::pi_v<float>/g.Holes[0].Period;
        vitesseBord=std::abs(fixe.Amplitude)*omega;
    }
    double front()const{return s;}
    float demiLargeur()const{return w;}
    float demiHauteur()const{return h;}
    float epaisseur()const{return std::clamp(g.Thickness,40.f,700.f);}
    double vitesseMax()const{return vitesseBord;}
    const FRicocheyHoleData& porteOriginale()const{return g.Holes[0];}
    FRicocheyHoleData ouverture(double temps)const{
        return FRicocheyLevelPack::EffectiveOpening(g.Holes[0],float(temps),{w,h});
    }
    auto maillage(double t)const{
        return volumecouloir::porte(pose,w,h,epaisseur(),s,{ouverture(t)});
    }
    std::vector<Triangle> triangles(double t)const{
        std::vector<Triangle> m;
        billemonde::ajouter(m,maillage(t));
        assert(m.size()>10);return m;
    }
    bool peutToucher(V a,V b,double r)const{
        double lo=std::numeric_limits<double>::infinity(),hi=-lo;
        for(double profondeur:{front(),front()+epaisseur()}){
            const auto f=pose(profondeur);
            for(double x:{-w,w})for(double y:{-h,h}){
                const auto z=f.placer(x,y).z;
                lo=std::min(lo,z);hi=std::max(hi,z);
            }
        }
        // L'extérieur de la dalle et ses sommets aux deux extrémités
        // contiennent tous les sommets du contour quel que soit t.
        return std::min(a.z,b.z)<hi+r+.001&&std::max(a.z,b.z)>lo-r-.001;
    }
    V vitesseMatiere(V p,double temps)const{
        const auto trou=ouverture(temps);
        // Les faces de devant/derrière ne se translatent pas ; seule
        // la lèvre/paroi intérieure verticale est mobile. En courbe
        // horizontale, son y reste un plan fixe dans x et z.
        const auto coin=std::abs(std::abs(p.y-trou.Y)-trou.Height*.5);
        const auto eps=4.*std::numeric_limits<float>::epsilon()*std::max(1.,std::abs(p.y));
        return coin<=eps?V{0.,vitesseLevre(temps),0.}:V{};
    }
    Ecart mesurer(V p,double t)const{
        Ecart e;
        for(const auto& tri:triangles(t)){
            const auto v=procheTriangle(p,tri);
            const auto d=norme(v-p);
            if(d<e.distance)e={v,d};
        }
        return e;
    }
    double vitesseLevre(double t)const{
        return fixe.Amplitude*omega*std::cos(omega*t+g.Holes[0].Phase);
    }
    bool quitteFaceAvant(V a,V b,double r)const{
        const auto f=pose(front());
        // Uniquement le plan avant rectiligne qualifié. Toute matière de
        // la porte se trouve en aval de ce plan, quelle que soit sa phase.
        const auto n=volumecouloir::avant(f);
        const auto suite=pose(front()+epaisseur());
        if(n.x!=0.||n.y!=0.||n.z!=1.)return false;
        const auto z=float(f.origine.z);
        for(double x:{-w,w})for(double y:{-h,h})
            if(float(suite.placer(x,y).z)<z)return false;
        const auto erreur=32.*std::numeric_limits<double>::epsilon()*std::max(1.,std::abs(a.z));
        return a.z<=z-r+erreur&&b.z<a.z;
    }
    // Cas de séparation justifié pour la face haute de l'ouverture
    // en virage horizontal : elle reste une plane Y=constante. Les
    // deux plans du sas et les flancs sont hors de portée de la bille
    // pendant tout le petit reste du pas. Pas de longueur de grâce.
    bool quitteLevreHaute(V a,V b,double debut,double fin,double r)const{
        if(!(fin>debut)||!(b.y-a.y>vitesseMax()*(fin-debut)))return false;
        const auto fa=pose(front()),fb=pose(front()+epaisseur());
        constexpr V vertical{0,1,0};
        if(norme(fa.y-vertical)>1e-8||norme(fb.y-vertical)>1e-8)return false;
        const auto ouverture0=ouverture(debut);
        const auto bord=ouverture0.Y-ouverture0.Height*.5;
        const auto eps=4.*std::numeric_limits<float>::epsilon()*std::max(1.,std::abs(a.y));
        if(std::abs(a.y-bord-r)>eps||mesurer(a,debut).distance<r-1e-8)return false;
        // Distance aux faces avant/arrière. Le segment est affine, les
        // extrêmes d'un produit scalaire sont à ses deux extrémités.
        if(std::min(dot(a-fa.origine,volumecouloir::avant(fa)),dot(b-fa.origine,volumecouloir::avant(fa)))<=r||
           std::min(dot(fb.origine-a,volumecouloir::avant(fb)),dot(fb.origine-b,volumecouloir::avant(fb)))<=r)
            return false;
        // Les coins et le chanfrein n'interviennent pas ici : ne garder
        // que la moitié centrale de la largeur projetée entre les deux
        // repères. C'est une borne de domaine, pas la loi de collision.
        const auto xg=ouverture0.X-ouverture0.Width*.25,xd=ouverture0.X+ouverture0.Width*.25;
        if(std::min(a.x,b.x)<std::max(fa.placer(xg,0.).x,fb.placer(xg,0.).x)+r||
           std::max(a.x,b.x)>std::min(fa.placer(xd,0.).x,fb.placer(xd,0.).x)-r)return false;
        return std::max(a.y,b.y)+r<fixe.Y-std::abs(fixe.Amplitude)+fixe.Height*.5;
    }
    Resultat balayage(V p,V v,double debut,double fin,double rayon)const{
        if(!(fin>debut)||!(rayon>0.)||!std::isfinite(debut)||!std::isfinite(fin))
            return {Resultat::Incertain};
        // Déplacer verticalement les deux lèvres d'une ouverture interne
        // change l'ensemble matériel du même déplacement au plus. Dans
        // chaque plan d'extrémité, le cadre externe reste fixe ; chaque
        // triangle du manche interpole les sommets effectivement
        // translatés. Le repère transversal est un isomètre à s fixé.
        const auto L=norme(v)+vitesseMax();
        if(!(L>0.)||!std::isfinite(L))return {Resultat::Incertain};
        // Enveloppe numérique des évaluations float du temps et des
        // coordonnées de porte projetées vers les triangles de rendu.
        const auto normePosition=norme(p)+L*(fin-debut)+std::abs(front())+epaisseur()+w+h;
        const auto eps=4.*std::numeric_limits<float>::epsilon()*
            (normePosition+vitesseMax()*std::max(std::abs(debut),std::abs(fin)));
        const double precision=eps/L;
        if(mesurer(p,debut).distance<rayon-eps)return {Resultat::Incertain};
        const auto centre=[&](double t){return p+v*(t-debut);};
        const auto distance=[&](double t){return mesurer(centre(t),t).distance;};
        double possible=std::numeric_limits<double>::infinity(),prouve=possible;
        unsigned noeuds=0;
        auto inspecter=[&](auto&& recurse,double a,double b)->void{
            if(std::isfinite(prouve)||noeuds++>8192)return;
            const auto m=(a+b)*.5;
            const auto gap=distance(m)-rayon;
            if(gap>L*(b-a)*.5+eps)return;
            if(b-a<=precision){
                possible=std::min(possible,a);
                if(gap< -eps)prouve=m;
                else if(distance(b)<rayon-eps)prouve=b;
                return;
            }
            recurse(recurse,a,m);recurse(recurse,m,b);
        };
        inspecter(inspecter,debut,fin);
        if(noeuds>8192)return {Resultat::Incertain,possible,prouve};
        if(!std::isfinite(possible))return {};
        if(!std::isfinite(prouve))return {Resultat::Incertain,possible,prouve};
        // La preuve doit isoler le premier contact à moins de 0,10 cm
        // de mouvement relatif maximal (ce n'est pas une tolérance de
        // pénétration). Sinon, ne jamais sauter sur une preuve plus tardive.
        if(L*(prouve-possible)>.1)return {Resultat::Incertain,possible,prouve};
        // La première rencontre est bornée, pas devinée entre les deux
        // images. Le résultat conserve l'intervalle de certification.
        auto a=possible,b=prouve;
        for(int i=0;i<32;++i){
            const auto m=(a+b)*.5;
            if(distance(m)<rayon)b=m;else a=m;
        }
        const auto m=mesurer(centre(a),a);
        return {Resultat::Contact,possible,prouve,a,centre(a),m.point,(centre(a)-m.point)*(1./m.distance)};
    }
};
}
