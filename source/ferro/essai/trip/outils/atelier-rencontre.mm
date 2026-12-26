// L'atelier des rencontres : une main simulée joue la rencontre, et l'on photographie la partie dans un couloir simple.
//   atelier <Nom> <dossier des .metal> <planche.png> [rang] [largeur d'une vue] [s,s,s… | auto]
// LOUPE=3 : trois fois plus près, la caméra dans l'axe de la plus grande cible, pour juger le dessin lui-même.
// auto : l'arrivée, puis des moments répartis, le premier coup, la fin. Dit le temps de la carte graphique par vue, sans l'écran ni le jeu.
#import <Foundation/Foundation.h>
#import <ImageIO/ImageIO.h>
#import <CoreGraphics/CoreGraphics.h>
#include "../RencontresImage.hpp"
#include "../tests/MainSimulee.hpp"
#include <cstring>
#include <vector>
using namespace rencontre;
static NSString* const kDecor = @R"(
#include <metal_stdlib>
using namespace metal;
struct S { float4 projection, oeil, boule, vitre, jeu, cle, ciel, reglages; };
struct V { float4 clip [[position]]; float2 q; };
struct P { half4 c [[color(0)]]; float z [[depth(any)]]; };
vertex V fondSommet(uint n [[vertex_id]]) { V v; v.q = float2((n << 1) & 2, n & 2) * 2.f - 1.f; v.clip = float4(v.q, 1.f, 1.f); return v; }
fragment P fondPixel(V v [[stage_in]], constant S& s [[buffer(0)]]) {
    const float3 r = float3(v.q.x / s.projection.x, -v.q.y / s.projection.y, 1.f), o = s.oeil.xyz; const float2 m = s.reglages.yz;
    const float2 t = (select(-m, m, r.xy > 0.f) - o.xy) / select(r.xy, float2(1e-5f), abs(r.xy) < 1e-5f); const bool cote = t.x < t.y; const float k = min(t.x, t.y); const float3 p = o + r * k;
    const float2 g = abs(fract(float2(cote ? p.y : p.x, p.z) / 130.f) - .5f) * 130.f; const float l = max(65.f - g.x, 65.f - g.y);
    float3 c = s.ciel.rgb * s.ciel.w * (cote ? .20f : p.y > 0.f ? .28f : .12f) * (1.f - .55f * smoothstep(1.2f + .004f * k, .2f, 65.f - max(g.x, g.y))); (void)l;
    c = mix(c, s.ciel.rgb * .55f, 1.f - exp(-max(0.f, k - 700.f) / 1700.f));
    float z = k; // la boule du jeu, puis le cadre de la vitre
    const float3 rn = normalize(r), b = o - s.boule.xyz; const float e = dot(b, rn), d = e * e - dot(b, b) + s.boule.w * s.boule.w;
    if (d > 0.f && s.boule.w > 0.f) { const float q = -e - sqrt(d); const float3 n = normalize(b + rn * q); z = (rn * q).z; c = float3(.86f, .88f, .92f) * (.35f + .8f * saturate(dot(n, normalize(float3(-.46f, -.72f, -.52f))))) + pow(saturate(1.f - abs(n.z)), 3.f) * .4f; }
    const float kv = (s.vitre.z - o.z) / r.z; const float2 q = abs((o + r * kv).xy - s.vitre.xy); const float bord = max(q.x, q.y) - s.vitre.w;
    if (abs(bord) < 3.5f) c = float3(.80f, .95f, 1.f); else if (bord < 0.f) c = c * .92f + .035f;
    P x; x.c = half4(half3(c), 1.h); x.z = abs(bord) < 3.5f ? 0.f : clamp((z - 2.f) * (12000.f / 11998.f) / max(z, 2.f), 0.f, 1.f); return x;
}
)";
int main(int n, char** a) { @autoreleasepool {
    if (n < 4) { fprintf(stderr, "atelier <Nom> <dossier> <planche.png> [rang] [largeur] [instants|auto]\n"); return 2; }
    int q = -1; for (int i = 0; i < kNombre; ++i) if (!strcmp(nomFichier(i), a[1])) q = i;
    if (q < 0 || !fiche(q)) { fprintf(stderr, "Rencontre inconnue ou fiche absente : %s\n", a[1]); return 2; }
    const int rang = n > 4 ? atoi(a[4]) : 0, L = n > 5 ? atoi(a[5]) : 640, H = L * 9 / 16; const char* quand = n > 6 ? a[6] : "auto";
    auto gpu = MTLCreateSystemDefaultDevice(); auto file = [gpu newCommandQueue];
    auto& des = dessins(); des.ouvrir(gpu, 4, [NSString stringWithUTF8String:a[2]]); des.compiler(q); if (!des.pret(q)) return 3;
    NSError* er = nil; auto lib = [gpu newLibraryWithSource:kDecor options:nil error:&er]; if (!lib) { fprintf(stderr, "%s\n", er.localizedDescription.UTF8String); return 3; }
    auto d = [MTLRenderPipelineDescriptor new]; d.vertexFunction = [lib newFunctionWithName:@"fondSommet"]; d.fragmentFunction = [lib newFunctionWithName:@"fondPixel"]; d.rasterSampleCount = 4;
    d.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float; d.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA16Float; auto fond = [gpu newRenderPipelineStateWithDescriptor:d error:&er];
    auto dp = [MTLDepthStencilDescriptor new]; dp.depthCompareFunction = MTLCompareFunctionLessEqual; dp.depthWriteEnabled = YES; auto prof = [gpu newDepthStencilStateWithDescriptor:dp];
    const auto texture = [&](MTLPixelFormat f, int e, bool lue, int l = 0, int h = 0) { auto t = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:f width:NSUInteger(l ? l : L) height:NSUInteger(h ? h : H) mipmapped:NO]; t.sampleCount = NSUInteger(e); t.textureType = e > 1 ? MTLTextureType2DMultisample : MTLTextureType2D; t.usage = MTLTextureUsageRenderTarget; t.storageMode = lue ? MTLStorageModeShared : MTLStorageModePrivate; return [gpu newTextureWithDescriptor:t]; };
    auto image = texture(MTLPixelFormatRGBA16Float, 4, false), finie = texture(MTLPixelFormatRGBA16Float, 1, true), zed = texture(MTLPixelFormatDepth32Float, 4, false);
    auto grande = texture(MTLPixelFormatRGBA16Float, 4, false, 1280, 720), grandeZ = texture(MTLPixelFormatDepth32Float, 4, false, 1280, 720); // pour le temps : la taille du budget
    const float loupe = getenv("LOUPE") ? std::max(1.f, float(atof(getenv("LOUPE")))) : 1.f;
    // Une première partie pour savoir quand il se passe quelque chose, une seconde pour les photos.
    std::vector<float> instants; float premier = -1, mort = -1, fin = 0, lance = -1;
    jouer(q, rang, 1.f, 3, [&](const Rencontre& r, const Boule&, const Vitre&) { fin = r.temps; for (const auto& e : r.dits) { if (e.sorte == Dit::Touche && premier < 0) premier = r.temps; if (e.sorte == Dit::Lance && lance < 0 && r.temps > kArrivee) lance = r.temps; if ((e.sorte == Dit::Gagne || e.sorte == Dit::Perdu) && mort < 0) mort = r.temps; } });
    if (!strcmp(quand, "auto")) { if (premier < 0) premier = 3; if (mort < 0) mort = fin; if (lance < 0) lance = .3f * mort; instants = {.75f * kArrivee, premier - .25f, premier + .07f, lance + .5f, .42f * mort, .58f * mort, .74f * mort, .90f * mort, mort + .55f}; }
    else for (const char* s = quand; s; s = strchr(s, ',') ? strchr(s, ',') + 1 : nullptr) instants.push_back(float(atof(s)));
    std::vector<float> tries = instants; std::sort(tries.begin(), tries.end()); instants = tries;
    const int col = instants.size() > 4 ? 3 : 2, lig = (int(instants.size()) + col - 1) / col; std::vector<unsigned char> planche(size_t(L * col * H * lig * 4), 0); size_t suivant = 0; double somme = 0, pire = 0;
    const Monde m; constexpr float oeilZ = 511.f, f = 511.f / 260.f;
    jouer(q, rang, 1.f, 3, [&](const Rencontre& r, const Boule& b, const Vitre& v) {
        if (suivant >= instants.size() || r.temps < instants[suivant]) return;
        const Cible* vue = nullptr; for (const auto& c : r.cibles) if (c.genre && !c.decor && (!vue || c.lx * c.ly > vue->lx * vue->ly)) vue = &c;
        const float ox = loupe > 1.f && vue ? vue->x : 0.f, oy = loupe > 1.f && vue ? vue->y : 0.f, g = f * loupe;
        const auto scene = [&](int l, int h) { return SceneVue{{g * float(h) / float(l), g, 2.f / (float(h) * g), 20.f + r.temps}, {ox, oy, -oeilZ, 0}, {b.x, b.y, b.z, b.la ? m.rayon : 0.f}, {v.x, v.y, 0, v.demi}, {}, {1.f, .90f, .74f, 1.05f}, {.42f, .52f, .66f, .55f}, {0, m.X, m.Y, 0}}; };
        const auto passe = [&](const SceneVue& s, id<MTLTexture> i, id<MTLTexture> z, id<MTLTexture> sortie, int fois) {
            auto cmd = [file commandBuffer]; auto p = [MTLRenderPassDescriptor new]; p.colorAttachments[0].texture = i; p.colorAttachments[0].loadAction = MTLLoadActionClear; p.colorAttachments[0].resolveTexture = sortie; p.colorAttachments[0].storeAction = sortie ? MTLStoreActionMultisampleResolve : MTLStoreActionDontCare;
            p.depthAttachment.texture = z; p.depthAttachment.clearDepth = 1; p.depthAttachment.loadAction = MTLLoadActionClear;
            auto enc = [cmd renderCommandEncoderWithDescriptor:p]; [enc setDepthStencilState:prof]; [enc setRenderPipelineState:fond]; [enc setFragmentBytes:&s length:sizeof s atIndex:0]; [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
            for (int k = 0; k < fois; ++k) des.dessiner(enc, r, s, 0, 0, 0);
            [enc endEncoding]; [cmd commit]; [cmd waitUntilCompleted]; if (cmd.error) { fprintf(stderr, "Carte graphique : %s\n", cmd.error.localizedDescription.UTF8String); exit(4); } return (cmd.GPUEndTime - cmd.GPUStartTime) * 1000;
        };
        passe(scene(L, H), image, zed, finie, 1);
        double t = 0; if (loupe == 1.f) { const auto s = scene(1280, 720); double vide = 1e9, plein = 1e9; for (int k = 0; k < 4; ++k) { vide = std::min(vide, passe(s, grande, grandeZ, nil, 0)); plein = std::min(plein, passe(s, grande, grandeZ, nil, 4)); } t = std::max(0., plein - vide) / 4; } // quatre fois la même : la mesure est moins bruitée
        std::vector<__fp16> px(size_t(L * H * 4)); [finie getBytes:px.data() bytesPerRow:NSUInteger(L * 8) fromRegion:MTLRegionMake2D(0, 0, NSUInteger(L), NSUInteger(H)) mipmapLevel:0];
        const int cx = int(suivant) % col * L, cy = int(suivant) / col * H; int noir = 0;
        for (int y = 0; y < H; ++y) for (int x = 0; x < L; ++x) { auto* o = &planche[size_t(((cy + y) * L * col + cx + x) * 4)]; o[3] = 255; for (int i = 0; i < 3; ++i) { float w = float(px[size_t((y * L + x) * 4 + i)]); if (!std::isfinite(w)) { ++noir; w = 0; } w = std::max(0.f, w); w = w * (2.51f * w + .03f) / (w * (2.43f * w + .59f) + .14f); w = std::min(1.f, w); w = w <= .0031308f ? 12.92f * w : 1.055f * std::pow(w, 1.f / 2.4f) - .055f; o[i] = (unsigned char)(w * 255.f + .5f); } }
        if (noir) fprintf(stderr, "ATTENTION : %d valeurs invalides (NaN) à %.1f s\n", noir, double(r.temps));
        printf("%5.1f s  %.2f ms\n", double(r.temps), t); somme += t; pire = std::max(pire, t); ++suivant;
    });
    auto esp = CGColorSpaceCreateDeviceRGB(); auto ctx = CGBitmapContextCreate(planche.data(), size_t(L * col), size_t(H * lig), 8, size_t(L * col * 4), esp, kCGImageAlphaNoneSkipLast); auto img = CGBitmapContextCreateImage(ctx);
    auto dest = CGImageDestinationCreateWithURL((__bridge CFURLRef)[NSURL fileURLWithPath:[NSString stringWithUTF8String:a[3]]], CFSTR("public.png"), 1, nullptr); CGImageDestinationAddImage(dest, img, nullptr); const bool ok = CGImageDestinationFinalize(dest);
    printf("%s : %zu vues, partie de %.1f s, dessin %.2f ms en moyenne, %.2f au pire en 1280 x 720\n", a[1], suivant, double(fin), somme / double(std::max<size_t>(1, suivant)), pire); return ok ? 0 : 5;
} }
