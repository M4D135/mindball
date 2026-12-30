#pragma once
#include <array>
#include <cstddef>
#include <cstring>
#include <type_traits>
#include <vector>

namespace navetter01 {
enum Matiere { Email, Metal, Sombre, Ambre, Pilote, Visiere, Verriere, Nombre };
struct Nuancier { std::array<float,4> couleur; float rugosite,metal,emission; };
static_assert(sizeof(Nuancier)==28 && Nombre==7);
extern "C" const std::array<Nuancier,Nombre> ferro_palette_navette;
inline const auto& materiaux=ferro_palette_navette;
inline constexpr float largeur=139.f,hauteur=77.f,longueur=232.f;
inline constexpr unsigned budgetTriangles=4550;

template<class Sommet> using Groupes=std::array<std::vector<Sommet>,Nombre>;
extern "C" void ferro_navette(void*,void(*)(void*,std::size_t,const void*,std::size_t));
template<class Sommet> Groupes<Sommet> maillage(){
    static_assert(sizeof(Sommet)==32 && std::is_trivially_copyable_v<Sommet>);
    Groupes<Sommet> lots;
    ferro_navette(&lots,[](void* destination,std::size_t i,const void* points,std::size_t n){
        auto& m=(*static_cast<Groupes<Sommet>*>(destination))[i];
        m.resize(n);
        if(n)std::memcpy(m.data(),points,n*sizeof(Sommet));
    });
    return lots;
}
}
