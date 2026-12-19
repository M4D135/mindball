#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace son::detail {
enum class Spectre:unsigned { Verre, Etirement, Repli };

struct MirageSon {
    // Réverbération de verre sans boucle : le tampon n'enregistre que le
    // signal sec et n'alloue jamais depuis le fil de rendu audio.
    static constexpr unsigned Taille=8192,Masque=Taille-1;
    struct Stereo { float gauche=0,droite=0; };
    std::array<Stereo,Taille> historique{};
    unsigned index=0,decompte=0;
    float fondu=0,phase=0,traine=0,repli=0;
    Stereo radio{};
    Stereo etat(float retard) const {
        const auto plein=static_cast<unsigned>(retard);
        const float fraction=retard-float(plein);
        const auto a=historique[(index-plein)&Masque],b=historique[(index-plein-1)&Masque];
        return {std::lerp(a.gauche,b.gauche,fraction),std::lerp(a.droite,b.droite,fraction)};
    }
    Stereo pas(Stereo sec,float intention,int hz,Spectre texture=Spectre::Verre){
        // Bypass bit à bit, y compris au moment d'activer Confort.
        // On continue de mémoriser le sec pour éviter les attaques à blanc.
        historique[index]=sec;
        auto sortie=sec;
        if(intention<=0.f||hz<1){
            fondu=0;phase=0;traine=repli=0;decompte=0;radio={};
        }else{
            const float f=std::clamp(intention,0.f,.45f);
            fondu+=(f-fondu)*.0028f;
            traine+=(float(texture==Spectre::Etirement)-traine)*.0015f;
            repli+=(float(texture==Spectre::Repli)-repli)*.0015f;
            phase+=(.48f-.22f*traine+.90f*repli)/float(hz);
            if(phase>=1.f)phase-=1.f;
            const auto liquide=[](float x){
                x-=std::floor(x);
                const float t=1.f-2.f*std::abs(x-.5f);
                return t*t*(3.f-2.f*t);
            };
            const auto tap=[&](float secondes){
                return std::clamp(secondes*float(hz),1.f,float(Taille-2));
            };
            const auto gauche=etat(tap(.013f+.045f*traine-.009f*repli+(.022f+.018f*traine)*liquide(phase)));
            const auto droite=etat(tap(.015f+.056f*traine-.010f*repli+(.025f+.022f*traine)*liquide(phase+.37f)));
            const auto reflexion=etat(tap(.073f+.040f*traine-.038f*repli+.012f*liquide(phase+.72f)));
            if(decompte==0){
                const float crans=19.f-10.f*repli+25.f*traine;
                const auto convertir=[crans](float x){return std::round(x*crans)/crans;};
                radio={convertir(sec.gauche),convertir(sec.droite)};
                decompte=2u+unsigned(fondu*(38.f+26.f*repli));
            }
            --decompte;
            // Une seule mémoire stéréo, quatre poids dont la somme est 1.
            // Le retour oppose légèrement les canaux, sans modifier le
            // volume utilisateur ou déplacer les impacts dans le jeu.
            const float mix=std::clamp(fondu*1.36f,0.f,.61f);
            const float propre=.45f-.09f*traine-.16f*repli;
            const float croise=.19f+.20f*repli;
            const float reflet=.17f+.21f*traine-.07f*repli;
            const float tenu=1.f-propre-croise-reflet;
            sortie.gauche=std::lerp(sec.gauche,gauche.gauche*propre
                +droite.droite*croise+reflexion.droite*reflet+radio.gauche*tenu,mix);
            sortie.droite=std::lerp(sec.droite,droite.droite*propre
                +gauche.gauche*croise+reflexion.gauche*reflet+radio.droite*tenu,mix);
        }
        index=(index+1)&Masque;
        return sortie;
    }
};
}
