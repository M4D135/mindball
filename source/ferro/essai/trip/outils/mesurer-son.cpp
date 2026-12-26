// Chiffres d'une bande son (WAV 16 bits, 48 kHz, stéréo), relue depuis le disque.
//   mesurer-son <fichier.wav> [secondes par ligne, 5 par défaut]
// Donne : crête, niveau moyen, échantillons pleins, plus long silence, fenêtre
// de 0,4 s la plus faible, énergie par bande, puis les mêmes niveaux ligne par
// ligne. dB par rapport à la pleine échelle. Bibliothèque standard seulement.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace {
// Filtre du second ordre (Butterworth), passe-haut ou passe-bas.
struct Biquad {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    Biquad(bool haut, double hz, double taux) {
        const double w = 2 * M_PI * hz / taux, c = std::cos(w), alpha = std::sin(w) / std::sqrt(2.);
        const double a0 = 1 + alpha;
        if (haut) { b0 = (1 + c) / 2 / a0; b1 = -(1 + c) / a0; b2 = b0; }
        else { b0 = (1 - c) / 2 / a0; b1 = (1 - c) / a0; b2 = b0; }
        a1 = -2 * c / a0; a2 = (1 - alpha) / a0;
    }
    double pas(double x) {
        const double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1; x1 = x; y2 = y1; y1 = y;
        return y;
    }
};
struct Bande {
    const char* nom; double bas, haut;
    std::vector<Biquad> filtres; // deux passe-haut puis deux passe-bas : pentes de 24 dB par octave
    double somme = 0, ligne = 0;
    Bande(const char* n, double b, double h, double taux) : nom(n), bas(b), haut(h) {
        filtres = {Biquad(true, b, taux), Biquad(true, b, taux), Biquad(false, h, taux), Biquad(false, h, taux)};
    }
    double pas(double x) { for (auto& f : filtres) x = f.pas(x); return x; }
};
double dB(double puissance) { return 10 * std::log10(puissance + 1e-12); }
}

int main(int argc, char** argv) {
    if (argc < 2) { std::fprintf(stderr, "Usage : mesurer-son fichier.wav [secondes par ligne]\n"); return 2; }
    std::FILE* f = std::fopen(argv[1], "rb");
    if (!f) { std::fprintf(stderr, "Fichier illisible : %s\n", argv[1]); return 2; }
    std::vector<unsigned char> octets;
    unsigned char bloc[65536];
    for (size_t n; (n = std::fread(bloc, 1, sizeof bloc, f)) > 0;) octets.insert(octets.end(), bloc, bloc + n);
    std::fclose(f);
    if (octets.size() < 44 || std::memcmp(octets.data(), "RIFF", 4) || std::memcmp(octets.data() + 8, "WAVE", 4)) {
        std::fprintf(stderr, "Ce n'est pas un WAV.\n"); return 2;
    }
    uint32_t taux = 48000; uint16_t voies = 2, bits = 16; size_t debut = 0, taille = 0;
    for (size_t i = 12; i + 8 <= octets.size();) {
        uint32_t n; std::memcpy(&n, &octets[i + 4], 4);
        if (!std::memcmp(&octets[i], "fmt ", 4)) {
            std::memcpy(&voies, &octets[i + 10], 2); std::memcpy(&taux, &octets[i + 12], 4); std::memcpy(&bits, &octets[i + 22], 2);
        } else if (!std::memcmp(&octets[i], "data", 4)) { debut = i + 8; taille = std::min<size_t>(n, octets.size() - debut); break; }
        i += 8 + n + (n & 1);
    }
    if (!debut || bits != 16 || voies < 1) { std::fprintf(stderr, "WAV 16 bits attendu.\n"); return 2; }
    const size_t trames = taille / (2 * voies);
    const double parLigne = argc > 2 ? std::atof(argv[2]) : 5.;
    std::vector<Bande> bandes;
    bandes.emplace_back("grave 30-150", 30., 150., taux);
    bandes.emplace_back("bas-médium 150-600", 150., 600., taux);
    bandes.emplace_back("médium 600-2500", 600., 2500., taux);
    bandes.emplace_back("aigu 2500-8000", 2500., 8000., taux);
    bandes.emplace_back("brillant 8000-16000", 8000., 16000., taux);
    double crete = 0, somme = 0, sommeLigne = 0;
    size_t pleins = 0, forts = 0, suite = 0, silence = 0;
    const size_t fenetre = size_t(.4 * taux);
    std::vector<double> carres(trames);
    struct Ligne { double total; double b[5]; };
    std::vector<Ligne> lignes;
    const size_t pasLigne = std::max<size_t>(1, size_t(parLigne * taux));
    for (size_t t = 0; t < trames; ++t) {
        double mono = 0, carre = 0; bool muet = true;
        for (int v = 0; v < voies; ++v) {
            int16_t s; std::memcpy(&s, &octets[debut + (t * voies + v) * 2], 2);
            const double x = s / 32768.;
            crete = std::max(crete, std::fabs(x)); carre += x * x; mono += x;
            pleins += std::abs(int(s)) >= 32735; forts += std::fabs(x) > .8;
            muet = muet && std::fabs(x) < .001;
        }
        carre /= voies; mono /= voies;
        somme += carre; sommeLigne += carre; carres[t] = carre;
        if (muet) { ++suite; silence = std::max(silence, suite); } else suite = 0;
        for (auto& b : bandes) { const double y = b.pas(mono); b.somme += y * y; b.ligne += y * y; }
        if ((t + 1) % pasLigne == 0 || t + 1 == trames) {
            const double n = double((t % pasLigne) + 1);
            Ligne l{dB(sommeLigne / n), {}};
            for (size_t i = 0; i < 5; ++i) { l.b[i] = dB(bandes[i].ligne / n); bandes[i].ligne = 0; }
            lignes.push_back(l); sommeLigne = 0;
        }
    }
    double faible = 1e9, courant = 0;
    for (size_t t = 0; t < trames; ++t) {
        courant += carres[t];
        if (t >= fenetre) courant -= carres[t - fenetre];
        if (t + 1 >= fenetre) faible = std::min(faible, courant / double(fenetre));
    }
    const double duree = double(trames) / taux;
    std::printf("%s\n", argv[1]);
    std::printf("  durée %.1f s, %u Hz, %u voies\n", duree, taux, unsigned(voies));
    std::printf("  crête %.3f (%.1f dB), niveau moyen %.1f dB, échantillons pleins %zu, au-dessus de 0,8 : %zu\n",
        crete, 20 * std::log10(crete + 1e-9), dB(somme / double(std::max<size_t>(1, trames))), pleins, forts);
    std::printf("  plus long silence (sous -60 dB) %.2f s, fenêtre de 0,4 s la plus faible %.1f dB\n",
        double(silence) / taux, faible > 1e8 ? -120. : dB(faible));
    std::printf("  énergie par bande, sur tout le fichier (voies mélangées) :\n");
    for (const auto& b : bandes) std::printf("    %-20s Hz : %6.1f dB\n", b.nom, dB(b.somme / double(std::max<size_t>(1, trames))));
    std::printf("  par tranche de %.0f s : début | total | grave | bas-médium | médium | aigu | brillant (dB)\n", parLigne);
    for (size_t i = 0; i < lignes.size(); ++i)
        std::printf("    %5.0f s | %6.1f | %6.1f | %6.1f | %6.1f | %6.1f | %6.1f\n", double(i) * parLigne, lignes[i].total,
            lignes[i].b[0], lignes[i].b[1], lignes[i].b[2], lignes[i].b[3], lignes[i].b[4]);
    return 0;
}
