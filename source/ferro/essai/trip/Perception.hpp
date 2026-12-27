// Les deux passes Metal de perception partagent leurs données avec Direct3D.
#pragma once
#import <Metal/Metal.h>
#include "PerceptionCommune.hpp"

namespace imagetrip {
struct Perception {
    PerceptionCommune commune;
    id<MTLRenderPipelineState> passeHist = nil, passeImage = nil;
    id<MTLTexture> sortie = nil, hist[2]{nil, nil};
    NSUInteger largeur = 0, hauteur = 0;
    HistoriquePerception historique;

    void preparer(id<MTLDevice> gpu, id<MTLLibrary> lib) {
        if (![lib.functionNames containsObject:@"voileSommet"]) return; // RICOCHEY_TRIP_NUANCEURS=non
        auto faire = [&](NSString* nom) -> id<MTLRenderPipelineState> {
            auto d = [MTLRenderPipelineDescriptor new];
            d.vertexFunction = fonction(lib, @"voileSommet");
            d.fragmentFunction = fonction(lib, nom);
            if (!d.fragmentFunction) throw std::runtime_error(std::string("Fonction absente : ") + nom.UTF8String);
            d.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA16Float;
            NSError* erreur = nil;
            auto p = [gpu newRenderPipelineStateWithDescriptor:d error:&erreur];
            if (!p) throw std::runtime_error(erreur ? erreur.localizedDescription.UTF8String : "Perception refusée");
            return p;
        };
        passeHist = faire(@"pc_historique");
        passeImage = faire(@"perceptionImage");
    }

    id<MTLTexture> passer(id<MTLCommandBuffer> cmd, id<MTLTexture> scene, const scene::Camera& cam,
                          const Tampon& t, const trip::Etat& e, bool confort, float dt, unsigned image, bool pause) {
        if (!passeHist || !passeImage || !scene) return scene;
        const bool nouvelleTaille = !sortie || scene.width != largeur || scene.height != hauteur;
        const auto calcul = commune.calculer(cam, t, e, confort, dt, image, nouvelleTaille);
        if (!calcul) return scene;
        const auto& u = *calcul;
        const NSUInteger w = scene.width, h = scene.height;
        if (nouvelleTaille) {
            id<MTLDevice> gpu = cmd.device;
            auto faireTex = [&](NSUInteger tw, NSUInteger th) {
                auto d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
                                                                           width:std::max<NSUInteger>(1, tw)
                                                                          height:std::max<NSUInteger>(1, th)
                                                                       mipmapped:NO];
                d.storageMode = MTLStorageModePrivate;
                d.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
                return [gpu newTextureWithDescriptor:d];
            };
            sortie = faireTex(w, h);
            hist[0] = faireTex(w / 2, h / 2);
            hist[1] = faireTex(w / 2, h / 2);
            if (!sortie || !hist[0] || !hist[1]) throw std::runtime_error("Textures de perception indisponibles");
            largeur = w; hauteur = h; historique = {};
        }

        const unsigned src = historique.courant;
        const unsigned dst = historique.destination(u, pause);
        if (dst != src) {
            auto pH = [MTLRenderPassDescriptor renderPassDescriptor];
            pH.colorAttachments[0].texture = hist[dst];
            pH.colorAttachments[0].loadAction = MTLLoadActionDontCare;
            pH.colorAttachments[0].storeAction = MTLStoreActionStore;
            auto eH = [cmd renderCommandEncoderWithDescriptor:pH];
            [eH setRenderPipelineState:passeHist];
            [eH setFragmentBytes:&cam length:sizeof cam atIndex:0];
            [eH setFragmentBytes:&t length:sizeof t atIndex:1];
            [eH setFragmentBytes:&u length:sizeof u atIndex:2];
            [eH setFragmentTexture:scene atIndex:0];
            [eH setFragmentTexture:hist[src] atIndex:1];
            [eH drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
            [eH endEncoding];
        }

        // Passe 2 : image transformée pleine taille.
        auto pI = [MTLRenderPassDescriptor renderPassDescriptor];
        pI.colorAttachments[0].texture = sortie;
        pI.colorAttachments[0].loadAction = MTLLoadActionDontCare;
        pI.colorAttachments[0].storeAction = MTLStoreActionStore;
        auto eI = [cmd renderCommandEncoderWithDescriptor:pI];
        [eI setRenderPipelineState:passeImage];
        [eI setFragmentBytes:&cam length:sizeof cam atIndex:0];
        [eI setFragmentBytes:&t length:sizeof t atIndex:1];
        [eI setFragmentBytes:&u length:sizeof u atIndex:2];
        [eI setFragmentTexture:scene atIndex:0];
        [eI setFragmentTexture:hist[dst] atIndex:1];
        [eI drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
        [eI endEncoding];

        return sortie;
    }
};

} // namespace imagetrip
