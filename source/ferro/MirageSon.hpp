#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace son::detail {
struct MirageSon {
    // Réverbération de verre sans boucle : le tampon n'enregistre que le
    // signal sec et n'alloue jamais depuis le fil de rendu audio.
    static constexpr unsigned Taille=8192,Masque=Taille-1;
    struct Stereo { float gauche=0,droite=0; };
    std::array<Stereo,Taille> historique{};
    unsigned index=0,decompte=0;
    float fondu=0,phase=0;
    Stereo radio{};
    Stereo etat(float retard) const {
        const auto plein=static_cast<unsigned>(retard);
        const float fraction=retard-float(plein);
        const auto a=historique[(index-plein)&Masque],b=historique[(index-plein-1)&Masque];
        return {std::lerp(a.gauche,b.gauche,fraction),std::lerp(a.droite,b.droite,fraction)};
    }
    Stereo pas(Stereo sec,float intention,int hz){
        // Bypass bit à bit, y compris au moment d'activer Confort.
        // On continue de mémoriser le sec pour éviter les attaques à blanc.
        historique[index]=sec;
        auto sortie=sec;
        if(intention<=0.f||hz<1){
            fondu=0;phase=0;decompte=0;radio={};
        }else{
            const float f=std::clamp(intention,0.f,.45f);
            fondu+=(f-fondu)*.0028f;
            phase+=.48f/float(hz);
            if(phase>=1.f)phase-=1.f;
            const auto liquide=[](float x){
                x-=std::floor(x);
                const float t=1.f-2.f*std::abs(x-.5f);
                return t*t*(3.f-2.f*t);
            };
            const auto tap=[&](float secondes){
                return std::clamp(secondes*float(hz),1.f,float(Taille-2));
            };
            const auto gauche=etat(tap(.013f+.022f*liquide(phase)));
            const auto droite=etat(tap(.015f+.025f*liquide(phase+.37f)));
            const auto reflexion=etat(tap(.073f+.012f*liquide(phase+.72f)));
            if(decompte==0){
                const auto convertir=[](float x){return std::round(x*19.f)/19.f;};
                radio={convertir(sec.gauche),convertir(sec.droite)};
                decompte=2u+unsigned(fondu*38.f);
            }
            --decompte;
            // Une seule mémoire stéréo, quatre poids dont la somme est 1.
            // Le retour oppose légèrement les canaux, sans modifier le
            // volume utilisateur ou déplacer les impacts dans le jeu.
            const float mix=std::clamp(fondu*1.36f,0.f,.61f);
            sortie.gauche=std::lerp(sec.gauche,gauche.gauche*.45f
                +droite.droite*.19f+reflexion.droite*.17f+radio.gauche*.19f,mix);
            sortie.droite=std::lerp(sec.droite,droite.droite*.45f
                +gauche.gauche*.19f+reflexion.gauche*.17f+radio.droite*.19f,mix);
        }
        index=(index+1)&Masque;
        return sortie;
    }
};
}
