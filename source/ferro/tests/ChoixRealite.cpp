#include "Scene.hpp"
#include <cassert>
#include <cstdio>

int main(){
    using B=ERicocheyPowerUpKind;
    using E=ERicocheySimEvent;
    for(auto bareme:{ERicocheyBareme::Oracle,ERicocheyBareme::Ferro})for(const bool compact:{false,true})for(const int sens:{-1,0,1}){
        Partie p,sec;
        assert(p.reprendreVoyage({74,0,0,5,0,false,int(bareme)})&&sec.reprendreVoyage({74,0,0,5,0,false,int(bareme)}));
        const int w=compact?440:1100,h=690;
        p.fenetre(w,h);sec.fenetre(w,h);
        auto salle=p.stage();
        assert(salle.PowerUps.Num()==4&&salle.Gates.Num()>1);
        assert(salle.PowerUps[2].Kind=="realite-rouge"&&salle.PowerUps[3].Kind=="realite-bleue");
        const auto z=salle.PowerUps[2].Z;
        assert(salle.Gates[0].Z-z>500.f&&salle.Span-z>5000.f&&salle.PowerUps[3].Z==z);
        const auto premier=salle.PowerUps[0],deuxieme=salle.PowerUps[1];
        salle.PowerUps.Reset();salle.PowerUps.Add(premier);salle.PowerUps.Add(deuxieme);sec.sectionCoqueQA(salle);
        p.poseQA(z+1,60,1000,25);sec.poseQA(z+1,60,1000,25);
        auto modeles=[&]{
            scene::Scene s;s.construire(p,w,h,false,false);
            std::vector<scene::Forme> formes;
            for(const auto& o:s.objets)
                if(int(o.pose.centre.w)==scene::Bonus&&o.pose.matiere.y>=float(B::RealiteRouge))formes.push_back(o.forme);
            return formes;
        };
        assert((modeles()==std::vector{scene::LootPastille,scene::Capsule}));
        fx::Effets effet,confort;
        int choix=0, prises=0;
        for(int i=0;i<120;++i){
            FRicocheyInputFrame in{};
            in.bPaddleAbsolute=true;
            const auto demi=p.monde();
            in.PaddleX=(i<60?1.f:-1.f)*sens*208.f/demi.X;
            in.PaddleY=34.f/demi.Y;
            if(i==90){in.bLaunch=true;in.bAdvance=false;}
            if(i>90)in.bAdvance=true;
            p.pas(in);sec.pas(in);
            assert(p.trajectoireQA()==sec.trajectoireQA());
            int j=0;
            for(const auto& a:p.evenements()){
                if(a.Type==E::PowerUp){choix=a.Aux;++prises;}
                else{
                    assert(j<sec.evenements().Num());
                    const auto& b=sec.evenements()[j++];
                    assert(a.Type==b.Type&&a.Aux==b.Aux&&a.Depth==b.Depth&&a.Ball==b.Ball);
                }
            }
            assert(j==sec.evenements().Num());
            effet.pas(p,{.4f,.8f,1,1},false);confort.pas(p,{.4f,.8f,1,1},true);
        }
        assert(p.etat().Score-sec.etat().Score==(sens?(bareme==ERicocheyBareme::Ferro?10:150):0));
        if(sens){
            assert(prises==1&&p.pris(2)&&p.pris(3)&&modeles().empty());
            const auto attendu=sens<0?B::RealiteRouge:B::RealiteBleue;
            assert(choix==int(attendu)&&effet.capsuleSon==attendu&&effet.capsuleActive());
            assert(effet.doseCapsule(false)>.1f&&effet.deformationSon(false)>.1f);
            assert(confort.doseCapsule(true)==0.f&&confort.deformationSon(true)==0.f);
        }else assert(!prises&&!p.pris(2)&&!p.pris(3)&&!effet.capsuleActive());
    }
    puts("Section 75 : rouge/bleu facultatifs, collecte exclusive, aucune modification de trajectoire aux deux formats.");
}
