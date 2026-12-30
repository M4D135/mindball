#pragma once
#include "RicocheyLevelData.h"
namespace lootvol {
enum class Mode : int { Voyage, Infini, Vitrine };
void placer(FRicocheyStageData&,uint64_t graine,uint64_t section,Mode mode=Mode::Voyage,int largeur=0);
}
