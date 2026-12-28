#pragma once
#include "essai/trip/Nom.hpp"
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <d3d11.h>
#include <wincodec.h>
#include <wrl/client.h>
#undef TEXT
#undef interface
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

namespace tripdx {
class FichiersDX {
    template<class T> using Objet=Microsoft::WRL::ComPtr<T>;
    using Vue=Objet<ID3D11ShaderResourceView>;
    using Cartes=std::array<Vue,3>;
    using Chemin=std::filesystem::path;
    using Octets=std::vector<std::uint8_t>;
    Objet<ID3D11Device> carte;
    Objet<ID3D11DeviceContext> commandes;
    Objet<IWICImagingFactory> wic;
    Chemin racine;
    Vue panorama;
    std::map<std::string,Cartes> cache;
    static constexpr UINT cote=512;
    static void exiger(HRESULT h,const char* nom){
        if(FAILED(h))throw std::runtime_error(std::string(TRIP_NOM " : ")+nom+" ("+std::to_string(h)+")");
    }
    static Octets bruts(const Chemin& nom,UINT largeur,UINT hauteur,bool hdr){
        std::ifstream fichier(nom,std::ios::binary);
        if(hdr){
            std::uint32_t dimensions[2]{};
            fichier.read(reinterpret_cast<char*>(dimensions),sizeof dimensions);
            if(dimensions[0]!=largeur||dimensions[1]!=hauteur)throw std::runtime_error("Panorama HDR absent ou incorrect");
        }
        Octets donnees(size_t(largeur)*hauteur*(hdr?8:4));
        if(!fichier.read(reinterpret_cast<char*>(donnees.data()),donnees.size())||fichier.peek()!=std::char_traits<char>::eof())
            throw std::runtime_error("Texture absente ou tronquée : "+nom.filename().string());
        return donnees;
    }
    Octets lirePNG(const Chemin& nom, UINT dimension=cote){
        Objet<IWICBitmapDecoder> lecteur;
        exiger(wic->CreateDecoderFromFilename(nom.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&lecteur),"lecture d'une surface PNG");
        Objet<IWICBitmapFrameDecode> image;
        exiger(lecteur->GetFrame(0,&image),"lecture de l'image");
        UINT w=0,h=0;
        exiger(image->GetSize(&w,&h),"dimensions de la surface");
        if(w!=dimension||h!=dimension)throw std::runtime_error("Dimensions incorrectes : "+nom.filename().string());
        Objet<IWICFormatConverter> convertisseur;
        exiger(wic->CreateFormatConverter(&convertisseur),"convertisseur RGBA");
        exiger(convertisseur->Initialize(image.Get(),GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom),"conversion de la surface");
        Octets pixels(w*h*4);
        exiger(convertisseur->CopyPixels(nullptr,w*4,UINT(pixels.size()),pixels.data()),"décodage de la surface");
        return pixels;
    }
    Vue texture(const Octets& donnees,UINT w,UINT h,DXGI_FORMAT format){
        D3D11_TEXTURE2D_DESC t{};
        t.Width=w;t.Height=h;t.ArraySize=1;t.SampleDesc.Count=1;t.Format=format;
        t.BindFlags=D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;
        t.MiscFlags=D3D11_RESOURCE_MISC_GENERATE_MIPS;
        Objet<ID3D11Texture2D> image;
        exiger(carte->CreateTexture2D(&t,nullptr,&image),"texture du couloir");
        Vue vue;
        exiger(carte->CreateShaderResourceView(image.Get(),nullptr,&vue),"vue du couloir");
        commandes->UpdateSubresource(image.Get(),0,nullptr,donnees.data(),UINT(donnees.size()/h),0);
        commandes->GenerateMips(vue.Get());
        return vue;
    }
public:
    void preparer(ID3D11Device* appareil,ID3D11DeviceContext* contexte,const Chemin& ressources){
        carte=appareil;commandes=contexte;racine=ressources;cache.clear();
        exiger(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(wic.ReleaseAndGetAddressOf())),"initialisation WIC");
        panorama=texture(bruts(racine/L"Neons.rgba16f",1024,512,true),1024,512,DXGI_FORMAT_R16G16B16A16_FLOAT);
    }
    ID3D11ShaderResourceView* neons() const{return panorama.Get();}
    Vue imagePlan(const Chemin& nom,bool srgb,UINT taille=2048){
        return texture(lirePNG(nom,taille),taille,taille,
            srgb?DXGI_FORMAT_R8G8B8A8_UNORM_SRGB:DXGI_FORMAT_R8G8B8A8_UNORM);
    }
    const Cartes& cartes(std::string token){
        if(token.empty())token="riveted_steel";
        if(auto i=cache.find(token);i!=cache.end())return i->second;
        const auto dossier=racine/L"Surfaces";
        const std::string prefixe="T_"+token;
        Cartes jeu{
            texture(lirePNG(dossier/(prefixe+"_BC.png")),cote,cote,DXGI_FORMAT_R8G8B8A8_UNORM_SRGB),
            texture(lirePNG(dossier/(prefixe+"_N.png")),cote,cote,DXGI_FORMAT_R8G8B8A8_UNORM),
            texture(bruts(dossier/(prefixe+"_ORME.rgba"),cote,cote,false),cote,cote,DXGI_FORMAT_R8G8B8A8_UNORM)
        };
        return cache.emplace(token,std::move(jeu)).first->second;
    }
    void capturer(ID3D11Texture2D* ecran,const Chemin& nom){
        D3D11_TEXTURE2D_DESC d{};ecran->GetDesc(&d);
        if(d.Format!=DXGI_FORMAT_B8G8R8A8_UNORM||d.SampleDesc.Count!=1||d.MipLevels!=1||d.ArraySize!=1)
            throw std::runtime_error("Une capture attend une image BGRA8 résolue");
        d.Usage=D3D11_USAGE_STAGING;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;d.MiscFlags=0;d.BindFlags=0;
        Objet<ID3D11Texture2D> cpu;
        exiger(carte->CreateTexture2D(&d,nullptr,&cpu),"mémoire de capture");
        commandes->CopyResource(cpu.Get(),ecran);
        // Comme l'image Metal (CGImageAlphaNoneSkipFirst), le PNG porte les
        // trois canaux visibles. Le pas de ligne du pilote peut contenir du vide.
        const UINT pas=d.Width*3;
        Octets bgr(size_t(pas)*d.Height);
        D3D11_MAPPED_SUBRESOURCE lecture{};
        exiger(commandes->Map(cpu.Get(),0,D3D11_MAP_READ,0,&lecture),"lecture de l'écran");
        for(UINT y=0;y<d.Height;++y){
            const auto* ligne=static_cast<const std::uint8_t*>(lecture.pData)+size_t(y)*lecture.RowPitch;
            auto* p=bgr.data()+size_t(y)*pas;
            for(UINT x=0;x<d.Width;++x)for(UINT c=0;c<3;++c)p[x*3+c]=ligne[x*4+c];
        }
        commandes->Unmap(cpu.Get(),0);
        Objet<IWICStream> flux;
        exiger(wic->CreateStream(&flux),"flux de la capture");
        exiger(flux->InitializeFromFilename(nom.c_str(),GENERIC_WRITE),"création du fichier PNG");
        Objet<IWICBitmapEncoder> encodeur;
        exiger(wic->CreateEncoder(GUID_ContainerFormatPng,nullptr,&encodeur),"encodeur PNG");
        exiger(encodeur->Initialize(flux.Get(),WICBitmapEncoderNoCache),"initialisation de la capture");
        Objet<IWICBitmapFrameEncode> image;
        exiger(encodeur->CreateNewFrame(&image,nullptr),"image PNG");
        exiger(image->Initialize(nullptr),"initialisation de l'image");
        exiger(image->SetSize(d.Width,d.Height),"dimensions de l'image");
        WICPixelFormatGUID format=GUID_WICPixelFormat24bppBGR;
        exiger(image->SetPixelFormat(&format),"format de capture");
        if(format!=GUID_WICPixelFormat24bppBGR)throw std::runtime_error("Le codec PNG ne prend pas le BGR 24 bits");
        exiger(image->WritePixels(d.Height,pas,UINT(bgr.size()),bgr.data()),"écriture des pixels");
        exiger(image->Commit(),"fermeture de l'image");exiger(encodeur->Commit(),"fermeture du PNG");
    }
};
}
