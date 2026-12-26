// Lieux.hpp pour D3D11. Les mêmes fonctions Metal calculent le départ
// et le matin dans les cinq lieux, jusqu'au raccord avec le couloir.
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
#include "../../Scene.hpp"
#include "../../essai/trip/ImageTrip.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <stdexcept>
#include <string>

namespace tripdx {
class Ouverture {
    template<typename T> using Ptr=Microsoft::WRL::ComPtr<T>;
    using Lecture=ID3D11ShaderResourceView;
    using Ecriture=ID3D11UnorderedAccessView;
    using Cible=ID3D11RenderTargetView;
    struct Volume { Ptr<Lecture> lire; Ptr<Ecriture> ecrire; };
    struct Image { Ptr<Lecture> lire; Ptr<Cible> ecrire; };
    struct Programmes {
        Ptr<ID3D11ComputeShader> fige,lieu,lui;
        Ptr<ID3D11PixelShader> loin,image;
    };
    Ptr<ID3D11Device> gpu;
    std::filesystem::path repertoire;
    Ptr<ID3D11VertexShader> sommet;
    std::array<Programmes,2*trip::kScenes> programmes{};
    Ptr<ID3D11Buffer> camera,etat,tranche;
    Ptr<ID3D11SamplerState> lisse;
    Ptr<ID3D11RasterizerState> raster;
    Volume fixe,lieu,lui;
    Image ombres,distances;
    unsigned largeur=0,hauteur=0,tour=0;
    int cubePour=-1;

    static void verifier(HRESULT hr,const char* operation) {
        if (FAILED(hr)) throw std::runtime_error(std::string("Ouverture Direct3D : ")+operation+" ("+std::to_string(hr)+")");
    }
    Ptr<ID3DBlob> compiler(const char* nom,const char* cible,int indice) const {
        const auto place=std::to_string(indice%trip::kScenes);
        const D3D_SHADER_MACRO choix[]={{"TRIP_kScene",place.c_str()},
            {"TRIP_kMatin",indice>=trip::kScenes?"1":"0"},{nullptr,nullptr}};
        Ptr<ID3DBlob> code,erreur;
        const auto source=repertoire/(std::string(nom)+".hlsl");
        // Les deux passes plein écran développent plusieurs marches de rayons.
        // Garder les boucles HLSL pendant la compilation du film à froid.
        const UINT options=std::strcmp(cible,"ps_5_0")==0 ?
            D3DCOMPILE_SKIP_OPTIMIZATION : D3DCOMPILE_OPTIMIZATION_LEVEL2;
        const auto hr=::tripdx::compilerDX(source.c_str(),choix,nullptr,nom,cible,options,
                                         0,code.GetAddressOf(),erreur.GetAddressOf());
        if (FAILED(hr)&&erreur) throw std::runtime_error(std::string(nom)+" : "+
            std::string(static_cast<const char*>(erreur->GetBufferPointer()),erreur->GetBufferSize()));
        verifier(hr,nom);
        return code;
    }
    Programmes& choisir(int index) {
        auto& p=programmes.at(index);
        if (!p.image) {
            const auto calcul=[&](const char* n,Ptr<ID3D11ComputeShader>& sortie) {
                auto b=compiler(n,"cs_5_0",index);
                verifier(gpu->CreateComputeShader(b->GetBufferPointer(),b->GetBufferSize(),nullptr,
                    sortie.ReleaseAndGetAddressOf()),n);
            };
            const auto pixel=[&](const char* n,Ptr<ID3D11PixelShader>& sortie) {
                auto b=compiler(n,"ps_5_0",index);
                verifier(gpu->CreatePixelShader(b->GetBufferPointer(),b->GetBufferSize(),nullptr,
                    sortie.ReleaseAndGetAddressOf()),n);
            };
            calcul("ouvertureFige",p.fige); calcul("ouvertureCubeLieu",p.lieu); calcul("ouvertureCubeLui",p.lui);
            pixel("ouvertureLoin",p.loin); pixel("ouvertureImage",p.image);
        }
        return p;
    }
    Ptr<ID3D11Buffer> constant(UINT taille) const {
        Ptr<ID3D11Buffer> r;
        D3D11_BUFFER_DESC d{};
        d.BindFlags=D3D11_BIND_CONSTANT_BUFFER; d.ByteWidth=taille;
        verifier(gpu->CreateBuffer(&d,nullptr,r.GetAddressOf()),"constantes du film");
        return r;
    }
    Volume creerFilm() const {
        Volume r;
        // Champs communs sérialisés par convertir.py. Un élément de plus
        // de 2048 octets est interdit. On conserve 8192 octets comme sur Mac.
        Ptr<ID3D11Buffer> b;
        D3D11_BUFFER_DESC d{};
        d.BindFlags=D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_UNORDERED_ACCESS;
        d.ByteWidth=8192; d.MiscFlags=D3D11_RESOURCE_MISC_BUFFER_STRUCTURED; d.StructureByteStride=16;
        verifier(gpu->CreateBuffer(&d,nullptr,b.GetAddressOf()),"film");
        D3D11_SHADER_RESOURCE_VIEW_DESC s{};
        s.ViewDimension=D3D11_SRV_DIMENSION_BUFFER; s.Buffer.NumElements=512;
        D3D11_UNORDERED_ACCESS_VIEW_DESC u{};
        u.ViewDimension=D3D11_UAV_DIMENSION_BUFFER; u.Buffer.NumElements=512;
        verifier(gpu->CreateShaderResourceView(b.Get(),&s,r.lire.GetAddressOf()),"lecture du film");
        verifier(gpu->CreateUnorderedAccessView(b.Get(),&u,r.ecrire.GetAddressOf()),"écriture du film");
        return r;
    }
    Volume cube(UINT w,UINT h,UINT z) const {
        Volume r; Ptr<ID3D11Texture3D> t;
        D3D11_TEXTURE3D_DESC d{};
        d.Width=w; d.Height=h; d.Depth=z; d.Format=DXGI_FORMAT_R16_FLOAT; d.MipLevels=1;
        d.BindFlags=D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_UNORDERED_ACCESS;
        verifier(gpu->CreateTexture3D(&d,nullptr,t.GetAddressOf()),"grille de distances");
        verifier(gpu->CreateShaderResourceView(t.Get(),nullptr,r.lire.GetAddressOf()),"lecture du volume");
        verifier(gpu->CreateUnorderedAccessView(t.Get(),nullptr,r.ecrire.GetAddressOf()),"écriture du volume");
        return r;
    }
    Image image(UINT w,UINT h,DXGI_FORMAT format) const {
        Image r; Ptr<ID3D11Texture2D> t;
        D3D11_TEXTURE2D_DESC d{};
        d.Width=w; d.Height=h; d.Format=format; d.MipLevels=d.ArraySize=d.SampleDesc.Count=1;
        d.BindFlags=D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_RENDER_TARGET;
        verifier(gpu->CreateTexture2D(&d,nullptr,t.GetAddressOf()),"demi-image");
        verifier(gpu->CreateShaderResourceView(t.Get(),nullptr,r.lire.GetAddressOf()),"lecture de la demi-image");
        verifier(gpu->CreateRenderTargetView(t.Get(),nullptr,r.ecrire.GetAddressOf()),"écriture de la demi-image");
        return r;
    }
public:
    void preparer(ID3D11Device* appareil,const std::filesystem::path& dossier) {
        gpu=appareil; repertoire=dossier;
        programmes={}; largeur=hauteur=tour=0; cubePour=-1;
        auto code=compiler("voileSommet","vs_5_0",0);
        verifier(gpu->CreateVertexShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,
            sommet.ReleaseAndGetAddressOf()),"triangle du voile");
        camera=constant(sizeof(scene::Camera)); etat=constant(sizeof(imagetrip::Tampon)); tranche=constant(16);
        fixe=creerFilm(); lieu=cube(160,96,160); lui=cube(64,64,60);
        D3D11_SAMPLER_DESC d{};
        d.AddressU=d.AddressV=d.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;
        d.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR; d.MaxLOD=D3D11_FLOAT32_MAX;
        d.MaxAnisotropy=1; d.ComparisonFunc=D3D11_COMPARISON_NEVER;
        verifier(gpu->CreateSamplerState(&d,lisse.ReleaseAndGetAddressOf()),"filtre du film");
        D3D11_RASTERIZER_DESC desc{};
        desc.FillMode=D3D11_FILL_SOLID; desc.CullMode=D3D11_CULL_NONE; desc.DepthClipEnable=TRUE;
        verifier(gpu->CreateRasterizerState(&desc,raster.ReleaseAndGetAddressOf()),"tracé du film");
    }
    bool passer(ID3D11DeviceContext* ctx,const trip::Etat& e,bool confort,const scene::Camera& c,
                const imagetrip::Tampon& t,Lecture* sceneHDR,Lecture* sceneZ,Cible* sceneVoile,unsigned w,unsigned h) {
        const bool depart=imagetrip::ouverture(e,confort);
        if (!depart&&!imagetrip::matin(e)) return false;
        if (!w||!h||!gpu||!ctx||!sceneHDR||!sceneZ||!sceneVoile)
            throw std::runtime_error("Surfaces de l'ouverture Direct3D incomplètes");
        const int indice=e.scene+(depart?0:trip::kScenes);
        auto& p=choisir(indice);
        const unsigned l=std::max(1u,w/2),a=std::max(1u,h/2);
        if (l!=largeur||a!=hauteur) {
            ombres=image(l,a,DXGI_FORMAT_R16G16B16A16_FLOAT);
            distances=image(l,a,DXGI_FORMAT_R32_FLOAT);
            largeur=l; hauteur=a;
        }
        auto u=t;
        const float k=imagetrip::partPresences(e,confort);
        u.feu[2]=std::max(1.f,std::floor(l*k)); u.feu[3]=std::max(1.f,std::floor(a*k));
        ctx->UpdateSubresource(camera.Get(),0,nullptr,&c,0,0);
        ctx->UpdateSubresource(etat.Get(),0,nullptr,&u,0,0);
        Lecture* vides[17]={}; Ecriture* libre=nullptr;
        ctx->OMSetRenderTargets(0,nullptr,nullptr);
        ctx->PSSetShaderResources(0,17,vides);
        ctx->CSSetConstantBuffers(1,1,camera.GetAddressOf());
        ctx->CSSetConstantBuffers(2,1,etat.GetAddressOf());
        const auto lancer=[&](ID3D11ComputeShader* prog,Volume& cible,UINT x,UINT y,UINT z) {
            ctx->CSSetShader(prog,nullptr,0);
            ctx->CSSetUnorderedAccessViews(0,1,cible.ecrire.GetAddressOf(),nullptr);
            ctx->Dispatch(x,y,z);
            ctx->CSSetUnorderedAccessViews(0,1,&libre,nullptr);
        };
        lancer(p.fige.Get(),fixe,1,1,1);
        ctx->CSSetShaderResources(16,1,fixe.lire.GetAddressOf());
        const bool neuf=cubePour!=indice;
        const UINT z[4]={neuf?0u:20*(tour++%8),0,0,0};
        if (neuf||e.scene==1) {
            cubePour=indice;
            ctx->UpdateSubresource(tranche.Get(),0,nullptr,z,0,0);
            ctx->CSSetConstantBuffers(1,1,tranche.GetAddressOf());
            lancer(p.lieu.Get(),lieu,40,24,neuf?40:5);
        }
        lancer(p.lui.Get(),lui,16,16,15);
        ctx->CSSetShaderResources(16,1,vides);
        ctx->CSSetShader(nullptr,nullptr,0);

        ctx->IASetInputLayout(nullptr);
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->RSSetState(raster.Get());
        ctx->OMSetBlendState(nullptr,nullptr,~0u);
        ctx->OMSetDepthStencilState(nullptr,0);
        ctx->VSSetShader(sommet.Get(),nullptr,0);
        ctx->PSSetConstantBuffers(0,1,camera.GetAddressOf());
        ctx->PSSetConstantBuffers(1,1,etat.GetAddressOf());
        ctx->PSSetShaderResources(16,1,fixe.lire.GetAddressOf());
        ctx->PSSetSamplers(0,1,lisse.GetAddressOf());
        Cible* sorties[]={ombres.ecrire.Get(),distances.ecrire.Get()};
        ctx->OMSetRenderTargets(2,sorties,nullptr);
        D3D11_VIEWPORT zone{0,0,u.feu[2],u.feu[3],0,1};
        ctx->RSSetViewports(1,&zone);
        ctx->PSSetShaderResources(4,1,lieu.lire.GetAddressOf());
        ctx->PSSetShaderResources(5,1,lui.lire.GetAddressOf());
        ctx->PSSetShader(p.loin.Get(),nullptr,0);
        ctx->Draw(3,0);
        ctx->OMSetRenderTargets(1,&sceneVoile,nullptr);
        zone.Width=float(w); zone.Height=float(h);
        ctx->RSSetViewports(1,&zone);
        Lecture* vues[]={sceneHDR,sceneZ,ombres.lire.Get(),distances.lire.Get()};
        ctx->PSSetShaderResources(0,4,vues);
        ctx->PSSetShader(p.image.Get(),nullptr,0);
        ctx->Draw(3,0);
        ctx->OMSetRenderTargets(0,nullptr,nullptr);
        ctx->PSSetShaderResources(0,17,vides);
        return true;
    }
};
}
