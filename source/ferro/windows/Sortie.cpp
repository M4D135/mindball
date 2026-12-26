#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#undef UNICODE
#undef _UNICODE
#include <windows.h>
#include <mmsystem.h>
#include <mmreg.h>
#undef TEXT
#undef interface
#include "../Son.hpp"
#include <array>
#include <atomic>
#include <thread>

namespace son {
namespace {
HWAVEOUT sortie;
HANDLE reveil;
std::thread travail;
std::atomic_bool actif;
constexpr int trames=480;
std::array<std::array<float,trames*2>,3> pcm;
std::array<WAVEHDR,3> tampons;
unsigned prepares=0;
std::array<uint64,3> marqueurs{};
bool remplir(unsigned i){
    marqueurs[i]=detail::melanger(pcm[i].data(),trames);
    return waveOutWrite(sortie,&tampons[i],sizeof(WAVEHDR))==MMSYSERR_NOERROR;
}
}
void fermer(){
    actif=false;
    if(reveil)SetEvent(reveil);
    if(travail.joinable())travail.join();
    if(sortie){
        waveOutReset(sortie);
        for(unsigned i=0;i<prepares;++i)waveOutUnprepareHeader(sortie,&tampons[i],sizeof(WAVEHDR));
        waveOutClose(sortie);sortie=nullptr;
        detail::arreter();
    }
    prepares=0;
    if(reveil){CloseHandle(reveil);reveil=nullptr;}
}
bool ouvrir(){
    if(sortie)return true;
    reveil=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    if(!reveil)return false;
    WAVEFORMATEX f{WAVE_FORMAT_IEEE_FLOAT,2,detail::frequence,detail::frequence*8,8,32,0};
    if(waveOutOpen(&sortie,WAVE_MAPPER,&f,reinterpret_cast<DWORD_PTR>(reveil),0,CALLBACK_EVENT)!=MMSYSERR_NOERROR){
        sortie=nullptr;fermer();return false;
    }
    detail::demarrer();
    for(unsigned i=0;i<tampons.size();++i){
        auto& t=tampons[i];t={};
        t.lpData=reinterpret_cast<char*>(pcm[i].data());t.dwBufferLength=sizeof(pcm[i]);
        if(waveOutPrepareHeader(sortie,&t,sizeof(WAVEHDR))!=MMSYSERR_NOERROR){fermer();return false;}
        ++prepares;
        if(!remplir(i)){fermer();return false;}
    }
    actif=true;
    travail=std::thread([]{
        unsigned joue=0;
        while(actif){
            WaitForSingleObject(reveil,50);
            if(!actif)break;
            for(unsigned n=0;n<tampons.size()&&(tampons[joue].dwFlags&WHDR_DONE);++n){
                detail::publierPhaseJouee(marqueurs[joue]);
                if(!remplir(joue)){actif=false;break;}
                joue=(joue+1)%unsigned(tampons.size());
            }
        }
    });
    return true;
}
}
