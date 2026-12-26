// Contrôle des choix par les commandes du jeu, à 120 Hz.
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>
#define private public
#include "Partie.hpp"
#undef private

#define VERIFIER(c) do { if (!(c)) { std::fprintf(stderr, "%s, ligne %d : %s\n", __func__, __LINE__, #c); std::exit(1); } } while (false)
using G = trip::Genre;
using P = trip::Phase;

static void partir(Partie& j, int largeur) {
    VERIFIER(j.demarrerTrip());
    trip::recommencer(trip::courant());
    j.fenetre(largeur, 900);
}

static FRicocheyInputFrame viser(const Partie& j, float x, float y) {
    FRicocheyInputFrame in{};
    in.bPaddleAbsolute = in.bLaunch = true;
    in.PaddleX = std::clamp(x / std::max(40.f, float(j.monde().X - j.demiRaquette())), -1.f, 1.f);
    in.PaddleY = std::clamp(-y / std::max(40.f, float(j.monde().Y - j.demiRaquette())), -1.f, 1.f);
    return in;
}

static void sansPrise(int largeur) {
    Partie j{ERicocheyBareme::Ferro};
    partir(j, largeur);
    const auto& e = trip::courant();
    for (int i = 0; i < 24*120 && !j.perdu(); ++i) {
        j.pas(viser(j, 0, 0));
        VERIFIER(e.genre == G::Aucun && j.Trip.bilan.objets == 0 && e.niveau == 0);
        if (i < 4*120) VERIFIER(j.Trip.aucunObjet());
    }
    VERIFIER(j.Trip.choix >= 2);
    std::printf("Centre, largeur %d : %d propositions laissées, couloir commun intact.\n", largeur, j.Trip.choix);
}

static void toutEviter(int largeur) {
    Partie j{ERicocheyBareme::Ferro};
    partir(j, largeur);
    j.fuirTrip(true);
    const auto& e = trip::courant();
    for (int i = 0; i < 60*120 && !j.perdu(); ++i)
        j.pas(j.piloteTrip(jeutrip::RobotLibre));
    VERIFIER(j.perdu() && e.phase == P::Fin);
    VERIFIER(j.Trip.bilan.objets == 0 && j.Trip.bilan.renvois == 0);
    VERIFIER(e.rates == 2 + 2*nuit::kSouffles && j.Trip.aventure.laNuit.souffles == 0);
}

static void prendreUnSeulCote(int largeur, G genre) {
    Partie j{ERicocheyBareme::Ferro};
    partir(j, largeur);
    const auto& e = trip::courant();
    int v = -1;
    for (int i = 0; i < 36*120 && !j.perdu(); ++i) {
        float x = 0, y = 0;
        for (const auto& o : j.Trip.objets) if (o.genre == genre && !o.passe) {
            x = o.cote; y = o.y - o.dy - o.ey;
            if (v == -1) {
                v = o.variante;
                trip::lieuxPrets()[size_t(genre)] = 0;
            }
            VERIFIER(v == o.variante);
        }
        j.pas(viser(j, x, y));
        if (e.genre == G::Aucun) continue;
        VERIFIER(e.genre == genre && e.variante == v && j.Trip.bilan.objets == 1);
        VERIFIER(j.Trip.aucunObjet() && e.phase == P::Montee && e.visites[size_t(genre)] == 1);
        if (genre != G::Prisme) VERIFIER(v == 2);
        if (genre == G::Dub) VERIFIER(trip::facteurBoule(e) < .99f);
        if (genre == G::Enfer) VERIFIER(trip::lanterne(e));
        trip::lieuxPrets()[size_t(genre)] = ~0u;
        return;
    }
    VERIFIER(false);
}

static void ignorerEnVol() {
    Partie j{ERicocheyBareme::Ferro};
    partir(j, 1600);
    auto& e = trip::courant();
    bool choix = false;
    for (int i = 0; i < 320*120 && !j.perdu(); ++i) {
        const auto in = e.phase == P::Envol || j.Trip.abri ? viser(j, 0, 0) : j.piloteTrip(jeutrip::RobotPrisme);
        const auto visites = e.visites;
        const auto prises = j.Trip.bilan.objets;
        j.pas(in);
        if (visites != e.visites) VERIFIER(j.Trip.bilan.objets == prises + 1);
        if (e.phase == P::Envol && !j.Trip.aucunObjet()) choix = true;
        if (choix && e.phase == P::Sobre) {
            VERIFIER(e.genre == G::Aucun && e.voyages == 1);
            std::puts("Sommet sans prise : retour au couloir commun.");
            return;
        }
    }
    VERIFIER(false);
}

int main() {
    for (int largeur : {600, 1280, 1920}) {
        sansPrise(largeur);
        toutEviter(largeur);
        for (G g : {G::Prisme, G::Dub, G::Enfer}) prendreUnSeulCote(largeur, g);
    }
    ignorerEnVol();
    std::puts("Produits et choix : tout passe.");
}
