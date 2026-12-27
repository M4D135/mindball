#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#include <cerrno>
#include <sys/stat.h>
#import <Foundation/Foundation.h>
#include "Profil.hpp"

bool Profil::lire(){
    if(chemin.empty())return true;
    NSString* nom=[NSString stringWithUTF8String:chemin.c_str()];
    if(![NSFileManager.defaultManager fileExistsAtPath:nom])return true;
    NSError* erreur=nil;
    NSData* octets=[NSData dataWithContentsOfFile:nom options:0 error:&erreur];
    if(!octets||octets.length>16384){interdit=true;return false;}
    id o=[NSPropertyListSerialization propertyListWithData:octets options:NSPropertyListImmutable format:nullptr error:&erreur];
    if(![o isKindOfClass:NSDictionary.class]){interdit=true;return false;}
    NSDictionary* d=o;
    id version=d[@"Version"], chaine=d[@"Progression"], reg=d[@"Options"];
    if(![version isKindOfClass:NSNumber.class]||[version integerValue]!=1||
        ![chaine isKindOfClass:NSString.class]||![reg isKindOfClass:NSDictionary.class]||
        !progression.FromCompactString([chaine UTF8String])){
        interdit=true;return false;
    }
    NSDictionary* v=reg;
    auto lire=[&](NSString* cle,int def){
        id a=v[cle];return [a isKindOfClass:NSNumber.class]?int([a integerValue]):def;
    };
    options.son=lire(@"Son",1)!=0;options.musique=lire(@"Musique",1)!=0;
    options.confort=lire(@"Confort",0)!=0;options.palette=lire(@"Palette",0)!=0;
    options.grandHUD=lire(@"GrandHUD",0)!=0;options.portrait=lire(@"Portrait",0)!=0;
    options.pleinEcran=lire(@"PleinEcran",0)!=0;
    options.difficulte=std::clamp(lire(@"Difficulte",1),0,2);
    options.croisiereRapide=lire(@"CroisiereRapide",0)==1;
#ifdef RICOCHEY_TRIP
    options.demoAuto=lire(@"DemoAuto",1)!=0;options.definition=lire(@"DefinitionNative",0)!=0;
    options.avertissement=lire(@"Avertissement",0);
#endif
    return true;
}

bool Profil::sauver() const{
    if(interdit||chemin.empty())return false;
    auto nom=[NSString stringWithUTF8String:chemin.c_str()];
    auto repertoire=[nom stringByDeletingLastPathComponent];
    if(![NSFileManager.defaultManager createDirectoryAtPath:repertoire withIntermediateDirectories:YES attributes:nil error:nil])
        return false;
    auto data=progression.ToCompactString();
    NSDictionary* plist=@{
        @"Version":@1,@"Progression":[NSString stringWithUTF8String:data.c_str()],
        @"Options":@{@"Son":@(options.son),@"Musique":@(options.musique),@"Confort":@(options.confort),
            @"Palette":@(options.palette),@"GrandHUD":@(options.grandHUD),@"Portrait":@(options.portrait),
            @"PleinEcran":@(options.pleinEcran),@"Difficulte":@(options.difficulte),
            @"CroisiereRapide":@(options.croisiereRapide),
#ifdef RICOCHEY_TRIP
            @"DemoAuto":@(options.demoAuto),@"DefinitionNative":@(options.definition),
            @"Avertissement":@(options.avertissement),
#endif
        }
    };
    NSError* erreur=nil;
    auto contenu=[NSPropertyListSerialization dataWithPropertyList:plist
        format:NSPropertyListBinaryFormat_v1_0 options:0 error:&erreur];
    return contenu&&[contenu writeToFile:nom options:NSDataWritingAtomic error:&erreur];
}

static NSString* cheminVoyage(const std::string& profil,int bareme) {
    if(profil.empty())return nil;
    const auto base=[NSString stringWithUTF8String:profil.c_str()];
    return [[base stringByDeletingLastPathComponent] stringByAppendingPathComponent:bareme==2?@"Voyage-Prisme-FERRO2.sauve":@"Voyage-Prisme.sauve"];
}
static std::optional<voyage::Reprise> lireVoyageAu(NSString* chemin,int bareme,bool& corrompu){
    corrompu=false;
    if(!chemin||![NSFileManager.defaultManager fileExistsAtPath:chemin])return {};
    NSError* erreur=nil;
    NSNumber* taille=[NSFileManager.defaultManager attributesOfItemAtPath:chemin error:&erreur][NSFileSize];
    if(!taille||[taille unsignedLongLongValue]>120){corrompu=true;return {};}
    NSData* b=[NSData dataWithContentsOfFile:chemin options:0 error:&erreur];
    if(!b||b.length==0||b.length>120){corrompu=true;return {};}
    auto r=voyage::decoder({static_cast<const char*>(b.bytes),b.length});
    corrompu=!r||r->bareme!=bareme;
    return corrompu?std::nullopt:r;
}
std::optional<voyage::Reprise> Profil::lireVoyage(bool& corrompu) const{
    auto ferro=lireVoyageAu(cheminVoyage(chemin,2),2,corrompu);
    if(ferro||corrompu)return ferro;
    return lireVoyageAu(cheminVoyage(chemin,1),1,corrompu);
}
bool Profil::sauverVoyage(const voyage::Reprise& r) const{
    const auto chemin=cheminVoyage(this->chemin,r.bareme);
    if(!chemin)return false;
    bool invalide=false;
    (void)lireVoyageAu(chemin,r.bareme,invalide);
    if(invalide)return false; // Ne pas remplacer un fichier que le jeu ne sait pas lire.
    if(![NSFileManager.defaultManager createDirectoryAtPath:[chemin stringByDeletingLastPathComponent]
                               withIntermediateDirectories:YES attributes:nil error:nil])return false;
    const auto s=voyage::encoder(r);
    return !s.empty()&&[[NSData dataWithBytes:s.data() length:s.size()] writeToFile:chemin options:NSDataWritingAtomic error:nil];
}


static NSString* cheminVoyageLoot(const std::string& profil){
    if(profil.empty())return nil;
    const auto base=[NSString stringWithUTF8String:profil.c_str()];
    const auto nom=[NSString stringWithUTF8String:voyage::loot::fichier.data()];
    return [[base stringByDeletingLastPathComponent] stringByAppendingPathComponent:nom];
}
namespace {
struct VerrouVoyageV3 {
    // Verrou sur le dossier : aucune entrée .lock à créer, ni à supprimer.
    int fd=-1;
    explicit VerrouVoyageV3(NSString* dossier){
        const int ouvert=open(dossier.fileSystemRepresentation,O_RDONLY|O_DIRECTORY|O_CLOEXEC);
        if(ouvert<0)return;
        if(flock(ouvert,LOCK_EX|LOCK_NB)==0)fd=ouvert;
        else close(ouvert);
    }
    VerrouVoyageV3(const VerrouVoyageV3&)=delete;
    ~VerrouVoyageV3(){if(fd>=0)close(fd);}
    explicit operator bool() const{return fd>=0;}
};
}
std::optional<voyage::loot::Point> Profil::lireVoyageLoot(bool& corrompu) const{
    corrompu=false;
    const auto nom=cheminVoyageLoot(chemin);
    if(!nom){corrompu=true;return {};}
    struct stat information{};
    if(lstat(nom.fileSystemRepresentation,&information)!=0){corrompu=errno!=ENOENT;return {};}
    if(!S_ISREG(information.st_mode)||information.st_size<=0||information.st_size>180){corrompu=true;return {};}
    NSData* b=[NSData dataWithContentsOfFile:nom];
    if(!b||b.length==0||b.length>180){corrompu=true;return {};}
    auto point=voyage::loot::decoder({static_cast<const char*>(b.bytes),b.length});
    corrompu=!point;
    return point;
}
bool Profil::sauverVoyageLoot(const voyage::loot::Point& p) const{
    const auto nom=cheminVoyageLoot(chemin);
    const auto octets=voyage::loot::encoder(p);
    if(!nom||octets.empty())return false;
    const auto dossier=[nom stringByDeletingLastPathComponent];
    if(![NSFileManager.defaultManager createDirectoryAtPath:dossier
                               withIntermediateDirectories:YES attributes:nil error:nil])return false;
    const VerrouVoyageV3 verrou(dossier);
    if(!verrou)return false;
    bool invalide=false;
    const auto ancien=lireVoyageLoot(invalide);
    if(invalide||(ancien&&(ancien->graine!=p.graine||ancien->plan!=p.plan||ancien->reprise.section>p.reprise.section||
                            ancien->reprise.tick>p.reprise.tick)))return false;
    if(!ancien&&p.plan!=voyage::loot::revision)return false;
    if(ancien&&ancien->reprise.terminee())return *ancien==p; // une fin n’est jamais réécrite
    return [[NSData dataWithBytes:octets.data() length:octets.size()] writeToFile:nom
        options:ancien?NSDataWritingAtomic:NSDataWritingWithoutOverwriting error:nil];
}

bool Profil::renouvelerVoyageLoot(const voyage::loot::Point& termine,const voyage::loot::Point& neuf) const{
    const auto nom=cheminVoyageLoot(chemin);
    const auto octets=voyage::loot::encoder(neuf);
    if(!nom||octets.empty()||!termine.reprise.terminee()||termine.graine==neuf.graine||
       neuf.plan!=voyage::loot::revision||
       neuf.reprise!=voyage::Reprise{.bareme=2})return false;
    const auto dossier=[nom stringByDeletingLastPathComponent];
    const VerrouVoyageV3 verrou(dossier);
    if(!verrou)return false;
    bool invalide=false;
    const auto actuel=lireVoyageLoot(invalide);
    if(invalide||!actuel||*actuel!=termine)return false;
    // Un lien dur conserve les octets exacts et ne remplace jamais une
    // archive préexistante. Une reprise après interruption peut réutiliser
    // uniquement l'archive qui est encore le même inode que la source.
    const auto archive=[dossier stringByAppendingPathComponent:
        [NSString stringWithFormat:@"Voyage-Prisme-Loot3-Archive-%016llx.sauve",
            static_cast<unsigned long long>(termine.graine)]];
    const char* source=nom.fileSystemRepresentation;
    const char* cible=archive.fileSystemRepresentation;
    if(link(source,cible)!=0){
        if(errno!=EEXIST)return false;
        struct stat a{},b{};
        if(lstat(source,&a)!=0||lstat(cible,&b)!=0||!S_ISREG(b.st_mode)||
           a.st_dev!=b.st_dev||a.st_ino!=b.st_ino)return false;
    }
    if(fsync(verrou.fd)!=0)return false; // l’entrée d’archive précède le remplacement
    // Remplacement atomique : une panne garde soit les deux liens vers
    // l'ancienne V3, soit l'archive et le début du nouveau Voyage.
    return [[NSData dataWithBytes:octets.data() length:octets.size()] writeToFile:nom
        options:NSDataWritingAtomic error:nil];
}

// Fichier séparé : une ancienne version peut encore ouvrir son profil
// sans supprimer ni convertir les records de la nouvelle échelle.
static NSString* cheminRecordsFerro(const std::string& profil){
    if(profil.empty())return nil;
    const auto base=[NSString stringWithUTF8String:profil.c_str()];
    return [[base stringByDeletingLastPathComponent] stringByAppendingPathComponent:@"Scores-FERRO2.txt"];
}
bool Profil::lireRecordsFerro(){
    if(recordsInterdits)return false;
    const auto nom=cheminRecordsFerro(chemin);
    if(!nom||![NSFileManager.defaultManager fileExistsAtPath:nom])return true;
    NSNumber* taille=[NSFileManager.defaultManager attributesOfItemAtPath:nom error:nil][NSFileSize];
    const auto data=taille&&[taille unsignedLongLongValue]<=16384?[NSData dataWithContentsOfFile:nom]:nil;
    if(data.length>=7){
        std::string s(static_cast<const char*>(data.bytes),data.length);
        if(s.starts_with("FERRO2\n")&&s.find("|SET:")==s.npos&&s.find('\0')==s.npos&&
            recordsFerro.FromCompactString(s.substr(7)))return true;
    }
    recordsInterdits=true;return false;
}
bool Profil::sauverRecordsFerro() const{
    const auto nom=cheminRecordsFerro(chemin);
    if(interdit||recordsInterdits||!nom)return false;
    if(![NSFileManager.defaultManager createDirectoryAtPath:[nom stringByDeletingLastPathComponent]
                               withIntermediateDirectories:YES attributes:nil error:nil])return false;
    auto s=recordsFerro.ToCompactString();
    if(const auto reglages=s.find("|SET:");reglages!=s.npos)s.resize(reglages);
    s="FERRO2\n"+s;
    return [[NSData dataWithBytes:s.data() length:s.size()] writeToFile:nom options:NSDataWritingAtomic error:nil];
}
