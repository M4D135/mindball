#pragma once
#include "essai/trip/Nom.hpp"
#include <windows.h>
#include <bcrypt.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <array>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

// Utilise uniquement les bibliothèques système bcrypt et d3dcompiler déjà liées.
namespace tripdx::cache_dx {
namespace fs=std::filesystem;
using Cle=std::array<BYTE,32>;
constexpr DWORD limite=32u*1024*1024;
struct Indisponible {};

class Empreinte {
    BCRYPT_ALG_HANDLE alg=nullptr;
    BCRYPT_HASH_HANDLE h=nullptr;
public:
    Empreinte(){
        if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)throw Indisponible{};
        if(BCryptCreateHash(alg,&h,nullptr,0,nullptr,0,0)<0){
            BCryptCloseAlgorithmProvider(alg,0);throw Indisponible{};
        }
    }
    Empreinte(const Empreinte&)=delete;
    ~Empreinte(){BCryptDestroyHash(h);BCryptCloseAlgorithmProvider(alg,0);}
    void ajouter(const void* p,size_t n){
        if(n>MAXDWORD||BCryptHashData(h,(PUCHAR)p,ULONG(n),0)<0)throw Indisponible{};
    }
    void texte(const char* s){
        const size_t n=s?std::strlen(s)+1:0;
        ajouter(&n,sizeof n);if(n)ajouter(s,n);
    }
    void fichier(const fs::path& nom){
        std::ifstream f(nom,std::ios::binary);
        if(!f)throw Indisponible{};
        char ligne[16384];
        while(f.read(ligne,sizeof ligne))ajouter(ligne,sizeof ligne);
        if(f.bad()||!f.eof())throw Indisponible{};
        if(f.gcount())ajouter(ligne,size_t(f.gcount()));
    }
    Cle fin(){
        Cle r{};
        if(BCryptFinishHash(h,r.data(),ULONG(r.size()),0)<0)throw Indisponible{};
        return r;
    }
};

inline const Cle& compilateur(){
    // Une mise à jour de la DLL invalide l'ensemble, même à nom identique.
    static const Cle cle=[]{
        auto module=GetModuleHandleW(D3DCOMPILER_DLL_W);
        if(!module)throw Indisponible{};
        std::wstring nom(32768,0);
        DWORD n=GetModuleFileNameW(module,nom.data(),DWORD(nom.size()));
        if(!n||n>=nom.size())throw Indisponible{};
        nom.resize(n);
        Empreinte e;e.fichier(nom);return e.fin();
    }();
    return cle;
}

inline bool valide(const void* p,size_t n){
    if(n<32||n>limite||std::memcmp(p,"DXBC",4))return false;
    DWORD taille=0,blocs=0;
    std::memcpy(&taille,static_cast<const BYTE*>(p)+24,4);
    std::memcpy(&blocs,static_cast<const BYTE*>(p)+28,4);
    return taille==n&&blocs>0&&blocs<=(n-32)/4;
}
inline Cle controle(const Cle& cle,const void* p,size_t n){
    Empreinte e;e.ajouter(cle.data(),cle.size());e.ajouter(p,n);return e.fin();
}
inline std::string nomProgramme(const Cle& cle){
    std::string hex;
    for(BYTE b:cle)for(int i:{b>>4,b&15})hex+="0123456789abcdef"[i];
    return hex+".dxbc";
}
inline bool lire(const fs::path& nom,const Cle& cle,ID3DBlob** code){
    std::ifstream f(nom,std::ios::binary|std::ios::ate);
    if(!f)return false;
    const auto taille=std::streamoff(f.tellg());
    if(taille<64||taille>limite+32)return false;
    const auto n=size_t(taille)-32;
    Microsoft::WRL::ComPtr<ID3DBlob> b;
    if(FAILED(D3DCreateBlob(n,b.GetAddressOf())))return false;
    void* p=b->GetBufferPointer();Cle lu{};
    f.seekg(0);
    if(!f.read((char*)p,n)||!f.read((char*)lu.data(),lu.size())||
       !valide(p,n)||controle(cle,p,n)!=lu)return false;
    *code=b.Detach();return true;
}
inline void ecrire(const fs::path& nom,const Cle& cle,ID3DBlob* code){
    const auto n=code->GetBufferSize();const auto p=code->GetBufferPointer();
    if(!valide(p,n))return;
    const auto somme=controle(cle,p,n);
    const auto dossier=nom.parent_path();
    std::error_code ec;fs::create_directories(dossier,ec);
    if(ec||dossier.native().size()>=MAX_PATH-14)return;
    wchar_t temporaire[MAX_PATH];
    if(!GetTempFileNameW(dossier.c_str(),L"dx",0,temporaire))return;
    HANDLE f=CreateFileW(temporaire,GENERIC_WRITE,0,nullptr,TRUNCATE_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(f!=INVALID_HANDLE_VALUE){
        DWORD a=0,b=0;
        const bool ok=WriteFile(f,p,DWORD(n),&a,nullptr)&&a==n&&
                      WriteFile(f,somme.data(),DWORD(somme.size()),&b,nullptr)&&b==somme.size();
        if(CloseHandle(f)&&ok&&MoveFileExW(temporaire,nom.c_str(),MOVEFILE_REPLACE_EXISTING))return;
    }
    DeleteFileW(temporaire);
}
}

namespace tripdx {
inline bool traceDX(){
    static const bool actif=[]{
        const char* valeur=std::getenv("TRIP_TRACE_DX");
        return valeur&&*valeur&&*valeur!='0';
    }();
    return actif;
}
inline void journalDX(const char* etape,const char* nom="",ULONGLONG duree=0){
    if(!traceDX())return;
    // Un programme graphique n'hérite pas toujours de la console Windows.
    // En mode diagnostic uniquement, conserver les temps même si le pilote
    // se bloque avant la première image.
    static auto* journal=[]{
        const char* trace=std::getenv("TRIP_TRACE_DX");
        if(trace && !std::strcmp(trace,"2"))
            if(auto* f=std::fopen(TRIP_NOM "-DX.log","ab"))return f;
        return stderr;
    }();
    std::fprintf(journal,"[" TRIP_NOM " DX %llu] %s %s (%llu ms)\n",GetTickCount64(),etape,nom,duree);
    std::fflush(journal);
}
// Les includes externes ne figurent pas dans la clé. Avec un gestionnaire
// d'inclusion ou TRIP_CACHE_DX=0, utiliser le compilateur sans cache.
inline HRESULT WINAPI compilerDX(LPCWSTR fichier,const D3D_SHADER_MACRO* macros,ID3DInclude* inclus,
                                 LPCSTR entree,LPCSTR profil,UINT options,UINT options2,
                                 ID3DBlob** code,ID3DBlob** erreurs){
    using namespace cache_dx;
    auto compiler=[&]{
        const auto debut=GetTickCount64();
        journalDX("FXC debut",entree?entree:"");
        const auto r=D3DCompileFromFile(fichier,macros,inclus,entree,profil,options,options2,code,erreurs);
        journalDX(FAILED(r)?"FXC erreur":"FXC fin",entree?entree:"",GetTickCount64()-debut);
        return r;
    };
    const auto base=_wgetenv(L"LOCALAPPDATA");
    const auto mode=std::getenv("TRIP_CACHE_DX");
    if(!fichier||!profil||!entree||!code||inclus||(mode&&*mode=='0'))return compiler();
    Cle cle{};std::filesystem::path nom;
    try{
        auto configuration=[&](Empreinte& e){
            e.ajouter(&options,sizeof options);e.ajouter(&options2,sizeof options2);
            e.texte(entree);e.texte(profil);
            for(auto m=macros;m&&m->Name;++m){e.texte(m->Name);e.texte(m->Definition);}
            e.texte(nullptr);e.fichier(fichier);return e.fin();
        };
        // Le bytecode SM5 distribué avec le jeu est indépendant du pilote.
        // Une autre variante, un fichier tronqué ou une modification du HLSL
        // rendent le programme inutilisable. Garder alors la compilation locale.
        Empreinte paquet;paquet.texte("Trip SM5 1");
        const auto id=configuration(paquet);
        const auto voisin=fs::path(fichier).parent_path()/L"Prepares"/nomProgramme(id);
        if(lire(voisin,id,code)){
            journalDX("Paquet",entree);if(erreurs)*erreurs=nullptr;return S_OK;
        }
        if(!base||!*base)throw Indisponible{};
        Empreinte e;e.texte("Trip DXBC 1");e.ajouter(compilateur().data(),32);
        cle=configuration(e);
        nom=fs::path(base)/TRIP_NOM/L"CacheDX"/nomProgramme(cle);
        if(lire(nom,cle,code)){journalDX("Cache",entree);if(erreurs)*erreurs=nullptr;return S_OK;}
    }catch(...){return compiler();}
    const HRESULT r=compiler();
    if(SUCCEEDED(r)&&*code)try{ecrire(nom,cle,*code);}catch(...){}
    return r;
}
}
