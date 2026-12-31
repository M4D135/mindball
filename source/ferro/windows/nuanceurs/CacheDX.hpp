#pragma once
#include "essai/trip/Nom.hpp"
#include <windows.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <filesystem>
#include <fstream>
#include <array>
#include <string>

// Préparateur et lecteur partagent ferro-dxbc. L'hôte fournit le nom
// de l'application pour le dossier utilisateur et le journal facultatif.
namespace tripdx {
extern "C" void ferro_journal_dx(LPCSTR,LPCSTR,LPCSTR,ULONGLONG);
extern "C" HRESULT WINAPI ferro_compiler_dx(LPCSTR,LPCWSTR,const D3D_SHADER_MACRO*,
    ID3DInclude*,LPCSTR,LPCSTR,UINT,UINT,ID3DBlob**,ID3DBlob**);

inline void journalDX(LPCSTR etape,LPCSTR nom="",ULONGLONG duree=0){
    ferro_journal_dx(TRIP_NOM,etape,nom,duree);
}
inline HRESULT WINAPI compilerDX(LPCWSTR fichier,const D3D_SHADER_MACRO* macros,ID3DInclude* inclus,
                                 LPCSTR entree,LPCSTR profil,UINT options,UINT options2,
                                 ID3DBlob** code,ID3DBlob** erreurs){
    return ferro_compiler_dx(TRIP_NOM,fichier,macros,inclus,entree,profil,options,options2,code,erreurs);
}
}
