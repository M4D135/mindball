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
struct Plan { Cue depart=Cue::Silence, arrivee=Cue::Silence; bool pont=false; };
struct Transport {
    Cue courant=Cue::Silence;
    Cue ciblePont=Cue::Silence;
    bool pont=false;
    Plan mesure(Cue demande) {
        // Un pont se termine sur la destination réellement jouée, jamais
        // sur la dernière demande éventuellement arrivée en cours de mesure.
        if(pont){courant=ciblePont;pont=false;}
        if(demande==courant)return {courant,courant,false};
        ciblePont=demande;pont=true;
        return {courant,ciblePont,true};
    }
};
enum class Action { Rien, Rebond, Poussee, Impact, Capsule, Franchir, Duel, Noyau, Ouverture };
constexpr unsigned bit(Action a){return a==Action::Rien?0u:1u<<unsigned(a);}
inline Action choisir(unsigned masque){
    for(int k=int(Action::Ouverture);k>0;--k)
        if(masque&bit(Action(k)))return Action(k);
    return Action::Rien;
}
struct Capteurs {
    float vitesse=0;
    bool actif=false,initial=false,poussee=false,rebond=false,impact=false,capsule=false,
        franchi=false,ouvert=false,boss=false;
    int noyaux=0;
};
struct Lecture {
    unsigned gestes=0;
    float elan=0;
    Cue surcouche=Cue::Silence;
};
struct EcouteDuJeu {
    bool roulant=false,poussee=false,ouvert=false,boss=false;
    int noyaux=0,cool=0;
    Lecture pas(Capteurs c){
        if(!c.actif){*this={};return {};}
        if(c.initial)*this={};
        Lecture retour;
        // Hystérésis : aucun accent répété à vitesse constante autour
        // d'une limite, ni sur une commande de boost bloquée par la coque.
        const bool roule=c.vitesse>(roulant?200.f:290.f);
        const bool rapide=c.poussee&&c.vitesse>(poussee?480.f:610.f);
        retour.elan=std::clamp((c.vitesse-160.f)/1080.f,0.f,1.f);
        if((roule&&!roulant)||(rapide&&!poussee))retour.gestes|=bit(Action::Poussee);
        if(cool>0)--cool;
        if(!cool&&(c.rebond||c.impact)){
            retour.gestes|=bit(c.impact?Action::Impact:Action::Rebond);
            cool=c.impact?10:17;
        }
        if(c.capsule)retour.gestes|=bit(Action::Capsule);
        if(c.franchi)retour.gestes|=bit(Action::Franchir);
        if(c.boss&&!boss)retour.gestes|=bit(Action::Duel);
        if(c.boss&&c.noyaux>noyaux)retour.gestes|=bit(Action::Noyau);
        if(c.ouvert&&!ouvert)retour.gestes|=bit(Action::Ouverture);
        roulant=roule;poussee=rapide;ouvert=c.ouvert;boss=c.boss;noyaux=c.boss?c.noyaux:0;
        retour.surcouche=c.boss?(c.ouvert?Cue::Delivrance:Cue::Duel):Cue::Silence;
        return retour;
    }
};
struct Grille {
    int index=0,local=0,longueur=0;
};
inline Grille subdivision(int index,int total){
    if(total<16||index<0||index>=total)return {};
    const int slot=int(16LL*index/total);
    const int debut=int((1LL*slot*total+15)/16);
    const int fin=int((1LL*(slot+1)*total+15)/16);
    return {slot,index-debut,fin-debut};
}
inline Cue intention(int cibles,int etape,bool arrivee,bool inverse=false,int polarite=0) {
    if(arrivee)return Cue::Arrivee;
    if(cibles<0)return Cue::Silence;
    if(etape>=6)return Cue::Horizon;
    if(etape==5)return Cue::Reacteur;
    if(etape>=3)return polarite<0?Cue::Azur:polarite>0?Cue::Ambre:Cue::Observatoire;
    if(etape==2)return inverse?Cue::Inversion:Cue::Essaim;
    if(etape==1)return Cue::Resonance;
    if(cibles>=6)return Cue::Passage;
    if(cibles>=4)return Cue::Pression;
    if(cibles>=2)return Cue::Travail;
    return Cue::Approche;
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
struct TransmissionRelais {
    // Une phrase par secteur : plusieurs contacts sur la même porte ne la
    // relancent pas et un changement de salle ne prolonge jamais le motif.
    static constexpr int duree=570; // 4,75 s : réserve pour le prochain temps fort
    bool jouee=false;
    int64_t fin=0;
    Cue lire(bool actif,int atelier,bool entre,bool evenement,int64_t tick){
        if(!actif||atelier!=3){*this={};return Cue::Silence;}
        if(entre)*this={};
        if(evenement&&!jouee){jouee=true;fin=tick+duree;}
        return jouee&&tick<fin?Cue::RelaisTransmission:Cue::Silence;
    }
};
inline float lisse(float a){
    a=std::clamp(a,0.f,1.f);return a*a*(3.f-2.f*a);
}
struct BassesJouees {
    float grave=0,sub=0,enveloppe=0,fond=0;
    float pas(float musique){
        // Deux pôles autour de 120 Hz et une enveloppe rapide. L'écart
        // au fond lent privilégie les coups de basse, pas le volume continu.
        grave+=(musique-grave)*.016f;
        sub+=(grave-sub)*.016f;
        const float amplitude=std::abs(sub);
        enveloppe+=(amplitude-enveloppe)*(amplitude>enveloppe?.0028f:.00019f);
        fond+=(enveloppe-fond)*.000025f;
        return lisse((enveloppe-fond*.70f-.004f)*6.f);
    }
};
inline float gain(Cue c) {
    switch(c){
        case Cue::Approche:return .036f;
        case Cue::Travail:return .064f;
        case Cue::Pression:return .084f;
        case Cue::Passage:return .09f;
        case Cue::Resonance:return .061f;
        case Cue::Essaim:return .055f;
        case Cue::Inversion:return .091f;
        case Cue::Arrivee:return .080f;
        case Cue::Observatoire:return .029f;
        case Cue::Azur:return .040f;
        case Cue::Ambre:return .060f;
        case Cue::Reacteur:return .082f;
        case Cue::Horizon:return .047f;
        case Cue::Duel:return .079f;
        case Cue::Delivrance:return .063f;
        case Cue::QuaiNeon:return .054f;
        case Cue::Diode:return .056f;
        case Cue::CanalCRT:return .045f;
        case Cue::SalleRelais:return .062f;
        case Cue::Silos:return .062f;
        case Cue::Halo:return .044f;
        case Cue::RelaisTransmission:return .091f;
        default:return 0.f;
    }
}
inline int degre(Cue c,int case8) {
    constexpr std::array<int,8> approche{0,-1,-1,2,-1,-1,1,-1};
    constexpr std::array<int,8> travail{0,-1,2,1,0,2,-1,3};
    constexpr std::array<int,8> pression{0,2,1,3,2,0,3,1};
    constexpr std::array<int,8> sas{0,1,2,1,2,3,2,3};
    constexpr std::array<int,8> resonance{3,-1,2,-1,1,2,-1,0};
    constexpr std::array<int,8> essaim{0,0,-1,2,0,-1,1,0};
    constexpr std::array<int,8> inversion{3,2,1,0,3,3,1,2};
    constexpr std::array<int,8> arrivee{0,1,2,3,2,-1,0,-1};
    constexpr std::array<int,8> observatoire{0,-1,-1,-1,2,-1,-1,-1};
    constexpr std::array<int,8> azur{0,-1,3,-1,2,-1,1,-1};
    constexpr std::array<int,8> ambre{0,1,-1,2,0,3,-1,2};
    constexpr std::array<int,8> reacteur{0,2,0,3,1,3,2,3};
    constexpr std::array<int,8> horizon{0,-1,1,-1,2,-1,3,-1};
    constexpr std::array<int,8> duel{0,0,2,1,0,0,3,2};
    constexpr std::array<int,8> delivrance{0,-1,1,2,-1,3,2,-1};
    constexpr std::array<int,8> quai{0,-1,2,-1,1,3,-1,2};
    constexpr std::array<int,8> diode{2,1,-1,3,2,-1,1,-1};
    constexpr std::array<int,8> crt{3,-1,-1,2,-1,0,-1,3};
    constexpr std::array<int,8> relais{0,0,2,-1,0,1,2,-1};
    constexpr std::array<int,8> silos{1,2,3,-1,2,3,0,-1};
    constexpr std::array<int,8> halo{0,-1,-1,1,2,-1,3,-1};
    constexpr std::array<int,8> transmission{0,-1,3,2,-1,1,3,0};
    const auto i=std::clamp(case8,0,7);
    switch(c){
        case Cue::Approche:return approche[i];
        case Cue::Travail:return travail[i];
        case Cue::Pression:return pression[i];
        case Cue::Passage:return sas[i];
        case Cue::Resonance:return resonance[i];
        case Cue::Essaim:return essaim[i];
        case Cue::Inversion:return inversion[i];
        case Cue::Arrivee:return arrivee[i];
        case Cue::Observatoire:return observatoire[i];
        case Cue::Azur:return azur[i];
        case Cue::Ambre:return ambre[i];
        case Cue::Reacteur:return reacteur[i];
        case Cue::Horizon:return horizon[i];
        case Cue::Duel:return duel[i];
        case Cue::Delivrance:return delivrance[i];
        case Cue::QuaiNeon:return quai[i];
        case Cue::Diode:return diode[i];
        case Cue::CanalCRT:return crt[i];
        case Cue::SalleRelais:return relais[i];
        case Cue::Silos:return silos[i];
        case Cue::Halo:return halo[i];
        case Cue::RelaisTransmission:return transmission[i];
        default:return -1;
    }
}
inline float tonalite(float phase,float forme) {
    const float p=phase-std::floor(phase);
    const float triangle=1.f-4.f*std::abs(p-.5f);
    return triangle*(1.f-forme)+(p<.43f?1.f:-1.f)*forme;
}
inline float note(Cue c,int case8,float ds,float duree,const std::array<float,4>& hz){
    const int n=degre(c,case8);
    if(n<0||duree<=.0f)return 0.f;
    const float attaque=lisse(ds/.012f), fin=lisse((duree-ds)/.088f);
    const float forme=c==Cue::Halo?.08f:c==Cue::CanalCRT?.36f:
        c==Cue::Resonance?.12f:c==Cue::Pression?.31f:c==Cue::RelaisTransmission?.57f:.22f;
    const float octave=c==Cue::SalleRelais?.5f:
        (c==Cue::Passage||c==Cue::Silos)&&case8>=4?2.f:1.f;
    return gain(c)*attaque*fin*tonalite(ds*hz[n]*octave,forme);
}
inline float mixe(Plan p,int index,int frames,int hzSortie,const std::array<float,4>& hz,float elan) {
    if(frames<8||index<0||index>=frames||hzSortie<1)return 0.f;
    const int i=std::min(7,int((8LL*index)/frames));
    const int debut=(i*frames+7)/8, fin=((i+1)*frames+7)/8;
    const float ds=float(index-debut)/hzSortie,duree=float(fin-debut-1)/hzSortie;
    float m=p.pont?lisse(float(index)/float(frames-1)):0.f;
    float voix=note(p.depart,i,ds,duree,hz)*(1.f-m)+note(p.arrivee,i,ds,duree,hz)*m;
    // Couche vitesse indépendante, calée au temps et sans changer le tempo.
    if(elan>.0001f){
        // L'énergie varie sur une enveloppe continue. Le dégagement
        // de mesure reste obligatoire même sans voie Voyage.
        voix+=.025f*lisse(elan)*lisse(ds/.014f)*lisse((duree-ds)/.086f)
            *tonalite(ds*hz[(i&1)?2:0]*.5f,.31f);
    }
    return voix;
}
inline float accent(Action a,Grille g,int frequence,const std::array<float,4>& hz){
    if(a==Action::Rien||g.local<=0||g.local>=g.longueur-1||frequence<1)return 0.f;
    const float t=float(g.local)/frequence, restant=float(g.longueur-1-g.local)/frequence;
    const float attaque=lisse(t/.012f),fin=lisse(restant/.033f);
    const float tau=float(g.local)/(g.longueur-1);
    // Chaque motif joue la tonalité de la mesure audible, sans interrompre
    // le fond. Les suites rapides sont doucement fondues l'une dans l'autre.
    const auto ton=[&](int n,float rapport){return tonalite(t*hz[n]*rapport,.10f);};
    float timbre=0,amplitude=0;
    switch(a){
        case Action::Rebond:timbre=ton(0,.5f);amplitude=.022f;break;
        case Action::Poussee:timbre=.56f*ton(0,.5f)+.44f*ton(2,1.f);amplitude=.043f;break;
        case Action::Impact:timbre=.78f*ton(0,.5f)+.22f*ton(2,.5f);amplitude=.039f;break;
        case Action::Capsule:timbre=std::lerp(ton(1,1.f),ton(3,2.f),lisse(tau));amplitude=.054f;break;
        case Action::Franchir:timbre=.51f*ton(0,1.f)+.49f*ton(2,1.f);amplitude=.038f;break;
        case Action::Duel:timbre=.70f*ton(0,.5f)+.30f*ton(3,1.f);amplitude=.057f;break;
        case Action::Noyau:timbre=std::lerp(ton(0,.5f),ton(1,2.f),lisse(tau));amplitude=.060f;break;
        case Action::Ouverture:timbre=.36f*ton(0,1.f)+.32f*ton(2,1.f)+.32f*ton(3,2.f);amplitude=.061f;break;
        default:break;
    }
    return timbre*amplitude*attaque*fin;
}
}
