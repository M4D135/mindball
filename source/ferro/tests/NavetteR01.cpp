#include "NavetteR01.hpp"
#include <cassert>
#include <cstdio>

int main(int argc,char** argv){
    using namespace navetter01;
    struct Sommet {std::array<float,4> p,n;};
    const auto lots=maillage<Sommet>();
    unsigned triangles=0;
    V min{1000,1000,1000},max{-1000,-1000,-1000};
    for(size_t m=0;m<lots.size();++m){
        const auto& g=lots[m];
        assert(!g.empty()&&g.size()%3==0);
        triangles+=g.size()/3;
        for(size_t k=0;k<g.size();k+=3){
            for(size_t h=k;h<k+3;++h){
                const auto& s=g[h];
                for(float a:s.p)assert(std::isfinite(a));
                for(float a:s.n)assert(std::isfinite(a));
                const auto n=V{s.n[0],s.n[1],s.n[2]};
                assert(std::abs(dot(n,n)-1.f)<.0002f);
                min={std::min(min.x,s.p[0]),std::min(min.y,s.p[1]),std::min(min.z,s.p[2])};
                max={std::max(max.x,s.p[0]),std::max(max.y,s.p[1]),std::max(max.z,s.p[2])};
            }
            const auto v=[&](size_t o){const auto& p=g[k+o].p;return V{p[0],p[1],p[2]};};
            const auto n=V{g[k].n[0],g[k].n[1],g[k].n[2]};
            assert(dot(n,croix(v(1)-v(0),v(2)-v(0)))>.0001f);
        }
    }
    assert(max.x-min.x>=128.f&&max.x-min.x<=largeur);
    assert(max.y-min.y>=68.f&&max.y-min.y<=hauteur);
    assert(max.z-min.z>=228.f&&max.z-min.z<=longueur);
    assert(triangles>=1550&&triangles<=budgetTriangles);
    assert(materiaux[Verriere].couleur[3]>=.12f&&materiaux[Verriere].couleur[3]<.30f);
    assert(materiaux[Visiere].couleur[3]==1.f);
    assert(lots[Visiere].size()>300&&lots[Verriere].size()>380&&lots[Pilote].size()>900);
    // Chaque position du pilote est sous l'enveloppe (airframe + verrière),
    // même au sommet du casque et lorsqu'on voit le bout des gants.
    for(const auto& v:lots[Visiere]){
        assert(std::abs(v.p[0])<10.f&&v.p[1]>-44.f&&v.p[1]<-24.f&&v.p[2]>-6.f&&v.p[2]<6.f);
    }
    FILE* sortie=argc>1?fopen(argv[1],"w"):nullptr;
    if(argc>1)assert(sortie);
    if(sortie){
        // Trois lignes par triangle : matière, xyz et normale. Format
        // portable destiné à la sortie CPU hors jeu, pas un asset en jeu.
        for(size_t m=0;m<lots.size();++m)for(const auto& v:lots[m])
            fprintf(sortie,"%zu %.6f %.6f %.6f %.6f %.6f %.6f\n",m,v.p[0],v.p[1],v.p[2],v.n[0],v.n[1],v.n[2]);
        fclose(sortie);
    }
    printf("R-01 navette : %u triangles, %zu lots (dont une verrière), enveloppe %.1f × %.1f × %.1f cm.\n",
           triangles,lots.size(),max.x-min.x,max.y-min.y,max.z-min.z);
}
