// Voyage automatique V3. Temps en pas de simulation, jamais en temps mural.
// Ce contrôle n'ouvre ni profil ni fenêtre. Le point de reprise est encodé
// par le moteur et relu dans une nouvelle Partie, en mémoire.
#include "PiloteVoyage.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>

namespace {
using Point=voyage::loot::Point;
constexpr int hz=120;
constexpr uint64 graine=0x5ba9df300001ULL;
constexpr int limiteSas=10*hz;   // borne historique étendue à tous les sas
constexpr int limiteDuel=32*hz;  // variation du pilote à 30 s + deux plans de 90 pas et marge
constexpr int limiteSection=60*hz;

void exige(bool ok,const char* raison){
    if(!ok)throw std::runtime_error(raison);
}
struct Attente {
    int suite=0,pic=0;
    void pas(bool bloque){
        suite=bloque?suite+1:0;
        pic=std::max(pic,suite);
    }
};
void ouvrir(Partie& jeu,const Point& point){
    const auto relu=voyage::loot::decoder(voyage::loot::encoder(point));
    jeu.fenetre(1280,828);
    exige(relu==point&&jeu.reprendreVoyageLoot(*relu)&&jeu.pointVoyageLoot()==point&&
          jeu.sauvegardeVoyage()==point.reprise,"relecture V3");
    const auto& e=jeu.etat();
    exige(e.Stage==point.reprise.section&&e.Tick==point.reprise.tick&&e.Score==point.reprise.score&&
          e.Lives==point.reprise.vies&&e.Travel==0&&e.Speed==0&&e.BallDepth==0&&
          !e.bBallStuck&&!e.bServiceDiffere&&!jeu.perdu()&&!jeu.victoire(),"depart hors du point sur");
}
void reprise(const Point& point){
    // Branche indépendante sur le vrai sas S2 du premier parcours.
    exige(point.reprise.section==1&&point.reprise.vies==5,"sas de depart S2");
    Partie jeu{ERicocheyBareme::Ferro};
    ouvrir(jeu,point);
    int rates=0;
    const auto avancer=[](Partie& p,bool rater){
        auto in=p.pilote();
        in.bAdvance=!p.etat().bBallStuck;
        in.bBoost=false;
        in.bLaunch=p.etat().bBallStuck;
        if(rater){
            in.PaddleX=p.etat().Ball.X>0?-1.f:1.f;
            in.PaddleY=p.etat().Ball.Y>0?-1.f:1.f;
        }
        exige(!in.bGodMode&&in.TravelLimit<0,"commande de reprise");
        p.pas(in);
    };
    for(int n=0;n<limiteSection&&!jeu.perdu();++n){
        const bool rater=jeu.etat().Travel>4000.;
        avancer(jeu,rater);
        for(const auto& ev:jeu.evenements())
            if(rater&&ev.Type==ERicocheySimEvent::PaddleMiss)++rates;
        exige(jeu.etat().Stage==1&&jeu.pointVoyageLoot()==point,"V3 modifiee avant la reprise");
    }
    exige(jeu.perdu()&&rates==5&&jeu.etat().Lives==0,"cinq rates attendus");
    const int64 fin=jeu.etat().Tick;
    for(int n=0;n<hz;++n)jeu.pas({});
    exige(jeu.perdu()&&jeu.etat().Tick==fin&&jeu.pointVoyageLoot()==point,"reprise sans demande");
    Partie suite{ERicocheyBareme::Ferro};
    ouvrir(suite,*jeu.pointVoyageLoot());
    int n=0,depart=0;
    Attente attente;
    while(n<limiteSection&&suite.etat().Stage==1){
        const auto& e=suite.etat();
        const auto t=e.Tick;
        const double z=e.Travel;
        exige(suite.pointVoyageLoot()==point,"V3 avancee avant le raccord");
        avancer(suite,false);
        ++n;
        exige(!suite.perdu()&&e.Tick==t+1,"arret de la reprise");
        attente.pas(e.Stage==1&&e.Travel==z);
        if(!depart&&e.Travel>z)depart=n;
    }
    exige(depart>0&&depart<=hz&&attente.pic<=limiteSas&&suite.etat().Stage==2&&
          suite.pointVoyageLoot()&&suite.pointVoyageLoot()->reprise==suite.sauvegardeVoyage()&&
          suite.pointVoyageLoot()->reprise.section==2,"reprise sans progression S2-S3");
    std::printf("REPRISE S002 rates=%d fin=%lld retour=%lld depart=%d attente=%d S003=%d score=%d vies=%d\n",
        rates,(long long)fin,(long long)point.reprise.tick,depart,attente.pic,n,suite.etat().Score,suite.etat().Lives);
}

void campagne(int w,int h){
    Partie jeu{ERicocheyBareme::Ferro};
    jeu.fenetre(w,h);
    exige(jeu.demarrerVoyageLoot(true,false,graine)&&jeu.nbStages()==160&&jeu.etat().Tick==0&&
          jeu.pointVoyageLoot()&&std::abs(jeu.longueurVoyage()-1800000.)<8.,"nouveau Voyage");
    PiloteVoyage pilote;
    auto point=*jeu.pointVoyageLoot();
    int duels=0,pireSas=0,pireDuel=0,pireObjectif=0,pireSortie=0;
    for(int s=0;s<160;++s){
        const auto& e=jeu.etat();
        exige(!jeu.victoire()&&e.Stage==s&&point.reprise.section==s,"section manquante");
        const bool boss=bossvoyage::estBoss(jeu.stage());
        const int requis=boss?bossvoyage::requis(jeu.stage()):s==0?6:0;
        exige(!boss||requis>0,"boss sans module");
        const auto detruits=[&](){return boss?jeu.noyauxDetruits():s==0?jeu.ciblesArcade():0;};
        // La bille peut détruire un module avant le passage de la coque.
        const int initial=detruits();
        exige(!requis||initial<requis,"objectif deja termine a l'entree");
        const int ouverture=boss?bossvoyage::dureeOuverture:72;
        int duree=0,finCibles=0,sortie=0,renvois=0;
        Attente immobile,inerte;
        while(e.Stage==s&&!jeu.victoire()){
            const double z=e.Travel;
            const auto tick=e.Tick;
            const int avant=detruits();
            auto in=pilote.prevoir(jeu)?pilote.pas(jeu,w,h):jeu.pilote();
            if(e.bBallStuck){in.bAdvance=in.bBoost=false;in.bLaunch=true;}
            exige(!in.bGodMode&&in.TravelLimit<0&&in.bPaddleAbsolute&&
                  std::abs(in.PaddleX)<=1.&&std::abs(in.PaddleY)<=1.,"commande invalide");
            const bool collee=e.bBallStuck;
            jeu.pas(in);
            ++duree;
            exige(e.Tick==tick+1&&!jeu.perdu()&&jeu.pointVoyageLoot(),"perte ou horloge discontinue");
            exige(!collee||(e.Travel==z&&e.Stage==s),"avance bille collee");
            for(const auto& ev:jeu.evenements())renvois+=ev.Type==ERicocheySimEvent::PaddleCatch;
            exige(duree<=limiteSection,"section > 60 s");
            if(e.Stage!=s||jeu.victoire()){
                exige(avant==requis&&(!requis||sortie),"sortie sans objectif ou ouverture");
                break;
            }
            exige(jeu.pointVoyageLoot()==point&&e.Travel>=z,"point modifie ou recul");
            const int apres=detruits();
            exige(apres>=avant&&apres<=requis,"regression des cibles");
            if(apres>avant&&apres==requis)finCibles=duree;
            if(finCibles&&duree>finCibles&&!sortie&&e.Travel>z){
                sortie=duree-finCibles;
                exige(sortie>ouverture&&sortie<=ouverture+hz,"delai apres ouverture");
            }
            immobile.pas(e.Travel==z);
            // Ni un simple renvoi, ni le score, ni un boost ne sortent du compteur.
            inerte.pas(e.Travel==z&&apres==avant);
            if(inerte.suite>(boss?limiteDuel:limiteSas)){
                std::printf("ARRET %dx%d S%03d pas=%d sansProgres=%d cibles=%d/%d\n",
                    w,h,s+1,duree,inerte.suite,apres,requis);
                throw std::runtime_error("attente prolongee");
            }
        }
        point=*jeu.pointVoyageLoot();
        exige(point.reprise.section==s+1&&point.reprise==jeu.sauvegardeVoyage()&&
              point.graine==graine&&voyage::loot::decoder(voyage::loot::encoder(point))==point,
              "point invalide au passage");
        if(boss){++duels;pireDuel=std::max(pireDuel,inerte.pic);}
        else if(!s)pireObjectif=inerte.pic;
        else pireSas=std::max(pireSas,inerte.pic);
        if(requis)pireSortie=std::max(pireSortie,sortie-ouverture);
        std::printf("VOL %dx%d S%03d %s pas=%d immobile=%d sansProgres=%d detruitsEntree=%d/%d attenteSortie=%d renvois=%d vies=%d score=%d\n",
            w,h,s+1,boss?"boss":s==0?"objectif":"sas",duree,immobile.pic,inerte.pic,initial,requis,sortie,renvois,e.Lives,e.Score);
        if(s==0&&w==1280)reprise(point);
    }
    exige(jeu.victoire()&&duels==3&&point.reprise.terminee(),"fin du Voyage");
    std::printf("FIN %dx%d sections=160 boss=%d pas=%lld sasMax=%d objectifMax=%d duelMax=%d apresOuvertureMax=%d\n",
        w,h,duels,(long long)jeu.etat().Tick,pireSas,pireObjectif,pireDuel,pireSortie);
}
}
int main(){
    try{
        campagne(1280,828);
        campagne(1100,690);
        campagne(440,690);
    }catch(const std::exception& e){
        std::printf("ECHEC AttentesVoyage %s\n",e.what());
        return 1;
    }
    std::puts("PASS AttentesVoyage 480 sections 9 boss 1 reprise");
}
