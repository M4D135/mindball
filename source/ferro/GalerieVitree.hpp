#pragma once
#include "Accessoires.hpp"
#include <array>
namespace galerievitree {
inline constexpr float retrait=465.f;
struct Pt {float x,y,z;};
enum Element {Vitres,Fond,Traverse,Lisere,Meduse,Bobine,Masselotte,BorneFantome};
struct Objet {Element type;Pt p,t;float nuance;};
struct Galerie {float w,h,base,span,proche,loin;std::uint32_t graine;bool magnetique,arcade;};
static_assert(sizeof(Galerie)==32 && sizeof(Objet)==32 && offsetof(Objet,nuance)==28);
extern "C" void ferro_galerie(const Galerie&,void*,void(*)(void*,const Objet&));
template<class Ajouter> void cellule(bool magnetique,float w,float h,float base,float span,float proche,float loin,
                                   std::uint32_t graine,Ajouter ajouter,bool arcade=false){
    const Galerie g{w,h,base,span,proche,loin,graine,magnetique,arcade};
    ferro_galerie(g,&ajouter,[](void* appel,const Objet& d) noexcept{(*static_cast<Ajouter*>(appel))(d);});
}
template<class Ajouter> void bassin(float w,float h,float base,float span,float proche,float loin,
                                   std::uint32_t graine,Ajouter ajouter){
    cellule(false,w,h,base,span,proche,loin,graine,ajouter);
}
template<class S>std::vector<S> meduse(){return accessoires::modele<S>(10);}
}
