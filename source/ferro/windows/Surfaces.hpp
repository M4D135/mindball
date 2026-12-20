#pragma once
#include <wincodec.h>
#include <wrl/client.h>
#include <filesystem>
#include <algorithm>
#include <stdexcept>
#include <vector>

namespace win {
using Microsoft::WRL::ComPtr;
inline void verifier(HRESULT,const char*);
struct AppartementCom {
    HRESULT resultat=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    AppartementCom(){if(resultat!=RPC_E_CHANGED_MODE)verifier(resultat,"Initialisation du décodage WIC");}
    ~AppartementCom(){if(SUCCEEDED(resultat))CoUninitialize();}
};
class Surfaces {
    AppartementCom com;
    ComPtr<IWICImagingFactory> codec;
public:
    Surfaces(){
        verifier(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&codec)),
                 "Création du décodeur PNG Windows");
    }
    struct Pixels {UINT w,h;std::vector<unsigned char> data;};
    Pixels lire(const std::filesystem::path& fichier){
        ComPtr<IWICBitmapDecoder> decoder;
        verifier(codec->CreateDecoderFromFilename(fichier.c_str(),nullptr,GENERIC_READ,
            WICDecodeMetadataCacheOnDemand,&decoder),"Texture de surface introuvable");
        ComPtr<IWICBitmapFrameDecode> image;
        verifier(decoder->GetFrame(0,&image),"Image PNG absente");
        UINT w=0,h=0;
        verifier(image->GetSize(&w,&h),"Dimensions PNG illisibles");
        if(w==0||h==0||w>4096||h>4096)throw std::runtime_error("Dimensions PNG hors contrat");
        ComPtr<IWICBitmapSource> source=image;
        ComPtr<IWICBitmapScaler> echelle;
        if(std::max(w,h)>512){
            const auto m=std::max(w,h);
            w=std::max(1u,w*512/m);h=std::max(1u,h*512/m);
            verifier(codec->CreateBitmapScaler(&echelle),"Redimensionneur de surface");
            verifier(echelle->Initialize(image.Get(),w,h,WICBitmapInterpolationModeFant),"Conversion vers 512 px");
            source=echelle;
        }
        ComPtr<IWICFormatConverter> convertisseur;
        verifier(codec->CreateFormatConverter(&convertisseur),"Convertisseur RGBA");
        verifier(convertisseur->Initialize(source.Get(),GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,
            nullptr,0,WICBitmapPaletteTypeCustom),"Conversion RGBA");
        std::vector<unsigned char> data(size_t(w)*h*4);
        verifier(convertisseur->CopyPixels(nullptr,w*4,UINT(data.size()),data.data()),"Lecture de la surface PNG");
        return {w,h,std::move(data)};
    }
    ComPtr<ID3D11ShaderResourceView> png(ID3D11Device* gpu,ID3D11DeviceContext* cmd,
                                       const std::filesystem::path& fichier,bool sRGB){
        const auto [w,h,data]=lire(fichier);
        D3D11_TEXTURE2D_DESC t{};
        t.Width=w;t.Height=h;t.ArraySize=1;t.SampleDesc.Count=1;t.Usage=D3D11_USAGE_DEFAULT;
        t.BindFlags=D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;
        t.Format=sRGB?DXGI_FORMAT_R8G8B8A8_UNORM_SRGB:DXGI_FORMAT_R8G8B8A8_UNORM;
        t.MiscFlags=D3D11_RESOURCE_MISC_GENERATE_MIPS;
        ComPtr<ID3D11Texture2D> texture;
        verifier(gpu->CreateTexture2D(&t,nullptr,&texture),"Téléversement de la surface");
        ComPtr<ID3D11ShaderResourceView> ref;
        verifier(gpu->CreateShaderResourceView(texture.Get(),nullptr,&ref),"Vue de la surface Direct3D");
        cmd->UpdateSubresource(texture.Get(),0,nullptr,data.data(),w*4,0);
        cmd->GenerateMips(ref.Get());
        return ref;
    }
};
}
