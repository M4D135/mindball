#include "CoqueDecalage.hpp"
int main(){
    Partie p;
    return coquetest::verifier(p,[](auto,bool,auto,int){return true;})?0:1;
}
