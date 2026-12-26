#pragma once
// Essai « les rebonds qui construisent ». La règle vit dans le moteur Rust ;
// ce fichier en porte l'état jusqu'à la partie, la scène, le son et l'affichage.
// Rien d'ici n'entre dans le jeu normal : tout est sous RICOCHEY_ESSAI.
#include "RicocheyLevelData.h"
#include "RicocheySimulation.h"
#include "semis.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace essai {
// La boule touche le verre par son bord. Le moteur compte son centre dans le
// plan de la vitre : tout ce qu'elle rencontre est donc avancé d'un rayon.
inline constexpr float recul=40.6f;
inline constexpr float demiLargeur=462.f, demiHauteur=260.f;
inline constexpr unsigned chocsMontres=3;
inline constexpr unsigned salles=7;

struct Teinte { float r=0,g=0,b=0; };
// Lumières linéaires. Les deux premières se distinguent aussi sans le rouge ni
// le vert ; chaque couleur a de plus sa propre taille de verre.
inline Teinte teinte(int couleur){
    constexpr std::array<Teinte,5> table{{
        {.70f,.80f,.90f},{.035f,.52f,1.f},{1.f,.40f,.035f},{1.f,.055f,.36f},{.05f,.80f,.19f}}};
    return table[std::clamp(couleur,0,4)];
}
struct Lieu { const char *mur,*sol,*lumiere; float ton,saturation; bool baie=false,abysses=false,atelier=false; };
// Chaque salle a son décor, pris dans ceux du jeu.
inline const Lieu& lieu(unsigned salle){
    static const std::array<Lieu,salles> lieux{{
        {"brushed_steel","grid","dark",.58f,.55f},
        {"obsidian_mirror","grid","dark",.60f,.50f,true},
        {"riveted_steel","checker_grid","dark",.08f,.50f,false,false,true},
        {"obsidian_mirror","grid","dark",.78f,.60f},
        {"brushed_steel","checker","dark",.52f,.60f,false,true},
        {"carbon_fiber","grid","dark",.62f,.45f},
        {"obsidian_mirror","checker_grid","dark",.93f,.60f,true},
    }};
    return lieux[salle%salles];
}

class Moteur {
public:
    Moteur(uint64_t graine,unsigned salle)
        : jeu(semis_nouveau(nullptr,0,graine,salle),semis_liberer),Graine(graine),Depart(salle){
        const auto t=semis_tailles();
        const auto taille=[&](int i){return size_t(t>>(16*i))&0xffffu;};
        if(!jeu||taille(0)!=sizeof(SemisEtat)||taille(1)!=sizeof(SemisCristal)||
           taille(2)!=sizeof(SemisEvenement)||taille(3)!=sizeof(SemisEtape))
            throw std::runtime_error("Moteur de l'essai incompatible");
        relire();
    }
    uint64_t graine() const {return Graine;}
    unsigned depart() const {return Depart;}
    const SemisEtat& etat() const {return Lu;}
    const std::vector<SemisEvenement>& evenements() const {return Faits;}
    // Vitesse du vaisseau le long du couloir, en centimètres par seconde.
    float allure() const {return Allure;}
    // Ouverture du champ pendant l'envol, de 0 à 1.
    float elan() const {return Elan;}
    // La boule glisse du centre du couloir à la vitre au lieu d'y sauter.
    std::array<float,3> boule() const {
        const float k=Glisse;
        return {Lu.boule[0]+Ecart[0]*k,Lu.boule[1]+Ecart[1]*k,Lu.boule[2]+recul+Ecart[2]*k};
    }
    bool enVol() const {return Lu.phase==SemisVol||Lu.phase==SemisEnvol||Lu.phase==SemisManque;}
    bool fini() const {return Lu.phase==SemisFin;}
    // Instant d'entrée dans la salle, en secondes de jeu.
    double entree() const {return Entree;}
    // Aide : 0 coupée, sinon le nombre de chocs annoncés.
    unsigned aide=0;
    // Lancer sur la prochaine double croche entendue ; phase dans le temps.
    void battement(float phase,bool audible){Phase=phase;Audible=audible;}

    void pas(float x,float y,bool avance,bool lance,bool echange){
        // Le service attend la double croche, au plus un dixième de seconde.
        if(lance&&!Demande&&Lu.phase==SemisService){Demande=true;Attente=0;}
        bool partir=false;
        if(Demande){
            if(Lu.phase!=SemisService)Demande=false;
            else{
                const int rang=int(Phase*4.f);
                partir=!Audible||(Attente>0&&rang!=Rang)||Attente>=16;
                Rang=rang;++Attente;
                if(partir)Demande=false;
            }
        }
        const float avant=Lu.distance,span=Lu.section;
        const auto ancienne=boule();
        semis_pas(jeu.get(),{x,y,uint8_t(avance),uint8_t(partir),uint8_t(echange),0});
        relire();
        bool entree=false;
        for(const auto& e:Faits)entree|=e.genre==SemisEntree;
        const float chemin=Lu.distance+(entree?span:0.f)-avant;
        Allure+=(std::max(0.f,chemin)*120.f-Allure)*.14f;
        const bool envol=Lu.phase==SemisEnvol&&Lu.envol<.86f;
        Elan+=((envol?1.f:0.f)-Elan)*(envol?.030f:.045f);
        Glisse*=.93f;
        if(Glisse<.002f)Glisse=0;
        if(entree){
            Entree=double(Lu.tick)/120.;
            // Même endroit du couloir vu depuis la nouvelle salle.
            const auto ici=boule();
            for(int k=0;k<3;++k)Ecart[k]=ancienne[k]-(k==2?span:0.f)-(ici[k]-Ecart[k]*Glisse);
            Glisse=1;
        }
    }
    // Ce que jouerait le robot : captures et contrôles seulement.
    SemisCommandes piloter(uint64_t graine,float bruit){return semis_piloter(jeu.get(),graine,bruit);}
    struct Matiere { const SemisCristal* p; size_t n; };
    Matiere cristaux() const {const SemisCristal* p=nullptr;const size_t n=semis_cristaux(jeu.get(),&p);return {p,n};}
    Matiere horizon() const {const SemisCristal* p=nullptr;const size_t n=semis_horizon(jeu.get(),&p);return {p,n};}
    struct Trajet { const SemisEtape* p; size_t n; float delai; };
    Trajet prevision(unsigned chocs) const {
        const SemisEtape* p=nullptr;float d=0;
        const size_t n=semis_prevision(jeu.get(),chocs,&d,&p);return {p,n,d};
    }
    struct Arrivee { bool vue=false; float delai=0; std::array<float,3> p{}; };
    Arrivee arrivee() const {
        Arrivee a;a.vue=semis_arrivee(jeu.get(),&a.delai,a.p.data())!=0;return a;
    }
    struct Salle { std::string nom; float longueur=0,porte=0,fin=0; };
    Salle salle(unsigned i) const {
        std::array<float,3> m{};const uint8_t* nom=nullptr;
        const size_t n=semis_salle(jeu.get(),i,m.data(),&nom);
        return {nom?std::string(reinterpret_cast<const char*>(nom),n):std::string(),m[0],m[1],m[2]};
    }
private:
    std::unique_ptr<Semis,void(*)(Semis*)> jeu;
    uint64_t Graine; unsigned Depart;
    SemisEtat Lu{};
    std::vector<SemisEvenement> Faits;
    float Allure=0,Elan=0,Phase=0,Glisse=0;
    double Entree=0;
    std::array<float,3> Ecart{};
    bool Audible=false,Demande=false;
    int Rang=0,Attente=0;
    void relire(){
        Lu=semis_etat(jeu.get());
        const SemisEvenement* p=nullptr;
        const size_t n=semis_evenements(jeu.get(),&p);
        Faits.assign(p,p+n);
    }
};

// Une salle devient une section du jeu : mêmes parois, mêmes décors, et un
// cadre de métal devant et derrière la porte de verre.
inline FRicocheyStageData section(const Moteur& m,unsigned salle){
    const auto s=m.salle(salle);
    const auto& l=lieu(salle);
    FRicocheyStageData r;
    r.Name=s.nom;r.Status="essai";r.Span=s.longueur;
    r.Theme.Hue=l.ton;r.Theme.Saturation=l.saturation;r.Theme.Light=l.lumiere;
    r.Theme.Wall=l.mur;r.Theme.Floor=l.sol;
    r.Theme.BaieSpatiale=l.baie;r.Theme.GalerieAbyssale=l.abysses;r.Theme.AtelierMagnetique=l.atelier;
    r.Theme.AtelierMusical=int(salle%6);
    if(s.fin>s.porte){
        for(const float z:{s.porte+recul-14.f,s.fin+recul-6.f}){
            FRicocheyGateData g;
            g.Id="cadre";g.Z=z;g.Thickness=40.f;
            FRicocheyHoleData trou;
            trou.Shape="rect";trou.X=trou.Y=0;trou.Mode="fixed";
            trou.Width=2*demiLargeur-34.f;trou.Height=2*demiHauteur-34.f;
            g.Holes.Add(trou);
            r.Gates.Add(g);
        }
    }
    return r;
}
}
