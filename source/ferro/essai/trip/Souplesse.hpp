// Deux règles sans dépendance (ni Metal, ni jeu), essayées à part par tests/Souplesse.cpp :
//   souplesse::Regle   l'image souple : combien de pixels dessiner pour que le jeu reste fluide ;
//   souplesse::Pannes  la carte graphique rend des erreurs : continuer, ou s'arrêter proprement.
#pragma once
#include <algorithm>
#include <array>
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
inline std::vector<Taille> marches(Taille haut) {
    std::vector<Taille> m{haut};
    const double part = kPlancher / std::max(1., haut.pixels());
    if (part >= 1. - .5 * kPasDeMarche) return m; // une petite fenêtre est déjà au plancher
    // Un rien sous 15 % : l'arrondi à deux pixels ne doit pas faire passer la marche au-dessus.
    const int n = int(std::ceil(std::log(part) / std::log(1. - kPasDeMarche + .004)));
    for (int i = 1; i <= n; ++i) {
        const double k = std::sqrt(std::pow(part, double(i) / n));
        const auto pair = [k](unsigned long x) { return std::max(2ul, 2ul * (unsigned long)(double(x) * k * .5 + .5)); };
        m.push_back({pair(haut.largeur), pair(haut.hauteur)});
    }
    return m;
}

// --- La règle. Elle ne connaît que les images en retard : à la cadence de l'écran, macOS ralentit la carte
// graphique pour finir juste à temps, donc le temps de carte ne dit pas la marge qui reste. Cible : moins de 2 %.
//   retards serrés   quatre parmi les dix dernières images : la carte est débordée, une marche de moins tout de suite ;
//   retards rares    sept parmi les trois cents dernières (2,3 %) : une marche de moins. En dessous, rien : un autre
//                    programme prend la carte par moments, et baisser n'y changerait rien (mesuré en Prisme avec trois
//                    autres rendus : 1,7 % au plafond, 1,9 % quatre marches et demie plus bas) ;
//   baisser doit servir : trois marches plus bas, si les retards rares n'ont pas reculé de 40 %, on revient d'où l'on
//                    est parti, et pendant une demi-minute (puis une, puis deux) seuls les retards serrés comptent ;
//   remonter         quatre secondes à cette marche, avec quatre retards au plus dans les quatre dernières (1,7 %) : une marche de plus ;
//   remontée ratée   (elle ne tient pas cinq secondes) : on redescend et l'attente double, une minute au plus ; elle
//                    revient à quatre secondes quand une remontée tient.
// Celui qui l'appelle ne lui donne pour retards que ceux que des pixels en moins éviteraient (Solidite.mm).
constexpr int kProches = 10, kSerres = 4, kLongues = 300, kRares = 7, kCalme = 240, kPermis = 4, kPreuve = 3;
constexpr double kAttente = 4., kAttenteMax = 60., kEpreuve = 5., kSilence = 1., kRecul = .6, kTreve = 30., kTreveMax = 120.;

class Regle {
public:
    // Nouvelle échelle de marches (la fenêtre a changé) : la marche courante est gardée tant qu'elle existe.
    void echelle(int nombre) { derniere_ = std::max(0, nombre - 1); marche_ = std::min(marche_, derniere_); origine_ = -1; oublier(); }
    int marche() const { return marche_; }
    int derniere() const { return derniere_; }
    double attente() const { return attente_; }
    unsigned changements() const { return changements_; }
    bool treve(double t) const { return t < treve_; } // les retards rares ne comptent pas en ce moment
    // Début de partie, reprise, fenêtre qui change : on ne juge rien pendant une seconde.
    void silence(double t, double duree = kSilence) { calme_ = std::max(calme_, t + duree); oublier(); }
    // Une image affichée : l'instant (secondes), en retard ou non, la marche à laquelle elle a été dessinée.
    // Rend vrai quand la marche change.
    bool image(double t, bool retard, int dessinee) {
        if (!derniere_ || dessinee != marche_) return false; // dessinée avant le dernier changement
        if (t < calme_) return false;
        if (depuis_ < 0.) depuis_ = t;
        if (epreuve_ >= 0. && t - epreuve_ >= kEpreuve) { epreuve_ = -1.; attente_ = kAttente; }
        histoire_[size_t(vues_++ % kLongues)] = retard;
        if (retard && derniers(kProches) >= kSerres) { origine_ = -1; serres_ = t; return descendre(t); }
        if (retard && !treve(t) && derniers(kLongues) >= kRares) return douter(t);
        if (marche_ > 0 && t - std::max(depuis_, serres_) >= attente_ && (treve(t) || derniers(kCalme) <= kPermis)) {
            if (!treve(t)) { origine_ = -1; dureeTreve_ = kTreve; }
            poser(marche_ - 1, t); epreuve_ = t;
            return true;
        }
        return false;
    }

private:
    int marche_ = 0, derniere_ = 0;
    unsigned changements_ = 0;
    double depuis_ = -1., calme_ = -1., serres_ = -1., epreuve_ = -1., attente_ = kAttente; // epreuve_ : heure de la dernière remontée, tant qu'elle peut rater
    long vues_ = 0;                                                          // images à cette marche
    std::array<bool, size_t(kLongues)> histoire_{};
    int origine_ = -1; double part_ = 0.;                                    // d'où l'on descend pour des retards rares, et leur part là-haut
    double treve_ = -1., dureeTreve_ = kTreve;

    int derniers(int n) const {
        int r = 0;
        for (long i = std::max(0l, vues_ - n); i < vues_; ++i) r += histoire_[size_t(i % kLongues)];
        return r;
    }
    void oublier() { vues_ = 0; depuis_ = serres_ = epreuve_ = -1.; }
    bool poser(int m, double t) { oublier(); marche_ = m; depuis_ = t; ++changements_; return true; }
    bool descendre(double t) {
        if (marche_ == derniere_) return false; // au plancher : rien de plus à céder
        if (epreuve_ >= 0.) attente_ = std::min(kAttenteMax, 2. * attente_);
        return poser(marche_ + 1, t);
    }
    bool douter(double t) {
        const double part = double(kRares) / double(std::min(vues_, long(kLongues)));
        if (origine_ < 0 || marche_ < origine_) { origine_ = marche_; part_ = part; }
        else if (marche_ - origine_ >= kPreuve || marche_ == derniere_) {
            if (marche_ == origine_ || part > kRecul * part_) {
                const int retour = origine_;
                origine_ = -1; treve_ = t + dureeTreve_; dureeTreve_ = std::min(kTreveMax, 2. * dureeTreve_);
                if (retour == marche_) { vues_ = 0; return false; }
                return poser(retour, t);
            }
            origine_ = marche_; part_ = part; // cela a servi : on continue depuis ici
        }
        return descendre(t);
    }
};

// --- Les pannes. Une erreur isolée de la carte graphique ne ferme plus le jeu : on saute l'image. Il ne
// s'arrête qu'après trois secondes d'erreurs sans une seule image réussie. Un écart de plus d'une seconde entre
// deux erreurs (fenêtre cachée, carte figée) compte pour une seconde : il faut donc au moins quatre images perdues.
constexpr double kPatience = 3.;
class Pannes {
public:
    void image(double t, bool reussie) {
        if (reussie) { suite_ = 0; duree_ = 0.; return; }
        if (suite_) duree_ += std::clamp(t - derniere_, 0., 1.);
        derniere_ = t; ++suite_; ++total_;
    }
    bool abandon() const { return duree_ >= kPatience; }
    unsigned suite() const { return suite_; } // erreurs d'affilée
    unsigned total() const { return total_; }
private:
    unsigned suite_ = 0, total_ = 0;
    double duree_ = 0., derniere_ = 0.;
};

} // namespace souplesse
