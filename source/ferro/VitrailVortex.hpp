#pragma once
#include "Scene.hpp"

// Optique géométrique du réacteur. Aucune modification du sas ou du vol.
namespace vitrailvortex {
constexpr int surface=16; // ferrures cockpit = 15, matériau Metal distinct
enum Famille { Aucune=0,Oeil=1,Pyramide=2,Piliers=3,Frequence=4 };
inline Famille vision(ERicocheyPowerUpKind genre){
    switch(fx::Effets::profilCapsule(genre).motif){
    case fx::Effets::Prisme:return Oeil;
    case fx::Effets::Rangee:return Pyramide;
    case fx::Effets::Orbites:return Piliers;
    default:return Frequence;
    }
}
// Une vision décorative ne naît que sur l'événement PowerUp du jeu.
// L'origine est attachée au tunnel ; elle ne suit jamais la caméra.
struct Collecte {
    bool active=false;
    uint64_t tick=0, tickCollecte=0;
    int index=0;
    float base=0,span=0;
    ERicocheyPowerUpKind genre=ERicocheyPowerUpKind::Other;
    void avancer(const Partie& j){
        using E=ERicocheySimEvent;
        const auto& a=j.etat();
        if(a.Tick<tick||(a.Stage!=index&&a.Stage!=index+1))active=false;
        if(active&&a.Stage!=index)base-=span;
        index=a.Stage;span=j.stage().Span;tick=a.Tick;
        for(const auto& e:j.evenements())if(e.Type==E::PowerUp){
            active=true;tickCollecte=a.Tick;base=float(a.Travel);genre=static_cast<ERicocheyPowerUpKind>(e.Aux);
        }
    }
    float dose(const fx::Effets& effets,bool confort) const{
        if(!active||confort||effets.capsuleSon!=genre)return 0.f;
        return effets.doseCapsule(confort);
    }
};
struct Point {float x=0,y=0,z=0;};
inline Point delta(Point a,Point b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline Point croix(Point a,Point b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline Point normale(Point d){
    const float l=std::sqrt(d.x*d.x+d.y*d.y+d.z*d.z);
    return l>1.e-7f?Point{d.x/l,d.y/l,d.z/l}:Point{1,0,0};
}
// Ce ne sont plus des symboles muraux. Chaque fragment est un petit
// volume fermé qui touche la face du *vrai* sas et se sépare du bord
// vers l'avant, à l'extérieur de l'enveloppe exacte du trou.
template<class Sommet>
std::vector<Sommet> maillage(Famille famille){
    std::vector<Sommet> mesh;
    auto facette=[&](Point a,Point b,Point c,float insert){
        const auto n=normale(croix(delta(b,a),delta(c,a)));
        for(auto p:{a,b,c})mesh.push_back({{p.x,p.y,p.z,10.f*float(famille)+insert},{n.x,n.y,n.z,.49f}});
    };
    constexpr float pi=3.14159265f;
    // Un prisme facetté, allongé le long du contour vivant de la porte.
    // Les cordes restent strictement hors du disque unité, validé par test.
    auto eclat=[&](float t,float longueur,float relief,float ecart,float code){
        const auto p=[&](float u,float r,float z){return Point{r*std::cos(u),r*std::sin(u),z};};
        const auto a=p(t-longueur,1.067f,-1.7f), b=p(t+longueur,1.067f,-1.7f);
        const auto c=p(t,1.070f+relief*.55f,ecart), d=p(t+.027f,1.075f+relief,ecart*.68f);
        facette(a,c,b,code);facette(a,b,d,1);facette(a,d,c,code);facette(b,c,d,0);
    };
    auto segment=[&](float angle,float longueur,float elevation,float z,int code){
        eclat(angle,longueur,elevation,z,float(code));
    };
    switch(famille){
        case Oeil:
            // Arc supérieur asymétrique et paupière basse. L'ouverture
            // elle-même demeure la « pupille », aucun emblème ajouté.
            for(float a:{.42f,.66f,.90f,2.28f,2.52f,2.76f})
                segment(a,.103f,.106f,-65.f-18.f*std::sin(a),2);
            for(float a:{3.58f,3.83f,4.08f,5.33f,5.58f,5.83f})
                segment(a,.095f,.074f,-34.f,0);
            break;
        case Pyramide:
            for(float a:{pi*.5f,pi*.5f-.25f,pi*.5f+.25f,pi*1.17f,pi*1.83f})
                segment(a,.115f,a==pi*.5f?.32f:.155f,a==pi*.5f?-113.f:-68.f,2);
            break;
        case Piliers:
            for(float sens:{-1.f,1.f})for(float a:{-.43f,-.215f,0.f,.215f,.43f}){
                const bool net=std::abs(a)>.31f;
                segment(sens<0?pi-a:a,.096f,net?.20f:.127f,net?-88.f:-61.f,net?3:2);
            }
            break;
        case Frequence:
            for(int i=0;i<9;++i){
                const float a=pi*.2f+float(i)*.28f,pulse=std::sin(float(i)*.56f);
                segment(a,.087f,.08f+.065f*pulse,-43.f-35.f*pulse,i%3?0:3);
            }
            break;
        default:break;
    }
    return mesh;
}
struct Appui {const scene::PorteActive* porte=nullptr;float z=0.f;};
inline Appui appui(const scene::Scene& s,float base){
    Appui choisi{};
    for(const auto& o:s.objets){
        if(o.porte<0||o.pose.ouvertures[0].rotation.w<.5f||o.pose.centre.z<base||o.pose.centre.z-s.vue.oeil.z<260.f||
            o.pose.centre.z-s.vue.oeil.z>1750.f||o.pose.taille.w!=base)continue;
        const auto& g=s.portes[o.porte];
        if(g.trous.Num()!=1||g.trous[0].Shape!="round")continue;
        if(!choisi.porte||o.pose.centre.z<choisi.z)choisi={&g,o.pose.centre.z};
    }
    return choisi;
}
inline scene::Pose montage(Appui appui,Famille famille,float dose){
    scene::Pose p{};
    const auto& h=appui.porte->trous[0];
    p.centre={float(h.X),-float(h.Y),appui.z,float(surface)};
    p.taille={float(h.Width)*.5f,float(h.Height)*.5f,1.f,appui.z};
    p.angles.z=-float(h.Rotation);
    p.teinte={1,1,1,1};
    p.matiere={float(famille),.49f*dose,1.f,0.f};
    return p;
}
}
