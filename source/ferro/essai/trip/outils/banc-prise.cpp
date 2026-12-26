// Banc de la prise : quand le joueur prend un objet, le temps s'étire (jeutrip::etirer). Combien de temps gagne-t-il pour retrouver la boule ?
//   . env.sh ; banc banc-prise [parties] [secondes]
// Dit le délai entre la prise et le retour suivant de la boule, les boules manquées dans les deux secondes, et vérifie que le joueur
// qui avance ne rattrape jamais la boule partie devant. Code 1 s'il y a une faute.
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

int main(int n, char** a) {
    using E = ERicocheySimEvent;
    const int parties = n > 1 ? std::atoi(a[1]) : 12;
    const double duree = n > 2 ? std::atof(a[2]) : 120;
    int code = 0;
    for (auto pilote : {jeutrip::Pilote::DebutantSouris, jeutrip::Pilote::HabitueSouris}) for (bool avance : {false, true}) {
        jeutrip::piloteChoisi() = pilote;
        int prises = 0, tot = 0, rates = 0, renvois = 0, ratesTot = 0, rattrapee = 0;
        double lent = 9, tard = 0; std::vector<double> delais;
        for (int k = 0; k < parties; ++k) {
            Partie j{ERicocheyBareme::Ferro};
            j.demarrerTrip(); j.fenetre(1710, 1107);
            trip::recommencer(trip::courant());
            j.Trip.bilan.parties = 900 + k;
            const int scenario = std::array<int, 3>{jeutrip::RobotPrisme, jeutrip::RobotDub, jeutrip::RobotLibre}[size_t(k % 3)];
            double prise = -1e9; bool attend = false;
            for (int i = 0; i < duree * 120; ++i) {
                if (j.perdu()) break;
                const double t = i / 120.;
                j.Trip.fonce = avance;
                j.pas(j.piloteTrip(scenario));
                const auto& s = j.etat();
                for (const auto& x : j.Trip.signaux) {
                    if (x.sorte == jeutrip::Signal::Objet) { prise = t; attend = true; ++prises; continue; }
                    if (x.sorte == jeutrip::Signal::Choc) continue;
                    const bool rate = x.sorte == jeutrip::Signal::Rate;
                    ++renvois; ratesTot += rate;
                    if (attend) { delais.push_back(t - prise); tard = std::max(tard, t - prise); attend = false; }
                    if (t - prise < 2.) { ++tot; rates += rate; }
                }
                if (j.Trip.prise >= 0.f) {
                    lent = std::min(lent, double(j.Simulation.loisTrip().rythme));
                    // Le terme soustrait à la boule est portage(Speed), pas Speed : avec l'avance automatique,
                    // Speed reste >= 380 et la vieille comparaison comptait des rattrapages qui n'en sont pas.
                    if (!s.bBallStuck && !s.bServiceDiffere && !j.Trip.abri && s.BallDepthVelocity > 1. &&
                        s.BallDepthVelocity * j.Simulation.loisTrip().rythme <= FRicocheySimulation::LoisTrip::portage(s.Speed)) ++rattrapee;
                }
            }
        }
        std::sort(delais.begin(), delais.end());
        const auto part = [&](double q) { return delais.empty() ? 0. : delais[size_t(q * double(delais.size() - 1))]; };
        std::printf("%s, %s : %d prises ; boule de retour après %.2f s (médiane), %.2f s au plus tôt, %.2f s au plus tard ; %d arrivées dans les deux secondes, %d manquées ; "
                    "allure au plus lent %.2f ; boules %d, manquées %d ; pas où il la rattrape %d\n",
                    pilote == jeutrip::Pilote::DebutantSouris ? "débutant" : "habitué", avance ? "avance toujours" : "à sa guise", prises, part(.5), part(0), tard, tot, rates, lent, renvois, ratesTot, rattrapee);
        if (rattrapee || !prises) code = 1;
    }
    std::puts(code ? "BANC DE LA PRISE : FAUTE" : "BANC DE LA PRISE : aucune faute");
    return code;
}
