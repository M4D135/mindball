// Les clins d'œil : six surprises que rien n'annonce. La règle seule (tests/Secrets.cpp) ; PartieRencontre.inl les déclenche,
// le livre des nuits retient celles qu'il a trouvées.
#pragma once
#include <cmath>

namespace secret {
enum Quoi { Echange = 0, Code, Quatre, Bloc, MainDor, Zen, kSecrets };
struct Nom { const char* nom[3]; const char* effet[3]; }; // français, anglais, espagnol
inline constexpr Nom kNoms[kSecrets] = {
    {{"ÉCHANGE", "RALLY", "INTERCAMBIO"}, {"", "", ""}},
    {{"LE CODE", "THE CODE", "EL CÓDIGO"}, {"+3 souffles", "+3 breaths", "+3 alientos"}},
    {{"NUAGE DUB", "DUB CLOUD", "NUBE DUB"}, {"Fumée", "Smoke", "Humo"}},
    {{"BLOC CACHÉ", "HIDDEN BLOCK", "BLOQUE OCULTO"}, {"", "", ""}},
    {{"MAIN D'OR", "GOLDEN HAND", "MANO DE ORO"}, {"dix pleins cœurs de suite", "ten bullseyes in a row", "diez dianas seguidas"}},
    {{"ZEN", "ZEN", "ZEN"}, {"six renvois sans bouger", "six returns without moving", "seis golpes sin moverte"}}};

// Haut, haut, bas, bas, gauche, droite, gauche, droite, B, A.
enum Touche { Haut, Bas, Gauche, Droite, B, A, Autre };
static_assert(Haut == 0 && Bas == 1 && Gauche == 2 && Droite == 3 && B == 4 && A == 5 && Autre == 6);
struct Secousse;
struct Renvois;
extern "C" bool trip_code(int& position, int touche);
extern "C" bool trip_secousse(Secousse&, float x, float dt);
extern "C" void trip_series(Renvois&, float ex, float ey, float demi, float x, float y);

struct Clavier {
    int ou = 0;
    bool frappe(Touche t) { return trip_code(ou, t); }
};
struct Secousse {
    float extreme = 0, depuis = 9;
    int sens = 0, coups = 0;
    bool pas(float x, float dt) { return trip_secousse(*this, x, dt); }
};
struct Renvois {
    int coeurs = 0, immobiles = 0;
    float vx = 1e9f, vy = 1e9f;
    void renvoi(float ex, float ey, float demi, float x, float y) {
        trip_series(*this, ex, ey, demi, x, y);
    }
    void rate() { coeurs = immobiles = 0; }
};
static_assert(sizeof(Secousse) == 16 && sizeof(Renvois) == 16);
} // namespace secret
