#pragma once
#import <Foundation/Foundation.h>
#include <cerrno>
#include <filesystem>
#include <stdexcept>
#include <sys/stat.h>
#include <unistd.h>

// Cible de test à profil persistant. Aucun nom de fichier n'est fourni
// par le lanceur, même pour la recette hors écran.
namespace profilessai {
inline void exiger(bool ok,const char* message){
    if(!ok)throw std::runtime_error(message);
}
inline bool verification(){
    return [NSProcessInfo.processInfo.arguments containsObject:@"--verifier-profil-qa"];
}
inline NSString* chemin(){
    namespace fs=std::filesystem;
    auto base=[NSFileManager.defaultManager URLsForDirectory:NSApplicationSupportDirectory
                                                    inDomains:NSUserDomainMask].firstObject;
    exiger(base.isFileURL,"Support d’application indisponible");
    const fs::path support(base.fileSystemRepresentation);
    if(verification()){
        // Une recette ne peut pas cibler le dossier personnel courant.
        const fs::path foyer=fs::canonical(NSHomeDirectory().fileSystemRepresentation);
        exiger(foyer.parent_path()==fs::canonical("/tmp")&&
               foyer.filename().string().starts_with("ricochey-kit-mac.")&&
               fs::canonical(support)==foyer/"Library/Application Support",
               "La recette requiert un domicile temporaire dédié");
    }
    const auto dossier=support/"Ricochey QA Attentes";
    struct stat s{};
    exiger((mkdir(dossier.c_str(),0700)==0||errno==EEXIST)&&
           lstat(dossier.c_str(),&s)==0&&S_ISDIR(s.st_mode)&&s.st_uid==geteuid()&&
           (s.st_mode&0777)==0700&&access(dossier.c_str(),R_OK|W_OK|X_OK)==0,
           "Dossier de test indisponible ou non privé");
    for(auto nom:{"Profil.plist","Scores-FERRO2.txt","Voyage-Prisme.sauve",
                  "Voyage-Prisme-FERRO2.sauve","Voyage-Prisme-Loot3.sauve"}){
        const auto f=dossier/nom;
        exiger(lstat(f.c_str(),&s)==0 ? S_ISREG(s.st_mode)&&s.st_uid==geteuid()&&s.st_nlink==1
                                      : errno==ENOENT,
               "Fichier de test non privé ou lié");
    }
    auto nom=[NSString stringWithUTF8String:(dossier/"Profil.plist").c_str()];
    exiger(nom.length>0,"Chemin de test illisible");
    return nom;
}
}
