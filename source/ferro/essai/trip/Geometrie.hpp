#pragma once
#include <vector>

namespace jeutrip {
// L'interface Rust est compacte. Chaque moteur ajoute son propre alignement GPU.
struct SommetBloc { float p[3], n[3]; };
static_assert(sizeof(SommetBloc) == 24);
extern "C" const SommetBloc* trip_bloc_biseaute();

template<class Sommet> std::vector<Sommet> blocBiseaute(){
    const auto* sommets = trip_bloc_biseaute();
    std::vector<Sommet> m;
    m.reserve(900);
    for(int i=0;i<900;++i){
        const auto& [p,n] = sommets[i];
        m.push_back(Sommet{{p[0],p[1],p[2]},{n[0],n[1],n[2]}});
    }
    return m;
}
}
