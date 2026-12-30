#pragma once
#include "GalerieVitree.hpp"
namespace ateliermagnetique {
extern "C" bool ferro_atelier_lointain(float,float,float,float);
inline bool simplifie(float zProche,float focale,float ecranH,float h){
    return ferro_atelier_lointain(zProche,focale,ecranH,h);
}
template<class S>std::vector<S> maillage(bool mobile,bool loin=false){
    return accessoires::modele<S>(6+int(mobile)+2*int(loin));
}
}
