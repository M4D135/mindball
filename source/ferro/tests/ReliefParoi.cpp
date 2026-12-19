#include "ReliefParoi.hpp"
#include <cassert>
#include <cstdio>

int main(){
    struct V {float x=0,y=0,z=0,w=0;};
    struct Sommet {V p,n;};
    const auto grille=reliefparoi::maillage<Sommet>();
    assert(grille.size()==size_t(reliefparoi::travers*reliefparoi::longueur*6));
    for(auto& s:grille){
        assert(std::abs(s.p.x)<=.5f&&std::abs(s.p.y)<=.5f&&s.p.z==0);
        assert(s.n.x==0&&s.n.y==0&&s.n.z==1);
    }
    const V monde{402,260},mur{404,0,5000},milieu{-404,0,5000},plafond{0,-262,5000},sol{0,262,5000};
    const V cote{4,520,10000},horizontal{804,4,10000};
    const V onde{100,0,2130,.34f};
    assert(reliefparoi::face(mur,cote,monde,onde)==1);
    assert(reliefparoi::face(milieu,cote,monde,onde)==-1);
    assert(reliefparoi::face(plafond,horizontal,monde,onde)==-2);
    assert(!reliefparoi::face(sol,horizontal,monde,onde));
    assert(!reliefparoi::face({705,0,5000},cote,monde,onde)); // fond de la serre
    assert(!reliefparoi::face(mur,cote,monde,{}));
    assert(!reliefparoi::face({404,0,21000},cote,monde,onde));
    const auto zone=reliefparoi::patch(5000,10000,2130,.34f);
    assert(zone.debut>0.f&&zone.fin<10000.f&&zone.fin-zone.debut<2300.f);
    assert(reliefparoi::profil(2130-zone.debut,.339f,125,640).profondeur==0.f);
    assert(reliefparoi::profil(zone.fin-2130,.339f,125,640).profondeur==0.f);
    float maxi=0;
    for(int k=0;k<=200;++k)for(int z=0;z<3500;z+=9){
        const auto p=reliefparoi::profil(z,k/200.f,125,640);
        assert(p.profondeur>=0&&p.profondeur<=68.01f);
        maxi=std::max(maxi,p.profondeur);
    }
    assert(maxi>=67.f);
    assert(reliefparoi::profil(750,.34,0,640).profondeur==0);
    assert(reliefparoi::profil(750,.34,120,0).profondeur==0);
    const auto proche=reliefparoi::profil(760,.34f,125,640);
    const auto recul=reliefparoi::profil(761,.34f,125,640);
    const auto avant=reliefparoi::profil(759,.34f,125,640);
    assert(std::abs((recul.profondeur-avant.profondeur)*.5f-proche.radiale)<.003f);
    printf("Relief paroi : %zu sommets, recul réel maximal %.1f cm, bords fixes et pente continue.\n",
           grille.size(),maxi);
}
