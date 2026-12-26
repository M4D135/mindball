#pragma once
#include "HorlogeMusique.hpp"

namespace son::detail {

// Arrangement original superposé à la mesure jouée. Aucun transport à
// redémarrer : même phase, même accord et demi-temps seulement perçu.
struct DubGanja {
    struct Stereo { float gauche=0.f,droite=0.f; };
    int ancienTemps=-1;
    bool relais=false;
    float gain=0.f;
    float poids() const { return musique::lisse(gain); }
    // Accord et phase ne changent pas : on cède graduellement la place
    // du premier plan au contretemps, sans couper les repères utiles.
    float fond() const { return 1.f-.54f*poids(); }
    float accompagnement() const { return 1.f-.45f*poids(); }


    Stereo pas(int index,int total,int hz,const std::array<float,4>& accord,
               bool demande,bool confort){
        if(confort||total<16||hz<1){*this={};return {};}
        const int temps=int((4LL*index)/total);
        if(temps!=ancienTemps){ancienTemps=temps;relais=demande;}
        if(!relais&&gain<=0.f)return {};
        const float tempo=float(total)/float(4*hz);
        const float phase=float((4LL*index)%total)/float(total);
        const float delta=4.f/(float(total)*(relais?.33f:.74f)); // retour moins abrupt
        gain=std::clamp(gain+(relais?delta:-delta),0.f,1.f);
        const float enveloppe=poids();
        const auto amorti=[](float t,float attaque,float fin){
            return musique::lisse(t/attaque)*(1.f-musique::lisse(t/fin));
        };
        const auto frappe=[&](float t,float echelle){
            // Le pinceau joue le voicing courant ; aucun riff repris.
            if(t<0.f||t>.145f)return 0.f;
            return amorti(t,.006f,.145f)*echelle*
                (.48f*musique::tonalite(t*accord[1]*.50f,.47f)+
                 .33f*musique::tonalite(t*accord[2]*.50f,.39f)+
                 .19f*musique::tonalite(t*accord[3]*.50f,.29f));
        };
        const float t0=phase*tempo;
        const float attaque=frappe((phase-.50f)*tempo,.23f);
        const float rebond=frappe((phase-.76f)*tempo,.075f);
        const float fantome=frappe((phase-.94f)*tempo,.033f);
        const float tB=(phase-((temps&1)?.61f:.03f))*tempo;
        const float duree=(temps&1)?.18f:.34f;
        const float basse=tB<0.f||tB>duree?0.f:.30f*amorti(tB,.015f,duree)*
            musique::tonalite(tB*accord[(temps&1)?2:0]*.125f,.13f);
        const float soufflet=(temps==2?.09f:.028f)*amorti(t0,.005f,.068f)*
            musique::tonalite(t0*(temps==2?69.f:101.f),.13f);
        const float gauche=basse+soufflet+.92f*attaque+rebond;
        const float droite=basse+soufflet+.85f*attaque+fantome;
        return {enveloppe*gauche,enveloppe*droite};
    }
};
}
