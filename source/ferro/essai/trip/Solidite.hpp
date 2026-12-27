// Ce qui garde « Trip » debout et fluide, côté Metal. Inclus par Mac.mm seulement. Les règles sont dans
// Souplesse.hpp ; ici, ce que la carte graphique rend compte, et les images de travail de chaque marche.
//   TRIP_PANNE=<n>   essai : une image sur n finit comme une erreur de la carte graphique, par le même chemin
//                    que la vraie ; hors écran, tout ce qui est gardé d'une image à l'autre est en plus abîmé.
//   TRIP_SOUPLE=0    l'image reste au plafond ; TRIP_MARCHE=<i> : elle reste à la marche i (0 : le plafond).
#pragma once
#import <Metal/Metal.h>
#include "ImageTrip.hpp"
#include "Souplesse.hpp"
#include <cstdlib>
#include <memory>
#include <mutex>
#include <vector>

namespace imagetrip {

inline int panneEssai() { static const int n = std::getenv("TRIP_PANNE") ? std::max(1, std::atoi(std::getenv("TRIP_PANNE"))) : 0; return n; }
inline int marcheImposee() {
    static const int m = [] {
        if (const char* v = std::getenv("TRIP_MARCHE")) return std::max(0, std::atoi(v));
        const char* v = std::getenv("TRIP_SOUPLE");
        return v && !std::atoi(v) ? 0 : -1;
    }();
    return m;
}
// TRIP_PAS_FIXE=<n> avec TRIP_CACHEE : la fenêtre cachée joue n images d'un soixantième de seconde exactement, puis sort. La même
// partie à chaque fois : on peut comparer avec et sans journal.
inline unsigned pasFixe() { static const unsigned n = std::getenv("TRIP_CACHEE") && std::getenv("TRIP_PAS_FIXE") ? unsigned(std::max(0, std::atoi(std::getenv("TRIP_PAS_FIXE")))) : 0; return n; }
inline bool dire() { static const bool d = std::getenv("TRIP_TEMPS") != nullptr; return d; }

// Ce que la carte graphique et l'écran répondent, d'un autre fil que le jeu, image par image.
struct Suivi {
    struct Affichee { double t, ecart, carte, travail; int marche; }; // instant, écart avec la précédente, temps de carte, du début de l'image à la fin de la carte (s)
    std::mutex verrou;
    souplesse::Pannes pannes;
    bool abimee = false;       // une image a échoué depuis la dernière dessinée
    bool mipsPerdus = false;   // les versions réduites d'une texture n'ont pas été faites
    // Une fiche par image dessinée : début, envoi à la carte, travail de la carte, affichage (secondes de l'horloge du Mac).
    struct Fiche { unsigned long long numero = ~0ull; double debut = 0, envoi = 0, carte0 = 0, carte1 = 0, vue = 0; int marche = 0; };
    std::array<Fiche, 8> fiches{};
    std::vector<Fiche> journal; bool ecrire = std::getenv("TRIP_FICHES") != nullptr; // TRIP_FICHES=<fichier> : fenêtre cachée
    double derniere = 0.;
    // Fenêtre cachée des essais (ou écran qui ne répond pas) : macOS ne montre rien, donc ne dit pas l'heure. On la calcule
    // comme l'écran le ferait : le premier battement de l'écran après la fin du travail de la carte, un battement par image au moins.
    double battement = 0.; // le dernier battement connu ; 0 : l'écran dit l'heure
    unsigned muettes = 0; bool cachee = false;
    // Pour le journal de séance : première image montrée, plus longue série d'erreurs, images dont l'écran n'a pas dit l'heure.
    double premiere = 0.; unsigned pireSuite = 0, erreursTextures = 0, sansHeure = 0, montrees = 0;
    static constexpr double kPeriode = 1. / 60;
    std::vector<Affichee> affichees;

    void envoyee(unsigned long long numero, double debut, double envoi, int marche) {
        const std::lock_guard g(verrou);
        fiches[numero % fiches.size()] = {numero, debut, envoi, 0, 0, 0, marche};
        if (battement > 0.) battement = debut;
    }
    void finie(unsigned long long numero, double t, bool reussie, double carte0, double carte1) {
        const std::lock_guard g(verrou);
        auto& f = fiches[numero % fiches.size()];
        f.carte0 = carte0; f.carte1 = carte1;
        pannes.image(t, reussie); pireSuite = std::max(pireSuite, pannes.suite());
        if (!reussie) abimee = true;
        if (battement > 0.) {
            double vu = battement + std::ceil((std::max(carte1, f.envoi) - battement) / kPeriode) * kPeriode;
            if (derniere > 0.) vu = std::max(vu, derniere + kPeriode);
            affichee(f, vu);
        }
    }
    void montree(unsigned long long numero, double t) {
        const std::lock_guard g(verrou);
        if (t > 0.) { muettes = 0; if (!cachee) battement = 0.; affichee(fiches[numero % fiches.size()], t); }
        else if (++sansHeure, ++muettes == 60) battement = fiches[numero % fiches.size()].debut; // l'écran ne dit pas l'heure : on la calcule
    }
    void affichee(Fiche& f, double t) {
        f.vue = t;
        if (premiere <= 0.) premiere = t;
        ++montrees;
        if (derniere > 0. && t > derniere) affichees.push_back({t, t - derniere, f.carte1 - f.carte0, f.carte1 - f.debut, f.marche});
        derniere = t;
        if (affichees.size() > 240) affichees.erase(affichees.begin(), affichees.begin() + 120);
        if (ecrire) journal.push_back(f);
    }
    std::vector<Affichee> prendre() { const std::lock_guard g(verrou); return std::exchange(affichees, {}); }
};

// Les images de travail d'une marche. Elles partagent la même mémoire d'une marche à l'autre : un tas par
// usage, à la taille du plafond, réservé une fois. Changer de marche ne réserve donc rien, et chaque passe
// reçoit une image exactement à sa taille : aucun nuanceur n'a à connaître les marches. Chaque image du jeu
// redessine toutes ses cibles, rien n'est relu d'une image à la suivante.
struct Cibles {
    enum { Scene, Halo, Multi, MultiZ, SceneZ, Voile, Presences, PresencesZ, Reflet, RefletZ, Nombre };
    struct Jeu { __strong id<MTLTexture> t[Nombre]; };
    souplesse::Taille haut{}; NSUInteger echantillons = 0;
    std::vector<souplesse::Taille> marches;
    std::vector<Jeu> jeux;
    __strong id<MTLHeap> tas[Nombre];
    bool refusee = false; // la mémoire a manqué à cette taille : ne pas la redemander à chaque image

    static MTLTextureDescriptor* description(int i, NSUInteger w, NSUInteger h, NSUInteger ech) {
        const auto moitie = [](NSUInteger x) { return std::max<NSUInteger>(1, x / 2); };
        MTLPixelFormat f = MTLPixelFormatRGBA16Float;
        MTLTextureUsage u = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
        bool mips = false;
        if (i == Halo) { w = std::max<NSUInteger>(1, w / 4); h = std::max<NSUInteger>(1, h / 4); u = MTLTextureUsageShaderWrite | MTLTextureUsageShaderRead; }
        if (i == Presences || i == PresencesZ || i == Reflet || i == RefletZ) { w = moitie(w); h = moitie(h); }
        if (i == MultiZ || i == SceneZ || i == RefletZ) f = MTLPixelFormatDepth32Float;
        if (i == PresencesZ) f = MTLPixelFormatR32Float;
        if (i == Multi || i == MultiZ || i == RefletZ) u = MTLTextureUsageRenderTarget;
        if (i == Reflet) mips = true;
        auto d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:f width:w height:h mipmapped:mips];
        if (i == Multi || i == MultiZ) { d.textureType = MTLTextureType2DMultisample; d.sampleCount = ech; }
        d.storageMode = MTLStorageModePrivate; d.usage = u;
        d.hazardTrackingMode = MTLHazardTrackingModeTracked;
        return d;
    }
    // La couleur et la profondeur multisamples sont résolues dans deux autres
    // textures. Le reflet ne conserve pas sa profondeur. Ces trois cibles sont
    // effacées avant le dessin et ne sont jamais relues après la passe Metal.
    static id<MTLTexture> temporaire(id<MTLDevice> gpu, MTLTextureDescriptor* d) {
        if (d.usage != MTLTextureUsageRenderTarget || ![gpu supportsFamily:MTLGPUFamilyApple7]) return nil;
        d.storageMode = MTLStorageModeMemoryless;
        auto t = [gpu newTextureWithDescriptor:d];
        d.storageMode = MTLStorageModePrivate;
        return t;
    }
    static id<MTLTexture> individuelle(id<MTLDevice> gpu, MTLTextureDescriptor* d) {
        if (auto t = temporaire(gpu, d)) return t;
        return [gpu newTextureWithDescriptor:d];
    }
    // Faux si la mémoire manque : le jeu garde alors ses images à lui, à la taille demandée.
    bool preparer(id<MTLDevice> gpu, souplesse::Taille t, NSUInteger ech) {
        if (haut == t && echantillons == ech) return !refusee;
        *this = {};
        haut = t; echantillons = ech; marches = souplesse::marches(t);
        jeux.resize(marches.size());
        for (int i = 0; i < Nombre; ++i) {
            if (ech < 2 && (i == Multi || i == MultiZ)) continue;
            if (i == Multi || i == MultiZ || i == RefletZ) {
                size_t k = 0;
                for (const auto& m : marches) {
                    auto t = temporaire(gpu, description(i, m.largeur, m.hauteur, ech));
                    if (!t) break;
                    jeux[k++].t[i] = t;
                }
                if (k == marches.size()) continue;
                // En cas de refus, le tas privé remplace toutes les marches de cette cible.
            }
            NSUInteger octets = 0;
            for (const auto& m : marches) {
                const auto s = [gpu heapTextureSizeAndAlignWithDescriptor:description(i, m.largeur, m.hauteur, ech)];
                octets = std::max(octets, (s.size + s.align - 1) / s.align * s.align);
            }
            auto d = [MTLHeapDescriptor new];
            d.type = MTLHeapTypePlacement; d.storageMode = MTLStorageModePrivate;
            d.hazardTrackingMode = MTLHazardTrackingModeTracked; d.size = octets;
            tas[i] = [gpu newHeapWithDescriptor:d];
            if (!tas[i]) return renoncer(t, ech);
        }
        for (size_t k = 0; k < marches.size(); ++k) for (int i = 0; i < Nombre; ++i) if (tas[i]) {
            jeux[k].t[i] = [tas[i] newTextureWithDescriptor:description(i, marches[k].largeur, marches[k].hauteur, ech) offset:0];
            if (!jeux[k].t[i]) return renoncer(t, ech);
        }
        return true;
    }
    bool renoncer(souplesse::Taille t, NSUInteger ech) { *this = {}; haut = t; echantillons = ech; refusee = true; return false; }
};

} // namespace imagetrip
