#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <d3d11.h>
#include <d3dcompiler.h>
#include "../nuanceurs/CacheDX.hpp"
#include <wrl/client.h>
#undef TEXT
#undef interface
#include "../../essai/trip/DessinRencontre.hpp"
#include <filesystem>
#include <future>
#include <stdexcept>
#include <string>

namespace tripdx {
// Les volumes, instances, paramètres et l'ordre du peintre proviennent de
// RencontresImage.hpp, également utilisé par le rendu Metal.
class RencontresDX {
    template<class T> using Objet=Microsoft::WRL::ComPtr<T>;
    using Code=Objet<ID3DBlob>;
    Objet<ID3D11Device> carte;
    Objet<ID3D11VertexShader> sommets;
    Objet<ID3D11Buffer> sceneGPU,ciblesGPU;
    Objet<ID3D11ShaderResourceView> vue;
    std::array<Objet<ID3D11PixelShader>,rencontre::kNombre> programmes;
    std::array<std::future<Code>,rencontre::kNombre> compilations;
    std::filesystem::path racine;
    bool anticiper=true;
    static void exiger(HRESULT h,const char* nom){
        if(FAILED(h))throw std::runtime_error(std::string("Direct3D, rencontre : ")+nom+" ("+std::to_string(h)+")");
    }
    static Code compiler(const std::filesystem::path& fichier,const char* entree,const char* profil){
        Code code,erreurs;
        const HRESULT h=::tripdx::compilerDX(fichier.c_str(),nullptr,nullptr,entree,profil,
                                          D3DCOMPILE_OPTIMIZATION_LEVEL1,0,&code,&erreurs);
        if(FAILED(h)){
            std::string message=fichier.parent_path().filename().string()+"/"+entree;
            if(erreurs)message+=" : "+std::string(static_cast<const char*>(erreurs->GetBufferPointer()),erreurs->GetBufferSize());
            exiger(h,message.c_str());
        }
        return code;
    }
    // Ne jamais retenir le contexte immédiat sur le fil de compilation.
    void annoncer(int q){
        if(!rencontre::fiche(q)||programmes[q]||compilations[q].valid())return;
        auto fichier=racine/rencontre::nomFichier(q)/"rcPixel.hlsl";
        compilations[q]=std::async(std::launch::async,[fichier]{return compiler(fichier,"rcPixel","ps_5_0");});
    }
    ID3D11PixelShader* pixel(int q){
        if(!rencontre::fiche(q))throw std::runtime_error("Indice de rencontre incorrect");
        if(!programmes[q]){
            annoncer(q);
            auto code=compilations[q].get();
            exiger(carte->CreatePixelShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,&programmes[q]),"rcPixel");
        }
        return programmes[q].Get();
    }
public:
    void preparer(ID3D11Device* device,const std::filesystem::path& dossierHLSL,bool enJeu=true){
        anticiper=enJeu;
        carte=device;racine=dossierHLSL/"rencontres";
        // Un même cube en bande de 14 sommets pour toutes les rencontres.
        auto vs=compiler(racine/"Butin"/"rcSommet.hlsl","rcSommet","vs_5_0");
        exiger(carte->CreateVertexShader(vs->GetBufferPointer(),vs->GetBufferSize(),nullptr,&sommets),"rcSommet");
        D3D11_BUFFER_DESC b{};
        b.Usage=D3D11_USAGE_DEFAULT;b.ByteWidth=sizeof(rencontre::SceneVue);b.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
        exiger(carte->CreateBuffer(&b,nullptr,&sceneGPU),"RcScene");
        b.ByteWidth=sizeof(rencontre::CiblesVue);b.BindFlags=D3D11_BIND_SHADER_RESOURCE;
        b.MiscFlags=D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;b.StructureByteStride=sizeof(rencontre::CibleVue);
        exiger(carte->CreateBuffer(&b,nullptr,&ciblesGPU),"RcCible");
        D3D11_SHADER_RESOURCE_VIEW_DESC d{};
        d.Format=DXGI_FORMAT_UNKNOWN;d.ViewDimension=D3D11_SRV_DIMENSION_BUFFER;
        d.Buffer.NumElements=rencontre::kCibles+1;
        exiger(carte->CreateShaderResourceView(ciblesGPU.Get(),&d,&vue),"vue RcCible");
        if(anticiper)annoncer(rencontre::kButin);
    }
    // L'appelant a lié la cible HDR, la profondeur (LEQUAL, écrite), le mélange
    // prémultiplié et le viewport du monde. Les deux faces du cube sont utiles.
    void dessiner(ID3D11DeviceContext* ctx,const scene::Scene& sc,const Partie& jeu,bool confort,unsigned hauteur){
        if(!jeu.enTrip())return;
        const auto& a=jeu.jeuTrip().aventure;
        if(anticiper){annoncer(a.programme.quoi);annoncer(a.programme.salle);}
        jeutrip::projeterRencontres(jeu,sc,confort,float(hauteur),[&](const rencontre::Rencontre& r,rencontre::SceneVue s,float plan){
            rencontre::CiblesVue t{};
            const int n=rencontre::preparerCibles(r,s,0,0,plan,t);
            if(!n)return;
            auto* ps=pixel(r.quoi);
            ctx->UpdateSubresource(sceneGPU.Get(),0,nullptr,&s,0,0);
            ctx->UpdateSubresource(ciblesGPU.Get(),0,nullptr,t.data(),0,0);
            ctx->IASetInputLayout(nullptr);ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
            ctx->VSSetShader(sommets.Get(),nullptr,0);ctx->PSSetShader(ps,nullptr,0);
            ID3D11Buffer* b=sceneGPU.Get();ID3D11ShaderResourceView* t1=vue.Get();
            ctx->VSSetConstantBuffers(0,1,&b);ctx->PSSetConstantBuffers(0,1,&b);
            ctx->VSSetShaderResources(1,1,&t1);ctx->PSSetShaderResources(1,1,&t1);
            ctx->DrawInstanced(14,UINT(n),0,0);
            b=nullptr;t1=nullptr;
            ctx->VSSetConstantBuffers(0,1,&b);ctx->PSSetConstantBuffers(0,1,&b);
            ctx->VSSetShaderResources(1,1,&t1);ctx->PSSetShaderResources(1,1,&t1);
        });
    }
};
}
