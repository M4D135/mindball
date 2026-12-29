// Interface avec ferro-arcade, deux règles sans dépendance graphique, essayées à part par tests/Souplesse.cpp :
//   souplesse::Regle   l'image souple : combien de pixels dessiner pour que le jeu reste fluide ;
//   souplesse::Pannes  la carte graphique rend des erreurs : continuer, ou s'arrêter proprement.
#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cmath>
#include <vector>

namespace souplesse {

// --- Les marches. La première est l'image plafonnée ; la dernière, environ 0,9 million de pixels. Même rapport
// largeur sur hauteur, nombres pairs (plusieurs passes travaillent à demi-définition), 15 % de pixels au plus par marche.
constexpr double kPlancher = .9e6, kPasDeMarche = .15;
struct Taille {
    unsigned long largeur = 0, hauteur = 0;
    double pixels() const { return double(largeur) * double(hauteur); }
    bool operator==(const Taille& t) const { return largeur == t.largeur && hauteur == t.hauteur; }
};
struct Format { uint32_t largeur, hauteur; };
extern "C" Format ferro_plafonner(uint32_t, uint32_t, bool);
extern "C" size_t ferro_marches(Format, Format*, size_t);
inline std::vector<Taille> marches(Taille haut) {
    const Format h{uint32_t(haut.largeur), uint32_t(haut.hauteur)};
    std::vector<Format> brut(ferro_marches(h,nullptr,0));
    ferro_marches(h,brut.data(),brut.size());
    std::vector<Taille> m;
    m.reserve(brut.size());
    for (auto v:brut) m.push_back({v.largeur,v.hauteur});
    return m;
}

// Les transitions, seuils et mesures sont dans ferro-arcade, module souplesse.
constexpr double kAttente = 4., kAttenteMax = 60., kSilence = 1.;
class Regle;
class Pannes;
extern "C" {
    void ferro_regle_initialiser(Regle&);
    void ferro_regle_echelle(Regle&, int64_t);
    int64_t ferro_regle_marche(const Regle&);
    int64_t ferro_regle_derniere(const Regle&);
    double ferro_regle_attente(const Regle&);
    unsigned ferro_regle_changements(const Regle&);
    bool ferro_regle_treve(const Regle&, double);
    void ferro_regle_silence_duree(Regle&, double, double);
    bool ferro_regle_image(Regle&, double, bool, int64_t);
    void ferro_pannes_image(Pannes&, double, bool);
    bool ferro_pannes_abandon(const Pannes&);
    unsigned ferro_pannes_suite(const Pannes&);
    unsigned ferro_pannes_total(const Pannes&);
}
class alignas(8) Regle {
    std::byte etat[408];
public:
    Regle() { ferro_regle_initialiser(*this); }
    void echelle(int nombre) { ferro_regle_echelle(*this,nombre); }
    int marche() const { return int(ferro_regle_marche(*this)); }
    int derniere() const { return int(ferro_regle_derniere(*this)); }
    double attente() const { return ferro_regle_attente(*this); }
    unsigned changements() const { return ferro_regle_changements(*this); }
    bool treve(double t) const { return ferro_regle_treve(*this,t); }
    void silence(double t, double duree = kSilence) { ferro_regle_silence_duree(*this,t,duree); }
    bool image(double t, bool retard, int dessinee) { return ferro_regle_image(*this,t,retard,dessinee); }
};
class alignas(8) Pannes {
    std::byte etat[24]{};
public:
    void image(double t, bool reussie) { ferro_pannes_image(*this,t,reussie); }
    bool abandon() const { return ferro_pannes_abandon(*this); }
    unsigned suite() const { return ferro_pannes_suite(*this); }
    unsigned total() const { return ferro_pannes_total(*this); }
};
static_assert(sizeof(Regle)==408 && sizeof(Pannes)==24 && sizeof(Format)==8);
} // namespace souplesse
