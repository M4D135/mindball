#include "BossVoyage.hpp"
#include "ConsigneVoyage.hpp"
#include "Partie.hpp"
#include <cassert>
#include <cstdio>
#include <cmath>

int main(){
    consignevoyage::Rappel conseil;
    assert(conseil.lire(0,1,6,false)==0.f);
    assert(conseil.lire(0,1,20,false)==.5f);
    assert(conseil.lire(0,1,34,false)==1.f);
    assert(conseil.lire(0,1,34,false)==1.f); // pause : pas de nouvelle apparition
    assert(conseil.lire(0,1,488,false)==.5f);
    assert(conseil.lire(0,1,536,false)==0.f);
    assert(conseil.lire(0,1,800,false)==0.f);
    assert(conseil.lire(1,1,850,false)==0.f);
    assert(conseil.lire(1,2,2,true)==1.f); // nouvelle partie / Confort stable
    assert(conseil.lire(1,0,40,true)==0.f);
    Partie p;
    assert(p.demarrerVoyage());
    assert(p.nbStages()==160);
    assert(std::abs(p.longueurVoyage()-1800000.0)<8.0);
    int chap[7]{},boss=0,porte=0;
    for(int i=0;i<p.nbStages();++i){
        const auto& s=p.sectionVoyageQA(i);
        const int c=p.chapitreVoyage(i);
        assert(c>=0&&c<7&&s.Span>2000.f);
        if(p.ancreVoyage(c,i))++chap[c];
        if(bossvoyage::estBoss(s)){++boss;assert(s.Gates[0].Holes.IsEmpty()&&bossvoyage::requis(s)>0);}
        for(const auto& g:s.Gates){assert(g.Z>0&&g.Z+std::clamp(g.Thickness,40.f,700.f)<=s.Span+2);++porte;}
        for(const auto& o:s.Obstacles)assert(o.Z>0&&o.Z+o.Depth<=s.Span+2);
    }
    for(int nb:chap)assert(nb==1);
    assert(boss==3&&porte>1000);
    printf("Voyage : %d sections, sept chapitres, %d boss, %d portes. %.2f km à 5 m/s, soit %.2f min sans boost ni arrêts.\n",
        p.nbStages(),boss,porte,p.longueurVoyage()/100000.,p.longueurVoyage()/30000.);
    assert(p.demarrerVoyage(4,1));
    assert(p.ancreVoyage(4)&&p.polariteVoyage()==1&&p.sortieArcade());
    p.rejouer();
    assert(p.ancreVoyage(4)&&p.polariteVoyage()==1&&p.sortieArcade());
    puts("Rejouer au même chapitre conserve la polarité et n'altère pas les épisodes.");

    const voyage::Reprise memorisee{105,1,43210,3,8712,true};
    assert(voyage::decoder(voyage::encoder(memorisee))==memorisee);
    assert(!voyage::decoder("RICOCHEY-PRISME/1\n999,0,500,5,0,1\n"));
    assert(!voyage::decoder("RICOCHEY-PRISME/1\n105,0,500,0,0,1\n"));
    assert(!voyage::decoder(voyage::encoder(memorisee)+"octets en trop"));
    assert(p.reprendreVoyage(memorisee)&&p.sauvegardeVoyage()==memorisee);
    assert(p.etat().Travel==0.f&&!p.victoire()&&p.sortieArcade());
    auto fin=memorisee;fin.section=voyage::sections;
    assert(voyage::decoder(voyage::encoder(fin))->terminee()&&!p.reprendreVoyage(fin));
    puts("Point de passage versionné : section, score, vies, cap, bouclier et temps relus ; relève au sas.");
    for(int i=0;i<3;++i){
        Partie q;assert(q.demarrer(ERicocheyRunMode::Episode1,0,1));
        q.sectionCoqueQA(bossvoyage::fabriquer(i));
        FRicocheyInputFrame in{};in.bBoost=true;in.bPaddleAbsolute=true;
        for(int k=0;k<260;++k)q.pas(in);
        assert(q.etat().Travel<=bossvoyage::butVol+.01&&q.stage().Gates[0].Holes.IsEmpty());
    }
    puts("Trois sas de boss : impossible de brûler l'épreuve en boost.");
}
