// Le journal de séance : ce que le jeu écrit lui-même d'une vraie partie, en clair, une ligne par information. Ici, ce qui se
// retient, se compte et se met en forme, sans Metal ni Cocoa (essai : tests/Journal.cpp). Le branchement est dans Carnet.hpp.
// Rien de personnel n'y entre : ni nom d'utilisateur, ni chemin. Rien n'est envoyé. La partie et l'image n'en savent rien.
#pragma once
#include "Trip.hpp"
#include <algorithm>
#include <array>
#include <memory>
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
struct Chemin { // le couloir : ce que la boule touche, et ce que fait le joueur
    double mouvement = 0;                               // s où il bouge, qu'il appuie ou qu'il finisse sur son élan
    unsigned long long section = 0;                     // la plus lointaine, 1 : la première
    unsigned murs = 0, obstacles = 0, sortiesArene = 0, casses = 0; // demi-tours de la boule ; obstacles cassés
    unsigned renvoisPrise = 0, ratesPrise = 0;          // la première boule qui suit chaque prise d'un objet
    double attentePrise = 0;                            // s de jeu entre la prise et cette boule, au total
    double metres = 0;                                  // mètres parcourus, au bilan de la partie
    double prise = -1;                                  // temps du jeu à la prise ; négatif : aucune boule attendue
    void objetPris(double temps);
    void boule(double temps, bool ratee);
};
static_assert(sizeof(Chemin)==64 && offsetof(Chemin, prise)==56);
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
// Le jeu possède une séance Rust. Une copie autonome part au fil d'écriture.
struct Session;
struct Bilan {
    const char* champs[14];
    double periode, avant, nuanceurs, pret, premiere;
    unsigned montrees, erreurs, suiteErreurs, erreursTextures, sansHeure, sautees;
    bool ligneMontree;
};
static_assert(sizeof(Bilan)==184 && offsetof(Bilan,ligneMontree)==176);
extern "C" {
    Session* trip_journal_creer(double);
    Session* trip_journal_copier(const Session*);
    void trip_journal_liberer(Session*);
    void trip_chemin_objet_pris(Chemin&, double);
    void trip_chemin_boule(Chemin&, double, bool);
    char* trip_journal_texte(const Session*, const Chemin&, const Bilan&);
    void trip_journal_fin_texte(char*);
    bool trip_journal_nom(const char*);
    bool trip_journal_ecrire(const char*,const char*,const char*);
    void trip_journal_ranger(const char*,const char*,int);
    void trip_journal_avancer(Session*,double t);
    void trip_journal_situation(Session*,double t, Ecran e, Cause cause);
    Ecran trip_journal_ecran(const Session*);
    void trip_journal_reglages(Session*,double t, bool confort, bool pleine, int marche, unsigned changements, double largeur, double hauteur, bool pleinEcran);
    void trip_journal_image(Session*,double t, double ecart, double carte, bool enJeu, bool tard, bool tardMac);
    void trip_journal_processeur(Session*,double s);
    void trip_journal_perdues(Session*,double t, unsigned total);
    void trip_journal_partie(Session*,double t, unsigned numero, Cause cause, bool rejouee);
    void trip_journal_objet(Session*,double t, int genre, float niveau);
    void trip_journal_rate(Session*,double t, int genre, float niveau);
    void trip_journal_renvoi(Session*,double t, int genre, float niveau);
    void trip_journal_anneau(Session*,double t, int genre, float niveau, bool finGuirlande);
    void trip_journal_anneau_manque(Session*,double t, int genre, float niveau);
    void trip_journal_allure(Session*,double vitesseCmS);
    void trip_journal_pas(Session*,double t, const trip::Etat& e);
    void trip_journal_premier_plan_perdu(Session*,double t);
    void trip_journal_ligne(Session*,double t, int chaleur);
}
inline void Chemin::objetPris(double t){trip_chemin_objet_pris(*this,t);}
inline void Chemin::boule(double t,bool r){trip_chemin_boule(*this,t,r);}
struct Proprietaire {
    std::unique_ptr<Session,decltype(&trip_journal_liberer)> ptr;
    explicit Proprietaire(double t):ptr(trip_journal_creer(t),trip_journal_liberer){}
    Proprietaire(const Proprietaire& p):ptr(trip_journal_copier(p.get()),trip_journal_liberer){}
    Proprietaire& operator=(const Proprietaire& p){if(this!=&p)ptr.reset(trip_journal_copier(p.get()));return *this;}
    Session* get() const { return ptr.get(); }
};
class Seance {
    Proprietaire session;
public:
    EnTete tete;
    Chemin chemin;
    std::string fermee;  // comment elle a fini ; vide : elle est en cours, ou elle a été coupée net
    std::string dateFin; // heure du dernier enregistrement
    double t0 = 0;       // horloge du Mac à l'ouverture de la fenêtre
    // Écrit par le branchement avant chaque copie : ce que Suivi a compté.
    unsigned montrees = 0, erreurs = 0, suiteErreurs = 0, erreursTextures = 0, sansHeure = 0, sautees = 0;

    explicit Seance(double t=0): session(t), t0(t) {}
    void avancer(double t) { trip_journal_avancer(session.get(), t); }
    void situation(double t, Ecran e, Cause cause) { trip_journal_situation(session.get(), t, e, cause); }
    Ecran ecran() const { return trip_journal_ecran(session.get()); }
    void reglages(double t, bool confort, bool pleine, int marche, unsigned changements, double largeur, double hauteur, bool pleinEcran) { trip_journal_reglages(session.get(), t, confort, pleine, marche, changements, largeur, hauteur, pleinEcran); }
    void image(double t, double ecart, double carte, bool enJeu, bool tard, bool tardMac) { trip_journal_image(session.get(), t, ecart, carte, enJeu, tard, tardMac); }
    void processeur(double s) { trip_journal_processeur(session.get(), s); }
    void perdues(double t, unsigned total) { trip_journal_perdues(session.get(), t, total); }
    void partie(double t, unsigned numero, Cause cause, bool rejouee) { trip_journal_partie(session.get(), t, numero, cause, rejouee); }
    void objet(double t, int genre, float niveau) { trip_journal_objet(session.get(), t, genre, niveau); }
    void rate(double t, int genre, float niveau) { trip_journal_rate(session.get(), t, genre, niveau); }
    void renvoi(double t, int genre, float niveau) { trip_journal_renvoi(session.get(), t, genre, niveau); }
    void anneau(double t, int genre, float niveau, bool finGuirlande) { trip_journal_anneau(session.get(), t, genre, niveau, finGuirlande); }
    void anneauManque(double t, int genre, float niveau) { trip_journal_anneau_manque(session.get(), t, genre, niveau); }
    void allure(double vitesseCmS) { trip_journal_allure(session.get(), vitesseCmS); }
    void pas(double t, const trip::Etat& e) { trip_journal_pas(session.get(), t, e); }
    void premierPlanPerdu(double t) { trip_journal_premier_plan_perdu(session.get(), t); }
    void ligne(double t, int chaleur) { trip_journal_ligne(session.get(), t, chaleur); }
    std::string texte() const {
        const auto& h=tete;
        const Bilan b{{h.version.c_str(), h.commit.c_str(), h.date.c_str(), h.systeme.c_str(),
            h.modele.c_str(), h.ecran.c_str(), h.vue.c_str(), h.pleinEcran.c_str(), h.image.c_str(),
            h.horloge.c_str(), h.souple.c_str(), h.confort.c_str(), fermee.c_str(), dateFin.c_str()},
            h.periode,h.avant,h.nuanceurs,h.pret,h.premiere,montrees,erreurs,suiteErreurs,
            erreursTextures,sansHeure,sautees,h.ligneMontree};
        std::unique_ptr<char, decltype(&trip_journal_fin_texte)> chaine(
            trip_journal_texte(session.get(),chemin,b),trip_journal_fin_texte);
        return chaine ? chaine.get() : "";
    }
};
inline bool estSeance(const std::string& nom){return trip_journal_nom(nom.c_str());}
inline bool ecrire(const std::filesystem::path& dossier,const std::string& nom,const std::string& texte){
    return trip_journal_ecrire(dossier.string().c_str(),nom.c_str(),texte.c_str());
}
inline void ranger(const std::filesystem::path& dossier,const std::string& nom,int garder=kGarder){
    trip_journal_ranger(dossier.string().c_str(),nom.c_str(),garder);
}
} // namespace journal
