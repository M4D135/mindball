#pragma once
#if defined(RICOCHEY_QA) && RICOCHEY_QA
#include "RepriseLocale.hpp"
#include "../RepriseLootVol.hpp"

namespace win {
// Uniquement pour le dossier neuf créé par la recette Win32.
// Ne reçoit jamais de chemin V1/V2 ni de destination d'un profil réel.
inline bool sauverLootQA(const std::filesystem::path& dossier,const voyage::loot::Point& p){
    const auto octets=voyage::loot::encoder(p);
    if(octets.empty()||dossier.empty())return false;
    const auto cible=dossier/L"Voyage-Prisme-Loot3.sauve";
    const auto provisoire=dossier/L".capsules-qualification.tmp";
    {
        Poignee fichier(CreateFileW(provisoire.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,
                                     FILE_ATTRIBUTE_NORMAL,nullptr));
        if(!fichier)return false;
        DWORD n=0;
        if(!WriteFile(fichier.get(),octets.data(),DWORD(octets.size()),&n,nullptr)
           || n!=octets.size() || !FlushFileBuffers(fichier.get())){
            // Le dossier synthétique reste propriétaire du temporaire.
            return false;
        }
    }
    const bool valide=MoveFileExW(provisoire.c_str(),cible.c_str(),
                                   MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0;
    if(!valide)DeleteFileW(provisoire.c_str());
    return valide;
}
}
#endif
