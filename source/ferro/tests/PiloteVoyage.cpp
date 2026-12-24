#include "PiloteVoyage.hpp"
#include <cassert>
#include <cstdio>

namespace {
constexpr int w=1280,h=828;
constexpr uint64 graine=0x5ba9df300001ULL;
Partie depart(const voyage::loot::Point& point){
    Partie jeu{ERicocheyBareme::Ferro};
    jeu.fenetre(w,h);
    // Décoder exactement le format sur disque, dans un profil de test en mémoire.
    const auto relu=voyage::loot::decoder(voyage::loot::encoder(point));
    assert(relu==point&&jeu.reprendreVoyageLoot(*relu));
    return jeu;
}
FRicocheyInputFrame souris(const FRicocheyInputFrame& pilote){
    FRicocheyInputFrame in{};
    Partie::souris(in,std::lround((1.+pilote.PaddleX)*w*.5),
                      std::lround((1.-pilote.PaddleY)*h*.5),w,h);
    return in;
}
void passage(int phase){
    // Dernier sas du parcours HP. Seule l'horloge d'arrivée varie.
    const voyage::loot::Point point{{28,0,11247,1,55687+phase,false,2},graine};
    auto jeu=depart(point),joueur=depart(point);
    PiloteVoyage pilote;
    if(!phase){
        auto temoin=depart(point);
        for(int i=0;i<4500&&!temoin.perdu()&&temoin.etat().Stage==28;++i){
            auto in=souris(temoin.pilote());
            in.bAdvance=true;in.bLaunch=!i||temoin.etat().bBallStuck;
            temoin.pas(in);
        }
        assert(temoin.perdu()&&temoin.etat().Stage==28&&temoin.pointVoyageLoot()==point);
        std::printf("TEMOIN avance tenue, perte en 29, point intact au pas %lld\n",
                    static_cast<long long>(temoin.etat().Tick));
    }
    bool espace=false;
    int pas=0,attentes=0,boosts=0,sortie=0;
    for(;pas<9500&&jeu.etat().Stage<30;++pas){
        assert(PiloteVoyage::mobile(jeu));
        const auto trace=jeu.trajectoireQA();
        const auto avant=jeu.pointVoyageLoot();
        const auto cmd=pilote.pas(jeu,w,h);
        assert(!cmd.bGodMode&&cmd.bPaddleAbsolute&&jeu.trajectoireQA()==trace&&jeu.pointVoyageLoot()==avant);
        // Le témoin joueur ne reçoit que les pixels souris, Espace et S.
        // Une impulsion de service peut avoir lieu pendant le même pas.
        auto in=souris(cmd);
        in.bAdvance=cmd.bAdvance;
        in.bLaunch=joueur.etat().bBallStuck||(in.bAdvance&&!espace);
        in.bBoost=cmd.bBoost;
        espace=in.bAdvance;
        attentes+=!in.bAdvance;
        boosts+=in.bBoost;
        jeu.pas(cmd);joueur.pas(in);
        assert(!jeu.perdu()&&jeu.etat().Lives>=1&&jeu.trajectoireQA()==joueur.trajectoireQA());
        assert(jeu.pointVoyageLoot()==joueur.pointVoyageLoot()&&jeu.pointVoyageLoot()->reprise.section==jeu.etat().Stage);
        if(jeu.etat().Stage==28)assert(jeu.pointVoyageLoot()==point);
        if(!sortie&&jeu.etat().Stage==29){
            sortie=pas+1;
            if(phase==262){
                assert(sortie==2579&&jeu.etat().Score==11885);
#ifdef RICOCHEY_VOYAGE_VIRAGE
                // Le reliquat du déplacement du dernier pas entre en S30.
                assert(std::abs(jeu.etat().Travel-3.268707053)<1.e-6);
#else
                assert(jeu.etat().Travel==0.);
#endif
            }
        }
    }
    assert(sortie&&jeu.etat().Stage==30&&pas>sortie);
    if(!phase)assert(attentes+boosts>0);
#ifdef RICOCHEY_VOYAGE_VIRAGE
    if(phase==262)assert(jeu.etat().Score==12423&&pas==5290);
#else
    // À la paroi du coulisseau de S30, un tir miroir à la place du tir
    // direct change le score de 48 points sans changer la durée du passage.
    if(phase==262)assert(jeu.etat().Score==12549&&pas==5151);
#endif
    const auto relance=depart(*jeu.pointVoyageLoot());
    assert(relance.etat().Stage==30&&relance.sauvegardeVoyage()==jeu.pointVoyageLoot()->reprise);
    std::printf("PHASE %d S30=%d S31=%d attente=%d boost=%d score=%d vies=%d\n",
                phase,sortie,pas,attentes,boosts,jeu.etat().Score,jeu.etat().Lives);
}
void depuisLaPremiereSalle(){
    Partie jeu{ERicocheyBareme::Ferro};
    jeu.fenetre(w,h);
    assert(jeu.demarrerVoyageLoot(true,false,graine));
    PiloteVoyage pilote;
    int reprises=0,pas=0;
    for(;pas<108000&&jeu.etat().Stage<30;++pas){
        const auto& e=jeu.etat();
        const int section=e.Stage;
        const int vies=e.Lives;
        const bool rater=!reprises&&section==1&&e.Travel>4000.;
        auto in=souris(jeu.pilote());
        in.bAdvance=true;in.bLaunch=e.bBallStuck||!e.bAdvanceWasHeld;
        in.bBoost=section>=2&&pas%960<150;
        if(rater)Partie::souris(in,e.Ball.X>0?0:w,e.Ball.Y>0?h:0,w,h);
        else if(PiloteVoyage::mobile(jeu))in=pilote.pas(jeu,w,h);
        jeu.pas(in);
        if(section>=28)assert(jeu.etat().Lives>=vies);
        if(jeu.perdu()){
            assert(rater&&reprises==0);
            jeu=depart(*jeu.pointVoyageLoot());
            pilote={};++reprises;
        }
    }
    assert(jeu.etat().Stage==30&&reprises==1);
    std::printf("VOYAGE S1-S31 pas=%d reprise_volontaire=%d score=%d vies=%d\n",
                pas,reprises,jeu.etat().Score,jeu.etat().Lives);
}
}
int main(int argc,char** argv){
    if(argc==2&&std::string_view(argv[1])=="--balayage"){
        for(int phase=0;phase<360;++phase)passage(phase);
    }else{
        for(int phase:{0,1,7,15,27,30,60,69,90,109,120,165,240,261,262,277,325,330,355,390})passage(phase);
    }
    depuisLaPremiereSalle();
}
