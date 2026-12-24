// Ce que le jeu dit au son pendant un trip : l'état à chaque pas, puis les
// faits du pas (objet pris, vrai renvoi, raté). Les fonctions son::trip* sont
// dans SonTrip.hpp (muettes tant que l'atelier du son ne les remplace pas).
#pragma once
#include "JeuTrip.hpp"
#include "SonTrip.hpp"
#include <cstdio>
#include <cstring>

namespace jeutrip {
inline void sonner(const Etat& t){
    const auto& e=trip::courant();
    // À l'atterrissage, le niveau redescend en trois secondes vers le sobre.
    const float niveau=e.phase==trip::Phase::Retour?e.niveau*std::clamp(1.f-e.retour,0.f,1.f):e.niveau;
    son::tripEtat(int(e.genre),niveau,e.phase==trip::Phase::Envol,e.penombre);
    for(const auto& s:t.signaux)switch(s.sorte){
        case Signal::Objet:son::tripObjet(s.genre);break;
        // x, y : de -1 à 1 sur la vitre touchée (x vers la droite, y vers le bas).
        case Signal::Coup:son::tripCoup(s.genre,s.niveau,s.x,s.y,s.change);break;
        case Signal::Rate:son::tripRate(s.genre,s.niveau);break;
        case Signal::Choc:break; // il retombe dans son corps : le son de la fin porte son propre choc, au même instant (tripDureeFin)
    }
}
inline int scenario(const char* nom){
    constexpr const char* noms[]{"","prisme","dub","libre","rates","enfer"};
    for(int i=1;i<6;++i)if(nom&&!std::strcmp(nom,noms[i]))return i;
    return -1;
}
inline const char* nomScenario(int s){
    constexpr const char* noms[]{"humain","prisme","dub","libre","rates","enfer"};
    return noms[s>=0&&s<6?s:0];
}
// La ligne de bilan des essais hors écran.
inline void imprimerBilan(const Etat& t,int scenario,double secondes,int images,double msImage){
    const auto& b=t.bilan;
    const auto& e=trip::courant();
    std::printf("bilan %s %.0f s : renvois %u (dont jumelles %u), ratés %u, objets %u, voyages %u (Prisme %u, Dub %u, Enfer %u), "
        "niveau le plus haut %.1f, niveau final %.1f, phase finale %d, premier envol %.1f s, sobre ensuite %.1f s, "
        "allure de la boule %.3f à %.3f (mesurée en vol pendant les trips : %.0f à %.0f cm/s), vitres %d au plus, cloison au plan de la vitre : %u contacts sauvés dont %u rebonds dans sa matière, parties %u, images %d, %.2f ms par image\n",
        nomScenario(scenario),secondes,b.renvois,b.renvoisJumelles,b.rates,b.objets,b.voyages,b.envolsPrisme,b.envolsDub,b.envolsEnfer,
        double(b.niveauMax),double(e.niveau),int(e.phase),double(b.envolA),double(b.sobreA),
        double(b.rythmeMin),double(b.rythmeMax),double(b.vitesseMin>1e8f?0.f:b.vitesseMin),double(b.vitesseMax),
        b.vitresMax,b.contactsGenes,b.rebondsCloison,b.parties,images,msImage);
    const unsigned boules=b.renvois+b.rates;
    std::printf("pilote %s : %u boules sur %u renvoyées (%.1f %%), %.1f renvois par minute, plus longue attente de la boule %.1f s ; départ : boule %.0f cm/s, vitre %.0f cm, angle %.0f %%, fond %.0f cm\n",
        nomPilote(piloteChoisi()),b.renvois,boules,boules?100.*b.renvois/boules:0.,secondes>0?60.*b.renvois/secondes:0.,double(b.attenteMax),
        double(kDepart.vitesse),double(kDepart.vitre),double(kDepart.angle*100.f),double(kFond));
    std::printf("demi-tours au loin : %u sur un mur, %u sur un obstacle, %u sur le voile ; obstacles cassés %u\n",b.toursMur,b.toursObstacle,b.toursVoile,b.casses);
}
}
