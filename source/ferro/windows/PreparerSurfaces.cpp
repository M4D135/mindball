// Préparation du paquet uniquement. Relire le PNG produit par le même
// chemin WIC que le jeu avant de l'accepter dans le dossier d'essai.
#define NOMINMAX
#include <windows.h>
#include <d3d11.h>
#include "Surfaces.hpp"
#include <iostream>
#include <system_error>
#include <chrono>
#include <string>
namespace win {
inline void verifier(HRESULT h,const char* nom){
    if(FAILED(h))throw std::system_error(static_cast<int>(h),std::system_category(),nom);
}
}
namespace fs=std::filesystem;
using namespace win;
static void enregistrer(IWICImagingFactory* codec,const fs::path& chemin,const Surfaces::Pixels& img){
    ComPtr<IWICStream> sortie;
    verifier(codec->CreateStream(&sortie),"Flux");
    verifier(sortie->InitializeFromFilename(chemin.c_str(),GENERIC_WRITE),"Destination");
    ComPtr<IWICBitmapEncoder> enc;
    verifier(codec->CreateEncoder(GUID_ContainerFormatPng,nullptr,&enc),"Encodeur PNG");
    verifier(enc->Initialize(sortie.Get(),WICBitmapEncoderNoCache),"Flux PNG");
    ComPtr<IWICBitmapFrameEncode> frame;
    verifier(enc->CreateNewFrame(&frame,nullptr),"Image");
    verifier(frame->Initialize(nullptr),"Initialisation");
    verifier(frame->SetSize(img.w,img.h),"Dimensions");
    auto format=GUID_WICPixelFormat32bppBGRA;
    verifier(frame->SetPixelFormat(&format),"Format");
    if(!IsEqualGUID(format,GUID_WICPixelFormat32bppBGRA))throw std::runtime_error("Format PNG inattendu");
    auto bgra=img.data;
    for(size_t i=0;i<bgra.size();i+=4)std::swap(bgra[i],bgra[i+2]);
    verifier(frame->WritePixels(img.h,4*img.w,UINT(bgra.size()),bgra.data()),"Ecriture");
    verifier(frame->Commit(),"Fin image");
    verifier(enc->Commit(),"Fin PNG");
}
int wmain(int argc,wchar_t** argv)try{
    if(argc!=3)return 2;
    const fs::path entree=argv[1],sortie=argv[2];
    if(!fs::is_directory(entree)||!fs::create_directory(sortie))throw std::runtime_error("Exiger un dossier neuf");
    Surfaces surfaces;
    ComPtr<IWICImagingFactory> codec;
    verifier(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&codec)),"WIC");
    using H=std::chrono::steady_clock;
    const auto ms=[](H::time_point t){return std::chrono::duration<double,std::milli>(H::now()-t).count();};
    unsigned nombre=0;
    for(const auto& f:fs::directory_iterator(entree)){
        const auto nom=f.path().filename();
        if(!f.is_regular_file()||!(nom.wstring().ends_with(L"_BC.png")||nom.wstring().ends_with(L"_N.png")))continue;
        auto debut=H::now();
        auto a=surfaces.lire(f.path());
        const auto avant=ms(debut);
        enregistrer(codec.Get(),sortie/nom,a);
        debut=H::now();
        auto b=surfaces.lire(sortie/nom);
        const auto apres=ms(debut);
        if(a.w!=b.w||a.h!=b.h||a.data!=b.data)throw std::runtime_error("Pixels differents "+nom.string());
        std::cout<<nom.string()<<" "<<a.w<<" "<<a.h<<" "<<avant<<" "<<apres<<" identique\n";
        ++nombre;
    }
    if(!nombre)return 3;
    std::cout<<"OK "<<nombre<<" images RGBA identiques\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
