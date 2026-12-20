#pragma once
#include "Partie.hpp"
#include <cmath>

// Pilotage automatique du Voyage uniquement. Le pilotage manuel et la Démo
// Infini ne passent jamais ici. La prévision ne possède ni profil ni fenêtre.
class PiloteVoyage {
    struct Plan {int attente=0,boost=0;};
    Plan plan{};
    int age=0,section=-1,largeur=0,hauteur=0;
    int64 prochain=-1;
    // Trois secondes de vol à 120 Hz, réévaluées quatre fois par horizon.
    static constexpr int horizon=360,intervalle=90;
    static FRicocheyInputFrame commande(const Partie& jeu,int w,int h,Plan choix,int n){
        auto in=jeu.pilote();
        // La prévision doit voir la visée après son arrondi au pixel client.
        Partie::souris(in,std::lround((1.+in.PaddleX)*w*.5),
                          std::lround((1.-in.PaddleY)*h*.5),w,h);
        in.bAdvance=n>=choix.attente;
        in.bBoost=n<choix.boost;
        in.bLaunch=jeu.etat().bBallStuck||(in.bAdvance&&!jeu.etat().bAdvanceWasHeld);
        return in;
    }
    static Plan choisir(const Partie& jeu,int w,int h){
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
            if(n==horizon)return choix;
            if(n>duree){duree=n;meilleur=choix;}
        }
        return meilleur;
    }
public:
    static bool mobile(const Partie& jeu){
        if(!jeu.voyageLong())return false;
        for(const auto& porte:jeu.stage().Gates)
            for(const auto& trou:porte.Holes)
                if(trou.Mode=="elevator"||trou.Mode=="slider"||trou.Mode=="grow")return true;
        return false;
    }
    FRicocheyInputFrame pas(const Partie& jeu,int w,int h){
        const auto& e=jeu.etat();
        if(e.Tick!=prochain||section!=e.Stage||w!=largeur||h!=hauteur||age>=intervalle){
            plan=choisir(jeu,w,h);
            age=0;section=e.Stage;largeur=w;hauteur=h;
        }
        prochain=e.Tick+1;
        return commande(jeu,w,h,plan,age++);
    }
};
