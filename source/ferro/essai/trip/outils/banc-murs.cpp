// Banc des murs : sur quoi la boule rebondit-elle ? Trente minutes par pilote, avec et sans « avancer » gardé.
//   . env.sh ; bancMurs [parties] [secondes] [1 : dire les fautes, 2 : dire tous les demi-tours]
// Vérifie chaque demi-tour au loin, interdit tout renvoi à distance fixe et détecte
// la boule dans la matière d'un mur ou d'un obstacle, les parties bloquées et les rafales de renvois. Code 1 s'il y a une faute.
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
    const int detail = n > 3 ? std::atoi(a[3]) : 0; // 1 : les fautes ; 2 : tous les demi-tours
    const float r = FRicocheyOriginalArtSpec::BallGameplayRadius;
    const char* suivi = std::getenv("BANC_SUIVI"); int quel[3]{}; double de = 0, a_ = 0;
    if (suivi) std::sscanf(suivi, "%d %d %d %lf %lf", quel, quel + 1, quel + 2, &de, &a_);
    int code = 0;
    for (auto pilote : {jeutrip::Pilote::Parfait, jeutrip::Pilote::DebutantSouris, jeutrip::Pilote::HabitueSouris}) for (bool avance : {false, true}) {
        jeutrip::piloteChoisi() = pilote;
        int renvois = 0, rates = 0, serres = 0, matiere = 0, bloquees = 0, finies = 0, sections = 0, sommets = 0;
        int murs = 0, solides = 0, gardes = 0, retoursForces = 0, rien = 0, premiers = 0, reprises = 0; unsigned casses = 0;
        double total = 0, attente = 0, distance = 0, arret = 0, plusCourt = 1e9;
        struct Attente { int fois = 0; double total = 0, pire = 0; }; std::map<std::string, Attente> devant; // par mur : combien d'attentes, combien de temps
        int manquees[4]{}, venues[4]{}; // boules qui reviennent d'un mur, d'un obstacle, du gardien ; manquées
        for (int k = 0; k < parties; ++k) {
            Partie j{ERicocheyBareme::Ferro};
            j.demarrerTrip();
            j.fenetre(1710, 1107); // le plein écran d'un MacBook
            auto& e = trip::courant();
            trip::recommencer(e);
            j.Trip.bilan.parties = 700 + k;
            const int scenario = std::array<int, 4>{jeutrip::RobotPrisme, jeutrip::RobotDub, jeutrip::RobotLibre, jeutrip::RobotEnfer}[size_t(k % 4)];
            double dernier = -9, ici = 0; bool dans = false, bloquee = false, premier = true; P phase = P::Sobre;
            bool volAvant=false, fausseReprise=false;
            int venue = 3;
            for (int i = 0; i < duree * 120; ++i) {
                if (j.perdu()) { ++finies; break; }
                const double t = i / 120.;
                j.Trip.fonce = avance;
                const double avant = j.etat().Travel; const int section = j.etat().Stage;
                // La caméra peut dépasser une boule qui revient. Seul un
                // changement de signe de sa vitesse fait un demi-tour.
                const float vzAvant=j.etat().BallDepthVelocity;
                const auto sortiesAvant=j.Trip.bilan.sortiesArene;
                const int extrasAvant=j.etat().ExtraBalls.Num();
                const auto commande = j.piloteTrip(scenario);
                const bool seule = j.etat().ExtraBalls.IsEmpty(); // à plusieurs boules, deux peuvent toucher la vitre ensemble
                j.pas(commande);
                const auto& s = j.etat();
                const auto m = j.monde();
                total += 1 / 120.;
                if (s.Stage != section) ++sections; else distance += s.Travel - avant;
                bool mur = false, solide = false, fond = false;
                for (const auto& c : j.contactsVisuels()) { (c.genre == ContactVisuel::Porte ? mur : solide) = true; }
                for (const auto& v : j.evenements()) {
                    if (v.Type == E::FarBounce) { ++retoursForces; fond = true; }
                    rates += v.Type == E::PaddleMiss;
                    if (v.Type == E::PaddleMiss || (v.Type == E::PaddleCatch && v.bVraiRenvoi)) { ++venues[venue]; manquees[venue] += v.Type == E::PaddleMiss; venue = 3; }
                    if (v.Type != E::PaddleCatch || !v.bVraiRenvoi) continue;
                    ++renvois;
                    if (t - dernier < .3 && seule) {
                        ++serres;
                        if (detail) {
                            std::printf("  serré : %s avance %d partie %d à %.2f s, %.2f s après, trajet %.0f", jeutrip::nomPilote(pilote), avance, k, t, t - dernier, s.Travel);
                            for (const auto& g : j.stage().Gates) if (std::abs(g.Z - s.Travel) < 900) std::printf(" | mur à %.0f", g.Z - s.Travel);
                            for (const auto& o : j.stage().Obstacles) if (std::abs(o.Z - s.Travel) < 700) std::printf(" | obstacle à %.0f", o.Z - s.Travel);
                            std::puts("");
                        }
                    }
                    if (dernier > 0 && seule) plusCourt = std::min(plusCourt, t - dernier);
                    dernier = t;
                }
                const bool vol = !s.bBallStuck && !s.bServiceDiffere && !j.Trip.abri;

                // Les anciens retours d'envol étaient animés hors simulation :
                // surveiller aussi les transitions, même en l'absence de FarBounce.
                const bool reprise = (j.Trip.abri && !s.bServiceDiffere)
                    || (e.phase == P::Retour && !j.Trip.abri)
                    || (vol && !volAvant && s.BallDepthVelocity < 0.f);
                if (reprise && !fausseReprise) {
                    ++reprises;
                    if (detail) std::printf("  reprise sans service : %s avance %d partie %d à %.2f s, phase %d, z %.1f, vitesse %.1f\n",
                        jeutrip::nomPilote(pilote), avance, k, t, int(e.phase), s.BallDepth, s.BallDepthVelocity);
                }
                fausseReprise = reprise;

                // BANC_SUIVI="<pilote 0 à 2> <avance 0 ou 1> <partie> <de> <à>" : cette partie, pas à pas.
                if (suivi && int(pilote) == quel[0] && int(avance) == quel[1] && k == quel[2] && t > de && t < a_) {
                    std::printf("%.3f trajet %.1f, boule à %.1f (%+.0f) x %+.3f y %+.3f", t, s.Travel, s.BallDepth, s.BallDepthVelocity, s.Ball.X, s.Ball.Y);
                    const auto& a=j.Trip.aventure;std::printf(" Phase %d gard %d boss %d occ %d choix %.1f obj %d murs %d + %d",int(e.phase),int(e.gardien),int(a.boss.phase),a.occupe(),a.choix,j.stage().Obstacles.Num(),j.stage().Gates.Num(),j.suivant()?j.suivant()->Gates.Num():-1);
                    for (const auto& [niveau, base] : {std::pair{&j.stage(), 0.}, std::pair{j.suivant(), double(j.stage().Span)}}) if (niveau) {
                        for (int q = 0; q < niveau->Gates.Num(); ++q) { const auto& g = niveau->Gates[q]; const double d = base + g.Z - s.Travel; if (d > -300 && d < 1300) std::printf(" | mur%s %.0f+%.0f %s", base ? "'" : "", d, g.Thickness, g.Holes[0].Mode.c_str()); }
                        for (int o = 0; o < niveau->Obstacles.Num(); ++o) { const auto& b = niveau->Obstacles[o]; const double d = base + b.Z - s.Travel; if (d > -300 && d < 1300 && !j.casse(o, base != 0.)) std::printf(" | obst%s %.0f+%.0f %s%s", base ? "'" : "", d, b.Depth, b.Mode.c_str(), std::abs(s.Travel + s.BallDepth - base - b.Z) < 150 && FRicocheyLevelPack::ObstacleContainsBall(b, {s.Ball.X * (m.X - r), -s.Ball.Y * (m.Y - r)}, j.temps(), m, r) ? "*" : ""); }
                    }
                    for (const auto& v : j.evenements()) std::printf(" E%d", int(v.Type));
                    for (const auto& v : j.contactsVisuels()) std::printf(" C%d(%.0f)", int(v.genre), v.surface - s.Travel);
                    std::puts("");
                }
                // Un demi-tour au loin : elle partait, elle revient (le renvoi de la vitre est l'autre bout).
                // Au contact, le moteur la replace à la face touchée : on lit donc l'évènement du même pas.
                // Après un tir sorti de l'arène, une boule déjà en vol peut prendre
                // le relais. Ce n'est pas la même balle qui a inversé sa vitesse.
                const bool relais=extrasAvant>s.ExtraBalls.Num()&&j.Trip.bilan.sortiesArene>sortiesAvant;
                if (vol && volAvant && !relais && vzAvant>0.f && s.BallDepthVelocity<0.f) {
                    const char* quoi = "RIEN";
                    if (mur) { ++murs; quoi = "mur"; } else if (solide) { ++solides; quoi = "obstacle"; }
                    else if (fond) { quoi = "RETOUR AUTOMATIQUE";
                    } else if ([&] { // un gardien ou une salle d'arcade : ce qu'elle vient de toucher, ou ce qui est là
                        const auto& g = j.Trip.aventure.boss; if (!g.active()) return false;
                        const double X = s.Ball.X * (m.X - r), Y = -s.Ball.Y * (m.Y - r), Z = s.BallDepth;
                        for (const auto& d : g.dits) if ((d.sorte == rencontre::Dit::Touche || d.sorte == rencontre::Dit::Dur || d.sorte == rencontre::Dit::Casse) && std::abs(d.x - X) < 160 && std::abs(d.y - Y) < 160) return true;
                        for (const auto& c : g.cibles) if (c.genre && !c.cachee) {
                            const double k = c.tour * .01745329, co = std::abs(std::cos(k)), si = std::abs(std::sin(k)), lx = co * c.lx + si * c.ly, ly = si * c.lx + co * c.ly, de = c.marge + r + 18;
                            if (std::abs(c.x - X) < lx + de && std::abs(c.y - Y) < ly + de && std::abs(c.z - Z) < c.lz + de + 14) return true;
                        }
                        return false; }()) { ++gardes; quoi = "gardien"; }
                    else ++rien;
                    venue = mur ? 0 : solide ? 1 : 2;
                    if (premier) { premiers += mur; premier = false; }
                    if (detail > 1 || (detail && quoi[0] < 'a')) std::printf("  %s avance %d partie %d à %.2f s : demi-tour sur %s, à %.0f cm de la vitre (phase %d, x %+.2f y %+.2f)\n",
                        jeutrip::nomPilote(pilote), avance, k, t, quoi, s.BallDepth, int(e.phase), s.Ball.X, s.Ball.Y);
                }
                volAvant = vol;
                if (e.phase == P::Envol && phase != P::Envol) ++sommets;
                phase = e.phase;
                bool dedans = false;
                if (vol && !j.Trip.ouvrir && j.Trip.refermer < 0) {
                    const FVector2D xy{s.Ball.X * (m.X - r), -s.Ball.Y * (m.Y - r)};
                    const double z = s.Travel + s.BallDepth;
                    for (const auto& [niveau, base] : {std::pair{&j.stage(), 0.}, std::pair{j.suivant(), double(j.stage().Span)}}) {
                        if (!niveau) continue;
                        for (const auto& g : niveau->Gates) {
                            if (z <= base + g.Z + 2 || z >= base + g.Z + std::clamp(g.Thickness, 40.f, 700.f) - 2) continue;
                            bool libre = false;
                            for (const auto& h : g.Holes) libre |= FRicocheyLevelPack::OpeningAdmits(FRicocheyLevelPack::EffectiveOpening(h, j.temps(), m), xy, .5f);
                            if(!libre&&detail&&!dans)std::printf("  mur %s, z %g / %g, porte à %g, XY %g %g, vit %g, phase %d, extras %d, tick %d\n",g.Id.c_str(),z,base+g.Z,s.BallDepth,xy.X,xy.Y,s.BallDepthVelocity,int(e.phase),extrasAvant,int(s.Tick));
                            dedans |= !libre;
                        }
                        for (int o = 0; o < niveau->Obstacles.Num(); ++o) {
                            const auto& b = niveau->Obstacles[o];
                            if (j.casse(o, base != 0.) || z <= base + b.Z + 2 || z >= base + b.Z + b.Depth - 2) continue;
                            const bool intersection=FRicocheyLevelPack::ObstacleContainsBall(b, xy, j.temps(), m, .5f);
                            if(intersection&&detail&&!dans)std::printf("  solide %s, z %g / %g, XY %g %g, vit %g, phase %d, extras %d, tick %d\n",b.Id.c_str(),z,base+b.Z,xy.X,xy.Y,s.BallDepthVelocity,int(e.phase),extrasAvant,int(s.Tick));
                            dedans |= intersection;
                        }
                    }
                }
                if (dedans && !dans) { ++matiere; if (detail) std::printf("  matière : %s avance %d partie %d à %.2f s, boule à %.0f cm\n", jeutrip::nomPilote(pilote), avance, k, t, s.BallDepth); }
                dans = dedans;
                if (vol && commande.bAdvance && s.Stage == section && (s.Travel - avant) * 120 < 5) { arret += 1 / 120.; ici += 1 / 120.; }
                else {
                    if (ici > .2) for (const auto& g : j.stage().Gates) if (std::abs(g.Z - s.Travel - 620) < 40) {
                        char nom[64]; std::snprintf(nom, sizeof nom, "%s %s x%+.0f %.0fx%.0f %s", s.Stage < 3 || g.Id.starts_with("trip") ? g.Id.c_str() : "autres", g.Id.starts_with("trip") ? g.Holes[0].Shape.c_str() : "", g.Id.starts_with("trip-mur-") && !g.Id.ends_with("retour") ? g.Holes[0].X : 0.f, g.Id.starts_with("trip") ? g.Holes[0].Width : 0.f, g.Id.starts_with("trip") ? g.Holes[0].Height : 0.f, g.Holes[0].Mode.c_str());
                        auto& d = devant[nom]; ++d.fois; d.total += ici; d.pire = std::max(d.pire, ici); break;
                    }
                    ici = 0;
                }
                attente = std::max(attente, double(j.Trip.sansBoule));
                if (!bloquee && ((s.bBallStuck && s.StuckHoldTime > 8) || j.Trip.sansBoule > 20 || ici > 60)) {
                    bloquee = true; ++bloquees;
                    if (detail) std::printf("  bloquée : %s avance %d partie %d à %.1f s, sans boule %.1f s, arrêté %.1f s\n", jeutrip::nomPilote(pilote), avance, k, t, j.Trip.sansBoule, ici);
                }
            }
            casses += j.Trip.bilan.casses;
        }
        const int tours = murs + solides + gardes + retoursForces + rien;
        std::printf("%s, « avancer » %s, %d parties de %.0f s (%.0f minutes) : %d boules sur %d renvoyées (%.1f %%), %d sommets, %d parties finies, %d sections, %.0f m\n",
            jeutrip::nomPilote(pilote), avance ? "toujours gardé" : "à sa guise", parties, duree, total / 60, renvois, renvois + rates, 100. * renvois / std::max(1, renvois + rates), sommets, finies, sections, distance / 100);
        std::printf("    %d demi-tours au loin : %d sur un mur (%.0f %%), %d sur un obstacle (%.0f %%), %d sur un gardien, %d retours forcés, %d SUR RIEN ; premier rebond sur un mur : %d parties sur %d ; %u obstacles cassés\n",
            tours, murs, 100. * murs / std::max(1, tours), solides, 100. * solides / std::max(1, tours), gardes, retoursForces, rien, premiers, parties, casses);
        std::printf("    boule dans la matière %d ; parties bloquées %d ; renvois à moins de 0,3 s %d (le plus court : %.2f s) ; plus longue attente de la boule %.1f s ; arrêté devant un mur %.0f %% du temps\n",
            matiere, bloquees, serres, plusCourt, attente, 100 * arret / std::max(1., total));
        std::printf("    manquées : %.1f %% des boules renvoyées par un mur, %.1f %% par un obstacle, %.1f %% par un gardien\n",
            100. * manquees[0] / std::max(1, venues[0]), 100. * manquees[1] / std::max(1, venues[1]), 100. * manquees[2] / std::max(1, venues[2]));
        if (detail) for (const auto& [nom, d] : devant) std::printf("    attente devant %-52s %3d fois, %.1f s en moyenne, %.1f s au pire\n", nom.c_str(), d.fois, d.total / d.fois, d.pire);
        std::printf("    reprises sans service %d\n", reprises);
        code |= rien || retoursForces || reprises || matiere || bloquees || serres;
    }
    std::puts(code ? "BANC DES MURS : des fautes" : "BANC DES MURS : aucune faute");
    return code;
}
