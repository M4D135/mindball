// Exporte la sortie du vrai mixeur du jeu, sans ouvrir de sortie système.
#include "Effets.hpp"
#include "Son.hpp"
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <string_view>
#include <thread>

int main(int argc,char** argv){
    using B=ERicocheyPowerUpKind;
    using E=ERicocheySimEvent;
    if(argc!=4)return 2;
    const std::string_view nom=argv[1],mode=argv[2];
    const auto kind=nom=="life"?B::Life:nom=="multi"?B::Multi:nom=="bigger"?B::Bigger:nom=="realite-rouge"?B::RealiteRouge:nom=="realite-bleue"?B::RealiteBleue:nom=="ganja"?B::Ganja:nom=="slow"?B::Slow:nom=="fast"?B::Fast:nom=="glue"?B::Glue:B::Fog;
    const bool confort=mode=="confort"||mode=="dub-confort",sec=mode=="sec";
    const bool dub=mode=="dub"||mode=="dub-confort";
    const bool nonPris=mode=="non-pris", chaud=mode=="confort-chaud";
    if(!confort&&!sec&&!dub&&!nonPris&&!chaud&&mode!="actif")return 2;
    std::ofstream fichier(argv[3],std::ios::binary);
    if(!fichier)return 3;
    auto attendre=[](auto pred){
        for(int i=0;i<3000;++i){
            if(pred())return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        return false;
    };
    son::volumes(.70f,.55f); // niveaux application usuels, aucun volume système
    son::ambiance(true,false,5,0);
    son::voyage(true,2,2,false,false);
    son::detail::demarrer();
    struct Fin { ~Fin(){son::detail::arreter();} } fermer;
    Partie partie;
    const bool debutVoyage=(nom=="life"||nom=="multi"||nom=="bigger")&&!nonPris;
    int collecteVoyage=-1;
    if(debutVoyage){
        if(!partie.demarrerVoyage())return 4;
        partie.fenetre(1100,690);
        for(int tick=0;tick<120*220&&partie.etat().Stage<3&&!partie.perdu();++tick){
            auto entree=partie.pilote();entree.bAdvance=true;entree.bLaunch=partie.etat().bBallStuck;
            partie.pas(entree);
            for(const auto& evt:partie.evenements())if(evt.Type==E::PowerUp&&evt.Aux==int(kind))collecteVoyage=tick;
            if(collecteVoyage>=0)break;
        }
        if(collecteVoyage<0)return 5;
        printf("Voyage sans saut, collecte au pas %d, secteur %d.\n",collecteVoyage,partie.etat().Stage+1);
    }else{
        if(!partie.demarrer(ERicocheyRunMode::Episode1))return 4;
        partie.fenetre(1100,690);
        FRicocheyStageData secteur;secteur.Span=8000;
        FRicocheyPowerUpData objet;
        objet.Id="miroir-capsule";objet.Kind=(nom=="life"||nom=="multi"||nom=="bigger"||nom.starts_with("realite-"))?nom.data():nom=="ganja"?"ganja":nom=="slow"?"slow":nom=="fast"?"fast":nom=="glue"?"glue":"fog";objet.Z=nonPris?7200.f:0.f;
        secteur.PowerUps.Add(objet);partie.sectionCoqueQA(secteur);
    }
    // Conserve la vraie collecte de la simulation, et non un appel direct
    // au filtre à dosage fixe. La scène est un seul sas contrôlé.
    fx::Effets effets;
    bool ramassee=false;
    constexpr int hz=son::detail::frequence, bloc=hz/120;
    std::array<float,bloc*2> pcm;
    float pointe=0.f;
    int premiere=-1,derniere=-1;
    unsigned avances=0,stingers=0;
    uint64 suiviTempo=0;
    for(int tick=0;tick<13*120;++tick){
        const bool pendantConfort=confort||(chaud&&tick>=600);
        if(tick==120){
            if(!debutVoyage)partie.pas({});
            for(const auto& evt:partie.evenements())if(evt.Type==E::PowerUp&&evt.Aux==int(kind))ramassee=true;
            if(ramassee==nonPris)return 5;
            effets.pas(partie,{.4f,.8f,1,1},pendantConfort);
            if(!nonPris&&(!effets.capsuleActive()||effets.capsuleSon!=kind))return 6;
            if(nonPris){
                effets.accentArcade(kind);
                if(effets.capsuleActive()||effets.deformationSon(false)!=0.f)return 6;
            }
        }else effets.avancer(1.f/120.f,pendantConfort);
        if(tick==120||tick==360||tick==670){
            // Le vrai jingle d'interface / service passe dans le même bus
            // que les impacts. Contrôle de lisibilité au milieu du mirage.
            if(tick==120&&!nonPris)son::pas(partie,false);
            else son::lancer();
            if(!attendre(son::detail::voixPreteQA))return 7;
            ++stingers;
        }
        const float dose=effets.deformationSon(pendantConfort);
        if(nonPris&&dose!=0.f)return 6;
        if(dose>.005f){if(premiere<0)premiere=tick;derniere=tick;}
        son::filtreBonus(sec?0.f:dose,effets.capsuleSon,
              dub&&ramassee?son::VarianteCapsule::Ganja:son::VarianteCapsule::Classique,pendantConfort);
        if(!attendre([]{return son::detail::musiquePreteQA(bloc);}))return 8;
        const auto phase=son::detail::melanger(pcm.data(),bloc);
        if(!phase)return 9;
        avances+=1;
        suiviTempo=suiviTempo*1315423911ULL+(phase&0x1ffffffffULL);
        for(const auto sample:pcm){
            if(!std::isfinite(sample)||std::abs(sample)>=1.f)return 10;
            pointe=std::max(pointe,std::abs(sample));
        }
        fichier.write(reinterpret_cast<const char*>(pcm.data()),sizeof(pcm));
    }
    printf("%s %s, %u blocs, %u repères jeu, vrais PowerUp : %d, période filtrée %.3f…%.3f s, crête %.6f, transport %016llx.\n",
           argv[1],argv[2],avances,stingers,ramassee,premiere/120.f,derniere/120.f,pointe,static_cast<unsigned long long>(suiviTempo));
    return fichier&&pointe>.040f?0:11;
}
