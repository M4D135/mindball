#include "Scene.hpp"
#include <cassert>
#include <cstdio>

int main(){
    using E=ERicocheyPowerUpKind;
    struct Sommet {scene::V p,n;};
    bool employe[loot::Nombre]{};
    for(unsigned i=0;i<=unsigned(E::RealiteBleue);++i){
        const auto genre=E(i);
        const bool gelule=fx::Effets::profilCapsule(genre).capsule;
        const auto a=loot::dessin(genre,gelule,true),b=loot::dessin(genre,gelule);
        const auto v37=loot::dessinV37(genre,gelule);
        loot::temoinV43=true;
        const auto v43=loot::dessin(genre,gelule);
        loot::temoinV43=false;
        assert(b.forme==v43.forme);
        assert(a.forme==loot::dessinV37(genre,gelule,true).forme);
        assert(b.forme==v37.forme);
        assert(std::abs(b.x/v37.x-.59f)<.00001f&&std::abs(b.y/v37.y-.59f)<.00001f&&
               std::abs(b.z/v37.z-.59f)<.00001f);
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
        assert(ratio>=.31f&&ratio<=.52f);
        assert(std::abs(diametre(b)/diametre(v43)-.59f/.82f)<.00001f);
        if(i<=unsigned(E::Other)){
            const auto historique=diametre(v37)/diametre(a);
            assert(historique>=.75f&&historique<=.85f);
        }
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
        loot::temoinV43=true;reference.construire(q,compact?440:1100,compact?680:690,false,false);loot::temoinV43=false;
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
    // L'identité de la capsule ne change ni l'état ni la prise du vrai Slow.
    // Matériel, ouverture et position sont ceux de la Chambre de résonance.
    for(const bool compact:{false,true}){
        Partie p,q;
        assert(p.demarrerVoyage(1)&&q.demarrerVoyage(1));
        p.fenetre(compact?440:1100,compact?680:690);q.fenetre(compact?440:1100,compact?680:690);
        auto vrai=p.stage(), slow=vrai;
        assert(vrai.PowerUps.Num()==1&&vrai.PowerUps[0].Id=="capsule-ganja");
        const auto objet=vrai.PowerUps[0];
        assert(objet.Z>vrai.Gates[0].Z+vrai.Gates[0].Thickness);
        slow.PowerUps[0].Kind="slow";q.sectionCoqueQA(slow);
        p.poseQA(objet.Z+1,42,1000,25);q.poseQA(objet.Z+1,42,1000,25);
        loot::temoin=false;
        scene::Scene chambre;chambre.construire(p,compact?440:1100,compact?680:690,false,false);
        bool modele=false;
        for(const auto& o:chambre.objets)
            if(int(o.pose.centre.w)==scene::Bonus&&o.forme==scene::Capsule&&o.pose.matiere.y==float(E::Ganja))modele=true;
        assert(modele);
        fx::Effets ganja,ordinaire;
        bool prise=false;
        for(int i=0;i<120;++i){
            FRicocheyInputFrame in{};
            in.bPaddleAbsolute=true;
            const auto demi=p.monde();
            if(i>0){in.PaddleX=objet.X/demi.X;in.PaddleY=-objet.Y/demi.Y;}
            p.pas(in);q.pas(in);
            assert(p.trajectoireQA()==q.trajectoireQA()&&p.etat().Score==q.etat().Score);
            assert(p.evenements().Num()==q.evenements().Num());
            for(int j=0;j<p.evenements().Num();++j){
                const auto& a=p.evenements()[j];
                const auto& b=q.evenements()[j];
                assert(a.Type==b.Type&&a.Depth==b.Depth);
                if(a.Type==ERicocheySimEvent::PowerUp){
                    assert(i>0&&!prise&&a.Aux==int(E::Ganja)&&b.Aux==int(E::Slow));
                    prise=true;
                }else assert(a.Aux==b.Aux);
            }
            ganja.pas(p,{.4f,.8f,1,1},false);ordinaire.pas(q,{.4f,.8f,1,1},false);
        }
        assert(prise&&ganja.capsuleSon==E::Ganja&&ordinaire.capsuleSon==E::Slow);
        assert(ganja.dureeVision==ordinaire.dureeVision&&ganja.deformationSon(false)==ordinaire.deformationSon(false));
    }
    loot::temoin=false;
    std::puts("Objets bonus : cinq vraies silhouettes, 16 types, diamètres réduits de 28 % par rapport au build 43, quatre collectes Voyage (2 formats), physique et événements à l'identique. Ganja : collecte vérifiée dans la Chambre de résonance aux deux formats, 120 ticks identiques au Slow sauf l'identité.");
}
