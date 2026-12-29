#pragma once
#include <windows.h>
#include <xinput.h>
#include "RicocheyGamepadControls.h"
#include <algorithm>
#include <cstddef>

namespace win {
class EvenementsPad;
struct GestesPad;
extern "C" {
    void* ferro_xinput_creer();
    void ferro_xinput_detruire(void*);
    bool ferro_xinput_supportee(void*);
    bool ferro_xinput_branchee(void*);
    bool ferro_xinput_echantillon(void*,DWORD*,XINPUT_GAMEPAD*);
    void ferro_pad_initialiser(EvenementsPad&);
    void ferro_pad_proteger(EvenementsPad&);
    void ferro_pad_actualiser(EvenementsPad&,const XINPUT_GAMEPAD&,DWORD,bool,GestesPad&);
}

class XInput {
    void* instance=ferro_xinput_creer();
public:
    XInput()=default;
    ~XInput(){ferro_xinput_detruire(instance);}
    XInput(const XInput&)=delete;
    XInput& operator=(const XInput&)=delete;
    bool supportee()const{return ferro_xinput_supportee(instance);}
    bool branchee()const{return ferro_xinput_branchee(instance);}
    XINPUT_GAMEPAD echantillon(DWORD& source){
        XINPUT_GAMEPAD p{};
        ferro_xinput_echantillon(instance,&source,&p);
        return p;
    }
};
struct GestesPad {
    FVector2D axe{};
    bool nouveauA=false,nouveauB=false,nouveauMenu=false,nouveauY=false,nouvelleAction=false,nouvelleVisee=false;
    bool avance=false,turbo=false,service=false,visee=false,disponible=false;
    int direction=0;
};
class alignas(8) EvenementsPad {
    std::byte etat[48];
public:
    EvenementsPad(){ferro_pad_initialiser(*this);}
    void proteger(){ferro_pad_proteger(*this);}
    GestesPad actualiser(const XINPUT_GAMEPAD& p,DWORD id,bool active){
        GestesPad g;
        ferro_pad_actualiser(*this,p,id,active,g);
        return g;
    }
};
static_assert(sizeof(EvenementsPad)==48 && sizeof(GestesPad)==32 && offsetof(GestesPad,direction)==28);
static_assert(sizeof(XINPUT_GAMEPAD)==12 && offsetof(XINPUT_GAMEPAD,sThumbRX)==8);
}
