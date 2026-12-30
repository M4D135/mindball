#pragma once
#include "ReliefParoi.hpp"

namespace accessoires {
extern "C" void ferro_accessoire(int,void*,reliefparoi::Livraison);
template<class S>std::vector<S> modele(int id){
    reliefparoi::Reception<S> m{{},nullptr};
    ferro_accessoire(id,&m,m.copier);
    return std::move(m.points);
}
}
