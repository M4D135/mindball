#pragma once
#include "HorlogeMusique.hpp"
namespace son::detail {
struct DubGanja;
struct StereoDub {float gauche,droite;};
extern "C" StereoDub ricochey_dub(DubGanja*,int,int,int,const float*,bool,bool);
struct DubGanja {
    using Stereo=StereoDub;
    int ancienTemps=-1;
    bool relais=false;
    float gain=0.f;
    float poids() const{return musique::lisse(gain);}
    float fond() const{return 1.f-.54f*poids();}
    float accompagnement() const{return 1.f-.45f*poids();}
    Stereo pas(int i,int n,int hz,const std::array<float,4>& accord,bool demande,bool confort){
        return ricochey_dub(this,i,n,hz,accord.data(),demande,confort);
    }
};
static_assert(sizeof(DubGanja)==12 && sizeof(StereoDub)==8);
}
