#pragma once
#include "RicocheyLevelData.h"
#include <cstdint>

namespace infini {
// Une respiration de trois salles dans certains blocs de 32, jamais au
// départ ni à la position des ascenseurs/doubles guillotines (3 et 7 mod 8).
inline int positionSyncope(uint64_t bloc,uint64_t graine){
    uint64_t hasard=graine^((bloc+1)*0x7d80bfb50b26a969ULL);
    hasard=(hasard^(hasard>>30))*0xbf58476d1ce4e5b9ULL;
    hasard=(hasard^(hasard>>27))*0x94d049bb133111ebULL;
    hasard^=hasard>>31;
    if((hasard&3)==0)return -1;
    return (bloc==0?16:0)+8*int((hasard>>4)%(bloc==0?2u:4u));
}

inline int salleSyncope(uint64_t index,uint64_t graine){
    if(index<16)return -1;
    const auto bloc=index/32;
    int debut=positionSyncope(bloc,graine);
    if(debut<0)return -1;
    // Si les deux triptyques se suivent à huit secteurs d'écart, décaler
    // le second d'un seul cran. La position 24 reste toujours inchangée,
    // donc le tirage brut du bloc précédent suffit, même sur une reprise.
    if(debut==0&&bloc&&positionSyncope(bloc-1,graine)==24)debut=8;
    const int salle=int(index%32)-debut;
    return salle>=0&&salle<3?salle:-1;
}

inline FRicocheyStageData construireSyncope(FRicocheyStageData s,int salle,uint64_t index,uint64_t graine){
    struct Salle {
        const char* nom;
        const char* forme;
        const char* axe;
        const char* couleur;
        float largeur[3], hauteur[3],z[3];
        float impulsion, periode, longueur;
    };
    constexpr Salle salles[]{
        {"BALANCE", "rect","x","e4a462",{750,660,718},{465,414,439},{1300,2500,4620},25,4.0f,6260},
        {"SEQUENCEUR", "round","y","9cf9ff",{710,634,696},{460,422,451},{1300,2280,3260},18,3.2f,5550},
        {"ECHAPPEE", "losange","x","ffabed",{710,782,820},{464,493,514},{1300,2740,4900},16,4.8f,6950}
    };
    const auto& a=salles[salle];
    uint64_t variation=graine^(0xe37a6f0401e56979ULL+index*0x85e879f6aed267adULL);
    variation=(variation^(variation>>30))*0xbf58476d1ce4e5b9ULL;
    variation=(variation^(variation>>27))*0x94d049bb133111ebULL;
    variation^=variation>>31;
    const float nuance=12.f*float(variation>>40)*(1.f/16777216.f);
    const int sens=((graine^index)&1u)?-1:1;
    s.Name=FString::Printf("DERIVE %llu / %s",static_cast<unsigned long long>(index+1),a.nom);
    s.Span=a.longueur+nuance*11;
    s.Theme.GalerieAbyssale=s.Theme.AtelierMagnetique=s.Theme.ArcadeFantome=false;
    s.Gates.Reset();
    s.Obstacles.Reset();
    for(int k=0;k<3;++k){
        FRicocheyGateData porte;
        porte.Id=FString::Printf("syncope-%d-porte-%d",salle,k);
        porte.Z=a.z[k]+nuance*float(3+k);
        porte.Thickness=95+12*k;
        porte.Color=a.couleur;
        FRicocheyHoleData trou;
        trou.Shape=a.forme;
        trou.Width=a.largeur[k]+nuance*2;
        trou.Height=a.hauteur[k]+nuance;
        const int signe=k%2?-sens:sens;
        if(salle==0) trou.X=float(signe*(k==1?28:15));
        if(salle==1) trou.Y=float(signe*12);
        if(k!=0||salle==1){
            trou.Mode="slider";
            trou.Axis=a.axe;
            trou.Amplitude=a.impulsion;
            trou.Period=a.periode+nuance*.035f;
            trou.Phase=.71f*float(k)+.11f*nuance+(sens<0?3.141593f:0.f);
        }
        porte.Holes.Add(trou);
        s.Gates.Add(porte);
    }
    // Groupes hors de l’axe, en impériale, paires alternées, puis peigne
    // évasé. Ce sont des volumes du jeu, ni une toile de fond ni un calque.
    for(int k=0;k<3;++k){
        const int compte=salle==1?2:4;
        for(int p=0;p<compte;++p){
            FRicocheyObstacleData o;
            o.Id=FString::Printf("syncope-%d-cargo-%d-%d",salle,k,p);
            o.Shape=salle==0?(p/2?"cylinder":"box"):salle==1?(k%2?"sphere":"cylinder"):(p%2?"cone":"pyramid");
            o.Color=a.couleur;
            const float distance=salle==0?530.f:salle==1?480.f:810.f;
            const float ecart=salle==0?95.f:salle==1?72.f:155.f;
            o.Z=s.Gates[k].Z+distance+ecart*float(p/2)+(salle==1&&p?ecart:0);
            o.X=float((p%2?-sens:sens))*(222.f+float(p/2)*24.f+nuance);
            o.Y=float((salle==1?(k%2?1:-1):(p/2?1:-1)))*float(55+12*k);
            o.Width=78+8*(p/2);o.Height=100+8*k;o.Depth=72+9*(p/2);
            o.bBreakable=true;o.HitPoints=1+(salle==2);
            if(salle==1||salle==2){
                o.Mode="move_x"; o.Amplitude=12+4*(p/2);
                o.Speed=salle==1?1.8f:1.15f;
                o.Phase=.61f*float(p)+.23f*float(k);
            }
            s.Obstacles.Add(o);
        }
    }
    return s;
}
}
