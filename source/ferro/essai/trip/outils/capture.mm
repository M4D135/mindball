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
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#define REMPLACER(neuf, vrai) \
    __attribute__((used, section("__DATA,__interpose"))) static struct { const void* a; const void* b; } echange_##vrai = {(const void*)neuf, (const void*)vrai};

static thread_local std::string chemin;
static thread_local CGImageRef image;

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
