#pragma once
#include "Portes.hpp"
#include <algorithm>
#include <cmath>
#include <vector>

// Maillage purement visuel des deux faces d'un sas. Les masques de jeu
// et les manches utilisent toujours le contour construit par Portes.cpp.
namespace reliefporte {
namespace detail {
struct Point {float x,y;};
struct Polygone {Point p[8];int n=0;};
struct Triangle {Point a,b,c;int caseXY;};
struct Cellule {double aireDouble=0.;bool pleine=false;};

// Découpe convexe par une droite du quadrillage. Un triangle intersecté
// par un rectangle donne au plus sept sommets, même sur une arête commune.
template<bool vertical>
inline Polygone decouper(Polygone& suite,float coupe){
    Polygone avant,apres;
    const auto coord=[](Point p){return vertical?p.x:p.y;};
    if(suite.n){
        Point u=suite.p[suite.n-1];
        for(int i=0;i<suite.n;++i){
            const auto v=suite.p[i];
            const float a=coord(u),b=coord(v);
            if((a<coupe&&b>coupe)||(a>coupe&&b<coupe)){
                const float t=(coupe-a)/(b-a);
                const Point q=vertical?Point{coupe,u.y+(v.y-u.y)*t}:Point{u.x+(v.x-u.x)*t,coupe};
                avant.p[avant.n++]=apres.p[apres.n++]=q;
            }
            if(b<=coupe)avant.p[avant.n++]=v;
            if(b>=coupe)apres.p[apres.n++]=v;
            u=v;
        }
    }
    suite=apres;
    return avant;
}
inline double aire(Point a,Point b,Point c){
    return double(b.x-a.x)*(c.y-a.y)-double(b.y-a.y)*(c.x-a.x);
}
}

inline std::vector<portes::Sommet> densifier(const std::vector<portes::Sommet>& source){
    using namespace detail;
    if(source.empty()||source.size()%3)return source;
    float x0=1.e9f,y0=1.e9f,x1=-1.e9f,y1=-1.e9f,epaisseur=0.f;
    const portes::Sommet* face=nullptr;
    for(const auto& v:source){
        if(v.n[2]<-.5f){
            face=&v;
            x0=std::min(x0,v.p[0]);y0=std::min(y0,v.p[1]);
            x1=std::max(x1,v.p[0]);y1=std::max(y1,v.p[1]);
        }
        epaisseur=std::max(epaisseur,v.p[2]);
    }
    if(!face||x0>=x1||y0>=y1||epaisseur<=0.f)return source;
    constexpr int maxAxe=64;
    const int nx=std::clamp(int(std::ceil((x1-x0)/29.f)),1,maxAxe);
    const int ny=std::clamp(int(std::ceil((y1-y0)/29.f)),1,maxAxe);
    const float dx=(x1-x0)/nx,dy=(y1-y0)/ny;
    const auto X=[&](int i){return i==nx?x1:x0+i*dx;};
    const auto Y=[&](int j){return j==ny?y1:y0+j*dy;};
    std::vector<Cellule> cases(nx*ny);
    std::vector<Triangle> morceaux;
    morceaux.reserve(nx*ny*4+source.size()/6);
    // Les deux faces d'origine sont symétriques et leurs UV sont affines.
    // Ne jamais soustraire une deuxième fois les ouvertures qui se croisent.
    for(size_t k=0;k<source.size();k+=3){
        if(source[k].n[2]>=-.5f)continue;
        Polygone reste;
        for(int i=0;i<3;++i)reste.p[reste.n++]={source[k+i].p[0],source[k+i].p[1]};
        float bas=std::min({reste.p[0].y,reste.p[1].y,reste.p[2].y});
        for(int j=std::max(0,int((bas-y0)/dy));j<ny&&reste.n>=3;++j){
            auto ligne=decouper<false>(reste,Y(j+1));
            if(ligne.n<3)continue;
            float gauche=ligne.p[0].x;
            for(int t=1;t<ligne.n;++t)gauche=std::min(gauche,ligne.p[t].x);
            for(int i=std::max(0,int((gauche-x0)/dx));i<nx&&ligne.n>=3;++i){
                const auto part=decouper<true>(ligne,X(i+1));
                for(int t=2;t<part.n;++t){
                    const auto a=part.p[0],b=part.p[t-1],c=part.p[t];
                    const double aire2=aire(a,b,c);
                    if(aire2<=0.)continue;
                    cases[j*nx+i].aireDouble+=aire2;
                    morceaux.push_back({a,b,c,j*nx+i});
                }
            }
        }
    }
    // Une cellule traversée par une lèvre reste plane, jusque sur les
    // diagonales. Aucune jonction en T ne peut se décoller au passage
    // du front. Pour les cellules pleines, partager les mêmes nœuds.
    const int pas=nx+1;
    std::vector<float> poids(pas*(ny+1),1.f);
    for(int j=0;j<ny;++j)for(int i=0;i<nx;++i){
        auto& cellule=cases[j*nx+i];
        const double plein=2.*(X(i+1)-X(i))*(Y(j+1)-Y(j));
        cellule.pleine=std::abs(cellule.aireDouble-plein)<=plein*2.e-6;
        if(!cellule.pleine){
            const int k=j*pas+i;
            poids[k]=poids[k+1]=poids[k+pas]=poids[k+pas+1]=0.f;
        }
    }
    for(int j=0;j<=ny;++j)for(int i=0;i<=nx;++i)
        if(!i||!j||i==nx||j==ny)poids[j*pas+i]=0.f;
    for(int j=1;j<ny;++j)for(int i=1;i<nx;++i){
        const int k=j*pas+i;
        if(poids[k]&&(!poids[k+1]||!poids[k-1]||!poids[k+pas]||!poids[k-pas]))poids[k]=.62f;
    }
    std::vector<portes::Sommet> sortie;
    sortie.reserve(nx*ny*12+source.size()*2);
    const float u=face->p[3]-.01f*face->p[0],v=face->n[3]-.01f*face->p[1];
    const auto sommet=[&](Point p,float w){
        return portes::Sommet{{p.x,p.y,0.f,.01f*p.x+u},{0.f,0.f,-1.f-w,.01f*p.y+v},{1.f,0.f,0.f,0.f}};
    };
    const auto triangle=[&](portes::Sommet a,portes::Sommet b,portes::Sommet c){
        sortie.push_back(a);sortie.push_back(b);sortie.push_back(c);
        a.p[2]=b.p[2]=c.p[2]=epaisseur;
        a.n[2]*=-1;b.n[2]*=-1;c.n[2]*=-1;
        sortie.push_back(c);sortie.push_back(b);sortie.push_back(a);
    };
    for(int j=0;j<ny;++j)for(int i=0;i<nx;++i)if(cases[j*nx+i].pleine){
        const int k=j*pas+i;
        const auto a=sommet({X(i),Y(j)},poids[k]),b=sommet({X(i+1),Y(j)},poids[k+1]);
        const auto c=sommet({X(i+1),Y(j+1)},poids[k+pas+1]),d=sommet({X(i),Y(j+1)},poids[k+pas]);
        if((i+j)%2){triangle(a,b,d);triangle(b,c,d);}
        else{triangle(a,b,c);triangle(a,c,d);}
    }
    for(const auto& m:morceaux)if(!cases[m.caseXY].pleine)
        triangle(sommet(m.a,0.f),sommet(m.b,0.f),sommet(m.c,0.f));
    for(const auto& p:source)if(p.t[3]!=0.f)sortie.push_back(p);
    return sortie;
}
}
