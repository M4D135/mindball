// Essai du journal de séance (Journal.hpp), sans jeu ni écran :
//   xcrun clang++ -std=c++20 -O2 tests/Journal.cpp -o journal && ./journal <dossier jetable> [un journal à montrer]
#include "../Journal.hpp"
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <unistd.h>
using namespace journal;
static int echecs = 0;
static void dit(const char* quoi, bool ok) { std::printf("%s : %s\n", quoi, ok ? "oui" : "NON"); echecs += !ok; }
static size_t compte(const std::string& s, const std::string& m) { size_t n = 0; for (size_t i = 0; (i = s.find(m, i)) != std::string::npos; i += m.size()) ++n; return n; }
static bool a(const std::string& s, const std::string& m) { return s.find(m) != std::string::npos; }
static std::string lire(const std::filesystem::path& p) { std::ifstream f(p); std::stringstream s; s << f.rdbuf(); return s.str(); }

int main(int n, char** v) {
    if (n < 2) return 2;
    const std::filesystem::path d = std::filesystem::path(v[1]) / "journal-essai";
    std::filesystem::remove_all(d);
    { // une petite séance, comptée à la main
        Seance s(100.);
        s.situation(101., Ecran::Jeu, {}); s.partie(101., 1, {}, false);
        s.reglages(101., false, false, 0, 0, 1710, 1107, true);
        double t = 101.; const double p = 1. / 60;
        for (int i = 0; i < 600; ++i) { const double e = i == 100 ? 2 * p : i == 200 ? 3 * p : i == 300 ? .4 : p; t += e; s.image(t, i ? e : 0, .006, true, e > 1.5 * p, i == 100); s.processeur(.0005); }
        s.objet(t, 1, 1.f); trip::Etat e; e.genre = trip::Genre::Prisme; e.phase = trip::Phase::Montee; e.niveau = 1; s.pas(t, e);
        s.renvoi(t, 1, 1.5f); e.niveau = 1.5f; s.pas(t, e);
        s.rate(t, 1, 1.f); e.niveau = 1; s.pas(t, e);
        s.situation(111., Ecran::Pause, Cause::PremierPlan); s.situation(114., Ecran::Jeu, Cause::Touche);
        s.reglages(115., true, true, 0, 0, 1710, 1107, true); s.avancer(116.);
        s.reglages(116., true, false, 2, 1, 1280, 720, false);
        s.perdues(116., 1); s.perdues(117., 3); s.perdues(125., 4);
        s.avancer(126.); s.dateFin = "24/12/2026 04:00:00";
        const auto x = s.texte();
        dit("images : une première, une coupure, deux retards dont un parti tard", a(x, "images présentées : 600, dont 598 pendant le jeu") && a(x, "images en retard : 2 (0,33 %") && a(x, "dont parties tard 1") && a(x, "coupures de plus d'un quart de seconde pendant le jeu, hors du compte des retards : 1"));
        dit("intervalles rangés : 33,3 ms avec les 33,5, 50 ms à 50", a(x, "jusqu'à 17 ms 596 ; 20 ms 0 ; 25 ms 0 ; 33,5 ms 1 ; 50 ms 1 ; au-delà 0"));
        dit("durées : 26 s, dont 22 jouées, 3 en pause, 1 de lancement", a(x, "durée totale : 26,0 s") && a(x, "durée jouée : 22,0 s") && a(x, "durée en pause : 3,0 s") && a(x, "durée du lancement : 1,0 s"));
        dit("temps par marche et en pleine définition", a(x, "marche 0 11,0 s ; marche 2 10,0 s ; pleine définition 1,0 s"));
        dit("par trip", a(x, "Prisme : objets pris 1, plus haut niveau 1,5, envols 0, renvois 1, ratés 1"));
        dit("évènements en clair", a(x, "objet pris : Prisme, niveau 0,0 -> 1,0") && a(x, "raté en Prisme, niveau 1,5 -> 1,0") && a(x, "11,0 s : pause : premier plan perdu") && a(x, "14,0 s : reprise : touche") && a(x, "Confort allumé") && a(x, "pleine définition (N)") && a(x, "changement de marche : 0 -> 2") && a(x, "fenêtre : 1280 x 720 points"));
        dit("une rafale d'erreurs fait une ligne, la suivante une autre", a(x, "16,0 s : erreurs de la carte : 3 images perdues jusqu'à 17,0 s") && a(x, "25,0 s : erreur de la carte : une image perdue"));
        dit("séance en cours : pas de ligne de fin", !a(x, "\nfin de la séance :"));
        s.fermee = "fenêtre fermée"; const auto y = s.texte();
        dit("séance finie : la dernière ligne le dit", y.ends_with("\nfin de la séance : fenêtre fermée, 24/12/2026 04:00:00\n"));
        dit("aucune ligne sans « clé : valeur »", [&] { std::istringstream f(y); std::string l; std::getline(f, l); while (std::getline(f, l)) if (!l.empty() && l[0] != '[' && !a(l, " : ")) { std::cout << l << "\n"; return false; } return true; }());
        if (n > 2) std::cout << y;
    }
    { // la première boule après chaque prise, au temps du jeu
        Seance s(0); auto& c = s.chemin;
        c.boule(1., false); c.objetPris(2.); c.boule(5., true); c.boule(6., false); // trois secondes plus tard, puis une boule ordinaire
        c.objetPris(10.); c.objetPris(11.); c.boule(12., false);                    // deux prises de suite : une seule boule
        c.objetPris(20.); c.boule(3., false); c.boule(4., false);                   // on a recommencé : rien n'est attendu
        c.mouvement = 42; c.obstacles = 3;
        const auto x = s.texte();
        dit("première boule après une prise : une renvoyée, une ratée, deux secondes en moyenne", a(x, "première boule après une prise : renvoyée 1, ratée 1, arrivée 2,0 s après en moyenne"));
        dit("temps en mouvement, obstacles", a(x, "temps en mouvement : 42 s") && a(x, "obstacle 3") && !a(x, "avancer"));
        dit("sans prise, pas de moyenne", a(Seance(0).texte(), "première boule après une prise : renvoyée 0, ratée 0\n"));
    }
    { // une très longue séance : huit heures, un évènement par seconde, et une nuit en pause
        Seance s(0); s.situation(0, Ecran::Jeu, {}); double t = 0;
        for (int i = 0; i < 2880; ++i) { for (int k = 0; k < 10; ++k) s.rate(t + k, 2, 1.f); t += 10; s.ligne(t, 0); }
        auto x = s.texte();
        dit("huit heures : jamais plus de 256 Ko", x.size() <= kTailleMax && x.size() > 200 * 1024);
        dit("les plus anciens sont comptés, le bilan garde tout", a(x, "évènements plus anciens, non détaillés : ") && a(x, "ratés : 28800") && a(x, "28799,0 s : raté en Dub"));
        size_t oublies = 0; if (const auto i = x.find("non détaillés : "); i != std::string::npos) oublies = size_t(std::atol(x.c_str() + i + 17));
        dit("détaillés et comptés font le total", oublies + compte(x, "raté en Dub") == 28800);
        s.situation(t, Ecran::Pause, Cause::Touche);
        for (int i = 0; i < 3000; ++i) { t += 10; s.ligne(t, 0); }
        dit("une nuit en pause ne prend que quelques lignes", compte(s.texte(), " : pause ; ") < 10 && a(s.texte(), "cette ligne couvre 299"));
        const auto debut = std::clock(); for (int i = 0; i < 20; ++i) x = s.texte();
        std::printf("mise en forme d'un fichier plein : %.1f ms\n", 1000. * double(std::clock() - debut) / CLOCKS_PER_SEC / 20);
        dit("un fichier plein, fini, tient encore", (s.fermee = "touche", s.texte().size() <= kTailleMax));
    }
    { // la nouvelle règle : pose en plein vol, anneaux, vols, paliers
        Seance s(0); s.situation(0, Ecran::Jeu, {}); s.partie(0, 1, {}, false);
        auto pas = [&](double t, trip::Genre g, trip::Phase ph, float niveau, float palier, trip::Genre avant = trip::Genre::Aucun) {
            trip::Etat e; e.genre = g; e.phase = ph; e.niveau = niveau; e.palier = palier; e.avant = avant; s.pas(t, e);
        };
        s.objet(0, 1, 1.f); pas(1, trip::Genre::Aucun, trip::Phase::Sobre, 0, 0); pas(4, trip::Genre::Aucun, trip::Phase::Sobre, 0, 0);
        pas(5, trip::Genre::Prisme, trip::Phase::Montee, 1, 1); pas(15, trip::Genre::Prisme, trip::Phase::Montee, 2, 2);
        pas(35, trip::Genre::Prisme, trip::Phase::Montee, 3, 3); pas(40, trip::Genre::Prisme, trip::Phase::Envol, 5, 3);
        pas(45, trip::Genre::Dub, trip::Phase::Montee, 2, 2, trip::Genre::Prisme);
        s.anneau(46, 2, 2.f, false); s.anneau(47, 2, 2.f, false); s.anneau(48, 2, 2.f, false); s.anneau(49, 2, 2.f, true);
        s.anneauManque(50, 2, 2.f); s.anneauManque(51, 2, 2.f);
        pas(70, trip::Genre::Dub, trip::Phase::Envol, 5, 2);
        s.chemin.metres = 123.4;
        const auto x = s.texte();
        dit("prise en plein vol : il quitte Prisme et se pose dans Dub, niveau 2", a(x, "pris en plein vol : il quitte Prisme et se pose dans Dub, niveau 2,0"));
        dit("une ligne par guirlande complète, pas une par anneau", compte(x, "guirlande d'anneaux complète") == 1 && a(x, "guirlande d'anneaux complète : 4 pris en Dub, niveau 2,0"));
        dit("anneaux comptés, poussées et part", a(x, "anneaux : 4 pris, 2 manqués, 4 poussées") && a(x, "anneaux pris sur anneaux venus : 4 sur 6 (66,7 %)"));
        dit("vols et écart entre deux vols", a(x, "vols : 2, écarts entre deux vols : 30,0 s"));
        dit("changements de niveau et écart médian", a(x, "changement de niveau : Prisme, niveau 1,0 -> 2,0") && a(x, "changements de niveau : 3, écart médian 15,0 s"));
        dit("mètres et secondes sans trip après le premier", a(x, "mètres parcourus : 123,4 m") && a(x, "secondes sans trip après le premier : 3,0 s"));
    }
    { // l'allure d'une période de dix secondes, en m/s
        Seance s(0); s.situation(0, Ecran::Jeu, {}); s.partie(0, 1, {}, false);
        s.allure(400); s.allure(800); s.ligne(10., 0);
        dit("allure moyenne et pointe d'une période", a(s.texte(), "allure moyenne 6,0 m/s, pointe 8,0 m/s"));
    }
    { // le disque
        dit("le dossier est créé, le fichier écrit", ecrire(d, "seance-20261224-100000.txt", "un") && lire(d / "seance-20261224-100000.txt") == "un");
        dit("réécrit en entier, rien de provisoire ne reste", ecrire(d, "seance-20261224-100000.txt", "deux") && lire(d / "seance-20261224-100000.txt") == "deux" && !std::filesystem::exists(d / ".seance-20261224-100000.txt.tmp"));
        for (int i = 0; i < 60; ++i) ecrire(d, fr("seance-202611%02d-120000.txt", i % 30 + 1).replace(16, 2, i < 30 ? "12" : "13"), "x");
        std::ofstream(d / "notes.txt") << "à garder"; std::ofstream(d / "seance-20200101-000000.txt.bak") << "à garder";
        std::ofstream(d / ".seance-20261101-120000.txt.tmp") << "reste"; std::ofstream(d / ".seance-20261224-100000.txt.tmp") << "le mien";
        ranger(d, "seance-20261224-100000.txt");
        std::vector<std::string> noms; for (const auto& f : std::filesystem::directory_iterator(d)) if (estSeance(f.path().filename().string())) noms.push_back(f.path().filename().string());
        std::sort(noms.begin(), noms.end());
        dit("soixante et une séances : les cinquante plus récentes restent", noms.size() == 50 && noms.back() == "seance-20261224-100000.txt" && noms.front() == "seance-20261106-130000.txt");
        dit("rien d'autre n'est effacé, sauf les restes provisoires d'une autre séance", std::filesystem::exists(d / "notes.txt") && std::filesystem::exists(d / "seance-20200101-000000.txt.bak") &&
            !std::filesystem::exists(d / ".seance-20261101-120000.txt.tmp") && std::filesystem::exists(d / ".seance-20261224-100000.txt.tmp"));
        std::filesystem::permissions(d, std::filesystem::perms::owner_read | std::filesystem::perms::owner_exec);
        dit("dossier interdit : refus sans bruit, l'ancien fichier reste", !ecrire(d, "seance-20261224-100000.txt", "trois") && lire(d / "seance-20261224-100000.txt") == "deux");
        std::filesystem::permissions(d, std::filesystem::perms::owner_all);
    }
    std::filesystem::remove_all(d);
    std::printf(echecs ? "ÉCHEC : %d\n" : "Journal : tout passe\n", echecs);
    return echecs ? 1 : 0;
}
