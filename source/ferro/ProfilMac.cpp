#include "Profil.hpp"
#include "ReglagesProfil.hpp"
#include <cstddef>

// Adaptation des objets du menu à l'interface Rust, sans accès disque.
namespace {
struct Preferences {
    struct Base {
        bool son,musique,confort,palette,grandHUD,portrait,pleinEcran;
        int difficulte;
        bool croisiereRapide;
    } base;
    struct Affichage {bool definition,demoAuto;int avertissement;} affichage;
    explicit Preferences(const OptionsMac& o):
        base{o.son,o.musique,o.confort,o.palette,o.grandHUD,o.portrait,o.pleinEcran,o.difficulte,o.croisiereRapide},
        affichage{o.definition,o.demoAuto,o.avertissement} {}
    OptionsMac menu() const {
        return {base.son,base.musique,base.confort,base.palette,base.grandHUD,base.portrait,base.pleinEcran,
                base.difficulte,base.croisiereRapide,affichage.definition,affichage.demoAuto,affichage.avertissement};
    }
};
static_assert(sizeof(Preferences)==24 && offsetof(Preferences,affichage)==16);
using Scores=FRicocheyProgress;
using Reprise=voyage::Reprise;
using Point=voyage::loot::Point;
static_assert(sizeof(Reprise)==32 && offsetof(Reprise,bareme)==28);
static_assert(sizeof(Point)==48 && offsetof(Point,graine)==32);
extern "C" {
bool trip_profil_lire(const char*,Scores&,ReglagesProfil&,Preferences&);
bool trip_profil_sauver(const char*,const Scores&,const ReglagesProfil&,const Preferences&);
bool trip_scores_lire(const char*,Scores&);
bool trip_scores_sauver(const char*,const Scores&);
int trip_voyage_lire(const char*,Reprise&);
bool trip_voyage_sauver(const char*,const Reprise&);
int trip_loot_lire(const char*,Point&);
bool trip_loot_sauver(const char*,const Point&);
bool trip_loot_renouveler(const char*,const Point&,const Point&);
}
template<typename T> std::optional<T> lecture(const char* fichier,bool& erreur,int (*lire)(const char*,T&)){
    T valeur{};
    const int etat=lire(fichier,valeur);
    erreur=etat<0;
    if(etat!=1)return {};
    return valeur;
}
}
bool Profil::lire(){
    Preferences o(options);
    ReglagesProfil r;
    if(!trip_profil_lire(chemin.c_str(),progression,r,o)){interdit=true;return false;}
    options=o.menu();
    r.appliquer();
    return true;
}
bool Profil::sauver() const {
    return !interdit && trip_profil_sauver(chemin.c_str(),progression,ReglagesProfil{},Preferences(options));
}
bool Profil::lireRecordsFerro(){
    if(!recordsInterdits)recordsInterdits=!trip_scores_lire(chemin.c_str(),recordsFerro);
    return !recordsInterdits;
}
bool Profil::sauverRecordsFerro() const {
    return !interdit && !recordsInterdits && trip_scores_sauver(chemin.c_str(),recordsFerro);
}
std::optional<Reprise> Profil::lireVoyage(bool& erreur)const{return lecture(chemin.c_str(),erreur,trip_voyage_lire);}
bool Profil::sauverVoyage(const Reprise& p)const{return trip_voyage_sauver(chemin.c_str(),p);}
std::optional<Point> Profil::lireVoyageLoot(bool& erreur)const{return lecture(chemin.c_str(),erreur,trip_loot_lire);}
bool Profil::sauverVoyageLoot(const Point& p)const{return trip_loot_sauver(chemin.c_str(),p);}
bool Profil::renouvelerVoyageLoot(const Point& a,const Point& b)const{return trip_loot_renouveler(chemin.c_str(),a,b);}
