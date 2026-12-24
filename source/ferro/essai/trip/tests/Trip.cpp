#include "../Trip.hpp"
#include <cstdio>
#include <cstdlib>
using namespace trip;
#define VRAI(c) do { if (!(c)) { std::printf("ÉCHEC ligne %d : %s\n", __LINE__, #c); std::exit(1); } } while (0)
static void attendre(Etat& e, float s) { for (int i = 0; i < int(s * 120 + .5f); ++i) pas(e, 1.f / 120); }
int main() {
    Etat e;
    VRAI(!renvoi(e, 0, 0, 0));                       // sobre : rien ne change
    VRAI(prendre(e, Genre::Prisme, 10, 20, 30)); VRAI(e.niveau == 1 && e.phase == Phase::Montee);
    VRAI(vitres(e) == 2);
    attendre(e, .1f); VRAI(niveauAu(e, 10, 20, 300) == 1 && niveauAu(e, 10, 20, 3000) == 0);
    VRAI(!renvoi(e, 0, 0, 0));                       // trop tôt : pas de mitraille
    for (int i = 0; i < 7; ++i) { attendre(e, 1); VRAI(renvoi(e, 0, 0, 0)); }
    VRAI(e.niveau == 4.5f && vitres(e) == 4 && e.phase == Phase::Montee);
    attendre(e, 1); rate(e, 0, 0, 0); VRAI(e.niveau == 4);          // un raté défait un renvoi
    attendre(e, 1); VRAI(renvoi(e, 0, 0, 0)); attendre(e, 1); VRAI(renvoi(e, 0, 0, 0));
    VRAI(e.phase == Phase::Envol);
    rate(e, 0, 0, 0); VRAI(e.phase == Phase::Envol);                 // rien à perdre en vol
    attendre(e, 8.1f); VRAI(e.phase == Phase::Retour);
    attendre(e, 3.1f); VRAI(e.phase == Phase::Sobre && e.voyages == 1 && e.genre == Genre::Aucun && e.niveau == 0);
    VRAI(prendre(e, Genre::Dub, 0, 0, 0)); VRAI(facteurBoule(e) < .91f && vitres(e) == 1);
    attendre(e, 1); rate(e, 0, 0, 0); VRAI(e.phase == Phase::Sobre && e.niveau == 0 && e.genre == Genre::Dub);
    VRAI(!prendre(e, Genre::Prisme, 0, 0, 0));       // l'ancien trip se défait encore
    attendre(e, 3); VRAI(e.genre == Genre::Aucun && e.base == 0);
    VRAI(prendre(e, Genre::Enfer, 0, 0, 0)); VRAI(lanterne(e) && chose(e) == 0 && vitres(e) == 1);
    for (int i = 0; i < 4; ++i) { attendre(e, 1); VRAI(renvoi(e, 0, 0, 0)); }
    attendre(e, .5f); VRAI(e.niveau == 3 && choseVisee(e) == .5f && chose(e) > .4f && chose(e) <= .5f);
    { Etat a = e; a.eclairee = true; a.presence = .2f; attendre(a, 1); VRAI(chose(a) == .2f);        // éclairée, elle n'avance pas
      a.eclairee = false; attendre(a, 1); VRAI(chose(a) > .4f); }
    { Etat a = e; rate(a, 0, 0, 0); attendre(a, .3f); VRAI(noir(a) == 1 && chose(a) == 1);            // raté : noir, contre la vitre
      attendre(a, .8f); VRAI(noir(a) < .01f && chose(a) > .7f); attendre(a, 1.5f); VRAI(a.effroi < 0 && chose(a) < .45f); }
    for (int i = 0; i < 4; ++i) { attendre(e, 1); VRAI(renvoi(e, 0, 0, 0)); }
    VRAI(e.phase == Phase::Envol && choseVisee(e) == 1); attendre(e, 9.1f); VRAI(chose(e) == 1); attendre(e, 3.1f);
    VRAI(e.phase == Phase::Sobre && e.voyages == 2 && !lanterne(e));
    rate(e, 0, 0, 0); VRAI(e.phase == Phase::Penombre); attendre(e, 1.5f); VRAI(e.penombre > .95f);
    VRAI(renvoi(e, 0, 0, 0)); VRAI(e.phase == Phase::Sobre);
    rate(e, 0, 0, 0); rate(e, 0, 0, 0); VRAI(e.phase == Phase::Fin && !finie(e) && horsJeu(e));
    attendre(e, 1.f); VRAI(e.fin > .45f && !finie(e)); attendre(e, 1.1f); VRAI(finie(e));
    const Uniformes u = uniformes(e, .5f, false); VRAI(u.phase == 5 && u.fronts[0][3] < 0);
    partir(e, false); VRAI(e.sortie == 0 && horsJeu(e)); attendre(e, 3.9f); VRAI(e.sortie < 1); attendre(e, .2f); VRAI(!horsJeu(e) && !passer(e));
    partir(e, true); VRAI(e.sortie == kDepartCourt && horsJeu(e)); attendre(e, 2.7f); VRAI(e.sortie < 1); attendre(e, .2f); VRAI(e.sortie == 1);
    partir(e, false); VRAI(std::abs(dureeSon(e) - kSortie) < 1e-4f); partir(e, true); VRAI(dureeSon(e) < kSortieCourte); attendre(e, 3.f); VRAI(dureeSon(e) == 0);
    partir(e, false); attendre(e, .5f); VRAI(passer(e)); attendre(e, .5f); VRAI(e.sortie == 1 && e.horloge > .9f);
    std::puts("Trip : tout passe");
}
