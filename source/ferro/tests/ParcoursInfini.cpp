#include "Infini.hpp"
#include "Partie.hpp"
#include "LootEnVol.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <cstdlib>
#include <set>

// Le jeu relance Infini depuis le début. Le choix de graine ne sert
// qu'aux vols reproductibles, sans chargement d'un profil et sans pose QA.
namespace {
using Mode=ERicocheyRunMode;
using E=ERicocheySimEvent;
using N=FRicocheyLevelPack;
using Stage=FRicocheyStageData;
using U=unsigned long long;
constexpr int sections=256;
struct Format{int w,h;};
constexpr Format tailles[]={{1100,690},{440,680},{2500,1000},{1376,774}};
void exiger(bool ok,const char* cause,int vol=-1,int section=-1){
    if(!ok){
        std::fprintf(stderr,"ParcoursInfini echec %s vol=%d S%d\n",cause,vol,section+1);
        std::abort();
    }
}

// Défaite sous commandes ordinaires. Faire rater la balle en maintenant
// la raquette à l'opposé de son retour, sans avancer ni injecter une perte.
void rater(Partie& jeu){
    const auto debut=jeu.etat().Tick;
    int rates=0;
    while(!jeu.perdu()&&jeu.etat().Tick-debut<120*180){
        FRicocheyInputFrame in{};
        in.bPaddleAbsolute=true;
        in.bLaunch=jeu.etat().bBallStuck;
        in.PaddleX=jeu.etat().Ball.X<0?.96f:-.96f;
        in.PaddleY=jeu.etat().Ball.Y<0?.96f:-.96f;
        jeu.pas(in);
        for(const auto& e:jeu.evenements())rates+=e.Type==E::PaddleMiss;
    }
    exiger(jeu.perdu()&&jeu.etat().Lives==0&&rates>=5&&!jeu.victoire(),"defaite");
    const auto t=jeu.etat().Tick;
    jeu.pas(jeu.pilotePresentation());
    exiger(jeu.etat().Tick==t&&jeu.perdu(),"attente de relance");
}
void relances(){
    std::set<std::array<float,4>> departs;
    for(bool nouvellePartie:{false,true}){
        Partie jeu{ERicocheyBareme::Ferro};
        jeu.fenetre(1100,690);
        exiger(jeu.demarrer(Mode::Infinite),"demarrage");
        for(int n=0;n<=6;++n){
            const auto& e=jeu.etat();
            exiger(e.Mode==Mode::Infinite&&e.Tick==0&&e.Stage==0&&e.Score==0&&e.Travel==0&&
                   e.Lives==5&&e.Speed==0&&e.Combo==0&&e.TimeoutCount==0&&!e.bShield&&
                   !e.bBallStuck&&!e.bServiceDiffere&&!e.bTwinActive&&e.ExtraBalls.IsEmpty()&&
                   e.GlueArmTime==0&&e.FogTime==0&&e.PaddleBonusScale==1&&jeu.lootEnVol()&&
                   jeu.collecteRaquette()&&!jeu.pointVoyageLoot()&&jeu.nbStages()==2&&jeu.suivant()&&
                   jeu.boost()==0&&jeu.chocCoque()==0&&jeu.contactsVisuels().IsEmpty(),"etat neuf");
            for(int k=0;k<jeu.stage().PowerUps.Num();++k)exiger(!jeu.pris(k),"ancienne prise");
            const auto& a=jeu.stage();
            const auto& b=*jeu.suivant();
            exiger(departs.insert({a.Span,a.Gates[0].Z,b.Span,b.Gates[0].Z}).second,"plan repete");
            if(n==6)break;
            rater(jeu);
            if(nouvellePartie){
                jeu=Partie{ERicocheyBareme::Ferro};
                jeu.fenetre(1100,690);
                exiger(jeu.demarrer(Mode::Infinite),"nouveau vol");
            }else jeu.rejouer();
        }
        for(int i=0;i<240;++i)jeu.pas(jeu.pilotePresentation());
        exiger(jeu.etat().Tick==240&&jeu.etat().Travel>0&&!jeu.perdu(),"nouveau service");
    }
    std::printf("RELANCES defaites=12 rejouer=6 nouveau=6 plans_distincts=%zu\n",departs.size());
}

// Positions réelles et propriétés des volumes, jusqu'au secteur d'aperçu.
// Les deux secteurs sont reconstruits à partir du même numéro et de la
// même graine indépendamment du recyclage des emplacements dans Partie.
void plan(const Stage& a,int s,uint64_t graine){
    auto b=infini::secteur(s,graine);
    lootvol::placerInfini(b,graine,s);
    exiger(a.Name==b.Name&&a.Span==b.Span&&a.Gates.Num()==b.Gates.Num()&&
           a.Obstacles.Num()==b.Obstacles.Num()&&a.PowerUps.Num()==b.PowerUps.Num()&&
           a.Theme.Hue==b.Theme.Hue&&a.Theme.AtelierMusical==b.Theme.AtelierMusical,"plan");
    for(int i=0;i<a.Gates.Num();++i){
        const auto& x=a.Gates[i];const auto& y=b.Gates[i];
        exiger(x.Z==y.Z&&x.Thickness==y.Thickness&&x.Holes.Num()==y.Holes.Num(),"porte");
        for(int j=0;j<x.Holes.Num();++j){
            const auto& h=x.Holes[j];const auto& k=y.Holes[j];
            exiger(h.Shape==k.Shape&&h.Mode==k.Mode&&h.Axis==k.Axis&&h.X==k.X&&h.Y==k.Y&&h.Width==k.Width&&
                   h.Height==k.Height&&h.Amplitude==k.Amplitude&&h.Period==k.Period&&h.Phase==k.Phase,"trou");
        }
    }
    for(int i=0;i<a.Obstacles.Num();++i){
        const auto& x=a.Obstacles[i];const auto& y=b.Obstacles[i];
        exiger(x.Shape==y.Shape&&x.Mode==y.Mode&&x.X==y.X&&x.Y==y.Y&&x.Z==y.Z&&x.Width==y.Width&&
               x.Height==y.Height&&x.Depth==y.Depth&&x.Angle==y.Angle&&x.Amplitude==y.Amplitude&&
               x.Speed==y.Speed&&x.Phase==y.Phase&&x.HitPoints==y.HitPoints,"obstacle");
    }
    for(int i=0;i<a.PowerUps.Num();++i){
        const auto& x=a.PowerUps[i];const auto& y=b.PowerUps[i];
        exiger(x.Kind==y.Kind&&x.X==y.X&&x.Y==y.Y&&x.Z==y.Z,"prise");
    }
}

// L'axe central est commun à tous les obstacles du même secteur. Vérifier
// un rayon de bille de 40 cm, sur un tour entier, extrema du sinus inclus.
// C'est une vérification géométrique, distincte du vol qui suit.
void axe(uint64_t graine,int id){
    constexpr float tour=6.28318530718f;
    constexpr int phases=32;
    unsigned trous=0,cargos=0;
    for(int s=0;s<sections;++s){
        const auto niveau=infini::secteur(s,graine);
        for(const auto [w,h]:tailles){
            Partie vue;
            vue.fenetre(w,h);
            const auto m=vue.monde();
            for(const auto& g:niveau.Gates){
                exiger(!g.Holes.IsEmpty()&&g.Z>0&&g.Z+g.Thickness<niveau.Span,"borne porte",id,s);
                for(const auto& ouverture:g.Holes){
                    const auto periode=ouverture.Period>0?ouverture.Period:3.f;
                    for(int k=0;k<phases;++k){
                        const auto t=(1.f+float(k)/phases-ouverture.Phase/tour)*periode;
                        const auto e=N::EffectiveOpening(ouverture,t,m);
                        exiger(N::OpeningAdmits(e,FVector2D::ZeroVector,40.f),"axe porte",id,s);
                        ++trous;
                    }
                }
            }
            for(const auto& o:niveau.Obstacles){
                exiger(o.Z>0&&o.Z+o.Depth<niveau.Span,"borne cargo",id,s);
                for(int k=0;k<phases;++k){
                    const auto t=(tour*(1.f+float(k)/phases)-o.Phase)/(o.Speed>0?o.Speed:1.f);
                    exiger(!N::ObstacleContainsBall(o,FVector2D::ZeroVector,t,m,40.f),"axe cargo",id,s);
                    ++cargos;
                }
            }
        }
    }
    std::printf("AXE vol=%d trous=%u cargos=%u formats=4 phases=%d rayon=40\n",id,trous,cargos,phases);
}

// Contre-épreuve du renvoi prolongé devant le premier sas S29 de la
// graine zéro. À partir du même instant du vol arrondi, continuer à
// viser au pixel et tenir l'avance 90 pas. Ne modifier ni pose ni plan.
// Le vol principal poursuit sa course sans bénéficier de cette commande.
void avancer(Partie jeu,int w,int h){
    const auto debut=jeu.etat().Tick;
    const auto z=jeu.etat().Travel;
    const int vie=jeu.etat().Lives,section=jeu.etat().Stage;
    for(int t=0;t<3600&&jeu.etat().Stage==section;++t){
        auto in=jeu.pilotePresentation();
        Partie::souris(in,std::lround((1.+in.PaddleX)*w*.5),std::lround((1.-in.PaddleY)*h*.5),w,h);
        if(t<90)in.bAdvance=true;
        exiger(!in.bGodMode&&in.TravelLimit<0.,"commande contre-epreuve");
        jeu.pas(in);
        exiger(jeu.etat().Lives==vie&&jeu.etat().Tick==debut+t+1,"perte en reprise");
        if(t==0)exiger(jeu.etat().Travel>z,"avance sans effet");
    }
    exiger(jeu.etat().Stage==section+1,"reprise S29");
    std::printf("AVANCE S29 depart=%llu dureeCommande=90 premierPas=1 S30=%llu delai=%llu vies=%d\n",
        U(debut),U(jeu.etat().Tick),U(jeu.etat().Tick-debut),vie);
}

struct Resultat{
    int raccords=0,sync=0,portes=0,sasSync=0,prises=0,boost=0,pertes=0,immobile=0,service=0;
    U pas=0;
};
// Mêmes graines et mêmes contrôles pour les six conduites. Les deux
// parcours de référence sont conservés, y compris leurs défaites.
enum Poussee { Normale, Courte, Aucune };
Resultat voler(uint64_t graine,int id,bool souris,Poussee poussee,std::ofstream& secteurs){
    // Fichier limité à la graine de diagnostic, pilote de simulation seul.
    std::ofstream trace;
    if(id==1&&!souris&&poussee==Normale){
        trace.open("portrait-1.f32",std::ios::binary);
        exiger(bool(trace),"trace portrait");
    }
    const auto [w,h]=tailles[id%4];
    Partie jeu{ERicocheyBareme::Ferro};
    jeu.fenetre(w,h);
    exiger(jeu.demarrerInfiniQA(graine),"graine");
    plan(jeu.stage(),0,graine);
    // Rejouer les mêmes entrées depuis la même graine, sur les huit
    // premiers raccords. Le second jeu ne consulte jamais le pilote.
    Partie temoin{ERicocheyBareme::Ferro};
    temoin.fenetre(w,h);
    exiger(temoin.demarrerInfiniQA(graine),"relecture");
    Resultat r;
    int attente=0,differe=0,lieu=0;
    bool contreEpreuve=false;
    for(int s=0;s<sections;++s){
        exiger(jeu.etat().Stage==s&&jeu.nbStages()==2&&jeu.indiceSuivant()==s+1,"indice",id,s);
        const bool fixe=graine==0&&souris&&poussee==Normale&&s==28;
        const bool mobile=graine==infini::Graine&&souris&&poussee==Aucune&&s==23;
        const bool court=graine==1&&!souris&&poussee==Aucune&&s==7;
        const bool surveiller=fixe||mobile||court;
        const int pertesDebut=r.pertes;
        const int nbPortes=jeu.stage().Gates.Num();
        int arretSecteur=0,renvois=0,franchies=0;
        const auto* futur=jeu.suivant();
        exiger(futur!=nullptr&&futur!=&jeu.stage(),"apercu",id,s);
        plan(*futur,s+1,graine);
        const bool sync=infini::salleSyncope(s,graine)>=0;
        for(int t=0;t<22000&&!jeu.perdu()&&jeu.etat().Stage==s;++t){
            auto in=jeu.pilotePresentation();
            if(poussee==Aucune||(poussee==Courte&&jeu.etat().Travel>=240.))in.bBoost=false;
            if(souris)Partie::souris(in,std::lround((1.+in.PaddleX)*w*.5),
                                       std::lround((1.-in.PaddleY)*h*.5),w,h);
            exiger(!in.bGodMode&&in.bPaddleAbsolute&&std::abs(in.PaddleX)<=1&&std::abs(in.PaddleY)<=1&&
                   in.TravelLimit<0.,"commande",id,s);
            const auto& e=jeu.etat();
            const auto tick=e.Tick;const auto z=e.Travel;const float span=jeu.stage().Span;
            const auto v=e.Lives;const bool collee=e.bBallStuck;
            jeu.pas(in);
            if(trace.is_open()){
                // Un enregistrement par pas. Colonnes décrites dans le dossier de preuve.
                unsigned ev=0;
                for(const auto& x:jeu.evenements())ev=ev*31+1+int(x.Type);
                const std::array<float,16> ligne={float(e.Stage),float(e.Travel),float(e.Speed),
                    float(in.PaddleX),float(in.PaddleY),float(in.bAdvance+2*in.bLaunch+4*in.bBoost),
                    float(e.Ball.X),float(e.Ball.Y),float(e.BallDepth),float(e.BallVelocity.X),
                    float(e.BallVelocity.Y),float(e.BallDepthVelocity),float(e.Score),float(e.Lives),
                    float(e.RandomState),float(ev)};
                trace.write(reinterpret_cast<const char*>(ligne.data()),sizeof(ligne));
                exiger(bool(trace),"ecriture trace");
            }
            if(s<8){
                temoin.pas(in);
                exiger(temoin.trajectoireQA()==jeu.trajectoireQA()&&temoin.etat().Score==e.Score&&
                       temoin.etat().Stage==e.Stage&&temoin.etat().Lives==e.Lives&&temoin.etat().Travel==e.Travel&&
                       temoin.evenements().Num()==jeu.evenements().Num(),"relecture",id,s);
            }
            exiger(e.Tick==tick+1&&!jeu.victoire()&&!jeu.pointVoyageLoot(),"horloge",id,s);
            const double avance=e.Travel-z+(e.Stage!=s?span:0.);
            exiger(avance>=0.&&avance<=1400./120.+.001&&(!collee||avance==0.),"avance",id,s);
            attente=avance==0?attente+1:0;
            arretSecteur=std::max(arretSecteur,attente);
            // La bille peut déjà marquer une porte du secteur suivant.
            // Compter uniquement les validations du secteur courant.
            if(surveiller&&e.Stage==s){
                franchies=0;
                for(int j=0;j<nbPortes;++j)franchies+=jeu.validationSasQA(j);
            }
            // Commande indépendante dans la copie après le ricochet.
            if(fixe&&!contreEpreuve&&attente&&std::any_of(jeu.evenements().begin(),jeu.evenements().end(),
                    [](const auto& ev){return ev.Type==E::WallBounce;})){
                avancer(jeu,w,h);
                contreEpreuve=true;
            }
            differe=e.bServiceDiffere?differe+1:0;
            if(attente>r.immobile){lieu=s+1;r.immobile=attente;}
            r.service=std::max(r.service,differe);
            r.pertes+=e.Lives<v;
            r.boost+=in.bBoost;
            for(const auto& ev:jeu.evenements()){
                if(ev.Type==E::GatePass){++r.portes;r.sasSync+=sync;}
                renvois+=ev.Type==E::PaddleCatch;
                r.prises+=ev.Type==E::PowerUp;
            }
        }
        if(surveiller){
            // S29 et S24 doivent sortir de la boucle en moins d’une seconde.
            // S8 a moins d’un diamètre de recul et doit conserver son résultat.
            exiger(arretSecteur<=(court?547:119)&&renvois>0&&franchies==nbPortes&&
                   jeu.etat().Stage==s+1&&r.pertes==pertesDebut,"renvois en butee",id,s);
            std::printf("PILOTE S%d arret=%d renvois=%d portes=%d S%d=%llu vies=%d\n",
                s+1,arretSecteur,renvois,franchies,s+2,U(jeu.etat().Tick),jeu.etat().Lives);
        }
        secteurs<<id<<' '<<int(poussee)<<' '<<int(souris)<<' '<<s+1<<' '<<jeu.etat().Tick<<' '
                <<jeu.etat().Score<<' '<<jeu.etat().Lives<<' '<<r.pertes<<' '<<r.prises<<' '<<r.portes<<'\n';
        if(jeu.perdu())break;
        exiger(jeu.etat().Stage==s+1&& &jeu.stage()==futur,"raccord",id,s);
        plan(jeu.stage(),s+1,graine);
        ++r.raccords;r.sync+=sync;
    }
    if(poussee==Normale&&graine==0&&souris)exiger(contreEpreuve,"contre-epreuve non jouee");
    r.pas=U(jeu.etat().Tick);
    std::printf("INFINI vol=%d graine=%016llx format=%dx%d souris=%d poussee=%d raccords=%d pas=%llu syncope=%d portes=%d portesSyncope=%d prises=%d boost=%d pertes=%d vies=%d score=%d arretMax=%d salleArret=%d serviceMax=%d\n",
        id,U(graine),w,h,int(souris),int(poussee),r.raccords,r.pas,r.sync,r.portes,r.sasSync,r.prises,r.boost,
        r.pertes,jeu.etat().Lives,jeu.etat().Score,r.immobile,lieu,r.service);
    std::fflush(stdout);
    return r;
}
}
int main(){
    relances();
    constexpr uint64_t graines[]={0,1,2,3,4,5,6,7,1337,infini::Graine,0x755899f8bef5f34aULL,0x3447dc919edb586bULL};
    std::ofstream secteurs("secteurs-infini.txt");
    exiger(bool(secteurs),"fiche de vol");
    int id=0,gagnes=0,raccords=0,sync=0,bloques=0;
    U pas=0;
    for(const auto graine:graines){
        axe(graine,id);
        int passages=0,sansBoost=0,reference=0;
        for(Poussee poussee:{Normale,Courte,Aucune})for(bool souris:{false,true}){
            const auto r=voler(graine,id,souris,poussee,secteurs);
            if(r.raccords==sections){
                exiger(r.sasSync>0&&r.sync>=3&&r.prises>0&&((poussee==Aucune)==(r.boost==0)),"parcours incomplet",id);
                if(poussee==Aucune)++sansBoost;
                else ++passages;
                reference+=poussee==Normale;
                ++gagnes;
            }
            raccords+=r.raccords;sync+=r.sync;pas+=r.pas;
        }
        std::printf("BILAN-GRAINE vol=%d reference=%d court=%d sansBoost=%d\n",id,reference,passages-reference,sansBoost);
        if(!passages||!sansBoost){
            ++bloques;
            std::fprintf(stderr,"Aucun trajet complet %s vol=%d\n",!passages?"en poussee":"sans poussee",id);
        }
        ++id;
    }
    secteurs.close();exiger(bool(secteurs),"fermeture releves");
    std::printf("BILAN graines=%d vols=%d complets=%d raccords=%d syncope=%d pas=%llu\n",id,6*id,gagnes,raccords,sync,pas);
    return bloques?1:0;
}
