#pragma once
#include "Portes.hpp"

namespace reliefporte {
extern "C" void ferro_relief_porte(const portes::Sommet*,size_t,void*,
    void(*)(void*,const portes::Sommet*,size_t));
inline std::vector<portes::Sommet> densifier(const std::vector<portes::Sommet>& source){
    std::vector<portes::Sommet> sortie;
    ferro_relief_porte(source.data(),source.size(),&sortie,
        [](void* cible,const portes::Sommet* p,size_t n) noexcept {
            static_cast<std::vector<portes::Sommet>*>(cible)->assign(p,p+n);
        });
    return sortie;
}
}
