// Même état C++ et deux mêmes passes que Perception.hpp, en Direct3D 11.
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
#include "../../essai/trip/PerceptionCommune.hpp"
#include <filesystem>
#include <stdexcept>
#include <string>

namespace tripdx {
class PerceptionDX {
    template<typename T> using Ptr=Microsoft::WRL::ComPtr<T>;
    using Lecture=ID3D11ShaderResourceView;
    struct Image {
        Ptr<Lecture> lire;
        Ptr<ID3D11RenderTargetView> ecrire;
        unsigned largeur=0,hauteur=0;
    };
    Ptr<ID3D11Device> gpu;
    Ptr<ID3D11VertexShader> sommet;
    Ptr<ID3D11PixelShader> passeHist,passeImage;
    Ptr<ID3D11Buffer> camera,etat,reglages;
    Ptr<ID3D11SamplerState> lisse;
    Ptr<ID3D11RasterizerState> raster;
    imagetrip::PerceptionCommune commune;
    Image hist[2],sortie;
    imagetrip::HistoriquePerception historique;
    std::filesystem::path repertoire;

    static void verifier(HRESULT hr,const char* operation) {
        if (FAILED(hr)) throw std::runtime_error(std::string("Perception Direct3D : ")+operation+" ("+std::to_string(hr)+")");
    }
    Image creer(unsigned w,unsigned h) const {
        Image r;
        Ptr<ID3D11Texture2D> t;
        D3D11_TEXTURE2D_DESC d{};
        d.Width=r.largeur=std::max(w,1u); d.Height=r.hauteur=std::max(h,1u);
        d.MipLevels=d.ArraySize=d.SampleDesc.Count=1;
        d.Format=DXGI_FORMAT_R16G16B16A16_FLOAT;
        d.BindFlags=D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_RENDER_TARGET;
        verifier(gpu->CreateTexture2D(&d,nullptr,t.GetAddressOf()),"texture");
        verifier(gpu->CreateShaderResourceView(t.Get(),nullptr,r.lire.GetAddressOf()),"lecture");
        verifier(gpu->CreateRenderTargetView(t.Get(),nullptr,r.ecrire.GetAddressOf()),"écriture");
        return r;
    }
public:
    void vider() {
        hist[0]={}; hist[1]={}; sortie={}; historique={}; commune={};
    }
    void preparer(ID3D11Device* appareil,const std::filesystem::path& dossier,bool differe=false) {
        gpu=appareil; vider();repertoire=dossier;
        if(!differe)compilerPasses();
    }
private:
    void compilerPasses(){
        const auto& dossier=repertoire;
        const auto compiler=[&](const char* n,const char* cible) {
            Ptr<ID3DBlob> code,erreur;
            const auto source=dossier/(std::string(n)+".hlsl");
            const HRESULT hr=::tripdx::compilerDX(source.c_str(),nullptr,nullptr,n,cible,D3DCOMPILE_OPTIMIZATION_LEVEL2,
                                                 0,code.GetAddressOf(),erreur.GetAddressOf());
            if (FAILED(hr)&&erreur) throw std::runtime_error(std::string(n)+" : "+
                std::string(static_cast<const char*>(erreur->GetBufferPointer()),erreur->GetBufferSize()));
            verifier(hr,n);
            return code;
        };
        const auto pixel=[&](const char* n,Ptr<ID3D11PixelShader>& cible) {
            auto code=compiler(n,"ps_5_0");
            verifier(gpu->CreatePixelShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,
                    cible.ReleaseAndGetAddressOf()),n);
        };
        auto code=compiler("voileSommet","vs_5_0");
        verifier(gpu->CreateVertexShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,
                 sommet.ReleaseAndGetAddressOf()),"triangle du voile");
        pixel("pc_historique",passeHist);
        pixel("perceptionImage",passeImage);
        const auto tampon=[&](UINT taille,Ptr<ID3D11Buffer>& b) {
            D3D11_BUFFER_DESC d{};
            d.BindFlags=D3D11_BIND_CONSTANT_BUFFER; d.ByteWidth=taille;
            verifier(gpu->CreateBuffer(&d,nullptr,b.ReleaseAndGetAddressOf()),"constantes");
        };
        tampon(sizeof(scene::Camera),camera);
        tampon(sizeof(imagetrip::Tampon),etat);
        tampon(sizeof(imagetrip::PerceptionU),reglages);
        D3D11_SAMPLER_DESC d{};
        d.AddressU=d.AddressV=d.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;
        d.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR; d.MaxLOD=D3D11_FLOAT32_MAX;
        d.MaxAnisotropy=1; d.ComparisonFunc=D3D11_COMPARISON_NEVER;
        verifier(gpu->CreateSamplerState(&d,lisse.ReleaseAndGetAddressOf()),"filtre linéaire");
        D3D11_RASTERIZER_DESC desc{};
        desc.FillMode=D3D11_FILL_SOLID; desc.CullMode=D3D11_CULL_NONE; desc.DepthClipEnable=TRUE;
        verifier(gpu->CreateRasterizerState(&desc,raster.ReleaseAndGetAddressOf()),"tracé des effets");
    }

public:
    Lecture* passer(ID3D11DeviceContext* ctx,Lecture* scene,const scene::Camera& cam,const imagetrip::Tampon& t,
                    const trip::Etat& e,bool confort,float dt,unsigned image,unsigned w,unsigned h,bool pause) {
        if (!scene||!w||!h) return scene;
        const bool changer=w!=sortie.largeur || h!=sortie.hauteur || !sortie.lire;
        const auto u=commune.calculer(cam,t,e,confort,dt,image,changer);
        if (!u) return scene;
        if(!passeImage)compilerPasses();
        if (changer) {
            hist[0]=creer(w/2,h/2); hist[1]=creer(w/2,h/2);
            sortie=creer(w,h); historique={};
        }
        ctx->UpdateSubresource(camera.Get(),0,nullptr,&cam,0,0);
        ctx->UpdateSubresource(etat.Get(),0,nullptr,&t,0,0);
        ctx->UpdateSubresource(reglages.Get(),0,nullptr,&*u,0,0);
        ID3D11Buffer* param[]={camera.Get(),etat.Get(),reglages.Get()};
        ctx->PSSetConstantBuffers(0,3,param);
        ctx->PSSetSamplers(0,1,lisse.GetAddressOf());
        ctx->VSSetShader(sommet.Get(),nullptr,0);
        ctx->IASetInputLayout(nullptr);
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->RSSetState(raster.Get());
        ctx->OMSetBlendState(nullptr,nullptr,~0u);
        ctx->OMSetDepthStencilState(nullptr,0);
        const auto peindre=[&](ID3D11PixelShader* ps,const Image& destination,const Image& autre) {
            D3D11_VIEWPORT v{0,0,float(destination.largeur),float(destination.hauteur),0,1};
            ctx->RSSetViewports(1,&v);
            ctx->OMSetRenderTargets(1,destination.ecrire.GetAddressOf(),nullptr);
            Lecture* vues[]={scene,autre.lire.Get()};
            ctx->PSSetShaderResources(0,2,vues);
            ctx->PSSetShader(ps,nullptr,0);
            ctx->Draw(3,0);
            ctx->OMSetRenderTargets(0,nullptr,nullptr);
            Lecture* vide[2]={};
            ctx->PSSetShaderResources(0,2,vide);
        };
        const unsigned src=historique.courant;
        const unsigned dst=historique.destination(*u,pause);
        if (dst!=src) peindre(passeHist.Get(),hist[dst],hist[src]);
        peindre(passeImage.Get(),sortie,hist[dst]);
        return sortie.lire.Get();
    }
};
}
