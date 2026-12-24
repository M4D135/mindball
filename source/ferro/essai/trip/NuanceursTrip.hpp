// Chargement du nuanceur du jeu avec les trips. Inclus par Mac.mm seulement.
// Source compilée : Trip.metal + Jeu.metal + Prisme.metal + Dub.metal + Enfer.metal
// + Astral.metal + Voile.metal, avec RICOCHEY_TRIP défini.
//   RICOCHEY_TRIP_NUANCEURS=<dossier> : chacun de ces fichiers (sauf Jeu.metal) qui
//       se trouve dans ce dossier, un seul suffit, est lu dans ce dossier plutôt que dans l'application.
//       Une erreur est écrite dans le terminal et les fichiers d'origine servent.
//   RICOCHEY_TRIP_NUANCEURS=non : le nuanceur du jeu seul, sans aucun code de trip
//       (témoin pour vérifier que le niveau 0 ne change pas un pixel).
#pragma once
#import <Metal/Metal.h>
#include <array>
#include <chrono>
#include <cstdlib>
#include <functional>
#include <mutex>
#include <stdexcept>
#include <string>
#include <vector>

namespace imagetrip {
// TRIP_TEMPS=1 : écrit aussi le temps des compilations au lancement.
struct Chrono {
    const char* nom; std::chrono::steady_clock::time_point debut = std::chrono::steady_clock::now();
    ~Chrono() { if (std::getenv("TRIP_TEMPS")) printf("lancement : %s en %.1f s\n", nom, std::chrono::duration<double>(std::chrono::steady_clock::now() - debut).count()); }
};
inline NSString* sourceNuanceur(NSString* nom, NSString* dossier) {
    NSString* chemin = dossier ? [dossier stringByAppendingPathComponent:[nom stringByAppendingPathExtension:@"metal"]] : nil;
    if (!chemin || ![NSFileManager.defaultManager fileExistsAtPath:chemin])
        chemin = [[NSBundle mainBundle] pathForResource:nom ofType:@"metal"];
    if (!chemin) throw std::runtime_error(std::string("Nuanceur absent : ") + nom.UTF8String);
    NSError* erreur = nil;
    NSString* texte = [NSString stringWithContentsOfFile:chemin encoding:NSUTF8StringEncoding error:&erreur];
    if (!texte) throw std::runtime_error(erreur.localizedDescription.UTF8String);
    return [NSString stringWithFormat:@"#line 1 \"%@.metal\"\n%@\n", nom, texte];
}
// Les options du jeu, avec RICOCHEY_TRIP défini.
inline MTLCompileOptions* optionsTrip(MTLCompileOptions* options) {
    MTLCompileOptions* o = options ? [options copy] : [MTLCompileOptions new];
    NSMutableDictionary* macros = [NSMutableDictionary dictionaryWithDictionary:o.preprocessorMacros ?: @{}];
    macros[@"RICOCHEY_TRIP"] = @1;
    o.preprocessorMacros = macros;
    return o;
}
inline id<MTLLibrary> nuanceurJeu(id<MTLDevice> gpu, MTLCompileOptions* options) {
    const Chrono chrono{"lecture des nuanceurs"};
    NSString* choix = NSProcessInfo.processInfo.environment[@"RICOCHEY_TRIP_NUANCEURS"];
    const bool sansTrips = [choix isEqualToString:@"non"];
    MTLCompileOptions* o = sansTrips ? options ? [options copy] : [MTLCompileOptions new] : optionsTrip(options);
    const auto compiler = [&](NSString* dossier, NSError** erreur) -> id<MTLLibrary> {
        NSString* source = sansTrips ? sourceNuanceur(@"Jeu", nil) :
            [@[sourceNuanceur(@"Trip", dossier), sourceNuanceur(@"Jeu", nil),
               sourceNuanceur(@"Prisme", dossier), sourceNuanceur(@"Dub", dossier),
               sourceNuanceur(@"Enfer", dossier), sourceNuanceur(@"Astral", dossier),
               sourceNuanceur(@"Murs", dossier), sourceNuanceur(@"Voile", dossier)] componentsJoinedByString:@""];
        return [gpu newLibraryWithSource:source options:o error:erreur];
    };
    NSError* erreur = nil;
    if (choix.length && !sansTrips) {
        if (auto lib = compiler(choix, &erreur)) return lib;
        fprintf(stderr, "Ricochey Trip : nuanceurs de %s refusés, ceux de l'application servent.\n%s\n",
                choix.UTF8String, erreur.localizedDescription.UTF8String);
        erreur = nil;
    }
    auto lib = compiler(nil, &erreur);
    if (!lib) throw std::runtime_error(erreur.localizedDescription.UTF8String);
    return lib;
}
// La composition du jeu, suivie du garde-fou contre les éclairs.
inline id<MTLLibrary> nuanceurComposition(id<MTLDevice> gpu, MTLCompileOptions* options) {
    NSString* choix = NSProcessInfo.processInfo.environment[@"RICOCHEY_TRIP_NUANCEURS"];
    NSError* erreur = nil;
    auto lib = [gpu newLibraryWithSource:[sourceNuanceur(@"Composition", nil) stringByAppendingString:sourceNuanceur(@"Garde", [choix isEqualToString:@"non"] ? nil : choix)]
                                 options:optionsTrip(options) error:&erreur];
    if (!lib) throw std::runtime_error(erreur.localizedDescription.UTF8String);
    return lib;
}
// Les deux passes de Voile.metal : présences à demi-définition (couleur et distance), puis l'image.
inline void pipelinesVoile(id<MTLDevice> gpu, id<MTLLibrary> lib, __strong id<MTLRenderPipelineState> presences[6],
                           __strong id<MTLRenderPipelineState>& voile) {
    id<MTLFunction> sommet = [lib newFunctionWithName:@"voileSommet"];
    if (!sommet) return; // RICOCHEY_TRIP_NUANCEURS=non : le nuanceur du jeu seul
    const Chrono chrono{"passes du voile"};
    const auto faire = [&](NSString* nom, bool deux, int genre, std::string& refuse) -> id<MTLRenderPipelineState> {
        auto d = [MTLRenderPipelineDescriptor new];
        auto constantes = [MTLFunctionConstantValues new];
        // Ce que chaque genre laisse de côté : le voyage astral, la chair, le gouffre (ordre de imagetrip::Presences).
        const bool sans[6][3] = {{false, true, true}, {false, false, true}, {true, false, true}, {true, false, false}, {false, true, false}, {false, false, false}};
        for (int i = 0; i < 3; ++i) [constantes setConstantValue:&sans[genre][i] type:MTLDataTypeBool atIndex:20 + i];
        NSError* refus = nil;
        d.vertexFunction = sommet; d.fragmentFunction = [lib newFunctionWithName:nom constantValues:constantes error:&refus];
        if (!d.fragmentFunction) { refuse = refus.localizedDescription.UTF8String; return nil; }
        d.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA16Float;
        if (deux) d.colorAttachments[1].pixelFormat = MTLPixelFormatR32Float;
        NSError* erreur = nil;
        auto p = [gpu newRenderPipelineStateWithDescriptor:d error:&erreur];
        if (!p) refuse = erreur.localizedDescription.UTF8String;
        return p;
    };
    // Sept compilations à la fois : au tout premier lancement, macOS n'a encore rien gardé.
    if (@available(macOS 13.3, *)) gpu.shouldMaximizeConcurrentCompilation = YES;
    std::array<id<MTLRenderPipelineState>, 7> faits{};
    std::array<std::string, 7> refus;
    auto* sortie = &faits; auto* mots = &refus; const auto* un = &faire;
    dispatch_apply(7, dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^(size_t i) {
        (*sortie)[i] = i < 6 ? (*un)(@"voilePresences", true, int(i), (*mots)[i]) : (*un)(@"voileImage", false, 0, (*mots)[i]);
    });
    for (const auto& r : refus) if (!r.empty()) throw std::runtime_error(r);
    for (int i = 0; i < 6; ++i) presences[i] = faits[i];
    voile = faits[6];
}
// Tous les programmes du jeu, compilés ensemble, un par cœur. Au tout premier lancement macOS n'a rien gardé et
// chacun prend plusieurs secondes ; à la suite, une vingtaine de secondes. Les résultats ne servent pas ici : macOS
// les garde, et la vue du jeu, qui redemande les mêmes l'un après l'autre, les reçoit aussitôt. Un programme oublié
// dans cette liste serait seulement plus lent à venir. Ne touche ni à la vue ni à la fenêtre : marche d'un autre fil.
inline void prechauffer(id<MTLDevice> gpu) {
    static std::once_flag fait;
    std::call_once(fait, [gpu] {
        const Chrono chrono{"tous les programmes"};
        if (@available(macOS 13.3, *)) gpu.shouldMaximizeConcurrentCompilation = YES;
        auto jeu = nuanceurJeu(gpu, nil);
        auto composition = nuanceurComposition(gpu, nil);
        auto semis = shader(gpu, @"Semis");
        const NSUInteger ech = [gpu supportsTextureSampleCount:4] ? 4 : 1;
        const bool variantes = [gpu supportsFamily:MTLGPUFamilyApple7];
        constexpr auto hdr = MTLPixelFormatRGBA16Float;
        std::vector<std::function<void()>> aFaire;
        aFaire.push_back([&] { __strong id<MTLRenderPipelineState> p[6]; __strong id<MTLRenderPipelineState> v; pipelinesVoile(gpu, jeu, p, v); });
        for (NSUInteger e : {ech, NSUInteger(1)}) {
            for (bool melange : {false, true}) aFaire.push_back([=] { programme(gpu, jeu, @"tunnel", @"surface", melange, hdr, e, true, 3); });
            for (int m = variantes ? 0 : 3; m < 3; ++m) aFaire.push_back([=] { programme(gpu, jeu, @"tunnel", @"surface", false, hdr, e, true, m); });
            for (bool melange : {false, true}) aFaire.push_back([=] { programme(gpu, jeu, @"tunnel", @"surface", melange, hdr, e); });
            aFaire.push_back([=] { programme(gpu, jeu, @"tunnel", @"profondeurObstacle", false, hdr, e, false); });
            if (e == ech) aFaire.push_back([=] { programme(gpu, jeu, @"tunnel", @"rideauPixel", true, hdr, e); });
        }
        aFaire.push_back([=] {
            programme(gpu, composition, @"tableau", @"pixel", true);
            programme(gpu, composition, @"tableau", @"verrePanneau", true);
            programme(gpu, composition, @"tableau", @"etalonner", false);
        });
        for (NSString* n in composition.functionNames) if ([n hasPrefix:@"garde"]) aFaire.push_back([=] { // Garde.hpp
            NSError* erreur = nil;
            if (![gpu newComputePipelineStateWithFunction:[composition newFunctionWithName:n] error:&erreur]) throw std::runtime_error(erreur.localizedDescription.UTF8String);
        });
        aFaire.push_back([=] { // les pièces de verre de l'essai des couleurs (Cristaux.hpp), préparées elles aussi par la vue
            for (NSUInteger e : {ech, NSUInteger(1)}) for (NSString* n in @[@"cristal", @"eclat", @"boule", @"trait", @"repere"])
                if (e == ech || [@[@"cristal", @"eclat", @"boule"] containsObject:n])
                    programme(gpu, semis, [n stringByAppendingString:@"Sommet"], [n stringByAppendingString:@"Pixel"], true, hdr, e);
        });
        std::vector<std::string> refus(aFaire.size());
        auto* taches = &aFaire; auto* mots = &refus;
        dispatch_apply(aFaire.size(), dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^(size_t i) {
            @autoreleasepool { try { (*taches)[i](); } catch (const std::exception& e) { (*mots)[i] = e.what(); } }
        });
        for (const auto& r : refus) if (!r.empty()) throw std::runtime_error(r);
    });
}
}
