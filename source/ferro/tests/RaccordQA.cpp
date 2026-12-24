#include "RaccordQA.hpp"
int main(){
    raccordqa::Sequence seq;
    while(!seq.fin()){
        if(seq.perdu())seq.reprendre();
        auto o=seq.commande();
        seq.pas(o,o.lire());
    }
    seq.valider();
}
