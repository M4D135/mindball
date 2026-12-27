// Les événements de la fenêtre arrivent entre deux pas de jeu.
// Une pression brève doit atteindre un seul pas, même à faible cadence.
#pragma once
#include <cstdint>
#include <utility>

namespace jeutrip {
extern "C" std::uint8_t trip_fleches(std::uint8_t tenues,std::uint8_t appuis);

struct Fleches {
    enum Sens : std::uint8_t { Gauche=1, Droite=2, Haut=4, Bas=8 };
    std::uint8_t appuis=0;
    void noter(Sens sens){appuis|=sens;}
    void annuler(){appuis=0;}
    static std::uint8_t masque(bool g,bool d,bool h,bool b){
        return (g?Gauche:0)|(d?Droite:0)|(h?Haut:0)|(b?Bas:0);
    }
    std::uint8_t lire(std::uint8_t tenues){
        return appuis?trip_fleches(tenues,std::exchange(appuis,0)):tenues;
    }
    static int x(std::uint8_t t){return int(bool(t&Droite))-int(bool(t&Gauche));}
    static int y(std::uint8_t t){return int(bool(t&Haut))-int(bool(t&Bas));}
};
}
