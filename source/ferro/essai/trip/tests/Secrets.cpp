// xcrun clang++ -std=c++20 -O1 tests/Secrets.cpp "$SEMIS/libsemis.a" -o essai && ./essai
#include "../Secrets.hpp"
#include <cstdio>
#include <initializer_list>
static int mal = 0;
static void dit(const char* quoi, bool vrai) { if (!vrai) { ++mal; std::printf("FAUX : %s\n", quoi); } }
int main() {
    using namespace secret;
    { Clavier c; bool oui = false; for (Touche t : {Haut, Haut, Bas, Bas, Gauche, Droite, Gauche, Droite, Touche::B, Touche::A}) oui = c.frappe(t); dit("le code entier", oui); }
    { Clavier c; bool oui = false; for (Touche t : {Haut, Haut, Haut, Bas, Bas, Gauche, Droite, Gauche, Droite, Touche::B, Touche::A}) oui = c.frappe(t); dit("trois fois haut", oui); }
    { Clavier c; bool oui = false; for (Touche t : {Haut, Haut, Bas, Bas, Gauche, Autre, Gauche, Droite, Touche::B, Touche::A}) oui = oui || c.frappe(t); dit("une faute l'arrête", !oui); }
    const float dt = 1.f / 120.f;
    { Secousse s; bool oui = false; for (int i = 0; i < 240; ++i) oui = s.pas(120.f * std::sin(6.2831853f * 3.f * float(i) * dt), dt) || oui; dit("on la secoue", oui); }
    { Secousse s; bool oui = false; for (int i = 0; i < 2400; ++i) oui = s.pas(200.f * std::sin(6.2831853f * 1.f * float(i) * dt), dt) || oui; dit("un va-et-vient d'une seconde ne compte pas", !oui); }
    { Secousse s; bool oui = false; for (int i = 0; i < 2400; ++i) oui = s.pas(20.f * std::sin(6.2831853f * 6.f * float(i) * dt), dt) || oui; dit("une main qui tremble non plus", !oui); }
    { Renvois r; for (int i = 0; i < 10; ++i) r.renvoi(10, -20, 82, float(40 * i), 0); dit("dix pleins cœurs", r.coeurs == 10 && r.immobiles == 0); r.renvoi(60, 0, 82, 0, 0); dit("un bord arrête la suite", r.coeurs == 0); }
    { Renvois r; for (int i = 0; i < 7; ++i) r.renvoi(50, 0, 82, 12, 30); dit("six renvois sans bouger", r.immobiles == 6); r.rate(); dit("un raté remet à zéro", !r.immobiles); }
    std::printf(mal ? "Secrets : %d faux\n" : "Secrets : tout passe\n", mal); return mal != 0;
}
