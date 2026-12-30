#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>
#include <cstdint>
#include <cstring>
#include <type_traits>
#include <vector>

// Les pilotes reçoivent le même maillage de Ferro. Metal peut demander
// des indices pour ne stocker qu'une fois chaque sommet de la grille.
namespace reliefparoi {
inline constexpr int travers=48,longueur=128;
inline constexpr float profondeurMax=26.f,vitesse=2030.f,train=368.f;
struct Intervalle{float debut,fin;};
struct Profil{float profondeur,radiale,transversale,longitudinale;};
using Livraison=void(*)(void*,const void*,size_t,const uint16_t*,size_t);
extern "C" {
void ferro_cube(void*,Livraison);
void ferro_grille(int,int,bool,void*,Livraison);
void ferro_densifier(const void*,size_t,void*,Livraison);
float ferro_rayon(float);
Intervalle ferro_zone(const void*,const void*,int,const void*);
int ferro_face(const void*,const void*,const void*,const void*);
Profil ferro_profil_onde(float,float,float,float);
}
template<class S>struct Reception {
    static_assert(sizeof(S)==32 && alignof(S)==16 && std::is_trivially_copyable_v<S>);
    std::vector<S> points;
    std::vector<uint16_t>* indices;
    static void copier(void* cible,const void* p,size_t n,const uint16_t* i,size_t k) noexcept {
        auto& m=*static_cast<Reception*>(cible);
        m.points.resize(n);
        if(n)std::memcpy(m.points.data(),p,n*sizeof(S));
        if(m.indices&&k)m.indices->assign(i,i+k);
    }
};
template<class S>std::vector<S> cube(){
    Reception<S> m{{},nullptr};
    ferro_cube(&m,m.copier);
    return std::move(m.points);
}
template<class S>std::vector<S> maillage(int nt=travers,int nz=longueur,std::vector<uint16_t>* indices=nullptr){
    Reception<S> m{{},indices};
    if(indices)indices->clear();
    ferro_grille(nt,nz,indices!=nullptr,&m,m.copier);
    return std::move(m.points);
}
inline float rayon(float age){return ferro_rayon(age);}
template<class V>Intervalle zone(const V& c,const V& t,int face,const V& onde){
    static_assert(sizeof(V)==16);return ferro_zone(&c,&t,face,&onde);
}
template<class V>int face(const V& c,const V& t,const V& demi,const V& onde){
    static_assert(sizeof(V)==16);return ferro_face(&c,&t,&demi,&onde);
}
inline Profil profil(float distance,float age,float bord,float joint){
    return ferro_profil_onde(distance,age,bord,joint);
}
}
