#pragma once
// BITUME macOS 0.2.14 · Tableau.hpp, extrait sans les instruments de course.
#import <Metal/Metal.h>
#import <CoreGraphics/CoreGraphics.h>
#include <array>
#include "../FormatFenetre.hpp"
#include <cstring>
#include <stdexcept>
namespace bitume {
using Texture=id<MTLTexture>;
constexpr MTLPixelFormat format=MTLPixelFormatBGRA8Unorm;
inline void verifier(bool ok,const std::string& message){ if(!ok) throw std::runtime_error(message); }
// Une toile CPU par instrument en mouvement. Les textures sont réutilisées
// en rotation, avec au plus deux commandes en vol sur la file. Une texture
// peut rester affichée plusieurs images, la rotation ne compte que les écritures.
struct Toile {
    std::array<Texture,3> textures{};
    CGContextRef ctx=nullptr;
    unsigned tour=0,allocations=0;
    int w=0,h=0;
    float echelle=0;
    Toile()=default;
    Toile(const Toile&)=delete;
    Toile& operator=(const Toile&)=delete;
    ~Toile(){if(ctx)CGContextRelease(ctx);}
    Texture ouvrir(id<MTLDevice> gpu,int largeur,int hauteur,float e,bool remplaceTout=false){
        const auto decision=ferro_toile(ctx!=nullptr,w,h,echelle,tour,largeur,hauteur,e,remplaceTout);
        if(decision.recreer){
            textures={};w=largeur;h=hauteur;echelle=e;
            if(ctx)CGContextRelease(ctx);
            auto s=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
            ctx=CGBitmapContextCreate(nullptr,w,h,8,w*4,s,uint32_t(kCGBitmapByteOrder32Little)|kCGImageAlphaPremultipliedFirst);
            CGColorSpaceRelease(s);
            verifier(ctx,"Initialisation du tableau impossible");
            CGContextTranslateCTM(ctx,0,h);CGContextScaleCTM(ctx,e,-e);
            CGContextSetLineJoin(ctx,kCGLineJoinRound);CGContextSetLineCap(ctx,kCGLineCapRound);
        }else if(decision.effacer){
            // Nettoyer aussi les fractions de pixel aux dimensions non entières.
            std::memset(CGBitmapContextGetData(ctx),0,size_t(w)*h*4);
        }
        tour=decision.tour;
        auto& t=textures[decision.indice];
        if(!t){
            auto d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format width:w height:h mipmapped:NO];
            d.usage=MTLTextureUsageShaderRead;d.storageMode=MTLStorageModeShared;
            t=[gpu newTextureWithDescriptor:d];++allocations;
            verifier(t!=nil,"Texture du tableau indisponible");
        }
        return t;
    }
};
}
