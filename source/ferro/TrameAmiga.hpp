#pragma once
#include "RicocheyLevelData.h"

namespace trameamiga {
// Découpes partagées par le maillage, la bille, la coque et la caméra.
// Ces volets ne sont ni des rectangles dessinés devant le sas ni une
// copie des données de The Light Corridor.
inline FRicocheyHoleData decoupe(float x,float y,float l,float h){
    FRicocheyHoleData trou;
    trou.X=x;trou.Y=y;trou.Width=l;trou.Height=h;
    return trou;
}
inline bool habillage(const FRicocheyGateData& porte){return porte.Cover=="amiga-dalle"||porte.Cover=="amiga-volets"||porte.Cover=="amiga-pilier";}
inline void adapter(FRicocheyStageData& secteur,int prochain){
    if(prochain<2||prochain>4)return; // garder l'intro et sa première vraie cloison
    for(auto& porte:secteur.Gates){
        const auto id=porte.Id;
        if(prochain==2&&(id=="l02_g00"||id=="l02_g01")){
            const float signe=id=="l02_g00"?1.f:-1.f;
            // Une dalle attachée au plafond/sol, sans baguette de fermeture.
            // Le recadrage moteur fait joindre ce vide à son vrai bord.
            const float l=id=="l02_g00"?636.f:587.f;
            porte.Holes.Reset();porte.Holes.Add(decoupe(signe*166.f,signe*520.f,l,361.f));
            porte.Cover="amiga-dalle";
        }else if(prochain==3&&id=="l03_g01"){
            // Deux vantaux pleines largeurs, ouverture lente dans la hauteur.
            auto trou=decoupe(0.f,0.f,1590.f,318.f);
            trou.Mode="double_guillotine";trou.Axis="y";trou.Period=5.8f;trou.Phase=.71f;
            porte.Holes.Reset();porte.Holes.Add(trou);
            porte.Cover="amiga-volets";
        }else if(prochain==4&&id=="l04_g01"){
            // Montant vertical. Les dégagements sont des trous réels ;
            // le centre solide n'existe qu'une fois dans la scène.
            porte.Holes.Reset();
            for(float signe:{-1.f,1.f})
                porte.Holes.Add(decoupe(signe*247.f,0.f,302.f,1120.f));
            porte.Cover="amiga-pilier";
        }
    }
}
}
