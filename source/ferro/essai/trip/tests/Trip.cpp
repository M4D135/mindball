#include "../Trip.hpp"
#include <cstdio>
#include <cstdlib>
using namespace trip;
#define VRAI(c) do { if (!(c)) { std::printf("ÉCHEC ligne %d : %s\n", __LINE__, #c); std::exit(1); } } while (0)
static void attendre(Etat& e, float s) { for (int i = 0; i < int(s * 120 + .5f); ++i) pas(e, 1.f / 120); }
// Un joueur qui ne rate rien : un renvoi toutes les 1,8 s jusqu'à la prochaine onde. Rend les secondes écoulées.
static float jusquaOnde(Etat& e, float saut = 0) {
    float s = 0, avant = e.niveau;
    for (int i = 0; i < 200; ++i) {
        for (int k = 0; k < 216; ++k) { pas(e, 1.f / 120); saut = std::max(saut, std::abs(e.niveau - avant)); avant = e.niveau; }
        s += 1.8f;
        if (renvoi(e, 0, 0, 0)) { VRAI(saut < .001f); return s; }
    }
    VRAI(!"aucune onde"); return 0;
}
int main() {
    Etat e;
    VRAI(!renvoi(e, 0, 0, 0));                       // sobre : rien ne change
    VRAI(prendre(e, Genre::Prisme, 10, 20, 30)); VRAI(e.niveau == 1 && e.palier == 1 && e.phase == Phase::Montee && e.variante == 0);
    VRAI(vitres(e) == 2);
    attendre(e, .1f); VRAI(niveauAu(e, 10, 20, 300) == 1 && niveauAu(e, 10, 20, 3000) == 0);
    { Etat a = e; for (int i = 0; i < 40; ++i) { attendre(a, .1f); renvoi(a, 0, 0, 0); } VRAI(a.elan < .75f && a.palier == 1); } // pas de mitraille
    // Le premier trip est plus court ; entre deux ondes le monde monte sans saut.
    { const float s = jusquaOnde(e); VRAI(e.palier == 2 && s >= kDureePalierPremier && s < 17.f); }
    for (int n = 3; n <= 4; ++n) { jusquaOnde(e); VRAI(e.palier == n); }
    VRAI(vitres(e) == 4);
    { Etat a = e; attendre(a, 12); for (int i = 0; i < 6; ++i) { renvoi(a, 0, 0, 0); attendre(a, 2); } const float n = a.niveau;      // un raté : pas d'onde
      VRAI(n > 4.2f); rate(a, 0, 0, 0); VRAI(a.palier == 4 && a.phase == Phase::Montee); attendre(a, 1.f); VRAI(a.niveau < n && a.niveau > n - .2f);
      rate(a, 0, 0, 0); VRAI(a.palier == 3 && a.elan == kElanGarde);                                                                       // deux de suite : un niveau
      rate(a, 0, 0, 0); VRAI(a.palier == 3); renvoi(a, 0, 0, 0); rate(a, 0, 0, 0); VRAI(a.palier == 3); rate(a, 0, 0, 0); VRAI(a.palier == 2); }
    jusquaOnde(e); VRAI(e.phase == Phase::Envol && e.niveau == 5);
    rate(e, 0, 0, 0); VRAI(e.phase == Phase::Envol);                 // rien à perdre en vol
    { Etat a = e; attendre(a, 8.1f); VRAI(a.phase == Phase::Retour);  // aucun trip offert : retour au couloir nu, comme avant
      attendre(a, 3.1f); VRAI(a.phase == Phase::Sobre && a.voyages == 1 && a.genre == Genre::Aucun && a.niveau == 0 && a.visites[1] == 1); }
    { Etat a = e; attendre(a, 8.05f); VRAI(a.phase == Phase::Retour && a.visites[2] == 0 && a.visites[3] == 0); }
    // Une destination acquise est immuable même si une autre variante devient prête.
    { Etat a; a.sortie = 0.f; VRAI(!prendre(a, Genre::Dub, 0, 0, 0, 2)); a.sortie = 1.f;
      VRAI(lieuVoulu(a, Genre::Dub) == 2 && lieuVoulu(a, Genre::Enfer) == 2);
      VRAI(!prendre(a, Genre::Enfer, 0, 0, 0, 3));
      VRAI(prendre(a, Genre::Dub, 0, 0, 0, 2));
      a.elan=.75f; a.palierDepuis=7;
      VRAI(prendre(a, Genre::Enfer, 2, 4, 6, 2));
      VRAI(a.variante==2 && a.genre==Genre::Enfer && a.elan==.75f && a.palierDepuis==7 && a.voyages==0);
      VRAI(a.fronts[0].x==2 && a.fronts[0].z==6);
      a.gardien=Gardien::La; VRAI(!prendre(a, Genre::Prisme, 0, 0, 0, 2)); }
    { Etat a; for (int i=0; i<4; ++i) {
          a.decalage=i; int vus=0;
          for (int j=0; j<4; ++j) { a.visites[1]=j; vus |= 1<<lieuVoulu(a, Genre::Prisme); }
          VRAI(vus==15);
      } }
    // Attrapé en vol : on se pose dedans, sans repasser par le couloir nu.
    attendre(e, 5); const float envol = e.envol; VRAI(prendre(e, Genre::Enfer, 0, 0, 0));
    VRAI(e.phase == Phase::Montee && e.genre == Genre::Enfer && e.avant == Genre::Prisme && e.niveau == 2 && e.base == 2 && e.voyages == 1 && e.envol == envol);
    { const Uniformes u = uniformes(e, 0, false); VRAI(u.voyages == 2 + 4 && u.retour > 0 && u.genre == 3); }
    attendre(e, 1.f); VRAI(e.avant == Genre::Prisme && e.retour > .6f && e.envol > envol); attendre(e, .7f); VRAI(e.avant == Genre::Aucun && e.retour == 0 && e.envol == 0);
    VRAI(lanterne(e) && vitres(e) == 1); attendre(e, .5f); VRAI(std::abs(choseVisee(e) - .25f) < .01f && chose(e) > .2f);
    { Etat a = e; const float s = jusquaOnde(a); VRAI(s >= kDureePalier - 2 && s < kDureePalier + 3.f); }   // ensuite : une onde toutes les vingt-sept secondes
    { Etat a = e; a.eclairee = true; a.presence = .1f; attendre(a, 1); VRAI(chose(a) == .1f);        // éclairée, elle n'avance pas
      a.eclairee = false; attendre(a, 1); VRAI(chose(a) > .2f); }
    { Etat a = e; rate(a, 0, 0, 0); attendre(a, .3f); VRAI(noir(a) == 1 && chose(a) == 1);            // raté : noir, contre la vitre
      attendre(a, .8f); VRAI(noir(a) < .01f && chose(a) > .7f); attendre(a, 1.5f); VRAI(a.effroi < 0 && chose(a) < .45f); }
    for (int i = 0; i < 3; ++i) jusquaOnde(e);
    VRAI(e.phase == Phase::Envol && choseVisee(e) == 1); attendre(e, 6);
    VRAI(prendre(e, Genre::Prisme, 0, 0, 0)); VRAI(e.variante == 2 && e.avant == Genre::Enfer);       // le Prisme revient ailleurs
    { const Uniformes u = uniformes(e, 0, false); VRAI(u.voyages == 2 + 12 + 16 * 2); }
    attendre(e, 2.5f); VRAI(e.avant == Genre::Enfer); attendre(e, .2f); VRAI(e.avant == Genre::Aucun);
    { Etat a = e; for (int i = 0; i < 3; ++i) jusquaOnde(a); VRAI(a.phase == Phase::Envol); a.aube = a.voyages + 1; // le dernier vol de la nuit : on n'attrape plus rien, il mène à l'aube
      VRAI(!prendre(a, Genre::Dub, 0, 0, 0)); attendre(a, 11.f); VRAI(a.phase == Phase::Fin && a.matin && a.envol == 1 && a.palier == kSommet && !finie(a)); attendre(a, kMatin * kPanneauMatin); VRAI(finie(a) && a.fin < 1 && a.penombre < .05f);
      const float f = a.fin; vivreMatin(a, 1.f); VRAI(a.fin > f); vivreMatin(a, 60.f); VRAI(a.fin == 1 && finie(a)); }
    { Etat a; partir(a, false); // d'où il part : le lieu suit le premier produit, la salle de bains suit une nuit qui a mal fini
      VRAI(chezLui(a, Genre::Prisme, false) == 0 && chezLui(a, Genre::Dub, false) == 2 && chezLui(a, Genre::Enfer, false) == 0 && chezLui(a, Genre::Dub, true) == 4); }
    // La main tendue : elle ne vient qu'après deux minutes sans envol, double les renvois, et l'envol la retire.
    { Etat a = e; a.peine = 0; VRAI(mainTendue(a) == 0 && renvoisVoulus(a) == kRenvois && ratesPermis(a) == 2); a.peine = kPeine + kPeinePleine; VRAI(renvoisVoulus(a) == kRenvois / 2 && dureeVoulue(a) < kDureePalier && ratesPermis(a) == 3);
      const float s = jusquaOnde(a); VRAI(s < 20.f); for (int i = 0; i < 2; ++i) jusquaOnde(a); VRAI(a.phase == Phase::Envol && a.peine == 0); }
    { Etat a = e; const float p = a.peine; attendre(a, 5.f); VRAI(a.peine > p + 4.9f); a.gardiens = true; a.gardien = Gardien::La; const float q = a.peine; attendre(a, 5.f); VRAI(a.peine == q); } // devant un gardien, elle attend
    // Tout rater : deux ratés par niveau, trois pour perdre le trip, puis la pénombre, puis la fin.
    e.peine = 0;
    for (int i = 0; i < 4; ++i) { attendre(e, 1); rate(e, 0, 0, 0); VRAI(e.phase == Phase::Montee); }
    rate(e, 0, 0, 0); VRAI(e.phase == Phase::Sobre && e.niveau == 0 && e.genre == Genre::Prisme);
    VRAI(!prendre(e, Genre::Dub, 0, 0, 0));          // l'ancien trip se défait encore
    attendre(e, 3); VRAI(e.genre == Genre::Aucun && e.base == 0);
    VRAI(prendre(e, Genre::Dub, 0, 0, 0)); VRAI(facteurBoule(e) < .91f && vitres(e) == 1);
    rate(e, 0, 0, 0); rate(e, 0, 0, 0); VRAI(e.phase == Phase::Montee); rate(e, 0, 0, 0); attendre(e, 3); VRAI(e.phase == Phase::Sobre && e.genre == Genre::Aucun);
    rate(e, 0, 0, 0); VRAI(e.phase == Phase::Penombre); attendre(e, 1.5f); VRAI(e.penombre > .95f);
    VRAI(renvoi(e, 0, 0, 0)); VRAI(e.phase == Phase::Sobre);
    rate(e, 0, 0, 0); rate(e, 0, 0, 0); VRAI(e.phase == Phase::Fin && !finie(e) && horsJeu(e));
    attendre(e, 1.f); VRAI(e.fin > .45f && !finie(e)); attendre(e, 1.1f); VRAI(finie(e));
    const Uniformes u = uniformes(e, .5f, false); VRAI(u.phase == 5 && u.fronts[0][3] < 0);
    partir(e, false); VRAI(e.sortie == 0 && horsJeu(e)); attendre(e, kSortie - .1f); VRAI(e.sortie < 1); attendre(e, .2f); VRAI(!horsJeu(e) && !passer(e));
    partir(e, true); VRAI(e.sortie == kDepartCourt && horsJeu(e)); attendre(e, kSortieCourte - .1f); VRAI(e.sortie < 1); attendre(e, .2f); VRAI(e.sortie == 1);
    partir(e, false); VRAI(std::abs(dureeSon(e) - film(kAirOuvre) / kAirOuvre) < 1e-3f); partir(e, true); VRAI(dureeSon(e) > 0 && dureeSon(e) < film(kAirOuvre) / kAirOuvre); attendre(e, kSortieCourte + .3f); VRAI(dureeSon(e) == 0);
    partir(e, false); attendre(e, .5f); VRAI(passer(e)); attendre(e, .5f); VRAI(e.sortie == 1 && e.horloge > .9f);
    std::puts("Trip : tout passe");
}
