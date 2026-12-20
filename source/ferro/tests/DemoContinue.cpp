#include "BancDemo.hpp"
#include "ChampRaquetteAudit.hpp"
#include "LootRaquette.hpp"
#include <cstdio>

namespace {
using namespace demoqa;
using Genre=realisationdemo::Genre;
using E=ERicocheySimEvent;
using B=ERicocheyPowerUpKind;

// Recalcul sur les positions avant/après, indépendamment du journal de collecte.
// La présentation de référence ramasse les deux objets avec la raquette.
void prise(const Partie& jeu,const Partie& avant,const FRicocheySimEventRecord& ev){
    const auto& e=jeu.etat();
    exiger(avant.etat().Stage==e.Stage&&jeu.demiRaquette()==avant.demiRaquette(),"Section de prise");
    const auto m=jeu.monde();
    const double demi=jeu.demiRaquette(),ep=FRicocheyOriginalArtSpec::PaddleDepth;
    const auto centre=[&](const FRicocheySimulationState& s){
        return lootvol::P{s.Paddle.X*std::max(40.,m.X-demi),-s.Paddle.Y*std::max(40.,m.Y-demi),s.Travel+ep};
    };
    int changes=0;
    for(int i=0;i<jeu.stage().PowerUps.Num();++i){
        if(avant.pris(i)||!jeu.pris(i))continue;
        const auto& item=jeu.stage().PowerUps[i];
        const auto t=lootvol::contactRaquette(centre(avant.etat()),centre(e),{item.X,item.Y,item.Z},{demi,demi,ep*.5});
        exiger(t>=0&&t<=1,"Aucun contact physique avec la capsule");
        exiger((e.Tick==12631&&item.Kind=="fog"&&ev.Aux==int(B::Fog))||
               (e.Tick==15244&&item.Kind=="life"&&ev.Aux==int(B::Life)),"Prise inattendue");
        std::printf("PRISE t=%lld S%d objet=%s raquette=%.5f score=%d vies=%d\n",
                    (long long)e.Tick,e.Stage+1,item.Kind.c_str(),t,e.Score,e.Lives);
        ++changes;
    }
    exiger(changes==1,"Prise manquante ou double");
}
}

int main(){
    using namespace demoqa;
    Partie infini{ERicocheyBareme::Ferro};
    infini.fenetre(largeur,hauteur);
    exiger(infini.demarrerInfiniQA(Partie::grainePresentation,0,1),"Infini temoin");
    infini.croisiereRapide(false);
    champraquette::Resultat audit;
    scene::Scene scene;
    realisationdemo::Realisateur normal,confort;
    std::array<int,4> plans{};
    uint64 trace=0x9e3779b97f4a7c15ULL;
    int epaisseur=0;
    int turbo=0,poussee=0,ramasses=0,franchis=0,portesVue=0,actions=0,nbOndes=0;
    float focale=0;
    double base=0,z=0,avanceMax=0,recul=0;
    fx::V origine{};
    auto poses=serieObservee([&](const Partie& jeu,const FRicocheyInputFrame& in,const fx::Effets& effets,
                                  const realisationdemo::Plan& plan,bool boost){
        const auto& e=jeu.etat();
        const auto& a=infini.etat();
        const auto tick=e.Tick;
        const auto cle=jeu.trajectoireQA();
        exiger(e.Mode==ERicocheyRunMode::Infinite&&tick==a.Tick+1,"Continuite");
        champraquette::lire(audit,jeu,a,infini.stage(),"Demo continue");
        for(const auto& ev:jeu.evenements()){
            if(ev.Type==E::PowerUp){prise(jeu,infini,ev);++ramasses;}
            if(ev.Type==E::GatePass)++franchis;
            if(ev.Type==E::WallBounce&&tick==1614){
                origine=fx::Effets::impactParoi(ev,e.Travel,jeu.monde());
                ++nbOndes;
            }
        }
        if(tick>=1614&&tick<=1689){
            const auto f=effets.onde(false);
            exiger(nbOndes==1&&origine.x>0&&f.x==origine.x&&f.y==origine.y&&f.z==origine.z&&
                   std::abs(f.w-(.001+(tick-1614)/(120.*1.18)))<.00001&&effets.onde(false,1).w==0,
                   "Front sans impact unique ou deplace");
        }
        if(tick==1614)std::printf("PAROI t=1614 x=%.3f y=%.3f z=%.3f\n",origine.x,origine.y,origine.z);
        turbo+=boost;poussee+=in.bBoost;
        const bool vision=effets.doseCapsule(false)>.001f;
        actions+=vision;
        normal.pas(jeu,false,false,largeur,hauteur,vision);
        confort.pas(jeu,true,true,largeur,hauteur,vision);
        exiger(!normal.plan&&!confort.plan,"Plan exterieur en jeu ou Confort");
        ++plans[int(plan.genre)];
        if(plan){
            exiger(!vision&&!realisationdemo::actionVisible(jeu)&&!realisationdemo::rebondPorteur(jeu),
                   "Action masquee par un plan exterieur");
            const double coque=realisationdemo::positionNavette(jeu);
            exiger(coque+155.<e.Travel&&realisationdemo::navetteCadree(plan,coque,float(largeur)/hauteur,float(jeu.monde().Y)),
                   "Navette mal cadree");
        }
        // La scène de base est toujours le cockpit. Seul le réalisateur
        // de la Démo peut ensuite remplacer cette vue par un plan extérieur.
#if __has_include("VitrailVortex.hpp")
        scene.construire(jeu,largeur,hauteur,false,false,&effets,true,true,true,true,true,false,true,nullptr,false);
#else
        scene.construire(jeu,largeur,hauteur,false,false,&effets,true,true,true,true,nullptr,false,false);
#endif
        const auto& v=scene.vue;
        if(tick==1)focale=v.projection.z;
        if(e.Stage!=a.Stage){
            exiger(e.Stage==a.Stage+1,"Saut de section");
            base+=infini.stage().Span;
        }
        exiger(v.oeil.x==0&&v.oeil.y==0&&v.projection.z==focale&&std::abs(v.oeil.z-(e.Travel-focale))<.002,
               "Derive au cockpit");
        // Tester le passage au Z vraiment soumis au rendu. La prédiction
        // d'obstruction du pilote emploie une focale dynamique distincte.
        if(!plan){
            const auto& secteur=jeu.stage();
            for(const auto& porte:secteur.Gates){
                if(v.oeil.z<porte.Z||v.oeil.z>porte.Z+std::clamp(porte.Thickness,40.f,700.f))continue;
                ++epaisseur;
                exiger(champraquette::admet(porte,FVector2D::ZeroVector,jeu.monde(),jeu.temps(),21.f),
                       "Oeil dans un montant");
            }
            for(int i=0;i<secteur.Obstacles.Num();++i){
                const auto& o=secteur.Obstacles[i];
                if(jeu.casse(i))continue;
                const auto a=o.RotationY*PI/180.f,b=o.RotationX*PI/180.f;
                const auto r=.5*(o.Depth*std::abs(std::cos(a)*std::cos(b))+
                                  o.Width*std::abs(std::sin(a))+o.Height*std::abs(std::sin(b)));
                if(std::abs((o.Z+o.Depth*.5)-v.oeil.z)>r)continue;
                exiger(!FRicocheyLevelPack::ObstacleContainsBall(o,FVector2D::ZeroVector,jeu.temps(),jeu.monde(),21.f),
                       "Oeil dans un obstacle");
            }
        }
        const double monde=base+v.oeil.z;
        if(tick>1){
            recul=std::max(recul,z-monde);
            avanceMax=std::max(avanceMax,monde-z);
            for(const auto& porte:jeu.stage().Gates)if(z<base+porte.Z&&monde>=base+porte.Z){
                exiger(!plan,"Coupe de camera dans une porte");
                ++portesVue;
            }
        }
        z=monde;
        // Même entrée dans une partie Infini ordinaire. Aucun état de
        // simulation n'est recopié entre les deux instances.
        infini.pas(in);
        exiger(jeu.trajectoireQA()==cle&&infini.trajectoireQA()==cle&&infini.etat().Score==e.Score&&
               infini.etat().Lives==e.Lives&&infini.evenements().Num()==jeu.evenements().Num(),
               "Divergence entre Infini et Demo");
        trace=(trace^cle)*0x100000001b3ULL;
    });
    exiger(poses.at(0).boost&&poses[0].jeu.etat().Speed>850&&poses[3].plan.genre==Genre::Poursuite&&
           poses[8].plan.genre==Genre::Laterale&&!poses[10].plan&&poses[11].plan.genre==Genre::Passage&&
           poses[12].plan.genre==Genre::Passage&&poses[11].plan.oeil.z==poses[12].plan.oeil.z&&
           !poses[13].plan,"Suite de plans inattendue");
    exiger(poses[15].effets.capsuleSon==B::Fog&&poses[16].effets.doseCapsule(false)>.99f&&
           !poses[17].effets.capsuleActive()&&poses[18].effets.capsuleSon==B::Life,"Cycle de capsule");
    exiger(ramasses==2&&poses.back().effets.bonusVisuels==2&&actions>0&&franchis>0&&turbo>0&&
           audit.opaque==0&&audit.ligneOpaque==0&&portesVue==38&&epaisseur>0&&recul<.002&&avanceMax<=1400./120+.002,
           "Bilan du vol");
    for(const auto& p:poses)
        std::printf("%s t=%lld S%d plan=%d boost=%d dose=%.4f onde=%.4f\n",p.nom.c_str(),
            (long long)p.jeu.etat().Tick,p.jeu.etat().Stage+1,int(p.plan.genre),p.boost,
            p.effets.doseCapsule(false),p.effets.onde(false).w);
    std::printf("VUE portes=%d interieur=%d XY=0 recul=%.6f avanceMax=%.6f focale=%.5f plans=%d,%d,%d,%d\n",
                portesVue,epaisseur,recul,avanceMax,focale,plans[0],plans[1],plans[2],plans[3]);
    const auto& fin=infini.etat();
    std::printf("DEMO pas=%lld raccords=%d score=%d vies=%d turbo=%d commandesBoost=%d prises=%d "
                "vision=%d GatePass=%d renvois=%d opaques=%d lignesOpaques=%d trace=%016llx\n",
                (long long)fin.Tick,fin.Stage,fin.Score,fin.Lives,turbo,poussee,ramasses,actions,
                franchis,audit.vol,audit.opaque,audit.ligneOpaque,(unsigned long long)trace);
}
