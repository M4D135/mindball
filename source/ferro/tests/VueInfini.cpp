#include "Scene.hpp"
#include "RealisationDemo.hpp"
#include <cmath>
#include <cstdio>
#include <stdexcept>

// Vol Infini ordinaire, sans entrée en présentation. Contrôler la vue réellement
// consommée par le cockpit, même lorsque le turbo est coupé sur un sas.
namespace {
void exiger(bool ok,const char* raison){if(!ok)throw std::runtime_error(raison);}
void jouer(int w,int h,bool confort,bool boost){
    Partie jeu{ERicocheyBareme::Ferro};
    jeu.fenetre(w,h);
    exiger(jeu.demarrerInfiniQA(7,0,1),"Depart Infini");
    Partie::VueSasMobile memo;
    scene::Scene s;
    realisationdemo::Realisateur film;
    double origine=0,precedent=0,recul=0,derive=0,zoom=0;
    int passages=0,epaisseur=0,rapides=0,actifs=0;
    float focale=0;
    for(int k=0;k<60000&&jeu.etat().Stage<8;++k){
        const auto avant=jeu.etat().Stage;
        const auto span=jeu.stage().Span;
        auto in=jeu.pilote();
        in.bLaunch=jeu.etat().bBallStuck;
        in.bAdvance=!jeu.etat().bBallStuck;
        in.bBoost=boost&&in.bAdvance&&(k%390<90);
        exiger(!in.bGodMode&&in.TravelLimit<0,"Forcage du vol");
        jeu.pas(in);
        const auto& e=jeu.etat();
        exiger(!jeu.perdu()&&e.Tick==k+1,"Vol interrompu");
        if(e.Stage!=avant)origine+=span;
        const auto trace=jeu.trajectoireQA();
        film.pas(jeu,false,confort,w,h,false);
#ifdef _WIN32
        s.construire(jeu,w,h,false,confort,nullptr,true,true,true,true,&memo,false,true);
#else
        s.construire(jeu,w,h,false,confort,nullptr,true,true,true,true,true,false,true,&memo,true);
#endif
        exiger(!film.plan&&trace==jeu.trajectoireQA(),"Plan exterieur ou mutation");
        const auto& v=s.vue;
        if(!k)focale=v.projection.z;
        const auto z=origine+v.oeil.z;
        if(k)recul=std::max(recul,precedent-z);
        precedent=z;
        zoom=std::max(zoom,std::abs(double(v.projection.z-focale)));
        derive=std::max(derive,std::hypot(double(v.oeil.x),double(v.oeil.y)));
        exiger(std::abs(v.oeil.z-(e.Travel-jeu.focale(true)))<.003,"Oeil hors du cockpit");
        rapides+=e.Speed>600;
        for(const auto& g:jeu.stage().Gates){
            if(v.oeil.z<g.Z||v.oeil.z>g.Z+std::clamp(g.Thickness,40.f,700.f))continue;
            ++epaisseur;
            bool libre=false;
            for(const auto& trou:g.Holes){
                actifs+=trou.Mode!="fixed";
                const auto forme=FRicocheyLevelPack::EffectiveOpening(trou,jeu.temps(),jeu.monde());
                libre|=FRicocheyLevelPack::OpeningAdmits(forme,FVector2D::ZeroVector,21.f);
            }
            exiger(libre,"Axe masque dans un sas");
        }
        for(const auto& evt:jeu.evenements())passages+=evt.Type==ERicocheySimEvent::GatePass;
    }
    std::printf("VUE %dx%d confort=%d boost=%d raccords=%d GatePass=%d epaisseur=%d mobiles=%d rapides=%d XY=%.6f recul=%.6f zoom=%.6f\n",
        w,h,int(confort),int(boost),jeu.etat().Stage,passages,epaisseur,actifs,rapides,derive,recul,zoom);
    exiger(jeu.etat().Stage==8&&passages>0&&epaisseur>0&&actifs>0&&(!boost||rapides>0),"Couverture absente");
    exiger(derive==0.&&recul<.003&&zoom<.001,"Deviation, recul ou zoom");
}
}
int main(){
    for(bool confort:{false,true})for(bool boost:{false,true}){
        jouer(1100,690,confort,boost);
        jouer(440,680,confort,boost);
    }
}
