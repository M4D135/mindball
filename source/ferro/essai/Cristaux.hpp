#pragma once
// Dessin de l'essai : cristaux, éclats, boule teintée, trajet annoncé.
// S'insère entre les objets opaques du jeu et ses transparences.
#include "Semis.hpp"

namespace essai {
using scene::V;
namespace verre {
    struct Instance {V centre,demi,origine,vie,divers;};
    struct Image {V boule,teinteBoule,vitre,temps;std::array<V,5> teintes;};
    struct Coin {V coin,normale;};
    struct Trait {V a,b,teinte;};
    struct Repere {V centre,teinte,forme;};
    struct Cadre {
        V oeil;
        std::array<float,3> boule,arrivee;
        double temps;
        float demiVitre,dt,phase,basses,delai,delaiPrevision;
        bool vue,aide,fini,confort;
    };
    struct Lots {
        const Image* image;
        const Instance* entiers; size_t nentiers;
        const Instance* brises; size_t nbrises;
        const Trait* traits; size_t ntraits;
        const Repere* reperes; size_t nreperes;
        bool vue,cachee;
    };
    static_assert(sizeof(Cadre)==80 && sizeof(Lots)==80 && sizeof(verre::Instance)==80 && sizeof(Coin)==32);
    struct Etat;
    extern "C" Etat* ferro_verre_creer();
    extern "C" void ferro_verre_liberer(Etat*);
    extern "C" const Coin* ferro_verre_maille(size_t&);
    extern "C" Lots ferro_verre_preparer(Etat*,const SemisEtat&,const Cadre&,
        const SemisCristal*,size_t,const SemisCristal*,size_t,const SemisEtape*,size_t);
}
// Ferro prépare les lots. Metal les consomme avant le pas suivant.
class Cristaux {
    static constexpr int tampons=3;
    std::unique_ptr<verre::Etat,decltype(&verre::ferro_verre_liberer)> etat{
        verre::ferro_verre_creer(),verre::ferro_verre_liberer};
    verre::Lots vue{};
    id<MTLRenderPipelineState> cristal[2]{},eclat[2]{},boule[2]{},trait=nil,repere=nil;
    id<MTLDepthStencilState> ecrire=nil,lire=nil,derriere=nil;
    id<MTLBuffer> maille=nil,sphere=nil,lots[tampons]{};
    NSUInteger sommets=0,sommetsSphere=0;
    int courant=0;
public:
    // `faire(sommet,fragment,échantillons)` : le fabricant de programmes du jeu.
    template<class Faire> void creer(id<MTLDevice> gpu,Faire faire,NSUInteger echantillons,
                                     id<MTLBuffer> bille,NSUInteger nbBille){
        for(int i=0;i<2;++i){
            const NSUInteger e=i?1:echantillons;
            cristal[i]=faire(@"cristalSommet",@"cristalPixel",e);
            eclat[i]=faire(@"eclatSommet",@"eclatPixel",e);
            boule[i]=faire(@"bouleSommet",@"boulePixel",e);
        }
        trait=faire(@"traitSommet",@"traitPixel",echantillons);
        repere=faire(@"repereSommet",@"reperePixel",echantillons);
        auto d=[MTLDepthStencilDescriptor new];
        d.depthCompareFunction=MTLCompareFunctionLess;lire=[gpu newDepthStencilStateWithDescriptor:d];
        d.depthWriteEnabled=YES;ecrire=[gpu newDepthStencilStateWithDescriptor:d];
        d.depthWriteEnabled=NO;d.depthCompareFunction=MTLCompareFunctionGreater;
        derriere=[gpu newDepthStencilStateWithDescriptor:d];
        size_t n=0;
        const auto* m=verre::ferro_verre_maille(n);
        sommets=n;
        maille=[gpu newBufferWithBytes:m length:n*sizeof(verre::Coin) options:MTLResourceStorageModeShared];
        sphere=bille;sommetsSphere=nbBille;
    }
    size_t nombre() const {return vue.nentiers;}
    size_t eclats() const {return vue.nbrises;}
    size_t portions() const {return vue.ntraits;}
    void preparer(const Moteur& m,const V& oeil,float demiVitre,float dt,double temps,
                  float phase,float basses,bool confort){
        const auto& e=m.etat();
        const auto vus=m.cristaux(),loin=m.horizon();
        const auto a=m.arrivee();
        const auto p=m.aide&&(e.phase==SemisVol||e.phase==SemisService)?m.prevision(m.aide):Moteur::Trajet{};
        const verre::Cadre f{oeil,m.boule(),a.p,temps,demiVitre,dt,phase,basses,a.delai,p.delai,
            a.vue,bool(m.aide),m.fini(),confort};
        vue=verre::ferro_verre_preparer(etat.get(),e,f,vus.p,vus.n,loin.p,loin.n,p.p,p.n);
    }
    void envoyer(id<MTLDevice> gpu){
        courant=(courant+1)%tampons;
        const size_t taille=(vue.nentiers+vue.nbrises+1)*sizeof(verre::Instance);
        auto& lot=lots[courant];
        if(!lot||lot.length<taille)
            lot=[gpu newBufferWithLength:std::max<size_t>(taille*3/2,512*sizeof(verre::Instance)) options:MTLResourceStorageModeShared];
        auto* p=static_cast<verre::Instance*>(lot.contents);
        if(vue.nentiers)std::copy_n(vue.entiers,vue.nentiers,p);
        if(vue.nbrises)std::copy_n(vue.brises,vue.nbrises,p+vue.nentiers);
    }
    void dessiner(id<MTLRenderCommandEncoder> enc,bool miroir) const {
        const int i=miroir?1:0;
        float cachee=0;
        [enc setVertexBytes:vue.image length:sizeof(verre::Image) atIndex:10];
        [enc setFragmentBytes:vue.image length:sizeof(verre::Image) atIndex:10];
        const auto teindre=[&](id<MTLDepthStencilState> z){
            [enc setRenderPipelineState:boule[i]];[enc setDepthStencilState:z];
            [enc setVertexBuffer:sphere offset:0 atIndex:0];
            [enc setFragmentBytes:&cachee length:sizeof cachee atIndex:11];
            [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:sommetsSphere];
        };
        if(vue.vue)teindre(lire);
        if(vue.nentiers){
            [enc setRenderPipelineState:cristal[i]];[enc setDepthStencilState:ecrire];
            [enc setVertexBuffer:maille offset:0 atIndex:0];
            [enc setVertexBuffer:lots[courant] offset:0 atIndex:1];
            [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:sommets instanceCount:vue.nentiers];
        }
        if(vue.nbrises){
            [enc setRenderPipelineState:eclat[i]];[enc setDepthStencilState:ecrire];
            [enc setVertexBuffer:maille offset:0 atIndex:0];
            [enc setVertexBuffer:lots[courant] offset:vue.nentiers*sizeof(verre::Instance) atIndex:1];
            [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:sommets instanceCount:vue.nbrises*18];
        }
        if(miroir)return;
        if(vue.vue&&vue.cachee){cachee=1;teindre(derriere);}
        for(const bool cache:{true,false}){
            const float part=cache?.30f:1.f;
            [enc setFragmentBytes:&part length:sizeof part atIndex:11];
            [enc setDepthStencilState:cache?derriere:lire];
            if(vue.ntraits){
                [enc setRenderPipelineState:trait];
                [enc setVertexBytes:vue.traits length:vue.ntraits*sizeof(verre::Trait) atIndex:1];
                [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6 instanceCount:vue.ntraits];
            }
            if(vue.nreperes){
                [enc setRenderPipelineState:repere];
                [enc setVertexBytes:vue.reperes length:vue.nreperes*sizeof(verre::Repere) atIndex:1];
                [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6 instanceCount:vue.nreperes];
            }
        }
    }
};
}
