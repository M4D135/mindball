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
    son::tripAllure(t.largeur);
    // Chez lui, avant de partir et au petit jour ; et ce qui attend au sommet.
    const bool matin=e.phase==trip::Phase::Fin&&e.matin;
    son::tripChezLui(matin||e.sortie<1.f?e.scene:-1,matin,e.horloge);
    const auto& r=t.aventure.boss;
    const bool la=r.active()&&r.fiche;
    son::tripRencontre(!la?0:r.fiche->salle?2+std::clamp(r.quoi-rencontre::kPremiereSalle,0,7):1,
        !la?0.f:r.fiche->but>0?float(r.points)/float(r.fiche->but):r.fiche->salle?1.f-r.reste/std::max(1.f,r.fiche->duree):1.f-r.vie());
    for(const auto& s:t.signaux)switch(s.sorte){
        case Signal::Objet:son::tripObjet(s.genre);break;
        // x, y : de -1 à 1 sur la vitre touchée (x vers la droite, y vers le bas).
        case Signal::Coup:son::tripCoup(s.genre,s.niveau,s.x,s.y,s.change);break;
        case Signal::Rate:son::tripRate(s.genre,s.niveau);break;
        case Signal::Anneau:son::tripAnneau(s.genre,s.niveau,s.x,s.rang);break;
        case Signal::Rencontre:son::tripFait(s.genre,s.x,s.y);break;
        case Signal::Butin:son::tripButin(s.genre%32,s.x,s.genre/32);break;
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
    const auto& a=t.aventure;
    std::printf("aventure : %d gardiens venus, %d vaincus, %d coups reçus, %d trouvailles sur %d, %d éclats, %d charmes, %d épreuves dont %d gagnées, il est %s, %d souffles, clins d'œil %02x ;",a.venus,a.vaincus,a.blessures,a.ramasses,a.laches,a.bonus.gagnes,a.bonus.total(),a.salles,a.reussies,nuit::heure(nuit::minutes(a.laNuit),0).c_str(),a.laNuit.souffles,a.trouves);
    for(int i=0;i<bonus::kCharmes;++i)if(a.bonus.charmes[size_t(i)])std::printf(" %s",bonus::kNomsCharmes[i].nom[0]);
    std::printf("\nbilan %s %.0f s : renvois %u (dont jumelles %u), ratés %u, objets %u, voyages %u (Prisme %u, Dub %u, Enfer %u), "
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
    const double moyenne=b.allurePas?b.allureSomme/double(b.allurePas):0.;
    std::printf("mesures {\"scenario\":\"%s\",\"pilote\":\"%s\",\"duree\":%.0f,\"vols\":[",
        nomScenario(scenario),nomPilote(piloteChoisi()),secondes);
    for(size_t i=0;i<b.vols.size();++i)std::printf("%s%.1f",i?",":"",double(b.vols[i]));
    std::printf("],\"genres\":[");
    for(size_t i=0;i<b.genres.size();++i)std::printf("%s%d",i?",":"",b.genres[i]);
    std::printf("],\"nu_avant\":%.1f,\"nu_apres\":%.1f,\"ondes\":[",double(b.nuAvant),double(b.nuApres));
    for(size_t i=0;i<b.ondes.size();++i)std::printf("%s%.1f",i?",":"",double(b.ondes[i]));
    std::printf("],\"allure_moyenne\":%.1f,\"allure_pointe\":%.1f,\"anneaux\":%u,\"anneaux_manques\":%u,"
        "\"murs\":%u,\"murs_touches\":%u,\"rates\":%u,\"rates_libres\":%u,\"absence_max\":%.1f,\"metres\":%.1f}\n",
        moyenne,double(b.allurePointe),b.anneaux,b.anneauxManques,b.mursOuverts,b.mursTouches,
        b.rates,b.ratesLibres,double(b.attenteMax),double(b.metres));
}
}
