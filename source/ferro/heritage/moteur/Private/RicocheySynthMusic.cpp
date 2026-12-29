#include "RicocheySynthMusic.h"
#include "RicocheyUserSettings.h"

namespace {
using CopierMesure=void(*)(void*,const int16*,size_t,int32);
extern "C" {
int32 ferro_accord(int32);
int32 ferro_accord_courant();
float ferro_ton(int32,uint8,float);
void ferro_sequenceur(uint32,int32,int32,bool,float,void*,CopierMesure);
void ferro_ponctuation(uint8,uint32,bool,int32,float,void*,CopierMesure);
}
void copierMesure(void* cible,const int16* debut,size_t n,int32 frequence) noexcept {
    auto& r=*static_cast<FRicocheyMusicBar*>(cible);
    r.SampleRate=frequence;
    r.Pcm.assign(debut,debut+n);
}
}
int32 FRicocheySynthMusic::ChordForBar(int32 i){return ferro_accord(i);}
int32 FRicocheySynthMusic::CurrentChord(){return ferro_accord_courant();}
float FRicocheySynthMusic::ChordToneHz(int32 a,ERicocheyChordTone d,float hz){
    return ferro_ton(a,uint8(d),hz);
}
FRicocheyMusicBar FRicocheySynthMusic::BuildBar(uint32 g,int32 i,int32 intensite,bool haute){
    FRicocheyMusicBar r;
    ferro_sequenceur(g,i,intensite,haute,FRicocheyUserSettings::MusicVolume,&r,copierMesure);
    return r;
}
FRicocheyMusicBar FRicocheySynthMusic::BuildStinger(ERicocheyStinger type,uint32 g,bool haute,int32 i){
    FRicocheyMusicBar r;
    ferro_ponctuation(uint8(type),g,haute,i,FRicocheyUserSettings::MusicVolume,&r,copierMesure);
    return r;
}
