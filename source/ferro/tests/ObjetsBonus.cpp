#include "Scene.hpp"
#include <cassert>
#include <cstdio>

int main(){
    using E=ERicocheyPowerUpKind;
    struct Sommet {scene::V p,n;};
    bool employe[loot::Nombre]{};
    for(unsigned i=0;i<=unsigned(E::Other);++i){
        const auto genre=E(i);
        const bool gelule=fx::Effets::profilCapsule(genre).capsule;
        const auto a=loot::dessin(genre,gelule,true),b=loot::dessin(genre,gelule);
        const auto diametre=[](loot::Dessin v){
            const auto maille=loot::maillage<Sommet>(v.forme);
            assert(maille.size()>60&&maille.size()<2400&&maille.size()%3==0);
            float maxx=0,maxy=0,maxz=0;
            for(const auto& s:maille){
                assert(std::isfinite(s.p.x)&&std::isfinite(s.p.y)&&std::isfinite(s.p.z));
                assert(std::max({std::abs(s.p.x),std::abs(s.p.y),std::abs(s.p.z)})<=.501f);
                maxx=std::max(maxx,std::abs(s.p.x)*v.x);
                maxy=std::max(maxy,std::abs(s.p.y)*v.y);
                maxz=std::max(maxz,std::abs(s.p.z)*v.z);
            }
            return 2*std::max({maxx,maxy,maxz});
        };
        const auto ratio=diametre(b)/diametre(a);
        assert(ratio>=.75f&&ratio<=.85f);
        employe[b.forme]=true;
    }
    for(bool oui:employe)assert(oui);

    // Les deux balises authentiques de l'Observatoire sont traversées
    // aux mêmes pas avec les silhouettes FERRO ou le témoin.
    for(const bool compact:{false,true})for(const bool droite:{false,true}){
        Partie p,q;
        assert(p.demarrerVoyage(3)&&q.demarrerVoyage(3));
        p.fenetre(compact?440:1100,compact?680:690);q.fenetre(compact?440:1100,compact?680:690);
        p.poseQA(967,42,1000,25);q.poseQA(967,42,1000,25);
        scene::Scene moderne,reference;
        loot::temoin=false;moderne.construire(p,compact?440:1100,compact?680:690,false,false);
        loot::temoin=true;reference.construire(q,compact?440:1100,compact?680:690,false,false);
        const auto bonus=[](const scene::Scene& s){
            std::vector<scene::V> centres;
            for(const auto& x:s.objets)if(int(x.pose.centre.w)==scene::Bonus)centres.push_back(x.pose.centre);
            return centres;
        };
        const auto a=bonus(moderne),b=bonus(reference);
        assert(!a.empty()&&a.size()==b.size());
        for(std::size_t k=0;k<a.size();++k)assert(a[k].x==b[k].x&&a[k].y==b[k].y&&a[k].z==b[k].z);
        bool prise=false;
        for(int i=0;i<15&&!prise;++i){
            FRicocheyInputFrame in{};
            in.bPaddleAbsolute=true;in.PaddleX=droite?.82f:-.82f;
            loot::temoin=false;p.pas(in);
            loot::temoin=true;q.pas(in);
            assert(p.trajectoireQA()==q.trajectoireQA()&&p.etat().Score==q.etat().Score);
            assert(p.evenements().Num()==q.evenements().Num());
            for(int j=0;j<p.evenements().Num();++j){
                const auto& a=p.evenements()[j];
                const auto& b=q.evenements()[j];
                assert(a.Type==b.Type&&a.Aux==b.Aux&&a.Depth==b.Depth);
            }
            for(const auto& evt:p.evenements())if(evt.Type==ERicocheySimEvent::PowerUp&&
                evt.Aux==int(droite?E::X2:E::Shield))prise=true;
        }
        assert(prise);
    }
    loot::temoin=false;
    std::puts("Objets bonus : cinq vraies silhouettes, 13 formes/types, taille réduite de 15 à 25 %, quatre collectes Voyage (2 formats), physique et événements à l'identique.");
}
