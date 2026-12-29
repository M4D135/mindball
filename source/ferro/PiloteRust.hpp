#pragma once
#include "RicocheyLevelData.h"
#include <cstddef>

// Adaptateurs de valeurs pour le moteur Rust. Les tableaux restent dans le pack.
namespace PiloteRust {
struct V { double x,y; };
struct Etat {
    V balle,vitesseBalle;
    double distance;
    int64 tick;
    float profondeur,vitesseProfondeur,vitesse,reste,bonus;
    int32 niveau,renvois;
    uint8 mode;
};
struct Commande { float x,y; bool avance,turbo; };
struct Aimant { float x,y,z,portee,force; };
struct Porte { float x,y,z; size_t nombre; };
struct Trou {
    uint8 forme,mode,axe;
    bool contour;
    float rotation,x,y,largeur,hauteur,periode,amplitude,phase,ouverture,fermeture,transition;
};
struct Lecture {
    const void* contexte;
    float longueur;
    size_t aimants,portes;
    Aimant (*aimant)(const void*,size_t);
    Porte (*porte)(const void*,size_t);
    Trou (*trou)(const void*,size_t,size_t);
};
static_assert(sizeof(Trou)==48 && sizeof(Etat)==80 && sizeof(Commande)==12);
extern "C" {
Commande ricochey_piloter(Etat,Lecture,V,V,float);
}
inline V lire(FVector2D p) { return {p.X,p.Y}; }
inline FVector2D vecteur(V p) { return {p.x,p.y}; }
inline bool est(const FString& s,const char* nom){return s.Equals(nom,ESearchCase::IgnoreCase);}
inline Trou lire(const FRicocheyHoleData& h) {
    const auto& f=h.Shape;
    const auto& m=h.Mode;
    const uint8 forme=est(f,"round")?1:est(f,"triangle")?2:(est(f,"losange")||est(f,"diamond"))?3:
       (f.IsEmpty()||est(f,"rect")||est(f,"rectangle"))?0:4;
    const uint8 mode=(est(m,"elevator")||est(m,"iris"))?1:(est(m,"slider")||est(m,"slide"))?2:
       est(m,"double_guillotine")?3:est(m,"grow")?4:(est(m,"porte")||est(m,"door"))?5:0;
    const uint8 axe=est(h.Axis,"x")?1:est(h.Axis,"y")?2:0;
    return {forme,mode,axe,h.bContourEntier,h.Rotation,h.X,h.Y,h.Width,h.Height,h.Period,h.Amplitude,h.Phase,h.OpenTime,h.CloseTime,h.TransitionTime};
}
}
