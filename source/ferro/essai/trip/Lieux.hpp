// Programmes d'image par lieu. Douze lieux dans un seul nuanceur, c'est trop pour une carte graphique : elle réserve de la place
// pour tout ce qui y est écrit, même ce qui ne sert pas. Ici, chaque lieu a ses programmes, où le compilateur n'a gardé que lui
// (constantes 23 à 26 de Trip.metal). Ils sont préparés d'un autre fil, un trip à l'avance : on sait toujours où mènera le
// prochain objet de chaque sorte. macOS garde le résultat ; seul le tout premier lancement les attend vraiment.
//   TRIP_LIEUX=1 : écrit quand chaque lieu est prêt.
#pragma once
#include <array>
#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

namespace imagetrip {
struct ProgrammesLieu {
    id<MTLRenderPipelineState> rendu, transparent, renduReflet, refletTransparent, solideFondu, solideFonduReflet;
    id<MTLRenderPipelineState> renduMatiere[4], refletMatiere[4];
    id<MTLRenderPipelineState> quitte; // le ciel de ce lieu, dessiné par-dessus le trip suivant qui se pose
};
class Lieux {
public:
    // Les surfaces : sans trip, quatre Prisme, quatre Dub, le bad trip. Puis les passes du voile, communes, et ce qui rôde dans chaque bad trip.
    // Enfin les cinq endroits où il est vraiment : quand il part (Scene0), et au petit matin quand la nuit est gagnée (Matin0).
    enum Cle { Aucun, Prisme0, Dub0 = Prisme0 + 4, Enfer = Dub0 + 4, Voile, Chair0, Scene0 = Chair0 + 3, Matin0 = Scene0 + trip::kScenes, Nombre = Matin0 + trip::kScenes };
    static int cle(trip::Genre g, int variante) {
        switch (g) {
            case trip::Genre::Prisme: return Prisme0 + std::clamp(variante, 0, 3);
            case trip::Genre::Dub: return Dub0 + std::clamp(variante, 0, 3);
            case trip::Genre::Enfer: return Enfer;
            default: return Aucun;
        }
    }
    bool ouvert() const { return jeu != nil; }
    void ouvrir(id<MTLDevice> g, id<MTLLibrary> lib, NSUInteger e, bool v) {
        if (jeu == lib) return;
        file = [NSOperationQueue new]; file.maxConcurrentOperationCount = std::max<NSInteger>(3, NSProcessInfo.processInfo.activeProcessorCount - 3);
        gpu = g; jeu = lib; echantillons = e; variantes = v; debut = CACurrentMediaTime();
        amorce = nil; amorceSuspendue = false;
        for (int k = 0; k < Nombre; ++k) { etats[k] = 0; groupes[k] = dispatch_group_create(); }
    }
    // Une vraie partie : elle ne propose que des lieux prêts à être montrés. Les essais, eux, attendent.
    void jouer() { vivante = true; annoncer(); }
    void demander(int k, bool presse = false) {
        int rien = 0;
        if (!etats[k].compare_exchange_strong(rien, 1)) return;
        for (auto& tache : taches(k)) {
            dispatch_group_enter(groupes[k]);
            auto groupe = groupes[k]; auto faire = tache;
            auto op = [NSBlockOperation blockOperationWithBlock:^{
                @autoreleasepool { try { faire(); } catch (const std::exception& e) { std::lock_guard<std::mutex> v(verrou); faute = e.what(); } }
                dispatch_group_leave(groupe);
            }];
            op.queuePriority = presse ? NSOperationQueuePriorityVeryHigh : NSOperationQueuePriorityNormal;
            op.qualityOfService = presse ? NSQualityOfServiceUserInitiated : NSQualityOfServiceUtility;
            [file addOperation:op];
        }
        dispatch_group_notify(groupes[k], dispatch_get_global_queue(QOS_CLASS_UTILITY, 0), ^{
            etats[k] = 2; annoncer();
            if (std::getenv("TRIP_LIEUX")) fprintf(stderr, "lieu %d prêt à %.1f s\n", k, CACurrentMediaTime() - debut);
        });
    }
    void attendre(int k) {
        demander(k, true);
        dispatch_group_wait(groupes[k], DISPATCH_TIME_FOREVER);
        std::lock_guard<std::mutex> v(verrou);
        if (!faute.empty()) throw std::runtime_error(faute);
    }
    // Les trois prochains lieux, un par sorte d'objet. Dans une vraie partie seulement : les essais demandent ce qu'ils montrent.
    void preparer(const trip::Etat& e) {
        if (!vivante) return;
        for (auto g : {trip::Genre::Prisme, trip::Genre::Dub, trip::Genre::Enfer}) {
            const int v = trip::lieuVoulu(e, g);
            demander(cle(g, v)); if (g == trip::Genre::Enfer) demander(Chair0 + v);
        }
        if (e.sortie >= 1.f) for (int s = 0; s < trip::kScenes; ++s) demander(Scene0 + s); // la partie suivante peut commencer n'importe où
        if (e.aube > 0 && e.voyages + 3 >= e.aube) demander(Matin0 + e.scene);
    }
    const ProgrammesLieu& surface(const trip::Etat& e) { const int k = cle(e.genre, e.variante); attendre(k); return surfaces[k]; }
    // Le lieu qu'on quitte pendant qu'on se pose dans le suivant ; rien si c'est la nuit d'un bad trip.
    const ProgrammesLieu* quitte(const trip::Etat& e, bool confort) {
        if (e.avant == trip::Genre::Aucun || (e.avant == trip::Genre::Enfer && !confort)) return nullptr;
        const int k = cle(e.avant, e.varianteAvant); attendre(k); return &surfaces[k];
    }
    // Ce qui rôde : le bad trip où l'on est, ou celui qu'on quitte.
    id<MTLRenderPipelineState> presences(const trip::Etat& e, int sorte) {
        if (const int s = scene(e, false); s >= 0) { attendre(s); return scenes[s - Scene0][0]; }
        attendre(Voile);
        if (!sorte) return seulAstral;
        const int v = std::clamp(e.genre == trip::Genre::Enfer ? e.variante : e.avant == trip::Genre::Enfer ? e.varianteAvant : 0, 0, 2);
        attendre(Chair0 + v); return chairs[v][sorte];
    }
    id<MTLRenderPipelineState> voile(const trip::Etat& e, bool confort) {
        if (const int s = scene(e, confort); s >= 0) { attendre(s); return scenes[s - Scene0][1]; }
        attendre(Voile); return image;
    }

    // Chez lui : ce qui est le même pour tous les pixels, calculé une fois par image avant les deux passes. Rien ailleurs.
    struct Fige { id<MTLBuffer> commun; id<MTLTexture> lieu, lui; };
    Fige figer(id<MTLCommandBuffer> cmd, const trip::Etat& e, bool confort, const void* camera, size_t c, const void* tampon, size_t t) {
        const int s = scene(e, confort); if (s < 0) return {};
        attendre(s);
        if (!fige.commun) {
            fige.commun = [gpu newBufferWithLength:8192 options:MTLResourceStorageModePrivate]; // OvFige, Ouverture.metal
            auto d = [MTLTextureDescriptor new]; d.textureType = MTLTextureType3D; d.pixelFormat = MTLPixelFormatR16Float; d.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite; d.storageMode = MTLStorageModePrivate;
            d.width = 160; d.height = 96; d.depth = 160; fige.lieu = [gpu newTextureWithDescriptor:d]; d.width = d.height = 64; d.depth = 60; fige.lui = [gpu newTextureWithDescriptor:d];
        }
        auto p = [cmd computeCommandEncoder]; [p setComputePipelineState:figes[s - Scene0][0]]; [p setBuffer:fige.commun offset:0 atIndex:0];
        [p setBytes:camera length:c atIndex:1]; [p setBytes:tampon length:t atIndex:2];
        [p dispatchThreads:MTLSizeMake(1, 1, 1) threadsPerThreadgroup:MTLSizeMake(1, 1, 1)];
        // Le lieu ne bouge pas : une fois suffit. Sauf dans la forêt, où les champignons poussent : un huitième par image.
        const bool neuf = cubePour != s; const unsigned tranche = 20, z = neuf ? 0 : tranche * (cubeTour++ % 8);
        if (neuf || e.scene == 1) {
            cubePour = s; [p setComputePipelineState:figes[s - Scene0][1]]; [p setBytes:&z length:sizeof z atIndex:1]; [p setTexture:fige.lieu atIndex:0];
            [p dispatchThreads:MTLSizeMake(160, 96, neuf ? 160 : tranche) threadsPerThreadgroup:MTLSizeMake(4, 4, 4)];
        }
        [p setComputePipelineState:figes[s - Scene0][2]]; [p setTexture:fige.lui atIndex:0]; [p dispatchThreads:MTLSizeMake(64, 64, 60) threadsPerThreadgroup:MTLSizeMake(4, 4, 4)];
        [p endEncoding];
        return fige;
    }

private:
    static int scene(const trip::Etat& e, bool confort) { return ouverture(e, confort || calme()) ? Scene0 + e.scene : matin(e) ? Matin0 + e.scene : -1; }
    static bool& calmeEcrit() { static bool c = false; return c; }
public:
    static bool calme() { return calmeEcrit(); }
    static void calme(bool c) { calmeEcrit() = c; } // le Confort du moment : presences() n'en dit rien
private:
    // Sur une carte virtualisée, le premier dessin peut encore coûter plusieurs
    // secondes après la création du pipeline. Les programmes du Récif réunis
    // dans la même commande dépassaient parfois le délai du pilote. Les faire
    // travailler séparément, sur la file de préparation du lieu. Aucune image
    // du jeu, commande d'écran, horloge ou texture d'historique n'est utilisée.
    void amorcerRecif(id<MTLRenderPipelineState> programme, NSUInteger ech, int matiere, bool melange, bool quitte) {
        std::lock_guard<std::mutex> garde(verrouAmorce);
        if (amorceSuspendue) return;
        try {
            dessinerAmorce(programme, ech, matiere, melange, quitte);
        } catch (const std::exception& e) {
            // Le programme est prêt. Laisser le pilote l'initialiser au premier
            // vrai dessin si la file ou la petite cible privée est indisponible.
            amorceSuspendue = true;
            fprintf(stderr, "Récif Metal : amorce interrompue (%s)\n", e.what());
        }
    }
    void dessinerAmorce(id<MTLRenderPipelineState> programme, NSUInteger ech, int matiere, bool melange, bool quitte) {
        if (!amorce) amorce = [gpu newCommandQueue];
        auto cmd = [amorce commandBuffer];
        auto passe = [MTLRenderPassDescriptor renderPassDescriptor];
        auto cible = [&](MTLRenderPassAttachmentDescriptor* a, MTLPixelFormat format) {
            auto d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format width:8 height:8 mipmapped:NO];
            if (ech > 1) d.textureType = MTLTextureType2DMultisample;
            d.sampleCount = ech; d.storageMode = MTLStorageModePrivate; d.usage = MTLTextureUsageRenderTarget;
            a.texture = [gpu newTextureWithDescriptor:d];
            a.loadAction = MTLLoadActionClear; a.storeAction = MTLStoreActionStore;
        };
        cible(passe.colorAttachments[0], MTLPixelFormatRGBA16Float);
        cible(passe.depthAttachment, MTLPixelFormatDepth32Float);
        auto d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm width:1 height:1 mipmapped:NO];
        d.storageMode = MTLStorageModeShared; d.usage = MTLTextureUsageShaderRead;
        auto neutre = [gpu newTextureWithDescriptor:d];
        if (!cmd || !passe.colorAttachments[0].texture || !passe.depthAttachment.texture || !neutre)
            throw std::runtime_error("Metal : surfaces de préparation du Récif indisponibles");
        const unsigned pixel = 0xff808080;
        [neutre replaceRegion:MTLRegionMake2D(0,0,1,1) mipmapLevel:0 withBytes:&pixel bytesPerRow:4];
        // Un triangle dans le champ de la caméra. Les deux étapes de tunnel
        // et surface reçoivent les mêmes formats de tampon que pendant le jeu.
        const Sommet triangle[] = {{{-1,-1,0,0},{0,0,-1,0}},{{3,-1,0,1},{0,0,-1,0}},{{-1,3,0,0},{0,0,-1,1}}};
        const scene::Pose p{{0,0,256,scene::Paroi},{260,260,32,0},{},{1,1,1,1}};
        const scene::Camera c{{8,8,260,0},{462,260,0,0}};
        trip::Etat e{}; e.genre = trip::Genre::Prisme; e.variante = 1; e.phase = trip::Phase::Montee;
        e.sortie = 1.f; e.base = e.niveau = 3.35f;
        const float vide[4]{};
        const auto t = tampon(e, {}, false, vide, vide, .25f, true);
        const scene::ContactsSol zeros{};
        static_assert(sizeof(zeros) >= sizeof(scene::Reflet));
        auto enc = [cmd renderCommandEncoderWithDescriptor:passe];
        if (!enc) throw std::runtime_error("Metal : préparation du Récif indisponible");
        [enc setRenderPipelineState:programme];
        [enc setVertexBytes:triangle length:sizeof triangle atIndex:0];
        [enc setVertexBytes:&p length:sizeof p atIndex:1]; [enc setFragmentBytes:&p length:sizeof p atIndex:1];
        [enc setVertexBytes:&c length:sizeof c atIndex:2]; [enc setFragmentBytes:&c length:sizeof c atIndex:2];
        for (int i : {3,4,5,8,9}) [enc setVertexBytes:&zeros length:sizeof zeros atIndex:i];
        for (int i = 3; i <= 9; ++i) [enc setFragmentBytes:&zeros length:sizeof zeros atIndex:i];
        [enc setVertexBytes:&t length:sizeof t atIndex:10]; [enc setFragmentBytes:&t length:sizeof t atIndex:10];
        for (int i = 0; i <= 6; ++i) [enc setFragmentTexture:neutre atIndex:i];
        [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
        [enc endEncoding]; [cmd commit]; [cmd waitUntilCompleted];
        if (std::getenv("TRIP_LIEUX"))
            fprintf(stderr, "Récif Metal : matière %d, %lu×, fondu %d, sortie %d, %.1f ms\n",
                    matiere, (unsigned long)ech, int(melange), int(quitte), 1000.*(cmd.GPUEndTime-cmd.GPUStartTime));
        if (cmd.status != MTLCommandBufferStatusCompleted)
            throw std::runtime_error(cmd.error.localizedDescription.UTF8String ?: "Metal : échec de la préparation du Récif");
    }
    std::vector<std::function<void()>> taches(int k) {
        constexpr auto hdr = MTLPixelFormatRGBA16Float;
        std::vector<std::function<void()>> r;
        const NSUInteger ech = echantillons;
        if (k <= Enfer) {
            auto* p = &surfaces[k];
            const int genre = k == Aucun ? 0 : k < Dub0 ? 1 : k < Enfer ? 2 : 3, varie = k == Aucun || k == Enfer ? 0 : k < Dub0 ? k - Prisme0 : k - Dub0;
            const auto faire = [=, this](bool melange, NSUInteger e, int matiere, bool quitte) {
                auto v = [MTLFunctionConstantValues new];
                [v setConstantValue:&genre type:MTLDataTypeInt atIndex:23]; [v setConstantValue:&varie type:MTLDataTypeInt atIndex:24];
                [v setConstantValue:&quitte type:MTLDataTypeBool atIndex:25];
                auto pipeline = programme(gpu, jeu, @"tunnel", @"surface", melange, hdr, e, true, matiere, v);
                if (k == Prisme0 + 1) amorcerRecif(pipeline, e, matiere, melange, quitte);
                return pipeline;
            };
            // À un seul échantillon, le reflet et l'image demandent le même programme.
            r.push_back([=] { p->rendu = faire(false, ech, -1, false); });
            r.push_back([=] { p->transparent = faire(true, ech, -1, false); });
            r.push_back([=] { p->renduReflet = faire(false, 1, -1, false); });
            r.push_back([=] { p->refletTransparent = faire(true, 1, -1, false); });
            for (int m = variantes ? 0 : 3; m < 4; ++m) {
                r.push_back([=] { p->renduMatiere[m] = faire(false, ech, m, false); });
                r.push_back([=] { p->refletMatiere[m] = faire(false, 1, m, false); });
            }
            r.push_back([=] { p->solideFondu = faire(true, ech, 3, false); });
            r.push_back([=] { p->solideFonduReflet = faire(true, 1, 3, false); });
            if (k != Aucun) r.push_back([=] { p->quitte = faire(true, ech, -1, true); });
        } else if (k == Voile) {
            r.push_back([this] { seulAstral = passe(@"voilePresences", true, 0, 0); });
            r.push_back([this] { image = passe(@"voileImage", false, 0, 0); });
        } else if (k < Scene0) for (int i = 1; i < 6; ++i) r.push_back([=, this] { chairs[k - Chair0][i] = passe(@"voilePresences", true, i, k - Chair0); });
        else for (int i = 0; i < 2; ++i) r.push_back([=, this] { scenes[k - Scene0][i] = passe(i ? @"ouvertureImage" : @"ouvertureLoin", !i, 0, 0, k < Matin0 ? k - Scene0 : k - Matin0, k >= Matin0); });
        if (k >= Scene0) for (int i = 0; i < 3; ++i) r.push_back([=, this] {
            NSString* noms[] = {@"ouvertureFige", @"ouvertureCubeLieu", @"ouvertureCubeLui"};
            figes[k - Scene0][i] = calcul(noms[i], k < Matin0 ? k - Scene0 : k - Matin0, k >= Matin0);
        });
        return r;
    }
    // Les deux passes de Voile.metal : présences à demi-définition (couleur et distance), puis l'image.
    id<MTLRenderPipelineState> passe(NSString* nom, bool deux, int sorte, int enfer, int scene = -1, bool aube = false) {
        auto d = [MTLRenderPipelineDescriptor new];
        auto v = [MTLFunctionConstantValues new];
        // Ce que chaque sorte laisse de côté : le voyage astral, la chair, le gouffre (ordre de imagetrip::Presences).
        const bool sans[6][3] = {{false, true, true}, {false, false, true}, {true, false, true}, {true, false, false}, {false, true, false}, {false, false, false}};
        for (int i = 0; i < 3; ++i) [v setConstantValue:&sans[sorte][i] type:MTLDataTypeBool atIndex:20 + i];
        if (deux) [v setConstantValue:&enfer type:MTLDataTypeInt atIndex:26];
        if (scene >= 0) { [v setConstantValue:&scene type:MTLDataTypeInt atIndex:27]; [v setConstantValue:&aube type:MTLDataTypeBool atIndex:28]; }
        d.vertexFunction = fonction(jeu, @"voileSommet"); d.fragmentFunction = fonction(jeu, nom, v);
        d.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA16Float;
        if (deux) d.colorAttachments[1].pixelFormat = MTLPixelFormatR32Float;
        NSError* erreur = nil;
        auto p = [gpu newRenderPipelineStateWithDescriptor:d error:&erreur];
        if (!p) throw std::runtime_error(erreur.localizedDescription.UTF8String);
        return p;
    }
    id<MTLComputePipelineState> calcul(NSString* nom, int scene, bool aube) {
        auto v = [MTLFunctionConstantValues new]; [v setConstantValue:&scene type:MTLDataTypeInt atIndex:27]; [v setConstantValue:&aube type:MTLDataTypeBool atIndex:28];
        NSError* erreur = nil; auto p = [gpu newComputePipelineStateWithFunction:fonction(jeu, nom, v) error:&erreur];
        if (!p) throw std::runtime_error(erreur.localizedDescription.UTF8String);
        return p;
    }
    void annoncer() {
        if (!vivante) return;
        unsigned p = 0, d = 0, e = 0;
        for (int v = 0; v < 4; ++v) { if (etats[Prisme0 + v] == 2) p |= 1u << v; if (etats[Dub0 + v] == 2) d |= 1u << v; }
        for (int v = 0; v < 3; ++v) if (etats[Enfer] == 2 && etats[Chair0 + v] == 2) e |= 1u << v;
        unsigned s = 0; for (int v = 0; v < trip::kScenes; ++v) if (etats[Scene0 + v] == 2) s |= 1u << v;
        trip::scenesPretes() = s;
        trip::lieuxPrets()[size_t(trip::Genre::Prisme)] = p; trip::lieuxPrets()[size_t(trip::Genre::Dub)] = d; trip::lieuxPrets()[size_t(trip::Genre::Enfer)] = e;
    }
    id<MTLDevice> gpu = nil; id<MTLLibrary> jeu = nil; NSUInteger echantillons = 1; bool variantes = false; std::atomic<bool> vivante{false};
    double debut = 0;
    NSOperationQueue* file = nil;
    std::mutex verrouAmorce;
    bool amorceSuspendue = false;
    id<MTLCommandQueue> amorce = nil;
    std::array<ProgrammesLieu, Enfer + 1> surfaces{};
    id<MTLRenderPipelineState> seulAstral = nil, image = nil, chairs[3][6]{}, scenes[2 * trip::kScenes][2]{};
    id<MTLComputePipelineState> figes[2 * trip::kScenes][3]{}; Fige fige{}; int cubePour = -1; unsigned cubeTour = 0;
    std::array<std::atomic<int>, Nombre> etats{};
    std::array<dispatch_group_t, Nombre> groupes{};
    std::mutex verrou; std::string faute;
};
inline Lieux& lieux() { static Lieux l; return l; }
}
