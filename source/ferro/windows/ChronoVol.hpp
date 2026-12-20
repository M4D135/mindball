#pragma once
#include <atomic>
#include <cstring>
#include <chrono>
#include <fstream>
#include <thread>
#include <vector>
namespace chronovol {
using H=std::chrono::steady_clock;
inline double ms(H::time_point t){return std::chrono::duration<double,std::milli>(H::now()-t).count();}
struct Ligne {
    double t=0,total=0,messages=0,pad=0,pas=0,depot=0,titre=0,reprise=0,taille=0,scene=0,gpu=0,textures=0,present=0,hud=0,transfert=0,gdi=0;
    int n=0,s=0,vies=0,bloque=0,fin=0;
    long long tick=0;
    double z=0;
    HRESULT code=E_FAIL;
};
inline Ligne image;
inline bool dynamique=false;
inline std::atomic<const char*> phase{"debut"};
inline std::atomic<unsigned> numero{0};
struct Montre {
    double &sortie;
    const char* avant;
    H::time_point debut;
    Montre(double& temps,const char* nom):sortie(temps),avant(phase.exchange(nom)),debut(H::now()){}
    ~Montre(){sortie+=ms(debut);phase=avant;}
};
}
