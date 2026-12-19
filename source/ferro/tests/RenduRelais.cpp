#include "Son.hpp"
#include "Partie.hpp"
#include "Infini.hpp"
#include "HorlogeMusique.hpp"
#include <array>
#include <chrono>
#include <cmath>
#include <fstream>
#include <thread>

int main(int argc,char** argv){
    using E=ERicocheySimEvent;
    if(argc!=3)return 2;
    const bool actif=std::string_view(argv[1])=="actif";
    std::ofstream fichier(argv[2],std::ios::binary);
    if(!fichier)return 3;
    Partie partie;
    uint64_t secteur=0;
    while(secteur<12&&infini::atelierDuSecteur(secteur,27)!=3)++secteur;
    if(!partie.demarrerInfiniQA(27,secteur)||partie.stage().Theme.AtelierMusical!=3)return 4;
    partie.fenetre(1100,690);
    son::volumes(0.f,.67f); // sortie système non ouverte ; accents musicaux conservés
    son::detail::demarrer();
    struct Fin { ~Fin(){son::detail::arreter();} } fermer;
    son::detail::transmissionRelaisQA(actif);
    son::infini(partie.stage().Theme.AtelierMusical);
    constexpr int hz=son::detail::frequence,bloc=hz/120;
    constexpr unsigned bit=1u<<unsigned(musique::Cue::RelaisTransmission);
    std::array<float,bloc*2> pcm{};
    float pointe=0.f;
    int event=-1,entree=-1;
    const char* nomEvenement="aucun";
    unsigned avant=0;
    uint64 trace=0,transport=0;
    for(int tick=0;tick<17*120;++tick){
        auto in=partie.pilote();
        in.bAdvance=tick>=240&&event<0;in.bBoost=false;
        in.bLaunch=in.bAdvance&&partie.etat().bBallStuck;
        if(!in.bAdvance){in={};in.bPaddleAbsolute=true;}
        partie.pas(in);
        for(const auto& evt:partie.evenements()){
            if(evt.Type==E::GatePass||evt.Type==E::PowerUp){
                if(event<0){event=tick;nomEvenement=evt.Type==E::GatePass?"franchissement":"collecte";}
            }
        }
        son::pas(partie,false);
        son::infini(partie.stage().Theme.AtelierMusical);
        if(partie.etat().Stage!=int(secteur))return 5;
        int tentatives=0;
        while(!son::detail::musiquePreteQA(bloc)&&tentatives++<3000)
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        const auto phase=son::detail::melanger(pcm.data(),bloc);
        if(!phase||tentatives>=3000)return 6;
        const auto m=son::detail::mesuresVoyage();
        if((m.cues&bit)&&!(avant&bit))entree=tick;
        avant=m.cues;
        transport=transport*1315423911ULL+(phase&0x1ffffffffULL);
        trace=trace*1315423911ULL+partie.trajectoireQA();
        for(const auto s:pcm){
            if(!std::isfinite(s)||std::abs(s)>=1.f)return 7;
            pointe=std::max(pointe,std::abs(s));
        }
        fichier.write(reinterpret_cast<const char*>(pcm.data()),sizeof(pcm));
    }
    const auto m=son::detail::mesuresVoyage();
    printf("Salle relais %llu : vrai événement=%d/%s (%.3f s), pont entrée=%d, %u ponts, transport=%016llx, trajectoire=%016llx, crête=%.6f.\n",
           (unsigned long long)secteur,event,nomEvenement,event/120.f,entree,m.ponts,
           (unsigned long long)transport,(unsigned long long)trace,pointe);
    return fichier&&event>=240&&event<900&&pointe>.08f&&
           (actif?(entree>=event&&entree-event<260&&m.ponts==3):(entree<0&&m.ponts==1))?0:8;
}
