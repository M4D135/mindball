// Essai de la règle de l'image souple et de celle des pannes, sans Metal ni jeu.
//   clang++ -std=c++20 -O2 tests/Souplesse.cpp -o souplesse && ./souplesse [-v]
#include "../Souplesse.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <random>
using namespace souplesse;
static bool bavard = false;
#define VRAI(c) do { if (!(c)) { std::printf("ÉCHEC ligne %d : %s\n", __LINE__, #c); std::exit(1); } } while (0)

// Un Mac simulé : le coût d'une image a une part fixe et une part qui suit les pixels. Deux images sont déjà
// envoyées quand la règle change de marche, comme dans la vraie fenêtre.
struct Partie {
    std::vector<Taille> m = marches({1884, 1220});
    Regle r;
    double t = 0, periode = 1. / 60;
    std::array<int, 3> enVol{};
    unsigned images = 0, tardives = 0;
    double sommeMarche = 0;
    std::vector<std::pair<double, int>> histoire;
    Partie() { r.echelle(int(m.size())); r.silence(0); }
    // cout(t, part de pixels) en ms ; retardAutre : retards qui ne viennent pas de la carte
    void jouer(double secondes, const std::function<double(double, double)>& cout, const std::function<bool(double)>& retardAutre = {}) {
        for (const double fin = t + secondes; t < fin;) {
            const int dessinee = enVol[0];
            enVol = {enVol[1], enVol[2], r.marche()};
            const double ms = cout(t, m[size_t(dessinee)].pixels() / m[0].pixels());
            const bool tard = ms > 1000 * periode || (retardAutre && retardAutre(t));
            t += std::max(periode, ms / 1000);
            ++images; tardives += tard; sommeMarche += dessinee;
            if (r.image(t, tard, dessinee)) {
                histoire.push_back({t, r.marche()});
                if (bavard) std::printf("  %6.2f s : marche %d (attente %.0f s)\n", t, r.marche(), r.attente());
            }
        }
    }
    void remettre() { images = tardives = 0; sommeMarche = 0; histoire.clear(); }
    void dire(const char* nom) const {
        std::printf("%-34s : %5u images, %4.2f %% en retard, marche moyenne %.2f, %zu changements, marche finale %d\n",
            nom, images, 100. * tardives / std::max(1u, images), sommeMarche / std::max(1u, images), histoire.size(), r.marche());
    }
};
// Part fixe 15 %, le reste suit les pixels.
static auto cout(double ms) { return [ms](double, double part) { return ms * (.15 + .85 * part); }; }

int main(int n, char** a) {
    bavard = n > 1 && !std::strcmp(a[1], "-v");
    { // Les marches : même format, pairs, 15 % de pixels au plus, du plafond au plancher.
        for (Taille haut : {Taille{1884, 1220}, Taille{2022, 1138}, Taille{1138, 2022}, Taille{1600, 1200}, Taille{1220, 1884}}) {
            const auto m = marches(haut);
            VRAI(m.size() >= 2 && m[0] == haut);
            VRAI(std::abs(m.back().pixels() - kPlancher) < .01 * kPlancher);
            for (size_t i = 0; i < m.size(); ++i) {
                VRAI(m[i].largeur % 2 == 0 && m[i].hauteur % 2 == 0);
                VRAI(std::abs(double(m[i].largeur) / double(m[i].hauteur) * double(haut.hauteur) / double(haut.largeur) - 1.) < .003);
                if (i) VRAI(m[i].pixels() >= .85 * m[i - 1].pixels() && m[i].pixels() < m[i - 1].pixels());
            }
        }
        const auto m = marches({1884, 1220});
        std::printf("marches du plein écran :");
        for (const auto& t : m) std::printf(" %lux%lu (%.2f M)", t.largeur, t.hauteur, t.pixels() / 1e6);
        std::printf("\n");
        VRAI(marches({640, 480}).size() == 1 && marches({1100, 850}).size() == 1);
    }
    { // Rien à faire : elle ne bouge pas.
        Partie p; p.jouer(60, cout(11.8)); p.dire("coût normal, 11,8 ms");
        VRAI(p.histoire.empty() && p.r.marche() == 0);
    }
    { // Surcharge constante : elle se pose sur une marche qui tient, sans osciller.
        for (double ms : {19., 24., 30.}) {
            Partie p; p.jouer(5, cout(ms));
            const int posee = p.r.marche();
            VRAI(cout(ms)(0, p.m[size_t(posee)].pixels() / p.m[0].pixels()) <= 1000. / 60);
            p.remettre(); p.jouer(300, cout(ms));
            char nom[64]; std::snprintf(nom, sizeof nom, "surcharge constante, %.0f ms", ms); p.dire(nom);
            VRAI(100. * p.tardives / p.images < 2.);
            for (const auto& [t, m] : p.histoire) VRAI(m == posee || m == posee - 1); // elle n'essaie que la marche du dessus
            VRAI(p.histoire.size() <= 2 * 9); // 4, 8, 16, 32, puis une fois par minute
            p.remettre(); p.jouer(300, cout(ms));
            VRAI(p.histoire.size() <= 2 * 6);
        }
    }
    { // Le plancher ne suffit pas : elle y reste.
        Partie p; p.jouer(10, cout(60)); VRAI(p.r.marche() == p.r.derniere());
        p.remettre(); p.jouer(60, cout(60)); p.dire("plancher insuffisant, 60 ms"); VRAI(p.histoire.empty());
    }
    { // Le coût monte d'un coup : première marche en moins d'une demi-seconde, posée en moins d'une seconde et demie.
        Partie p; p.jouer(10, cout(11)); VRAI(p.r.marche() == 0);
        p.remettre(); const double t0 = p.t; p.jouer(10, cout(26));
        VRAI(!p.histoire.empty());
        double posee = t0; for (const auto& [t, m] : p.histoire) if (t - t0 < 3.) posee = t;
        std::printf("coût qui monte d'un coup (26 ms)   : première marche après %.2f s, dernière après %.2f s\n", p.histoire.front().first - t0, posee - t0);
        VRAI(p.histoire.front().first - t0 < .5 && posee - t0 < 1.5);
        // Il redescend : retour au plafond, et l'attente revient à quatre secondes.
        p.remettre(); const double t1 = p.t; p.jouer(90, cout(9));
        std::printf("coût qui redescend                 : plafond retrouvé après %.1f s\n", p.histoire.back().first - t1);
        VRAI(p.r.marche() == 0 && p.histoire.back().first - t1 < 75. && p.r.attente() == kAttente);
    }
    { // Retards isolés, un par seconde : aucune réaction.
        Partie p; double prochain = 2;
        p.jouer(120, cout(11), [&](double t) { if (t < prochain) return false; prochain += 1.; return true; });
        p.dire("un retard isolé par seconde"); VRAI(p.histoire.empty());
    }
    { // Quatre retards serrés suffisent, trois non.
        for (int serres : {3, 4}) {
            Partie p; int reste = 0; bool fait = false;
            p.jouer(3, cout(11), [&](double t) { if (!fait && t > 2) { fait = true; reste = serres; } return reste-- > 0; });
            VRAI(p.histoire.size() == size_t(serres == 4) && p.r.marche() == (serres == 4));
            p.jouer(6, cout(11)); VRAI(p.r.marche() == 0); // quatre secondes calmes
        }
    }
    { // De rares retards que les pixels ne changent pas (un autre programme prend la carte par moments) : l'image reste
      // presque tout le temps où elle doit être. Si la carte est en plus débordée, elle se tient à la bonne marche.
        for (double ms : {11., 24.}) for (double part : {.015, .04, .07}) {
            std::mt19937 g(7); std::uniform_real_distribution<double> d(0, 1);
            Partie p; p.jouer(5, cout(ms)); const int bonne = p.r.marche(); p.remettre();
            p.jouer(600, cout(ms), [&](double) { return d(g) < part; });
            char nom[64]; std::snprintf(nom, sizeof nom, "%.0f ms et %.1f %% d'ailleurs", ms, 100 * part); p.dire(nom);
            VRAI(std::abs(p.sommeMarche / p.images - bonne) < (ms > 20 || part > .05 ? 1.5 : .7));
        }
    }
    { // De rares retards que les pixels font reculer : elle descend et y gagne.
        for (double haut : {.03, .06, .12}) {
            std::mt19937 g(5); std::uniform_real_distribution<double> d(0, 1);
            Partie p; int dessinee = 0;
            p.jouer(600, [&](double, double part) { dessinee = int(part * 1000); return 9.; },
                [&](double) { const double part = (dessinee / 1000. - .39) / .61; return d(g) < .006 + (haut - .006) * part * part; });
            char nom[64]; std::snprintf(nom, sizeof nom, "%.0f %% de retards au plafond", 100 * haut); p.dire(nom);
            VRAI(100. * p.tardives / p.images < 2.4 && p.sommeMarche / p.images > .8);
        }
    }
    { // Pendant la trêve, une vraie surcharge est vue quand même en moins d'une demi-seconde.
        std::mt19937 g(3); std::uniform_real_distribution<double> d(0, 1);
        Partie p; double t = 0;
        while (!p.r.treve(p.t)) { p.jouer(1, cout(11), [&](double) { return d(g) < .05; }); VRAI((t += 1) < 60); }
        p.remettre(); const double t0 = p.t; p.jouer(5, cout(26));
        VRAI(!p.histoire.empty() && p.histoire.front().first - t0 < .5 && p.r.marche() >= 4);
    }
    { // Remontée ratée : l'attente double, une minute au plus, puis revient à quatre secondes.
        Partie p; p.jouer(4, cout(24)); double avant = p.r.attente(), essai = -1; int doubles = 0;
        for (int i = 0; i < 400; ++i) {
            p.jouer(.5, cout(24));
            if (p.r.attente() != avant) { VRAI(p.r.attente() == std::min(kAttenteMax, 2 * avant)); avant = p.r.attente(); ++doubles; essai = p.t; }
        }
        VRAI(doubles == 4 && avant == kAttenteMax && essai > 0);
        p.jouer(120, cout(9)); VRAI(p.r.marche() == 0 && p.r.attente() == kAttente);
    }
    { // Le début d'une partie, d'une reprise : une seconde sans rien juger.
        Partie p; p.jouer(.9, cout(40)); VRAI(p.histoire.empty());
        p.jouer(1., cout(40)); VRAI(!p.histoire.empty());
        const int m = p.r.marche(); p.r.silence(p.t); p.remettre(); p.jouer(.9, cout(40)); VRAI(p.histoire.empty() && p.r.marche() == m);
    }
    { // Une image dessinée avant le changement de marche ne compte pas.
        Regle r; r.echelle(7);
        for (int i = 0; i < 3; ++i) VRAI(!r.image(2. + .02 * i, true, 0));
        VRAI(r.image(2.06, true, 0) && r.marche() == 1);
        for (int i = 0; i < 9; ++i) VRAI(!r.image(2.1 + .02 * i, true, 0));
        VRAI(r.marche() == 1);
        for (int i = 0; i < 3; ++i) VRAI(!r.image(2.4 + .02 * i, true, 1));
        VRAI(r.image(2.46, true, 1) && r.marche() == 2);
        r.echelle(2); VRAI(r.marche() == 1); r.echelle(1); VRAI(r.marche() == 0 && !r.image(3, true, 0) && !r.image(3.1, true, 0));
    }
    { // Coût qui respire autour de la limite : peu de changements, peu de retards.
        std::mt19937 g(11); std::normal_distribution<double> bruit(0, .6);
        Partie p; p.jouer(5, cout(20)); p.remettre();
        p.jouer(300, [&](double t, double part) { return 20 * (1 + .12 * std::sin(t * .7)) * (.15 + .85 * part) + bruit(g); });
        p.dire("coût qui respire, 20 ms ± 12 %"); VRAI(100. * p.tardives / p.images < 2. && p.histoire.size() < 60);
    }
    { // Les pannes.
        Pannes p; double t = 0;
        for (int i = 0; i < 1000; ++i) { t += 1. / 60; p.image(t, i % 7 != 0); VRAI(!p.abandon()); }   // isolées : jamais
        VRAI(p.total() == 143);
        for (int i = 0; i < 170; ++i) { t += 1. / 60; p.image(t, false); VRAI(!p.abandon()); }          // 2,8 s d'affilée
        p.image(t += 1. / 60, true); VRAI(p.suite() == 0);
        const double t0 = t; while (!p.abandon()) p.image(t += 1. / 60, false);
        VRAI(t - t0 > 2.99 && t - t0 < 3.1);
        Pannes q; q.image(0, false); q.image(100, false); VRAI(!q.abandon());                            // fenêtre cachée entre deux erreurs
        q.image(102, false); VRAI(!q.abandon()); q.image(104, false); VRAI(q.abandon());                 // carte figée : quatre images perdues
    }
    std::puts("Souplesse : tout passe");
}
