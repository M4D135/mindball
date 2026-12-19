#pragma once
#include <algorithm>

namespace win {
class HorlogePas {
    double attente=0;
public:
    static constexpr double pas=1./120.;
    void reinitialiser() {attente=0;}
    void ajouter(double secondes){attente=std::min(.10,attente+std::max(0.,secondes));}
    bool prelever(){
        if(attente<pas)return false;
        attente-=pas;return true;
    }
};
}
