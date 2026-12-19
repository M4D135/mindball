#import "MiseAJour.hpp"
#import <Security/Security.h>
#import <CommonCrypto/CommonDigest.h>
#include <stdio.h>
#include <array>
#include <optional>

namespace miseajour {
namespace {
constexpr NSUInteger maxArchive = 128u*1024u*1024u;
constexpr NSUInteger maxDeveloppe = 384u*1024u*1024u;
NSString* const identifiant=@"fr.estrasse.ricochey.ferro";
NSString* const depot=@"M4D135/ricochey-pack";
using Version=std::array<int,3>;
NSDictionary* dico(id o){return [o isKindOfClass:NSDictionary.class]?o:nil;}
NSArray* tableau(id o){return [o isKindOfClass:NSArray.class]?o:nil;}
NSString* texte(id o){return [o isKindOfClass:NSString.class]?o:nil;}
NSNumber* nombre(id o){return [o isKindOfClass:NSNumber.class]?o:nil;}
std::optional<Version> version(NSString* valeur){
    if(!valeur||valeur.length>17)return {};
    auto morceaux=[valeur componentsSeparatedByString:@"."];
    if(morceaux.count!=3)return {};
    Version v{};
    for(NSUInteger i=0;i<3;++i){
        NSString* s=morceaux[i];
        if(s.length==0||s.length>5||(s.length>1&&[s characterAtIndex:0]=='0'))return {};
        for(NSUInteger j=0;j<s.length;++j){
            unichar c=[s characterAtIndex:j];
            if(c<'0'||c>'9')return {};
            v[i]=v[i]*10+c-'0';
        }
    }
    return v;
}
bool estSHA(NSString* s){
    if(s.length!=64)return false;
    for(NSUInteger i=0;i<s.length;++i){
        auto c=[s characterAtIndex:i];
        if(!(c>='a'&&c<='f')&&!(c>='0'&&c<='9'))return false;
    }
    return true;
}
NSDictionary* candidat(id brut,Version actuel){
    std::optional<Version> max;
    NSDictionary* meilleur=nil;
    for(id entree in tableau(brut)){
        auto r=dico(entree);
        if(!r||![nombre(r[@"draft"]) isEqual:@NO])continue;
        NSString* tag=texte(r[@"tag_name"]);
        if(![tag hasPrefix:@"ferro-mac-v"])continue;
        NSString* n=[tag substringFromIndex:11];
        auto v=version(n);
        if(!v||*v<=actuel||(max&&*v<=*max))continue;
        NSString* nom=[NSString stringWithFormat:@"Ricochey-Mac-%@.zip",n];
        NSString* url=[NSString stringWithFormat:@"https://github.com/%@/releases/download/%@/%@",depot,tag,nom];
        for(id a in tableau(r[@"assets"])){
            auto asset=dico(a);
            NSString* digest=texte(asset[@"digest"]);
            if(![texte(asset[@"name"]) isEqualToString:nom]||
               ![texte(asset[@"state"]) isEqualToString:@"uploaded"]||
               ![texte(asset[@"browser_download_url"]) isEqualToString:url]||
               ![digest hasPrefix:@"sha256:"]||!estSHA([digest substringFromIndex:7]))continue;
            unsigned long long taille=nombre(asset[@"size"]).unsignedLongLongValue;
            if(taille==0||taille>maxArchive)continue;
            max=v;
            meilleur=@{@"version":n,@"url":url,@"sha":[digest substringFromIndex:7],@"taille":@(taille)};
            break;
        }
    }
    return meilleur;
}
bool lancer(NSString* cmd,NSArray* args){
    auto t=[NSTask new]; t.executableURL=[NSURL fileURLWithPath:cmd]; t.arguments=args;
    t.standardOutput=NSFileHandle.fileHandleWithNullDevice; t.standardError=NSFileHandle.fileHandleWithNullDevice;
    if(![t launchAndReturnError:nil])return false;
    [t waitUntilExit];return t.terminationStatus==0;
}
NSString* empreinte(NSURL* url,NSUInteger taille){
    auto valeurs=[url resourceValuesForKeys:@[NSURLFileSizeKey,NSURLIsRegularFileKey] error:nil];
    if(![valeurs[NSURLIsRegularFileKey] boolValue]||
       [valeurs[NSURLFileSizeKey] unsignedLongLongValue]!=taille||taille>maxArchive)return nil;
    auto d=[NSData dataWithContentsOfURL:url options:NSDataReadingMappedIfSafe error:nil];
    if(!d||d.length!=taille)return nil;
    unsigned char sha[CC_SHA256_DIGEST_LENGTH];
    CC_SHA256(d.bytes,(CC_LONG)d.length,sha);
    auto h=[NSMutableString stringWithCapacity:64];
    for(auto b:sha)[h appendFormat:@"%02x",b];
    return h;
}
bool signature(NSURL* app){
    SecStaticCodeRef code=nullptr;
    auto rc=SecStaticCodeCreateWithPath((__bridge CFURLRef)app,kSecCSDefaultFlags,&code);
    if(rc!=errSecSuccess||!code)return false;
    rc=SecStaticCodeCheckValidity(code,kSecCSStrictValidate|kSecCSCheckAllArchitectures,nullptr);
    CFRelease(code);return rc==errSecSuccess;
}
// Une application distribuée par un éditeur ne doit pas se mettre à
// jour vers un paquet signé ad hoc ou signé par une autre équipe. Les
// aperçus ad hoc conservent leur chemin d'essai et les autres contrôles.
bool editeurCompatible(NSURL* actuel,NSURL* nouveau){
    SecStaticCodeRef ancien=nullptr, candidat=nullptr;
    auto creer=[](NSURL* u,SecStaticCodeRef* c){
        return SecStaticCodeCreateWithPath((__bridge CFURLRef)u,kSecCSDefaultFlags,c)==errSecSuccess;
    };
    if(!creer(actuel,&ancien)||!creer(nouveau,&candidat)){
        if(ancien)CFRelease(ancien);
        if(candidat)CFRelease(candidat);
        return false;
    }
    bool resultat=false;
    CFDictionaryRef donnees=nullptr;
    if(SecStaticCodeCheckValidity(ancien,kSecCSStrictValidate,nullptr)==errSecSuccess&&
       SecCodeCopySigningInformation(ancien,kSecCSSigningInformation,&donnees)==errSecSuccess&&donnees){
        NSDictionary* infos=CFBridgingRelease(donnees);
        constexpr unsigned kAdHoc=0x2u;
        id flags=infos[(__bridge NSString*)kSecCodeInfoFlags];
        if([flags isKindOfClass:NSNumber.class]&&([flags unsignedIntValue]&kAdHoc))resultat=true;
        else{
            SecRequirementRef exigence=nullptr;
            if(SecCodeCopyDesignatedRequirement(ancien,kSecCSDefaultFlags,&exigence)==errSecSuccess&&exigence){
                resultat=SecStaticCodeCheckValidity(candidat,kSecCSStrictValidate|kSecCSCheckAllArchitectures,exigence)==errSecSuccess;
                CFRelease(exigence);
            }
        }
    }
    CFRelease(ancien);CFRelease(candidat);
    // Conserve un garde de politique système sur le canal signé. Aucune
    // préférence Gatekeeper n'est modifiée.
    if(resultat){
        CFDictionaryRef d=nullptr;
        SecStaticCodeRef code=nullptr;
        if(!creer(actuel,&code))return false;
        const auto rc=SecCodeCopySigningInformation(code,kSecCSSigningInformation,&d);
        CFRelease(code);
        if(rc!=errSecSuccess||!d)return false;
        NSDictionary* infos=CFBridgingRelease(d);
        if(texte(infos[(__bridge NSString*)kSecCodeInfoTeamIdentifier]).length)
            return lancer(@"/usr/sbin/spctl",@[@"--assess",@"--type",@"execute",nouveau.path]);
    }
    return resultat;
}
bool verifierArbre(NSURL* racine){
    NSUInteger total=0,n=0;
    NSArray* clefs=@[NSURLIsSymbolicLinkKey,NSURLIsDirectoryKey,NSURLIsRegularFileKey,NSURLFileSizeKey];
    __block bool erreur=false;
    auto fichiers=[NSFileManager.defaultManager enumeratorAtURL:racine includingPropertiesForKeys:clefs
        options:0 errorHandler:^BOOL(NSURL*,NSError*){erreur=true;return NO;}];
    if(!fichiers)return false;
    for(NSURL* url in fichiers){
        auto v=[url resourceValuesForKeys:clefs error:nil];
        if(!v||[v[NSURLIsSymbolicLinkKey] boolValue]||++n>4096)return false;
        if([v[NSURLIsDirectoryKey] boolValue])continue;
        if(![v[NSURLIsRegularFileKey] boolValue])return false;
        NSUInteger taille=[v[NSURLFileSizeKey] unsignedLongLongValue];
        if(taille>maxDeveloppe-total)return false;
        total+=taille;
    }
    return n>0&&!erreur;
}
bool verifierApp(NSURL* app,NSString* attendu){
    auto plist=[NSDictionary dictionaryWithContentsOfURL:[app URLByAppendingPathComponent:@"Contents/Info.plist"]];
    return [[app resourceValuesForKeys:@[NSURLIsDirectoryKey,NSURLIsSymbolicLinkKey] error:nil][NSURLIsDirectoryKey] boolValue]&&
        ![[app resourceValuesForKeys:@[NSURLIsSymbolicLinkKey] error:nil][NSURLIsSymbolicLinkKey] boolValue]&&
        verifierArbre(app)&&[texte(plist[@"CFBundleIdentifier"]) isEqualToString:identifiant]&&
        [texte(plist[@"CFBundleExecutable"]) isEqualToString:@"Ricochey"]&&
        [texte(plist[@"CFBundleShortVersionString"]) isEqualToString:attendu]&&
        signature(app);
}
NSURL* preparer(NSURL* archive,NSDictionary* offre,NSURL* enCours){
    if(!estSHA(offre[@"sha"])||![empreinte(archive,[offre[@"taille"] unsignedIntegerValue]) isEqualToString:offre[@"sha"]])return nil;
    NSURL* parent=enCours.URLByDeletingLastPathComponent;
    auto fs=NSFileManager.defaultManager;
    if(![[parent resourceValuesForKeys:@[NSURLIsWritableKey] error:nil][NSURLIsWritableKey] boolValue])return nil;
    NSURL* cache=[parent URLByAppendingPathComponent:[@".ricochey-maj-" stringByAppendingString:NSUUID.UUID.UUIDString] isDirectory:YES];
    if(![fs createDirectoryAtURL:cache withIntermediateDirectories:NO attributes:@{NSFilePosixPermissions:@0700} error:nil])return nil;
    // bsdtar, sans -P, neutralise les chemins absolus et refuse les remontées et les traversées de liens.
    // Le dossier est neuf, privé, situé sur le même volume que l’application.
    NSURL* app=[cache URLByAppendingPathComponent:@"Ricochey.app" isDirectory:YES];
    if(!lancer(@"/usr/bin/tar",@[@"-xkf",archive.path,@"--no-same-owner",@"--no-same-permissions",@"-C",cache.path])||
       (!verifierApp(app,offre[@"version"])||!editeurCompatible(enCours,app))){
        [fs removeItemAtURL:cache error:nil];return nil;
    }
    return app;
}
bool echanger(NSURL* a,NSURL* b){
    return renameatx_np(AT_FDCWD,a.fileSystemRepresentation,AT_FDCWD,b.fileSystemRepresentation,RENAME_SWAP)==0;
}
NSString* loc(int l,NSString* fr,NSString* en,NSString* es){return l==2?es:l==1?en:fr;}
bool occupe=false; // Accès uniquement sur le thread AppKit.
void info(NSWindow* f,NSString* titre,NSString* message){
    occupe=false;
    auto a=[NSAlert new];a.messageText=titre;a.informativeText=message;
    [a beginSheetModalForWindow:f completionHandler:nil];
}
bool repHTTPS(NSURLResponse* r,NSArray* domaines){
    return [r isKindOfClass:NSHTTPURLResponse.class]&&((NSHTTPURLResponse*)r).statusCode==200&&
        [r.URL.scheme isEqualToString:@"https"]&&[domaines containsObject:r.URL.host];
}
NSURLSession* reseau(){
    auto c=NSURLSessionConfiguration.ephemeralSessionConfiguration;
    c.timeoutIntervalForRequest=18;c.timeoutIntervalForResource=120;
    c.URLCache=nil;c.HTTPCookieStorage=nil;c.URLCredentialStorage=nil;c.HTTPShouldSetCookies=NO;
    return [NSURLSession sessionWithConfiguration:c];
}
NSAlert* indicateur(int l,NSString* message){
    auto a=[NSAlert new];a.messageText=message;
    [a addButtonWithTitle:loc(l,@"Annuler",@"Cancel",@"Cancelar")];
    auto p=[[NSProgressIndicator alloc] initWithFrame:NSMakeRect(0,0,260,16)];
    p.indeterminate=YES;[p startAnimation:nil];a.accessoryView=p;return a;
}
void installer(NSWindow* f,int l,NSDictionary* offre,NSURL* actuel){
    NSURL* u=[NSURL URLWithString:offre[@"url"]];
    auto s=reseau();
    auto a=indicateur(l,loc(l,@"Téléchargement de Ricochey…",@"Downloading Ricochey…",@"Descargando Ricochey…"));
    auto t=[s downloadTaskWithURL:u completionHandler:^(NSURL* dossier,NSURLResponse* r,NSError* e){
        NSURL* app=nil;
        if(!e&&dossier&&repHTTPS(r,@[@"github.com",@"release-assets.githubusercontent.com",@"objects.githubusercontent.com"])){
            app=preparer(dossier,offre,actuel);
        }
        [s finishTasksAndInvalidate];
        dispatch_async(dispatch_get_main_queue(),^{
            const bool annule=f.attachedSheet!=a.window;
            if(annule){
                if(app)[NSFileManager.defaultManager removeItemAtURL:app.URLByDeletingLastPathComponent error:nil];
                occupe=false;return;
            }
            [f endSheet:a.window];[a.window orderOut:nil];
            if(!app||!echanger(actuel,app)){
                if(app)[NSFileManager.defaultManager removeItemAtURL:app.URLByDeletingLastPathComponent error:nil];
                info(f,@"Ricochey",loc(l,@"Mise à jour impossible. Ta version et tes sauvegardes n’ont pas changé.",
                    @"Update failed. Your version and saves are unchanged.",@"No se pudo actualizar. La versión y las partidas no han cambiado."));
                return;
            }
            // La sauvegarde reste dans Application Support ; l’ancien bundle est conservé.
            auto c=[NSWorkspaceOpenConfiguration configuration];c.createsNewApplicationInstance=YES;
            [NSWorkspace.sharedWorkspace openApplicationAtURL:actuel configuration:c completionHandler:^(NSRunningApplication* instance,NSError* err){
                dispatch_async(dispatch_get_main_queue(),^{
                    if(!err&&instance){[NSApp terminate:nil];return;}
                    if(echanger(actuel,app)){
                        [NSFileManager.defaultManager removeItemAtURL:app.URLByDeletingLastPathComponent error:nil];
                        info(f,@"Ricochey",loc(l,@"Relance impossible : l’ancienne version a été restaurée.",
                             @"Restart failed: the previous version was restored.",@"No se pudo reiniciar: se restauró la versión anterior."));
                    }else info(f,@"Ricochey",loc(l,@"Relance impossible. L’ancienne application a été conservée.",
                             @"Restart failed. The previous application was kept.",@"No se pudo reiniciar. Se conservó la aplicación anterior."));
                });
            }];
        });
    }];
    [a beginSheetModalForWindow:f completionHandler:^(NSModalResponse){[t cancel];}];
    [t resume];
}
}
void ouvrir(NSWindow* f,int l){
    if(occupe||!f||f.attachedSheet)return;
    const auto b=NSBundle.mainBundle;
    auto n=texte([b objectForInfoDictionaryKey:@"CFBundleShortVersionString"]);
    auto v=version(n);
    if(!v||![b.bundleIdentifier isEqualToString:identifiant])return;
    occupe=true;
    auto a=indicateur(l,loc(l,@"Recherche de mise à jour…",@"Checking for updates…",@"Buscando actualizaciones…"));
    auto s=reseau();
    NSURL* u=[NSURL URLWithString:[NSString stringWithFormat:@"https://api.github.com/repos/%@/releases?per_page=25",depot]];
    NSMutableURLRequest* q=[NSMutableURLRequest requestWithURL:u];
    [q setValue:@"application/vnd.github+json" forHTTPHeaderField:@"Accept"];
    auto t=[s dataTaskWithRequest:q completionHandler:^(NSData* d,NSURLResponse* r,NSError* e){
        const bool ok=!e&&d.length>0&&d.length<=2u*1024u*1024u&&repHTTPS(r,@[@"api.github.com"]);
        id json=ok?[NSJSONSerialization JSONObjectWithData:d options:0 error:nil]:nil;
        NSDictionary* offre=candidat(json,*v);
        [s finishTasksAndInvalidate];
        dispatch_async(dispatch_get_main_queue(),^{
            if(f.attachedSheet!=a.window){occupe=false;return;}
            [f endSheet:a.window];[a.window orderOut:nil];
            if(!tableau(json)){
                info(f,@"Ricochey",loc(l,@"Impossible de vérifier les mises à jour. Réessaie plus tard.",
                      @"Can’t check for updates. Try again later.",@"No se pudo comprobar. Inténtalo más tarde."));return;
            }
            if(!offre){
                info(f,@"Ricochey",[NSString stringWithFormat:loc(l,@"Ricochey %@ est à jour.",@"Ricochey %@ is up to date.",@"Ricochey %@ está al día."),n]);return;
            }
            auto al=[NSAlert new];al.messageText=[NSString stringWithFormat:@"Ricochey %@",offre[@"version"]];
            al.informativeText=loc(l,@"La nouvelle version sera installée puis le jeu redémarrera. Tes sauvegardes sont conservées.",
                @"The new version will be installed and the game will restart. Your saves will stay.",
                @"Se instalará la versión y se reiniciará el juego. Se conservarán tus partidas.");
            [al addButtonWithTitle:loc(l,@"Installer",@"Install",@"Instalar")];
            [al addButtonWithTitle:loc(l,@"Plus tard",@"Later",@"Más tarde")];
            [al beginSheetModalForWindow:f completionHandler:^(NSModalResponse reponse){
                if(reponse!=NSAlertFirstButtonReturn){occupe=false;return;}
                installer(f,l,offre,b.bundleURL);
            }];
        });
    }];
    [a beginSheetModalForWindow:f completionHandler:^(NSModalResponse){[t cancel];}];
    [t resume];
}
}

#ifdef RICOCHEY_TEST_MAJ
// Entrée des tests compilée à part : aucun chemin de substitution dans le jeu.
int main(int argc,char** argv){ @autoreleasepool {
    using namespace miseajour;
    if(argc==3&&strcmp(argv[1],"catalogue")==0){
        auto d=[NSData dataWithContentsOfFile:@(argv[2])];
        auto c=candidat([NSJSONSerialization JSONObjectWithData:d options:0 error:nil],Version{0,1,2});
        if(![c[@"version"] isEqualToString:@"0.1.10"])return 1;
        if(version(@"0.1.02")||version(@"0.1.2-rc")||version(@"999999.0.0")||version(@"a.1.0"))return 2;
        puts("Catalogue : ordre numérique, brouillons et assets non conformes ignorés.");
        return 0;
    }
    if(argc==7&&strcmp(argv[1],"installer")==0){
        auto z=[NSURL fileURLWithPath:@(argv[2])], ancien=[NSURL fileURLWithPath:@(argv[3])];
        auto o=@{@"version":@(argv[4]),@"sha":@(argv[5]),@"taille":@([@(argv[6]) longLongValue])};
        auto nouveau=preparer(z,o,ancien);
        if(!nouveau)return 3;
        if(!echanger(ancien,nouveau)||!verifierApp(ancien,o[@"version"]))return 4;
        if(!echanger(ancien,nouveau))return 5;
        [NSFileManager.defaultManager removeItemAtURL:nouveau.URLByDeletingLastPathComponent error:nil];
        puts("Paquet vérifié, échange puis restauration réalisés sur copie.");
        return 0;
    }
    return 6;
} }
#endif
