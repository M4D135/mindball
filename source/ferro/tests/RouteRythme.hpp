#pragma once
#include "Partie.hpp"
#include "BossVoyage.hpp"
#include "Effets.hpp"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <utility>

// Horloge du banc à 120 Hz. k=0 désigne le premier pas joué après la
// reprise. Une seule simulation continue depuis S105 jusqu'en S107.
namespace rythmeroute {
inline constexpr int largeur=1100,hauteur=690;
inline constexpr int debutBoost=480,finBoost=930; // fin exclusive
inline constexpr int apresNautile=240;

namespace detail {
inline void verifier(bool ok,int k,const char* raison){
    if(!ok){
        std::fprintf(stderr,"RouteRythme k=%d %s\n",k,raison);
        std::abort();
    }
}
inline FRicocheyInputFrame commande(const Partie& p,int k){
    const auto& a=p.etat();
    auto in=p.pilote();
    in.bLaunch=!k||a.bBallStuck;
    in.bAdvance=!a.bBallStuck;
    in.bBoost=in.bAdvance&&k>=debutBoost&&k<finBoost;
    if(bossvoyage::estBoss(p.stage())){
        // Contourner le second ravitaillement central du Nautile pour
        // entendre la fin de la première capsule. Au coin, tenir un axe
        // de la souris en continuant la course normale sur l'autre.
        const auto m=p.monde();
        const double r=p.demiRaquette(),x=m.X-r,y=m.Y-r;
        const double marge=r+31.; // rayon de collecte + 1 cm pour l'arrondi au pixel
        if(std::abs(in.PaddleX*x)<marge&&std::abs(in.PaddleY*y)<marge){
            if(std::abs(a.Paddle.X*x)>=std::abs(a.Paddle.Y*y))in.PaddleX=float(a.Paddle.X);
            else in.PaddleY=float(a.Paddle.Y);
        }
    }
    Partie::souris(in,std::lround((1.+in.PaddleX)*largeur*.5),
                      std::lround((1.-in.PaddleY)*hauteur*.5),largeur,hauteur);
    return in;
}
}
template<class F>
void jouer(F&& observer){
    Partie p{ERicocheyBareme::Ferro};
    p.fenetre(largeur,hauteur);
    const voyage::loot::Point depart{{104,0,12000,5,98128,false,2},0x5ba9df300001ULL};
    detail::verifier(p.reprendreVoyageLoot(depart),-1,"reprise S105");
    fx::Effets effets;
    int prises=0,entree=-1,resolution=-1,sortie=-1;
    bool rapide=false;
    for(int k=0;k<7200;++k){
        const auto in=detail::commande(p,k);
        p.pas(in);
        const auto& a=p.etat();
        detail::verifier(!p.perdu()&&a.Lives==5&&a.Tick==depart.reprise.tick+k+1,k,"continuité");
        rapide|=in.bBoost&&a.Speed>=1400.f;
        for(const auto& evt:p.evenements())if(evt.Type==ERicocheySimEvent::PowerUp){
            ++prises;
            detail::verifier(rapide&&prises==1&&a.Stage==104&&
                evt.Aux==int(ERicocheyPowerUpKind::Bigger),k,"collecte unique de Bigger");
        }
        effets.pas(p,{.4f,.8f,1.f,1.f},false);
        if(a.Stage==105){
            if(entree<0){
                detail::verifier(prises==1&&bossvoyage::requis(p.stage())==4,k,"arrivée au Nautile");
                entree=k;
            }
            if(resolution<0&&p.noyauxDetruits()==4)resolution=k;
        }
        if(a.Stage==106&&sortie<0){
            detail::verifier(resolution>entree&&entree>=0,k,"résolution du Nautile");
            sortie=k;
        }
        observer(k,std::as_const(p),in,std::as_const(effets));
        if(sortie>=0&&k-sortie==apresNautile){
            detail::verifier(a.Stage==106&&prises==1&&!effets.capsuleActive(),k,"fin S107");
            return;
        }
    }
    detail::verifier(false,7200,"parcours inachevé");
}
}
