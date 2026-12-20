// Rejouer la même graine depuis le départ, sans pose ni commande spéciale.
// Le témoin indépendant ne change que le bouton d'avance pendant 28 pas.
#include "Partie.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <string_view>

namespace {
using E=ERicocheySimEvent;
void verifier(bool ok,const char* cause){if(!ok)throw std::runtime_error(cause);}
void essai(bool initial,bool impulsion){
    Partie jeu{ERicocheyBareme::Ferro};
    jeu.fenetre(2500,1000);
    verifier(jeu.demarrerInfiniQA(0x755899f8bef5f34aULL),"graine");
    const auto& e=jeu.etat();
    int immobile=0,pic=0,arrets=0,deb=0,premier=0,second=0,redemarrage=0,prise=0;
    int chocs=0,revers=0,prises=0,passage=0,sortie=0,appuis=0;
    unsigned long long empreinte=14695981039346656037ULL;
    while(e.Stage<8){
        verifier(e.Tick<22000&&!jeu.perdu(),"depart de S9");
        const auto s=e.Stage;
        const auto z=e.Travel;
        const auto tick=e.Tick;
        const auto vies=e.Lives;
        const bool retour=e.BallDepthVelocity<0.f,collee=e.bBallStuck;
        auto in=jeu.pilotePresentation();
        const bool comparer=impulsion&&premier&&tick>=premier&&tick<premier+28;
        if(comparer){in.bAdvance=true;++appuis;}
        const int x=int(std::lround((1.+in.PaddleX)*1250)),y=int(std::lround((1.-in.PaddleY)*500));
        Partie::souris(in,x,y,2500,1000);
        verifier(in.bPaddleAbsolute&&!in.bGodMode&&in.TravelLimit<0.,"entree");
        if(tick<11102&&!impulsion){
            for(int v:{x,y,int(in.bAdvance)+2*in.bBoost+4*in.bLaunch}){
                empreinte^=static_cast<unsigned>(v);
                empreinte*=1099511628211ULL;
            }
        }
        jeu.pas(in);
        verifier(e.Tick==tick+1&&(!collee||(e.Stage==s&&e.Travel==z)),"horloge ou avance collee");
        if(s==5&&e.Stage==6){
            verifier(e.Tick==10451&&e.Lives==5&&jeu.stage().Gates.Num()==4,"arrivee en S7");
            verifier(jeu.stage().Gates[2].Holes[0].Mode=="fixed","porte de devant");
        }
        if(s!=6)continue;
        verifier(e.Lives>=vies,"perte en S7");
        if(e.Stage==7){sortie=int(e.Tick);continue;}
        if(z==e.Travel){
            ++immobile;
            if(!deb)deb=int(e.Tick);
            if(!redemarrage)arrets+=!in.bAdvance;
        }else{
            if(deb&&!redemarrage)redemarrage=int(e.Tick);
            immobile=0;
        }
        pic=std::max(pic,immobile);
        for(auto& ev:jeu.evenements()){
            if(ev.Type==E::GateHit){
                ++chocs;
                if(retour&&e.BallDepthVelocity>0&&jeu.impactPorte()==1&&immobile&&!prise){
                    verifier(jeu.validationSasQA(1)&&jeu.validationSasQA(2)&&!jeu.validationSasQA(3),
                             "sas deja franchis");
                    ++revers;
                    if(!premier){
                        premier=int(e.Tick);
                        verifier(e.BallDepth>37.&&e.BallDepth<38.,"rebond devant la raquette");
                    }else if(!second)second=int(e.Tick);
                }
            }
            if(ev.Type==E::PaddleCatch){++prises;if(!prise)prise=int(e.Tick);}
        }
        if(!passage&&jeu.validationSasQA(3))passage=int(e.Tick);
    }
    verifier(deb==10977&&premier==10998&&prise>premier&&passage>prise&&sortie>passage,"ordre des evenements");
    if(impulsion){
        verifier(appuis==28&&redemarrage==premier+1&&prise==11099&&pic<120,"contre-epreuve");
    }else{
        verifier(second==11102&&arrets==redemarrage-deb,"attente sans avance");
        if(initial)verifier(pic==4971&&prise==15889&&sortie==17301,"temoin 56 incorrect");
        else verifier(redemarrage==second+1&&prise-second<=120&&pic<=180&&sortie<=13000,
                      "attente apres le second retour");
        std::printf("PREFIXE pas=11102 commandes=%016llx\n",empreinte);
    }
    std::printf("%s debut=%d revers1=%d revers2=%d rebondsAvantPrise=%d arretMax=%d repart=%d prise=%d dernierePorte=%d S8=%d chocs=%d prises=%d S9=%lld vies=%d\n",
        impulsion?"APPUI28":"PILOTE",deb,premier,second,revers,pic,redemarrage,prise,passage,sortie,chocs,prises,(long long)e.Tick,e.Lives);
}
}
int main(int argc,char** argv){
    try{
        const bool temoin=argc==2&&std::string_view(argv[1])=="--temoin-56";
        verifier(argc==1||temoin,"arguments");
        essai(temoin,false);
        essai(temoin,true);
        return 0;
    }catch(const std::exception& ex){
        std::fprintf(stderr,"ECHEC RetourSasInfini %s\n",ex.what());
        return 1;
    }
}
