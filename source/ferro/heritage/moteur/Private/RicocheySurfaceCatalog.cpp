#include "RicocheySurfaceCatalog.h"

namespace {
extern "C" {
size_t ferro_matieres_total();
void ferro_matiere(size_t,void*,void(*)(void*,const char*,size_t,const float*));
size_t ferro_matiere_indice(const char*,size_t,int32,bool);
}
const TArray<FRicocheySurfacePreset>& catalogueSurfaces(){
    static const auto valeurs=[] {
        TArray<FRicocheySurfacePreset> v;
        v.resize(ferro_matieres_total());
        for(size_t i=0;i<v.size();++i)ferro_matiere(i,&v[i],
            [](void* sortie,const char* nom,size_t n,const float* f) noexcept {
                *static_cast<FRicocheySurfacePreset*>(sortie)={FName(nom,n),{f[0],f[1],f[2],f[3]},
                    f[4],f[5],f[6],f[7],f[8],f[9],f[10],f[11],f[12],f[13],f[14]};
            });
        return v;
    }();
    return valeurs;
}
}
const FRicocheySurfacePreset& FRicocheySurfaceCatalog::Resolve(const FString& s){
    return catalogueSurfaces()[ferro_matiere_indice(s.data(),s.size(),0,false)];
}
FString FRicocheySurfaceCatalog::EffectiveToken(const FString&,const FString& s,int32 index,int32){
    return catalogueSurfaces()[ferro_matiere_indice(s.data(),s.size(),index,true)].Token;
}
TArray<FName> FRicocheySurfaceCatalog::Tokens()
{
    TArray<FName> Result;
    Result.Reserve(catalogueSurfaces().Num());
    for (const FRicocheySurfacePreset& Preset : catalogueSurfaces())
    {
        Result.Add(Preset.Token);
    }
    return Result;
}

FString FRicocheySurfaceCatalog::TextureObjectPath(const FName Token, const TCHAR* Suffix)
{
    const FString Name = Resolve(Token.ToString()).Token.ToString();
    const FString Asset = FString::Printf(TEXT("T_%s_%s"), *Name, Suffix);
    return FString::Printf(
        TEXT("/Game/Ricochey/Art/Surfaces/%s/%s.%s"),
        *Name,
        *Asset,
        *Asset);
}
