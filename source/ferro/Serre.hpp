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
        // La même silhouette est vue près et loin : une charpente courbe
        // et des bouquets disjoints, pas une boule de feuillage sur un piquet.
        const std::array<Pt,6> axe{{{0,.50f,0},{-.048f,.39f,.007f},{-.070f,.19f,.032f},
            {-.041f,-.027f,.011f},{.013f,-.24f,-.033f},{.070f,-.426f,-.042f}}};
        const auto sommetBois=[](Pt p,Pt n,float teinte){
            return Sommet{{p.x,p.y,p.z,0},{n.x,n.y,n.z,teinte}};
        };
        auto tube=[&](auto const& points,auto const& rayons,int faces,float ton){
            for(unsigned k=1;k<points.size();++k){
                const auto tangente=[&](unsigned i){
                    return unitaire(points[std::min(i+1,unsigned(points.size()-1))]-points[i?i-1:0]);
                };
                const auto monter=[&](unsigned i,int j){
                    const auto t=tangente(i);
                    const auto u=unitaire(vecteur(t,Pt{0,0,1}));
                    const auto v=vecteur(t,u);
                    const float a=2*pi*j/faces;
                    const auto n=u*std::cos(a)+v*std::sin(a);
                    const float forme=1.f+.11f*std::sin(3*a+.40f*ton)+.08f*std::cos(a+.49f*i);
                    return sommetBois(points[i]+n*(rayons[i]*forme),n,.22f+.11f*ton+.12f*forme);
                };
                for(int j=0;j<faces;++j){
                    const auto a=monter(k-1,j),b=monter(k,j),c=monter(k,j+1),d=monter(k-1,j+1);
                    m.insert(m.end(),{a,d,b,d,c,b});
                }
            }
        };
        tube(axe,std::array{.084f,.063f,.052f,.041f,.029f,.007f},9,.44f);
        // Contreforts courts qui raccordent réellement le fût au terreau.
        for(int i=0;i<4;++i){
            const auto theta=i*2*pi/4+.37f;
            const Pt dir{std::cos(theta),0,std::sin(theta)};
            tube(std::array{axe[1]+Pt{0,.033f,0},dir*.083f+Pt{0,.456f,0},dir*.142f+Pt{0,.50f,0}},
                 std::array{.025f,.033f,.006f},5,.32f);
        }
        auto limbe=[&](Pt p,Pt dir,float longueur,float largeur,float ton){
            auto u=unitaire(vecteur(dir,Pt{0,1,0}));
            const auto n=unitaire(vecteur(dir,u));
            const auto v=unitaire(n+u*r.suivant(-.8f,.8f));
            u=unitaire(vecteur(v,dir));
            const std::array<Pt,6> contour{
                p,p+dir*(longueur*.33f)+u*(largeur*.46f),
                p+dir*(longueur*.67f)+u*(largeur*.36f),
                p+dir*longueur+v*(longueur*.05f),
                p+dir*(longueur*.67f)-u*(largeur*.36f),
                p+dir*(longueur*.33f)-u*(largeur*.46f)};
            const auto coeur=p+dir*(longueur*.47f)+v*(largeur*.22f);
            for(unsigned j=0;j<contour.size();++j)
                triangle(coeur,contour[j],contour[(j+1)%contour.size()],1,ton,.19f,.025f,.025f);
        };
        for(int j=0;j<9;++j){
            const float a=j*2.39996323f+r.suivant(-.25f,.25f);
            const Pt radial{std::cos(a),0,std::sin(a)}, lateral{-radial.z,0,radial.x};
            const auto k=1u+unsigned(j)/2u;
            const auto origine=axe[k]+Pt{0,.046f*float(j%2)-.08f,0};
            const float longueur=(.39f-.028f*j)*r.suivant(.74f,1.10f);
            const auto coude=origine+radial*(longueur*.58f)+Pt{0,-.076f,0}+lateral*.029f;
            const auto bout=origine+radial*longueur+Pt{0,-r.suivant(.115f,.174f),0};
            tube(std::array{origine,coude,bout},
                 std::array{.033f-.0026f*j,.017f-.001f*j,.0038f},6,r.suivant(.25f,.65f));
            // Chaque groupe suit des rameaux orientés et conserve son
            // pigment propre. Les vides entre groupes laissent lire le bois.
            for(int i=0;i<3;++i){
                const float signe=i==1?-1.f:1.f;
                const auto base=i==2?bout:coude+(bout-coude)*(.13f+.34f*i);
                const auto bifurcation=base+radial*r.suivant(.027f,.059f)+
                    lateral*(signe*r.suivant(.055f,.135f))+Pt{0,-r.suivant(.065f,.132f),0};
                tube(std::array{base,bifurcation},std::array{.0095f,.002f},4,.24f);
                const float pigment=r.suivant(.25f,.62f)+.016f*j;
                const int nombre=i==2?12:8;
                for(int k=0;k<nombre;++k){
                    const float b=r.suivant(-2.87f,2.87f)+a;
                    const auto direction=unitaire(Pt{std::cos(b),r.suivant(-.59f,.27f),std::sin(b)});
                    const auto attache=base+(bifurcation-base)*r.suivant(.29f,1.12f)+
                        lateral*r.suivant(-.047f,.045f)+Pt{0,r.suivant(-.035f,.045f),0};
                    limbe(attache,direction,r.suivant(.096f,.165f),r.suivant(.048f,.094f),
                          pigment+r.suivant(-.11f,.12f));
                }
            }
        }
        // Couronne haute : trois petits bouquets souples en décalage ;
        // le sommet n'assoit pas toute la végétation sur une même coupe.
        for(int i=0;i<3;++i){
            const float a=i*2*pi/3+.26f;
            const auto base=axe[4]+Pt{0,-.045f,.004f};
            const auto bout=axe.back()+Pt{.129f*std::cos(a),.007f*i,.12f*std::sin(a)};
            tube(std::array{base,bout},std::array{.009f,.0018f},4,.4f);
            for(int j=0;j<12;++j){
                const float t=a+j*2.39996323f;
                const auto p=base+(bout-base)*r.suivant(.32f,1.04f)+
                    Pt{r.suivant(-.032f,.032f),r.suivant(-.051f,.029f),r.suivant(-.031f,.031f)};
                limbe(p,unitaire(Pt{std::cos(t),r.suivant(-.52f,.35f),std::sin(t)}),
                    r.suivant(.094f,.147f),r.suivant(.048f,.084f),.31f+.10f*i+r.suivant(-.11f,.13f));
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
