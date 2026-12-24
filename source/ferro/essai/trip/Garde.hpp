// Le garde-fou contre les éclairs : ses réglages et sa mémoire. Le calcul est dans Garde.metal.
//   TRIP_ANTI_ECLAIRS=non : sans lui, pour mesurer ce qu'il change et ce qu'il coûte (essais).
#pragma once
#import <Metal/Metal.h>
#include "../../OptiqueBilles.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <stdexcept>

namespace imagetrip {
struct GardeU {
    uint32_t cols = 0, lignes = 0; float maille[2]{};
    float dt = 0, maintenant = 0, neuf = 1, compte = 6;
    float surface[2]{.12f, .22f}, battements[2]{5.f, 6.5f};
    float fondu = .25f, lache = .6f, nombre = 0, coupe = 0;
    scene::V billes[6]{}, rafale{4, .4f, 1, 1}, vitre{}, creux{};
};
static_assert(sizeof(GardeU) == 208);
struct Garde {
    enum Passe { Mesure, Compte, Largeur, Force, Liste, Fondre, Trainee, Nombre };
    id<MTLComputePipelineState> passes[Nombre];
    id<MTLBuffer> mesure, cases, champ, somme, memoire, liste, actives;
    id<MTLTexture> correction, forces;
    GardeU u; unsigned derniere = 0;
    // La main : ses demi-tours sur chaque axe. Une vitre secouée fait clignoter tout ce qu'elle balaie : son cadre rejoint alors la traînée.
    struct Axe { float extreme = 0, sens = 0, dates[4]{-9, -9, -9, -9}; unsigned k = 0; } axes[2];
    float net = 1, depuisFilm = 9;

    void preparer(id<MTLDevice> gpu, id<MTLLibrary> lib) {
        NSString* noms[Nombre] = {@"gardeMesure", @"gardeCompte", @"gardeLargeur", @"gardeForce", @"gardeListe", @"gardeFondre", @"gardeTrainee"};
        for (int i = 0; i < Nombre; ++i) {
            NSError* erreur = nil;
            passes[i] = [gpu newComputePipelineStateWithFunction:[lib newFunctionWithName:noms[i]] error:&erreur];
            if (!passes[i]) throw std::runtime_error(erreur ? erreur.localizedDescription.UTF8String : "Garde-fou absent");
        }
    }
    // Une image du jeu est finie, pas encore montrée. « reglage » : celui d'etalonner. « image » : son numéro, pour voir une coupure.
    // « tenue » : la boule est posée sur la vitre et bouge avec elle. « film » : l'ouverture, l'envol, l'atterrissage ou la fin. Écrits
    // d'avance, ils tiennent la limite sans lui, et sa traînée y effacerait ce qu'on doit voir. Il n'y agit que si la main secoue la vitre,
    // ou en Confort ; quand le jeu reprend, il attend une seconde, le temps d'oublier le film.
    void passer(id<MTLCommandBuffer> cmd, id<MTLTexture> scene, id<MTLTexture> halo, const void* reglage, size_t taille,
                const scene::Scene& sc, float largeurSurHauteur, float dt, unsigned image, bool confort, bool tenue, bool film) {
        constexpr uint32_t cols = 128, points = 8; // l'échelle du contrôle : 1024 points de large, des cases de 8
        const uint32_t lignes = std::clamp(uint32_t(std::ceil(cols / largeurSurHauteur - 1e-4f)), 1u, 512u);
        if (!correction || lignes != u.lignes) {
            const NSUInteger n = cols * lignes; id<MTLDevice> gpu = cmd.device;
            const auto tampon = [&](NSUInteger octets) { return [gpu newBufferWithLength:n * octets options:MTLResourceStorageModePrivate]; };
            const auto image = [&](MTLPixelFormat format, NSUInteger k) {
                auto d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format width:cols * k height:lignes * k mipmapped:NO];
                d.storageMode = MTLStorageModePrivate; d.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
                return [gpu newTextureWithDescriptor:d];
            };
            mesure = tampon(4); cases = tampon(104); champ = tampon(16); somme = tampon(16); memoire = tampon(8 * points * points);
            actives = tampon(4); liste = [gpu newBufferWithLength:16 options:MTLResourceStorageModePrivate];
            forces = image(MTLPixelFormatR16Float, 1); correction = image(MTLPixelFormatRGBA16Float, points);
            if (!mesure || !cases || !champ || !somme || !memoire || !actives || !liste || !forces || !correction) throw std::runtime_error("Mémoire du garde-fou indisponible");
            u.cols = cols; u.lignes = lignes; u.neuf = 1;
        } else u.neuf = image != derniere + 1 || u.maintenant > 3600.f; // l'heure repart de zéro toutes les heures : elle garde sa précision
        derniere = image;
        u.maille[0] = 1.f / cols; u.maille[1] = largeurSurHauteur / cols;
        u.dt = std::clamp(dt, 0.f, .1f); u.maintenant = u.neuf > .5f ? 0.f : u.maintenant + u.dt;
        // Réglé sur vingt-quatre films (ECLAIRS.md) : le moins d'effet qui garde de la marge partout. En Confort, il intervient plus tôt.
        u.compte = confort ? 5 : 6; u.rafale.x = confort ? 3 : 4; u.fondu = confort ? .35f : .25f;
        u.surface[0] = confort ? .10f : .12f; u.surface[1] = confort ? .20f : .22f;
        u.battements[0] = confort ? 4.f : 5.f; u.battements[1] = confort ? 6.f : 6.5f;
        static const bool sans = std::getenv("TRIP_ANTI_ECLAIRS") && !std::strcmp(std::getenv("TRIP_ANTI_ECLAIRS"), "non");
        u.coupe = sans;
        if (sans) return;
        u.rafale.z = largeurSurHauteur; vitre(sc); billes(sc, tenue);
        depuisFilm = film ? 0.f : depuisFilm + u.dt;
        const float veut = confort ? 1.f : std::max(1.f - net, std::clamp((depuisFilm - .7f) / .4f, 0.f, 1.f));
        u.rafale.w = u.neuf > .5f ? veut : std::max(veut, u.rafale.w - u.dt / .25f);
        auto e = [cmd computeCommandEncoder];
        [e setBytes:reglage length:taille atIndex:1]; [e setBytes:&u length:sizeof u atIndex:2];
        [e setBuffer:mesure offset:0 atIndex:3]; [e setBuffer:cases offset:0 atIndex:4];
        [e setBuffer:champ offset:0 atIndex:5]; [e setBuffer:somme offset:0 atIndex:6]; [e setBuffer:memoire offset:0 atIndex:7];
        [e setBuffer:liste offset:0 atIndex:8]; [e setBuffer:actives offset:0 atIndex:9];
        [e setTexture:scene atIndex:0]; [e setTexture:halo atIndex:1]; [e setTexture:correction atIndex:2]; [e setTexture:forces atIndex:3];
        for (int i = 0; i < Nombre; ++i) {
            [e setComputePipelineState:passes[i]];
            if (i == Compte) [e dispatchThreads:MTLSizeMake(cols * lignes, 1, 1) threadsPerThreadgroup:MTLSizeMake(64, 1, 1)];
            else if (i == Liste) [e dispatchThreads:MTLSizeMake(1, 1, 1) threadsPerThreadgroup:MTLSizeMake(1, 1, 1)];
            else if (i == Trainee) [e dispatchThreadgroupsWithIndirectBuffer:liste indirectBufferOffset:0 threadsPerThreadgroup:MTLSizeMake(points * points, 1, 1)];
            else [e dispatchThreads:MTLSizeMake(cols, lignes, 1) threadsPerThreadgroup:MTLSizeMake(8, 8, 1)];
        }
        [e endEncoding];
    }
    // Les boules, là où elles sont dessinées : le garde-fou laisse nettes celles qui volent. Posée sur la vitre, la boule suit son sort ;
    // passée derrière elle, elle est perdue.
    void billes(const scene::Scene& sc, bool tenue) {
        const float plan = sc.reflet.raquette.z - 60.f;
        int n = 0;
        for (const auto& o : sc.objets) {
            if (n == 6) break;
            if (int(o.pose.centre.w) != scene::Chrome) continue;
            const auto p = optiquebilles::projeter(sc.vue, o.pose);
            if (!p) continue;
            const float z = o.pose.centre.z - sc.vue.oeil.z, rayon = .5f * std::max({o.pose.taille.x, o.pose.taille.y, o.pose.taille.z});
            u.billes[n++] = {p->x, p->y, .5f * sc.vue.projection.z / sc.vue.monde.y * rayon / std::max(2.f, z - rayon),
                std::clamp(1.f + (o.pose.centre.z - plan) / 60.f, 0.f, 1.f) * (tenue ? net : 1.f)};
        }
        u.nombre = float(n);
    }
    // Le cadre de la vitre du joueur, de sa face avant au bord du trou de sa face arrière.
    void vitre(const scene::Scene& sc) {
        const auto& c = sc.vue; const auto& r = sc.reflet.raquette;
        secousse(r.x, r.y);
        u.vitre = u.creux = {};
        for (const auto& o : sc.objets) { // une traverse de la vraie vitre, pas d'une jumelle ; les montants, eux, raccourcissent quand elle file
            const auto& p = o.pose; const float a = .5f * p.taille.x, b = p.taille.y;
            if (int(p.centre.w) != scene::Cadre || b >= a || std::abs(p.centre.x - r.x) > .5f ||
                std::abs(std::abs(p.centre.y - r.y) - (a - .5f * b)) > .5f) continue;
            const auto projeter = [&](float demi, float z) {
#ifdef RICOCHEY_VOYAGE_VIRAGE
                if (optiquevirage::actif(c, z)) return optiquevirage::raquette(c, r.x, r.y, demi, z);
#endif
                const float d = std::max(2.f, z - c.oeil.z), sv = .5f * c.projection.z / (c.monde.y * d), su = sv * c.projection.y / c.projection.x;
                return scene::V{.5f + (r.x - c.oeil.x) * su, .5f + (r.y - c.oeil.y) * sv, demi * su, demi * sv};
            };
            u.vitre = projeter(a, p.centre.z - .5f * p.taille.z);
            const auto trou = projeter(a - b, p.centre.z + .5f * p.taille.z);
            u.creux = {trou.z, trou.w, net * std::clamp(p.teinte.w, 0.f, 1.f), 0};
            return;
        }
    }
    // Ses demi-tours dans la dernière seconde : à deux elle est nette, à quatre elle est fondue.
    void secousse(float x, float y) {
        constexpr float course = 30.f; // cm : en deçà, ce n'est pas un demi-tour
        if (u.neuf > .5f) { axes[0] = {x}; axes[1] = {y}; net = 1; }
        const float place[2]{x, y}; int tours = 0;
        for (int i = 0; i < 2; ++i) {
            auto& q = axes[i]; const float v = place[i];
            if (q.sens == 0) { if (std::abs(v - q.extreme) > course) { q.sens = v > q.extreme ? 1.f : -1.f; q.extreme = v; } }
            else if ((v - q.extreme) * q.sens > 0) q.extreme = v;
            else if ((q.extreme - v) * q.sens > course) { q.sens = -q.sens; q.extreme = v; q.dates[q.k++ % 4] = u.maintenant; }
            int n = 0; for (float t : q.dates) n += t > u.maintenant - 1.1f;
            tours = std::max(tours, n);
        }
        const float s = std::clamp((float(tours) - 1.5f) / 2.f, 0.f, 1.f), cible = 1.f - s * s * (3.f - 2.f * s);
        net += (cible - net) * (1.f - std::exp(-u.dt / .1f));
    }
};
}
