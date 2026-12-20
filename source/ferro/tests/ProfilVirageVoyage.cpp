#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#undef UNICODE
#undef _UNICODE
#include <windows.h>
#include <shlobj.h>
#include "windows/DepotVoyageV3.hpp"
#undef TEXT
#undef interface
#include "ProfilVirageVoyage.hpp"

namespace profilvirage {
struct DepotWindows {
    win::RepriseLocale classique,ferro;
    win::DepotVoyageV3 depot;
    explicit DepotWindows(const fs::path& base)
        :classique(base/L"Voyage-Prisme.sauve"),ferro(base/L"Voyage-Prisme-FERRO2.sauve",2),depot(base){}
    bool temoins(){
        return classique.sauver(v1,{})&&ferro.sauver(v2,{});
    }
    bool ouvrir(Partie& p,int section){
        using A=routevoyage::Action;
        if(classique.lire().point!=v1||ferro.lire().point!=v2)return false;
        const auto lu=depot.lire();
        const auto route=routevoyage::orienter(true,lu.etat);
        p.fenetre(1280,828);
        if(section<0)
            return route.secondaire==A::CreerCapsules&&p.demarrerVoyageLoot(true,false,graine)&&
                   p.pointVoyageLoot()&&depot.sauver(*p.pointVoyageLoot(),{});
        return route.principale==A::ReprendreCapsules&&lu.point&&lu.point->reprise.section==section&&
               p.reprendreVoyageLoot(*lu.point);
    }
    bool sauver(const Point& point,const Point& attendu){
        return depot.sauver(point,attendu);
    }
};
}

int main(){
    try{
        profilvirage::verifier<profilvirage::DepotWindows>("ProfilVirageVoyage-"+std::to_string(GetCurrentProcessId()));
    }catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());return 1;}
    return 0;
}
