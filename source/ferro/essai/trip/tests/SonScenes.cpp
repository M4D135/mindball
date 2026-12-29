// Les sons autour des trips, sans haut-parleur : chaque salle, chaque gardien, chaque trouvaille,
// chez lui la nuit et au petit jour. Joués par le vrai moteur (son/Moteur.hpp), écrits en WAV, mesurés.
// xcrun clang++ -std=c++20 -O2 tests/SonScenes.cpp "$out/semis/libsemis.a" -framework Foundation -framework AudioToolbox -o essai && ./essai <dossier> [début de nom]
#include "../son/Moteur.hpp"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <vector>
using namespace tripson;
namespace {
constexpr int kMesure = 82286; constexpr float kSortie = .51f; // l'unité des voix, une fois à la sortie du jeu
const char* dossier = nullptr; const char* seul = ""; int echecs = 0;
struct Banc {
    std::unique_ptr<Moteur> m = std::make_unique<Moteur>(); std::vector<float> pcm; double pire = 0; bool sale = false;
    // Une musique de jeu de remplacement : une basse, un accord, un temps marqué.
    Stereo fond(int t) const {
        const float s = float(t % 20572) / kFe, a = float(kRacine[(t / kMesure) & 3]); float x = 0;
        for (int k = 0; k < 3; ++k) { const float f = hz(a + 12.f + float(k == 1 ? 3 : k == 2 ? 7 : 0)); x += .05f * std::sin(kTau * std::fmod(f * float(t) / kFe, 1.f)); }
        x += .16f * std::exp(-9.f * s) * std::sin(kTau * 52.f * s) + .03f * std::exp(-30.f * s) * std::sin(float(t) * 1.7f); return {x, x};
    }
    void jouer(float secondes, const std::function<void(Moteur&, float)>& pas) {
        const int n = int(secondes * 120.f); const auto t0 = std::chrono::steady_clock::now(); int t = int(pcm.size() / 2);
        for (int i = 0; i < n; ++i) {
            pas(*m, float(i) / 120.f);
            for (int k = 0; k < 400; ++k, ++t) { float mono; const Stereo y = m->pas(t / kMesure, t % kMesure, kMesure, fond(t), mono); sale |= !std::isfinite(y.g) || !std::isfinite(y.d); pcm.push_back(kSortie * y.g); pcm.push_back(kSortie * y.d); }
        }
        pire = std::max(pire, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() / double(secondes));
    }
    void rendre(const char* nom, float bas, float haut) {
        double e = 0, h = 0, lp = 0; float pointe = 0, saut = 0; const size_t n = pcm.size() / 2;
        for (size_t i = 0; i < pcm.size(); ++i) { e += double(pcm[i]) * pcm[i]; pointe = std::max(pointe, std::abs(pcm[i])); if (i > 1) saut = std::max(saut, std::abs(pcm[i] - pcm[i - 2])); }
        for (size_t i = 0; i < n; ++i) { const double x = .5 * (pcm[2 * i] + pcm[2 * i + 1]); lp += .02 * (x - lp); h += (x - lp) * (x - lp); }
        const double db = 10 * std::log10(e / double(pcm.size()) + 1e-12); const bool ok = !sale && pointe < .92f && db > bas && db < haut; echecs += !ok;
        std::printf("%-22s %5.1f dB  sans grave %5.1f  pointe %.2f  saut %.2f  calcul %.1f %%  %s\n", nom, db, 10 * std::log10(h / double(n) + 1e-12), pointe, saut, 100 * pire, ok ? "bon" : "À VOIR");
        if (!dossier) return;
        std::vector<int16_t> s(pcm.size()); for (size_t i = 0; i < s.size(); ++i) s[i] = int16_t(std::clamp(pcm[i], -1.f, 1.f) * 32767.f);
        auto* f = std::fopen((std::string(dossier) + "/" + nom + ".wav").c_str(), "wb"); if (!f) return; const uint32_t o = uint32_t(s.size() * 2), t[] = {0x46464952u, o + 36, 0x45564157u, 0x20746d66u, 16, 0x00020001u, 48000, 192000, 0x00100004u, 0x61746164u, o};
        std::fwrite(t, 1, sizeof t, f); std::fwrite(s.data(), 2, s.size(), f); std::fclose(f);
    }
};
bool voulu(const std::string& n) { return n.rfind(seul, 0) == 0; }
}
int main(int n, char** v) {
    if (n > 1) dossier = v[1]; if (n > 2) seul = v[2];
    const char* genres[] = {"sobre", "prisme", "dub", "enfer"}; const char* lieux[] = {"chambre", "foret", "plage", "bougies", "bain"};
    for (int g = 1; g < 4; ++g) if (const std::string nom = std::string("temoin-") + genres[g]; voulu(nom)) { Banc b; b.jouer(16, [&](Moteur& m, float) { m.etat(g, 3.f, false, 0, false, false, 0); }); b.pcm.erase(b.pcm.begin(), b.pcm.begin() + 48000 * 8); b.rendre(nom.c_str(), -40, 0); }
    for (int s = 0; s < 8; ++s) if (const std::string nom = "salle-" + std::to_string(s); voulu(nom)) {
        Banc b; b.jouer(2, [](Moteur& m, float) { m.etat(1, 3.f, false, 0, false, false); });
        b.jouer(16, [&, dernier = -1](Moteur& m, float t) mutable { m.etat(1, 3.f, false, 0, false, false); m.rencontre(2 + s, t / 15.f); const int k = int(t * 2.f); if (k != dernier) { dernier = k; if (k == 0) m.fait(0, 0, 0); else if (k == 30) m.fait(8, 0, 0); else if (k % 7 == 6) m.fait(6, .3f, 0); else if (k & 1) m.fait(3, .4f, .2f); else m.coup(1, 3, -.3f, .2f, true); } });
        b.jouer(3, [](Moteur& m, float) { m.etat(1, 3.f, false, 0, false, false); m.rencontre(0, 0); }); b.rendre(nom.c_str(), -30, -15); }
    for (int g = 1; g < 4; ++g) if (const std::string nom = std::string("gardien-") + genres[g]; voulu(nom)) {
        Banc b; b.jouer(4, [&](Moteur& m, float) { m.etat(g, 5.f, false, 0, false, false, 0); });
        b.jouer(17, [&, dernier = -1](Moteur& m, float t) mutable { m.etat(g, 5.f, false, 0, false, false, 0); m.rencontre(1, t / 14.f); const int k = int(t * 1.5f); if (k == dernier) return; dernier = k; static constexpr int suite[] = {0, -1, -1, 1, 7, 1, 5, 1, 7, 1, 2, 1, 7, 6, 1, 1, 3, 1, 1, 3, 1, 8, -1, -1, -1, -1}; if (suite[std::min(k, 25)] >= 0) m.fait(suite[k], k & 1 ? .5f : -.4f, 0); });
        b.rendre(nom.c_str(), -30, -13); }
    for (int l = 0; l < 29; ++l) if (l < 16 || l > 19) if (const std::string nom = (l < 10 ? "butin-0" : "butin-") + std::to_string(l); voulu(nom)) {
        Banc b; b.m->etat(1, 2.f, false, 0, false, false); b.jouer(.6f, [](Moteur&, float) {}); b.jouer(2.6f, [&, dernier = -1](Moteur& m, float t) mutable { const int k = l == 20 ? int(t * 8.f) : l == 26 ? int(t * 2.f) : 0; if (k != dernier && k < 9) { dernier = k; m.butin(l, k & 1 ? .3f : -.3f, k); } }); b.rendre(nom.c_str(), -45, -13); }
    for (int s = 0; s < 5; ++s) if (const std::string nom = std::string("nuit-") + lieux[s]; voulu(nom)) {
        Banc b; b.m->ouverture(4.5f / .53f); b.jouer(8.f, [&](Moteur& m, float t) { m.etat(0, 0, false, 0, false, false); m.chezLui(t < 6.4f ? s : -1, false, t); }); b.rendre(nom.c_str(), -45, -15); }
    for (int s = 0; s < 5; ++s) if (const std::string nom = std::string("matin-") + lieux[s]; voulu(nom)) {
        Banc b; b.jouer(3.f, [](Moteur& m, float) { m.etat(1, 5.f, true, 0, false, false); }); b.jouer(38.f, [&](Moteur& m, float t) { m.etat(0, 0, false, 0, false, false); m.chezLui(s, true, t); }); b.rendre(nom.c_str(), -45, -18); }
    std::printf(echecs ? "%d à voir\n" : "Sons : tout passe\n", echecs); return echecs != 0;
}
