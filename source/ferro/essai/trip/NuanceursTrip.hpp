// Chargement du nuanceur du jeu avec les trips. Inclus par Mac.mm seulement.
// Source compilée : Trip.metal + Satellites.metal + Jeu.metal + Prisme.metal + Dub.metal + Enfer.metal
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
// Les lieux ajoutés à ceux d'origine : le fichier, le préfixe qu'y portent ses fonctions, celui qu'elles prennent dans le jeu
// (le numéro est la variante de Trip.hpp). Un fichier absent ou vide laisse la place au lieu d'origine.
struct FichierLieu { NSString *fichier, *ecrit, *nom; };
static const FichierLieu kFichiersLieux[] = {
    {@"PrismeRecif", @"prismeB", @"prisme1"}, {@"PrismeChampignons", @"prismeB", @"prisme2"}, {@"PrismeNeon", @"prismeB", @"prisme3"},
    {@"DubPlage", @"dubB", @"dub0"}, {@"DubMontagne", @"dubB", @"dub1"}, {@"DubKingston", @"dubB", @"dub2"},
    {@"EnferMesse", @"enferB", @"enfer1"}, {@"EnferDatura", @"enferB", @"enfer2"}};
inline NSString* sourceOptionnelle(NSString* nom, NSString* dossier) {
    NSString* chemin = dossier ? [dossier stringByAppendingPathComponent:[nom stringByAppendingPathExtension:@"metal"]] : nil;
    if (!chemin || ![NSFileManager.defaultManager fileExistsAtPath:chemin])
        chemin = [[NSBundle mainBundle] pathForResource:nom ofType:@"metal"];
    if (!chemin) return nil;
    NSError* erreur = nil;
    NSString* texte = [NSString stringWithContentsOfFile:chemin encoding:NSUTF8StringEncoding error:&erreur];
    if (!texte) throw std::runtime_error(erreur.localizedDescription.UTF8String);
    if (![texte stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet].length) return nil;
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
        if (sansTrips) return [gpu newLibraryWithSource:sourceNuanceur(@"Jeu", nil) options:o error:erreur];
        MTLCompileOptions* oc = [o copy];
        NSMutableDictionary* macros = [NSMutableDictionary dictionaryWithDictionary:oc.preprocessorMacros ?: @{}];
        NSMutableArray<NSString*>* parts = [NSMutableArray arrayWithObjects:sourceNuanceur(@"Trip", dossier),
            sourceNuanceur(@"Chrome", dossier), sourceNuanceur(@"Satellites", dossier), sourceNuanceur(@"Jeu", nil),
            sourceNuanceur(@"Prisme", dossier), sourceNuanceur(@"Dub", dossier), sourceNuanceur(@"Enfer", dossier), nil];
        for (const auto& l : kFichiersLieux) if (NSString* source = sourceOptionnelle(l.fichier, dossier)) {
            [parts addObject:[NSString stringWithFormat:@"namespace lieu_%@ {\n%@\n}\n", l.nom, [source stringByReplacingOccurrencesOfString:l.ecrit withString:l.nom]]]; // chacun chez soi : deux auteurs ont pu choisir le même nom
            macros[[@"LIEU_" stringByAppendingString:l.nom.uppercaseString]] = @1;
        }
        [parts addObjectsFromArray:@[sourceNuanceur(@"Astral", dossier), sourceNuanceur(@"Murs", dossier),
            sourceNuanceur(@"Objets", dossier), sourceNuanceur(@"Voile", dossier), sourceNuanceur(@"Ouverture", dossier), sourceNuanceur(@"Perception", dossier)]];
        oc.preprocessorMacros = macros;
        return [gpu newLibraryWithSource:[parts componentsJoinedByString:@""] options:oc error:erreur];
    };
    NSError* erreur = nil;
    if (choix.length && !sansTrips) {
        if (auto lib = compiler(choix, &erreur)) return lib;
        fprintf(stderr, TRIP_NOM " : nuanceurs de %s refusés, ceux de l'application servent.\n%s\n",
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
    auto lib = [gpu newLibraryWithSource:[@[sourceNuanceur(@"Chrome", nil), sourceNuanceur(@"Composition", nil),
            sourceNuanceur(@"Garde", [choix isEqualToString:@"non"] ? nil : choix)] componentsJoinedByString:@"\n"]
                                 options:optionsTrip(options) error:&erreur];
    if (!lib) throw std::runtime_error(erreur.localizedDescription.UTF8String);
    return lib;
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
        // Le couloir sans trip et les passes communes du voile ; les lieux des trips suivent, d'un autre fil (Lieux.hpp).
        lieux().ouvrir(gpu, jeu, ech, variantes);
        lieux().demander(Lieux::Aucun, true); lieux().demander(Lieux::Voile, true);
        for (NSUInteger e : {ech, NSUInteger(1)}) aFaire.push_back([=] { programme(gpu, jeu, @"tunnel", @"profondeurObstacle", false, hdr, e, false); });
        for (NSString* n in @[@"rideauPixel", @"objetPixel", @"cadreVif"]) aFaire.push_back([=] { programme(gpu, jeu, @"tunnel", n, ![n isEqualToString:@"cadreVif"], hdr, ech); });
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
        lieux().attendre(Lieux::Aucun); lieux().attendre(Lieux::Voile);
    });
}
}
