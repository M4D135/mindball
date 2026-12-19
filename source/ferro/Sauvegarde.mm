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
            @"PleinEcran":@(options.pleinEcran),@"Difficulte":@(options.difficulte)}
    };
    NSError* erreur=nil;
    auto contenu=[NSPropertyListSerialization dataWithPropertyList:plist
        format:NSPropertyListBinaryFormat_v1_0 options:0 error:&erreur];
    return contenu&&[contenu writeToFile:nom options:NSDataWritingAtomic error:&erreur];
}
