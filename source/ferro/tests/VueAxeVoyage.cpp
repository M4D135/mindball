#include "Scene.hpp"
#include <cmath>
#include <cstdio>
#include <stdexcept>

#ifndef RICOCHEY_VOYAGE_VIRAGE
#error Ce test doit etre lie au candidat Voyage.
#endif
namespace {
void verifier(bool oui,const char* message){
    if(!oui)throw std::runtime_error(message);
}

void traverser(FVector2D format,bool confort,bool turbo,int secteur){
    Partie jeu{ERicocheyBareme::Ferro};
    jeu.fenetre(format.X,format.Y);
    verifier(jeu.reprendreVoyage({.section=secteur,.vies=9,.bareme=2}),"point de depart");
    const float longueur=jeu.stage().Span;
    const auto nombre=jeu.stage().Gates.Num();
    const int cible=secteur==7?2:nombre-1;
    const auto g=jeu.stage().Gates[cible];
    verifier(g.Id==(secteur==7?"l07_g02":"l01_g03"),"sas du Voyage");
    const auto dos=g.Z+std::clamp(g.Thickness,40.f,700.f);
    Partie::VueSasMobile memoire,ancienne;
    // Vérifier la place du fondu derrière les vraies portes de toute la campagne.
    const auto recul=jeu.focale(true);
    for(int k=0;k<jeu.nbStages();++k){
        const auto& s=jeu.sectionVoyageQA(k);
        for(const auto& gate:s.Gates){
            const float ep=std::clamp(gate.Thickness,40.f,700.f);
            verifier(ep+24.f<recul&&gate.Z+ep<s.Span,"recul insuffisant pour finir le fondu");
        }
    }
    const float projection=formatfenetre::focaleAffichee(recul,format.X/format.Y,
        jeu.monde().X,jeu.monde().Y,0.,0.,recul+FRicocheyOriginalArtSpec::PaddleDepth);
    scene::Scene image;
    unsigned franchis=0,poses=0,fondus=0,ecartes=0;
    double maxXY=0.,maxAvance=0.,maxRecul=0.,dernier=0.,maxOriginal=0.;
    float alpha=1.f;
    for(int tick=0;tick<4600&&!jeu.perdu();++tick){
        auto in=jeu.pilote();
        in.bBoost=turbo&&!jeu.etat().bBallStuck;
        in.bAdvance=!jeu.etat().bBallStuck;
        in.bLaunch=jeu.etat().bBallStuck;
        jeu.pas(in);
        const auto& e=jeu.etat();
        const auto empreinte=jeu.trajectoireQA();
        // Même construction Scene que pendant le vol, format portrait compris.
        image.construire(jeu,format.X,format.Y,false,confort,nullptr,true,true,true,true,true,false,true,&memoire,true);
        verifier(jeu.trajectoireQA()==empreinte,"le rendu modifie la partie");
        const auto v=image.vue.oeil;
        const bool suivant=e.Stage!=secteur;
        const auto z=suivant?e.Travel+longueur:e.Travel;
        const auto oeil=double(v.z)+(suivant?longueur:0.f);
        maxXY=std::max(maxXY,std::hypot(double(v.x),double(v.y)));
        verifier(v.x==0.f&&v.y==0.f&&std::abs(oeil-(z-recul))<.003,"decalage devant une porte");
        verifier(std::abs(image.vue.projection.z-projection)<.001,"zoom sur une porte");
        const auto ancien=jeu.vueJeuSecurisee(ancienne,confort);
        if(tick){
            maxAvance=std::max(maxAvance,oeil-dernier);
            maxRecul=std::max(maxRecul,dernier-oeil);
        }
        dernier=oeil;
        if(suivant){
            verifier(e.Stage==secteur+1,"changement de section");
            ++franchis;
            break;
        }
        if(z>=g.Z-160.&&z<dos+155.){
            ++poses;
            float visible=0.f;
            for(const auto& o:image.objets)if(o.porte>=0&&image.portes[o.porte].cle==cible){
                visible=o.pose.teinte.w;
                verifier(o.pose.centre.z>oeil+2.,"face dans la camera");
                verifier(std::abs(o.pose.centre.z+o.pose.taille.z*image.portes[o.porte].epaisseur-dos)<.003f,
                         "deplacement du dos du sas");
                if(o.pose.centre.z>g.Z)verifier(o.pose.centre.z<=z+.002,"retrait devant la raquette");
            }
            if(z<=dos)verifier(visible>=.4799f,"porte effacee avant la sortie");
            if(z>dos&&visible>0&&visible<.4799f)++fondus;
            if(z>=dos+120.)verifier(visible==0.f,"profondeur invisible");
            verifier(visible<=alpha+.001f,"rebond d'opacite");
            alpha=visible;
        }
        if(oeil>=g.Z&&oeil<=dos){
            maxOriginal=std::max(maxOriginal,std::hypot(ancien.x,ancien.y));
            ++ecartes;
        }
    }
    std::printf("section=%d %.0fx%.0f confort=%d turbo=%d passage=%u poses=%u fondu=%u oeil=%u XY=%.4f ancien=%.3f avant=%.3f recul=%.3f\n",
        secteur+1,format.X,format.Y,int(confort),int(turbo),franchis,poses,fondus,ecartes,maxXY,maxOriginal,maxAvance,maxRecul);
    std::fflush(stdout);
    verifier(franchis==1&&poses&&fondus&&ecartes,"passage incomplet");
    verifier(maxAvance<=((turbo?1400.:500.)/120.)+.003&&maxRecul<.003,"saut longitudinal");
}
}
int main(){
    for(int s:{1,7})for(auto format:{FVector2D{1100,690},FVector2D{440,680}})
        for(bool turbo:{false,true})for(bool confort:{false,true})traverser(format,confort,turbo,s);
}
