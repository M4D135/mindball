#include "Scene.hpp"
#include <cassert>
#include <cstdio>

// Une reprise valide du vrai Voyage, suivie d'entrées à la raquette :
// aucun téléport, bris injecté, invulnérabilité ni sortie forcée.
static void alternateur(FVector2D format,bool recolter){
    Partie p;p.fenetre(format.X,format.Y);
    using namespace cloisonbriques;
    const bool compact=format.X<format.Y;
    assert(p.reprendreVoyage({sectionPrisme,0,0,5,0,false})&&prisme(p.stage()));
    const auto& s=p.stage();
    assert(s.Gates[0].Holes.Num()==2&&s.Obstacles.Num()==casesPrisme);
    int axes=0;
    for(const auto monde:{p.monde(),FVector2D{900,260}}){
        const auto voieBasse=FRicocheyLevelPack::EffectiveOpening(s.Gates[0].Holes[1],0.f,monde);
        for(float x=-float(monde.X);x<monde.X;x+=4.f)
            for(float y=-float(monde.Y);y<monde.Y;y+=4.f){
                if(!FRicocheyLevelPack::OpeningAdmits(voieBasse,{x,y},18.f))continue;
                bool occupe=false;
                for(const auto& b:s.Obstacles)
                    occupe|=FRicocheyLevelPack::ObstacleContainsBall(b,{x,y},0.f,monde,18.f);
                assert(occupe);++axes;
            }
        for(const int cell:{1,2}){
            const auto v=FRicocheyLevelPack::EffectiveObstacleCenter(s.Obstacles[cell],0.f,monde);
            assert(FRicocheyLevelPack::OpeningAdmits(voieBasse,v,40.f));
            for(int j=0;j<casesPrisme;++j)
                assert(FRicocheyLevelPack::ObstacleContainsBall(s.Obstacles[j],v,0.f,monde,40.f)==(j==cell));
        }
    }
    assert(axes>9500);
    const auto voieHaute=FRicocheyLevelPack::EffectiveOpening(s.Gates[0].Holes[0],0.f,p.monde());
    assert(FRicocheyLevelPack::OpeningAdmits(voieHaute,{0,voieHaute.Y},40.f));
    for(const auto& b:s.Obstacles)
        assert(!FRicocheyLevelPack::ObstacleContainsBall(b,{0,voieHaute.Y},0.f,p.monde(),40.f));
    int bris=0,contacts=0,prises=0;
    for(int tick=0;tick<120*34&&p.etat().Stage==sectionPrisme&&!p.perdu();++tick){
        auto in=p.pilote();in.bBoost=false;in.bAdvance=true;
        if(p.etat().bBallStuck){in.bLaunch=true;in.bAdvance=false;}
        if(recolter){
            if(tick<=18){in.PaddleX=in.PaddleY=0.f;in.bAdvance=false;in.bLaunch=tick==18;}
            if(compact&&p.etat().Travel>1550.f&&tick<520)in.bAdvance=false;
            if(p.etat().Travel>2100.f&&p.etat().Travel<3550.f&&p.casse(2)&&p.etat().BallDepth>600.f){
                in.PaddleX=75.f/std::max(40.,p.monde().X-p.demiRaquette());
                in.PaddleY=-yPrisme/std::max(40.,p.monde().Y-p.demiRaquette());
            }
        }
        p.pas(in);
        if(p.etat().Stage!=sectionPrisme)break;
        contacts+=p.impactObstacle()>=0;
        int n=0;for(int j=0;j<casesPrisme;++j)n+=p.casse(j);
        bris=std::max(n,bris);
        for(const auto& ev:p.evenements())if(ev.Type==ERicocheySimEvent::PowerUp){
            using K=ERicocheyPowerUpKind;
            assert((ev.Aux==int(K::Multi)&&p.casse(dependance(s,0)))||
                   (ev.Aux==int(K::X2)&&p.casse(dependance(s,1))));
            ++prises;
        }
    }
    assert(p.etat().Stage==sectionPrisme+1&&p.etat().Lives==5);
    if(recolter)assert(bris>0&&contacts>0&&prises>0);
    else assert(!bris&&!prises); // vraie dérivation haute intacte en compact
    printf("Alternateur %gx%g : %d axes étanches en bas ; %d contacts, %d cellules retirées, %d capsule(s), passage sans perte.\n",
           format.X,format.Y,axes,contacts,bris,prises);
}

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
    alternateur({440,680},false);
    alternateur({1100,690},true);
    alternateur({440,680},true);
}
