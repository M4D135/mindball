#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace musique {
// Adaptation native du principe de Metal : le jeu décrit l'action,
// le transport décide seul à quelle mesure l'arrangement peut changer.
enum class Cue { Silence, Approche, Travail, Pression, Passage, Resonance, Essaim, Inversion, Arrivee,
                 Observatoire, Azur, Ambre, Reacteur, Horizon, Duel, Delivrance,
                 QuaiNeon, Diode, CanalCRT, SalleRelais, Silos, Halo, RelaisTransmission };
struct Plan { Cue depart,arrivee;bool pont; };
struct Transport;
extern "C" Plan ricochey_mesure(Transport*,Cue);
struct Transport {
    Cue courant=Cue::Silence, ciblePont=Cue::Silence;
    bool pont=false;
    Plan mesure(Cue c){return ricochey_mesure(this,c);}
};
enum class Action { Rien, Rebond, Poussee, Impact, Capsule, Franchir, Duel, Noyau, Ouverture };
constexpr unsigned bit(Action a){return a==Action::Rien?0u:1u<<unsigned(a);}
extern "C" Action ricochey_choisir(unsigned);
inline Action choisir(unsigned masque){return ricochey_choisir(masque);}
struct Capteurs {
    float vitesse=0;
    bool actif=false,initial=false,poussee=false,rebond=false,impact=false,capsule=false,
        franchi=false,ouvert=false,boss=false;
    int noyaux=0;
};
struct Lecture { unsigned gestes;float elan; Cue surcouche; };
struct EcouteDuJeu;
extern "C" Lecture ricochey_ecoute(EcouteDuJeu*,Capteurs);
struct EcouteDuJeu {
    bool roulant=false,poussee=false,ouvert=false,boss=false;
    int noyaux=0,cool=0;
    Lecture pas(Capteurs c){return ricochey_ecoute(this,c);}
};
struct Grille {int index,local,longueur;};
extern "C" Grille ricochey_subdivision(int,int);
extern "C" Cue ricochey_intention(int,int,bool,bool,int);
inline Grille subdivision(int index,int total){return ricochey_subdivision(index,total);}
inline Cue intention(int cibles,int etape,bool arrivee,bool inverse=false,int polarite=0) {
    return ricochey_intention(cibles,etape,arrivee,inverse,polarite);
}
inline constexpr std::array<Cue,6> ateliersInfini{
    Cue::QuaiNeon,Cue::Diode,Cue::CanalCRT,Cue::SalleRelais,Cue::Silos,Cue::Halo
};
constexpr Cue intentionInfini(int atelier){
    return atelier>=0&&atelier<int(ateliersInfini.size())?ateliersInfini[atelier]:Cue::Silence;
}
constexpr unsigned masqueInfini(){
    unsigned resultat=0;
    for(const auto cue:ateliersInfini)resultat|=1u<<unsigned(cue);
    return resultat;
}
static_assert(unsigned(Cue::RelaisTransmission)<32);
struct TransmissionRelais;
extern "C" Cue ricochey_relais(TransmissionRelais*,bool,int,bool,bool,int64_t);
struct TransmissionRelais {
    static constexpr int duree=570;
    bool jouee=false;
    int64_t fin=0;
    Cue lire(bool actif,int atelier,bool entre,bool evenement,int64_t tick){
        return ricochey_relais(this,actif,atelier,entre,evenement,tick);
    }
};
struct BassesJouees;
extern "C" {
float ricochey_lisse(float);
float ricochey_basses(BassesJouees*,float);
float ricochey_gain(Cue);
int ricochey_degre(Cue,int);
float ricochey_tonalite(float,float);
float ricochey_note(Cue,int,float,float,const float*);
float ricochey_musique(Plan,int,int,int,const float*,float);
float ricochey_accent(Action,Grille,int,const float*);
}
struct BassesJouees {
    float grave=0,sub=0,enveloppe=0,fond=0;
    float pas(float m){return ricochey_basses(this,m);}
};
inline float lisse(float a){return ricochey_lisse(a);}
inline float gain(Cue c){return ricochey_gain(c);}
inline int degre(Cue c,int i){return ricochey_degre(c,i);}
inline float tonalite(float phase,float forme){return ricochey_tonalite(phase,forme);}
inline float note(Cue c,int i,float ds,float duree,const std::array<float,4>& hz){
    return ricochey_note(c,i,ds,duree,hz.data());
}
inline float mixe(Plan p,int index,int frames,int rate,const std::array<float,4>& hz,float elan){
    return ricochey_musique(p,index,frames,rate,hz.data(),elan);
}
inline float accent(Action a,Grille g,int rate,const std::array<float,4>& hz){
    return ricochey_accent(a,g,rate,hz.data());
}
static_assert(sizeof(Plan)==12 && sizeof(Transport)==12 && sizeof(Grille)==12);
static_assert(sizeof(Capteurs)==20 && sizeof(EcouteDuJeu)==12 && sizeof(Lecture)==12);
static_assert(sizeof(TransmissionRelais)==16 && sizeof(BassesJouees)==16);
}
