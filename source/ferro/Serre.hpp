#pragma once

// Serre hydroponique : plantes à véritables silhouettes triangulées, pas
// d'alpha à trier ni de textures de feuilles. Maillages réutilisables.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace serre {
struct Pt {
    float x=0,y=0,z=0;
    Pt operator+(Pt b)const{return {x+b.x,y+b.y,z+b.z};}
    Pt operator-(Pt b)const{return {x-b.x,y-b.y,z-b.z};}
    Pt operator*(float f)const{return {x*f,y*f,z*f};}
};
inline Pt vecteur(Pt a,Pt b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline Pt unitaire(Pt a){return a*(1.f/std::max(.000001f,std::hypot(a.x,a.y,a.z)));}
struct Alea {
    std::uint32_t x;
    float suivant(float a=0,float b=1){
        x^=x<<13;x^=x>>17;x^=x<<5;
        return a+(b-a)*float(x&65535u)/65535.f;
    }
};
inline constexpr float pi=3.14159265358979323846f;
inline constexpr float retrait=248.f;

template<class Sommet> std::vector<Sommet> maillage(bool fougere){
    std::vector<Sommet> m;
    m.reserve(fougere?1250:2250);
    Alea r{fougere?0xe1b68479u:0x91a63573u};
    auto triangle=[&](Pt a,Pt b,Pt c,float type,float var,float na=0,float nb=0,float nc=0){
        const auto n=unitaire(vecteur(b-a,c-a));
        auto sommet=[&](Pt v,float nervure){
            // Marque de bois, de feuillage et nervure portent uniquement sur
            // les canaux libres du format de vertex de FERRO.
            return Sommet{{v.x,v.y,v.z,type},{n.x,n.y,n.z,var+nervure}};
        };
        m.insert(m.end(),{sommet(a,na),sommet(b,nb),sommet(c,nc)});
    };
    auto branche=[&](Pt a,Pt b,float gros,float fin){
        const auto axe=unitaire(b-a);
        const auto u=unitaire(vecteur(axe,std::abs(axe.y)>.82f?Pt{1,0,0}:Pt{0,1,0}));
        const auto v=vecteur(axe,u);
        constexpr int faces=5;
        for(int i=0;i<faces;++i){
            const auto tourner=[&](int j){const float theta=2*pi*j/faces;return u*std::cos(theta)+v*std::sin(theta);};
            const auto s=tourner(i),t=tourner(i+1);
            triangle(a+s*gros,b+s*fin,a+t*gros,0,.32f);
            triangle(a+t*gros,b+s*fin,b+t*fin,0,.32f);
        }
    };
    auto feuille=[&](Pt a,Pt axe,float l,float w,float roulis,float vert){
        axe=unitaire(axe);
        auto u=unitaire(vecteur(axe,std::abs(axe.y)>.88f?Pt{1,0,0}:Pt{0,1,0}));
        auto v=vecteur(axe,u);
        const auto cote=u*std::cos(roulis)+v*std::sin(roulis);
        const auto normal=vecteur(cote,axe);
        const auto bout=a+axe*l+normal*(l*.11f);
        const auto milieu=a+axe*(l*.53f)+normal*(w*.36f);
        const auto bordG=a+axe*(l*.39f)-cote*(w*.50f);
        const auto bordD=a+axe*(l*.39f)+cote*(w*.50f);
        triangle(a,bordG,milieu,1,vert,.13f,0,.26f);
        triangle(a,milieu,bordD,1,vert,.13f,.26f,0);
        triangle(milieu,bordG,bout,1,vert,.26f,0,.11f);
        triangle(milieu,bout,bordD,1,vert,.26f,.11f,0);
    };
    if(fougere){
        for(int i=0;i<9;++i){
            const float a=2*pi*(i+.33f)/9.f;
            const Pt hor{std::cos(a),0,std::sin(a)},pied{0,.50f,0};
            const auto noeud=[&](float t){return pied+hor*(.36f*t)+Pt{0,-.55f*t+.20f*t*t,0};};
            Pt avant=pied;
            for(int j=1;j<=6;++j){
                const float t=float(j)/6.f;
                const auto p=noeud(t);branche(avant,p,.014f*(1.f-t*.78f),.0042f);
                const Pt cote{-hor.z,0,hor.x};
                for(int s:{-1,1})
                    feuille(p,hor*.48f+cote*(.79f*s)+Pt{0,.22f,0},
                            .149f-.095f*t,.066f-.031f*t,r.suivant(-.8f,.8f),r.suivant(.45f,.73f));
                avant=p;
            }
        }
    }else{
        Pt pied{0,.50f,0},moyen{-.04f,.16f,.028f},cime{.06f,-.21f,-.025f};
        branche(pied,moyen,.076f,.046f);branche(moyen,cime,.046f,.024f);
        for(int i=0;i<11;++i){
            const float a=i*2.39996323f+r.suivant(-.22f,.22f);
            const float h=.24f-i*.050f;
            const Pt b{r.suivant(-.04f,.06f),h,r.suivant(-.031f,.033f)};
            const Pt rayon{std::cos(a),0,std::sin(a)};
            const float portee=(i>7?.225f:.33f)*r.suivant(.83f,1.10f);
            const Pt noeud=b+rayon*portee+Pt{0,-r.suivant(.080f,.14f),0};
            const Pt coude=b+(noeud-b)*.54f+Pt{0,.027f,0};
            branche(b,coude,.027f-i*.0017f,.016f-i*.0009f);
            branche(coude,noeud,.016f-i*.0009f,.006f);
            for(int j=0;j<10;++j){
                const float d=a+float(j)*2.39996323f+r.suivant(-.46f,.46f);
                const Pt axe{std::cos(d),r.suivant(-.75f,.45f),std::sin(d)};
                const Pt attache=noeud+Pt{r.suivant(-.065f,.065f),r.suivant(-.088f,.061f),
                    r.suivant(-.065f,.065f)}-rayon*r.suivant(0,.098f);
                feuille(attache,axe,r.suivant(.16f,.24f),r.suivant(.084f,.144f),
                        r.suivant(-1.3f,1.2f),r.suivant(.33f,.78f));
            }
        }
    }
    // Normaliser le gabarit pour obtenir une vraie marge extérieure,
    // quel que soit le placement ou le sens du maillage dans la galerie.
    for(auto& v:m){
        v.p.x*=.86f;v.p.z*=.86f;v.p.y=std::clamp(v.p.y,-.50f,.50f);
        v.p.x=std::clamp(v.p.x,-.50f,.50f);v.p.z=std::clamp(v.p.z,-.50f,.50f);
    }
    return m;
}

// Unité hors de la limite +/- demi-largeur. Le décor ne modifie pas
// l'obstacle invisible : l'existant maintient la bille dans son gabarit.
enum Element { Tole, Sol, Verre, Fibre, Arbre, Fougere };
struct Decoration {Element sorte;Pt centre,taille;float teinte;};
template<class Ajouter> void galerie(float w,float h,float base,float span,float visible,float loin,Ajouter ajouter){
    const auto place=[&](Element e,Pt p,Pt t,float ton){
        if(p.z+t.z*.5f<visible||p.z-t.z*.5f>loin)return;
        ajouter(Decoration{e,p,t,ton});
    };
    const int n=std::clamp(int(span/380.f),5,27);
    const float module=span/n;
    for(int cote:{-1,1}){
        Alea r{cote<0?0xc0ad3367u:0x8bcfc463u};
        const auto x=[&](float d){return cote*(w+d);};
        place(Verre,{x(1.7f),0,base+span*.5f},{2.5f,h*1.94f,span},0);
        place(Sol,{x(124),h-15,base+span*.5f},{243,19,span},0);
        // Caissons d'irrigation dessous et lèche-mur en haut, sans flash.
        place(Tole,{x(16),h-19,base+span*.5f},{28,39,span},.30f);
        place(Fibre,{x(17),h-40,base+span*.5f},{3,2.7f,span},.04f);
        place(Tole,{x(121),-h+18,base+span*.5f},{234,29,span},.18f);
        place(Fibre,{x(98),-h+34,base+span*.5f},{8,3.8f,span},.76f);
        for(int i=0;i<n;++i){
            const float z=base+(i+r.suivant(.43f,.57f))*module;
            const float taille=r.suivant(.78f,1.14f);
            const float ton=r.suivant(.02f,.95f);
            const float vertical=h*r.suivant(1.09f,1.42f)*taille;
            if(z+module<visible||z-module>loin)continue;
            place(Tole,{x(131),h-36,z},{166,40,module*.71f},.12f);
            place(Sol,{x(131),h-56,z},{156,8,module*.65f},ton);
            if(z<visible+5700)
                place(Arbre,{x(142),h-59-vertical*.5f,z},{204,vertical,module*.87f},ton);
            if(z<visible+2650)
                place(Fougere,{x(64),h-35-102*taille*.5f,z-module*.26f},{113,102*taille,module*.39f},ton);
            if(i%3==0){
                const float montant=base+i*module+4;
                place(Tole,{x(9),0,montant},{15,2*h,9},.35f);
                place(Fibre,{x(10),-h*.21f,montant},{2,41,11},.58f);
            }
        }
    }
}
}
