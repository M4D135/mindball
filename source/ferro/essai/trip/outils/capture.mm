// capture : les images d'un film de contrôle, écrites sans perte et douze fois plus vite qu'en PNG. La compression en PNG prenait
// les neuf dixièmes du temps d'un tournage. filmer.sh la glisse devant l'application (DYLD_INSERT_LIBRARIES), qui ne change en rien ;
// mesurer.mm relit ces images, points pour points. Elles gardent leur nom en .png et sont effacées sitôt mesurées ; pour garder un
// film qu'on puisse ouvrir (GARDER=1), filmer.sh se passe d'elle.
// Une image : « RICOFILM », largeur et hauteur (32 bits), puis rouge, vert, bleu de chaque point, moins le point du dessus, en LZ4.
// Construire : xcrun clang++ -std=c++20 -O2 -fobjc-arc -dynamiclib capture.mm -framework Foundation -framework CoreGraphics -framework ImageIO -lcompression -o capture.dylib
#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <ImageIO/ImageIO.h>
#include <compression.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#define REMPLACER(neuf, vrai) \
    __attribute__((used, section("__DATA,__interpose"))) static struct { const void* a; const void* b; } echange_##vrai = {(const void*)neuf, (const void*)vrai};

static thread_local std::string chemin;
static thread_local CGImageRef image;

// Essais longs à 1024 x 662. Mêmes moyennes linéaires que lireFilm dans
// eclairs.hpp, avant de faire les regroupements en 16 et en 32. À cette
// définition les bords des cases tombent sur des coordonnées entières.
// Chaque fichier contient les trois valeurs float de chaque case de 8.
static bool cases(const uint8_t* bgra,size_t pas){
    constexpr size_t w=1024,h=662,cote=8;
    static const auto tab=[]{
        std::array<float,256> t;
        for(int i=0;i<256;++i){
            const double c=i/255.;
            t[i]=float(c<=.04045?c/12.92:std::pow((c+.055)/1.055,2.4));
        }
        return t;
    }();
    static thread_local std::array<float,(w/cote)*((h+cote-1)/cote)*3> valeurs;
    float* sortie=valeurs.data();
    for(size_t y=0;y<h;y+=cote)for(size_t x=0;x<w;x+=cote){
        const size_t dy=std::min(cote,h-y);
        double r=0,v=0,b=0;
        for(size_t j=0;j<dy;++j){
            const uint8_t* p=bgra+(y+j)*pas+x*4;
            for(size_t k=0;k<cote;++k,p+=4){
                r+=tab[p[2]];v+=tab[p[1]];b+=tab[p[0]];
            }
        }
        for(double s:{r,v,b})*sortie++=float(s/double(cote*dy));
    }
    if(!chemin.ends_with(".png"))return false;
    const auto nom=chemin.substr(0,chemin.size()-4)+".cases";
    FILE* f=std::fopen(nom.c_str(),"wb");
    if(!f)return false;
    const bool ok=std::fwrite("MB8x662\0",1,8,f)==8&&
                  std::fwrite(valeurs.data(),sizeof(float),valeurs.size(),f)==valeurs.size();
    return std::fclose(f)==0&&ok;
}

static CGImageDestinationRef ouvrir(CFURLRef url, CFStringRef type, size_t n, CFDictionaryRef options) {
    chemin = ((__bridge NSURL*)url).path.UTF8String ?: "";
    auto rien = CFDataCreateMutable(nullptr, 0);
    auto d = CGImageDestinationCreateWithData(rien, type, n, options); // en mémoire : rien ne s'écrit deux fois
    CFRelease(rien);
    return d;
}
static void ajouter(CGImageDestinationRef, CGImageRef im, CFDictionaryRef) {
    CGImageRelease(image);
    image = CGImageRetain(im);
}
static bool finir(CGImageDestinationRef) {
    const size_t w = image ? CGImageGetWidth(image) : 0, h = image ? CGImageGetHeight(image) : 0, pas = image ? CGImageGetBytesPerRow(image) : 0;
    const bool connue = image && CGImageGetBitsPerPixel(image) == 32 && CGImageGetBitsPerComponent(image) == 8 &&
        CGImageGetBitmapInfo(image) == (uint32_t(kCGBitmapByteOrder32Little) | uint32_t(kCGImageAlphaNoneSkipFirst));
    auto octets = connue ? CGDataProviderCopyData(CGImageGetDataProvider(image)) : nullptr;
    CGImageRelease(image); image = nullptr;
    if (!octets || size_t(CFDataGetLength(octets)) < pas * (h - 1) + w * 4) { if (octets) CFRelease(octets); return false; }
    if(std::getenv("TRIP_FILM_CASES")){
        const bool ok=w==1024&&h==662&&cases(CFDataGetBytePtr(octets),pas);
        CFRelease(octets);
        return ok;
    }
    static thread_local std::vector<uint8_t> brut, serre;
    brut.resize(w * h * 3); serre.resize(16 + w * h * 3 + w * h / 16 + 4096);
    const uint8_t* p = CFDataGetBytePtr(octets); uint8_t* q = brut.data();
    for (size_t y = 0; y < h; ++y) {
        const uint8_t *l = p + y * pas, *haut = l - pas;
        if (y) for (size_t x = 0; x < w; ++x, q += 3) { q[0] = uint8_t(l[x * 4 + 2] - haut[x * 4 + 2]); q[1] = uint8_t(l[x * 4 + 1] - haut[x * 4 + 1]); q[2] = uint8_t(l[x * 4] - haut[x * 4]); }
        else for (size_t x = 0; x < w; ++x, q += 3) { q[0] = l[x * 4 + 2]; q[1] = l[x * 4 + 1]; q[2] = l[x * 4]; }
    }
    CFRelease(octets);
    const uint32_t taille[2] = {uint32_t(w), uint32_t(h)};
    std::memcpy(serre.data(), "RICOFILM", 8); std::memcpy(serre.data() + 8, taille, 8);
    const size_t n = compression_encode_buffer(serre.data() + 16, serre.size() - 16, brut.data(), brut.size(), nullptr, COMPRESSION_LZ4);
    FILE* f = n ? std::fopen(chemin.c_str(), "wb") : nullptr;
    if (!f) return false;
    const bool ecrit = std::fwrite(serre.data(), 1, n + 16, f) == n + 16;
    return (std::fclose(f) == 0) && ecrit;
}
REMPLACER(ouvrir, CGImageDestinationCreateWithURL)
REMPLACER(ajouter, CGImageDestinationAddImage)
REMPLACER(finir, CGImageDestinationFinalize)
