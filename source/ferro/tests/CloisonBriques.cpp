#include "Scene.hpp"
#include <cassert>
#include <cstdio>

int main(){
    using B=ERicocheySimEvent;
    // Même si un passage voisin permet d'arriver à la capsule, elle ne
    // récompense rien à portée tant que la brique protectrice est en place.
    FRicocheySimulation collecte;
    collecte.Reset("CLOISON-CAPSULE",ERicocheyRunMode::Episode1);
    collecte.SetWorldHalfExtents({462,260});
    collecte.SetQaState(25,810,0,139);
    collecte.SetStagePayload({{ERicocheyPowerUpKind::Shield,0,0,15,true}},{});
    collecte.StepFixed({});
    assert(!collecte.IsPowerUpTaken(0)&&!collecte.GetState().bShield);
    collecte.DevoilerBonus(0);
    collecte.StepFixed({});
    assert(collecte.IsPowerUpTaken(0)&&collecte.GetState().bShield);
    int collectes=0;
    for(const auto format:{FVector2D{1100,690},FVector2D{440,680},FVector2D{956,440},FVector2D{1600,450}}){
        Partie p;
        p.fenetre(format.X,format.Y);
        assert(p.demarrerVoyage(4)&&p.nbStages()==160&&cloisonbriques::presente(p.stage()));
        const auto& s=p.stage();
        const int premier=s.Obstacles.Num()-cloisonbriques::cases;
        const int niveau=p.etat().Stage;
        const auto ouverture=FRicocheyLevelPack::EffectiveOpening(s.Gates.Last().Holes[0],0.f,p.monde());
        const auto obstacle=[&](FVector2D q,float rayon,int casse){
            for(int j=premier;j<s.Obstacles.Num();++j)
                if(j!=casse&&FRicocheyLevelPack::ObstacleContainsBall(s.Obstacles[j],q,0.f,p.monde(),rayon))return true;
            return false;
        };
        int echantillons=0;
        for(float x=-float(p.monde().X);x<p.monde().X;x+=4.f)
            for(float y=-float(p.monde().Y);y<p.monde().Y;y+=4.f)
                if(FRicocheyLevelPack::OpeningAdmits(ouverture,{x,y},18.f)){
                    assert(obstacle({x,y},18.f,-1));++echantillons;
                }
        assert(echantillons>10000);
        const int centrale=cloisonbriques::dependance(s,0);
        const int haute=cloisonbriques::dependance(s,1);
        assert(centrale==premier+4&&haute==premier+1&&s.Obstacles[haute].HitPoints==2);
        // Une seule cellule cassée débouche sur sa géométrie exacte, et
        // ne rend pas les cellules voisines traversables en douce.
        assert(obstacle({0,0},40.f,-1)&&!obstacle({0,0},40.f,centrale));
        assert(obstacle({0,-150},40.f,centrale)&&!obstacle({0,-150},40.f,haute));
        scene::Scene image;
        image.construire(p,format.X,format.Y,false,false);
        for(const auto& o:image.objets)if(o.secteur==0)assert(int(o.pose.centre.w)!=scene::Bonus);
        int briquesCassees=0, contacts=0, local=0, maxVivant=0;
        bool capsuleVisible=false;
        for(int i=0;i<120*20&&p.etat().Stage==niveau&&!p.perdu();++i){
            auto in=p.pilote();in.bBoost=false;in.bAdvance=true;
            if(p.etat().bBallStuck){in.bLaunch=true;in.bAdvance=false;}
            p.pas(in);
            if(p.etat().Stage!=niveau)break;
            contacts+=p.impactObstacle()>=premier;
            int k=0;
            for(int j=premier;j<s.Obstacles.Num();++j)k+=p.casse(j);
            briquesCassees=std::max(k,briquesCassees);
            maxVivant=std::max(maxVivant,p.etat().Lives);
            if(!k)assert(p.etat().Travel<cloisonbriques::z);
            for(const auto& ev:p.evenements())if(ev.Type==B::PowerUp){
                assert((ev.Aux==int(ERicocheyPowerUpKind::Shield)&&p.casse(centrale))||
                       (ev.Aux==int(ERicocheyPowerUpKind::Multi)&&p.casse(haute)));
                ++local;
            }
            if(p.casse(centrale)&&!p.pris(0)&&p.etat().Travel<cloisonbriques::z){
                image.construire(p,format.X,format.Y,false,false);
                for(const auto& o:image.objets)if(o.secteur==0&&int(o.pose.centre.w)==scene::Bonus)capsuleVisible=true;
            }
        }
        assert(p.etat().Stage==niveau+1&&contacts>0&&briquesCassees>=1&&maxVivant==5&&p.etat().Lives==5);
        assert(!local||capsuleVisible);
        collectes+=local;
        printf("Cloison %gx%g : %d axes étanches, %d vrais contacts, %d briques enlevées, %d collecte(s), traversée normale.\n",
            format.X,format.Y,echantillons,contacts,briquesCassees,local);
    }
    assert(collectes>=1);
}
