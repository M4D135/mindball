#include <string>
#include "../RencontreTrip.hpp"
#include "../../semis/include/semis.h"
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
static void verifierAlliages() {
    int vus = 0, positifs = 0, negatifs = 0;
    for (int l = 0; l < kLoots; ++l) {
        Etat b; b.tirage = 1234567u + 2654435761u * unsigned(l + 1);
        ramasser(b,l);
        const auto graine=b.tirage;
        Alliage a; int debut=-1;
        std::set<int> indices;
        std::set<std::array<float,6>> signatures;
        for (int k = 0; k < 16; ++k) {
            a.prendre(b, l);
            if (!k) debut=a.indice;
            VRAI(a.indice>=0 && a.indice<16 && a.reste==4.f && indices.insert(a.indice).second);
            Commandes c{}; c.dt=1.f/120.f; c.vitre=1.f;
            Reglages r;
            trip_bonus_commandes(b,r,c);
            a.appliquer(b,r,c);
            const auto ref=reglages(b);
            VRAI(b.tirage==graine && r.envers==ref.envers && r.colle==ref.colle && r.feu==ref.feu);
            const std::array<float,6> ecarts{r.vitre-ref.vitre, r.boule-ref.boule, ref.rythme-r.rythme,
                                             r.avance-ref.avance, r.attraction-ref.attraction, ref.gravite-r.gravite};
            VRAI(signatures.insert(ecarts).second);
            const bool malus=kFichesLoots[l].malus;
            const float sens=malus?-1.f:1.f;
            VRAI(a.intensite(b)==sens);
            float somme=0;
            for (float x:ecarts){VRAI(x*sens>=0.f);somme+=std::abs(x);}
            VRAI(somme>0.f);
            ++vus;
            if(malus)++negatifs;else ++positifs;
            a.pas(3.75f);VRAI(a.intensite(b)==.5f*sens);
            a.pas(.25f);VRAI(a.reste==0.f && a.intensite(b)==0.f);
        }
        a.prendre(b,l);VRAI(a.indice==debut && b.tirage==graine);
        a.prendre(b,kLoots);VRAI(a.indice==debut && a.objet==l);
        b.appui=2;
        if(kFichesLoots[l].malus)VRAI(a.intensite(b)==0.f);
    }
    VRAI(vus==256 && positifs==192 && negatifs==64);
    // À âge et famille constants la légende doit suivre la gravure affichée.
    jeutrip::Aventure pose;
    pose.dire(jeutrip::Aventure::Trouve,Disco);
    pose.message.age=.6f;
    std::set<std::vector<double>> legendes;
    for(int k=0;k<16;++k){
        pose.alliage.prendre(pose.bonus,Disco);
        std::vector<double> marque;
        jeutrip::marquer(marque,pose,false);
        VRAI(legendes.insert(marque).second);
    }
    { Etat b; ramasser(b,Minuscule); VRAI(reglages(b).boule==.74f); }
    { Etat b; Reglages r; Commandes c{}; c.dt = 1.f / 120.f; c.vitre = 1; for (int k = 0; k < 480; ++k) { trip_bonus_commandes(b, r, c); trip_bonus_alliage(b, r, c, 0, 1.f); VRAI(c.vitre >= 1.f && c.vitre <= 1.15001f); } VRAI(std::fabs(c.vitre - 1.15f) < 1e-3f); }
    std::printf("Alliages : %d combinaisons, %d bonus, %d malus, lissage 480 pas OK\n", vus, positifs, negatifs);
}
int main() {
    verifierAlliages();
    ParametresPose p{};
    const auto lire = [&](const std::string& texte) {
        return trip_lire_pose(reinterpret_cast<const uint8_t*>(texte.data()), texte.size(), &p);
    };
    for (int i=0;i<bonus::kLoots;++i)
        VRAI(lire("prisme:3+l"+std::to_string(i)) && p.option==PoseTrouvaille && p.indice==i);
    for (auto v:{"","-1","16","10.3","1x","429496729600"}) {
        VRAI(!lire(std::string("prisme:3+l")+v));
        VRAI(p.option==PoseTrouvaille && p.indice==bonus::kLoots-1);
    }
    VRAI(lire("dub:3+c1.2") && p.option==PoseCharmes && p.indice==1 && p.autre==2 && p.chose==-1);
    VRAI(lire("enfer:4+c0.5+nu") && p.chose==.5f && !p.astral && p.option==PoseSimple);
    VRAI(lire("enfer:4+charmes0.11+chose.4+confort") && p.chose==.4f && p.confort);
    VRAI(p.option==PoseCharmes && p.indice==0 && p.autre==bonus::kCharmes-1);
    VRAI(lire("prisme:3.35+v1+h60+t1.5+g12@2.39@7") && p.mode==PoseNiveau);
    VRAI(p.de==3.35f && p.horloge==60.f && p.temps==1.5f && p.variante==1);
    VRAI(p.option==PoseRencontre && p.indice==12 && p.instant==2.39f && p.autre==7);
    VRAI(lire("matin:.85+s4+n7.5_2+nu") && p.mode==PoseMatin && p.scene==4);
    VRAI(p.position==.85f && p.option==PoseNuit && p.instant==7.5f && p.autre==2 && !p.astral);
    VRAI(lire("enfer:pose:.3+w3+ddub+v2") && p.mode==PoseArrivee && p.variante_avant==3);
    VRAI(!lire("dub:pose:.3+w3+denfer+v2") && p.mode==PoseArrivee && p.avant==2);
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
