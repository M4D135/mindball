// Le son des trips, sans haut-parleur : des séquences écrites sont jouées par
// la vraie règle (Trip.hpp) et le vrai mixeur du jeu (Son.cpp), enregistrées
// en WAV, puis les fichiers sont relus et mesurés mesure par mesure.
// Usage : son-trip <dossier>            (voir essai/trip/son/essayer.sh)
#include "Son.hpp"
#include "essai/trip/SonTrip.hpp"
#include "essai/trip/Trip.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace {
constexpr int kFe = son::detail::frequence, kPas = 120, kBloc = kFe / kPas;
constexpr int kMesure = 82286; // 4 temps à 140, à 48 kHz : la longueur des mesures du séquenceur
constexpr double kPi = 3.14159265358979323846;

struct Action {
    enum Quoi { Prendre, Renvoi, Rate, Ouverture, Passage, Fond, Recommencer, Avancer, Anneau, Allure, Variante } quoi;
    double t;
    trip::Genre genre = trip::Genre::Aucun;
    float x = 0, y = 0;
};
struct Sequence {
    std::string nom, titre;
    double duree;
    std::vector<Action> actions;
    bool confort = false;
};
struct Instant { int genre = 0, phase = 0; float niveau = 0, penombre = 0, basses = 0; };
struct Geste { double t; int quoi; float niveau; int genre; float x = 0; int rang = 0; };
struct PassageTrip { double t; int de, vers; };
struct Rendu {
    std::vector<float> pcm; std::vector<Instant> etats; std::vector<std::string> journal;
    std::vector<Geste> gestes; std::vector<PassageTrip> passages;
    double cout[4]{}; size_t blocs[4]{}; // temps passé dans le mixeur : jeu, Prisme, Dub, Enfer
    double pire = 0;                     // le bloc le plus lent
};
enum Muet : unsigned { SansCoups = 1, SansRates = 2, SansAstral = 4, SansAnneaux = 8 };

// Avance la vraie règle (pas + renvois) sans rendre de son :
// 0 = remplir l'élan et la montée douce (sans onde) ; 1 = prêt pour que le renvoi suivant lance l'onde.
std::pair<int, double> avancerRegle(trip::Etat& e, int mode) {
    constexpr float dt = 1.f / kPas;
    int renvois = 0; double simule = 0.;
    if (e.phase != trip::Phase::Montee) return {0, 0.};
    for (int i = 0; i < 60 * kPas; ++i) {
        if (mode == 0) {
            if (e.elan >= .999f && e.monte >= trip::kMonte - .002f && e.depuisPas >= trip::kRepos + .02f) break;
            if (e.elan < .999f && e.depuisPas >= trip::kRepos + .02f && e.palierDepuis < trip::dureeVoulue(e) - .2f) {
                trip::renvoi(e, 0, 0, 0); ++renvois;
            }
        } else {
            const float besoin = 1.f - 1.f / trip::renvoisVoulus(e) - .002f;
            if (e.elan >= besoin && e.palierDepuis >= trip::dureeVoulue(e) && e.depuisPas >= trip::kRepos + .02f) break;
            if (e.elan < besoin && e.depuisPas >= trip::kRepos + .02f) {
                trip::renvoi(e, 0, 0, 0); ++renvois;
            }
        }
        trip::pas(e, dt); simule += dt;
    }
    return {renvois, simule};
}

const char* nomPhase(int p) {
    static const char* noms[] = {"sobre", "montée", "envol", "retour", "pénombre", "fin"};
    return noms[std::clamp(p, 0, 5)];
}
const char* nomGenre(int g) { return g == 1 ? "Prisme" : g == 2 ? "Dub" : g == 3 ? "Enfer" : "jeu"; }

// muet : la règle joue pareil, mais le son ne reçoit pas les coups (ou les ratés).
// La différence entre deux rendus isole alors exactement ces sons-là.
Rendu rendre(const Sequence& s, unsigned muet = 0) {
    using namespace std::chrono_literals;
    Rendu r;
    auto& e = trip::courant();
    trip::recommencer(e);
    son::volumes(1.f, 1.f); // le pire cas pour la saturation : musique à fond
    son::ambiance(true, false, 5);
    son::infini(0); // la musique de base du jeu des trips : celle de l'Infini, atelier 0
    son::detail::demarrer();
    son::tripConfort(s.confort);
    const int pas = int(s.duree * kPas);
    r.pcm.resize(size_t(pas) * 2 * kBloc);
    r.etats.resize(size_t(pas));
    size_t prochaine = 0;
    float cibleAllure = 0.f, allure = 0.f;
    char ligne[200];
    for (int i = 0; i < pas; ++i) {
        const double t = double(i) / kPas;
        while (prochaine < s.actions.size() && s.actions[prochaine].t <= t) {
            const auto& a = s.actions[prochaine++];
            const double mesure = t * kFe / kMesure;
            if (a.quoi == Action::Prendre) {
                const int genreAvant = int(e.genre);
                const bool enVol = e.phase == trip::Phase::Envol;
                const bool pris = trip::prendre(e, a.genre, 0, 0, 0);
                if (pris) {
                    son::tripObjet(int(a.genre));
                    if (enVol && genreAvant != 0) r.passages.push_back({t, genreAvant, int(a.genre)});
                }
                std::snprintf(ligne, sizeof ligne, "%7.2f s  mesure %6.2f  objet %s %s (niveau %.1f, %s)", t, mesure, nomGenre(int(a.genre)), pris ? "pris" : "refusé", e.niveau, nomPhase(int(e.phase)));
            } else if (a.quoi == Action::Avancer) {
                const auto [nb, sim] = avancerRegle(e, int(a.x));
                std::snprintf(ligne, sizeof ligne, "%7.2f s  mesure %6.2f  règle avancée (%d renvois, %.1f s) -> niveau %.2f (élan %.2f)", t, mesure, nb, sim, e.niveau, e.elan);
            } else if (a.quoi == Action::Renvoi) {
                const bool change = trip::renvoi(e, 0, 0, 0);
                if (!(muet & SansCoups)) son::tripCoup(int(e.genre), e.niveau, a.x, a.y, change);
                r.gestes.push_back({t, Action::Renvoi, e.niveau, int(e.genre)});
                std::snprintf(ligne, sizeof ligne, "%7.2f s  mesure %6.2f  renvoi x %+.1f -> niveau %.2f (%s)%s", t, mesure, a.x, e.niveau, nomPhase(int(e.phase)), change ? "" : ", sans onde");
            } else if (a.quoi == Action::Anneau) {
                const int rang = std::clamp(int(std::lround(a.y)), 1, 4);
                if (!(muet & SansAnneaux)) son::tripAnneau(int(e.genre), e.niveau, a.x, rang);
                r.gestes.push_back({t, Action::Anneau, e.niveau, int(e.genre), a.x, rang});
                std::snprintf(ligne, sizeof ligne, "%7.2f s  mesure %6.2f  anneau rang %d (%s, x %+.1f)", t, mesure, rang, nomGenre(int(e.genre)), a.x);
            } else if (a.quoi == Action::Allure) {
                cibleAllure = std::clamp(a.x, 0.f, 1.f);
                std::snprintf(ligne, sizeof ligne, "%7.2f s  mesure %6.2f  allure cible %.2f", t, mesure, cibleAllure);
            } else if (a.quoi == Action::Ouverture) {
                son::tripOuverture(a.x);
                std::snprintf(ligne, sizeof ligne, "%7.2f s  mesure %6.2f  %s", t, mesure, a.x > 0.f ? "ouverture : sortie du corps" : "ouverture passée d'un clic");
            } else if (a.quoi == Action::Passage) {
                son::tripPassage(a.x, a.y > 0.f);
                std::snprintf(ligne, sizeof ligne, "%7.2f s  mesure %6.2f  %s franchit une ouverture", t, mesure, a.y > 0.f ? "le joueur" : "la boule");
            } else if (a.quoi == Action::Fond) {
                son::tripFond(int(e.genre), a.x, a.y);
                std::snprintf(ligne, sizeof ligne, "%7.2f s  mesure %6.2f  la boule touche le fond", t, mesure);
            } else if (a.quoi == Action::Variante) {
                e.variante = std::clamp(int(a.x), 0, 3);
                std::snprintf(ligne, sizeof ligne, "%7.2f s  mesure %6.2f  lieu Dub -> %d", t, mesure, e.variante);
            } else if (a.quoi == Action::Recommencer) {
                trip::recommencer(e); cibleAllure = 0.f;
                std::snprintf(ligne, sizeof ligne, "%7.2f s  mesure %6.2f  on recommence", t, mesure);
            } else {
                trip::rate(e, 0, 0, 0);
                // Annoncé deux fois, comme le feront le jeu et la simulation : un seul coup doit sonner.
                if (!(muet & SansRates)) { son::tripRate(int(e.genre), e.niveau); son::tripRate(int(e.genre), e.niveau); }
                r.gestes.push_back({t, Action::Rate, e.niveau, int(e.genre)});
                std::snprintf(ligne, sizeof ligne, "%7.2f s  mesure %6.2f  raté -> niveau %.2f (%s)", t, mesure, e.niveau, nomPhase(int(e.phase)));
            }
            r.journal.push_back(ligne);
        }
        const auto avant = e.phase;
        trip::pas(e, 1.f / kPas);
        if (e.phase != avant) {
            std::snprintf(ligne, sizeof ligne, "%7.2f s  mesure %6.2f  %s -> %s", t, t * kFe / kMesure, nomPhase(int(avant)), nomPhase(int(e.phase)));
            r.journal.push_back(ligne);
        }
        allure += std::clamp(cibleAllure - allure, -1.f / (1.4f * kPas), 1.f / (.35f * kPas));
        if (!(muet & SansAstral)) son::tripEtat(int(e.genre), e.niveau, e.phase == trip::Phase::Envol, e.penombre);
        son::tripAllure((muet & SansAnneaux) ? 0.f : allure);
        son::tripChose(trip::chose(e), std::fmod(t, 2.14) > 1.07); // la boule va et vient
        const auto limite = std::chrono::steady_clock::now() + 20s;
        while (!son::detail::tripMusiquePrete(kBloc)) {
            if (std::chrono::steady_clock::now() > limite) { std::fprintf(stderr, "synthèse bloquée\n"); std::exit(1); }
            std::this_thread::sleep_for(200us);
        }
        const auto t0 = std::chrono::steady_clock::now();
        const auto marque = son::detail::melanger(r.pcm.data() + size_t(i) * 2 * kBloc, kBloc);
        const int classe = e.phase == trip::Phase::Montee || e.phase == trip::Phase::Envol ? int(e.genre) : 0;
        const double pris = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        r.cout[classe] += pris; ++r.blocs[classe]; r.pire = std::max(r.pire, pris);
        if (!(marque & (uint64_t(1) << 32))) { std::fprintf(stderr, "bloc sans musique\n"); std::exit(1); }
        son::detail::publierPhaseJouee(marque);
        r.etats[size_t(i)] = {int(e.genre), int(e.phase), e.niveau, e.penombre, son::phaseMusicale().basses};
    }
    son::detail::arreter();
    son::detail::publierPhaseJouee(0);
    return r;
}

bool ecrireWav(const std::string& chemin, const std::vector<float>& pcm) {
    std::vector<int16_t> s(pcm.size());
    for (size_t i = 0; i < pcm.size(); ++i) s[i] = int16_t(std::lround(std::clamp(pcm[i], -1.f, 1.f) * 32767.f));
    auto* f = std::fopen(chemin.c_str(), "wb");
    if (!f) return false;
    const uint32_t octets = uint32_t(s.size() * 2);
    const uint32_t tete[] = {0x46464952u, octets + 36, 0x45564157u, 0x20746d66u, 16, 0x00020001u, uint32_t(kFe), uint32_t(kFe) * 4, 0x00100004u, 0x61746164u, octets};
    std::fwrite(tete, 1, sizeof tete, f);
    std::fwrite(s.data(), 2, s.size(), f);
    return std::fclose(f) == 0;
}
bool lireWav(const std::string& chemin, std::vector<int16_t>& s) {
    auto* f = std::fopen(chemin.c_str(), "rb");
    if (!f) return false;
    uint32_t tete[11];
    if (std::fread(tete, 1, sizeof tete, f) != sizeof tete || tete[0] != 0x46464952u || tete[5] != 0x00020001u || tete[6] != uint32_t(kFe)) { std::fclose(f); return false; }
    s.resize(tete[10] / 2);
    const bool ok = std::fread(s.data(), 2, s.size(), f) == s.size();
    std::fclose(f);
    return ok;
}

void fft(std::vector<std::complex<double>>& a) {
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        const std::complex<double> w = std::polar(1., -2. * kPi / double(len));
        for (size_t i = 0; i < n; i += len) {
            std::complex<double> x = 1.;
            for (size_t k = 0; k < len / 2; ++k, x *= w) {
                const auto u = a[i + k], v = a[i + k + len / 2] * x;
                a[i + k] = u + v; a[i + k + len / 2] = u - v;
            }
        }
    }
}

double dB(double puissance) { return 10. * std::log10(puissance + 1e-12); }

// Image du son : le temps de gauche à droite, les fréquences de 30 Hz (en bas)
// à 16 kHz (en haut), échelle logarithmique ; du noir (-88 dB) au blanc (-18 dB).
// En haut, un trait long par mesure et un trait court par temps du jeu.
// À gauche, trois repères : 100 Hz, 1 kHz, 10 kHz. Fichier BMP.
bool image(const std::string& chemin, const std::vector<int16_t>& s, double debut, double fin, int largeur = 1500, int hauteur = 420) {
    constexpr size_t N = 4096;
    const size_t trames = s.size() / 2;
    const double d0 = debut * kFe, pasX = (std::min(fin * kFe, double(trames)) - d0) / largeur;
    std::vector<uint8_t> px(size_t(largeur) * size_t(hauteur) * 3, 0);
    std::vector<std::complex<double>> z(N);
    std::vector<double> col(N / 2);
    const auto point = [&](int x, int y, int r, int g, int b) {
        if (x < 0 || x >= largeur || y < 0 || y >= hauteur) return;
        auto* p = &px[(size_t(hauteur - 1 - y) * size_t(largeur) + size_t(x)) * 3]; // BMP : de bas en haut, bleu d'abord
        p[0] = uint8_t(b); p[1] = uint8_t(g); p[2] = uint8_t(r);
    };
    const auto ligne = [&](double hz) { return int((1. - std::log(hz / 30.) / std::log(16000. / 30.)) * (hauteur - 1)); };
    for (int x = 0; x < largeur; ++x) {
        const long centre = long(d0 + (x + .5) * pasX);
        for (size_t k = 0; k < N; ++k) {
            const long i = centre - long(N / 2) + long(k);
            const double v = i >= 0 && size_t(i) < trames ? .5 * (s[2 * size_t(i)] + s[2 * size_t(i) + 1]) / 32768. : 0.;
            z[k] = v * (.5 - .5 * std::cos(2. * kPi * double(k) / double(N - 1)));
        }
        fft(z);
        for (size_t k = 0; k < N / 2; ++k) col[k] = std::norm(z[k]) / (double(N) * N * .375 * .25);
        for (int y = 0; y < hauteur; ++y) {
            const double f0 = 30. * std::pow(16000. / 30., 1. - (y + 1.) / hauteur), f1 = 30. * std::pow(16000. / 30., 1. - double(y) / hauteur);
            const size_t k0 = std::max<size_t>(1, size_t(f0 * N / kFe)), k1 = std::max(k0 + 1, size_t(f1 * N / kFe) + 1);
            double p = 0;
            for (size_t k = k0; k < k1 && k < N / 2; ++k) p = std::max(p, col[k]);
            const double v = std::clamp((dB(p) + 88.) / 70., 0., 1.);
            point(x, y, int(255 * std::clamp(3. * v, 0., 1.)), int(255 * std::clamp(3. * v - 1., 0., 1.)), int(255 * std::clamp(3. * v - 2., 0., 1.)));
        }
    }
    for (double t = std::ceil(d0 / (kMesure / 4.)) * (kMesure / 4.); t < d0 + largeur * pasX; t += kMesure / 4.) {
        const int x = int((t - d0) / pasX);
        const bool barre = std::fmod(t + 1., double(kMesure)) < 2.;
        for (int y = 0; y < (barre ? 16 : 6); ++y) point(x, y, 90, 220, 255);
    }
    for (const double hz : {100., 1000., 10000.}) for (int x = 0; x < 14; ++x) point(x, ligne(hz), 90, 220, 255);
    auto* f = std::fopen(chemin.c_str(), "wb");
    if (!f) return false;
    const uint32_t rang = uint32_t((largeur * 3 + 3) & ~3), taille = rang * uint32_t(hauteur);
    const uint8_t type[2] = {'B', 'M'};
    const uint32_t tete[] = {54 + taille, 0, 54, 40, uint32_t(largeur), uint32_t(hauteur), 0x00180001u, 0, taille, 2835, 2835, 0, 0};
    std::fwrite(type, 1, 2, f); std::fwrite(tete, 4, 13, f);
    const uint8_t bourre[3] = {0, 0, 0};
    for (int y = 0; y < hauteur; ++y) {
        std::fwrite(&px[size_t(y) * size_t(largeur) * 3], 1, size_t(largeur) * 3, f);
        std::fwrite(bourre, 1, rang - uint32_t(largeur) * 3, f);
    }
    return std::fclose(f) == 0;
}
void images(const std::string& dossier, const std::string& nom, const std::string& wav) {
    if (dossier.empty()) return;
    std::vector<int16_t> s;
    if (!lireWav(wav, s)) return;
    const double m = double(kMesure) / kFe, duree = double(s.size() / 2) / kFe;
    image(dossier + "/" + nom + ".bmp", s, 0., duree);
    if (nom == "dub-montee") {
        image(dossier + "/dub-entree-mesures-2-a-6.bmp", s, 2 * m, 6 * m);
        image(dossier + "/dub-niveau-3-mesures-15-a-19.bmp", s, 15 * m, 19 * m);
        image(dossier + "/dub-bureau-mesures-21-a-25.bmp", s, 21 * m, 25 * m);
        image(dossier + "/dub-envol-mesures-27-a-36.bmp", s, 27 * m, 36 * m);
    }
    if (nom == "dub-montee-coups-seuls") image(dossier + "/dub-un-coup-et-ses-retours.bmp", s, 15.5, 19.5);
    if (nom == "prisme-montee") image(dossier + "/prisme-envol-mesures-26-a-35.bmp", s, 26 * m, 35 * m);
    if (nom == "enfer-montee") image(dossier + "/enfer-prise-mesures-2-a-7.bmp", s, 2 * m, 7 * m);
    if (nom == "enfer-envol") image(dossier + "/enfer-sommet-et-retour.bmp", s, 9., 27.);
    if (nom == "enfer-rates") image(dossier + "/enfer-un-rate.bmp", s, 14., 19.);
    if (nom == "corps") image(dossier + "/corps-fin.bmp", s, 17., 27.);
    if (nom == "dub-rates") image(dossier + "/dub-sortie-penombre-fin.bmp", s, 18 * m, 38 * m);
    if (nom == "suite") {
        image(dossier + "/suite-prisme-dub.bmp", s, 14., 20.);
        image(dossier + "/suite-dub-enfer.bmp", s, 32., 38.);
        image(dossier + "/suite-enfer-prisme.bmp", s, 48.5, 54.5);
    }
}

constexpr int kBandes = 5;
const double kBornes[kBandes + 1] = {30, 150, 600, 2500, 8000, 16000};
const char* kNomBande[kBandes] = {"grave", "bas-médium", "médium", "aigu", "brillant"};

struct Mesure {
    double niveau = 0, crete = 0, bande[kBandes]{};
    int genre = 0, phase = 0; float cran = 0; bool stable = false;
    double basses = 0;
};

// Une ligne par mesure du séquenceur : niveau moyen, crête, énergie par bande.
std::vector<Mesure> mesurer(const std::vector<int16_t>& s, const std::vector<Instant>& etats) {
    const size_t trames = s.size() / 2, n = trames / kMesure;
    std::vector<Mesure> m(n);
    constexpr size_t N = 131072;
    std::vector<std::complex<double>> z(N);
    for (size_t k = 0; k < n; ++k) {
        double somme = 0, crete = 0, fenetre = 0;
        std::fill(z.begin(), z.end(), 0.);
        for (size_t i = 0; i < size_t(kMesure); ++i) {
            const double g = s[2 * (k * kMesure + i)] / 32768., d = s[2 * (k * kMesure + i) + 1] / 32768.;
            somme += g * g + d * d; crete = std::max({crete, std::abs(g), std::abs(d)});
            const double w = .5 - .5 * std::cos(2. * kPi * double(i) / double(kMesure - 1));
            z[i] = .5 * (g + d) * w; fenetre += w * w;
        }
        fft(z);
        m[k].niveau = dB(somme / (2. * kMesure)); m[k].crete = crete;
        for (int b = 0; b < kBandes; ++b) {
            const size_t i0 = size_t(kBornes[b] * N / kFe), i1 = size_t(kBornes[b + 1] * N / kFe);
            double p = 0;
            for (size_t i = i0; i < i1; ++i) p += std::norm(z[i]);
            m[k].bande[b] = dB(2. * p / (double(N) * fenetre)); // puissance moyenne du mono dans la bande
        }
        // État du trip pendant la mesure ; « stable » : le même du début à la fin,
        // déjà en place sur la barre (les couches entrent à la barre ou à la note).
        const size_t i0 = k * kMesure / kBloc, i1 = std::min(etats.size(), (k + 1) * size_t(kMesure) / kBloc);
        const auto& milieu = etats[(i0 + i1) / 2];
        m[k].genre = milieu.genre; m[k].phase = milieu.phase; m[k].cran = milieu.niveau;
        bool stable = true; double basses = 0;
        for (size_t i = i0 > 0 ? i0 - 1 : 0; i < i1; ++i) {
            stable &= etats[i].genre == milieu.genre && etats[i].phase == milieu.phase && etats[i].niveau == milieu.niveau;
            basses += etats[i].basses;
        }
        m[k].stable = stable; m[k].basses = basses / double(i1 - i0);
    }
    return m;
}

void profils(std::FILE* f, const std::vector<int16_t>& s, const std::vector<Mesure>& m);

struct Resume { int n = 0; double niveau = 0, bande[kBandes]{}, basses = 0; };
void ajouter(Resume& r, const Mesure& m) { // moyenne en puissance
    ++r.n; r.niveau += std::pow(10., m.niveau / 10.); r.basses += m.basses;
    for (int b = 0; b < kBandes; ++b) r.bande[b] += std::pow(10., m.bande[b] / 10.);
}
void imprimer(std::FILE* f, const char* nom, const Resume& r, const Resume* reference) {
    if (!r.n) return;
    std::fprintf(f, "  %-26s %2d mes.  niveau %6.1f dB ", nom, r.n, dB(r.niveau / r.n));
    for (int b = 0; b < kBandes; ++b) std::fprintf(f, " %s %6.1f", kNomBande[b], dB(r.bande[b] / r.n));
    if (reference && reference->n) {
        std::fprintf(f, "\n  %-26s          écart au jeu : niveau %+5.1f dB ", "", dB(r.niveau / r.n) - dB(reference->niveau / reference->n));
        for (int b = 0; b < kBandes; ++b) std::fprintf(f, " %s %+5.1f", kNomBande[b], dB(r.bande[b] / r.n) - dB(reference->bande[b] / reference->n));
    }
    std::fprintf(f, "   basses vues par l'image %.2f\n", r.basses / r.n);
}

struct Bilan { double crete = 0, niveau = 0, sautMax = 0, creux = 0, tCreux = 0, clic = 0, tClic = 0; size_t pleins = 0, genou = 0; };

Bilan analyser(std::FILE* f, const Sequence& q, const std::string& chemin, const Rendu& r) {
    std::vector<int16_t> s;
    Bilan b;
    if (!lireWav(chemin, s)) { std::fprintf(f, "%s : illisible\n", chemin.c_str()); return b; }
    double somme = 0;
    for (const auto v : s) {
        const double x = std::abs(v / 32768.);
        b.crete = std::max(b.crete, x); somme += x * x;
        b.pleins += std::abs(int(v)) >= 32735; // 0,999 de la pleine échelle
        b.genou += x > .8;                     // le limiteur du jeu travaille
    }
    b.niveau = dB(somme / double(s.size()));
    // Clic : le plus grand saut entre deux échantillons voisins d'un même canal.
    for (size_t i = 2; i < s.size(); ++i) {
        const double saut = std::abs(s[i] - s[i - 2]) / 32768.;
        if (saut > b.clic) { b.clic = saut; b.tClic = double(i / 2) / kFe; }
    }
    // Creux : la fenêtre de 0,4 s la plus faible (jamais de silence).
    const size_t fen = size_t(.4 * kFe), saut = size_t(.05 * kFe), trames = s.size() / 2;
    b.creux = 0; bool premier = true;
    for (size_t i = 0; i + fen <= trames; i += saut) {
        double p = 0;
        for (size_t j = i; j < i + fen; ++j) { const double g = s[2 * j] / 32768., d = s[2 * j + 1] / 32768.; p += g * g + d * d; }
        const double v = dB(p / (2. * fen));
        if (premier || v < b.creux) { b.creux = v; b.tCreux = double(i) / kFe; }
        premier = false;
    }
    const auto m = mesurer(s, r.etats);
    std::fprintf(f, "\n=== %s.wav : %s ===\n", q.nom.c_str(), q.titre.c_str());
    std::fprintf(f, "%.1f s, %zu mesures. Crête %.3f (%.1f dB), niveau moyen %.1f dB, échantillons pleins %zu, au-dessus de 0,8 : %zu (%.3f %%), fenêtre de 0,4 s la plus faible %.1f dB\n",
                 double(trames) / kFe, m.size(), b.crete, 20. * std::log10(b.crete + 1e-9), b.niveau, b.pleins, b.genou, 100. * double(b.genou) / double(s.size()), b.creux);
    std::fprintf(f, "Plus grand saut entre deux échantillons voisins : %.3f à %.3f s (mesure %.2f). Fenêtre la plus faible à %.2f s (mesure %.2f).\n",
                 b.clic, b.tClic, b.tClic * kFe / kMesure, b.tCreux, b.tCreux * kFe / kMesure);
    for (const auto& l : r.journal) std::fprintf(f, "  %s\n", l.c_str());
    std::fprintf(f, "  mes.  état                    niveau  écart   crête  ");
    for (int k = 0; k < kBandes; ++k) std::fprintf(f, "%11s", kNomBande[k]);
    std::fprintf(f, "\n");
    for (size_t k = 0; k < m.size(); ++k) {
        const double ecart = k ? m[k].niveau - m[k - 1].niveau : 0.;
        if (k) b.sautMax = std::max(b.sautMax, std::abs(ecart));
        char etat[64];
        std::snprintf(etat, sizeof etat, "%s %.1f %s%s", nomGenre(m[k].genre), m[k].cran, nomPhase(m[k].phase), m[k].stable ? "" : " *");
        std::fprintf(f, "  %3zu   %-26s %6.1f  %+5.1f   %.3f  ", k, etat, m[k].niveau, ecart, m[k].crete);
        for (int j = 0; j < kBandes; ++j) std::fprintf(f, "%11.1f", m[k].bande[j]);
        std::fprintf(f, "\n");
    }
    std::fprintf(f, "  (* : l'état change pendant la mesure)  Plus grand écart de niveau entre deux mesures voisines : %.1f dB\n", b.sautMax);
    // Moyennes par état, sur les mesures stables seulement.
    Resume jeu;
    for (const auto& x : m) if (x.stable && x.genre == 0 && x.phase == 0) ajouter(jeu, x);
    std::fprintf(f, "  Moyennes des mesures stables :\n");
    imprimer(f, "jeu (sobre)", jeu, nullptr);
    constexpr float kCrans[] = {1.f, 1.45f, 1.5f, 2.f, 2.45f, 2.5f, 3.f, 3.45f, 3.5f, 4.f, 4.45f, 4.5f};
    for (int g = 1; g <= 3; ++g) {
        for (const float cr : kCrans) {
            Resume r2;
            for (const auto& x : m) if (x.stable && x.genre == g && x.phase == 1 && std::abs(x.cran - cr) < .02f) ajouter(r2, x);
            char nom[64]; std::snprintf(nom, sizeof nom, "%s niveau %.2f", nomGenre(g), cr);
            imprimer(f, nom, r2, &jeu);
        }
        Resume vol;
        for (const auto& x : m) if (x.stable && x.genre == g && x.phase == 2) ajouter(vol, x);
        char nom[64]; std::snprintf(nom, sizeof nom, "%s envol", nomGenre(g));
        imprimer(f, nom, vol, &jeu);
    }
    Resume ombre, fin;
    for (const auto& x : m) { if (x.stable && x.phase == 4) ajouter(ombre, x); if (x.stable && x.phase == 5) ajouter(fin, x); }
    imprimer(f, "pénombre", ombre, &jeu);
    imprimer(f, "fin", fin, &jeu);
    if (q.nom == "dub-montee" || q.nom == "temoin" || q.nom.rfind("jamaique-", 0) == 0) profils(f, s, m);
    if (q.nom == "dub-montee" || q.nom.rfind("jamaique-", 0) == 0) {
        constexpr size_t N = 131072;
        std::vector<std::complex<double>> z(N);
        double pBas = 0, pSkank = 0, pTot = 0; int nb = 0;
        for (size_t k = 0; k < m.size(); ++k) {
            if (!(m[k].stable && m[k].genre == 2 && m[k].phase == 1)) continue;
            std::fill(z.begin(), z.end(), 0.);
            for (size_t i = 0; i < size_t(kMesure); ++i) {
                const double w = .5 - .5 * std::cos(2. * kPi * double(i) / double(kMesure - 1));
                z[i] = .5 * (s[2 * (k * kMesure + i)] + s[2 * (k * kMesure + i) + 1]) / 32768. * w;
            }
            fft(z);
            for (size_t i = 1; i < N / 2; ++i) {
                const double hz = double(i) * kFe / N, p = std::norm(z[i]);
                pTot += p;
                if (hz >= 45. && hz <= 110.) pBas += p;
                if (hz >= 300. && hz <= 3000.) pSkank += p;
            }
            ++nb;
        }
        if (nb > 0) std::fprintf(f, "  Reggae (%d mes.) : basse 45-110 Hz %.1f %% ; skank 300-3000 Hz %.1f %%\n",
                                 nb, 100. * pBas / (pTot + 1e-20), 100. * pSkank / (pTot + 1e-20));
    }
    // Vitesse des variations : le niveau sur 0,8 s, comparé à celui des 0,8 s d'avant.
    if (s.size() / 2 > size_t(1.6 * kFe)) {
        std::vector<double> bloc; // puissance par tranche de 0,1 s
        const size_t dix = size_t(.1 * kFe);
        for (size_t i = 0; i + dix <= s.size() / 2; i += dix) {
            double p = 0; for (size_t j = i; j < i + dix; ++j) { const double g = s[2 * j] / 32768., d = s[2 * j + 1] / 32768.; p += g * g + d * d; }
            bloc.push_back(p / (2. * double(dix)));
        }
        double haut = 0, bas = 0, tH = 0, tB = 0;
        for (size_t i = 8; i + 8 <= bloc.size(); ++i) {
            double a = 0, c = 0; for (size_t j = 0; j < 8; ++j) { a += bloc[i - 8 + j]; c += bloc[i + j]; }
            const double e = dB(c / 8.) - dB(a / 8.);
            if (e > haut) { haut = e; tH = double(i) * .1; }
            if (e < bas) { bas = e; tB = double(i) * .1; }
        }
        std::fprintf(f, "  Niveau sur 0,8 s contre les 0,8 s d'avant : au plus %+.1f dB (à %.1f s) et %+.1f dB (à %.1f s)\n", haut, tH, bas, tB);
    }
    std::fprintf(f, "  Bloc de mixage le plus lent : %.2f ms pour 8,33 ms de son\n", 1e3 * r.pire);
    for (int g = 0; g < 4; ++g) if (r.blocs[g])
        std::fprintf(f, "  Coût du mixeur pendant « %s » : %.1f %% d'un coeur (%.0f µs par bloc de 8,3 ms)\n", nomGenre(g),
                     100. * r.cout[g] / (double(r.blocs[g]) / kPas), 1e6 * r.cout[g] / double(r.blocs[g]));
    return b;
}

// Profil d'une mesure, case par case (seize doubles croches) : où tombent la
// grosse caisse, la basse et les contretemps. Moyenne des mesures stables.
void profils(std::FILE* f, const std::vector<int16_t>& s, const std::vector<Mesure>& m) {
    const size_t n = m.size();
    std::vector<double> grave(n * 16), haut(n * 16);
    double l1 = 0, l2 = 0, h1 = 0, h2 = 0, h3 = 0;
    const double ag = 1. - std::exp(-2. * kPi * 150. / kFe), ah = 1. - std::exp(-2. * kPi * 400. / kFe);
    for (size_t k = 0; k < n; ++k)
        for (size_t i = 0; i < size_t(kMesure); ++i) {
            const double x = .5 * (s[2 * (k * kMesure + i)] + s[2 * (k * kMesure + i) + 1]) / 32768.;
            l1 += ag * (x - l1); l2 += ag * (l1 - l2);
            // Trois passe-haut en série : la basse ne fuit pas dans la bande du haut.
            h1 += ah * (x - h1); const double y1 = x - h1;
            h2 += ah * (y1 - h2); const double y2 = y1 - h2;
            h3 += ah * (y2 - h3); const double y3 = y2 - h3;
            const size_t c = std::min<size_t>(15, 16 * i / kMesure);
            grave[k * 16 + c] += l2 * l2; haut[k * 16 + c] += y3 * y3;
        }
    const auto ligne = [&](const char* nom, int genre, float cran) {
        double g[16]{}, h[16]{}; int nb = 0;
        for (size_t k = 0; k < n; ++k) if (m[k].stable && m[k].genre == genre && m[k].phase == (genre ? 1 : 0) && m[k].cran == cran) {
            ++nb; for (int c = 0; c < 16; ++c) { g[c] += grave[k * 16 + size_t(c)]; h[c] += haut[k * 16 + size_t(c)]; }
        }
        if (!nb) return;
        const double cases = double(nb) * kMesure / 16.;
        std::fprintf(f, "  %-16s sous 150 Hz :", nom);
        for (int c = 0; c < 16; ++c) std::fprintf(f, "%s%4.0f", c % 4 ? " " : " |", dB(g[c] / cases));
        std::fprintf(f, "\n  %-16s  sur 400 Hz :", "");
        for (int c = 0; c < 16; ++c) std::fprintf(f, "%s%4.0f", c % 4 ? " " : " |", dB(h[c] / cases));
        std::fprintf(f, "\n");
    };
    std::fprintf(f, "  Profil d'une mesure, par double croche (dB ; une barre | par temps du jeu) :\n");
    ligne("jeu", 0, 0.f);
    for (int c = 2; c <= 9; ++c) { char nom[32]; std::snprintf(nom, sizeof nom, "Dub %.1f", c * .5); ligne(nom, 2, float(c) * .5f); }
}

// Sons isolés par différence de deux rendus : pointes de l'enveloppe.
struct Pointe { double t, niveau, hz, grave, aigu, montee; };
std::vector<Pointe> pointes(const std::vector<float>& mono, size_t debut, size_t fin, double ecart) {
    const size_t saut = size_t(.002 * kFe), fen = size_t(.012 * kFe);
    fin = std::min(fin, mono.size());
    std::vector<double> env;
    for (size_t i = debut; i + fen <= fin; i += saut) {
        double p = 0;
        for (size_t j = i; j < i + fen; ++j) p += double(mono[j]) * mono[j];
        env.push_back(std::sqrt(p / double(fen)));
    }
    double sommet = 0;
    for (const double v : env) sommet = std::max(sommet, v);
    std::vector<Pointe> r;
    if (sommet < 1e-5) return r;
    const size_t garde = size_t(ecart / .002);
    for (size_t i = 0; i < env.size(); ++i) {
        if (env[i] < sommet * .02) continue; // 34 dB sous la plus forte
        bool maximum = true;
        for (size_t j = i > garde ? i - garde : 0; j < std::min(env.size(), i + garde) && maximum; ++j)
            maximum = env[j] < env[i] || j == i || (env[j] == env[i] && j > i);
        if (!maximum) continue;
        size_t d = i;
        while (d > 0 && i - d < 200 && env[d - 1] > .1 * env[i]) --d; // début de la note
        const size_t depart = debut + d * saut;
        constexpr size_t N = 32768;
        std::vector<std::complex<double>> z(N);
        const size_t longueur = std::min<size_t>(16384, fin - depart);
        for (size_t k = 0; k < longueur; ++k) z[k] = mono[depart + k] * (.5 - .5 * std::cos(2. * kPi * double(k) / double(longueur - 1)));
        fft(z);
        double total = 0, bas = 0, hautes = 0, fort = 0; size_t iFort = 0;
        for (size_t k = 1; k < N / 2; ++k) {
            const double p = std::norm(z[k]), hzk = double(k) * kFe / N;
            total += p; if (hzk < 150.) bas += p; if (hzk > 1000.) hautes += p;
            if (p > fort) { fort = p; iFort = k; }
        }
        r.push_back({double(depart) / kFe, 20. * std::log10(env[i]), double(iFort) * kFe / N, bas / (total + 1e-30), hautes / (total + 1e-30),
                     double(i - d) * .002});
    }
    return r;
}
double temps(double t) { return 1. + std::fmod(t * kFe / (kMesure / 4.), 4.); } // temps du jeu dans la mesure, de 1 à 5

std::vector<float> difference(const Rendu& a, const Rendu& b) {
    std::vector<float> d(a.pcm.size());
    for (size_t i = 0; i < d.size(); ++i) d[i] = a.pcm[i] - b.pcm[i];
    return d;
}
std::vector<float> enMono(const std::vector<float>& stereo) {
    std::vector<float> m(stereo.size() / 2);
    for (size_t i = 0; i < m.size(); ++i) m[i] = .5f * (stereo[2 * i] + stereo[2 * i + 1]);
    return m;
}

// Les notes des renvois, seules : hauteur, et dans le Dub les trois retours.
void notesDesCoups(std::FILE* f, const Sequence& q, const Rendu& avec, const Rendu& sans, const std::string& chemin) {
    const auto d = difference(avec, sans);
    ecrireWav(chemin, d);
    const auto mono = enMono(d);
    std::fprintf(f, "\n=== %s : les notes des renvois de « %s », isolées par différence de deux rendus ===\n", chemin.substr(chemin.rfind('/') + 1).c_str(), q.nom.c_str());
    for (size_t k = 0; k < avec.gestes.size(); ++k) {
        const auto& g = avec.gestes[k];
        if (g.quoi != Action::Renvoi) continue;
        const double suivant = k + 1 < avec.gestes.size() ? avec.gestes[k + 1].t : q.duree;
        const auto p = pointes(mono, size_t(g.t * kFe), size_t(std::min(suivant, g.t + 4.5) * kFe), .25);
        std::fprintf(f, "  renvoi à %6.2f s (temps %.2f), niveau %.1f :", g.t, temps(g.t), g.niveau);
        for (const auto& x : p) std::fprintf(f, "  [+%.2f s, temps %.2f, %.0f Hz, %.1f dB]", x.t - g.t, temps(x.t), x.hz, x.niveau);
        std::fprintf(f, "\n");
    }
}
void coupsSourds(std::FILE* f, const Sequence& q, const Rendu& avec, const Rendu& sans, const std::string& chemin) {
    const auto d = difference(avec, sans);
    ecrireWav(chemin, d);
    const auto mono = enMono(d);
    std::fprintf(f, "\n=== %s : les coups sourds des ratés de « %s », isolés par différence de deux rendus ===\n", chemin.substr(chemin.rfind('/') + 1).c_str(), q.nom.c_str());
    for (const auto& g : avec.gestes) {
        if (g.quoi != Action::Rate) continue;
        const size_t i0 = size_t(g.t * kFe), i1 = std::min(mono.size(), i0 + size_t(1.2 * kFe));
        float crete = 0;
        for (size_t i = i0; i < i1; ++i) crete = std::max(crete, std::abs(mono[i]));
        const auto p = pointes(mono, i0, i1, .6);
        if (p.empty()) { std::fprintf(f, "  raté à %6.2f s : rien\n", g.t); continue; }
        std::fprintf(f, "  raté à %6.2f s (%s) : crête %.3f, monte en %.0f ms, hauteur %.0f Hz, %.0f %% de l'énergie sous 150 Hz, %.2f %% au-dessus de 1 kHz\n",
                     g.t, nomGenre(g.genre), double(crete), 1000. * p[0].montee, p[0].hz, 100. * p[0].grave, 100. * p[0].aigu);
    }
}

// Mesures des passages directs d'un trip au suivant dans « suite ».
void analyserSuite(std::FILE* f, const std::string& chemin, const Rendu& r) {
    std::vector<int16_t> s;
    if (!lireWav(chemin, s)) return;
    const size_t trames = s.size() / 2;
    const auto rmsDb = [&](size_t i0, size_t i1) {
        i0 = std::min(i0, trames); i1 = std::min(i1, trames);
        if (i1 <= i0) return -120.;
        double p = 0;
        for (size_t i = i0; i < i1; ++i) {
            const double g = s[2 * i] / 32768., d = s[2 * i + 1] / 32768.;
            p += g * g + d * d;
        }
        return dB(p / (2. * double(i1 - i0)));
    };
    const auto bandeDb = [&](size_t i0, size_t i1, double fMin, double fMax) {
        i0 = std::min(i0, trames); i1 = std::min(i1, trames);
        constexpr size_t N = 16384;
        if (i1 <= i0) return -120.;
        std::vector<std::complex<double>> z(N);
        const size_t len = std::min(N, i1 - i0);
        double fen = 0;
        for (size_t k = 0; k < len; ++k) {
            const double w = .5 - .5 * std::cos(2. * kPi * double(k) / double(std::max<size_t>(1, len - 1)));
            z[k] = .5 * (s[2 * (i0 + k)] + s[2 * (i0 + k) + 1]) / 32768. * w;
            fen += w * w;
        }
        fft(z);
        const size_t k0 = std::max<size_t>(1, size_t(fMin * N / kFe)), k1 = std::min(N / 2, size_t(fMax * N / kFe) + 1);
        double p = 0;
        for (size_t k = k0; k < k1; ++k) p += std::norm(z[k]);
        return dB(2. * p / (double(N) * std::max(1e-9, fen)));
    };
    std::fprintf(f, "\n=== suite : passages directs d'un envol au trip suivant (niveau 2) ===\n");
    for (const auto& p : r.passages) {
        const double tBarre = std::ceil(p.t * kFe / kMesure) * double(kMesure) / kFe;
        const double delaiBarre = tBarre - p.t;
        const size_t iBarre = size_t(tBarre * kFe);
        const double preDb = rmsDb(size_t(std::max(0., p.t - 2.) * kFe), size_t(p.t * kFe));
        // Bande caractéristique de B (0,5 s avant la barre vs 0,5 s après : vérifie l'entrée effective de B).
        const double fMin = p.vers == 1 ? 2500. : 30., fMax = p.vers == 1 ? 8000. : 150.;
        const double avantB = bandeDb(iBarre > size_t(.5 * kFe) ? iBarre - size_t(.5 * kFe) : 0, iBarre, fMin, fMax);
        const double apresB = bandeDb(iBarre, iBarre + size_t(.5 * kFe), fMin, fMax);
        // Pic de l'enveloppe après la barre (le moteur bascule a.joue = B et joue c = 0 exactement sur iBarre).
        const size_t pasMs = size_t(.02 * kFe);
        double ref = -120., tPic = delaiBarre;
        for (size_t i = iBarre; i + pasMs <= trames && i < iBarre + size_t(1.0 * kFe); i += pasMs) {
            const double v = rmsDb(i, i + pasMs);
            if (v > ref) { ref = v; tPic = double(i) / kFe - p.t; }
        }
        std::fprintf(f, "  %s -> %s à %.2f s : entrée sur la barre à +%.3f s (pic d'attaque à +%.3f s ; bande %.0f-%.0f Hz : %.1f -> %.1f dB, %+.1f dB)\n",
                     nomGenre(p.de), nomGenre(p.vers), p.t, delaiBarre, tPic, fMin, fMax, avantB, apresB, apresB - avantB);
        std::fprintf(f, "    dB par 0,5 s (-2,0 à +4,0 s) :");
        double minDemi = 0., tMinDemi = 0.; bool init = false;
        for (int k = 0; k < 12; ++k) {
            const double d0 = -2. + .5 * k;
            const double v = rmsDb(size_t(std::max(0., p.t + d0) * kFe), size_t(std::max(0., p.t + d0 + .5) * kFe));
            std::fprintf(f, " %+4.1f", v);
            if (!init || v < minDemi) { minDemi = v; tMinDemi = d0; init = true; }
        }
        // Plus grand creux sur fenêtre glissante de 0,4 s dans [-2,0 ; +4,0 s].
        double creux = 0., tCreux = 0.; bool initC = false;
        const size_t fen = size_t(.4 * kFe), pasF = size_t(.05 * kFe);
        const size_t j0 = size_t(std::max(0., p.t - 2.) * kFe), j1 = std::min(trames, size_t((p.t + 4.) * kFe));
        for (size_t j = j0; j + fen <= j1; j += pasF) {
            const double v = rmsDb(j, j + fen);
            if (!initC || v < creux) { creux = v; tCreux = double(j) / kFe - p.t; initC = true; }
        }
        std::fprintf(f, "\n    moyenne avant (-2..0 s) %.1f dB ; plus grand creux 0,5 s : %.1f dB (à %+.1f s, %+.1f dB) ; fenêtre 0,4 s : %.1f dB (à %+.2f s)\n",
                     preDb, minDemi, tMinDemi, minDemi - preDb, creux, tCreux);
    }
}

// Anneaux et vent de vitesse, isolés par différence de deux rendus.
void analyserAnneaux(std::FILE* f, const Rendu& avec, const Rendu& sans, const std::string& chemin) {
    const auto d = difference(avec, sans);
    ecrireWav(chemin, d);
    const auto mono = enMono(d);
    const size_t trames = mono.size();
    std::fprintf(f, "\n=== %s : les anneaux et le vent de vitesse isolés ===\n", chemin.substr(chemin.rfind('/') + 1).c_str());
    for (const auto& g : avec.gestes) {
        if (g.quoi != Action::Anneau) continue;
        const size_t i0 = size_t(g.t * kFe), i1 = std::min(trames, i0 + size_t(.85 * kFe));
        double pG = 0, pD = 0; float crete = 0;
        for (size_t i = i0; i < i1; ++i) {
            const float lg = d[2 * i], rd = d[2 * i + 1];
            pG += double(lg) * lg; pD += double(rd) * rd;
            crete = std::max({crete, std::abs(lg), std::abs(rd)});
        }
        const size_t n = std::max<size_t>(1, i1 - i0);
        const double rms = dB((pG + pD) / (2. * double(n)));
        const double bal = dB(pD / double(n)) - dB(pG / double(n)); // positif : à droite
        // Hauteur dominante (entre 65 Hz et 2500 Hz, après l'attaque du souffle si Enfer).
        const size_t debutNote = std::min(trames, i0 + size_t((g.genre == 3 ? .15 : .04) * kFe));
        constexpr size_t N = 32768;
        std::vector<std::complex<double>> z(N);
        const size_t len = std::min<size_t>(16384, i1 > debutNote ? i1 - debutNote : 0);
        for (size_t k = 0; k < len; ++k) z[k] = mono[debutNote + k] * (.5 - .5 * std::cos(2. * kPi * double(k) / double(std::max<size_t>(1, len - 1))));
        fft(z);
        double fort = 0; size_t iFort = 0;
        const size_t k0 = size_t(65. * N / kFe), k1 = size_t(2500. * N / kFe);
        for (size_t k = k0; k < k1; ++k) { const double p = std::norm(z[k]); if (p > fort) { fort = p; iFort = k; } }
        std::fprintf(f, "  %-6s rang %d à %5.2f s (x %+.1f) : crête %.3f, RMS %5.1f dB, hauteur dominante %6.0f Hz, balance D-G %+5.1f dB\n",
                     nomGenre(g.genre), g.rang, g.t, g.x, double(crete), rms, double(iFort) * kFe / N, bal);
    }
    const auto ventDb = [&](double t0, double t1) {
        const size_t i0 = size_t(t0 * kFe), i1 = std::min(trames, size_t(t1 * kFe));
        double p = 0;
        for (size_t i = i0; i < i1; ++i) p += double(d[2 * i]) * d[2 * i] + double(d[2 * i + 1]) * d[2 * i + 1];
        return dB(p / (2. * double(std::max<size_t>(1, i1 - i0))));
    };
    std::fprintf(f, "  Vent seul à allure 0 (0,5-2,0 s) : %.1f dB\n", ventDb(.5, 2.));
    std::fprintf(f, "  Vent seul en lancée sans trip (8,0-8,5 s) : %.1f dB\n", ventDb(8., 8.5));
    std::fprintf(f, "  Vent seul en lancée Prisme (20,5-21,0 s) : %.1f dB\n", ventDb(20.5, 21.));
    std::fprintf(f, "  Vent seul en lancée Dub (36,0-36,5 s) : %.1f dB\n", ventDb(36., 36.5));
    std::fprintf(f, "  Vent seul en lancée Enfer (52,5-53,0 s) : %.1f dB\n", ventDb(52.5, 53.));
    std::fprintf(f, "  Vent après retour à 0 (57,0-58,0 s) : %.1f dB\n", ventDb(57., 58.));
}

Sequence montee(const char* nom, const char* titre, trip::Genre g) {
    Sequence s{nom, titre, g != trip::Genre::Prisme ? 70. : 68., {}};
    static const float xs[8] = {-.6f, .3f, .8f, -.2f, .5f, -.9f, .1f, .7f};
    s.actions.push_back({Action::Prendre, 5.5, g});
    for (int k = 0; k < 8; ++k) {
        s.actions.push_back({Action::Avancer, 10.7 + 5.2 * k, g, float(k & 1)});
        s.actions.push_back({Action::Renvoi, 10.7 + 5.2 * k, g, xs[k], k % 3 == 2 ? .8f : 0.f});
    }
    return s;
}
Sequence rates(const char* nom, const char* titre, trip::Genre g, bool jusquAuBout) {
    Sequence s{nom, titre, jusquAuBout ? 66. : 46., {}};
    s.actions.push_back({Action::Prendre, 3.3, g});
    for (int k = 0; k < 4; ++k) {
        s.actions.push_back({Action::Avancer, 4.6 + 1.2 * k, g, float(k & 1)});
        s.actions.push_back({Action::Renvoi, 4.6 + 1.2 * k, g, -.5f + .35f * float(k)});
    }
    for (const double t : {15.0, 18.6}) s.actions.push_back({Action::Rate, t});
    s.actions.push_back({Action::Renvoi, 22.0, g, .4f});
    for (const double t : {27.0, 29.0, 31.0, 33.0}) s.actions.push_back({Action::Rate, t});
    if (jusquAuBout) {
        s.actions.push_back({Action::Rate, 40.0});       // sobre : pénombre
        s.actions.push_back({Action::Renvoi, 45.0});     // la lumière revient
        s.actions.push_back({Action::Rate, 50.0});       // pénombre
        s.actions.push_back({Action::Rate, 54.0});       // fin
    }
    return s;
}
Sequence envol(const char* nom, const char* titre, trip::Genre g) {
    Sequence s{nom, titre, g != trip::Genre::Prisme ? 34. : 32., {}};
    s.actions.push_back({Action::Prendre, 3.0, g});
    for (int k = 0; k < 8; ++k) {
        s.actions.push_back({Action::Avancer, 3.9 + .9 * k, g, float(k & 1)});
        s.actions.push_back({Action::Renvoi, 3.9 + .9 * k, g, -.7f + .2f * float(k)});
    }
    return s;
}
// Un seul long voyage : Prisme -> Dub -> Enfer -> Prisme -> Enfer -> Dub -> Prisme (109 s).
Sequence suite() {
    Sequence s{"suite", "Un seul long voyage : tous les passages directs entre envols (Prisme, Dub, Enfer)", 109., {}};
    const auto monter = [&](trip::Genre g, double t0, double pas) {
        for (int k = 0; k < 3; ++k) {
            s.actions.push_back({Action::Avancer, t0 + pas * k, g, 1.f});
            s.actions.push_back({Action::Renvoi, t0 + pas * k, g, -.4f + .4f * float(k)});
        }
    };
    s.actions.push_back({Action::Prendre, 3.0, trip::Genre::Prisme});
    s.actions.push_back({Action::Avancer, 5.0, trip::Genre::Prisme, 1.f});
    s.actions.push_back({Action::Renvoi, 5.0, trip::Genre::Prisme, -.5f});
    monter(trip::Genre::Prisme, 7.0, 2.0);               // envol Prisme à 11,0 s
    s.actions.push_back({Action::Prendre, 16.0, trip::Genre::Dub});     // Prisme -> Dub
    monter(trip::Genre::Dub, 22.0, 2.5);                 // envol Dub à 27,0 s
    s.actions.push_back({Action::Prendre, 34.0, trip::Genre::Enfer});   // Dub -> Enfer
    monter(trip::Genre::Enfer, 40.0, 2.5);               // envol Enfer à 45,0 s
    s.actions.push_back({Action::Prendre, 50.5, trip::Genre::Prisme});  // Enfer -> Prisme
    monter(trip::Genre::Prisme, 56.5, 2.5);              // envol Prisme à 61,5 s
    s.actions.push_back({Action::Prendre, 66.5, trip::Genre::Enfer});   // Prisme -> Enfer
    monter(trip::Genre::Enfer, 72.5, 2.5);               // envol Enfer à 77,5 s
    s.actions.push_back({Action::Prendre, 83.0, trip::Genre::Dub});     // Enfer -> Dub
    monter(trip::Genre::Dub, 89.0, 2.5);                 // envol Dub à 94,0 s
    s.actions.push_back({Action::Prendre, 101.0, trip::Genre::Prisme}); // Dub -> Prisme
    return s;
}
// Quatre anneaux de suite dans chaque trip et sans trip, avec le vent de vitesse.
Sequence anneaux(bool confort) {
    Sequence s{confort ? "anneaux-confort" : "anneaux",
               confort ? "La même en mode Confort" : "Quatre anneaux de suite sans trip, en Prisme, Dub et Enfer, avec la vitesse",
               58., {}, confort};
    const auto guirlande = [&](trip::Genre g, double t0, const float xs[4]) {
        s.actions.push_back({Action::Allure, t0, g, 1.f});
        for (int k = 0; k < 4; ++k) s.actions.push_back({Action::Anneau, t0 + 1.1 * k, g, xs[k], float(k + 1)});
        s.actions.push_back({Action::Allure, t0 + 6.0, g, 0.f});
    };
    const float x0[4] = {-.6f, .3f, -.2f, .5f}, x1[4] = {-.7f, .5f, -.3f, .6f};
    const float x2[4] = {.6f, -.5f, .3f, -.4f}, x3[4] = {-.5f, .7f, -.4f, .2f};
    guirlande(trip::Genre::Aucun, 2.5, x0);
    s.actions.push_back({Action::Prendre, 10.5, trip::Genre::Prisme});
    s.actions.push_back({Action::Avancer, 12.5, trip::Genre::Prisme, 1.f});
    s.actions.push_back({Action::Renvoi, 12.5, trip::Genre::Prisme, .2f});
    guirlande(trip::Genre::Prisme, 15.0, x1);
    s.actions.push_back({Action::Recommencer, 23.5});
    s.actions.push_back({Action::Prendre, 25.5, trip::Genre::Dub});
    s.actions.push_back({Action::Avancer, 27.5, trip::Genre::Dub, 1.f});
    s.actions.push_back({Action::Renvoi, 27.5, trip::Genre::Dub, -.2f});
    guirlande(trip::Genre::Dub, 30.5, x2);
    s.actions.push_back({Action::Recommencer, 39.5});
    s.actions.push_back({Action::Prendre, 42.0, trip::Genre::Enfer});
    s.actions.push_back({Action::Avancer, 44.0, trip::Genre::Enfer, 1.f});
    s.actions.push_back({Action::Renvoi, 44.0, trip::Genre::Enfer, .1f});
    guirlande(trip::Genre::Enfer, 47.0, x3);
    return s;
}
// L'ouverture, le couloir sobre et ses membranes ; puis recommencer ; puis passer l'ouverture d'un clic.
Sequence ouverture(const char* nom, const char* titre) {
    Sequence s{nom, titre, 34., {}};
    s.actions = {{Action::Ouverture, 0., trip::Genre::Aucun, 4.f}, {Action::Fond, 9.0, trip::Genre::Aucun, -.4f}, {Action::Fond, 11.1, trip::Genre::Aucun, .5f},
        {Action::Passage, 13., trip::Genre::Aucun, .4f, 0.f}, {Action::Passage, 15.5, trip::Genre::Aucun, 0.f, 1.f},
        {Action::Ouverture, 20., trip::Genre::Aucun, 2.f}, {Action::Ouverture, 27., trip::Genre::Aucun, 4.f}, {Action::Ouverture, 27.9, trip::Genre::Aucun, 0.f}};
    return s;
}
// La pénombre, la lumière qui revient, la fin le long de la corde, et une nouvelle partie.
Sequence jamaique(const char* nom, const char* titre, int variante) {
    Sequence s{nom, titre, 75., {}};
    s.actions.push_back({Action::Prendre, 4.0, trip::Genre::Dub});
    s.actions.push_back({Action::Variante, 4.0, trip::Genre::Dub, float(variante)});
    static const float xs[4] = {-.55f, .35f, -.25f, .65f};
    const double paliers[4] = {15.0, 27.0, 39.0, 52.0};
    int ci = 0;
    for (double t = 7.2; t < 51.0; t += 3.1) {
        bool pres = false;
        for (const double p : paliers) if (std::abs(t - p) < 1.2) pres = true;
        if (!pres) s.actions.push_back({Action::Renvoi, t, trip::Genre::Dub, xs[ci++ & 3]});
    }
    for (int k = 0; k < 4; ++k) {
        s.actions.push_back({Action::Avancer, paliers[k], trip::Genre::Dub, 0.f});
        s.actions.push_back({Action::Avancer, paliers[k], trip::Genre::Dub, 1.f});
        s.actions.push_back({Action::Renvoi, paliers[k], trip::Genre::Dub, xs[k], k == 2 ? .5f : 0.f});
    }
    std::stable_sort(s.actions.begin(), s.actions.end(), [](const Action& a, const Action& b) { return a.t < b.t; }); // à 4,0 s : l'objet d'abord, le lieu juste après (prendre() réassigne la variante)
    return s;
}
Sequence corps(const char* nom, const char* titre, bool confort) {
    Sequence s{nom, titre, 38., {}, confort};
    s.actions = {{Action::Rate, 5.}, {Action::Renvoi, 11.}, {Action::Rate, 15.}, {Action::Rate, 19.}, {Action::Recommencer, 31.}, {Action::Ouverture, 31.001, trip::Genre::Aucun, 2.f}};
    return s;
}
} // namespace
int main(int n, char** a) {
    if (n < 2) { std::fprintf(stderr, "Usage : %s dossier [séquence]\n", a[0]); return 2; }
    const std::string dossier = a[1], seule = n > 2 ? a[2] : "";
    const char* env = std::getenv("SON_TRIP_IMAGES");
    const std::string dossierImages = env ? env : "";
    const std::vector<Sequence> sequences = {
        {"temoin", "la musique du jeu seule, aucun trip", 27.5, {}},
        montee("prisme-montee", "Prisme : objet, huit renvois, envol, atterrissage", trip::Genre::Prisme),
        montee("dub-montee", "Dub : objet, huit renvois qui reviennent en écho, envol, atterrissage", trip::Genre::Dub),
        rates("dub-rates", "Dub : montée au niveau 3, ratés, retour au jeu, pénombre, lumière, fin", trip::Genre::Dub, true),
        rates("prisme-rates", "Prisme : montée au niveau 3, ratés, retour au jeu", trip::Genre::Prisme, false),
        envol("dub-envol", "Dub : montée rapide, envol de 10 s, atterrissage", trip::Genre::Dub),
        envol("prisme-envol", "Prisme : montée rapide, envol de 8 s, atterrissage", trip::Genre::Prisme),
        montee("enfer-montee", "Enfer : capsule noire, huit renvois, sommet, retour", trip::Genre::Enfer),
        rates("enfer-rates", "Enfer : montée au niveau 3, ratés, retour au jeu, pénombre, lumière, fin", trip::Genre::Enfer, true),
        envol("enfer-envol", "Enfer : montée rapide, sommet de 9 s, le vent, la musique du jeu", trip::Genre::Enfer),
        ouverture("ouverture", "Sortie du corps (4 s), couloir astral et ses membranes, nouvelle partie (2 s), ouverture passée d'un clic"),
        corps("corps", "Pénombre, la lumière revient, pénombre, fin le long de la corde, nouvelle partie", false),
        corps("corps-confort", "La même en mode Confort", true),
        suite(),
        anneaux(false),
        anneaux(true),
        jamaique("jamaique-plage", "Jamaïque 0 — la plage", 0),
        jamaique("jamaique-montagne", "Jamaïque 1 — les Blue Mountains", 1),
        jamaique("jamaique-kingston", "Jamaïque 2 — Kingston", 2),
    };
    const std::string rapport = dossier + "/analyse.txt";
    std::FILE* f = seule.empty() ? std::fopen(rapport.c_str(), "w") : stdout;
    if (!f) { std::fprintf(stderr, "impossible d'écrire %s\n", rapport.c_str()); return 2; }
    std::fprintf(f, "Son des trips : fichiers rendus sans haut-parleur par le mixeur du jeu, musique à fond (pire cas), 48 kHz stéréo 16 bits.\n"
                    "Niveaux en dB par rapport à la pleine échelle. Bandes : grave 30-150 Hz, bas-médium 150-600, médium 600-2500, aigu 2500-8000, brillant 8000-16000.\n"
                    "Une mesure du séquenceur dure 1,714 s (140 à la noire).\n");
    bool bon = true;
    for (const auto& s : sequences) {
        if (!seule.empty() && seule != s.nom) continue;
        const auto debut = std::chrono::steady_clock::now();
        const auto r = rendre(s);
        float pic = 0; size_t invalides = 0;
        for (const float x : r.pcm) { pic = std::max(pic, std::abs(x)); invalides += !std::isfinite(x) || std::abs(x) >= 1.f; }
        const std::string chemin = dossier + "/" + s.nom + ".wav";
        if (!ecrireWav(chemin, r.pcm)) { std::fprintf(stderr, "impossible d'écrire %s\n", chemin.c_str()); return 2; }
        const auto b = analyser(f, s, chemin, r);
        images(dossierImages, s.nom, chemin);
        if (s.nom == "prisme-montee" || s.nom == "dub-montee" || s.nom == "enfer-montee") {
            const auto sans = rendre(s, SansCoups);
            notesDesCoups(f, s, r, sans, dossier + "/" + s.nom + "-coups-seuls.wav");
            images(dossierImages, s.nom + "-coups-seuls", dossier + "/" + s.nom + "-coups-seuls.wav");
            const auto encore = rendre(s);
            size_t differents = 0, premier = 0; float pire = 0;
            for (size_t i = 0; i < r.pcm.size(); ++i) if (r.pcm[i] != encore.pcm[i]) {
                if (!differents++) premier = i;
                pire = std::max(pire, std::abs(r.pcm[i] - encore.pcm[i]));
            }
            std::fprintf(f, "  Même séquence rendue deux fois : %zu échantillons différents sur %zu (plus grand écart %.2g, premier à %.3f s).\n",
                         differents, r.pcm.size(), double(pire), double(premier / 2) / kFe);
        }
        if (s.nom == "temoin") { // le chant des sphères seul : la musique du jeu avec, moins sans
            const auto d = difference(r, rendre(s, SansAstral));
            ecrireWav(dossier + "/spheres-seules.wav", d);
            double p = 0, c = 0; for (const float x : d) { p += double(x) * x; c = std::max(c, double(std::abs(x))); }
            std::fprintf(f, "  Chant des sphères seul (spheres-seules.wav) : niveau %.1f dB, crête %.3f, soit %.1f dB sous la musique du jeu\n", dB(p / double(d.size())), c, b.niveau - dB(p / double(d.size())));
        }
        if (s.nom == "dub-rates" || s.nom == "enfer-rates") coupsSourds(f, s, r, rendre(s, SansRates), dossier + "/" + s.nom + "-coups-seuls.wav");
        if (s.nom == "suite") analyserSuite(f, chemin, r);
        if (s.nom == "anneaux" || s.nom == "anneaux-confort") {
            const std::string iso = dossier + "/" + s.nom + "-seuls.wav";
            analyserAnneaux(f, r, rendre(s, SansAnneaux), iso);
            if (s.nom == "anneaux") images(dossierImages, "anneaux-seuls", iso);
        }
        const double duree = std::chrono::duration<double>(std::chrono::steady_clock::now() - debut).count();
        const bool ok = invalides == 0 && b.pleins == 0 && b.creux > -40.;
        bon &= ok;
        std::printf("%-17s %5.1f s rendues en %4.1f s  crête %.3f  niveau %.1f dB  pleins %zu  >0,8 : %zu  creux %.1f dB  écart max entre mesures %.1f dB  saut d'échantillon %.3f  %s\n",
                    s.nom.c_str(), s.duree, duree, double(pic), b.niveau, b.pleins, b.genou, b.creux, b.sautMax, b.clic, ok ? "bon" : "À REVOIR");
    }
    if (f != stdout) { std::fclose(f); std::printf("Rapport : %s\n", rapport.c_str()); }
    return bon ? 0 : 1;
}
