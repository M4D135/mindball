// Le choix d'un charme se fait une seule fois, même si les deux objets
// touchent la vitre pendant le même pas. Utilise la vraie boucle de partie.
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
#include "RicocheyOriginalArtSpec.h"

static bool verifier(float x, float demi, bool inverser, int attendu) {
    namespace bt = rencontre::butin;
    using namespace jeutrip;
    Partie j{ERicocheyBareme::Ferro};
    j.demarrerTrip();
    j.fenetre(1280, 720);
    auto& e = trip::courant();
    e.sortie = 1.f;
    e.phase = trip::Phase::Montee;
    e.genre = trip::Genre::Prisme;
    e.gardien = trip::Gardien::La;
    auto& a = j.aventureEssai();
    a.robot = true;
    j.Simulation.loisTrip().vitre = 2.f * demi;
    j.Simulation.etatEssai().Paddle.X = x / std::max(40., j.monde().X - demi);
    j.apresRencontreTrip();
    a.offre = {bonus::MainSure, bonus::Aimant};
    a.choix = 14.3f;
    const auto ajouter = [&](int genre, float position) {
        auto* c = a.butin.creer(genre, position, 0, 1, 58, 58, 58);
        if (!c) std::abort();
        c->solide = false;
        c->cadeau = true;
        c->vz = -420.f;
    };
    for (int i = 0; i < 2; ++i) {
        int cote = inverser ? 1 - i : i;
        ajouter(bt::kCharme + a.offre[cote], cote ? kCoteCharme : x > 0 ? 118.f : -kCoteCharme);
    }
    ajouter(bt::kEclat, x);
    j.Trip.signaux.clear();
    j.apresRencontreTrip();
    j.apresRencontreTrip();
    int gardes = 0, eclats = 0;
    for (auto s : j.Trip.signaux) if (s.sorte == Signal::Butin) {
        gardes += s.genre == 22;
        eclats += s.genre == 20;
    }
    const int gauche = a.bonus.charmes[bonus::MainSure], droite = a.bonus.charmes[bonus::Aimant];
    const bool bon = gauche + droite == 1 && a.bonus.charmes[attendu] == 1 && gardes == 1 && eclats == 1 &&
                     a.choix < 0.f && a.offre[0] == -1 && a.offre[1] == -1 && e.gardien == trip::Gardien::Fait;
    if (!bon) std::printf("Vitre %.1f, x %.1f, ordre %d, charmes %d + %d, signaux %d, éclats %d\n",
                          demi, x, int(inverser), gauche, droite, gardes, eclats);
    return bon;
}

int main() {
    int erreurs = 0;
    for (bool inverse : {false, true}) {
        erreurs += !verifier(215.f, 125.f, inverse, bonus::Aimant);
        erreurs += !verifier(-215.f, 125.f, inverse, bonus::MainSure);
        erreurs += !verifier(0, 205.f, inverse, bonus::MainSure);
    }
    std::printf("Choix de charme, 6 essais, %d échecs\n", erreurs);
    return erreurs != 0;
}
