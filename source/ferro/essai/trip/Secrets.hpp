// Les clins d'œil : six surprises que rien n'annonce. La règle seule (tests/Secrets.cpp) ; PartieRencontre.inl les déclenche,
// le livre des nuits retient celles qu'il a trouvées.
#pragma once
#include <cmath>

namespace secret {
enum Quoi { Tilt, Code, Quatre, Bloc, MainDor, Zen, kSecrets };
struct Nom { const char* nom[3]; const char* effet[3]; }; // français, anglais, espagnol
inline constexpr Nom kNoms[kSecrets] = {
    {{"TILT", "TILT", "TILT"}, {"on ne secoue pas la table", "no shaking the table", "no se sacude la mesa"}},
    {{"LE CODE", "THE CODE", "EL CÓDIGO"}, {"tu connais tes classiques", "you know your classics", "conoces tus clásicos"}},
    {{"4 H 20", "4:20", "4:20"}, {"pile à l'heure", "right on time", "justo a tiempo"}},
    {{"BLOC CACHÉ", "HIDDEN BLOCK", "BLOQUE OCULTO"}, {"il y en a toujours un", "there is always one", "siempre hay uno"}},
    {{"MAIN D'OR", "GOLDEN HAND", "MANO DE ORO"}, {"dix pleins cœurs de suite", "ten bullseyes in a row", "diez dianas seguidas"}},
    {{"ZEN", "ZEN", "ZEN"}, {"six renvois sans bouger", "six returns without moving", "seis golpes sin moverte"}}};

// Haut, haut, bas, bas, gauche, droite, gauche, droite, B, A.
enum Touche { Haut, Bas, Gauche, Droite, B, A, Autre };
struct Clavier {
    int ou = 0;
    bool frappe(Touche t) {
        static constexpr Touche suite[10] = {Haut, Haut, Bas, Bas, Gauche, Droite, Gauche, Droite, Touche::B, Touche::A};
        if (t == suite[ou]) { if (++ou < 10) return false; ou = 0; return true; }
        ou = t == Haut ? (ou == 2 ? 2 : 1) : 0; return false; // trois fois haut : les deux derniers comptent
    }
};
// La table qu'on secoue : six allers et retours francs, chacun en moins de 0,38 s.
struct Secousse {
    float extreme = 0, depuis = 9; int sens = 0, coups = 0;
    bool pas(float x, float dt) {
        depuis += dt;
        if (!sens) { sens = 1; extreme = x; return false; }
        if ((x - extreme) * float(sens) > 0) { extreme = x; return false; }
        if ((extreme - x) * float(sens) < 55.f) return false;
        coups = depuis < .38f ? coups + 1 : 1; depuis = 0; sens = -sens; extreme = x;
        if (coups < 6) return false;
        coups = 0; return true;
    }
};
// Les renvois : plein cœur quand la boule tombe au milieu de la vitre ; immobile quand la vitre n'a pas bougé depuis le précédent.
inline constexpr float kPleinCoeur = .34f, kImmobile = 4.f; // part de la demi-vitre ; cm
struct Renvois {
    int coeurs = 0, immobiles = 0; float vx = 1e9f, vy = 1e9f;
    void renvoi(float ex, float ey, float demi, float x, float y) { // ex, ey : la boule depuis le milieu de la vitre ; x, y : la vitre
        coeurs = std::fmax(std::fabs(ex), std::fabs(ey)) < kPleinCoeur * demi ? coeurs + 1 : 0;
        immobiles = std::hypot(x - vx, y - vy) < kImmobile ? immobiles + 1 : 0; vx = x; vy = y;
    }
    void rate() { coeurs = immobiles = 0; }
};
} // namespace secret
