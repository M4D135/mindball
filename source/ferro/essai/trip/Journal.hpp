// Le journal de séance : ce que le jeu écrit lui-même d'une vraie partie, en clair, une ligne par information. Ici, ce qui se
// retient, se compte et se met en forme, sans Metal ni Cocoa (essai : tests/Journal.cpp). Le branchement est dans Carnet.hpp.
// Rien de personnel n'y entre : ni nom d'utilisateur, ni chemin. Rien n'est envoyé. La partie et l'image n'en savent rien.
#pragma once
#include "Trip.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

namespace journal {

inline constexpr size_t kTailleMax = 256 * 1024; // octets : un fichier ne les dépasse jamais
inline constexpr size_t kEvenementsMax = 2000;   // au-delà, les plus anciens ne sont plus que comptés
inline constexpr size_t kPeriodesMax = 3000;     // lignes de dix secondes : plus de huit heures
inline constexpr size_t kImmobiles = 6;          // après une minute sans jouer, les lignes de dix secondes n'en font plus qu'une
inline constexpr int kGarder = 50;               // séances gardées
inline constexpr double kCoupure = .25;          // s : plus long sans image, ce n'est pas un retard (Souplesse, Solidite.mm)
inline constexpr std::array<double, 5> kBornes{.017, .020, .025, .0335, .050}; // s : une image manquée fait 33,3 ms

enum class Ecran : int { Lancement, Jeu, Pause, Panneau };
enum class Cause : int { Aucune, Touche, Souris, Manette, PremierPlan, SansPremierPlan };
enum class Sorte : int { Partie, Recommencer, OuvertureRejouee, Objet, Rate, Niveau, Envol, Retour, Atterri, Sobre, Penombre, Lumiere, Fin,
    Panneau, Pause, Reprise, PlanPerdu, Confort, Definition, Marche, Erreur, Coupure, Taille, PleinEcran, Pose, Anneau };

struct Evenement {
    double t = 0, jusqua = 0; // s depuis l'ouverture de la fenêtre
    Sorte sorte{}; int genre = 0; Cause cause{};
    int avant = 0;             // Pose : le genre quitté en plein vol
    unsigned n = 1;           // évènements pareils réunis (erreurs de la carte), ou numéro
    float a = 0, b = 0;
};
struct Periode { // une ligne toutes les dix secondes
    double t = 0, duree = 0, pire = 0, pause = 0, panneau = 0;
    Ecran ecran{}; trip::Phase phase{}; int genre = 0; float niveau = 0, sortie = 1;
    unsigned images = 0, enJeu = 0, tard = 0, tardMac = 0, coupures = 0, changements = 0, erreurs = 0, evenements = 0;
    double allureSomme = 0, allureMoyenne = 0; unsigned allurePas = 0; float allurePointe = 0; // cm/s accumulés, m/s au rendu
    double carte50 = 0, carte95 = 0, cpu50 = 0, cpu95 = 0;
    int marche = 0, chaleur = 0; bool pleine = false;
    bool immobile() const { return duree > 0 && pause + panneau > .98 * duree && !evenements && !erreurs; }
};
struct Chemin { // le couloir : ce que la boule touche, et ce que fait le joueur
    double mouvement = 0;                               // s où il bouge, qu'il appuie ou qu'il finisse sur son élan
    unsigned long long section = 0;                     // la plus lointaine, 1 : la première
    unsigned murs = 0, obstacles = 0, sortiesArene = 0, casses = 0; // demi-tours de la boule ; obstacles cassés
    unsigned renvoisPrise = 0, ratesPrise = 0;          // la première boule qui suit chaque prise d'un objet
    double attentePrise = 0;                            // s de jeu entre la prise et cette boule, au total
    double metres = 0;                                  // mètres parcourus, au bilan de la partie
    double prise = -1;                                  // temps du jeu à la prise ; négatif : aucune boule attendue
    // temps : celui de la partie (jeuTrip().temps). Une pause ne le fait pas avancer.
    void objetPris(double temps) { prise = temps; }
    void boule(double temps, bool ratee) {
        if (prise < 0 || temps < prise) { prise = -1; return; } // temps revenu en arrière : une autre partie
        ++(ratee ? ratesPrise : renvoisPrise); attentePrise += temps - prise; prise = -1;
    }
};
struct EnTete { // remplis par le lancement ; vides : la ligne dit « inconnu »
    std::string version, commit, date, systeme, modele, ecran, vue, pleinEcran, image, horloge, souple, confort;
    double periode = 1. / 60;
    double avant = 0;           // s : du départ du processus à l'ouverture de la fenêtre
    double nuanceurs = -1, pret = -1, premiere = -1; // s : durée de préparation ; la vue du jeu, puis la première image montrée, depuis la fenêtre
    bool ligneMontree = false;
};

inline std::string fr(const char* f, ...) { // nombres écrits à la française ; f ne contient pas d'autre point entre deux chiffres
    char b[600]; va_list a; va_start(a, f); std::vsnprintf(b, sizeof b, f, a); va_end(a);
    std::string s = b;
    for (size_t i = 1; i + 1 < s.size(); ++i) if (s[i] == '.' && std::isdigit((unsigned char)s[i - 1]) && std::isdigit((unsigned char)s[i + 1])) s[i] = ',';
    return s;
}
inline const char* nomGenre(int g) { return g == 1 ? "Prisme" : g == 2 ? "Dub" : g == 3 ? "Enfer" : "sobre"; }
inline const char* nomCause(Cause c, bool pause) {
    switch (c) {
        case Cause::Touche: return "touche";
        case Cause::Souris: return pause ? "bouton" : "clic";
        case Cause::Manette: return "manette";
        case Cause::PremierPlan: return "premier plan perdu";
        case Cause::SansPremierPlan: return "pas de premier plan au lancement";
        default: return "cause inconnue";
    }
}
inline const char* nomChaleur(int c) { return c <= 0 ? "normale" : c == 1 ? "tiède" : c == 2 ? "forte" : "critique"; }

inline std::string dire(const Evenement& e) {
    const auto niveaux = [&] { return fr("niveau %.1f -> %.1f", double(e.a), double(e.b)); };
    std::string s;
    switch (e.sorte) {
        case Sorte::Partie: s = fr("partie n° %u, ouverture", e.n); break;
        case Sorte::Recommencer: s = fr("recommencer (%s), partie n° %u", e.cause == Cause::Touche ? "touche R ou clavier" : nomCause(e.cause, false), e.n); break;
        case Sorte::OuvertureRejouee: s = fr("l'ouverture interrompue est rejouée, partie n° %u", e.n); break;
        case Sorte::Objet: s = std::string("objet pris : ") + nomGenre(e.genre) + ", " + niveaux(); break;
        case Sorte::Rate: s = e.genre ? std::string("raté en ") + nomGenre(e.genre) + ", " + niveaux() : "raté, sobre"; break;
        case Sorte::Niveau: s = std::string("changement de niveau : ") + nomGenre(e.genre) + ", " + niveaux(); break;
        case Sorte::Envol: s = std::string("envol : ") + nomGenre(e.genre); break;
        case Sorte::Retour: s = std::string("fin de l'envol, il redescend : ") + nomGenre(e.genre); break;
        case Sorte::Atterri: s = fr("retour au sobre après l'envol, voyage n° %u", e.n); break;
        case Sorte::Sobre: s = std::string("retour au sobre, trip défait : ") + nomGenre(e.genre); break;
        case Sorte::Penombre: s = "pénombre"; break;
        case Sorte::Lumiere: s = "la lumière revient"; break;
        case Sorte::Fin: s = "fin de la partie, il réintègre son corps"; break;
        case Sorte::Panneau: s = "panneau de fin"; break;
        case Sorte::Pause: s = std::string("pause : ") + nomCause(e.cause, true); break;
        case Sorte::Reprise: s = std::string("reprise : ") + nomCause(e.cause, true); break;
        case Sorte::PlanPerdu: s = "premier plan perdu, le jeu était déjà arrêté ou passait en plein écran"; break;
        case Sorte::Confort: s = e.a > 0 ? "Confort allumé" : "Confort éteint"; break;
        case Sorte::Definition: s = e.a > 0 ? "pleine définition (N)" : "définition normale (N)"; break;
        case Sorte::Marche: s = fr("changement de marche : %.0f -> %.0f", double(e.a), double(e.b)); break;
        case Sorte::Erreur: s = e.n > 1 ? fr("erreurs de la carte : %u images perdues jusqu'à %.1f s", e.n, e.jusqua) : "erreur de la carte : une image perdue"; break;
        case Sorte::Coupure: s = fr("coupure : %.2f s sans image pendant le jeu", double(e.a)); break;
        case Sorte::Taille: s = fr("changement de taille de la fenêtre : %.0f x %.0f points", double(e.a), double(e.b)); break;
        case Sorte::PleinEcran: s = e.a > 0 ? "passage en plein écran" : "sortie du plein écran"; break;
        case Sorte::Pose: s = fr("pris en plein vol : il quitte %s et se pose dans %s, niveau %.1f", nomGenre(e.avant), nomGenre(e.genre), double(e.b)); break;
        case Sorte::Anneau: s = fr("guirlande d'anneaux complète : %u pris en %s, niveau %.1f", e.n, nomGenre(e.genre), double(e.b)); break;
    }
    return fr("%.1f s : ", e.t) + s;
}
inline std::string ou(const Periode& p) {
    using P = trip::Phase;
    if (p.ecran == Ecran::Lancement) return "lancement";
    if (p.ecran == Ecran::Pause) return "pause";
    if (p.ecran == Ecran::Panneau) return "fin (panneau)";
    if (p.sortie < 1.f) return "ouverture";
    switch (p.phase) {
        case P::Montee: return std::string(nomGenre(p.genre)) + fr(" niveau %.1f", double(p.niveau));
        case P::Envol: return std::string("envol ") + nomGenre(p.genre);
        case P::Retour: return std::string("retour ") + nomGenre(p.genre);
        case P::Penombre: return "pénombre";
        case P::Fin: return "fin";
        default: return "sobre";
    }
}
inline std::string dire(const Periode& p, bool plusieurs) {
    auto s = fr("%.1f s : %s ; images présentées %u (en jeu %u) ; en retard %u", p.t, ou(p).c_str(), p.images, p.enJeu, p.tard);
    if (p.tardMac) s += fr(" (partie tard : %u)", p.tardMac);
    s += fr(" ; pire intervalle %.1f ms ; carte %.1f / %.1f ms ; processeur %.1f / %.1f ms ; ", 1000 * p.pire, p.carte50, p.carte95, p.cpu50, p.cpu95);
    s += p.pleine ? "pleine définition" : fr("marche %d, changements %u", p.marche, p.changements);
    s += fr(" ; erreurs de la carte %u ; en pause %.1f s", p.erreurs, p.pause);
    if (p.panneau > .05) s += fr(" ; au panneau de fin %.1f s", p.panneau);
    if (p.coupures) s += fr(" ; coupures %u", p.coupures);
    if (p.allurePas) s += fr(" ; allure moyenne %.1f m/s, pointe %.1f m/s", p.allureMoyenne, double(p.allurePointe));
    s += std::string(" ; chaleur ") + nomChaleur(p.chaleur);
    if (plusieurs) s += fr(" ; cette ligne couvre %.0f s sans jouer", p.duree);
    return s;
}

// Une séance. Tout est appelé du fil du jeu ; l'écriture en reçoit une copie.
class Seance {
public:
    EnTete tete;
    Chemin chemin;
    std::string fermee;  // comment elle a fini ; vide : elle est en cours, ou elle a été coupée net
    std::string dateFin; // heure du dernier enregistrement
    double t0 = 0;       // horloge du Mac à l'ouverture de la fenêtre
    // Écrit par le branchement avant chaque copie : ce que Suivi a compté.
    unsigned montrees = 0, erreurs = 0, suiteErreurs = 0, erreursTextures = 0, sansHeure = 0, sautees = 0;

    explicit Seance(double t = 0) : t0(t), dernier_(t), debutPeriode_(t) { evenements_.reserve(kEvenementsMax + 1); carte_.reserve(1200); cpu_.reserve(1200); }

    // Le temps passe : ce qui vient de s'écouler appartient à la situation d'avant.
    void avancer(double t) {
        const double dt = std::max(0., t - dernier_); dernier_ = std::max(dernier_, t);
        if (ecran_ == Ecran::Jeu) { jouee_ += dt; if (pleine_) tempsPleine_ += dt; else tempsMarche_[size_t(std::clamp(marche_, 0, 9))] += dt; }
        else if (ecran_ == Ecran::Pause) { pause_ += dt; p_.pause += dt; }
        else if (ecran_ == Ecran::Panneau) { panneau_ += dt; p_.panneau += dt; }
        else lancement_ += dt;
    }
    void situation(double t, Ecran e, Cause cause) {
        avancer(t);
        if (e == ecran_) return;
        if (e == Ecran::Pause) noter(t, Sorte::Pause, 0, cause);
        else if (ecran_ == Ecran::Pause && e == Ecran::Jeu) noter(t, Sorte::Reprise, 0, cause);
        else if (e == Ecran::Panneau) noter(t, Sorte::Panneau);
        ecran_ = e;
    }
    Ecran ecran() const { return ecran_; }
    void reglages(double t, bool confort, bool pleine, int marche, unsigned changements, double largeur, double hauteur, bool pleinEcran) {
        if (connus_) {
            if (confort != confort_) noter(t, Sorte::Confort, 0, {}, float(confort));
            if (pleine != pleine_) noter(t, Sorte::Definition, 0, {}, float(pleine));
            if (changements != changements_) {
                p_.changements += changements - changements_; total_.changements += changements - changements_;
                noter(t, Sorte::Marche, 0, {}, float(marche_), float(marche));
            }
            if (largeur != largeur_ || hauteur != hauteur_) {
                // Tirer le bord de la fenêtre change la taille à chaque image : une seule ligne, la dernière taille.
                if (!evenements_.empty() && evenements_.back().sorte == Sorte::Taille && t - t0 - evenements_.back().jusqua < 1.) {
                    auto& e = evenements_.back(); e.a = float(largeur); e.b = float(hauteur); e.jusqua = t - t0;
                } else noter(t, Sorte::Taille, 0, {}, float(largeur), float(hauteur));
            }
            if (pleinEcran != pleinEcran_) noter(t, Sorte::PleinEcran, 0, {}, float(pleinEcran));
        }
        if (pleine != pleine_ || marche != marche_) avancer(t);
        connus_ = true; confort_ = confort; pleine_ = pleine; marche_ = marche; changements_ = changements;
        largeur_ = largeur; hauteur_ = hauteur; pleinEcran_ = pleinEcran;
    }
    // Une image montrée. ecart : depuis la précédente (0 : la première) ; tard, tardMac : le jugement de l'image souple.
    void image(double t, double ecart, double carte, bool enJeu, bool tard, bool tardMac) {
        ++p_.images; ++total_.images; carte_.push_back(1000 * carte);
        if (ecart <= 0 || !enJeu) return;
        p_.pire = std::max(p_.pire, ecart); total_.pire = std::max(total_.pire, ecart);
        if (ecart > kCoupure) { ++p_.coupures; ++total_.coupures; noter(t, Sorte::Coupure, 0, {}, float(ecart)); return; }
        ++p_.enJeu; ++total_.enJeu; p_.tard += tard; total_.tard += tard; p_.tardMac += tardMac; total_.tardMac += tardMac;
        size_t k = 0; while (k < kBornes.size() && ecart > kBornes[k]) ++k;
        ++repartition_[k];
    }
    void processeur(double s) { cpu_.push_back(1000 * s); }
    void perdues(double t, unsigned total) { // erreurs de la carte depuis le début
        if (total <= erreursVues_) return;
        const unsigned n = total - erreursVues_; erreursVues_ = total; p_.erreurs += n;
        // Les pannes viennent souvent en rafale : une ligne par rafale (deux secondes de calme la ferment).
        for (size_t i = evenements_.size(), vus = 0; i-- > 0 && vus < 8; ++vus)
            if (auto& e = evenements_[i]; e.sorte == Sorte::Erreur) { if (t - t0 - e.jusqua > 2.) break; e.n += n; e.jusqua = t - t0; return; }
        noter(t, Sorte::Erreur).n = n;
    }
    // --- La partie, à chaque pas du jeu. Ce que le pas a signalé d'abord, puis l'état où il laisse le trip.
    void partie(double t, unsigned numero, Cause cause, bool rejouee) {
        noter(t, rejouee ? Sorte::OuvertureRejouee : numero > 1 ? Sorte::Recommencer : Sorte::Partie, 0, cause).n = numero;
        parties_ = numero; phase_ = trip::Phase::Sobre; genre_ = 0; niveau_ = 0; palier_ = 0; dernierPas_ = -1;
    }
    void objet(double t, int genre, float niveau) { premierTrip_ = true; ++objets_[rang(genre)]; noter(t, Sorte::Objet, genre, {}, niveau_, niveau); niveau_ = niveau; }
    void rate(double t, int genre, float niveau) { ++rates_[rang(genre)]; noter(t, Sorte::Rate, genre, {}, niveau_, niveau); niveau_ = niveau; }
    void renvoi(double t, int genre, float niveau) { (void)t; (void)niveau; ++renvois_[rang(genre)]; }
    void anneau(double t, int genre, float niveau, bool finGuirlande) {
        ++anneauxPris_; ++poussees_; // chaque anneau pris lance une poussée
        if (finGuirlande) noter(t, Sorte::Anneau, genre, {}, 0, niveau).n = 4;
    }
    void anneauManque(double t, int genre, float niveau) { (void)t; (void)genre; (void)niveau; ++anneauxManques_; }
    void allure(double vitesseCmS) { p_.allureSomme += vitesseCmS; ++p_.allurePas; p_.allurePointe = std::max(p_.allurePointe, float(vitesseCmS)); }
    void pas(double t, const trip::Etat& e) {
        using P = trip::Phase;
        const int g = int(e.genre);
        if (dernierPas_ >= 0 && premierTrip_ && !g) sansTrip_ += std::max(0., t - dernierPas_);
        dernierPas_ = t; if (g) premierTrip_ = true;
        if (g) niveauMax_[rang(g)] = std::max(niveauMax_[rang(g)], e.niveau);
        const bool pose = phase_ == P::Envol && e.phase == P::Montee && e.avant != trip::Genre::Aucun;
        if (pose) { auto& ev = noter(t, Sorte::Pose, g, {}, 0, e.niveau); ev.avant = int(e.avant); }
        if (e.palier != palier_ && !pose) {
            paliers_.push_back(t - t0);
            const int gg = g ? g : genre_;
            if (gg) noter(t, Sorte::Niveau, gg, {}, palier_, e.palier);
        }
        palier_ = e.palier;
        if (e.phase != phase_) {
            if (e.phase == P::Envol) { ++envols_[rang(g)]; vols_.push_back(t - t0); noter(t, Sorte::Envol, g); }
            else if (e.phase == P::Retour) noter(t, Sorte::Retour, g);
            else if (phase_ == P::Retour) noter(t, Sorte::Atterri).n = unsigned(e.voyages);
            else if (phase_ == P::Montee) noter(t, Sorte::Sobre, genre_);
            else if (e.phase == P::Penombre) noter(t, Sorte::Penombre);
            else if (phase_ == P::Penombre && e.phase == P::Sobre) noter(t, Sorte::Lumiere);
            if (e.phase == P::Fin) noter(t, Sorte::Fin);
        }
        phase_ = e.phase; niveau_ = e.niveau; if (g) genre_ = g;
        p_.phase = e.phase; p_.genre = g; p_.niveau = e.niveau; p_.sortie = e.sortie;
    }
    void premierPlanPerdu(double t) { noter(t, Sorte::PlanPerdu); }

    // Toutes les dix secondes : la ligne de la période.
    void ligne(double t, int chaleur) {
        avancer(t);
        auto p = p_;
        p.t = t - t0; p.duree = t - debutPeriode_; p.ecran = ecran_; p.marche = marche_; p.pleine = pleine_; p.chaleur = chaleur;
        chaleurMax_ = std::max(chaleurMax_, chaleur);
        p.carte50 = part(carte_, .5); p.carte95 = part(carte_, .95); p.cpu50 = part(cpu_, .5); p.cpu95 = part(cpu_, .95);
        p.allureMoyenne = p.allurePas ? p.allureSomme / double(p.allurePas) / 100. : 0.; p.allurePointe /= 100.f;
        const auto ou = p_; p_ = {}; p_.phase = ou.phase; p_.genre = ou.genre; p_.niveau = ou.niveau; p_.sortie = ou.sortie;
        carte_.clear(); cpu_.clear(); debutPeriode_ = t;
        // Le jeu laissé en pause toute la nuit ne doit pas chasser la partie du fichier.
        size_t calmes = 0;
        while (calmes < periodes_.size() && calmes < kImmobiles && periodes_[periodes_.size() - 1 - calmes].immobile()) ++calmes;
        if (p.immobile() && calmes == kImmobiles) {
            auto& d = periodes_.back();
            d.t = p.t; d.duree += p.duree; d.pause += p.pause; d.panneau += p.panneau; d.images += p.images; d.chaleur = std::max(d.chaleur, chaleur);
            d.allureSomme += p.allureSomme; d.allurePas += p.allurePas; d.allurePointe = std::max(d.allurePointe, p.allurePointe);
            d.allureMoyenne = d.allurePas ? d.allureSomme / double(d.allurePas) / 100. : 0.;
            return;
        }
        periodes_.push_back(p);
        if (periodes_.size() > kPeriodesMax) { periodes_.erase(periodes_.begin(), periodes_.begin() + kPeriodesMax / 10); periodesOubliees_ += kPeriodesMax / 10; }
    }

    // Le fichier entier. Jamais plus de kTailleMax octets : les évènements puis les lignes les plus anciens laissent la place.
    std::string texte() const {
        const double total = dernier_ - t0;
        const auto dit = [](const std::string& s) { return s.empty() ? std::string("inconnu") : s; };
        std::string h = TRIP_NOM " : journal de séance\n";
        const auto l = [&h](const std::string& s) { h += s; h += '\n'; };
        l("version : " + dit(tete.version)); l("commit de la construction : " + dit(tete.commit)); l("début : " + dit(tete.date));
        l("macOS : " + dit(tete.systeme)); l("Mac : " + dit(tete.modele)); l("écran : " + dit(tete.ecran));
        l("vue du jeu au départ : " + dit(tete.vue)); l("plein écran au départ : " + dit(tete.pleinEcran));
        l("image du jeu au plafond : " + dit(tete.image)); l("image souple : " + dit(tete.souple)); l("Confort au départ : " + dit(tete.confort));
        l("instants : en secondes depuis l'ouverture de la fenêtre");
        l(fr("image en retard : pendant le jeu, montrée plus de %.1f ms après la précédente (une fois et demie la période de l'écran), la mesure de l'image souple ; « partie tard » : le Mac était occupé, moins de pixels n'y changerait rien", 1500 * tete.periode));
        l("heure d'affichage : " + dit(tete.horloge));
        l("carte et processeur : médiane / 95 % des images, en millisecondes");
        l("séance sans ligne « fin de la séance » : elle est en cours, ou le jeu a été coupé net");
        h += "\n[lancement]\n";
        l(tete.premiere >= 0 ? fr("du départ du processus à la première image du jeu : %.2f s", tete.avant + tete.premiere) : "du départ du processus à la première image du jeu : pas encore d'image");
        l(fr("du départ du processus à la fenêtre : %.2f s", tete.avant));
        l(tete.nuanceurs >= 0 ? fr("préparation des nuanceurs : %.2f s", tete.nuanceurs) : "préparation des nuanceurs : pas finie");
        l(std::string("ligne d'attente montrée : ") + (tete.ligneMontree ? "oui" : "non"));
        h += "\n[bilan]\n";
        l("dernier enregistrement : " + dit(dateFin));
        l(fr("durée totale : %.1f s", total)); l(fr("durée jouée : %.1f s", jouee_)); l(fr("durée en pause : %.1f s", pause_));
        l(fr("durée au panneau de fin : %.1f s", panneau_)); l(fr("durée du lancement : %.1f s", lancement_)); l(fr("parties : %u", parties_));
        for (int g = 1; g < 4; ++g)
            l(std::string(nomGenre(g)) + fr(" : objets pris %u, plus haut niveau %.1f, envols %u, renvois %u, ratés %u",
                objets_[rang(g)], double(niveauMax_[rang(g)]), envols_[rang(g)], renvois_[rang(g)], rates_[rang(g)]));
        {
            std::string v = fr("vols : %zu", vols_.size());
            if (vols_.size() >= 2) {
                v += ", écarts entre deux vols :";
                for (size_t i = 1; i < vols_.size(); ++i) v += fr("%s %.1f s", i > 1 ? ";" : "", vols_[i] - vols_[i - 1]);
            } else if (vols_.size() == 1) v += ", aucun écart entre deux vols";
            l(v);
            if (paliers_.size() >= 2) {
                std::vector<double> ecarts; for (size_t i = 1; i < paliers_.size(); ++i) ecarts.push_back(paliers_[i] - paliers_[i - 1]);
                std::sort(ecarts.begin(), ecarts.end());
                const double med = ecarts.size() % 2 ? ecarts[ecarts.size() / 2] : (ecarts[ecarts.size() / 2 - 1] + ecarts[ecarts.size() / 2]) / 2.;
                l(fr("changements de niveau : %zu, écart médian %.1f s", paliers_.size(), med));
            } else l(fr("changements de niveau : %zu, pas d'écart", paliers_.size()));
            l(fr("anneaux : %u pris, %u manqués, %u poussées", anneauxPris_, anneauxManques_, poussees_));
            const unsigned venus = anneauxPris_ + anneauxManques_;
            l(fr("anneaux pris sur anneaux venus : %u sur %u (%.1f %%)", anneauxPris_, venus, venus ? 100. * anneauxPris_ / venus : 0.));
            l(fr("mètres parcourus : %.1f m", chemin.metres));
            l(fr("secondes sans trip après le premier : %.1f s", sansTrip_));
        }
        const unsigned rv = renvois_[0] + renvois_[1] + renvois_[2] + renvois_[3], rt = rates_[0] + rates_[1] + rates_[2] + rates_[3];
        l(fr("sobre : renvois %u, ratés %u", renvois_[0], rates_[0]));
        l(fr("renvois : %u", rv)); l(fr("ratés : %u", rt)); l(fr("boules renvoyées : %.1f %%", rv + rt ? 100. * rv / (rv + rt) : 0.));
        const unsigned apres = chemin.renvoisPrise + chemin.ratesPrise;
        l(fr("première boule après une prise : renvoyée %u, ratée %u", chemin.renvoisPrise, chemin.ratesPrise) + (apres ? fr(", arrivée %.1f s après en moyenne", chemin.attentePrise / apres) : ""));
        l(fr("demi-tours de la boule : mur %u, obstacle %u, tirs sortis de l’arène %u", chemin.murs, chemin.obstacles, chemin.sortiesArene));
        l(fr("obstacles cassés : %u", chemin.casses));
        l(fr("temps en mouvement : %.0f s", chemin.mouvement)); l(fr("section la plus lointaine : %llu", chemin.section));
        l(fr("images présentées : %u, dont %u pendant le jeu", std::max(montrees, total_.images), total_.enJeu));
        l(fr("images en retard : %u (%.2f %% des images du jeu), dont parties tard %u", total_.tard, 100. * total_.tard / std::max(1u, total_.enJeu), total_.tardMac));
        l(fr("pire intervalle pendant le jeu : %.1f ms", 1000 * total_.pire));
        l(fr("intervalles pendant le jeu : jusqu'à 17 ms %u ; 20 ms %u ; 25 ms %u ; 33,5 ms %u ; 50 ms %u ; au-delà %u",
            repartition_[0], repartition_[1], repartition_[2], repartition_[3], repartition_[4], repartition_[5]));
        l(fr("coupures de plus d'un quart de seconde pendant le jeu, hors du compte des retards : %u", total_.coupures));
        l(fr("tours d'écran sans dessin, la carte n'avait pas fini les images d'avant : %u", sautees));
        l(fr("images dont l'écran n'a pas dit l'heure : %u", sansHeure));
        {
            std::string m = "temps de jeu à chaque marche :"; bool vide = true;
            for (size_t i = 0; i < tempsMarche_.size(); ++i) if (tempsMarche_[i] > 0) { m += fr("%s marche %zu %.1f s", vide ? "" : " ;", i, tempsMarche_[i]); vide = false; }
            if (tempsPleine_ > 0) { m += fr("%s pleine définition %.1f s", vide ? "" : " ;", tempsPleine_); vide = false; }
            l(vide ? m + " rien" : m);
        }
        l(fr("changements de marche : %u", total_.changements));
        l(fr("erreurs de la carte : %u images perdues, plus longue série %u ; textures à refaire %u", erreurs, suiteErreurs, erreursTextures));
        l(std::string("chaleur du Mac au pire : ") + nomChaleur(chaleurMax_));

        const std::string fin = fermee.empty() ? "" : "\nfin de la séance : " + fermee + ", " + dit(dateFin) + "\n";
        std::vector<std::string> lp, le; size_t np = 0, ne = 0;
        for (const auto& p : periodes_) { lp.push_back(dire(p, p.duree > 15.) + "\n"); np += lp.back().size(); }
        for (const auto& e : evenements_) { le.push_back(dire(e) + "\n"); ne += le.back().size(); }
        const size_t reste = kTailleMax - std::min(kTailleMax, h.size() + fin.size() + 600);
        const size_t pourP = std::min(np, std::max(reste / 2, reste - std::min(reste, ne)));
        const auto derniers = [](const std::vector<std::string>& v, size_t place, size_t& oublies) {
            size_t k = v.size(), n = 0;
            while (k > 0 && n + v[k - 1].size() <= place) n += v[--k].size();
            oublies += k;
            std::string s; s.reserve(n); for (; k < v.size(); ++k) s += v[k];
            return s;
        };
        size_t op = periodesOubliees_, oe = evenementsOublies_;
        const auto tp = derniers(lp, pourP, op), te = derniers(le, reste - std::min(reste, tp.size()), oe);
        h += "\n[toutes les dix secondes]\n";
        if (op) l(fr("lignes plus anciennes, comptées seulement dans le bilan : %zu", op));
        h += tp;
        h += "\n[évènements]\n";
        if (oe) l(fr("évènements plus anciens, non détaillés : %zu", oe));
        return h + te + fin;
    }
    const std::vector<Evenement>& evenements() const { return evenements_; }

private:
    static size_t rang(int g) { return size_t(std::clamp(g, 0, 3)); }
    static double part(std::vector<double>& v, double q) {
        if (v.empty()) return 0.;
        const auto k = v.begin() + long(std::min(v.size() - 1, size_t(q * double(v.size()))));
        std::nth_element(v.begin(), k, v.end()); return *k;
    }
    Evenement& noter(double t, Sorte s, int genre = 0, Cause c = {}, float a = 0, float b = 0) {
        if (evenements_.size() >= kEvenementsMax) { evenements_.erase(evenements_.begin(), evenements_.begin() + kEvenementsMax / 10); evenementsOublies_ += kEvenementsMax / 10; }
        ++p_.evenements;
        evenements_.push_back({t - t0, t - t0, s, genre, c, 0, 1, a, b});
        return evenements_.back();
    }

    double dernier_ = 0, debutPeriode_ = 0;
    Ecran ecran_ = Ecran::Lancement;
    double jouee_ = 0, pause_ = 0, panneau_ = 0, lancement_ = 0, tempsPleine_ = 0;
    std::array<double, 10> tempsMarche_{};
    bool connus_ = false, confort_ = false, pleine_ = false, pleinEcran_ = false;
    int marche_ = 0; unsigned changements_ = 0; double largeur_ = 0, hauteur_ = 0;
    Periode p_, total_; // total_ : seulement les comptes d'images
    std::array<unsigned, 6> repartition_{};
    std::vector<double> carte_, cpu_;
    unsigned erreursVues_ = 0; int chaleurMax_ = 0;
    trip::Phase phase_{}; int genre_ = 0; float niveau_ = 0; float palier_ = 0;
    double dernierPas_ = -1, sansTrip_ = 0; bool premierTrip_ = false;
    std::vector<double> vols_, paliers_;
    unsigned anneauxPris_ = 0, anneauxManques_ = 0, poussees_ = 0;
    unsigned parties_ = 0;
    std::array<unsigned, 4> objets_{}, envols_{}, renvois_{}, rates_{}; // par trip, 0 : sobre
    std::array<float, 4> niveauMax_{};
    std::vector<Periode> periodes_; size_t periodesOubliees_ = 0;
    std::vector<Evenement> evenements_; size_t evenementsOublies_ = 0;
};

// --- Le fichier. Écrit à côté puis renommé : on ne lit jamais un fichier à moitié écrit. Toutes ces fonctions se taisent si le disque refuse.
inline bool estSeance(const std::string& n) { // seance-AAAAMMJJ-HHMMSS.txt
    if (n.size() != 26 || n.compare(0, 7, "seance-") || n.compare(22, 4, ".txt") || n[15] != '-') return false;
    for (size_t i = 7; i < 22; ++i) if (i != 15 && !std::isdigit((unsigned char)n[i])) return false;
    return true;
}
inline bool ecrire(const std::filesystem::path& dossier, const std::string& nom, const std::string& texte) {
    std::error_code e;
    std::filesystem::create_directories(dossier, e);
    const auto provisoire = dossier / ("." + nom + ".tmp");
    FILE* f = std::fopen(provisoire.c_str(), "w");
    if (!f) return false;
    const bool ecrit = std::fwrite(texte.data(), 1, texte.size(), f) == texte.size();
    const bool ferme = std::fclose(f) == 0;
    if (ecrit && ferme) { std::filesystem::rename(provisoire, dossier / nom, e); if (!e) return true; }
    std::filesystem::remove(provisoire, e);
    return false;
}
// Garde les plus récentes, d'après leur nom ; efface aussi les restes provisoires d'un jeu coupé pendant l'écriture. Ne touche à rien d'autre.
inline void ranger(const std::filesystem::path& dossier, const std::string& courante, int garder = kGarder) {
    std::error_code e; std::vector<std::string> noms;
    for (std::filesystem::directory_iterator i(dossier, e), fin; !e && i != fin; i.increment(e)) {
        const auto n = i->path().filename().string();
        if (estSeance(n)) noms.push_back(n);
        else if (n.size() == 31 && n[0] == '.' && n.compare(27, 4, ".tmp") == 0 && estSeance(n.substr(1, 26)) && n.substr(1, 26) != courante) {
            std::error_code r; std::filesystem::remove(i->path(), r);
        }
    }
    std::sort(noms.begin(), noms.end());
    for (size_t k = 0; k + size_t(garder) < noms.size(); ++k) if (noms[k] != courante) { std::error_code r; std::filesystem::remove(dossier / noms[k], r); }
}

} // namespace journal
