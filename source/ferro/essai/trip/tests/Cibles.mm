// Contrôle hors écran des cibles Metal. Sans argument, carte disponible.
// Un argument simule une carte sans stockage en tuile, deux un refus partiel.
// Colonnes largeur, hauteur, échantillons, marches, octets des tas,
// nombre de textures temporaires et octets alloués à ces textures.
#import <Foundation/Foundation.h>
#include <cassert>
#include <cstdio>
#include <utility>
#include "../Solidite.hpp"
using C=imagetrip::Cibles;
// Reproduire sur la même carte un refus complet ou partiel de la mémoire
// de tuile. Toutes les vraies allocations et commandes restent sur le GPU.
@interface Repli : NSObject
@property(nonatomic, strong) id<MTLDevice> puce;
@property(nonatomic) int mode;
@property(nonatomic) int essais;
@end
@implementation Repli
-(id)forwardingTargetForSelector:(SEL)sel { return self.puce; }
-(BOOL)supportsFamily:(MTLGPUFamily)famille {
    return self.mode!=1 && [self.puce supportsFamily:famille];
}
-(id<MTLTexture>)newTextureWithDescriptor:(MTLTextureDescriptor*)d {
    if(d.storageMode==MTLStorageModeMemoryless && self.mode==2 && ++_essais==2)return nil;
    return [self.puce newTextureWithDescriptor:d];
}
@end
int main(int argc, char**) {
    @autoreleasepool {
        auto appareil=MTLCreateSystemDefaultDevice();
        auto repli=[Repli new];
        repli.puce=appareil;
        repli.mode=argc-1;
        id<MTLDevice> gpu=argc==1?appareil:(id<MTLDevice>)repli;
        if(!appareil)return 2;
        auto file=[gpu newCommandQueue];
        for(auto taille:{souplesse::Taille{1280,720},{1600,1000},{1920,1080},{2560,1440},{720,1280},{1279,719}}){
            for(NSUInteger ech:{1u,4u})@autoreleasepool {
                if(![gpu supportsTextureSampleCount:ech])continue;
                repli.essais=0;
                C c{};
                assert(c.preparer(gpu,taille,ech));
                const auto n=c.jeux.size();
                assert(n>0&&n==c.marches.size());
                unsigned long tas=0,temporaires=0,tailleTemporaire=0;
                for(int i=0;i<C::Nombre;++i)if(c.tas[i])tas+=c.tas[i].size;
                for(size_t k=0;k<n;++k){
                    auto& jeu=c.jeux[k];
                    const auto m=c.marches[k];
                    for(int i=0;i<C::Nombre;++i){
                        auto t=jeu.t[i];
                        if(ech==1&&(i==C::Multi||i==C::MultiZ)){ assert(!t);continue; }
                        const auto d=C::description(i,m.largeur,m.hauteur,ech);
                        assert(t&&t.width==d.width&&t.height==d.height&&t.pixelFormat==d.pixelFormat);
                        assert(t.usage==d.usage&&t.sampleCount==d.sampleCount&&t.mipmapLevelCount==d.mipmapLevelCount);
                        if(t.storageMode==MTLStorageModeMemoryless){
                            assert(!c.tas[i]&&(i==C::Multi||i==C::MultiZ||i==C::RefletZ));
                            ++temporaires;
                            tailleTemporaire+=t.allocatedSize;
                        }else assert(c.tas[i]&&t.storageMode==MTLStorageModePrivate);
                    }
                    assert(jeu.t[C::Halo].width==m.largeur/4 && jeu.t[C::Halo].height==m.hauteur/4);
                    auto cmd=[file commandBuffer];
                    auto p=[MTLRenderPassDescriptor renderPassDescriptor];
                    auto a=p.colorAttachments[0];
                    a.texture=jeu.t[ech==1?C::Scene:C::Multi];
                    a.loadAction=MTLLoadActionClear;
                    a.clearColor=MTLClearColorMake(.25,.5,.75,1.);
                    auto z=p.depthAttachment;
                    z.texture=jeu.t[ech==1?C::SceneZ:C::MultiZ];
                    z.loadAction=MTLLoadActionClear;z.clearDepth=.625;
                    if(ech>1){
                        a.resolveTexture=jeu.t[C::Scene];
                        z.resolveTexture=jeu.t[C::SceneZ];
                        a.storeAction=z.storeAction=MTLStoreActionMultisampleResolve;
                    }else a.storeAction=z.storeAction=MTLStoreActionStore;
                    [[cmd renderCommandEncoderWithDescriptor:p] endEncoding];
                    auto miroir=[MTLRenderPassDescriptor renderPassDescriptor];
                    miroir.depthAttachment.texture=jeu.t[C::RefletZ];
                    miroir.depthAttachment.loadAction=MTLLoadActionClear;
                    miroir.depthAttachment.storeAction=MTLStoreActionDontCare;
                    [[cmd renderCommandEncoderWithDescriptor:miroir] endEncoding];
                    auto sortie=[gpu newBufferWithLength:512 options:MTLResourceStorageModeShared];
                    auto b=[cmd blitCommandEncoder];
                    for(auto i:{C::Scene,C::SceneZ}){
                        [b copyFromTexture:jeu.t[i] sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0,0,0)
                            sourceSize:MTLSizeMake(1,1,1) toBuffer:sortie destinationOffset:i==C::Scene?0:256
                            destinationBytesPerRow:256 destinationBytesPerImage:256];
                    }
                    [b endEncoding];[cmd commit];[cmd waitUntilCompleted];
                    assert(cmd.status==MTLCommandBufferStatusCompleted);
                    const auto rgba=static_cast<const unsigned short*>(sortie.contents);
                    assert(rgba[0]==0x3400&&rgba[1]==0x3800&&rgba[2]==0x3a00&&rgba[3]==0x3c00);
                    assert(*reinterpret_cast<const float*>(rgba+128)==.625f);
                }
                if(repli.mode==1)assert(temporaires==0);
                if(repli.mode==2&&repli.essais>=2){
                    const int cible=ech==1?C::RefletZ:n==1?C::MultiZ:C::Multi;
                    assert(c.tas[cible]);
                    for(auto& jeu:c.jeux)assert(jeu.t[cible].storageMode==MTLStorageModePrivate);
                }
                for(auto i:{C::Multi,C::MultiZ,C::RefletZ}){
                    if(i!=C::RefletZ&&ech==1)continue;
                    repli.essais=1;
                    auto d=C::description(i,taille.largeur,taille.hauteur,ech);
                    auto cible=C::individuelle(gpu,d);
                    assert(cible&&d.storageMode==MTLStorageModePrivate);
                    if(repli.mode)assert(cible.storageMode==MTLStorageModePrivate);
                }
                auto t=c.jeux[0].t[C::Scene];
                assert(c.preparer(gpu,taille,ech)&&c.jeux[0].t[C::Scene]==t);
                printf("%lu,%lu,%lu,%zu,%lu,%lu,%lu\n",taille.largeur,taille.hauteur,ech,n,tas,temporaires,tailleTemporaire);
                fflush(stdout);
            }
        }
    }
}
