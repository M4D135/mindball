// Depuis la racine, dans bash :
//   . source/ferro/essai/trip/outils/env.sh
//   construire && banc banc-matiere
// Aucune injection de collision. Les trois pilotes renvoient la vraie boule.
#include "Partie.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

int main() {
    using namespace jeutrip;
    int parties = 0, frappes = 0;
    for (auto pilote : {Pilote::Parfait, Pilote::DebutantSouris, Pilote::HabitueSouris})
    for (bool avance : {false, true})
    for (auto scenario : {RobotPrisme, RobotDub}) {
        ++parties;
        piloteChoisi() = pilote;
        Partie jeu{ERicocheyBareme::Ferro};
        jeu.demarrerTrip();
        jeu.fenetre(1710, 1107);
        auto& e = trip::courant();
        trip::recommencer(e);
        const auto& t = jeu.jeuTrip();
        const auto& g = t.grappe;
        std::array<float, 3> tailles{};
        int pousse = 0, casse = 0, pas = 0;
        const auto faute = [&](const char* detail) {
            std::fprintf(stderr, "Matière, %s, avance %d, scénario %d, %.3f s : %s\n",
                         nomPilote(pilote), int(avance), int(scenario), pas / 120., detail);
            return 1;
        };
        if (g.secteur >= 0) return faute("grappe présente au départ");
        for (pas = 1; pas <= 85 * 120 && !jeu.perdu(); ++pas) {
            const unsigned cassesAvant = t.bilan.casses;
            const int gainsAvant = t.aventure.bonus.gagnes;
            auto in = jeu.piloteTrip(scenario);
            if (avance) in.bAdvance = true;
            jeu.pas(in);
            if (g.secteur < 0) continue;
            if (!pousse) {
                const auto& ev = jeu.evenements();
                if (e.voyages || e.phase != trip::Phase::Montee ||
                    std::none_of(ev.begin(), ev.end(), [](const auto& v) {
                        return v.Type == ERicocheySimEvent::PaddleCatch && v.bVraiRenvoi;
                    })) return faute("pousse sans vrai renvoi du premier trip");
                pousse = pas;
            }
            // La salle escamote les trois blocs ensemble, comme l'envol.
            // La croissance complète est vérifiée ci-dessous dans les deux cas.
            if (jeu.etat().Stage != g.secteur || e.phase == trip::Phase::Envol || t.ouvrir) break;
            const auto& obs = jeu.stage().Obstacles;
            if (g.debut < 0 || g.debut + 3 != obs.Num()) return faute("grappe incomplète");
            for (int i = 0; i < 3; ++i) {
                const auto& b = obs[g.debut + i];
                if (b.Id != "trip-semis" || !b.bBreakable || b.HitPoints != 1)
                    return faute("bloc non cassable");
                if (!(b.Width >= tailles[i] && b.Width == b.Height && b.Height == b.Depth))
                    return faute("croissance incohérente");
                if (std::abs(b.X) - b.Width / 2 < 100.f) return faute("passage central encombré");
                tailles[i] = b.Width;
            }
            for (const auto& c : jeu.contactsVisuels()) {
                if (c.genre != ContactVisuel::Casse || c.origine.secteur != g.secteur ||
                    c.origine.indice < g.debut) continue;
                if (casse) return faute("nouvel impact sur une grappe déjà brisée");
                if (!jeu.casse(g.debut) || !jeu.casse(g.debut + 1) || !jeu.casse(g.debut + 2))
                    return faute("voisin encore solide après la casse");
                if (t.bilan.casses != cassesAvant + 3 || t.aventure.bonus.gagnes < gainsAvant + 3)
                    return faute("éclats ou gains manquants");
                casse = pas;
                ++frappes;
            }
        }
        if (!pousse || *std::min_element(tailles.begin(), tailles.end()) < 100.f)
            return faute("pousse absente ou inachevée");
    }
    std::printf("Matière : %d pousses sur %d parties, %d casses groupées, %d passages sans impact.\n",
                parties, parties, frappes, parties - frappes);
    // Le banc doit exercer les deux issues sans figer la trajectoire des pilotes.
    return frappes == 0 || frappes == parties;
}
