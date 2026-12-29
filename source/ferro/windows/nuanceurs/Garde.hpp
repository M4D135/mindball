// Même grille, deux séries de mesures et mêmes entrées qu'en Metal.
// Les points d'entrée et leurs registres se trouvent dans programmes.json.
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <d3d11.h>
#include <d3dcompiler.h>
#include "CacheDX.hpp"
#include <wrl/client.h>
#undef TEXT
#undef interface
#include "../../essai/trip/GardeCommune.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <stdexcept>
#include <string>

namespace tripdx {
using garde::GardeU;
class Garde {
    template<typename T> using Ptr = Microsoft::WRL::ComPtr<T>;
    using Lecture = ID3D11ShaderResourceView;
    using Ecriture = ID3D11UnorderedAccessView;
    enum Passe { Mesure, Compte, Largeur, Force, Liste, Etendre, Fondre, Trainee, Rendu, Nombre };
    struct Champ {
        Ptr<Lecture> lire;
        Ptr<Ecriture> ecrire;
        Ptr<ID3D11Buffer> tampon;
    };
    Ptr<ID3D11Device> gpu;
    Ptr<ID3D11ComputeShader> passes[Nombre];
    Ptr<ID3D11Buffer> param, etalon, camera, groupes;
    Ptr<ID3D11SamplerState> lisse, proche;
    Champ mesure, cases, champ, somme, memoires[2], liste, memoireTout, montree, casesRendu, correction, forces;
    GardeU u; unsigned derniere = 0;
    garde::Suivi suivi;
    static void verifier(HRESULT hr,const char* operation) {
        if (FAILED(hr)) throw std::runtime_error(std::string("Garde Direct3D : ")+operation+" ("+std::to_string(hr)+")");
    }
    void constantes(Ptr<ID3D11Buffer>& b,UINT taille) {
        D3D11_BUFFER_DESC d{};
        d.ByteWidth=taille;
        d.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
        verifier(gpu->CreateBuffer(&d,nullptr,b.ReleaseAndGetAddressOf()),"constantes");
    }
    Champ tableau(UINT n,UINT pas) {
        Champ r;
        D3D11_BUFFER_DESC d{};
        d.ByteWidth=n*pas;
        d.StructureByteStride=pas;
        d.BindFlags=D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_UNORDERED_ACCESS;
        d.MiscFlags=D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
        verifier(gpu->CreateBuffer(&d,nullptr,r.tampon.GetAddressOf()),"tableau de mesures");
        D3D11_SHADER_RESOURCE_VIEW_DESC s{};
        s.ViewDimension=D3D11_SRV_DIMENSION_BUFFER;
        s.Buffer.NumElements=n;
        verifier(gpu->CreateShaderResourceView(r.tampon.Get(),&s,r.lire.GetAddressOf()),"lecture des mesures");
        D3D11_UNORDERED_ACCESS_VIEW_DESC v{};
        v.ViewDimension=D3D11_UAV_DIMENSION_BUFFER;
        v.Buffer.NumElements=n;
        verifier(gpu->CreateUnorderedAccessView(r.tampon.Get(),&v,r.ecrire.GetAddressOf()),"écriture des mesures");
        return r;
    }
    Champ cible(UINT largeur,UINT hauteur,DXGI_FORMAT format) {
        Champ r;
        D3D11_TEXTURE2D_DESC d{};
        d.Width=largeur; d.Height=hauteur; d.ArraySize=1; d.MipLevels=1; d.Format=format;
        d.SampleDesc.Count=1;
        d.BindFlags=D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_UNORDERED_ACCESS;
        Ptr<ID3D11Texture2D> t;
        verifier(gpu->CreateTexture2D(&d,nullptr,t.GetAddressOf()),"texture");
        verifier(gpu->CreateShaderResourceView(t.Get(),nullptr,r.lire.GetAddressOf()),"lecture de la texture");
        verifier(gpu->CreateUnorderedAccessView(t.Get(),nullptr,r.ecrire.GetAddressOf()),"écriture de la texture");
        return r;
    }
    void reserver(ID3D11DeviceContext* ctx,UINT cols,UINT lignes) {
        const UINT n=cols*lignes;
        // GardeCase contient 63 valeurs de 32 bits. Les tampons de pixels
        // restent en float4 en HLSL 5, les deux textures sont en 16 bits.
        mesure=tableau(n,16); cases=tableau(n,252); champ=tableau(n,16);
        somme=tableau(n,16); montree=tableau(n,16); casesRendu=tableau(n,252);
        for (auto& m:memoires) m=tableau(n*64,16);
        memoireTout=tableau(n*64,16);
        liste=tableau(8,4);
        D3D11_BUFFER_DESC d{};
        d.ByteWidth=32;
        d.MiscFlags=D3D11_RESOURCE_MISC_DRAWINDIRECT_ARGS;
        verifier(gpu->CreateBuffer(&d,nullptr,groupes.ReleaseAndGetAddressOf()),"groupes indirects");
        forces=cible(cols,lignes,DXGI_FORMAT_R16G16_FLOAT);
        correction=cible(cols*8,lignes*8,DXGI_FORMAT_R16G16B16A16_FLOAT);
        const UINT zero[4]={};
        for (auto* b:{&liste,&cases,&casesRendu,&memoires[0],&memoires[1],&memoireTout})
            ctx->ClearUnorderedAccessViewUint(b->ecrire.Get(),zero);
        const float noir[4]={};
        ctx->ClearUnorderedAccessViewFloat(correction.ecrire.Get(),noir);
        u.cols=cols; u.lignes=lignes; u.neuf=1;
    }
public:
    void preparer(ID3D11Device* appareil,const std::filesystem::path& dossier) {
        gpu=appareil;
        const char* noms[Nombre]={"gardeMesure","gardeCompte","gardeLargeur","gardeForce","gardeListe",
                                  "gardeEtendre","gardeFondre","gardeTrainee","gardeRendu"};
        for (int i=0;i<Nombre;++i) {
            Ptr<ID3DBlob> code,erreur;
            const auto chemin=dossier/(std::string(noms[i])+".hlsl");
            const HRESULT hr=::tripdx::compilerDX(chemin.c_str(),nullptr,nullptr,noms[i],"cs_5_0",
                D3DCOMPILE_OPTIMIZATION_LEVEL2,0,code.GetAddressOf(),erreur.GetAddressOf());
            if (FAILED(hr)&&erreur) throw std::runtime_error(std::string(noms[i])+" : "+
                std::string(static_cast<const char*>(erreur->GetBufferPointer()),erreur->GetBufferSize()));
            verifier(hr,noms[i]);
            verifier(gpu->CreateComputeShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,
                passes[i].ReleaseAndGetAddressOf()),noms[i]);
        }
        constantes(param,sizeof(GardeU));
        constantes(etalon,15*16);
        constantes(camera,sizeof(scene::Camera));
        D3D11_SAMPLER_DESC d{};
        d.AddressU=d.AddressV=d.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;
        d.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR; d.MaxLOD=D3D11_FLOAT32_MAX;
        d.ComparisonFunc=D3D11_COMPARISON_NEVER; d.MaxAnisotropy=1;
        verifier(gpu->CreateSamplerState(&d,lisse.ReleaseAndGetAddressOf()),"filtre linéaire");
        d.Filter=D3D11_FILTER_MIN_MAG_MIP_POINT;
        verifier(gpu->CreateSamplerState(&d,proche.ReleaseAndGetAddressOf()),"filtre ponctuel");
        u={};
    }
    void lier(ID3D11DeviceContext* ctx) const {
        ctx->PSSetConstantBuffers(3,1,param.GetAddressOf());
        Lecture* lectures[]={correction.lire.Get(),forces.lire.Get()};
        ctx->PSSetShaderResources(2,2,lectures);
        ctx->PSSetSamplers(0,1,lisse.GetAddressOf());
        ctx->PSSetSamplers(3,1,proche.GetAddressOf());
    }
    void passer(ID3D11DeviceContext* ctx,Lecture* imageHDR,Lecture* halo,const void* reglage,size_t taille,
                Lecture* profondeur,const scene::Scene& sc,float largeurSurHauteur,float dt,unsigned image,
                bool confort,bool tenue,bool film) {
        if (!gpu || !ctx || !imageHDR || !halo || !reglage || taille<15*16 || !(largeurSurHauteur>0))
            throw std::runtime_error("Paramètres du garde-fou Direct3D incomplets");
        constexpr UINT cols=128;
        const UINT lignes=std::clamp(UINT(std::ceil(cols/largeurSurHauteur-1e-4f)),1u,512u);
        if (!correction.ecrire || lignes!=u.lignes) reserver(ctx,cols,lignes);
        else u.neuf=image!=derniere+1 || u.maintenant>3600.f;
        derniere = image;
        garde::calculer(u,suivi,sc,largeurSurHauteur,dt,confort,tenue,film,profondeur!=nullptr,false);
        ctx->UpdateSubresource(etalon.Get(),0,nullptr,reglage,0,0);
        ctx->UpdateSubresource(camera.Get(),0,nullptr,&sc.vue,0,0);
        ctx->UpdateSubresource(param.Get(),0,nullptr,&u,0,0);
        ctx->CSSetConstantBuffers(1,1,etalon.GetAddressOf());
        ctx->CSSetConstantBuffers(2,1,param.GetAddressOf());
        ctx->CSSetConstantBuffers(10,1,camera.GetAddressOf());
        ctx->CSSetSamplers(0,1,lisse.GetAddressOf());
        ctx->CSSetSamplers(3,1,proche.GetAddressOf());
        // Un même champ est tour à tour en lecture et en écriture. Délier
        // explicitement les vues, y compris celles de l'image précédente.
        Lecture* vides[28]={};
        Ecriture* libres[4]={};
        ctx->PSSetShaderResources(2,2,vides);
        const auto lancer=[&](Passe p,Champ& compte,Champ& entree) {
            Lecture* t[28]={}; Ecriture* b[4]={};
            switch (p) {
            case Mesure: t[0]=imageHDR; t[1]=halo; b[0]=mesure.ecrire.Get(); break;
            case Compte: t[19]=entree.lire.Get(); b[0]=compte.ecrire.Get(); b[1]=champ.ecrire.Get(); break;
            case Largeur: t[21]=champ.lire.Get(); b[0]=somme.ecrire.Get(); break;
            case Force: t[22]=somme.lire.Get(); b[0]=compte.ecrire.Get(); b[1]=liste.ecrire.Get(); break;
            case Liste: b[0]=liste.ecrire.Get(); break;
            case Etendre: t[20]=cases.lire.Get(); t[27]=casesRendu.lire.Get(); b[1]=champ.ecrire.Get(); break;
            case Fondre: t[21]=champ.lire.Get(); t[24]=liste.lire.Get(); b[0]=cases.ecrire.Get(); b[3]=forces.ecrire.Get(); break;
            case Trainee:
                t[0]=imageHDR; t[1]=halo; t[3]=forces.lire.Get(); t[4]=profondeur;
                t[20]=cases.lire.Get(); t[23]=memoires[image&1].lire.Get();
                b[0]=memoires[~image&1].ecrire.Get(); b[1]=memoireTout.ecrire.Get(); b[2]=correction.ecrire.Get();
                break;
            case Rendu: t[2]=correction.lire.Get(); t[19]=mesure.lire.Get(); t[20]=cases.lire.Get(); b[0]=montree.ecrire.Get(); break;
            default: throw std::logic_error("Passe du garde-fou inconnue");
            }
            ctx->CSSetShader(passes[p].Get(),nullptr,0);
            ctx->CSSetShaderResources(0,28,t);
            ctx->CSSetUnorderedAccessViews(0,4,b,nullptr);
            if (p==Compte) ctx->Dispatch((cols*lignes+63)/64,1,1);
            else if (p==Liste) ctx->Dispatch(1,1,1);
            else if (p==Trainee) ctx->DispatchIndirect(groupes.Get(),0);
            else ctx->Dispatch((cols+7)/8,(lignes+7)/8,1);
            ctx->CSSetUnorderedAccessViews(0,4,libres,nullptr);
            ctx->CSSetShaderResources(0,28,vides);
            if (p==Liste) ctx->CopyResource(groupes.Get(),liste.tampon.Get());
        };
        for (int i=0;i<Nombre;++i) lancer(Passe(i),cases,mesure);
        GardeU v = u; garde::ferro_garde_rendu(v, confort);
        ctx->UpdateSubresource(param.Get(),0,nullptr,&v,0,0);
        for (Passe p:{Compte,Largeur,Force}) lancer(p,casesRendu,montree);
        ctx->CSSetShader(nullptr,nullptr,0);
        ctx->UpdateSubresource(param.Get(),0,nullptr,&u,0,0);
    }
};
}
