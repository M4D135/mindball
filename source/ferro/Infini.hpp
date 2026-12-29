#pragma once
#include "RicocheyLevelData.h"
#include "GalerieVitree.hpp"
#include <cstdint>

namespace infini {
struct Tirage;
extern "C" {
uint64_t ferro_infini_graine();
uint64_t ferro_infini_lire(Tirage&);
int ferro_infini_entier(Tirage&,int);
float ferro_infini_reel(Tirage&,float,float);
}
struct Tirage {
    uint64_t x;
    uint64_t lire(){return ferro_infini_lire(*this);}
    int entier(int n){return ferro_infini_entier(*this,n);}
    float reel(float a,float b){return ferro_infini_reel(*this,a,b);}
};
FRicocheyStageData secteur(uint64_t index,uint64_t graine=ferro_infini_graine(),bool syncope=true);
}
