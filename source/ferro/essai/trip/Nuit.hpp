// La nuit : une partie, de 22 h à l'aube. Chaque trip traversé vaut une heure ; huit trips, et il rentre.
// La règle des trips ne change pas : la nuit la regarde, elle ne la modifie pas. Aucune dépendance au moteur ni à AppKit.
#pragma once
#include "Trip.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace nuit {

inline constexpr int kDebut = 22;    // h : l'homme sort de son corps
inline constexpr int kHeures = 8;    // trips traversés, de 22 h à 6 h
inline constexpr int kSouffles = 3;  // reprises après une chute, par nuit

enum class Langue : int { Francais = 0, Anglais = 1, Espagnol = 2 };

struct LieuTraverse { int genre = 0; int variante = 0; }; // trip::Genre en entier, variante du lieu

struct Nuit {
    int heures = 0;                 // heures finies, 0 à kHeures
    float avance = 0;               // avance dans le trip en cours, 0 à 1
    int souffles = kSouffles;       // restants
    bool aube = false;              // huit trips traversés : il rentre dans son corps
    int numero = 1;                 // numéro de la nuit
    std::vector<LieuTraverse> lieux; // lieux traversés, dans l'ordre
    // Suivi interne : la nuit ne redescend jamais dans un même trip.
    int voyagesVu = -1;
    float avancePlafond = 0;
    int genreVu = 0, varianteVu = 0;
    bool lieuVu = false;
};

inline void recommencer(Nuit& n, int numero = 1) {
    n = {}; n.numero = numero; n.souffles = kSouffles;
}

// Une heure de plus quand `voyages` augmente ; l'avance repart de 0. À appeler à chaque pas.
inline void suivre(Nuit& n, const trip::Etat& e) {
    if (n.aube) return;
    if (e.voyages < n.voyagesVu) { n.voyagesVu = e.voyages; n.heures = 0; n.avance = 0; n.avancePlafond = 0; n.lieuVu = false; }
    if (n.voyagesVu < 0) n.voyagesVu = e.voyages;
    if (e.voyages > n.voyagesVu) {
        if (n.lieuVu) n.lieux.push_back({n.genreVu, n.varianteVu});
        n.heures = std::min(kHeures, e.voyages);
        n.avance = 0; n.avancePlafond = 0; n.lieuVu = false;
        n.voyagesVu = e.voyages;
    } else n.heures = std::max(n.heures, std::min(kHeures, e.voyages));
    const bool envolFini = e.phase == trip::Phase::Fin && e.envol >= 1.f && e.palier >= trip::kSommet && e.genre != trip::Genre::Aucun;
    if (envolFini) {
        if (!n.lieuVu && e.genre != trip::Genre::Aucun) { n.genreVu = int(e.genre); n.varianteVu = e.variante; n.lieuVu = true; }
        if (n.lieuVu) { n.lieux.push_back({n.genreVu, n.varianteVu}); n.lieuVu = false; }
        n.heures = kHeures; n.avance = 1; n.avancePlafond = 1; n.aube = true; return;
    }
    if (e.genre != trip::Genre::Aucun && (e.phase == trip::Phase::Montee || e.phase == trip::Phase::Envol)) {
        n.genreVu = int(e.genre); n.varianteVu = e.variante; n.lieuVu = true;
    }
    if (e.phase == trip::Phase::Envol) n.avancePlafond = 1;
    else if (e.phase == trip::Phase::Montee && e.genre != trip::Genre::Aucun) {
        const float depart = e.voyages == 0 ? 1.f : trip::kNiveauPose;
        n.avancePlafond = std::max(n.avancePlafond, std::clamp((e.palier - depart + e.elan) / (trip::kSommet - depart), 0.f, 1.f));
    }
    n.avance = n.avancePlafond;
}

// Minutes écoulées depuis 22 h, de 0 à 480.
inline int minutes(const Nuit& n) {
    if (n.aube) return kHeures * 60;
    return std::clamp(n.heures * 60 + int(std::lround(n.avance * 60.f)), 0, kHeures * 60);
}

// « 3 h 40 », « 22 h » ; « 3:40 AM » ; « 3:40 ».
inline std::string heure(int minutes, Langue langue) {
    minutes = std::clamp(minutes, 0, kHeures * 60);
    const int h24 = (kDebut + minutes / 60) % 24, m = minutes % 60;
    char b[32];
    switch (langue) {
        case Langue::Anglais: {
            int h = h24 % 12; if (!h) h = 12;
            std::snprintf(b, sizeof b, "%d:%02d %s", h, m, h24 < 12 ? "AM" : "PM"); return b;
        }
        case Langue::Espagnol: std::snprintf(b, sizeof b, "%d:%02d", h24, m); return b;
        default: std::snprintf(b, sizeof b, m ? "%d h %02d" : "%d h", h24, m); return b;
    }
}
inline std::string heure(int minutes, int langue) { return heure(minutes, Langue(std::clamp(langue, 0, 2))); }

// La boule va plus vite à chaque nuit déjà gagnée, au plus 24 %.
inline float bonusNuit(int nuitsGagnees) { return 1.f + std::min(.24f, .06f * float(std::max(0, nuitsGagnees))); }
// Les gardiens et les salles la commencent avec l'aplomb qu'ils n'avaient qu'à la fin de la précédente ; un souffle y coûte plus cher.
inline int rangNuit(int nuitsGagnees) { return std::clamp(nuitsGagnees, 0, 4); }
inline float cherteNuit(int nuitsGagnees) { return 1.f + .35f * float(rangNuit(nuitsGagnees)); }

// Reprise après une chute : à 23 h ou plus, tant qu'il reste un souffle.
inline bool reprendrePossible(const Nuit& n) { return !n.aube && minutes(n) >= 60 && n.souffles > 0; }

// Les onze lieux, en trois langues. Genre : 1 Prisme, 2 Dub, 3 Enfer.
inline const char* nomLieu(int genre, int variante, Langue langue) {
    static const std::array<std::array<const char*, 3>, 11> noms{{
        {"Le palais de cristal", "The Crystal Palace", "El palacio de cristal"},
        {"Le récif", "The Reef", "El arrecife"},
        {"La forêt géante", "The Giant Forest", "El bosque gigante"},
        {"Ceux qui regardent", "The Watchers", "Los que miran"},
        {"Negril, le soir", "Negril at Dusk", "Negril al atardecer"},
        {"Blue Mountains", "Blue Mountains", "Blue Mountains"},
        {"Kingston, la nuit", "Kingston by Night", "Kingston de noche"},
        {"La cabane", "The Shack", "La cabaña"},
        {"La chair", "The Flesh", "La carne"},
        {"La messe noire", "The Black Mass", "La misa negra"},
        {"L'asile", "The Asylum", "El manicomio"},
    }};
    const int base = genre == 1 ? 0 : genre == 2 ? 4 : genre == 3 ? 8 : -1;
    if (base < 0 || variante < 0 || variante >= trip::kTableaux[genre]) return "?";
    return noms[size_t(base + variante)][size_t(std::clamp(int(langue), 0, 2))];
}
inline const char* nomLieu(trip::Genre genre, int variante, Langue langue) { return nomLieu(int(genre), variante, langue); }
inline const char* nomLieu(int genre, int variante, int langue) { return nomLieu(genre, variante, Langue(std::clamp(langue, 0, 2))); }

// Ce qui reste d'une partie à l'autre.
struct Livre {
    int record = -1;       // minutes depuis 22 h ; -1 : aucune partie finie
    int nuits = 0;         // nuits menées jusqu'à l'aube
    int parties = 0;       // parties jouées
    unsigned lieux = 0;    // un bit par lieu, dans l'ordre des genres
    unsigned secrets = 0;  // un bit par clin d'œil trouvé (Secrets.hpp)
    // Le carnet : un bit par chose trouvée une fois. Gardiens et salles : numéros de rencontres/Toutes.hpp ; trouvailles et charmes : Bonus.hpp.
    unsigned gardiens = 0, salles = 0, loots = 0, charmes = 0;
};

inline int indiceLieu(int genre, int variante) {
    const int base = genre == 1 ? 0 : genre == 2 ? 4 : genre == 3 ? 8 : -1;
    return base < 0 || variante < 0 || variante >= trip::kTableaux[genre] ? -1 : base + variante;
}
inline bool decouvert(const Livre& l, int genre, int variante) {
    const int i = indiceLieu(genre, variante); return i >= 0 && (l.lieux >> i & 1u);
}
inline void decouvrir(Livre& l, int genre, int variante) {
    const int i = indiceLieu(genre, variante); if (i >= 0) l.lieux |= 1u << i;
}
inline bool decouvert(const Livre& l, trip::Genre genre, int variante) { return decouvert(l, int(genre), variante); }
inline void decouvrir(Livre& l, trip::Genre genre, int variante) { decouvrir(l, int(genre), variante); }
inline int nombreDecouverts(const Livre& l) { return int(std::popcount(l.lieux)); }
inline int nombreSecrets(const Livre& l) { return int(std::popcount(l.secrets)); }
// Tout le carnet : 11 lieux, 11 gardiens, 16 trouvailles, 12 charmes, 8 salles, 6 clins d'œil.
inline constexpr int kCarnet = 11 + 11 + 16 + 12 + 8 + 6;
inline int nombreCarnet(const Livre& l) {
    return nombreDecouverts(l) + nombreSecrets(l) + int(std::popcount(l.gardiens) + std::popcount(l.salles) + std::popcount(l.loots) + std::popcount(l.charmes));
}

// « clé valeur », écrit dans un fichier voisin puis renommé. Absent, coupé ou faux : livre vide.
inline Livre lire(const std::filesystem::path& chemin) {
    Livre l;
    std::ifstream f(chemin);
    if (!f) return Livre{};
    static constexpr struct { const char* cle; int bits; unsigned Livre::*ou; } enPlus5[]{{"secrets", 6, &Livre::secrets}, {"gardiens", 19, &Livre::gardiens},
        {"salles", 8, &Livre::salles}, {"trouvailles", 16, &Livre::loots}, {"charmes", 12, &Livre::charmes}};
    std::string ligne; int vu = 0; unsigned dejaVu = 0;
    auto entier = [](const std::string& s, long& v) {
        if (s.empty()) return false;
        char* fin = nullptr; v = std::strtol(s.c_str(), &fin, 10);
        return fin && *fin == '\0';
    };
    while (std::getline(f, ligne)) {
        if (ligne.empty()) return Livre{};
        const auto e = ligne.find(' ');
        if (e == std::string::npos) return Livre{};
        const std::string cle = ligne.substr(0, e), val = ligne.substr(e + 1);
        long v; if (!entier(val, v)) return Livre{};
        // Les quatre premières lignes, puis celles qui sont venues après : chacune une fois au plus, dans l'ordre qu'on veut.
        bool enPlus = false;
        for (int i = 0; i < 5; ++i) if (cle == enPlus5[i].cle) {
            if (vu < 4 || (dejaVu >> i & 1u) || v < 0 || v >= 1L << enPlus5[i].bits) return Livre{};
            dejaVu |= 1u << i; l.*enPlus5[i].ou = unsigned(v); enPlus = true;
        }
        if (enPlus) continue;
        if (++vu > 4) return Livre{};
        if (cle == "record") { if (v < -1 || v > kHeures * 60) return Livre{}; l.record = int(v); }
        else if (cle == "nuits") { if (v < 0) return Livre{}; l.nuits = int(v); }
        else if (cle == "parties") { if (v < 0) return Livre{}; l.parties = int(v); }
        else if (cle == "lieux") { if (v < 0 || v >= 1 << 11) return Livre{}; l.lieux = unsigned(v); }
        else return Livre{};
    }
    return vu >= 4 && f.eof() ? l : Livre{};
}
inline bool ecrire(const std::filesystem::path& chemin, const Livre& l) {
    std::error_code err;
    if (chemin.has_parent_path() && !chemin.parent_path().empty()) std::filesystem::create_directories(chemin.parent_path(), err);
    auto provisoire = chemin.parent_path() / ".";
    provisoire += chemin.filename();
    provisoire += ".tmp";
#ifdef _WIN32
    // Garder le chemin en Unicode et les mêmes fins de ligne que sur Mac.
    FILE* f = _wfopen(provisoire.c_str(), L"wb");
#else
    FILE* f = std::fopen(provisoire.c_str(), "w");
#endif
    if (!f) return false;
    char b[320];
    const int n = std::snprintf(b, sizeof b, "record %d\nnuits %d\nparties %d\nlieux %u\nsecrets %u\ngardiens %u\nsalles %u\ntrouvailles %u\ncharmes %u\n",
        l.record, l.nuits, l.parties, l.lieux, l.secrets, l.gardiens, l.salles, l.loots, l.charmes);
    const bool ecrit = n > 0 && std::fwrite(b, 1, size_t(n), f) == size_t(n);
    const bool ferme = std::fclose(f) == 0;
    if (ecrit && ferme) { std::filesystem::rename(provisoire, chemin, err); if (!err) return true; }
    std::filesystem::remove(provisoire, err);
    return false;
}

} // namespace nuit
