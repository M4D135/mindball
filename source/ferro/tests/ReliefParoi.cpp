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
    assert(reliefparoi::face(sol,horizontal,monde,onde)==2);
    assert(!reliefparoi::face({705,0,5000},cote,monde,onde)); // fond de la serre
    assert(!reliefparoi::face(mur,cote,monde,{}));
    assert(!reliefparoi::face({404,0,21000},cote,monde,onde));
    const auto zone=reliefparoi::zone(mur,cote,1,onde);
    assert(zone.debut>0.f&&zone.fin<10000.f&&zone.fin-zone.debut<2300.f);
    assert(reliefparoi::profil(std::hypot(302.f,2130-zone.debut),.339f,125,640).profondeur==0.f);
    assert(reliefparoi::profil(std::hypot(302.f,zone.fin-2130),.339f,125,640).profondeur==0.f);
    float maxi=0;
    for(int k=0;k<=200;++k)for(int z=0;z<3500;z+=9){
        const auto p=reliefparoi::profil(z,k/200.f,125,640);
        assert(p.profondeur>=0&&p.profondeur<=reliefparoi::profondeurMax+.01f);
        maxi=std::max(maxi,p.profondeur);
    }
    assert(maxi>=reliefparoi::profondeurMax-.6f);
    assert(reliefparoi::profil(600,.34,0,640).profondeur==0);
    assert(reliefparoi::profil(600,.34,120,0).profondeur==0);
    const auto proche=reliefparoi::profil(655,.34f,125,640);
    const auto recul=reliefparoi::profil(655.1f,.34f,125,640);
    const auto avant=reliefparoi::profil(654.9f,.34f,125,640);
    assert(proche.profondeur>0.f&&std::abs((recul.profondeur-avant.profondeur)*5.f-proche.radiale)<.003f);
    // Une seule sphère, centrée sur un seul impact latéral :
    // paroi touchée d'abord ; plafond/sol ensuite ; opposée en dernier.
    constexpr float dProche=4, dHorizontal=260, dLoin=800;
    auto d=[](float distance,float age){return reliefparoi::profil(distance,age,125,640).profondeur;};
    assert(d(dProche,0)==0&&d(dHorizontal,0)==0&&d(dLoin,0)==0);
    assert(d(dProche,.035f)>0&&d(dHorizontal,.035f)==0&&d(dLoin,.035f)==0);
    assert(d(dHorizontal,.17f)>0&&d(dLoin,.17f)==0);
    assert(d(dLoin,.425f)>0);
    for(int i=1;i<100;++i){
        const float age=i/100.f;
        assert(d(reliefparoi::rayon(age)+.01f,age)==0.f);
    }
    // Même abscisse Z pour quatre rails : ne pas leur donner le même
    // éclairage. Au départ seuls le contact et le mur adjacent réagissent.
    const V choc{350,-184,2130,0};
    const auto distance=[&](V a){return std::hypot(a.x-choc.x,a.y-choc.y,a.z-choc.z);};
    const auto intensite=[&](V a,float phase){return d(distance(a),phase);};
    const V frappe=choc, railProche{402,-260,2130}, railDessous{402,260,2130},
        railOppose{-402,-260,2130}, autrePoint{350,-184,2230};
    assert(intensite(frappe,.035f)>0.f);
    assert(intensite(railProche,.035f)==0.f&&intensite(railDessous,.035f)==0.f&&intensite(railOppose,.035f)==0.f);
    assert(intensite(railProche,.085f)>0.f&&intensite(railDessous,.085f)==0.f&&intensite(railOppose,.085f)==0.f);
    assert(intensite(railDessous,.25f)>0.f&&intensite(railOppose,.25f)==0.f);
    assert(intensite(railOppose,.41f)>0.f);
    assert(intensite(autrePoint,.085f)==intensite({250,-184,2130},.085f));
    assert(intensite(autrePoint,1.f)==0.f);
    // À mi-propagation : trois crêtes distinctes et deux vrais creux
    // entre elles. Le shader les prend aux mêmes distances que le relief.
    constexpr float mi=.28f;
    const auto intensiteTrain=[&](float retard){
        return d(reliefparoi::rayon(mi)-retard,mi);
    };
    assert(intensiteTrain(56.f)>25.f);
    assert(intensiteTrain(184.f)>18.f);
    assert(intensiteTrain(312.f)>12.f);
    assert(intensiteTrain(120.f)==0.f&&intensiteTrain(248.f)==0.f);
    assert(intensiteTrain(-.01f)==0.f&&intensiteTrain(369.f)==0.f);
    const V source{398,0,2130,.035f};
    assert(reliefparoi::face(mur,cote,monde,source)==1);
    assert(!reliefparoi::face(milieu,cote,monde,source));
    assert(!reliefparoi::face(plafond,horizontal,monde,source));
    assert(!reliefparoi::face(sol,horizontal,monde,source));
    printf("Relief paroi : %zu sommets, recul réel maximal %.1f cm, trois crêtes séparées, bords fixes et pente continue.\n",
           grille.size(),maxi);
}
