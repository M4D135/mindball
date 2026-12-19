#import <Foundation/Foundation.h>
#include "Profil.hpp"
#include <cassert>
#include <fstream>
#include <cstdio>

static int verifier(const std::string& chemin,const std::string& phase){
    using M=ERicocheyRunMode;
    Profil p(chemin);
    if(phase=="ecrire"){
        assert(p.lire());
        assert(p.progression.RegisterStageClear(M::Episode1,5,4200));
        assert(p.progression.RegisterStageClear(M::Episode1,0,120));
        assert(!p.progression.RegisterStageClear(M::Episode1,5,100));
        assert(p.progression.RegisterStageClear(M::Episode2,49,8000));
        assert(p.progression.RegisterRunEnd(M::Infinite,900));
        assert(p.progression.RegisterRunEnd(M::Daily,1100));
        assert(!p.progression.RegisterRunEnd(M::Infinite,80));
        p.options={false,true,true,true,true,true,false,2};
        FRicocheyUserSettings::MusicVolume=.72f;
        FRicocheyUserSettings::SfxVolume=.37f;
        FRicocheyUserSettings::Sensitivity=1.55f;
        FRicocheyUserSettings::LanguageIndex=2;
        assert(p.sauver());
        return 0;
    }
    if(phase=="charger"){
        assert(p.lire());
        assert(!p.corrompu());
        assert(p.progression.HighestStageCleared(M::Episode1)==6);
        assert(p.progression.BestStageScore(M::Episode1,5)==4200);
        assert(p.progression.BestScore(M::Episode1)==4200);
        assert(stageReprise(p.progression,M::Episode1)==6);
        assert(stageReprise(p.progression,M::Episode2)==49);
        assert(stageReprise(p.progression,M::Episode3)==0);
        assert(p.progression.BestScore(M::Infinite)==900);
        assert(p.progression.BestScore(M::Daily)==1100);
        assert(p.options.difficulte==2&&!p.options.son&&p.options.musique&&p.options.confort&&p.options.portrait);
        assert(p.options.palette&&p.options.grandHUD&&!p.options.pleinEcran);
        assert(std::abs(FRicocheyUserSettings::MusicVolume-.72f)<1e-5f);
        assert(std::abs(FRicocheyUserSettings::SfxVolume-.37f)<1e-5f);
        assert(std::abs(FRicocheyUserSettings::Sensitivity-1.55f)<1e-5f);
        assert(FRicocheyUserSettings::LanguageIndex==2);
        auto v1=p.progression.ToCompactString();
        const auto ancien=v1.substr(0,v1.find("|SET:"));
        FRicocheyProgress q;
        // Une sauvegarde Unreal v1 sans SET conserve les réglages courants.
        assert(q.FromCompactString(ancien));assert(q.BestStageScore(M::Episode1,5)==4200);
        assert(!q.FromCompactString("v1|E1:incorrect"));assert(q.BestScore(M::Episode1)==4200);
        assert(FRicocheyUserSettings::LanguageIndex==2);
        puts("Nouveau processus : records, stage de reprise et 11 réglages inchangés ; v1 Unreal relisible.");
        return 0;
    }
    const voyage::Reprise checkpoint{105,1,43210,3,8712,true};
    if(phase=="voyage-ecrire"){
        bool invalide=true;
        assert(!p.lireVoyage(invalide)&&!invalide);
        assert(p.sauverVoyage(checkpoint));
        return 0;
    }
    if(phase=="voyage-relire"){
        bool invalide=true;
        assert(p.lireVoyage(invalide)==checkpoint&&!invalide);
        assert(p.lire()&&p.progression.BestScore(M::Episode1)==4200);
        puts("Deuxième processus : état du Voyage conservé, réglages et records indépendants.");
        return 0;
    }
    if(phase=="voyage-corrompu"){
        auto nom=chemin.substr(0,chemin.find_last_of('/'))+"/Voyage-Prisme.sauve";
        std::ofstream(nom)<<"fichier à ne pas écraser";
        bool invalide=false;
        assert(!p.lireVoyage(invalide)&&invalide&&!p.sauverVoyage(checkpoint));
        std::string contenu;
        std::ifstream source(nom);
        std::getline(source,contenu);
        assert(contenu=="fichier à ne pas écraser");
        puts("Sauvegarde Voyage illisible préservée.");
        return 0;
    }
    if(phase=="corruption"){
        std::ofstream(chemin)<<"incomplet";
        assert(!p.lire()&&p.corrompu());
        assert(!p.sauver());
        std::string lu;
        std::ifstream(chemin)>>lu;
        assert(lu=="incomplet");
        puts("Profil endommagé préservé, pas d’écrasement automatique.");
        return 0;
    }
    return 2;
}
int main(int argc,char** argv){
    @autoreleasepool {return argc==3?verifier(argv[1],argv[2]):2;}
}
