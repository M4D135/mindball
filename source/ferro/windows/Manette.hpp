#pragma once
#include <windows.h>
#include <xinput.h>
#include "RicocheyGamepadControls.h"
#include <algorithm>
#include <cmath>

namespace win {
class XInput {
    using Lire=DWORD (WINAPI*)(DWORD,XINPUT_STATE*);
    HMODULE bibliotheque=nullptr;
    Lire lire=nullptr;
    DWORD indice=XUSER_MAX_COUNT;
    ULONGLONG sonder=0;
public:
    XInput(){
        for(const auto dll:{L"xinput1_4.dll",L"xinput9_1_0.dll"}){
            auto m=LoadLibraryExW(dll,nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
            if(!m)continue;
            if(auto p=GetProcAddress(m,"XInputGetState")){
                bibliotheque=m;lire=reinterpret_cast<Lire>(p);break;
            }
            FreeLibrary(m);
        }
    }
    ~XInput(){if(bibliotheque)FreeLibrary(bibliotheque);}
    XInput(const XInput&)=delete;
    XInput& operator=(const XInput&)=delete;
    bool supportee()const{return lire!=nullptr;}
    bool branchee()const{return indice<XUSER_MAX_COUNT;}
    XINPUT_GAMEPAD echantillon(DWORD& source){
        source=XUSER_MAX_COUNT;
        if(!lire)return {};
        XINPUT_STATE etat{};
        if(branchee()){
            if(lire(indice,&etat)==ERROR_SUCCESS){source=indice;return etat.Gamepad;}
            indice=XUSER_MAX_COUNT;
            sonder=GetTickCount64()+125;
        }
        const auto maintenant=GetTickCount64();
        if(maintenant<sonder)return {};
        sonder=maintenant+250;
        for(DWORD j=0;j<XUSER_MAX_COUNT;++j)if(lire(j,&etat)==ERROR_SUCCESS){
            indice=source=j;
            return etat.Gamepad;
        }
        return {};
    }
};
struct EntreePad {
    FVector2D axe{};
    bool confirme=false,retour=false,menu=false,avanceBis=false,boostBis=false,titre=false;
    static EntreePad lire(const XINPUT_GAMEPAD& p){
        auto axe=[](SHORT v){
            const auto x=v<0?v/32768.f:v/32767.f;
            return std::abs(x)>.05f?std::copysign((std::abs(x)-.05f)/.95f,x):0.f;
        };
        const auto b=[&](WORD masque){return (p.wButtons&masque)!=0;};
        return {{std::clamp(axe(p.sThumbLX)+axe(p.sThumbRX)+int(b(XINPUT_GAMEPAD_DPAD_RIGHT))-int(b(XINPUT_GAMEPAD_DPAD_LEFT)),-1.f,1.f),
                 std::clamp(axe(p.sThumbLY)+axe(p.sThumbRY)+int(b(XINPUT_GAMEPAD_DPAD_UP))-int(b(XINPUT_GAMEPAD_DPAD_DOWN)),-1.f,1.f)},
                 b(XINPUT_GAMEPAD_A),b(XINPUT_GAMEPAD_B),b(XINPUT_GAMEPAD_START),
                 b(XINPUT_GAMEPAD_RIGHT_SHOULDER)||p.bRightTrigger>=128,
                 b(XINPUT_GAMEPAD_X)||b(XINPUT_GAMEPAD_LEFT_SHOULDER)||p.bLeftTrigger>=128,b(XINPUT_GAMEPAD_Y)};
    }
};
struct GestesPad {
    FVector2D axe{};
    bool nouveauA=false,nouveauB=false,nouveauMenu=false,nouveauY=false,nouvelleAction=false,nouvelleVisee=false;
    bool avance=false,turbo=false,service=false,visee=false,disponible=false;
    int direction=0;
};
class EvenementsPad {
    DWORD source=XUSER_MAX_COUNT;
    EntreePad ancien;
    bool arme=false,bloqueA=false,bloqueB=false,bloqueRT=false,bloqueLT=false,bloqueVisee=false;
    int derniereDirection=0;
    static int direction(FVector2D v) {
        if(std::abs(v.X)>=std::abs(v.Y))return v.X>.55?1:v.X<-.55?-1:0;
        return v.Y<-.55?1:v.Y>.55?-1:0;
    }
public:
    void proteger(){
        bloqueA|=ancien.confirme;bloqueB|=ancien.retour;
        bloqueRT|=ancien.avanceBis;bloqueLT|=ancien.boostBis;
        bloqueVisee|=FRicocheyGamepadControls::HasDirectionalIntent(ancien.axe);
    }
    GestesPad actualiser(const XINPUT_GAMEPAD& etat,DWORD id,bool active){
        using Pad=FRicocheyGamepadControls;
        GestesPad g;const auto p=EntreePad::lire(etat);
        if(id>=XUSER_MAX_COUNT||!active||id!=source||!arme){
            source=id;arme=active&&id<XUSER_MAX_COUNT;ancien=p;
            bloqueA=p.confirme;bloqueB=p.retour;bloqueRT=p.avanceBis;bloqueLT=p.boostBis;
            bloqueVisee=Pad::HasDirectionalIntent(p.axe);
            derniereDirection=direction(p.axe);
            return g;
        }
        if(!p.confirme)bloqueA=false;
        if(!p.retour)bloqueB=false;
        if(!p.avanceBis)bloqueRT=false;
        if(!p.boostBis)bloqueLT=false;
        if(!Pad::HasDirectionalIntent(p.axe))bloqueVisee=false;
        auto d=bloqueVisee?0:direction(p.axe);
        if(!bloqueVisee&&!d&&std::max(std::abs(p.axe.X),std::abs(p.axe.Y))>.40)d=derniereDirection;
        g.direction=d&&d!=derniereDirection?d:0;
        derniereDirection=d;g.disponible=true;g.axe=bloqueVisee?FVector2D{}:p.axe;
        g.nouveauA=p.confirme&&!ancien.confirme&&!bloqueA;
        g.nouveauB=p.retour&&!ancien.retour&&!bloqueB;
        g.nouveauMenu=p.menu&&!ancien.menu;
        g.nouveauY=p.titre&&!ancien.titre;
        g.avance=(p.confirme&&!bloqueA)||(p.avanceBis&&!bloqueRT);
        g.turbo=(p.retour&&!bloqueB)||(p.boostBis&&!bloqueLT);
        g.service=g.nouveauA||(p.avanceBis&&!ancien.avanceBis&&!bloqueRT);
        g.nouvelleAction=(p.avanceBis&&!ancien.avanceBis&&!bloqueRT)||(p.boostBis&&!ancien.boostBis&&!bloqueLT);
        g.visee=Pad::HasDirectionalIntent(g.axe);
        g.nouvelleVisee=g.visee&&!Pad::HasDirectionalIntent(ancien.axe);
        ancien=p;
        return g;
    }
};
}
