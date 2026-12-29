#include "RicocheyProgress.h"
#include "RicocheyUserSettings.h"
#include "ReglagesProfil.hpp"

using Scores=FRicocheyProgress;
using Mode=ERicocheyRunMode;
static_assert(sizeof(Scores)==632 && std::is_standard_layout_v<Scores>);
extern "C" {
void trip_records_effacer(Scores&);
int trip_records_niveaux(const Scores&, Mode);
int trip_records_meilleur(const Scores&, Mode);
int trip_records_stage(const Scores&, Mode, int);
int trip_records_total(const Scores&);
bool trip_records_valider(Scores&, Mode, int, int);
bool trip_records_fin(Scores&, Mode, int);
size_t trip_records_texte(const Scores&, const ReglagesProfil&, char*);
bool trip_records_charger(Scores&, ReglagesProfil&, const char*, size_t);
}
void Scores::ResetAll(){ trip_records_effacer(*this); }
int Scores::HighestStageCleared(Mode m)const{ return trip_records_niveaux(*this,m); }
int Scores::BestScore(Mode m)const{ return trip_records_meilleur(*this,m); }
int Scores::BestStageScore(Mode m,int i)const{ return trip_records_stage(*this,m,i); }
int Scores::TotalStagesCleared()const{ return trip_records_total(*this); }
bool Scores::RegisterStageClear(Mode m,int i,int score){ return trip_records_valider(*this,m,i,score); }
bool Scores::RegisterRunEnd(Mode m,int score){ return trip_records_fin(*this,m,score); }
FString Scores::ToCompactString()const{
    char texte[2048]{};
    const auto n=trip_records_texte(*this,ReglagesProfil{},texte);
    return FString(texte,n);
}
bool Scores::FromCompactString(const FString& s){
    ReglagesProfil r;
    if(!trip_records_charger(*this,r,s.data(),s.size()))return false;
    r.appliquer();
    return true;
}
