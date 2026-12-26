#include <string>
#include "../RencontreTrip.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
using namespace bonus;
#define VRAI(c) do { if (!(c)) { std::printf("ÉCHEC ligne %d : %s\n", __LINE__, #c); std::exit(1); } } while (0)
static void choixSimultane() {
    namespace bt = rencontre::butin;
    using D = rencontre::Dit;
    jeutrip::Aventure a;
    a.choix = 14.3f;
    a.offre = {MainSure, Aimant};
    auto& r = a.butin;
    rencontre::commencer(r, rencontre::kButin, bt::fiche, 0, 7, {});
    r.phase = rencontre::Rencontre::Joue;
    // À l'expiration du choix, la première offre rejoint la seconde.
    // La vitre couvre les deux charmes, ainsi qu'un éclat et un jeton.
    for (int genre : {bt::kCharme + MainSure, bt::kEclat, bt::kCharme + Aimant, bt::kJeton}) {
        auto* c = r.creer(genre, genre == bt::kCharme + MainSure ? 118.f : 215.f, 0, 0, 58, 58, 58);
        c->cadeau = true;
    }
    rencontre::avancer(r, {}, {215.f, 0, 125.f}, nullptr, 0, 1.f / 120.f);
    auto& dits = r.dits;
    VRAI(dits.size() == 4 && dits[1].genre == bt::kEclat && dits[3].genre == bt::kJeton);
    VRAI(jeutrip::charmeRamasse(a, 215.f) == &dits[2]);
    VRAI(jeutrip::charmeRamasse(a, 0.f) == &dits[0]);
    std::swap(dits[0], dits[2]);
    VRAI(jeutrip::charmeRamasse(a, 215.f) == &dits[0]);
    VRAI(jeutrip::charmeRamasse(a, -1.f) == &dits[2]);
    dits[2].sorte = D::Touche;
    VRAI(jeutrip::charmeRamasse(a, -1.f) == &dits[0]);
    a.choix = -1.f;
    VRAI(!jeutrip::charmeRamasse(a, 215.f));
}
int main() {
    for (int i=0;i<bonus::kLoots;++i) VRAI(bonus::indiceTrouvaille(std::to_string(i))==i);
    for (auto v:{"","-1","16","10.3","1x","429496729600"}) VRAI(bonus::indiceTrouvaille(v)==-1);
    choixSimultane();
    { Etat b; const Reglages r = reglages(b); VRAI(r.vitre == 1 && r.rythme == 1 && r.avance == 1 && r.boule == 1 && !r.envers && !r.feu && r.force == 1); } // sans rien : le jeu d'avant
    { Etat b; payer(b, 99); VRAI(b.souffles == 0); payer(b, 1); VRAI(b.souffles == 1 && b.eclats == 0 && b.gagnes == 100); { Etat c; c.cherte = 1.8f; payer(c, 179); VRAI(c.souffles == 0); payer(c, 1); VRAI(c.souffles == 1 && prix(c) == 270); } choisir(b, Jackpot); payer(b, 5); VRAI(b.eclats == 10); ramasser(b, Envers); const int a = b.eclats; payer(b, 1); VRAI(b.eclats == a + 6); }
    { Etat b; ramasser(b, Geante); VRAI(reglages(b).vitre > 1.4f); for (int i = 0; i < 120 * 12; ++i) pas(b, 1.f / 120); VRAI(reglages(b).vitre < 1.01f); ramasser(b, Geante); ramasser(b, Minuscule); VRAI(!b.actif(Geante) && reglages(b).vitre < 1.f); }
    { Etat b; int q = 0; VRAI(!sauver(b, q)); choisir(b, Ange); VRAI(sauver(b, q) && q == Ange); VRAI(!sauver(b, q)); nouveauTrip(b); VRAI(sauver(b, q)); choisir(b, MainSure); int n = 0; for (int i = 0; i < 9; ++i) n += sauver(b, q); VRAI(n == 3); ramasser(b, Filet); VRAI(sauver(b, q) && q == -2); }
    { std::set<int> vus; for (unsigned g = 1; g < 400; ++g) { Etat b; b.tirage = g * 2654435761u; int avant = -1; for (int k = 0; k < 8; ++k) { const auto r = proposer(b); VRAI(r[0] != r[1] && r[0] >= 0 && r[1] >= 0 && r[0] < kCharmes && r[1] < kCharmes); choisir(b, r[k & 1]); vus.insert(r[0]); }
          for (int c : b.charmes) VRAI(c <= 2); for (int p = 0; p < 5; ++p) for (int k = 0; k < 6; ++k) { const int l = tirerLoot(b, p); VRAI(l >= 0 && l < kLoots && l != avant); avant = l; } } VRAI(vus.size() == size_t(kCharmes)); }
    { Etat b; rate(b); VRAI(reglages(b).vitre == 1); renvoi(b); rate(b); VRAI(b.appui == 0);
      rate(b); VRAI(b.appui == 2 && b.renvois == 0 && reglages(b).vitre > 1.1f);
      renvoi(b); VRAI(b.appui == 1 && reglages(b).vitre > 1.f && reglages(b).vitre < 1.1f);
      renvoi(b); VRAI(!b.appui && b.renvois == 2 && reglages(b).vitre == 1);
      rate(b); rate(b); ramasser(b, Geante); VRAI(reglages(b).vitre > 1.4f);
      nouveauTrip(b); VRAI(b.appui == 0 && b.ratesDeSuite == 0); }
    { Etat b; guirlande(b); VRAI(reglages(b).attire); pas(b, 4.6f); VRAI(!reglages(b).attire);
      ramasser(b, Attire); guirlande(b); VRAI(b.loots[Attire] == kFichesLoots[Attire].duree); }
    for (unsigned g = 1; g <= 512; ++g) {
        Etat b; b.tirage = g * 2654435761u;
        const int neuf = int(g % kCharmes);
        const auto choix = proposer(b, ~(1u << neuf));
        VRAI(choix[0] != choix[1] && (choix[0] == neuf || choix[1] == neuf));
        VRAI(tirerLoot(b, int(g % 5), true, ~(1u << Feu)) == Feu);
        ramasser(b, Feu);
        for (int p = 0; p < 5; ++p) {
            const int dernier = b.dernierLoot;
            const int l = tirerLoot(b, p, true, ~0u);
            VRAI(l != dernier && l != Feu && !kFichesLoots[l].malus);
        }
        rate(b); rate(b);
        for (int p = 0; p < 5; ++p) VRAI(!kFichesLoots[tirerLoot(b, p)].malus);
        nouveauTrip(b); ramasser(b, Gravite);
        for (int p = 0; p < 5; ++p) VRAI(!kFichesLoots[tirerLoot(b, p)].malus);
    }
    { Etat b; b.loots.fill(2.f); b.dernierLoot = Pluie;
      VRAI(tirerLoot(b, 4, true) == Triple && tirerLoot(b, 4, true) == Pluie); }
    for (const auto& n : kNomsCharmes) for (int l = 0; l < 3; ++l) VRAI(n.nom[l] && n.effet[l] && std::strlen(n.effet[l]) > 4);
    for (const auto& f : kFichesLoots) for (int l = 0; l < 3; ++l) VRAI(f.nom.nom[l] && std::strlen(f.nom.nom[l]) > 3);
    std::puts("Bonus : bon"); return 0;
}
