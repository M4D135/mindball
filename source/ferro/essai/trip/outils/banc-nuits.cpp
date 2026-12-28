// Banc des nuits : des nuits entières, sans image, jusqu'à l'aube ou jusqu'à ce qu'il retombe.
//   . env.sh ; banc banc-nuits [nuits par main] [secondes au plus] [nuits déjà gagnées]
// Dit, par main simulée : combien atteignent l'aube, en combien de temps, l'heure où tombent les autres,
// et la plus longue attente entre deux envols. Le résultat de la nuit est libre ;
// un service pendant le bilan d'une salle ou un bilan sans fin sont des erreurs.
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
    using E = ERicocheySimEvent; using P = trip::Phase; using R = rencontre::Rencontre;
    const int parties = n > 1 ? std::atoi(a[1]) : 24;
    const double duree = n > 2 ? std::atof(a[2]) : 5400;
    const int gagnees = n > 3 ? std::atoi(a[3]) : 0;
    const auto med = [](std::vector<double> v, double q) { if (v.empty()) return 0.; std::sort(v.begin(), v.end()); return v[size_t(q * double(v.size() - 1))]; };
    int bilans = 0, victoires = 0, defaites = 0, attenteMax = 0;
    for (auto pilote : {jeutrip::Pilote::DebutantSouris, jeutrip::Pilote::HabitueSouris}) for (bool avance : {false, true}) {
        jeutrip::piloteChoisi() = pilote;
        std::vector<double> aubes, chutes, heures, attentes, pires, sobres, vies, bass, perdues; int renvois = 0, rates = 0, perdus = 0, objets = 0;
        for (int k = 0; k < parties; ++k) {
            jeutrip::livre().nuits = gagnees; // chaque nuit part du même point
            Partie j{ERicocheyBareme::Ferro};
            j.demarrerTrip(); j.fenetre(1710, 1107);
            auto& e = trip::courant(); trip::recommencer(e);
            j.Trip.bilan.parties = 300 + 7 * k;
            double envol = 0, pire = 0, sobre = 0, t = 0, somme = 0; P avant = P::Sobre; bool fini = false; int bas = 9, depenses = 0, message = 0;
            int attente = 0;
            for (int i = 0; i < duree * 120; ++i) {
                t = i / 120.;
                j.Trip.fonce = avance;
                const auto& r = j.Trip.aventure.boss;
                const auto phase = r.phase;
                const bool bilan = phase == R::Gagne || phase == R::Perdu;
                const bool prise = j.etat().bBallStuck || j.etat().bServiceDiffere;
                auto commande = j.piloteTrip(jeutrip::RobotLibre);
                // Même une série de clics pendant l'annonce ne sert pas
                // la balle suivante avant que le couloir soit revenu.
                if (bilan && !avance) commande.bLaunch = true;
                j.pas(commande);
                if (bilan) {
                    attenteMax = std::max(attenteMax, ++attente);
                    if ((prise && !j.etat().bBallStuck && !j.etat().bServiceDiffere) || attente > 120 * 12) {
                        std::fprintf(stderr, "%s, avance %d, nuit %d, %.3f s : salle %d, phase %d, bille relancée ou bilan bloqué après %d pas\n",
                            jeutrip::nomPilote(pilote), avance, k, t, r.quoi, int(phase), attente);
                        return 2;
                    }
                    if (r.phase != phase) {
                        ++bilans;
                        if (phase == R::Gagne) ++victoires; else ++defaites;
                    }
                } else attente = 0;
                for (const auto& v : j.evenements()) { rates += v.Type == E::PaddleMiss; renvois += v.Type == E::PaddleCatch && v.bVraiRenvoi; }
                if (e.phase == P::Envol && avant != P::Envol) { attentes.push_back(t - envol); pire = std::max(pire, t - envol); envol = t; }
                if (e.phase == P::Montee && (avant == P::Sobre || avant == P::Penombre)) ++objets;
                if ((e.phase == P::Sobre || e.phase == P::Penombre) && avant == P::Montee) ++perdus;
                if (e.phase == P::Sobre || e.phase == P::Penombre) sobre += 1 / 120.;
                const auto& av = j.Trip.aventure; somme += av.laNuit.souffles / 120.; bas = std::min(bas, av.laNuit.souffles);
                if (av.message.sorte != message) { message = av.message.sorte; depenses += message == jeutrip::Aventure::Releve || message == jeutrip::Aventure::Emporte; }
                avant = e.phase;
                if (e.phase == P::Fin) { fini = true; break; }
            }
            if (!fini) pire = std::max(pire, t - envol);
            pires.push_back(pire); sobres.push_back(sobre / std::max(1., t)); vies.push_back(somme / std::max(1., t)); bass.push_back(bas); perdues.push_back(depenses);
            if (fini && e.matin) aubes.push_back(t); else { chutes.push_back(t); heures.push_back(j.Trip.aventure.laNuit.heures); }
        }
        std::printf("%s, %s, %d nuits : %zu jusqu'à l'aube (%.0f min au milieu, %.0f à %.0f) ; %zu tombées (à %.0f min, %.0f heures gagnées) ; boules renvoyées %.1f %%\n"
                    "    entre deux envols : %.0f s au milieu, %.0f s une fois sur dix, %.0f s au pire ; trips perdus %d sur %d ; %.0f %% du temps sobre ; souffles %.1f en moyenne, %.0f au plus bas (%.0f la pire nuit), %.0f perdus par nuit\n",
            jeutrip::nomPilote(pilote), avance ? "avance toujours" : "à sa guise", parties, aubes.size(), med(aubes, .5) / 60, med(aubes, 0) / 60, med(aubes, 1) / 60, chutes.size(), med(chutes, .5) / 60, med(heures, .5),
            100. * renvois / std::max(1, renvois + rates), med(attentes, .5), med(attentes, .9), med(pires, 1), perdus, objets, 100 * med(sobres, .5), med(vies, .5), med(bass, .5), med(bass, 0), med(perdues, .5));
    }
    std::printf("%d bilans terminés (%d gagnés, %d perdus), attente maximale %.3f s, aucun service prématuré.\n",
                bilans, victoires, defaites, attenteMax / 120.);
    return duree >= 240 && parties >= 1 && !bilans ? 3 : 0;
}
