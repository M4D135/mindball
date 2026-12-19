#include "RouteVoyage.hpp"
#include <cassert>
#include <initializer_list>
#include <cstdio>

int main(){
    using namespace routevoyage;
    using A=Action;using E=EtatV3;
    constexpr struct Cas {bool ancien;E v3;A principal,annexe;} cas[]{
        {false,E::Absent,A::CreerCapsules,A::Aucune},
        {true,E::Absent,A::ReprendreAncien,A::CreerCapsules},
        {false,E::Actif,A::ReprendreCapsules,A::Aucune},
        {true,E::Actif,A::ReprendreCapsules,A::ReprendreAncien},
        {false,E::Invalide,A::Aucune,A::Aucune},
        {true,E::Invalide,A::ReprendreAncien,A::Aucune},
        {false,E::Termine,A::RecommencerCapsules,A::Aucune},
        {true,E::Termine,A::ReprendreAncien,A::RecommencerCapsules},
    };
    for(const auto& c:cas){
        const auto choix=orienter(c.ancien,c.v3);
        assert(choix.principale==c.principal&&choix.secondaire==c.annexe&&choix.capsules==c.v3);
        for(const auto a:{A::Aucune,A::ReprendreAncien,A::CreerCapsules,A::ReprendreCapsules,A::RecommencerCapsules})
            assert(autorise(choix,a)==(a!=A::Aucune&&(a==c.principal||a==c.annexe)));
    }
    puts("Voyage : 8 choix de démarrage, 40 autorisations exactes ; ancien conservé.");
}
