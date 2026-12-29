#include "RicocheyModeCatalog.h"
namespace {
struct ModeNatif {
    const char* textes[3]; size_t longueurs[3]; float accent[4];
    int32 taille; ERicocheyRunMode numero; bool disponible,procedural;
};
static_assert(sizeof(ModeNatif)==72);
extern "C" {
ModeNatif ferro_mode(ERicocheyRunMode);
size_t ferro_modes_total();
ERicocheyRunMode ferro_mode_voisin(ERicocheyRunMode,int32);
bool ferro_mode_accessible(ERicocheyRunMode,bool,bool);
}
FRicocheyModeDefinition lireMode(ERicocheyRunMode mode){
    const auto m=ferro_mode(mode);
    auto texte=[&](size_t i){return FString(m.textes[i],m.longueurs[i]);};
    return {m.numero,texte(0),texte(1),texte(2),{m.accent[0],m.accent[1],m.accent[2],m.accent[3]},
            m.taille,m.disponible,m.procedural};
}
}
const TArray<FRicocheyModeDefinition>& FRicocheyModeCatalog::MainModes(){
    static const auto modes=[]{
        TArray<FRicocheyModeDefinition> v;
        const auto n=ferro_modes_total();
        for(size_t i=0;i<n;++i)v.push_back(lireMode(ERicocheyRunMode(i)));
        return v;
    }();
    return modes;
}
const FRicocheyModeDefinition& FRicocheyModeCatalog::Definition(ERicocheyRunMode m){
    static const auto defi=lireMode(ERicocheyRunMode::Daily);
    if(m==ERicocheyRunMode::Daily)return defi;
    const auto& v=MainModes();
    return v[v.IsValidIndex(int(m))?int(m):0];
}
ERicocheyRunMode FRicocheyModeCatalog::Step(ERicocheyRunMode m,int32 d){return ferro_mode_voisin(m,d);}
bool FRicocheyModeCatalog::CanStart(ERicocheyRunMode m,bool complet){
    return ferro_mode_accessible(m,complet,UE_BUILD_SHIPPING!=0);
}
