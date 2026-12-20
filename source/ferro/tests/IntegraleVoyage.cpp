#include "BossVoyage.hpp"
#include "PiloteVoyage.hpp"
#include <chrono>
#include <cstdio>
#include <string_view>

namespace {
using Horloge=std::chrono::steady_clock;
constexpr uint64 graine=0x5ba9df300001ULL;
constexpr int hz=120, plafondArret=120*hz, plafondSection=300*hz;
enum class Conduite { Automatique, Souris, SourisBoost };

FRicocheyInputFrame commande(const Partie& p,PiloteVoyage& pilote,int w,int h,int pas,Conduite conduite){
    const auto& e=p.etat();
    const bool mobile=conduite==Conduite::Automatique?pilote.prevoir(p):PiloteVoyage::mobile(p);
    auto in=mobile?pilote.pas(p,w,h):p.pilote();
    if(conduite==Conduite::Automatique){
        // Commandes du Voyage automatique. La présentation Infini du titre
        // a son propre pilote et reste couverte par PresentationFidele.
        if(e.bBallStuck){in.bAdvance=in.bBoost=false;in.bLaunch=true;}
    }else if(!mobile){
        // Variante de PiloteVoyage.cpp, sans raté imposé en section 2.
        Partie::souris(in,std::lround((1.+in.PaddleX)*w*.5),std::lround((1.-in.PaddleY)*h*.5),w,h);
        in.bAdvance=true;in.bLaunch=e.bBallStuck||!e.bAdvanceWasHeld;
        in.bBoost=conduite==Conduite::SourisBoost&&e.Stage>=2&&pas%960<150;
    }
    return in;
}
bool parcours(int w,int h,Conduite conduite){
    const auto debut=Horloge::now();
    Partie jeu{ERicocheyBareme::Ferro};
    jeu.fenetre(w,h);
    if(!jeu.demarrerVoyageLoot(true,false,graine)||!jeu.pointVoyageLoot()||
       jeu.etat().Stage!=0||jeu.etat().Tick!=0||jeu.nbStages()!=160||
       std::abs(jeu.longueurVoyage()-1800000.)>=8.)return false;
    const auto nominal=jeu.longueurVoyage()/500.;
    std::printf("Voyage %dx%d %s, %.3f m, nominal %.3f s à 5 m/s.\n",w,h,
        conduite==Conduite::Automatique?"automatique":conduite==Conduite::Souris?"souris":"souris + boost",
        jeu.longueurVoyage()/100.,nominal);
    PiloteVoyage pilote;
    int pas=0,entree=0,sections=0,boss=0,pertes=0,reprises=0,boost=0,arret=0,pire=0;
    int essais=0,arretLocal=0,precedent=-1;
    auto point=*jeu.pointVoyageLoot();
    while(!jeu.victoire()){
        const auto& e=jeu.etat();
        const int no=e.Stage,vies=e.Lives;
        const auto tick=e.Tick;
        const double z=e.Travel;
        const bool duel=bossvoyage::estBoss(jeu.stage());
        const int cibles=duel?jeu.noyauxDetruits():jeu.ciblesArcade();
        const int requis=duel?bossvoyage::requis(jeu.stage()):6;
        if(no!=sections||no!=point.reprise.section||jeu.perdu())return false;
        const auto in=commande(jeu,pilote,w,h,pas,conduite);
        if(in.bGodMode||!in.bPaddleAbsolute||std::abs(in.PaddleX)>1.||std::abs(in.PaddleY)>1.)return false;
        jeu.pas(in);
        ++pas;boost+=in.bBoost;pertes+=e.Lives<vies;
        if(e.Tick!=tick+1||!jeu.pointVoyageLoot())return false;
        if(e.Stage!=no||jeu.victoire()){
            const auto& nouveau=*jeu.pointVoyageLoot();
            if(jeu.perdu()||(!jeu.victoire()&&e.Stage!=no+1)||cibles!=requis||
               nouveau.reprise.section!=no+1||nouveau.reprise!=jeu.sauvegardeVoyage()||
               voyage::loot::decoder(voyage::loot::encoder(nouveau))!=nouveau)return false;
            // Non-régression des attentes longues devant les trois sas.
            // Uniquement un constat du banc, jamais une commande du pilote.
            if(conduite==Conduite::Automatique&&(no==1||no==47||no==108)&&arretLocal>10*hz){
                std::printf("Attente prolongée S%03d, %.2f s.\n",no+1,arretLocal/double(hz));
                return false;
            }
            ++sections;boss+=duel;
            std::printf("S%03d %s pas=%d durée=%.2f s arrêt_max=%.2f s vies=%d score=%d reprises=%d\n",
                        sections,duel?"boss":"sas",pas,(pas-entree)/double(hz),arretLocal/double(hz),e.Lives,e.Score,essais);
            point=nouveau;
            entree=pas;arret=arretLocal=essais=0;precedent=-1;
            continue;
        }
        if(*jeu.pointVoyageLoot()!=point)return false;
        if(jeu.perdu()){
            const auto relu=voyage::loot::decoder(voyage::loot::encoder(point));
            const int duree=int(e.Tick-point.reprise.tick);
            std::printf("DÉFAITE S%03d pas=%d retour au point t=%lld avec %d vies.\n",no+1,pas,
                        static_cast<long long>(point.reprise.tick),point.reprise.vies);
            if(!relu||*relu!=point||(essais>=2&&duree==precedent)||essais>=3)return false;
            precedent=duree;
            jeu=Partie{ERicocheyBareme::Ferro};jeu.fenetre(w,h);
            if(!jeu.reprendreVoyageLoot(*relu)||jeu.sauvegardeVoyage()!=point.reprise||
               jeu.pointVoyageLoot()!=point||jeu.etat().Travel!=0.)return false;
            pilote={};arret=0;++essais;++reprises;
            continue;
        }
        // Un noyau ou une cible détruite compte comme une progression.
        arret=e.Travel==z&&cibles==(duel?jeu.noyauxDetruits():jeu.ciblesArcade())?arret+1:0;
        arretLocal=std::max(arretLocal,arret);pire=std::max(pire,arret);
        if(arret>=plafondArret||pas-entree>=plafondSection){
            std::printf("ARRÊT S%03d pas=%d z=%.2f sans progrès %.2f s, cibles %d/%d, vies %d.\n",
                        no+1,pas,e.Travel,arret/double(hz),cibles,requis,e.Lives);
            return false;
        }
    }
    const double chrono=std::chrono::duration<double>(Horloge::now()-debut).count();
    std::printf("FIN %d sections, %d boss, %d pas, %.3f s simulées reprises incluses, %.3f s conservées, "
                "%.3f s de calcul, arrêt max %.2f s, %d pertes, %d reprises, %d pas boost, score %d.\n",
                sections,boss,pas,pas/double(hz),jeu.etat().Tick/double(hz),chrono,pire/double(hz),
                pertes,reprises,boost,jeu.etat().Score);
    return sections==160&&boss==3&&point.reprise.terminee();
}
}

int main(int argc,char** argv){
    int w=1280,h=828;
    auto conduite=Conduite::Automatique;
    for(int i=1;i<argc;++i){
        std::string_view arg=argv[i];
        if(arg=="--portrait"){w=440;h=690;}
        else if(arg=="--paysage"){w=1100;h=690;}
        else if(arg=="--souris")conduite=Conduite::Souris;
        else if(arg=="--boost")conduite=Conduite::SourisBoost;
        else return 2;
    }
    const bool gagne=parcours(w,h,conduite);
    if(!gagne)std::puts("Voyage incomplet.");
    return gagne?0:1;
}
