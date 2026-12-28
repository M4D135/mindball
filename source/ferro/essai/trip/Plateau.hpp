// Passe de géométrie de l'ouverture. Elle réemploie les cibles MSAA du
// couloir une fois sa couleur et sa profondeur résolues. Le canal alpha
// identifie la silhouette pour le raccord astral, y compris sur ses bords.
#pragma once
#include "Plans.hpp"

namespace imagetrip {
class Plateau {
    struct Lot {
        id<MTLBuffer> sommets, classes;
        id<MTLTexture> lumiere, relief;
        uint32_t nombre;
    };
    struct Decor {
        Lot acteur{}, fond{};
        int lieu = -1;
        bool matin = false;
        id<MTLBuffer> pose;
        id<MTLTexture> sourcils, details, distances, couleur, z;
        PlanFilm cameras{};
    };
    Decor decor{};
    id<MTLRenderPipelineState> etat = nil;
    NSUInteger echantillons = 0;

    void charger(id<MTLDevice> gpu, int scene, plans::Eclairage lumiere) {
        if (decor.lieu == scene && decor.matin == lumiere.jour) return;
        const plans::Chemin dossier = plans::Chemin(NSBundle.mainBundle.resourcePath.fileSystemRepresentation) / "Plans";
        MTKTextureLoader* chargeur = [[MTKTextureLoader alloc] initWithDevice:gpu];
        auto image = [&](const std::string& nom, bool srgb, int taille = 2048) {
            NSError* erreur = nil;
            auto url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:(dossier / nom).c_str()]];
            id<MTLTexture> t = [chargeur newTextureWithContentsOfURL:url options:@{
                MTKTextureLoaderOptionSRGB:@(srgb), MTKTextureLoaderOptionGenerateMipmaps:@YES,
                MTKTextureLoaderOptionOrigin:MTKTextureLoaderOriginTopLeft} error:&erreur];
            if (!t || t.width != taille || t.height != taille)
                throw std::runtime_error("Texture du plan incorrecte : " + nom);
            return t;
        };
        auto tampon = [&](const plans::Octets& donnees) {
            auto b = [gpu newBufferWithBytes:donnees.data() length:donnees.size() options:MTLResourceStorageModeShared];
            if (!b) throw std::runtime_error("Tampon du plan indisponible");
            return b;
        };
        auto lot = [&](const std::string& nom) {
            const plans::Lot m(dossier, nom);
            return Lot{tampon(m.sommets), tampon(m.classes), image(lumiere.lumiere(nom), true),
                       image(nom + "-relief.png", false), m.nombre};
        };
        if (!decor.pose) {
            decor.cameras = plans::cameras(dossier);
            decor.acteur = lot("Proche");
            decor.sourcils = image("Sourcils.png", false, 512);
            decor.pose = tampon(plans::lire(dossier / "Proche.pose", decor.acteur.nombre * 16));
        } else if (decor.matin != lumiere.jour) {
            decor.acteur.lumiere = image(lumiere.lumiere("Proche"), true);
        }
        decor.details = image(lumiere.details(scene), true);
        {
            const auto mm = plans::lire(dossier / lumiere.distance(scene), 2048 * 2048 * 2);
            auto d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR16Uint
                               width:2048 height:2048 mipmapped:NO];
            d.storageMode = MTLStorageModeShared;
            d.usage = MTLTextureUsageShaderRead;
            decor.distances = [gpu newTextureWithDescriptor:d];
            if (!decor.distances) throw std::runtime_error("Profondeur des détails indisponible");
            [decor.distances replaceRegion:MTLRegionMake2D(0,0,2048,2048) mipmapLevel:0
                  withBytes:mm.data() bytesPerRow:4096];
        }
        if (decor.lieu == scene)
            decor.fond.lumiere = image(lumiere.lumiere(plans::noms.at(scene)), true);
        else
            decor.fond = lot(plans::noms.at(scene));
        decor.matin = lumiere.jour;
        decor.lieu = scene;
    }

public:
    void liberer() {
        if (decor.pose) decor = {};
    }
    id<MTLTexture> dessiner(id<MTLCommandBuffer> cmd, const trip::Etat& e, const Tampon& t,
                            id<MTLTexture> cible, id<MTLTexture> multi, id<MTLTexture> multiZ,
                            id<MTLDepthStencilState> profondeur, NSUInteger ech) {
        id<MTLDevice> gpu = cmd.device;
        const NSUInteger w = cible.width, h = cible.height;
        if (!etat || echantillons != ech) {
            // Metal compile en mémoire, sans accès aux en-têtes du paquet.
            NSString* code = [sourceNuanceur(@"Plateau", nil)
                stringByReplacingOccurrencesOfString:@"#include \"Ambiance.metal\""
                withString:sourceNuanceur(@"Ambiance", nil)];
            NSError* erreur = nil;
            auto lib = [gpu newLibraryWithSource:code options:nil error:&erreur];
            if (!lib) throw std::runtime_error(erreur.localizedDescription.UTF8String);
            etat = programme(gpu, lib, @"plateauSommet", @"plateauPixel",
                             false, MTLPixelFormatRGBA16Float, ech);
            echantillons = ech;
            decor.couleur = decor.z = nil;
        }
        charger(gpu, e.scene, {matin(e)});
        if (decor.couleur.width != w || decor.couleur.height != h) {
            auto d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
                               width:w height:h mipmapped:NO];
            d.storageMode = MTLStorageModePrivate;
            d.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
            decor.couleur = [gpu newTextureWithDescriptor:d];
            if (ech == 1) {
                d.pixelFormat = MTLPixelFormatDepth32Float;
                d.usage = MTLTextureUsageRenderTarget;
                decor.z = [gpu newTextureWithDescriptor:d];
            }
            if (!decor.couleur || (ech == 1 && !decor.z))
                throw std::runtime_error("Cible du plan indisponible");
        }
        auto film = plans::cadre(decor.cameras, e, t, float(w) / h);
        auto passe = [MTLRenderPassDescriptor renderPassDescriptor];
        auto c = passe.colorAttachments[0];
        c.texture = ech > 1 ? multi : decor.couleur;
        if (ech > 1) c.resolveTexture = decor.couleur;
        c.loadAction = MTLLoadActionClear;
        c.clearColor = MTLClearColorMake(.005,.008,.014,0.);
        c.storeAction = ech > 1 ? MTLStoreActionMultisampleResolve : MTLStoreActionStore;
        passe.depthAttachment.texture = ech > 1 ? multiZ : decor.z;
        passe.depthAttachment.loadAction = MTLLoadActionClear;
        passe.depthAttachment.clearDepth = 1.;
        passe.depthAttachment.storeAction = MTLStoreActionDontCare;
        auto enc = [cmd renderCommandEncoderWithDescriptor:passe];
        [enc setRenderPipelineState:etat];
        [enc setDepthStencilState:profondeur];
        [enc setVertexBuffer:decor.pose offset:0 atIndex:3];
        [enc setFragmentTexture:decor.sourcils atIndex:2];
        [enc setFragmentTexture:decor.details atIndex:3];
        [enc setFragmentTexture:decor.distances atIndex:4];
        for (int i = 0; i < 2; ++i) {
            const Lot& lot = i ? decor.fond : decor.acteur;
            film.jeu[0] = i && e.scene ? 2.f : float(i);
            [enc setVertexBytes:&film length:sizeof film atIndex:1];
            [enc setFragmentBytes:&film length:sizeof film atIndex:1];
            [enc setVertexBuffer:lot.sommets offset:0 atIndex:0];
            [enc setVertexBuffer:lot.classes offset:0 atIndex:2];
            [enc setFragmentTexture:lot.lumiere atIndex:0];
            [enc setFragmentTexture:lot.relief atIndex:1];
            [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:lot.nombre];
        }
        [enc endEncoding];
        return decor.couleur;
    }
};
} // namespace imagetrip
