// Le dessin des rencontres : un petit nuanceur par rencontre, compilé d'un autre fil dès qu'on sait laquelle vient (Rencontres.metal).
// Sert au jeu et à l'atelier (outils/atelier-rencontre.mm).
#pragma once
#if defined(__APPLE__) && defined(__OBJC__)
#import <Metal/Metal.h>
#endif
#include "rencontres/Toutes.hpp"
#include <atomic>
#include <cstdio>
#include <mutex>
#include <string>

namespace rencontre {
struct alignas(16) CibleVue { float centre[4], taille[4], etat[4], suite[4], plus[4]; };
struct alignas(16) SceneVue { float projection[4], oeil[4], boule[4], vitre[4], jeu[4], cle[4], ciel[4], reglages[4], ondeA[4]{}, ondeB[4]{}; };

using CiblesVue = std::array<CibleVue, kCibles + 1>;
static_assert(sizeof(CibleVue)==80 && sizeof(SceneVue)==160 && offsetof(SceneVue,ondeA)==128);

// Paquet commun au dessin Metal et Direct3D. Les boîtes sont ordonnées de la
// même façon, y compris le décor plein écran d'une salle et le fond du gardien.
inline int preparerCibles(const Rencontre& r, SceneVue& s, float x0, float y0, float z0, CiblesVue& t) {
    if (!r.active()) return 0;
    const float v = venue(r); if (v <= .001f) return 0;
    std::array<int, kCibles> ordre{}; int n = 0;
    for (int i = 0; i < kCibles; ++i) { const auto& c = r.cibles[size_t(i)]; if (c.genre && !c.cachee && c.genre != kCadeau) ordre[size_t(n++)] = i; }
    if (!n) return 0;
    std::sort(ordre.begin(), ordre.begin() + n, [&](int a, int b) { return r.cibles[size_t(a)].z > r.cibles[size_t(b)].z; }); // du fond vers l'œil : les contours doux se fondent
    for (int i = 0; i < n; ++i) {
        const auto& c = r.cibles[size_t(ordre[size_t(i)])]; const float graine = float((ordre[size_t(i)] * 37 + 11) % 97) / 97.f;
        t[size_t(i)] = {{x0 + c.x, y0 + c.y, z0 + c.z + (c.danger || c.renvoyee ? 0.f : (1.f - v) * 2600.f), float(c.genre)}, {c.lx, c.ly, c.lz, c.marge}, {c.a, c.b, c.c, c.d},
            {c.age, c.choc, c.mort < 0 ? -1.f : std::min(1.f, c.mort / std::max(.05f, c.finit)), c.tour * .01745329f}, {float(c.vies) / float(std::max(1, c.toutes)), graine, r.impacts[ordre[size_t(i)]].x, r.impacts[ordre[size_t(i)]].y}};
    }
    if (!r.duel && r.fiche->salle && r.quoi != kButin) { // une salle d'arcade a son décor : une boîte qui couvre tout le couloir (decor, dans son fichier)
        for (int i = n; i > 0; --i) t[size_t(i)] = t[size_t(i - 1)];
        const float la = r.phase == Rencontre::Gagne ? 1.f - detail::lisse((r.depuis - 1.1f) / .9f) : v;
        t[0] = {{x0, y0, z0 + 170.f, 98.f}, {s.reglages[1] - 3.f, s.reglages[2] - 3.f, 770.f, 0}, {std::fmod(z0, 8192.f), float(r.points), float(r.fiche->but), r.p[0]}, {r.temps, 9, -1, 0}, {la, 0, 0, 0}}; ++n;
        // Les deux fronts traversent aussi les vides. Projeter chacun
        // au plan de la face touchée, même pour les rangées en retrait.
        if(r.quoi==10){
            s.ondeA[3]=s.ondeB[3]=.55f;
            if(s.reglages[0]<=.5f) for(int i=0;i<kCibles;++i){
                const auto& c=r.cibles[i];
                if(c.genre!=1 || c.choc>=s.ondeB[3]) continue;
                float* dst=s.ondeB;
                if(c.choc<s.ondeA[3]){
                    std::copy_n(s.ondeA,4,s.ondeB);
                    dst=s.ondeA;
                }
                dst[0]=x0+c.x+r.impacts[i].x;
                dst[1]=y0+c.y+r.impacts[i].y;
                dst[2]=z0+c.z-c.lz+(1.f-v)*2600.f;
                dst[3]=c.choc;
            }
        }
    } else if(r.duel){
        for(int i=n;i>0;--i)t[size_t(i)]=t[size_t(i-1)];
        t[0]={{x0,y0,z0+480.f,100.f},{s.reglages[1],s.reglages[2],1460.f,0},
            {float(r.quoi),r.temps,0,0},{0,9,-1,0},{1,0,0,0}};
        ++n;
    } else if (s.reglages[3] > 0 && r.quoi != kButin) { // un fond sombre derrière le gardien : il se détache comme sur une scène
        for (int i = n; i > 0; --i) t[size_t(i)] = t[size_t(i - 1)];
        t[0] = {{x0, y0, z0 + 940.f, 99.f}, {s.reglages[1], s.reglages[2], 1.f, 0}, {}, {0, 9, -1, 0}, {1, 0, 0, 0}}; ++n;
    }
    s.jeu[0] = float(r.phase); s.jeu[1] = r.vie(); s.jeu[2] = v; s.jeu[3] = float(r.rang);
    return n;
}

#if defined(__APPLE__) && defined(__OBJC__)
class Dessins {
public:
    void ouvrir(id<MTLDevice> g, NSUInteger e, NSString* d) { gpu = g; echantillons = e; dossier = d; } // d : où chercher d'abord (essais), ou nul
    void preparer(int q) {
        if (!gpu || q < 0 || q >= kNombre || !fiche(q)) return;
        int rien = 0; if (!etats[size_t(q)].compare_exchange_strong(rien, 1)) return;
        dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{ @autoreleasepool { compiler(q); } });
    }
    bool pret(int q) const { return q >= 0 && q < kNombre && etats[size_t(q)] == 2; }
    bool refuse(int q) const { return q < 0 || q >= kNombre || etats[size_t(q)] == 3; }
    void compiler(int q) {
        NSString* tete = lire(@"Rencontres"); NSString* sien = lire([NSString stringWithUTF8String:nomFichier(q)]);
        std::string pourquoi; id<MTLRenderPipelineState> p = nil;
        if (!tete || !sien) pourquoi = "dessin absent";
        else {
            NSString* source = [tete stringByReplacingOccurrencesOfString:@"\n// LA RENCONTRE\n" withString:[NSString stringWithFormat:@"\n#line 1 \"%s.metal\"\n%@\n#line 1 \"Rencontres-suite\"\n", nomFichier(q), sien]];
            NSError* erreur = nil; auto lib = [gpu newLibraryWithSource:source options:nil error:&erreur];
            if (!lib) pourquoi = erreur.localizedDescription.UTF8String;
            else {
                auto d = [MTLRenderPipelineDescriptor new];
                d.vertexFunction = [lib newFunctionWithName:@"rcSommet"]; d.fragmentFunction = [lib newFunctionWithName:@"rcPixel"];
                d.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float; d.rasterSampleCount = echantillons;
                auto c = d.colorAttachments[0]; c.pixelFormat = MTLPixelFormatRGBA16Float; c.blendingEnabled = YES;
                c.sourceRGBBlendFactor = c.sourceAlphaBlendFactor = MTLBlendFactorOne; c.destinationRGBBlendFactor = c.destinationAlphaBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
                p = [gpu newRenderPipelineStateWithDescriptor:d error:&erreur]; if (!p) pourquoi = erreur.localizedDescription.UTF8String;
            }
        }
        if (!pourquoi.empty()) fprintf(stderr, "Rencontre %s : %s\n", nomFichier(q), pourquoi.c_str());
        programmes[size_t(q)] = p; etats[size_t(q)] = p ? 2 : 3;
    }
    // enc : la passe de l'image, avec sa profondeur. x0, y0, z0 : le centre du couloir au plan de la vitre, dans le repère de l'image.
    void dessiner(id<MTLRenderCommandEncoder> enc, const Rencontre& r, SceneVue s, float x0, float y0, float z0) const {
        if (!r.active() || !pret(r.quoi)) return;
        CiblesVue t;
        const int n = preparerCibles(r, s, x0, y0, z0, t);
        if (!n) return;
        [enc setRenderPipelineState:programmes[size_t(r.quoi)]];
        [enc setVertexBytes:&s length:sizeof s atIndex:0]; [enc setFragmentBytes:&s length:sizeof s atIndex:0];
        const size_t taille = sizeof(CibleVue) * size_t(n); // au-delà de 4 Ko, setBytes est refusé : par paquets
        constexpr int paquet = 4096 / int(sizeof(CibleVue)); (void)taille;
        for (int i = 0; i < n; i += paquet) {
            const int k = std::min(paquet, n - i);
            [enc setVertexBytes:&t[size_t(i)] length:sizeof(CibleVue) * size_t(k) atIndex:1]; [enc setFragmentBytes:&t[size_t(i)] length:sizeof(CibleVue) * size_t(k) atIndex:1];
            [enc drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:14 instanceCount:NSUInteger(k)];
        }
    }

private:
    NSString* lire(NSString* nom) const {
        for (NSString* chemin in @[dossier ? [dossier stringByAppendingPathComponent:[nom stringByAppendingPathExtension:@"metal"]] : @"", dossier ? [dossier stringByAppendingPathComponent:[NSString stringWithFormat:@"rencontres/%@.metal", nom]] : @"",
                 [[NSBundle mainBundle] pathForResource:nom ofType:@"metal"] ?: @""])
            if (chemin.length && [NSFileManager.defaultManager fileExistsAtPath:chemin]) return [NSString stringWithContentsOfFile:chemin encoding:NSUTF8StringEncoding error:nil];
        return nil;
    }
    id<MTLDevice> gpu = nil; NSUInteger echantillons = 1; NSString* dossier = nil;
    std::array<std::atomic<int>, kNombre> etats{}; // 0 rien, 1 en cours, 2 prêt, 3 refusé
    std::array<id<MTLRenderPipelineState>, kNombre> programmes{};
};
inline Dessins& dessins() { static Dessins d; return d; }
#endif
}
