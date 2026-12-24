#pragma once
#include "Partie.hpp"
#include "Effets.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <utility>

namespace visionsqa {
namespace detail {
inline void verifier(bool valide,const char* contexte){
    // L'hôte de capture peut être compilé en Release, même en QA.
    if(!valide){
        std::fprintf(stderr,"ParcoursVisions : %s\n",contexte);
        std::abort();
    }
}
inline void reprendre(Partie& p,int section){
    verifier(p.reprendreVoyageLoot({{section,0,200,9,98061,false,2},0x5ba9df300001ULL}),
             "reprise Voyage");
}
struct Rencontre {const char* nom;int section;ERicocheyPowerUpKind genre;};
inline constexpr Rencontre rencontres[]{
    {"bleue",74,ERicocheyPowerUpKind::RealiteBleue},
    {"rouge",74,ERicocheyPowerUpKind::RealiteRouge},
    {"dub",26,ERicocheyPowerUpKind::Ganja}
};
inline constexpr int instants[]{0,600,3500,6000,11500,14000};
inline constexpr fx::V neon{.4f,.8f,1.f,1.f};
}

// Pose de comparaison uniquement. Le même cadrage du premier sas percé et
// des caisses qui le suivent, sans modifier la taille choisie par l'hôte.
inline void decor(Partie& jeu){
    detail::reprendre(jeu,1);
    const auto& s=jeu.stage();
    detail::verifier(s.Gates.Num()&&s.Gates[0].Id=="l01_g00"&&!s.Gates[0].Holes.IsEmpty()&&
                     s.Obstacles.Num()&&s.Obstacles[0].Id=="l01_o00","décor S2");
    jeu.poseQA(s.Gates[0].Z-520.,270.f,1000,139.f);
    jeu.approcheRaquetteQA({.28,-.32},{-.42,.38},270.f,1120.f);
}

// Les prises utilisent le niveau intact, depuis son vrai point de reprise.
// À la collecte, relâcher l'avance et continuer à renvoyer la bille. Le
// pilote et les effets avancent à chaque pas, sans raccourci temporel.
// Le contrôle facultatif du banc CPU reçoit aussi les commandes intermédiaires.
template<class Capture,class Controle>
void parcourir(Capture&& capture,Controle&& controle){
    using detail::verifier;
    for(const auto& r:detail::rencontres){
        Partie p{ERicocheyBareme::Ferro};
        p.fenetre(1100,690);
        detail::reprendre(p,r.section);
        const auto& objets=p.stage().PowerUps;
        const auto cible=std::find_if(objets.begin(),objets.end(),[&](const auto& o){
            return fx::Effets::typeCapsule(o.Kind)==r.genre;
        });
        verifier(cible!=objets.end(),"capsule du Voyage absente");
        fx::Effets effets;
        int prise=-1;
        size_t image=0;
        for(int k=0;k<3000;++k){
            const auto& a=p.etat();
            auto in=p.pilote();
            in.bLaunch=a.bBallStuck;
            in.bAdvance=prise<0&&!in.bLaunch;
            in.bBoost=false;
            if(prise<0&&a.Travel>cible->Z-120.){
                const auto m=p.monde();
                in.bPaddleAbsolute=true;
                in.PaddleX=float(cible->X/(m.X-p.demiRaquette()));
                in.PaddleY=float(-cible->Y/(m.Y-p.demiRaquette()));
            }
            p.pas(in);
            verifier(!p.perdu()&&a.Stage==r.section,"sortie du parcours");
            for(const auto& e:p.evenements())if(e.Type==ERicocheySimEvent::PowerUp){
                verifier(prise<0&&e.Aux==int(r.genre),"collecte inattendue");
                prise=k;
            }
            effets.pas(p,detail::neon,false);
            controle(r,k,prise,in,std::as_const(p),std::as_const(effets));
            // L'image zéro contient l'événement PowerUp lui-même.
            if(prise<0||(k-prise)*1000!=detail::instants[image]*120)continue;
            capture(r.nom,detail::instants[image],std::as_const(p),std::as_const(effets));
            if(++image==std::size(detail::instants))break;
        }
        verifier(image==std::size(detail::instants),"séquence incomplète");
    }
}
template<class Capture>
void parcourir(Capture&& capture){
    parcourir(std::forward<Capture>(capture),[](const auto&...){});
}
}
