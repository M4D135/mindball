// Banc des cloisons : ce que devient l'échange quand le joueur garde « avancer » appuyé.
//   . env.sh ; bancCloisons            (dix parties de trois minutes par pilote)
//   "$O/banc-cloisons" [parties] [secondes] [détail]
// Compte les renvois serrés (moins de 0,3 s après le précédent), les montées gagnées ainsi,
// les fois où la boule entre dans la matière d'une cloison et les parties bloquées.
// Mesure les ouvertures et les percées du joueur pendant la partie.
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
    using E = ERicocheySimEvent; using P = trip::Phase;
    const int parties = n > 1 ? std::atoi(a[1]) : 10;
    const double duree = n > 2 ? std::atof(a[2]) : 180;
    const bool detail = n > 3;
    const float r = FRicocheyOriginalArtSpec::BallGameplayRadius;
    // BANC_SUIVI="<pilote 1 ou 2> <100 ou 50> <partie> <de> <à>" : cette partie, pas à pas.
    const char* suivi = std::getenv("BANC_SUIVI"); int quel[3]{}; double de = 0, a_ = 0;
    if (suivi) std::sscanf(suivi, "%d %d %d %lf %lf", quel, quel + 1, quel + 2, &de, &a_);
    int code = 0;
    for (auto pilote : {jeutrip::Pilote::DebutantSouris, jeutrip::Pilote::HabitueSouris}) for (int part : {100, 50}) {
        jeutrip::piloteChoisi() = pilote;
        int renvois = 0, serres = 0, courts = 0, montees = 0, rafale = 0, matiere = 0, bloquees = 0, franchies = 0, sommets = 0, finies = 0;
        double arret = 0, arretMax = 0, total = 0, distance = 0, attente = 0;
        int ouvertures=0,percees=0;
        for (int k = 0; k < parties; ++k) {
            Partie j{ERicocheyBareme::Ferro};
            j.demarrerTrip();
            auto& e = trip::courant();
            trip::recommencer(e);
            j.Trip.bilan.parties = 300 + k; // la main simulée change à chaque partie
            double dernier = -9, ici = 0; int suite = 0; bool dans = false, bloquee = false; P phase = P::Sobre;
            int pasArene=0,contactsArene=0;
            for (int i = 0; i < duree * 120; ++i) {
                if (j.perdu()) { ++finies; break; }
                const double t = i / 120.;
                j.Trip.fonce = part == 100 || std::fmod(t, 6.) < .06 * part;
                const float niveau = e.niveau;
                const double avant = j.etat().Travel; const int section = j.etat().Stage;
                const auto commande = j.piloteTrip(jeutrip::RobotLibre);
                j.pas(commande);
                const auto& s = j.etat();
                total += 1 / 120.;
                if (suivi && int(pilote) == quel[0] && part == quel[1] && k == quel[2] && t > de && t < a_ && (i % 8 == 0 || !j.evenements().IsEmpty())) {
                    std::printf("%.3f trajet %.0f à %.0f cm/s, boule à %.0f cm (%+.0f, rythme %.2f) %+.2f %+.2f, vitre %+.2f %+.2f, phase %d niveau %.1f", t, s.Travel, s.Speed,
                        s.BallDepth, s.BallDepthVelocity, j.Simulation.loisTrip().rythme, s.Ball.X, s.Ball.Y, s.Paddle.X, s.Paddle.Y, int(e.phase), e.niveau);
                    for (const auto& g : j.stage().Gates) if (g.Z - s.Travel > -300 && g.Z - s.Travel < 1500) std::printf(" | cloison %.0f+%.0f", g.Z - s.Travel, g.Thickness);
                    for (const auto& o : j.stage().Obstacles) if (o.Z - s.Travel > -300 && o.Z - s.Travel < 1500) std::printf(" | obstacle %.0f+%.0f (%.0f %.0f, %.0fx%.0f)", o.Z - s.Travel, o.Depth, o.X, o.Y, o.Width, o.Height);
                    for (const auto& v : j.evenements()) std::printf(" E%d(%d)", int(v.Type), int(v.Aux));
                    for (const auto& v : j.contactsVisuels()) std::printf(" C%d(%.0f)", int(v.genre), v.surface - s.Travel);
                    std::puts("");
                }
                if (s.Stage != section) ++franchies; else distance += s.Travel - avant;
                for (const auto& v : j.evenements()) {
                    if (v.Type != E::PaddleCatch || !v.bVraiRenvoi) continue;
                    ++renvois;
                    if (t - dernier < .3) {
                        ++serres; ++suite; montees += e.niveau > niveau;
                        if (detail) {
                            std::printf("  serré : pilote %s partie %d à %.1f s, %.2f s après, trajet %.0f, boule %+.2f %+.2f, vitre %+.2f %+.2f",
                                jeutrip::nomPilote(pilote), k, t, t - dernier, s.Travel, s.Ball.X, s.Ball.Y, s.Paddle.X, s.Paddle.Y);
                            for (const auto& g : j.stage().Gates) if (std::abs(g.Z - s.Travel) < 900) std::printf(" | cloison à %.0f cm, ép. %.0f", g.Z - s.Travel, g.Thickness);
                            for (const auto& o : j.stage().Obstacles) if (std::abs(o.Z - s.Travel) < 500) std::printf(" | obstacle à %.0f cm", o.Z - s.Travel);
                            std::puts("");
                        }
                    } else suite = 0;
                    if (t - dernier < .75) ++courts;
                    rafale = std::max(rafale, suite);
                    dernier = t;
                }
                if (e.phase == P::Envol && phase != P::Envol) ++sommets;
                phase = e.phase;
                const bool enJeu = !s.bBallStuck && !s.bServiceDiffere && !j.Trip.abri && !j.Trip.ouvrir;
                bool dedans = false;
                if (enJeu) {
                    const auto m = j.monde();
                    const FVector2D xy{s.Ball.X * (m.X - r), -s.Ball.Y * (m.Y - r)};
                    const double z = s.Travel + s.BallDepth;
                    for (const auto& g : j.stage().Gates) {
                        if (g.bBreakable && g.Holes.IsEmpty()) continue;
                        const double face = g.Z, dos = face + std::clamp(g.Thickness, 40.f, 700.f);
                        if (z <= face + 2 || z >= dos - 2) continue;
                        bool libre = false;
                        for (const auto& h : g.Holes)
                            libre |= FRicocheyLevelPack::OpeningAdmits(FRicocheyLevelPack::EffectiveOpening(h, j.temps(), m), xy, .5f);
                        dedans |= !libre;
                    }
                }
                if (dedans && !dans) {
                    ++matiere;
                    if (detail) std::printf("  matière : pilote %s partie %d à %.1f s, trajet %.0f, boule à %.0f cm devant la vitre\n", jeutrip::nomPilote(pilote), k, t, s.Travel, s.BallDepth);
                }
                dans = dedans;
                // Arrêté en gardant « avancer », la boule en jeu.
                if (enJeu && (e.phase == P::Montee || e.phase == P::Sobre || e.phase == P::Penombre) && commande.bAdvance && s.Stage == section && (s.Travel - avant) * 120 < 5) {
                    arret += 1 / 120.; ici += 1 / 120.; arretMax = std::max(arretMax, ici);
                    const auto& rencontre=j.Trip.aventure.boss;
                    if(rencontre.active()){
                        ++pasArene;
                        contactsArene+=int(rencontre.dits.size());
                    }
                } else {ici=0;pasArene=contactsArene=0;}
                if(j.Trip.passage==0.f)++ouvertures;
                if(j.Trip.percees>=3&&j.Trip.percees%3==0)
                    for(const auto& v:j.evenements())if(v.Type==E::GatePass)++percees;
                attente = std::max(attente, double(j.Trip.sansBoule));
                if (!bloquee && ((s.bBallStuck && s.StuckHoldTime > 8) || j.Trip.sansBoule > 20 || ici > 60)) {
                    bloquee = true; ++bloquees;
                    if (detail) std::printf("  bloquée : pilote %s partie %d à %.1f s, trajet %.0f, boule tenue %d, sans boule %.1f s, arrêté %.1f s\n",
                        jeutrip::nomPilote(pilote), k, t, s.Travel, int(s.bBallStuck), j.Trip.sansBoule, ici);
                    const auto& rencontre=j.Trip.aventure.boss;
                    std::printf("  diagnostic : partie %d à %.2f s, section %d, trajet %.0f, phase %d, rencontre %d phase %d temps %.2f, %d pas en arène sur %.0f, %d événements\n",
                        k,t,s.Stage,s.Travel,int(e.phase),rencontre.quoi,int(rencontre.phase),rencontre.temps,pasArene,ici*120.,contactsArene);
                }
            }
        }
        std::printf("%s, avance tenue %d %% du temps, %d parties de %.0f s : %d renvois, %d à moins de 0,3 s du précédent (%d à moins de 0,75 s, plus longue rafale %d), "
            "montées gagnées ainsi %d ; boule dans la matière %d ; parties bloquées %d ; %d sommets, %d parties finies\n",
            jeutrip::nomPilote(pilote), part, parties, duree, renvois, serres, courts, serres ? rafale + 1 : 0, montees, matiere, bloquees, sommets, finies);
        std::printf("    parcours : %.0f m, %d sections ; arrêté devant une cloison %.0f %% du temps, au plus %.1f s de suite ; plus longue attente de la boule %.1f s\n",
            distance / 100, franchies, 100 * arret / std::max(1., total), arretMax, attente);
        std::printf("    %d ouvertures signalées, %d séries de trois passages\n",ouvertures,percees);
        code |= matiere || bloquees;
    }
    return code;
}
