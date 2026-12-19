#include "Scene.hpp"
#include <cassert>
#include <cstdio>

int main(){
    using B=ERicocheyPowerUpKind;
    using E=ERicocheySimEvent;
    for(const bool compact:{false,true}){
        Partie p,q;
        assert(p.demarrerVoyage(1)&&q.demarrerVoyage(1));
        const int w=compact?440:1100,h=compact?680:690;
        p.fenetre(w,h);q.fenetre(w,h);
        auto vrai=p.stage(), slow=vrai;
        assert(vrai.PowerUps.Num()==1&&vrai.PowerUps[0].Id=="capsule-ganja");
        const auto objet=vrai.PowerUps[0];
        assert(objet.Z>vrai.Gates[0].Z+vrai.Gates[0].Thickness);
        slow.PowerUps[0].Kind="slow";q.sectionCoqueQA(slow);
        p.poseQA(objet.Z+1,42,1000,25);q.poseQA(objet.Z+1,42,1000,25);
        scene::Scene chambre;chambre.construire(p,w,h,false,false);
        bool modele=false;
        const auto attendu=loot::dessin(B::Ganja,true);
        for(const auto& o:chambre.objets)
            if(int(o.pose.centre.w)==scene::Bonus&&o.forme==scene::Capsule&&o.pose.matiere.y==float(B::Ganja))
                modele=o.pose.taille.x==attendu.x&&o.pose.taille.y==attendu.y&&
                       o.pose.taille.z==attendu.z&&o.pose.teinte.y>o.pose.teinte.x;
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
                if(a.Type==E::PowerUp){
                    assert(i>0&&!prise&&a.Aux==int(B::Ganja)&&b.Aux==int(B::Slow));
                    prise=true;
                }else assert(a.Aux==b.Aux);
            }
            ganja.pas(p,{.4f,.8f,1,1},false);ordinaire.pas(q,{.4f,.8f,1,1},false);
        }
        assert(prise&&ganja.capsuleSon==B::Ganja&&ordinaire.capsuleSon==B::Slow);
        assert(ganja.dureeVision==ordinaire.dureeVision&&ganja.deformationSon(false)==ordinaire.deformationSon(false));
        printf("Resonance %dx%d : vrai Ganja ramasse, 120 ticks Slow identiques, couleur et silhouette distinctes.\n",w,h);
    }
}
