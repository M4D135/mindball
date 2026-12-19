#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace musique {
// Adaptation native du principe de Metal : le jeu décrit l'action,
// le transport décide seul à quelle mesure l'arrangement peut changer.
enum class Cue { Silence, Approche, Travail, Pression, Passage, Resonance, Essaim, Inversion, Arrivee, Observatoire, Azur, Ambre, Reacteur, Horizon };
struct Plan { Cue depart=Cue::Silence, arrivee=Cue::Silence; bool pont=false; };
struct Transport {
    Cue courant=Cue::Silence;
    bool pont=false;
    Plan mesure(Cue demande) {
        if(pont) { courant=demande;pont=false; }
        if(demande==courant)return {courant,courant,false};
        pont=true;
        return {courant,demande,true};
    }
};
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
inline float lisse(float a){
    a=std::clamp(a,0.f,1.f);return a*a*(3.f-2.f*a);
}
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
    const float forme=c==Cue::Resonance?.12f:c==Cue::Pression?.31f:.22f;
    return gain(c)*attaque*fin*tonalite(ds*hz[n]*(c==Cue::Passage&&case8>=4?2.f:1.f),forme);
}
inline float mixe(Plan p,int index,int frames,int hzSortie,const std::array<float,4>& hz,bool boost) {
    if(frames<8||index<0||index>=frames||hzSortie<1)return 0.f;
    const int i=std::min(7,int((8LL*index)/frames));
    const int debut=(i*frames+7)/8, fin=((i+1)*frames+7)/8;
    const float ds=float(index-debut)/hzSortie,duree=float(fin-debut-1)/hzSortie;
    float m=p.pont?lisse(float(index)/float(frames-1)):0.f;
    float voix=note(p.depart,i,ds,duree,hz)*(1.f-m)+note(p.arrivee,i,ds,duree,hz)*m;
    // Couche vitesse indépendante, calée au temps et sans changer le tempo.
    if(boost&&(p.depart!=Cue::Silence||p.arrivee!=Cue::Silence))
        voix+=.031f*lisse(ds/.010f)*lisse((duree-ds)/.105f)*tonalite(ds*hz[(i&1)?2:0]*.5f,.38f);
    return voix;
}
}
