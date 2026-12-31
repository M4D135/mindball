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
// Les textures sont réutilisées
// en rotation, avec au plus deux commandes en vol sur la file. Une texture
// peut rester affichée plusieurs images, la rotation ne compte que les écritures.
struct Toile {
    std::array<Texture,3> textures{};
    unsigned tour=0,allocations=0;
    int w=0,h=0;
    float echelle=0;
    Toile()=default;
    Toile(const Toile&)=delete;
    Toile& operator=(const Toile&)=delete;
    Texture ouvrir(id<MTLDevice> gpu,int largeur,int hauteur,float e){
        const auto decision=ferro_toile(w>0 && h>0,w,h,echelle,tour,largeur,hauteur,e,true);
        if(decision.recreer){
            textures={};w=largeur;h=hauteur;echelle=e;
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
