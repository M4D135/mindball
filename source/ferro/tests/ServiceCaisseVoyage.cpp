#include "ServiceCaisseVoyage.hpp"
int main() try {
    Partie p;
    verifierCaisseVoyage(p,[](int){});
    std::puts("PASS S38 l36_o01, 1 perte, 20 pas en attente, relance hors caisse, 7 vies");
}
catch(const std::exception& e){
    std::fprintf(stderr,"ECHEC %s\n",e.what());
    return 1;
}
