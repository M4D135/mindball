#import <Foundation/Foundation.h>
#include "VoyageLootUI.hpp"
#include "ProfilVirageVoyage.hpp"
#include <unistd.h>

namespace profilvirage {
struct DepotMac {
    Profil profil;
    explicit DepotMac(const fs::path& base):profil((base/"profil.plist").string()){}
    bool temoins(){
        profil.options.confort=true;
        profil.options.son=false;
        return profil.sauver()&&profil.sauverVoyage(v1)&&profil.sauverVoyage(v2);
    }
    bool ouvrir(Partie& p,int section){
        bool invalide=false;
        return profil.lire()&&profil.options.confort&&!profil.options.son&&
               profil.lireVoyage(invalide)==v2&&!invalide&&
               voyagelootui::lancer(profil,p,section,section<0?graine:graine+1);
    }
    bool sauver(const Point& point,const Point& attendu){
        bool invalide=false;
        return profil.lireVoyageLoot(invalide)==attendu&&!invalide&&profil.sauverVoyageLoot(point);
    }
};
}

int main(){
    @autoreleasepool {
        try{
            profilvirage::verifier<profilvirage::DepotMac>("ProfilVirageVoyage-"+std::to_string(getpid()));
        }catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());return 1;}
    }
    return 0;
}
