// Le garde-fou contre les éclairs : ses réglages et sa mémoire. Le calcul est dans Garde.metal.
//   TRIP_ANTI_ECLAIRS=non : sans lui, pour mesurer ce qu'il change et ce qu'il coûte (essais).
#pragma once
#import <Metal/Metal.h>
#include "GardeCommune.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <stdexcept>

namespace imagetrip {
using garde::GardeU;
struct Garde {
    enum Passe { Mesure, Compte, Largeur, Force, Liste, Etendre, Fondre, Trainee, Rendu, Nombre };
    id<MTLComputePipelineState> passes[Nombre];
    id<MTLBuffer> mesure, cases, champ, somme, memoires[2], liste, memoireTout, montree, casesRendu; // les trois dernières : l'image rendue
    id<MTLTexture> correction, forces;
    GardeU u; unsigned derniere = 0;
    garde::Suivi suivi;
    void preparer(id<MTLDevice> gpu, id<MTLLibrary> lib) {
        NSString* noms[Nombre] = {@"gardeMesure", @"gardeCompte", @"gardeLargeur", @"gardeForce", @"gardeListe", @"gardeEtendre", @"gardeFondre", @"gardeTrainee", @"gardeRendu"};
        for (int i = 0; i < Nombre; ++i) {
            NSError* erreur = nil;
            passes[i] = [gpu newComputePipelineStateWithFunction:[lib newFunctionWithName:noms[i]] error:&erreur];
            if (!passes[i]) throw std::runtime_error(erreur ? erreur.localizedDescription.UTF8String : "Garde-fou absent");
        }
    }
    // Une image du jeu est finie, pas encore montrée. « reglage » : celui d'etalonner. « image » : son numéro, pour voir une coupure.
    // « tenue » : la boule est posée sur la vitre et bouge avec elle. « film » : l'ouverture ou la fin. Écrits
    // d'avance, ils tiennent la limite sans lui, et sa traînée y effacerait ce qu'on doit voir. Il n'y agit que si la main secoue la vitre,
    // ou en Confort ; quand le jeu reprend, il attend une seconde, le temps d'oublier le film.
    void passer(id<MTLCommandBuffer> cmd, id<MTLTexture> scene, id<MTLTexture> halo, const void* reglage, size_t taille,
                id<MTLTexture> profondeur, const scene::Scene& sc, float largeurSurHauteur, float dt, unsigned image, bool confort, bool tenue, bool film) {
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
            mesure = tampon(16); cases = tampon(252); champ = tampon(16); somme = tampon(16); for (auto& m : memoires) m = tampon(8 * points * points);
            liste = [gpu newBufferWithLength:32 options:MTLResourceStorageModePrivate];
            memoireTout = tampon(8 * points * points); montree = tampon(16); casesRendu = tampon(252);
            forces = image(MTLPixelFormatRG16Float, 1); correction = image(MTLPixelFormatRGBA16Float, points);
            if (!mesure || !cases || !champ || !somme || !memoires[0] || !memoires[1] || !memoireTout || !montree || !casesRendu || !liste || !forces || !correction) throw std::runtime_error("Mémoire du garde-fou indisponible");
            u.cols = cols; u.lignes = lignes; u.neuf = 1;
        } else u.neuf = image != derniere + 1 || u.maintenant > 3600.f; // l'heure repart de zéro toutes les heures : elle garde sa précision
        derniere = image;
        static const bool sans = std::getenv("TRIP_ANTI_ECLAIRS") && !std::strcmp(std::getenv("TRIP_ANTI_ECLAIRS"),"non");
        garde::calculer(u,suivi,sc,largeurSurHauteur,dt,confort,tenue,film,profondeur!=nil,sans);
        if(sans)return;
        auto e = [cmd computeCommandEncoder];
        [e setBytes:reglage length:taille atIndex:1]; [e setBytes:&u length:sizeof u atIndex:2];
        [e setBuffer:mesure offset:0 atIndex:3]; [e setBuffer:cases offset:0 atIndex:4];
        [e setBuffer:champ offset:0 atIndex:5]; [e setBuffer:somme offset:0 atIndex:6]; [e setBuffer:memoires[image & 1] offset:0 atIndex:7]; [e setBuffer:memoires[~image & 1] offset:0 atIndex:9]; // lue, écrite ; à l'image suivante, l'inverse
        [e setBuffer:liste offset:0 atIndex:8];
        [e setBytes:&sc.vue length:sizeof sc.vue atIndex:10]; [e setBuffer:casesRendu offset:0 atIndex:11];
        [e setBuffer:memoireTout offset:0 atIndex:12]; [e setBuffer:montree offset:0 atIndex:13];
        [e setTexture:scene atIndex:0]; [e setTexture:halo atIndex:1]; [e setTexture:correction atIndex:2]; [e setTexture:forces atIndex:3];
        [e setTexture:profondeur atIndex:4];
        const auto lancer = [&](int i) {
            [e setComputePipelineState:passes[i]];
            if (i == Compte) [e dispatchThreads:MTLSizeMake(cols * lignes, 1, 1) threadsPerThreadgroup:MTLSizeMake(64, 1, 1)];
            else if (i == Liste) [e dispatchThreads:MTLSizeMake(1, 1, 1) threadsPerThreadgroup:MTLSizeMake(1, 1, 1)];
            else if (i == Trainee) [e dispatchThreadgroupsWithIndirectBuffer:liste indirectBufferOffset:0 threadsPerThreadgroup:MTLSizeMake(points * points, 1, 1)];
            else [e dispatchThreads:MTLSizeMake(cols, lignes, 1) threadsPerThreadgroup:MTLSizeMake(8, 8, 1)];
        };
        for (int i = 0; i < Nombre; ++i) lancer(i);
        // Les mêmes comptes sur l'image rendue, un peu plus tôt : ils serviront à l'image suivante.
        GardeU v = u; garde::ferro_garde_rendu(v, confort);
        [e setBytes:&v length:sizeof v atIndex:2]; [e setBuffer:montree offset:0 atIndex:3]; [e setBuffer:casesRendu offset:0 atIndex:4];
        for (int i : {int(Compte), int(Largeur), int(Force)}) lancer(i);
        [e endEncoding];
    }
};
}
