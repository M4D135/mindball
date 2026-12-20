#pragma once
#include "RenduVirages.hpp"

namespace virageslocal {
using renduvirages::Sortie;
using Microsoft::WRL::ComPtr;

// La surface flip appartient uniquement au vol. Le pont et les deux bandes
// d'aide restent en GDI sur le parent. La souris reste routée vers le parent.
struct Presentation {
    struct Surface {
        HWND enfant;
        explicit Surface(HWND parent):enfant(CreateWindowExW(WS_EX_NOACTIVATE,L"STATIC",nullptr,
                WS_CHILD|WS_VISIBLE|WS_DISABLED|SS_OWNERDRAW,0,0,1,1,parent,nullptr,GetModuleHandleW(nullptr),nullptr)){
            renduvirages::require(enfant!=nullptr,"Surface DXGI");
        }
        ~Surface(){if(IsWindow(enfant))DestroyWindow(enfant);}
    } surface;
    ComPtr<IDXGISwapChain1> chaine;
    ComPtr<ID3D11Texture2D> tampon;
    ComPtr<ID3D11RenderTargetView> cible;
    unsigned presents=0,masques=0;
    bool occulte=false;
    static int bande(int h){return std::min(36,h/4);}
    void taille(int w,int h){
        const int bord=bande(h);
        if(w>0&&h>0)MoveWindow(surface.enfant,0,bord,w,h-2*bord,TRUE);
    }
    Presentation(HWND parent,renduvirages::GPU& gpu,int w,int h):surface(parent){
        using namespace renduvirages;
        taille(w,h);
        ComPtr<IDXGIFactory2> usine;
        ok(gpu.adaptateur->GetParent(IID_PPV_ARGS(&usine)),"IDXGIFactory2");
        DXGI_SWAP_CHAIN_DESC1 desc{};
        desc.Width=W;desc.Height=H;desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
        desc.SampleDesc.Count=1;desc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;
        desc.BufferCount=2;desc.Scaling=DXGI_SCALING_STRETCH;
        desc.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
        ok(usine->CreateSwapChainForHwnd(gpu.device.Get(),surface.enfant,&desc,nullptr,nullptr,&chaine),
            "CreateSwapChainForHwnd FLIP_DISCARD");
        ok(usine->MakeWindowAssociation(parent,DXGI_MWA_NO_ALT_ENTER),"MakeWindowAssociation");
        ok(chaine->GetBuffer(0,IID_PPV_ARGS(&tampon)),"Tampon DXGI");
        ok(gpu.device->CreateRenderTargetView(tampon.Get(),nullptr,&cible),"Cible DXGI");
        std::puts("DXGI FLIP_DISCARD 640x414 tampons=2");std::fflush(stdout);
    }
    void presenter(renduvirages::GPU& gpu,bool cachee,bool synchroniser){
        const UINT intervalle=(!cachee||synchroniser)?1:0;
        const auto hr=chaine->Present(intervalle,0);
        if(FAILED(hr)){
            std::printf("DXGI Present=0x%08X retrait=0x%08X\n",unsigned(hr),unsigned(gpu.device->GetDeviceRemovedReason()));
            std::fflush(stdout);
            renduvirages::ok(hr,"Present DXGI, aucun repli");
        }
        occulte=hr==DXGI_STATUS_OCCLUDED;
        if(occulte)++masques;
        if(++presents==1){
            std::printf("DXGI premier Present=0x%08X sync=%u fenetre_cachee=%u\n",unsigned(hr),intervalle,unsigned(cachee));
            std::fflush(stdout);
        }
    }
};
}
