#include "Serre.hpp"
#include <cassert>
#include <cstdio>

struct Sommet {struct V{float x,y,z,w;} p,n;};

int main(){
    unsigned triangles=0;
    for(bool fougere:{false,true}){
        const auto m=serre::maillage<Sommet>(fougere);
        assert(!m.empty()&&m.size()%3==0&&m.size()/3<(fougere?1000:2500));
        unsigned feuilles=0,bois=0;
        float basBois=-1.f,minX=1.f,maxX=-1.f,vertBas=1.f,vertHaut=0.f;
        for(const auto& v:m){
            assert(std::abs(v.p.x)<=.5f&&std::abs(v.p.y)<=.5f&&std::abs(v.p.z)<=.5f);
            assert(std::isfinite(v.n.x)&&std::isfinite(v.n.y)&&std::isfinite(v.n.z));
            if(v.p.w==1.f){
                ++feuilles;
                minX=std::min(minX,v.p.x);maxX=std::max(maxX,v.p.x);
                vertBas=std::min(vertBas,v.n.w);vertHaut=std::max(vertHaut,v.n.w);
            }else{
                ++bois;
                basBois=std::max(basBois,v.p.y);
            }
        }
        assert(feuilles>100&&bois>100&&basBois>=.499f);
        if(!fougere){
            assert(bois>=1200&&feuilles>=5100&&maxX-minX>.50f);
            assert(vertHaut-vertBas>.43f);
        }
        triangles+=unsigned(m.size()/3);
    }
    unsigned pic=0,arbres=0;
    for(float w:{360.f,390.f,462.f,625.f})for(float h:{260.f,480.f}){
        for(float vue=-800;vue<=22300;vue+=395){
            unsigned total=0;
            serre::galerie(w,h,0,22800,vue,vue+11998,[&](const serre::Decoration& d){
                // Volume WORLD de la plante ou de la vitre : le gabarit
                // de la balle et de la raquette n'a pas d'intersection.
                assert(std::abs(d.centre.x)-d.taille.x*.5f>=w);
                assert(d.taille.x>0&&d.taille.y>0&&d.taille.z>0);
                if(d.sorte==serre::Arbre)++arbres;
                ++total;
            });
            pic=std::max(pic,total);
        }
    }
    assert(arbres>100&&pic<150);
    printf("Serre : %u triangles pour les deux végétaux ; %u objets visibles maximum, aucun volume dans le gabarit.\n",triangles,pic);
}
