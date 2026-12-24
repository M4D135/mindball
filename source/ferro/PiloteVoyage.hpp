#pragma once
#include "Partie.hpp"
#include "BossVoyage.hpp"
#include "RicocheyAutoPilotBrain.h"
#include <algorithm>
#include <cmath>

// Pilotage automatique du Voyage uniquement. Le pilotage manuel et la Démo
// Infini ne passent jamais ici. La prévision ne possède ni profil ni fenêtre.
class PiloteVoyage {
    struct Plan {int attente=0,boost=0;bool recentrer=false;float x=0.f,y=0.f;};
    Plan plan{};
    int attentes=0,age=0,section=-1,largeur=0,hauteur=0;
    int64 prochain=-1,dernierPas=-1;
    double derniereDistance=0.;
    int derniereSection=-1,immobile=0;
    // Trois secondes de vol à 120 Hz, réévaluées quatre fois par horizon.
    static constexpr int horizon=360,intervalle=90;
    static FRicocheyInputFrame commande(const Partie& jeu,int w,int h,Plan choix,int n){
        auto in=jeu.pilote();
        if(choix.recentrer){
            // Décoller le renvoi de la paroi sans dépasser la vitesse habituelle.
            const auto axe=[&](double position,float but,double demiMonde){
                const double pas=FRicocheyAutoPilotBrain::HumanPaddleSpeed/120./
                                 std::max(40.,demiMonde-jeu.demiRaquette());
                return float(std::clamp(std::clamp(double(but),-.9,.9),position-pas,position+pas));
            };
            in.PaddleX=axe(jeu.etat().Paddle.X,in.PaddleX+choix.x,jeu.monde().X);
            in.PaddleY=axe(jeu.etat().Paddle.Y,in.PaddleY+choix.y,jeu.monde().Y);
        }
        // La prévision doit voir la visée après son arrondi au pixel client.
        Partie::souris(in,std::lround((1.+in.PaddleX)*w*.5),
                          std::lround((1.-in.PaddleY)*h*.5),w,h);
        in.bAdvance=n>=choix.attente;
        in.bBoost=n<choix.boost;
        in.bLaunch=jeu.etat().bBallStuck||(in.bAdvance&&!jeu.etat().bAdvanceWasHeld);
        return in;
    }
    static Plan choisir(const Partie& jeu,int w,int h,bool repartir){
        // Continuer si possible, sinon passer plus tôt au boost ou laisser
        // l'ouverture revenir. En dernier recours garder le plus long répit.
        constexpr Plan essais[]={{},{0,6},{0,18},{0,48},{3},{6},{9},{12},{16},
                                  {21},{27},{34},{41},{50},{62},{75},{90}};
        Plan meilleur{};
        int duree=-1;
        for(const Plan choix:essais){
            Partie copie=jeu;
            int n=0;
            for(;n<horizon;++n){
                copie.pas(commande(copie,w,h,choix,n));
                if(copie.perdu()||copie.etat().Lives<jeu.etat().Lives)break;
                if(copie.etat().Stage!=jeu.etat().Stage)return choix;
            }
            // Après six secondes de reports complets, essayer le premier
            // déplacement sûr jusqu'à la prochaine décision. Exiger les
            // trois secondes d'un seul bloc peut reconduire indéfiniment
            // une attente dont la fin est toujours au pas de recalcul.
            if(n==horizon||(repartir&&n>=intervalle))return choix;
            if(n>duree){duree=n;meilleur=choix;}
        }
        // Si attendre encore tout un intervalle ne mène à aucun passage sûr,
        // rompre les renvois identiques le long du mur. Tester la nouvelle
        // visée avec les mêmes collisions avant de jouer cet intervalle.
        if(meilleur.attente==intervalle&&jeu.etat().Speed==0.){
            const Plan essai{intervalle,0,true};
            Partie copie=jeu;
            for(int n=0;n<intervalle;++n){
                copie.pas(commande(copie,w,h,essai,n));
                if(copie.perdu()||copie.etat().Lives<jeu.etat().Lives)return meilleur;
            }
            return essai;
        }
        return meilleur;
    }
    // Après 30 s dans un duel V3, changer le point de renvoi si des
    // noyaux résistent. Les quatre visées passent par la même limite de
    // vitesse, le même arrondi souris et les mêmes contacts que le jeu.
    static Plan duel(const Partie& jeu,int w,int h){
        constexpr Plan essais[]={{0,0,true,.12f},{0,0,true,-.12f},{0,0,true,0.f,.12f},{0,0,true,0.f,-.12f}};
        const int phase=int(jeu.etat().Tick/intervalle)%4;
        Plan secours{};
        for(int i=0;i<4;++i){
            const auto choix=essais[(phase+i)%4];
            Partie copie=jeu;
            for(int n=0;n<intervalle;++n){
                copie.pas(commande(copie,w,h,choix,n));
                if(copie.perdu()||copie.etat().Lives<jeu.etat().Lives)break;
                if(copie.noyauxDetruits()>jeu.noyauxDetruits())return choix;
                if(n+1==intervalle&&!secours.recentrer)secours=choix;
            }
        }
        return secours;
    }
public:
    static bool mobile(const Partie& jeu){
        if(!jeu.voyageLong())return false;
        if(bossvoyage::estBoss(jeu.stage())&&jeu.pointVoyageLoot()&&
           jeu.etat().Tick-jeu.pointVoyageLoot()->reprise.tick>30*120&&
           jeu.noyauxDetruits()<bossvoyage::requis(jeu.stage()))return true;
        for(const auto& porte:jeu.stage().Gates)
            for(const auto& trou:porte.Holes)
                if(trou.Mode=="elevator"||trou.Mode=="slider"||trou.Mode=="grow")return true;
        return false;
    }
    // Dans le seul Voyage automatique, ne pas reconduire une attente
    // de 4,5 secondes devant une porte fixe. Le premier stand de tir et
    // les boss ont leurs propres conditions de sortie. Finir les 90 pas
    // du plan, car une seule impulsion ne suffit pas à sortir des rebonds.
    bool prevoir(const Partie& jeu){
        if(!jeu.voyageLong())return false;
        const auto& e=jeu.etat();
        if(e.Tick!=dernierPas+1||e.Stage!=derniereSection||e.Travel!=derniereDistance)immobile=0;
        else ++immobile;
        dernierPas=e.Tick;derniereSection=e.Stage;derniereDistance=e.Travel;
        if(mobile(jeu))return true;
        if(!e.Stage||bossvoyage::estBoss(jeu.stage()))return false;
        return immobile>=6*intervalle||(age<intervalle&&e.Tick==prochain&&e.Stage==section);
    }
    FRicocheyInputFrame pas(const Partie& jeu,int w,int h){
        const auto& e=jeu.etat();
        const bool nouveau=e.Tick!=prochain||section!=e.Stage||w!=largeur||h!=hauteur;
        if(nouveau||age>=intervalle){
            if(nouveau)attentes=0;
            plan=bossvoyage::estBoss(jeu.stage())?duel(jeu,w,h):choisir(jeu,w,h,attentes>=8);
            attentes=plan.attente==intervalle?std::min(8,attentes+1):0;
            age=0;section=e.Stage;largeur=w;hauteur=h;
        }
        prochain=e.Tick+1;
        return commande(jeu,w,h,plan,age++);
    }
};
