// Calcul sur Metal des couronnes de la bille, avec le fichier du paquet.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include <simd/simd.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <stdexcept>

using simd::float3;
using simd::float4;
using Image = std::array<float4, 64 * 64>;
struct Parametres {
    float3 v, u, w;
    float t;
    float4 poids[4];
};
static_assert(sizeof(Parametres)==128 && offsetof(Parametres,poids)==64);

static void verifier(bool ok, const char* message) {
    if(!ok) throw std::runtime_error(message);
}

struct Banc {
    id<MTLCommandQueue> file;
    id<MTLComputePipelineState> image, perle;
    id<MTLBuffer> buf;

    explicit Banc(const char* chemin) {
        NSError* erreur=nil;
        NSString* src=[NSString stringWithContentsOfFile:@(chemin) encoding:NSUTF8StringEncoding error:&erreur];
        verifier(src!=nil,"Lecture de Satellites.metal impossible");
        id<MTLDevice> dev=MTLCreateSystemDefaultDevice();
        file=[dev newCommandQueue];
        buf=[dev newBufferWithLength:sizeof(Image) options:MTLResourceStorageModeShared];
        verifier(file && buf,"GPU Metal indisponible");
        NSString* code=[NSString stringWithFormat:@"#include <metal_stdlib>\nusing namespace metal;\n%@\n"
            @"struct Params{float3 v,u,w; float t; float4 p[4];};\n"
            @"kernel void img(device float4* dst [[buffer(0)]], constant Params& P [[buffer(1)]],"
            @"                uint2 i [[thread_position_in_grid]]) {\n"
            @" float2 xy=-1.62f+3.24f*(float2(i)+.5f)/64.f;\n"
            @" float3 d=P.u*xy.x+P.w*xy.y;\n"
            @" dst[i.y*64+i.x]=mb_satellites(d,P.v,P.t,P.p[0],P.p[1],P.p[2],P.p[3]);}\n"
            @"kernel void bead(device float* dst [[buffer(0)]], uint i [[thread_position_in_grid]]){\n"
            @" dst[i]=mb_sat_bead(float3(.8f,0.f,i?.7f:-.7f),float3(.8f,0.f,0.f),"
            @"                    float3(0.f,0.f,-1.f),.6f,.1f);}\n",src];
        id<MTLLibrary> lib=[dev newLibraryWithSource:code options:nil error:&erreur];
        if(!lib)throw std::runtime_error(erreur.localizedDescription.UTF8String);
        image=[dev newComputePipelineStateWithFunction:[lib newFunctionWithName:@"img"] error:&erreur];
        if(!image)throw std::runtime_error(erreur.localizedDescription.UTF8String);
        perle=[dev newComputePipelineStateWithFunction:[lib newFunctionWithName:@"bead"] error:&erreur];
        if(!perle)throw std::runtime_error(erreur.localizedDescription.UTF8String);
    }

    void calculer(const Parametres* p) {
        @autoreleasepool {
            id<MTLCommandBuffer> cb=[file commandBuffer];
            id<MTLComputeCommandEncoder> e=[cb computeCommandEncoder];
            verifier(e!=nil,"Commande absente");
            [e setComputePipelineState:(p?image:perle)];
            [e setBuffer:buf offset:0 atIndex:0];
            if(p)[e setBytes:p length:sizeof(*p) atIndex:1];
            [e dispatchThreadgroups:(p?MTLSizeMake(4,4,1):MTLSizeMake(1,1,1))
              threadsPerThreadgroup:(p?MTLSizeMake(16,16,1):MTLSizeMake(2,1,1))];
            [e endEncoding];
            [cb commit];
            [cb waitUntilCompleted];
            verifier(cb.status==MTLCommandBufferStatusCompleted,"Calcul GPU interrompu");
        }
    }

    double mesurer(const Parametres& p,Image& im,int& couverture) {
        calculer(&p);
        std::memcpy(im.data(),buf.contents,sizeof(im));
        couverture=0;
        double somme=0.;
        for(int y=0;y<64;y++)for(int x=0;x<64;x++){
            const float4 q=im[y*64+x];
            const float r=std::hypot(-1.62f+3.24f*(x+.5f)/64.f,-1.62f+3.24f*(y+.5f)/64.f);
            for(int i=0;i<4;i++)verifier(std::isfinite(q[i]) && q[i]>=0.f,"Valeur négative ou non finie");
            verifier(q.w<=.8501f && simd_reduce_max(q.xyz)<=1.451f*q.w+1e-6f,"Prémultiplication ou alpha");
            if(r<.42f||r>1.56f)verifier(simd_reduce_max(q)==0.f,"Pixel parasite");
            if(r>1.f && q.w>1e-4f)couverture++;
            somme+=q.w;
        }
        return somme;
    }
};

static float ecart(const Image& a,const Image& b){
    float d=0.f;
    for(size_t k=0;k<a.size();k++)d=std::max(d,simd_reduce_max(simd_abs(a[k]-b[k])));
    return d;
}

static void essais(Banc& gpu){
    gpu.calculer(nullptr);
    auto perles=static_cast<const float*>(gpu.buf.contents);
    printf("Perle arrière %.4f, avant %.4f\n",perles[1],perles[0]);
    verifier(perles[1]==0.f && perles[0]>.1f,"Masquage par la bille");
    constexpr float instants[]={0.f,.35f,1.3f,2.93f,9.f,1000.f};
    const float3 vues[]={{0,0,-1},{.6f,.3f,-.74f},{-.5f,.2f,-.84f}};
    static std::array<Image,16> frontales;
    Image ref,im;
    int couverture=0;
    for(int effet=0;effet<16;effet++){
        int mini=4096,maxi=0;
        double somme=0.,quart=0.;
        float mouvement=0.f;
        for(auto vv:vues){
            Parametres p{};
            p.v=simd_normalize(vv);
            p.u=simd_normalize(simd_cross(p.v,float3{0,1,0}));
            p.w=simd_cross(p.v,p.u);
            if(effet==0)verifier(gpu.mesurer(p,im,couverture)==0.,"Effet avec poids nuls");
            for(float t:instants){
                p.t=t;
                p.poids[effet/4][effet%4]=1.f;
                somme+=gpu.mesurer(p,im,couverture);
                mini=std::min(mini,couverture);
                maxi=std::max(maxi,couverture);
                if(t==0.f){
                    ref=im;
                    if(vv.z==-1.f)frontales[effet]=im;
                    gpu.mesurer(p,im,couverture);
                    verifier(ecart(ref,im)==0.f,"Effet instable à temps fixé");
                }else mouvement=std::max(mouvement,ecart(im,ref));
                p.poids[effet/4][effet%4]=.25f;
                quart+=gpu.mesurer(p,im,couverture);
            }
            if(effet==15){
                for(auto& poids:p.poids)poids=float4{1,1,1,1};
                verifier(gpu.mesurer(p,im,couverture)>0.,"Effets simultanés absents");
            }
        }
        printf("Effet %2d : %3d à %3d pixels, alpha cumulé moyen %.2f, fondu %.3f, mouvement %.4f\n",
               effet,mini,maxi,somme/(std::size(vues)*std::size(instants)),quart/std::max(.001,somme),mouvement);
        verifier(maxi>0 && mouvement>.001f,"Effet caché ou immobile");
        verifier(quart>.19*somme && quart<.49*somme,"Fondu hors plage");
        for(int i=0;i<effet;i++)verifier(ecart(frontales[i],frontales[effet])>.001f,"Effets identiques");
    }
}

int main(int argc,char**argv){
    @autoreleasepool {
        if(argc!=2){fprintf(stderr,"Usage : %s Satellites.metal\n",argv[0]);return 2;}
        try {
            Banc gpu(argv[1]);
            essais(gpu);
            puts("16 effets distincts, 3 vues, 6 instants, 2 intensités : OK");
            return 0;
        } catch(const std::exception& e) {
            fprintf(stderr,"Échec : %s\n",e.what());
            return 1;
        }
    }
}
