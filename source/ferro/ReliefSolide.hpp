#pragma once
#include "ReliefParoi.hpp"

namespace reliefsolide {
extern "C" bool ferro_solide_atteint(const void*,const void*,const void*);
extern "C" bool ferro_dalle_atteinte(float,float,const void*);
template<class S>std::vector<S> densifier(const S* sommets,size_t nombre){
    reliefparoi::Reception<S> m{{},nullptr};
    reliefparoi::ferro_densifier(sommets,nombre,&m,m.copier);
    return std::move(m.points);
}
template<class V>bool atteint(const V& c,const V& t,const V& onde){
    static_assert(sizeof(V)==16);return ferro_solide_atteint(&c,&t,&onde);
}
template<class V>bool dalle(float z,float epaisseur,const V& onde){
    static_assert(sizeof(V)==16);return ferro_dalle_atteinte(z,epaisseur,&onde);
}
}
