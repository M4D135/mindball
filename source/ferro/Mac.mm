#ifdef RICOCHEY_ESSAI
#include <chrono>
#include <thread>
#endif
#import <Cocoa/Cocoa.h>
#import <MetalKit/MetalKit.h>
#import <GameController/GameController.h>
#import <ImageIO/ImageIO.h>
#include "Menu.hpp"
#include "VerreUI.hpp"
#include "VerreConfirmation.hpp"
#ifdef RICOCHEY_KIT_ISOLE
#if !defined(RICOCHEY_VOYAGE_DIRECT) || defined(RICOCHEY_QA)
#error "Le kit isolé doit utiliser la cible jouable sans les scénarios QA génériques."
#endif
#include "ProfilEssaiMac.hpp"
#elif !defined(RICOCHEY_STORE_PREFLIGHT)
#include "MiseAJour.hpp"
#endif
#include "ReliefParoi.hpp"
#ifdef RICOCHEY_TRIP
#include "essai/trip/Geometrie.hpp"
#endif
#include "TranseConte.hpp"
#include "OeilSas.hpp"
#include "RamureSas.hpp"
#include "PrismeFractal.hpp"
#include "Scene.hpp"
#include "DemoCronus.hpp"
#include "CockpitMetal.hpp"
#include "NavetteR01.hpp"
#include "RealisationDemo.hpp"
#include "FormatFenetre.hpp"
#include "OptiqueEcran.hpp"
#include "VitrailVortex.hpp"
#include "IllusionSol.hpp"
#include "Son.hpp"
#include "Pulsation.hpp"
#include "HorlogeMusique.hpp"
#include "Portes.hpp"
#include "ReliefSolide.hpp"
#include "ReliefPorte.hpp"
#if defined(RICOCHEY_QA) && RICOCHEY_QA
#include "VolumeCouloir.hpp"
#include "tests/DefiVolumeRecette.hpp"
#include "tests/RaccordQA.hpp"
#ifdef RICOCHEY_VOYAGE_VIRAGE
#include "tests/ParcoursVisions.hpp"
#include "tests/BancRythme.hpp"
#include "tests/BancDemo.hpp"
#endif
#ifdef RICOCHEY_VIRAGES_LOCAL
#include "ViragesLocal.hpp"
#endif
#endif
#include "Profil.hpp"
#include "VoyageLootUI.hpp"
#ifdef RICOCHEY_CANDIDAT_VOYAGE
#include "PiloteVoyage.hpp"
#endif
#include "Attract.hpp"
#include "RicocheyGamepadControls.h"
#include "RicocheyUserSettings.h"
#include "moteur/Toile.hpp"
#include <cstdio>
#include <optional>
#include <mutex>
#include <memory>
#include <filesystem>
#include <fstream>
#include <atomic>

// Instantané indépendant du périphérique : la même route est empruntée
// par GameController et la recette native, sans toucher à la simulation.
struct EntreePadMac {
    FVector2D axe{};
    bool a=false,b=false,menu=false,avanceBis=false,boostBis=false;
#ifdef RICOCHEY_VIRAGES_LOCAL
    bool y=false;
#endif
};

struct Sommet {scene::V p,n;};
#ifdef RICOCHEY_TRIP
// La grille de reliefparoi::maillage, chaque sommet écrit une seule fois. Les carreaux sont rangés par
// bandes de huit : la carte graphique retrouve les sommets de la ligne d'avant au lieu de les refaire.
struct Maille {
    id<MTLBuffer> sommets=nil,indices=nil;
    NSUInteger compte=0;
    Maille()=default;
    Maille(id<MTLDevice> gpu,int nt,int nz){
        std::vector<Sommet> v;
        for(int j=0;j<=nz;++j)for(int i=0;i<=nt;++i)v.push_back({{float(i)/nt-.5f,float(j)/nz-.5f,0.f,0.f},{0.f,0.f,1.f,0.f}});
        std::vector<uint16_t> t;
        const auto n=[&](int i,int j){return uint16_t(j*(nt+1)+i);};
        for(int b=0;b<nt;b+=8)for(int j=0;j<nz;++j)for(int i=b;i<std::min(nt,b+8);++i)
            for(auto k:{n(i,j),n(i+1,j),n(i+1,j+1),n(i,j),n(i+1,j+1),n(i,j+1)})t.push_back(k);
        compte=t.size();
        sommets=[gpu newBufferWithBytes:v.data() length:v.size()*sizeof(Sommet) options:MTLResourceStorageModeShared];
        indices=[gpu newBufferWithBytes:t.data() length:t.size()*sizeof(uint16_t) options:MTLResourceStorageModeShared];
        if(!indices)sommets=nil;
    }
};
#endif
static std::vector<Sommet> cube(){
    std::vector<Sommet> m;
    for(int axe=0;axe<3;++axe) for(float s:{-1.f,1.f})for(int i:{0,1,2,0,2,3}){
        float p[3]{},n[3]{};
        p[axe]=.5f*s;n[axe]=s;
        p[(axe+1)%3]=(i==1||i==2)?.5f:-.5f; p[(axe+2)%3]=(i>=2)?.5f:-.5f;
        m.push_back({{p[0],p[1],p[2]},{n[0],n[1],n[2]}});
    }
    return m;
}
static bool png(id<MTLBuffer> buffer,NSUInteger w,NSUInteger h,NSUInteger stride,NSString* nom){
    auto espace=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    auto contexte=CGBitmapContextCreate(buffer.contents,w,h,8,stride,espace,
        uint32_t(kCGBitmapByteOrder32Little)|kCGImageAlphaNoneSkipFirst);
    CGColorSpaceRelease(espace);
    if(!contexte)return false;
    auto image=CGBitmapContextCreateImage(contexte);
    auto sortie=CGImageDestinationCreateWithURL((__bridge CFURLRef)[NSURL fileURLWithPath:nom],
        CFSTR("public.png"),1,nullptr);
    bool ok=false;
    if(sortie&&image){CGImageDestinationAddImage(sortie,image,nullptr);ok=CGImageDestinationFinalize(sortie);}
    if(sortie)CFRelease(sortie);
    if(image)CGImageRelease(image);
    CGContextRelease(contexte);
    return ok;
}
static id<MTLLibrary> shader(id<MTLDevice> d,NSString* nom,MTLCompileOptions* options=nil){
    auto url=[[NSBundle mainBundle] URLForResource:nom withExtension:@"metal"];
    if(!url) throw std::runtime_error("Shader absent");
    NSError* err=nil;
    auto texte=[NSString stringWithContentsOfURL:url encoding:NSUTF8StringEncoding error:&err];
    if(!texte) throw std::runtime_error(err.localizedDescription.UTF8String);
    auto lib=[d newLibraryWithSource:texte options:options error:&err];
    if(!lib) throw std::runtime_error(err.localizedDescription.UTF8String);
    return lib;
}
// Une fonction de nuanceur ; les constantes que rien ne fixe restent facultatives.
static id<MTLFunction> fonction(id<MTLLibrary> lib,NSString* nom,MTLFunctionConstantValues* valeurs=nil){
    NSError* err=nil;
    auto f=[lib newFunctionWithName:nom constantValues:valeurs?:[MTLFunctionConstantValues new] error:&err];
    if(!f)throw std::runtime_error([NSString stringWithFormat:@"%@ : %@",nom,err.localizedDescription?:@"fonction absente"].UTF8String);
    return f;
}
static id<MTLRenderPipelineState> programme(id<MTLDevice> gpu,id<MTLLibrary> lib,NSString* vs,NSString* fs,bool melange,MTLPixelFormat format=MTLPixelFormatBGRA8Unorm_sRGB,NSUInteger echantillons=1,bool couleur=true,int matiere=-1,MTLFunctionConstantValues* valeurs=nil){
    auto d=[MTLRenderPipelineDescriptor new];
    d.vertexFunction=fonction(lib,vs);
    if([fs isEqualToString:@"surface"]){
        if(!valeurs)valeurs=[MTLFunctionConstantValues new];
        [valeurs setConstantValue:&matiere type:MTLDataTypeInt atIndex:0];
    }
    d.fragmentFunction=fonction(lib,fs,valeurs);
    d.depthAttachmentPixelFormat=MTLPixelFormatDepth32Float;d.rasterSampleCount=echantillons;
    auto c=d.colorAttachments[0];c.pixelFormat=format;c.blendingEnabled=melange;
    c.writeMask=couleur?MTLColorWriteMaskAll:MTLColorWriteMaskNone;
    c.sourceRGBBlendFactor=MTLBlendFactorOne;c.destinationRGBBlendFactor=MTLBlendFactorOneMinusSourceAlpha;
    c.sourceAlphaBlendFactor=MTLBlendFactorOne;c.destinationAlphaBlendFactor=MTLBlendFactorOneMinusSourceAlpha;
    NSError* error=nil;auto p=[gpu newRenderPipelineStateWithDescriptor:d error:&error];
    if(!p)throw std::runtime_error(error.localizedDescription.UTF8String);
    return p;
}
#include "essai/trip/Fleches.hpp"
#ifdef RICOCHEY_TRIP
// Image des trips : tampon envoyé aux nuanceurs, chargement de leurs fichiers.
#include "essai/trip/ImageTrip.hpp"
#include "essai/trip/Avertissement.hpp"
#include "essai/trip/Lieux.hpp"
#include "essai/trip/NuanceursTrip.hpp"
#include "essai/trip/Plateau.hpp"
#include "essai/trip/Garde.hpp"
#include "essai/trip/Perception.hpp"
#include "essai/trip/Solidite.hpp"
#endif
#ifdef RICOCHEY_ESSAI
#include "essai/Cristaux.hpp"
#endif
#ifdef RICOCHEY_TRIP
#include <map>
#include <string>
#include "essai/trip/DessinTrip.hpp"
#include "essai/trip/DessinRencontre.hpp"
#include "essai/trip/PoseRencontre.hpp"
#include "essai/trip/RelaisSon.hpp"
#include "essai/trip/Carnet.hpp"
#endif

#ifdef RICOCHEY_VIRAGES_LOCAL
// Deux vues du pont, 1 010 images de vol puis le retour au pont.
// Ne jamais attendre un drawable pour chronométrer le suivant.
struct PresentationsVirages {
    struct Image {double debut=0,visible=0;unsigned pas=0;};
    std::array<Image,1013> serie{};
    dispatch_group_t groupe=dispatch_group_create();
    unsigned pleines=0,indisponibles=0;
    double premiereDemande=0,departAmorce=0;
    unsigned amorces=0;
    std::atomic<bool> enAttente{false},visible{false};
    NSUInteger largeur=0,hauteur=0;
    bool bilan()const{
        bool complet=true;
        double precedent=0;
        for(size_t i=0;i<serie.size();++i){
            const auto& im=serie[i];
            printf("PRESENTATION %zu %u %.9f %.9f\n",i,im.pas,im.debut,im.visible);
            if(!std::isfinite(im.visible)||im.visible<=precedent||im.visible<im.debut)complet=false;
            precedent=im.visible;
        }
        printf("METAL largeur=%zu hauteur=%zu file_pleine=%u indisponibles=%u cache=%d\n",
            size_t(largeur),size_t(hauteur),pleines,indisponibles,int(virageslocal::cache()));
        return complet;
    }
};
#endif

#if defined(RICOCHEY_QA) && RICOCHEY_QA
// Même pilote et mêmes instants que la recette Direct3D. La pose garde le
// contact résolu par le jeu, y compris les particules et la lumière locale.
struct OndeMetalQA {
    static constexpr unsigned ms[]={0,60,140,260,450,1000,1200,260};
    static constexpr unsigned images=2*std::size(ms);
    enum Cible {Mur,Obstacle,Porte} cible=Mur;
    fx::Effets contact;
    fx::V source{};
    void preparer(Partie& jeu){
        jeu=Partie{ERicocheyBareme::Ferro};
        jeu.fenetre(1100,690);
        bitume::verifier(jeu.demarrerVoyage(),"Voyage indisponible");
        const unsigned pas=cible==Obstacle?3441u:cible==Porte?3145u:339u;
        for(unsigned i=0;i<pas;++i){
            auto in=jeu.pilote();in.bBoost=false;in.bAdvance=true;
            if(jeu.etat().bBallStuck){in.bAdvance=false;in.bLaunch=true;}
            // Vingt commandes de visée pour toucher la face visible du bloc de la section 2.
            if(jeu.etat().Tick>=1960&&jeu.etat().Tick<1980){in.PaddleX=-.81f;in.PaddleY=-.06f;}
            jeu.pas(in);contact.pas(jeu,{.4f,.82f,1,1},false);
        }
        bool trouve=false;
        if(cible==Obstacle){
            const int i=jeu.impactObstacle();
            bitume::verifier(i>=0&&i<jeu.stage().Obstacles.Num()&&!jeu.casse(i),"Obstacle absent ou cassé");
            const auto& b=jeu.stage().Obstacles[i];
            const auto pos=FRicocheyLevelPack::EffectiveObstacleCenter(b,jeu.temps(),jeu.monde());
            for(const auto& c:jeu.contactsVisuels())if(c.genre==ContactVisuel::Obstacle){
                const auto p=fx::Effets::impactDecor(jeu,c);
                if(std::abs(p.z-b.Z)<.1&&std::abs(p.x-pos.X)<=b.Width*.5&&std::abs(p.y-pos.Y)<=b.Height*.5){
                    source=p;trouve=true;break;
                }
            }
            printf("OBSTACLE i=%d centre=%.3f,%.3f face=%.3f taille=%.3f,%.3f,%.3f\n",
                i,pos.X,pos.Y,b.Z,b.Width,b.Height,b.Depth);
        }else if(cible==Porte){
            const int i=jeu.impactPorte();
            bitume::verifier(i>=0&&i<jeu.stage().Gates.Num()&&jeu.stage().Gates[i].Holes.Num()==1,
                "Porte percée absente");
            for(const auto& c:jeu.contactsVisuels())if(c.genre==ContactVisuel::Porte){
                source=fx::Effets::impactDecor(jeu,c);
                trouve=std::abs(source.z-jeu.stage().Gates[i].Z)<.1;break;
            }
        }else for(const auto& e:jeu.evenements())if(e.Type==ERicocheySimEvent::WallBounce&&(e.Aux&1)){
            source=fx::Effets::impactParoi(e,jeu.etat().Travel,jeu.monde());trouve=true;break;
        }
        // Isoler le nouveau front sans effacer les autres effets du pas.
        unsigned neufs=0;
        for(auto& f:contact.fronts){
            if(f.age==0.f&&std::hypot(f.origine.x-source.x,f.origine.y-source.y,f.origine.z-source.z)<.02f)++neufs;
            else f={};
        }
        bitume::verifier(trouve&&neufs==1&&jeu.etat().Tick==pas,"Origine réelle du front absente");
        printf("ONDE section=%d pas=%u source=%.3f,%.3f,%.3f\n",jeu.etat().Stage+1,pas,source.x,source.y,source.z);
    }
};

struct VisionsMetalQA {
    bool plats=false;
    unsigned attendues()const{return plats?3u:48u;}
    struct Pose {
        std::string nom;
        int ms;
        Partie jeu;
        fx::Effets effets;
        vitrailvortex::Collecte collecte;
        bool confort=false,decor=false;
    };
    std::vector<Pose> poses;
    void preparer(){
#ifdef RICOCHEY_VOYAGE_VIRAGE
        poses.reserve(plats?3:24);
        vitrailvortex::Collecte collecte;
        visionsqa::parcourir([&](const char* nom,int ms,const Partie& jeu,const fx::Effets& effets){
            // Garder l'événement PowerUp initial et son horloge pour le vrai parcours.
            if(ms==0)collecte={};
            collecte.avancer(jeu);
            bitume::verifier(collecte.active&&collecte.genre==effets.capsuleSon&&
                jeu.etat().Tick-collecte.tickCollecte==uint64_t(ms)*120/1000,"Collecte incohérente");
            if(!plats)poses.push_back({nom,ms,jeu,effets,collecte});
            if(ms!=3500)return;
            if(!plats)poses.push_back({nom,ms,jeu,effets,collecte,true});
            // Pose comparative séparée. Le même décor ne transporte ni
            // les ondes ni les particules des trois sections d'origine.
            Partie decor{ERicocheyBareme::Ferro};
            decor.fenetre(1100,690);visionsqa::decor(decor);
            bitume::verifier(decor.etat().Tick>=420,"Horloge du décor trop courte");
            fx::Effets vision;vision.bonus(effets.capsuleSon);vision.avancer(3.5f,false);
            auto origine=collecte;
            origine.tick=decor.etat().Tick;origine.tickCollecte=origine.tick-420;
            origine.index=decor.etat().Stage;origine.base=float(decor.etat().Travel);origine.span=decor.stage().Span;
            poses.push_back({nom,ms,std::move(decor),vision,origine,false,true});
        });
        bitume::verifier(poses.size()==(plats?3u:24u),"Parcours des visions incomplet");
#else
        bitume::verifier(false,"La recette des visions requiert le candidat Voyage");
#endif
    }
};
#endif

struct MesureJeu {
    std::mutex verrou;
    std::vector<double> image, gpu;
    unsigned absentes=0;
    unsigned filePleine=0, soumises=0;
    std::vector<std::pair<int,unsigned>> raccords;
    bool lire(unsigned attendues,double limiteMs){
        const std::lock_guard garde(verrou);
        std::sort(image.begin(),image.end());std::sort(gpu.begin(),gpu.end());
        std::vector<double> du;
        for(size_t i=1;i<image.size();++i)du.push_back(1000*(image[i]-image[i-1]));
        std::sort(du.begin(),du.end());
        const auto p95=[](const auto& v){return v.empty()?0.:v[(v.size()*95+99)/100-1];};
        printf("File GPU pleine : %u rendez-vous sans image.\n",filePleine);
        printf("MESURE %zu présentations ; absentes %u ; p95 image %.3f ms ; max %.3f ms ; p95 GPU %.3f ms ; >25 ms %zu\n",
            image.size(),absentes,p95(du),du.empty()?0.:du.back(),p95(gpu),
            size_t(std::count_if(du.begin(),du.end(),[](double d){return d>25;})));
        if(limiteMs<=0.)return true;
        const bool complet=image.size()==attendues&&gpu.size()==attendues&&absentes==0&&filePleine==0;
        const bool cadence=complet&&!du.empty()&&du.front()>0.&&du.back()<=limiteMs;
        printf("Garde de cadence : %s ; échantillons GPU %zu/%u ; intervalle maximal autorisé %.2f ms.\n",
            cadence?"OK":"ÉCHEC",gpu.size(),attendues,limiteMs);
        return cadence;
    }
};

struct PorteGPU {
    bool dense=false;
    id<MTLBuffer> buffer=nil;
    NSUInteger taille=0;
    float w=0,h=0,profondeur=0;
    TArray<FRicocheyHoleData> trous;
    // jeu : écart permis en cm (l'essai : moins d'un demi-pixel à cette distance ; zéro partout ailleurs).
    bool meme(const scene::PorteActive& porte,float jeu=0.f) const {
        if(!buffer||w!=porte.largeur||h!=porte.hauteur||profondeur!=porte.epaisseur||trous.Num()!=porte.trous.Num())return false;
        for(int i=0;i<trous.Num();++i){
            const auto& a=trous[i];const auto& b=porte.trous[i];
            const auto loin=[jeu](auto u,auto v){return jeu>0.f?std::abs(u-v)>jeu:u!=v;};
            if(loin(a.X,b.X)||loin(a.Y,b.Y)||loin(a.Width,b.Width)||loin(a.Height,b.Height)||a.Shape!=b.Shape||a.Rotation!=b.Rotation)return false;
        }
        return true;
    }
};

@interface Jeu : MTKView<MTKViewDelegate>
-(instancetype)initAvecGPU:(id<MTLDevice>)gpu test:(BOOL)test;
#if defined(RICOCHEY_QA) && RICOCHEY_QA && defined(RICOCHEY_VOYAGE_VIRAGE)
-(unsigned)limiteSerieQA;
#endif
-(void)fermerPartie;
-(BOOL)pleinEcranInitial;
-(void)pleinEcranReel:(BOOL)plein;
-(void)transitionPleinEcran;
-(void)pleinEcranEchoue;
-(void)dimensionnerFenetre:(BOOL)portrait;
-(void)perdrePremierPlan;
#ifdef RICOCHEY_TRIP
-(void)lancerSansPremierPlan;
#endif
@end

@implementation Jeu {
    id<MTLBuffer> reliefParoi;
    NSUInteger nbReliefParoi;
    id<MTLBuffer> peauCapsule;
    NSUInteger nbPeauCapsule;
    id<MTLBuffer> cristauxFractals;
    NSUInteger nbCristauxFractals;
    id<MTLBuffer> archeConte[2];
    NSUInteger nbArcheConte[2];
    musique::Pulsation pulsationVoyage;
    float intensiteTempo, dernierTempsMusical, derniereMesureMusicale,intensiteBasses;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    unsigned variationsBassesQA;
    float maximumBassesQA;
#endif
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    unsigned phasesAudioQA, passagesTempsQA;
#endif
    int photosVoyage;
    Partie partie;
    std::optional<Profil> profil;
    std::optional<voyage::Reprise> pointVoyage;
    dispatch_queue_t fileVoyage;
    bool voyageInvalide;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    bool repriseVoyageQA, ecritureVoyageQA, choixVoyageLootQA;
#ifdef RICOCHEY_VOYAGE_VIRAGE
    bool campagneQA, repriseCourbe;
    unsigned photosCourbe;
    std::optional<voyage::loot::Point> gardeCourbe;
#endif
#endif
    int dernierStageProfil;
    bool partieProfil;
    bool retourSansEcritureDemo;
    demo::Cycle attract;
    realisationdemo::Realisateur realisateurDemo;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    unsigned plansDemoQA;
    int dernierPlanDemoQA;
    int64 debutPlanDemoQA;
#endif
    id<MTLBuffer> lotsNavette[navetter01::Nombre];
    NSUInteger sommetsNavette[navetter01::Nombre];
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    unsigned navetteImagesQA;
    bool navetteCockpitQA;
#endif
    fx::Effets effetsVisuels;
    vitrailvortex::Collecte collecteVision;
    unsigned maxEtincelles;
    unsigned short toucheDemo;
    CGPoint derniereSouris;
    bool sourisReperee;
    ui::Etat etat;
    ui::Menu menu;
    bitume::Toile toile;
    dispatch_semaphore_t fileImages;
    std::shared_ptr<std::atomic_bool> erreurGPU;
    bool attenteGPU;
    scene::Scene sceneJeu;
    Partie::VueSasMobile suiviSasMobile;
#ifdef RICOCHEY_CANDIDAT_VOYAGE
    PiloteVoyage piloteVoyage;
#endif
    id<MTLCommandQueue> file;
    id<MTLRenderPipelineState> rendu, transparent, renduReflet, refletTransparent, masqueObstacle, masqueReflet, tableau, etalonnage, verrePanneau;
    id<MTLRenderPipelineState> renduMatiere[4], refletMatiere[4];
    bool variantesMatiere;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    bool ondeAxialeQA,captureFrontQA,captureParoiQA,capturePorteQA,captureOuvertureQA,detailAmorceQA;
    std::optional<OndeMetalQA> ondeMetalQA;
    std::optional<VisionsMetalQA> visionsMetalQA;
    bool rythmeMetalQA,demoMetalQA,cronus90MetalQA,cronus90VideoQA;
#ifdef RICOCHEY_VOYAGE_VIRAGE
    std::vector<rythmeqa::Pose> posesRythmeQA;
    struct CaptureDemo {size_t index;const char* retrait;};
    std::vector<CaptureDemo> capturesDemoQA;
    std::vector<demoqa::Pose> referencesDemoQA;
    struct PoseCronus90 {int tick;std::string nom;bool prendreEnMain=false;};
    std::vector<PoseCronus90> posesCronus90QA;
    std::vector<double> cronus90CpuMs,cronus90GpuMs;
#endif
    unsigned departFrontQA;
    int porteFrontQA;
    NSRect orientationDepartQA,orientationPortraitQA;
#endif
    id<MTLComputePipelineState> halo;
#ifdef RICOCHEY_TRIP
    // Passes plein écran des trips (essai/trip/Voile.metal).
    id<MTLRenderPipelineState> voileTrip, objetTrip, cadreVif, solideFondu, solideFonduReflet, quitteTrip;
    bool avecLieux;
    imagetrip::Plateau plateauTrip;
    id<MTLTexture> sceneZ, sceneVoile, presencesHDR, presencesZ;
#endif
    id<MTLTexture> sceneHDR, haloHDR, refletHDR, refletZ, sceneMulti, sceneMultiZ;
    NSUInteger echantillons;
    bool sansRefletQA,sansTableauQA,sansAAQA,mesureQA,finMesurePlanifiee,qualiteBasse;
    std::shared_ptr<MesureJeu> mesureJeu;
    id<MTLTexture> couleurQAHorsEcran,profondeurQAHorsEcran;
    unsigned limiteQA,departQA;
    double cadenceMaxQA;
    NSMutableDictionary<NSString*,NSArray<id<MTLTexture>>*>* surfaces;
    MTKTextureLoader* chargeur;
    id<MTLTexture> lumiereHDR;
    std::map<int,PorteGPU> portesGPU;
    int dernierStageGPU;
    id<MTLDepthStencilState> profondeur, sansProfondeur, verre, profondeurEgale;
    id<MTLBuffer> formes[scene::Nombre], peaux[scene::Nombre];
#ifdef RICOCHEY_TRIP
    id<MTLBuffer> blocTrip;
#endif
    id<MTLBuffer> ferruresCockpit;
    NSUInteger nbFerruresCockpit;
    id<MTLBuffer> prismesSas[5];
    NSUInteger nbPrismesSas[5];
    NSUInteger nb[scene::Nombre];
#ifdef RICOCHEY_ESSAI
    essai::Cristaux cristaux;
    std::vector<double> gpuEssai,cpuEssai,ecartsEssai;
    NSString* photoEssai;
    BOOL robotEssai; // captures et mesures : personne ne tient la souris
#endif
#ifdef RICOCHEY_TRIP
    int scenarioTrip;  // jeutrip::Scenario du robot hors écran
    double finTrip;    // heure d'arrivée du panneau de fin
    imagetrip::Panneau panneauPose;
    float fonduFinTrip; // 0..1 : il arrive en fondu de 0,3 s
    CGSize imageTrip;          // taille de la dernière image du jeu, en pixels
    id<MTLTexture> affichageTrip;      // l'affichage déjà dessiné, repris tant que rien n'y change
    std::vector<double> marqueTrip;    // ce dont ce dessin dépend
    std::shared_ptr<imagetrip::Suivi> suiviTrip; // ce que la carte graphique et l'écran répondent
    imagetrip::Garde gardeTrip;        // contre les éclairs, sur l'image finie
    imagetrip::Perception perceptionTrip; // transformation de perception selon le produit
    imagetrip::Cibles ciblesTrip;      // les images de travail de chaque marche de l'image souple
    souplesse::Regle soupleTrip;
    std::array<double,5> situationTrip; // écran, taille de la vue, plein écran en cours, définition : un changement fait taire la règle
    double horlogeTrip;                // hors écran : le temps vu par la règle, en secondes
    int marcheTrip;                    // la marche de la dernière image dessinée
    unsigned jugeesTrip,tardivesTrip,lentesTrip; // fenêtre cachée des essais
    double chargeeTrip;                // heure de la dernière texture lue sur le disque
    BOOL departSonTrip;                // une partie est lancée, son ouverture attend la première image qui avance
    jeutrip::Fleches appuisTrip;
    bool viseeRelativeTrip;             // la vitre reste en place jusqu'au prochain geste de souris
    journal::Cause entreeTrip;         // qui a agi en dernier : la cause d'une pause, pour le journal de séance
    int flecheTrip;                    // la flèche de la souris : 0 visible, 1 cachée sauf au bouton de pause, 2 cachée
#endif
    double ancien,reste;
    BOOL avance,boost,lance,test;
    // Deux touches peuvent être enfoncées et relâchées dans n’importe quel ordre.
    unsigned avanceTouche;
    BOOL boostTouche,left,right,haut,bas;
    BOOL manetteActive,manetteAvance,manetteBoost,ancienConfirme,anciennePause;
    bool ancienRetour,ancienneActionPad,ancienneVisee,retenirA,retenirB;
#ifdef RICOCHEY_TRIP
    bool ancienneAvancePad,retenirAvancePad,retenirBoostPad,retenirViseePad;
#endif
    int ancienneDirection;
    FVector2D brut,lisse;
    GCController* manette;
    BOOL audio;
    NSRect cadreLarge;
    BOOL basculePleinEcran;
    int orientationApresPleinEcran; // 0 aucune, 1 portrait, 2 paysage
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    id<MTLRenderPipelineState> renduVolume;
#ifdef RICOCHEY_VIRAGES_LOCAL
    std::unique_ptr<virageslocal::Session> virages;
    bool impulsionLocale;
    bool recetteMenu,retourMenu,mesureLocale,padSon,ancienY,bloquePad;
    unsigned framesLocales;
    std::shared_ptr<PresentationsVirages> presentations;
#endif
    std::shared_ptr<challenger::Defi> defiQA;
    std::unique_ptr<raccordqa::Sequence> raccordVolumeQA;
    volumecouloir::DirectionBanc defiDirectionQA;
    bool defiAutoriseQA,defiServiceQA,defiPerduQA,defiPriseQA,defiBilleVueQA,defiPauseVerifieeQA;
    unsigned defiImagesQA,defiTickPauseQA,defiEvenementQA,defiRotationsQA;
    double defiTempsQA,defiErreurMaxQA;
    int defiRecetteQA; // 1 prise ; 2 raté. Seulement en hors écran.
    std::optional<ascenseurrecette::Phase> ascenseurPhaseQA;
    bool ascenseurRecetteQA;
    unsigned ascenseurImpactsQA,ascenseurTickQA,ascenseurImagesQA;
    double ascenseurTempsQA;
    std::optional<navetterecette::Cas> navetteVolumeQA;
    unsigned navetteBordsQA,navettePertesQA,navetteEvenementQA,navetteBilleApresQA;


    double horlogeVolume;
    BOOL poseUnreal,profilTest,demoTest,demoObstacleTest,effetsTest,fissureTest,raccordTest,stressArcade;
    unsigned imageImpact;
    bool ondeImpactVerifieeQA;
    bool deuxiemeArcadeCapturee,troisiemeArcadeCapturee,capsuleCapturee;
    std::vector<FRicocheyInputFrame> traceArcade;
    std::string profilAvantDemo;
    NSData* octetsAvantDemo;
    int niveauUnreal;
#endif
    CGPoint position;
    unsigned images,poses,impacts,captures;
}
#if defined(RICOCHEY_QA) && RICOCHEY_QA && defined(RICOCHEY_VOYAGE_VIRAGE)
-(unsigned)limiteSerieQA{
    // Une image d'amorce du titre avant la première pose.
    if(cronus90MetalQA)return 1u+unsigned(posesCronus90QA.size());
    if(demoMetalQA)return 2u+unsigned(capturesDemoQA.size()); // Titre, prises, retour automatique.
    return rythmeMetalQA?1u+unsigned(posesRythmeQA.size()):0u;
}
#endif
#ifdef RICOCHEY_TRIP
// Les programmes du lieu où l'on est, et celui du ciel qu'on quitte (essai/trip/Lieux.hpp).
- (void)poserLieu:(const trip::Etat&)e confort:(bool)confort {
    auto& tous=imagetrip::lieux();const auto& p=tous.surface(e);const auto* q=tous.quitte(e,confort);
    rendu=p.rendu;transparent=p.transparent;renduReflet=p.renduReflet;refletTransparent=p.refletTransparent;
    for(int m=0;m<4;++m){renduMatiere[m]=p.renduMatiere[m];refletMatiere[m]=p.refletMatiere[m];}
    solideFondu=p.solideFondu;solideFonduReflet=p.solideFonduReflet;quitteTrip=q?q->quitte:nil;voileTrip=tous.voile(e,confort);
}
#endif
-(instancetype)initAvecGPU:(id<MTLDevice>)gpu test:(BOOL)essai{
    if(!(self=[super initWithFrame:NSMakeRect(0,0,1100,690) device:gpu])) return nil;
    test=essai;limiteQA=240;departQA=0;
    dernierStageProfil=-1;partieProfil=false;toucheDemo=USHRT_MAX;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    const auto envDefi=NSProcessInfo.processInfo.environment;
#ifdef RICOCHEY_VOYAGE_VIRAGE
    campagneQA=test&&envDefi[@"RICOCHEY_QA_CAMPAGNE"]!=nil;
    if(campagneQA){
        bitume::verifier(envDefi[@"RICOCHEY_QA_HORS_ECRAN"]&&envDefi[@"RICOCHEY_QA_PROFIL"]&&
                          envDefi[@"RICOCHEY_CAPTURES"]&&!envDefi[@"RICOCHEY_QA_MESURE"],"Voyage QA hors écran isolé uniquement");
        self.frame=NSMakeRect(0,0,640,414);
        limiteQA=2000;
    }
#endif
    NSString* directionDefi=test?envDefi[@"RICOCHEY_QA_DEFI_VOLUME"]:nil;
    defiAutoriseQA=directionDefi!=nil;
    if(defiAutoriseQA){
        using D=volumecouloir::DirectionBanc;
        if([directionDefi isEqualToString:@"gauche"])defiDirectionQA=D::gauche;
        else if([directionDefi isEqualToString:@"droite"])defiDirectionQA=D::droite;
        else if([directionDefi isEqualToString:@"haut"])defiDirectionQA=D::monte;
        else if([directionDefi isEqualToString:@"bas"])defiDirectionQA=D::descend;
        else if([directionDefi isEqualToString:@"droit"])defiDirectionQA=D::ligne;
        else if([directionDefi isEqualToString:@"raccord"]){
            bitume::verifier(envDefi[@"RICOCHEY_QA_HORS_ECRAN"]!=nil,"Raccord hors écran uniquement");
            defiDirectionQA=D::combine;
            raccordVolumeQA=std::make_unique<raccordqa::Sequence>();
        }
        else bitume::verifier(false,"Direction de défi QA invalide");
        NSString* essaiDefi=envDefi[@"RICOCHEY_QA_DEFI_RECETTE"];
        if(essaiDefi){
            bitume::verifier(envDefi[@"RICOCHEY_QA_HORS_ECRAN"]&&defirecette::plan(defiDirectionQA).has_value(),
                             "Recette de défi : un des quatre virages, uniquement hors écran");
            defiRecetteQA=[essaiDefi isEqualToString:@"prise"]?1:[essaiDefi isEqualToString:@"rate"]?2:0;
            bitume::verifier(defiRecetteQA,"Recette de défi inconnue");
        }
        if(NSString* phase=envDefi[@"RICOCHEY_QA_ASCENSEUR_VOLUME"]){
            using A=ascenseurrecette::Phase;
            bitume::verifier(defiDirectionQA==D::gauche&&!defiRecetteQA,"Ascenseur isolé : défi gauche uniquement");
            if([phase isEqualToString:@"libre"])ascenseurPhaseQA=A::Libre;
            else if([phase isEqualToString:@"ferme"])ascenseurPhaseQA=A::Fermee;
            else if([phase isEqualToString:@"fermeture"])ascenseurPhaseQA=A::Fermeture;
            else bitume::verifier(false,"Phase ascenseur inconnue");
            ascenseurRecetteQA=[envDefi[@"RICOCHEY_QA_ASCENSEUR_RECETTE"] isEqualToString:@"oui"];
            if(ascenseurRecetteQA)bitume::verifier(envDefi[@"RICOCHEY_QA_HORS_ECRAN"]!=nil,"Recette ascenseur hors écran uniquement");
        }
        if(NSString* cas=envDefi[@"RICOCHEY_QA_NAVETTE_VOLUME"]){
            using N=navetterecette::Cas;
            bitume::verifier(defiDirectionQA==D::gauche&&!defiRecetteQA&&!ascenseurPhaseQA&&envDefi[@"RICOCHEY_QA_HORS_ECRAN"],
                             "Recette navette : défi gauche isolé et hors écran uniquement");
            if([cas isEqualToString:@"ouvert"])navetteVolumeQA=N::Ouvert;
            else if([cas isEqualToString:@"ferme"])navetteVolumeQA=N::Ferme;
            else if([cas isEqualToString:@"pince"])navetteVolumeQA=N::Pince;
            else bitume::verifier(false,"Recette navette inconnue");
        }
        bitume::verifier(!envDefi[@"RICOCHEY_QA_PROFIL"]&&!envDefi[@"RICOCHEY_QA_POSE"]&&
                         !envDefi[@"RICOCHEY_QA_CHOIX_VOL"],"Le défi QA est indépendant des profils et autres recettes");
        self.frame=NSMakeRect(0,0,1100,690);
        if(defiRecetteQA||ascenseurRecetteQA||navetteVolumeQA||raccordVolumeQA)self.frame=NSMakeRect(0,0,640,414);
    }
#endif
    NSString* cheminProfil=nil;
#ifdef RICOCHEY_VIRAGES_LOCAL
    recetteMenu=test&&envDefi[@"RICOCHEY_QA_MENU_VIRAGES"]!=nil;
    padSon=recetteMenu&&std::getenv("RICOCHEY_QA_PAD_SON");
    if(!test){
        auto dossier=[NSFileManager.defaultManager URLsForDirectory:NSApplicationSupportDirectory inDomains:NSUserDomainMask].firstObject;
        auto chemin=[[dossier URLByAppendingPathComponent:@"Ricochey FERRO"] URLByAppendingPathComponent:@"Profil.plist"];
        if(chemin){
            Profil lecture(chemin.path.UTF8String);
            if(lecture.lire()){
                etat.sonActif=lecture.options.son;etat.musiqueActive=lecture.options.musique;
                etat.confort=lecture.options.confort;
                etat.effets=std::lround(FRicocheyUserSettings::SfxVolume*100);
                etat.musique=std::lround(FRicocheyUserSettings::MusicVolume*100);
            }else etat.sonActif=etat.musiqueActive=false;
        }
    }
    if(padSon){
        etat.confort=std::getenv("RICOCHEY_QA_PAD_MUET")!=nullptr;
        etat.sonActif=!etat.confort;etat.musiqueActive=false;
    }
    mesureLocale=recetteMenu&&envDefi[@"RICOCHEY_QA_CADENCE"]!=nil;
    if(recetteMenu){
        const bool visible=[envDefi[@"RICOCHEY_QA_PRESENTATIONS_VIRAGES"] isEqualToString:@"oui"];
        const bool masque=envDefi[@"RICOCHEY_QA_HORS_ECRAN"]!=nil;
        bitume::verifier(!directionDefi&&(masque!=visible)&&!envDefi[@"RICOCHEY_QA_PROFIL"],"Présentation Virages incompatible");
        if(visible){
            bitume::verifier(mesureLocale&&!padSon&&!envDefi[@"RICOCHEY_CAPTURES"]&&!envDefi[@"RICOCHEY_QA_GPU_SYNC"]&&
                !envDefi[@"RICOCHEY_QA_MESURE"],"Mesure affichée sans capture, sonde PCM ni attente GPU");
            presentations=std::make_shared<PresentationsVirages>();
        }
        self.frame=NSMakeRect(0,0,640,414);
    }
#elif defined(RICOCHEY_KIT_ISOLE)
    if(!test||profilessai::verification())cheminProfil=profilessai::chemin();
#else
    if(!test){
#ifdef RICOCHEY_CANDIDAT_VOYAGE
        auto repertoire=[NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:@"Ricochey-Voyage-C1"] isDirectory:YES];
#elif defined(RICOCHEY_VOYAGE_VIRAGE) && !defined(RICOCHEY_VOYAGE_DIRECT)
        auto repertoire=[NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:@"Ricochey-Voyage-Local"] isDirectory:YES];
#else
        auto repertoire=[NSFileManager.defaultManager URLsForDirectory:NSApplicationSupportDirectory inDomains:NSUserDomainMask].firstObject;
#endif
#ifdef RICOCHEY_TRIP
        // Même dossier que celui utilisé pour le premier affichage.
        auto chemin=[[repertoire URLByAppendingPathComponent:@TRIP_NOM isDirectory:YES] URLByAppendingPathComponent:@"Profil.plist"];
#elif defined(RICOCHEY_ESSAI)
        // Réglages de l'essai seulement : le profil du jeu n'est jamais ouvert.
        auto chemin=[[repertoire URLByAppendingPathComponent:@"Ricochey Essai" isDirectory:YES] URLByAppendingPathComponent:@"Profil.plist"];
#else
        auto chemin=[[repertoire URLByAppendingPathComponent:@"Ricochey FERRO" isDirectory:YES] URLByAppendingPathComponent:@"Profil.plist"];
#endif
        if(chemin)cheminProfil=chemin.path;
    }
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    if(test){
        auto provisoire=NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_PROFIL"];
        if(provisoire){
            NSURL* fichier=[NSURL fileURLWithPath:provisoire];
            auto parent=fichier.URLByDeletingLastPathComponent;
            const auto tmp=std::filesystem::canonical("/tmp");
            const auto dossier=std::filesystem::canonical(parent.fileSystemRepresentation);
            bitume::verifier(dossier.parent_path()==tmp&&dossier.filename().string().starts_with("ricochey-profil-ui.")
                &&!std::filesystem::is_symlink(fichier.fileSystemRepresentation),
                "Le profil QA doit vivre dans un dossier temporaire d’essai");
            NSString* action=NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_ACTION"];
            demoObstacleTest=[action isEqualToString:@"demo-obstacle"];
            demoTest=demoObstacleTest||[action isEqualToString:@"demo"];
            repriseVoyageQA=[action isEqualToString:@"voyage-reprise"];
            ecritureVoyageQA=[action isEqualToString:@"voyage-ecriture"];
            choixVoyageLootQA=[action isEqualToString:@"voyage-capsules"];
            if(ecritureVoyageQA)limiteQA=3600; // Laisser le pilote atteindre le premier sas.
            profilTest=!demoTest&&!repriseVoyageQA&&!ecritureVoyageQA&&!choixVoyageLootQA&&
                ![action isEqualToString:@"croisiere"]&&![action isEqualToString:@"film"];
            cheminProfil=fichier.path;
            if(demoTest)octetsAvantDemo=[NSData dataWithContentsOfURL:fichier];
        }
    }
#endif
#endif
#ifdef RICOCHEY_VIRAGES_LOCAL
    etat.routeVoyageV3=false;etat.baremeScore=2;
#else
#if defined(RICOCHEY_VOYAGE_VIRAGE) && defined(RICOCHEY_QA) && RICOCHEY_QA
    etat.routeVoyageV3=!test||campagneQA;
#ifdef RICOCHEY_CANDIDAT_VOYAGE
    if(test&&cheminProfil&&envDefi[@"RICOCHEY_QA_HORS_ECRAN"]&&[envDefi[@"RICOCHEY_QA_ORIENTATION"] isEqualToString:@"oui"])
        etat.routeVoyageV3=true;
#endif
    if(test&&etat.routeVoyageV3)profilTest=false;
#else
    etat.routeVoyageV3=!test;
#ifdef RICOCHEY_KIT_ISOLE
    if(cheminProfil)etat.routeVoyageV3=true;
#endif
#endif
#endif
    if(etat.routeVoyageV3&&!cheminProfil)etat.natureVoyageV3=routevoyage::EtatV3::Invalide;
    if(cheminProfil){
        profil.emplace(cheminProfil.UTF8String);
        fileVoyage=dispatch_queue_create("fr.estrasse.mindball.voyage",DISPATCH_QUEUE_SERIAL);
        pointVoyage=profil->lireVoyage(voyageInvalide);
        etat.repriseVoyage=pointVoyage&&!pointVoyage->terminee()?pointVoyage->section:-1;
        if(etat.routeVoyageV3){
            const auto sauvegarde=voyagelootui::etat(*profil);
            etat.natureVoyageV3=sauvegarde.nature;etat.sasVoyageV3=sauvegarde.section;
        }
        etat.voyageNonSauve=voyageInvalide;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
        if(choixVoyageLootQA){
            etat.repriseVoyageV3=voyagelootui::choix(*profil);
            etat.proposerVoyageV3=etat.repriseVoyageV3!=-2;
        }
#endif
        if(profil&&!profil->lire())fprintf(stderr,"Mindball : profil illisible, original conservé.\n");
        if(profil){
            if(!profil->lireRecordsFerro())fprintf(stderr,"Mindball : records FERRO illisibles, original conservé.\n");
            etat.baremeScore=2;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            if(profilTest)etat.baremeScore=1;
#endif
            const auto& op=profil->options;
            etat.sonActif=op.son;etat.musiqueActive=op.musique;
            etat.confort=op.confort;etat.palette=op.palette;etat.grandHUD=op.grandHUD;
            etat.pleinEcran=op.pleinEcran;etat.difficulte=op.difficulte;etat.croisiereRapide=op.croisiereRapide;
            if(op.portrait)self.frame=NSMakeRect(0,0,690,1100);
        }
        etat.effets=std::lround(FRicocheyUserSettings::SfxVolume*100);
        etat.musique=std::lround(FRicocheyUserSettings::MusicVolume*100);
        etat.langue=FRicocheyUserSettings::LanguageIndex;
        etat.sensibilite=std::lround(FRicocheyUserSettings::Sensitivity*100);
        [self rafraichirProgression];
#if defined(RICOCHEY_QA) && RICOCHEY_QA
        if(demoTest)profilAvantDemo=profil->progression.ToCompactString();
#endif
    }
    // Même discipline que la toile de Bitume : au plus deux commandes en
    // vol sur la même file. Les textures HUD tournent sur trois entrées.
    fileImages=dispatch_semaphore_create(2);
    erreurGPU=std::make_shared<std::atomic_bool>(false);
#ifdef RICOCHEY_TRIP
    suiviTrip=std::make_shared<imagetrip::Suivi>();
    if(!profil||!profil->options.avertissement)etat.langue=FRicocheyUserSettings::LanguageIndex=avertissement::langue();
    if(profil){etat.autoDemo=profil->options.demoAuto;etat.pleineDefinition=profil->options.definition;}
#endif
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    auto env=NSProcessInfo.processInfo.environment;
    attenteGPU=test&&[env[@"RICOCHEY_QA_GPU_SYNC"] isEqualToString:@"oui"];
    sansRefletQA=test&&[env[@"RICOCHEY_QA_REFLET"] isEqualToString:@"non"];
    qualiteBasse=test&&[env[@"RICOCHEY_QA_QUALITE"] isEqualToString:@"basse"];
    if(test&&[env[@"RICOCHEY_QA_QUALITE"] isEqualToString:@"confort"])etat.confort=true;
    sansTableauQA=test&&[env[@"RICOCHEY_QA_TABLEAU"] isEqualToString:@"non"];
    sansAAQA=(test&&[env[@"RICOCHEY_QA_AA"] isEqualToString:@"non"])||qualiteBasse;
    mesureQA=test&&[env[@"RICOCHEY_QA_MESURE"] isEqualToString:@"oui"];
    if(mesureQA){
        mesureJeu=std::make_shared<MesureJeu>();
        const int n=[env[@"RICOCHEY_QA_IMAGES"] intValue];
        if(NSString* seuil=env[@"RICOCHEY_QA_CADENCE_MAX_MS"]){
            NSScanner* lecture=[NSScanner scannerWithString:seuil];
            lecture.locale=[NSLocale localeWithLocaleIdentifier:@"en_US_POSIX"];
            bitume::verifier([lecture scanDouble:&cadenceMaxQA]&&lecture.isAtEnd&&
                std::isfinite(cadenceMaxQA)&&cadenceMaxQA>0.&&cadenceMaxQA<=1000.,
                "Seuil de cadence QA invalide");
        }
        if(n>0)limiteQA=unsigned(std::clamp(n,240,6000));
        departQA=unsigned(std::clamp([env[@"RICOCHEY_QA_STAGE"] intValue]-1,0,49));
    }
    effetsTest=test&&env[@"RICOCHEY_QA_FX"]!=nil;
    fissureTest=effetsTest&&[env[@"RICOCHEY_QA_FX"] isEqualToString:@"fissure"];
    if(effetsTest)etat.confort=[env[@"RICOCHEY_QA_FX"] isEqualToString:@"confort"];
    NSString* QAouverture=test?env[@"RICOCHEY_QA_OUVERTURE_NAVETTE"]:nil;
    if(QAouverture||[env[@"RICOCHEY_QA_FILM_VRAI"] isEqualToString:@"oui"])etat.sonActif=etat.musiqueActive=false;
    if([QAouverture isEqualToString:@"confort"])etat.confort=true;
    if([QAouverture isEqualToString:@"portrait"])self.frame=NSMakeRect(0,0,440,680);
    if([QAouverture isEqualToString:@"hd"])self.frame=NSMakeRect(0,0,960,540);
    poseUnreal=test&&env[@"RICOCHEY_QA_POSE"]!=nil;
    raccordTest=test&&!poseUnreal&&[env[@"RICOCHEY_QA_RACCORD"] isEqualToString:@"oui"];
    stressArcade=test&&!poseUnreal&&[env[@"RICOCHEY_QA_STRESS_ARCADE"] isEqualToString:@"oui"];
    if(test&&env[@"RICOCHEY_QA_TRACE_ARCADE"]){
        std::ifstream f([env[@"RICOCHEY_QA_TRACE_ARCADE"] fileSystemRepresentation]);
        float x,y;int commande;
        while(f>>x>>y>>commande){
            bitume::verifier(traceArcade.size()<15000&&std::isfinite(x)&&std::isfinite(y)&&
                std::abs(x)<=1&&std::abs(y)<=1&&(commande==0||commande==1),"Commande arcade QA invalide");
            FRicocheyInputFrame in{};in.bPaddleAbsolute=true;in.bAdvance=commande!=0;in.PaddleX=x;in.PaddleY=y;
            traceArcade.push_back(in);
        }
        bitume::verifier(!traceArcade.empty()&&f.eof(),"Trace arcade QA inaccessible");
    }
    if(poseUnreal){
        niveauUnreal=std::clamp([env[@"RICOCHEY_QA_STAGE"] intValue],1,50);
        NSString* nom=env[@"RICOCHEY_QA_POSE"];
        auto s=([nom isEqualToString:@"volume-mobile-compact"]||[nom isEqualToString:@"dub-vol-compact"])?CGSizeMake(440,680):
            ([nom isEqualToString:@"chrome"]||[nom hasPrefix:@"volume-"])?CGSizeMake(1376,774):
            ([nom isEqualToString:@"cockpit-compact"]||[nom isEqualToString:@"vitrail-compact"]||[nom isEqualToString:@"objets-bonus-compact"])?CGSizeMake(440,680):
            ([nom isEqualToString:@"cockpit-paysage"]||[nom isEqualToString:@"vitrail-paysage"]||[nom isEqualToString:@"serre"]||[nom isEqualToString:@"bassin"]||[nom isEqualToString:@"atelier"]||[nom isEqualToString:@"fantome"]||[nom isEqualToString:@"objets-bonus-paysage"])?CGSizeMake(1100,690):CGSizeMake(956,440);
        const bool visions=[nom isEqualToString:@"visions"];
        rythmeMetalQA=[nom isEqualToString:@"rythme"];
        demoMetalQA=[nom isEqualToString:@"demo-continue"];
        cronus90MetalQA=[nom isEqualToString:@"demo-cronus90"];
        cronus90VideoQA=cronus90MetalQA&&[env[@"RICOCHEY_QA_VIDEO"] isEqualToString:@"oui"];
        if(cronus90MetalQA||demoMetalQA||rythmeMetalQA||visions||[nom isEqualToString:@"onde-mur"]||[nom isEqualToString:@"onde-obstacle"]||[nom isEqualToString:@"onde-porte"]){
            bitume::verifier(env[@"RICOCHEY_QA_HORS_ECRAN"]&&env[@"RICOCHEY_CAPTURES"]&&!profil,
                "La comparaison exige des captures hors écran sans profil");
            if(cronus90MetalQA){
#ifdef RICOCHEY_VOYAGE_VIRAGE
                if(cronus90VideoQA){
                    const int pasParImage=std::max(2,[env[@"RICOCHEY_QA_VIDEO_PAS"] intValue]?:24);
                    const int totalImages=std::clamp([env[@"RICOCHEY_QA_VIDEO_IMAGES"] intValue]?:360,30,900);
                    posesCronus90QA.reserve(size_t(totalImages));
                    for(int i=0;i<totalImages;++i){
                        const int tick=std::min(int(120*Partie::secondesPresentation90),1+(i+1)*pasParImage);
                        char buf[48];std::snprintf(buf,sizeof(buf),"Frame-%04d",i);
                        posesCronus90QA.push_back({tick,buf,i==(totalImages*82)/100});
                    }
                }else{
                    const bool banc=[env[@"RICOCHEY_QA_BENCH"] isEqualToString:@"oui"];
                    if(banc){
                        for(int i=0;i<120;++i){
                            posesCronus90QA.push_back({60+i*12,"",false});
                        }
                    }else{
                        posesCronus90QA={
                            {70,"Cronus90-01-baie-boost",false},
                            {396,"Cronus90-02-sas-onde",false},
                            {1265,"Cronus90-03-camera-baie",false},
                            {1631,"Cronus90-04-impact-onde",false},
                            {2200,"Cronus90-05-cloison-approche",false},
                            {5580,"Cronus90-06-cloison-breche",false},
                            {5629,"Cronus90-07-loot-collecte",false},
                            {7444,"Cronus90-08-exterieur-avant-prise",false},
                            {7445,"Cronus90-09-prise-en-main-vol",true},
                            {7565,"Cronus90-10-apres-prise-joueur",false},
                        };
                    }
                }
#else
                bitume::verifier(false,"La Démo Cronus 90 s requiert le candidat Voyage");
#endif
            }else if(demoMetalQA){
#ifdef RICOCHEY_VOYAGE_VIRAGE
                referencesDemoQA=demoqa::serie();
                for(size_t i=0;i<referencesDemoQA.size();++i){
                    capturesDemoQA.push_back({i,nullptr});
                    const char* retrait=i==0?"turbo":i==3||i==8||i==11?"navette":
                        i>=5&&i<=7?"onde":i==16?"capsule":nullptr;
                    if(retrait)capturesDemoQA.push_back({i,retrait});
                }
#else
                bitume::verifier(false,"La Démo hors écran requiert le candidat Voyage");
#endif
            }else if(rythmeMetalQA){
#ifdef RICOCHEY_VOYAGE_VIRAGE
                posesRythmeQA=rythmeqa::serie();
                bitume::verifier(!posesRythmeQA.empty()&&posesRythmeQA.size()%4==0,"Série de rythme incomplète");
#else
                bitume::verifier(false,"La recette de rythme requiert le candidat Voyage");
#endif
            }else if(visions)visionsMetalQA.emplace().plats=[env[@"RICOCHEY_QA_SOLIDES_PLATS"] isEqualToString:@"oui"];
            else ondeMetalQA.emplace().cible=[nom isEqualToString:@"onde-obstacle"]?OndeMetalQA::Obstacle:
                [nom isEqualToString:@"onde-porte"]?OndeMetalQA::Porte:OndeMetalQA::Mur;
            sansTableauQA=!demoMetalQA&&!cronus90MetalQA;
            s=CGSizeMake(1100,690);
            if(cronus90MetalQA){
                if(NSString* taille=env[@"RICOCHEY_QA_TAILLE"]){
                    int tw=0,th=0;
                    if(std::sscanf(taille.UTF8String,"%dx%d",&tw,&th)==2&&tw>=640&&th>=360&&tw<=3840&&th<=2160)
                        s=CGSizeMake(tw,th);
                }else s=CGSizeMake(1280,720);
            }
        }
        self.frame=NSMakeRect(0,0,s.width,s.height);
        self.autoResizeDrawable=NO;self.drawableSize=s;
    }
#endif
    self.delegate=self; self.preferredFramesPerSecond=60;
    if(test)self.framebufferOnly=NO;
#ifdef RICOCHEY_TRIP
    // Comme dans le jeu d'origine, l'écran reçoit les couleurs sans conversion : sur un écran à couleurs étendues, les rouges et
    // les verts sont plus vifs que sur les photos. TRIP_SRGB=1 montre exactement les couleurs des photos, pour comparer à l'œil.
    if(!test&&std::getenv("TRIP_SRGB")){auto espace=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);self.colorspace=espace;CGColorSpaceRelease(espace);}
#endif
    self.colorPixelFormat=MTLPixelFormatBGRA8Unorm_sRGB;self.depthStencilPixelFormat=MTLPixelFormatDepth32Float;
    self.clearColor=MTLClearColorMake(.002,.003,.008,1);self.clearDepth=1;
    file=[gpu newCommandQueue];
    MTLCompileOptions* optionsJeu=nil;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
#ifdef RICOCHEY_VIRAGES_LOCAL
    const bool volume=true;
#else
    const bool volume=defiAutoriseQA||(poseUnreal&&[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_POSE"] hasPrefix:@"volume-"]);
#endif
    ondeAxialeQA=test&&[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_ONDE_AXIALE"] isEqualToString:@"oui"];
    captureFrontQA=test&&NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_CAPTURE_FRONT"]!=nil;
    NSString* angleFront=NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_CAPTURE_FRONT"];
    captureParoiQA=captureFrontQA&&([angleFront isEqualToString:@"compact"]||[angleFront isEqualToString:@"lateral"]);
    porteFrontQA=-1;
    captureOuvertureQA=captureFrontQA&&[angleFront isEqualToString:@"ouverture"];
    capturePorteQA=captureOuvertureQA||(captureFrontQA&&[angleFront isEqualToString:@"porte"]);
    const bool monoQA=test&&[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_ONDE_MONO"] isEqualToString:@"oui"];
    const bool francheQA=test&&[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_ONDE_FRANCHE"] isEqualToString:@"oui"];
    NSString* vifQA=test?NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_IMPACT_VIF"]:nil;
    detailAmorceQA=vifQA!=nil;
    // L’ancienne étincelle en croix au temps zéro ne sert plus que de témoin QA.
    const bool vifQAActif=[vifQA isEqualToString:@"oui"];
    const bool transeTemoin=test&&[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_TRANSE_FORTE"] isEqualToString:@"non"];
    const bool solidesPlats=visionsMetalQA&&visionsMetalQA->plats;
    if(volume||ondeAxialeQA||monoQA||francheQA||vifQAActif||transeTemoin||solidesPlats){
        optionsJeu=[MTLCompileOptions new];
        NSMutableDictionary* macros=[NSMutableDictionary new];
        if(volume)macros[@"RICOCHEY_QA_VOLUME"]=@1;
        if(ondeAxialeQA)macros[@"RICOCHEY_QA_ONDE_AXIALE"]=@1;
        if(monoQA||ondeAxialeQA)macros[@"RICOCHEY_QA_ONDE_MONO"]=@1;
        if(francheQA)macros[@"RICOCHEY_QA_ONDE_FRANCHE"]=@1;
        if(vifQAActif)macros[@"RICOCHEY_QA_IMPACT_VIF_ON"]=@1;
        if(transeTemoin)macros[@"RICOCHEY_QA_TRANSE_TEMOIN"]=@1;
        if(solidesPlats)macros[@"RICOCHEY_QA_SOLIDES_PLATS"]=@1;
        optionsJeu.preprocessorMacros=macros;
    }
#endif
#ifdef RICOCHEY_VIRAGES_LOCAL
    virageslocal::preparer();
    const auto tJeu=virageslocal::Horloge::now();
#endif
#ifdef RICOCHEY_TRIP
    imagetrip::prechauffer(gpu); // déjà fait, d'un autre fil, au vrai lancement (LancementTrip.hpp)
    const imagetrip::Chrono chronoVue{"la vue du jeu"};
    auto jeu=imagetrip::nuanceurJeu(gpu,optionsJeu);
#else
    auto jeu=shader(gpu,@"Jeu",optionsJeu);
#endif
    echantillons=!sansAAQA&&[gpu supportsTextureSampleCount:4]?4:1;
    variantesMatiere=[gpu supportsFamily:MTLGPUFamilyApple7];
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    if(test&&[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_VARIANTES_MATIERE"] isEqualToString:@"non"])
        variantesMatiere=false;
#endif
    // Les trois matériaux couvrent l'essentiel des pixels du corridor.
    // Les shader variants écartent les chemins des autres matériaux sans
    // raccourcir ni déplacer les passages HDR, reflets, MSAA et halo.
#ifdef RICOCHEY_TRIP
    avecLieux=[jeu.functionNames containsObject:@"voileSommet"];
    if(avecLieux){
        if(optionsJeu||!imagetrip::lieux().ouvert())imagetrip::lieux().ouvrir(gpu,jeu,echantillons,variantesMatiere);
        rencontre::dessins().ouvrir(gpu,echantillons,NSProcessInfo.processInfo.environment[@"RICOCHEY_TRIP_NUANCEURS"]);
        [self poserLieu:trip::Etat{} confort:false];
    }else{
#endif
    if(variantesMatiere)for(int matiere=0;matiere<3;++matiere){
        renduMatiere[matiere]=programme(gpu,jeu,@"tunnel",@"surface",false,MTLPixelFormatRGBA16Float,echantillons,true,matiere);
        refletMatiere[matiere]=echantillons==1?renduMatiere[matiere]:
            programme(gpu,jeu,@"tunnel",@"surface",false,MTLPixelFormatRGBA16Float,1,true,matiere);
    }
    rendu=programme(gpu,jeu,@"tunnel",@"surface",false,MTLPixelFormatRGBA16Float,echantillons);
#ifdef RICOCHEY_TRIP
    }
#endif
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    if(volume)renduVolume=programme(gpu,jeu,@"tunnelVolume",@"surface",false,MTLPixelFormatRGBA16Float,echantillons);
#endif
#ifdef RICOCHEY_TRIP
    if(!avecLieux){
#endif
    transparent=programme(gpu,jeu,@"tunnel",@"surface",true,MTLPixelFormatRGBA16Float,echantillons);
    renduReflet=echantillons==1?rendu:programme(gpu,jeu,@"tunnel",@"surface",false,MTLPixelFormatRGBA16Float);
    refletTransparent=echantillons==1?transparent:programme(gpu,jeu,@"tunnel",@"surface",true,MTLPixelFormatRGBA16Float);
#ifdef RICOCHEY_TRIP
    }
#endif
    masqueObstacle=programme(gpu,jeu,@"tunnel",@"profondeurObstacle",false,MTLPixelFormatRGBA16Float,echantillons,false);
#ifdef RICOCHEY_TRIP
    perceptionTrip.preparer(gpu,jeu);
    if(!avecLieux){
    // Les obstacles ont leur propre programme : leur matière (essai/trip/Murs.metal) alourdirait celui de tout le reste.
    renduMatiere[scene::Obstacle]=programme(gpu,jeu,@"tunnel",@"surface",false,MTLPixelFormatRGBA16Float,echantillons,true,scene::Obstacle);
    refletMatiere[scene::Obstacle]=programme(gpu,jeu,@"tunnel",@"surface",false,MTLPixelFormatRGBA16Float,1,true,scene::Obstacle);
    solideFondu=programme(gpu,jeu,@"tunnel",@"surface",true,MTLPixelFormatRGBA16Float,echantillons,true,scene::Obstacle);
    solideFonduReflet=programme(gpu,jeu,@"tunnel",@"surface",true,MTLPixelFormatRGBA16Float,1,true,scene::Obstacle);
    }
    cadreVif=programme(gpu,jeu,@"tunnel",@"cadreVif",false,MTLPixelFormatRGBA16Float,echantillons);
    if([jeu.functionNames containsObject:@"objetPixel"])objetTrip=programme(gpu,jeu,@"tunnel",@"objetPixel",true,MTLPixelFormatRGBA16Float,echantillons);
#endif
    masqueReflet=echantillons==1?masqueObstacle:programme(gpu,jeu,@"tunnel",@"profondeurObstacle",false,MTLPixelFormatRGBA16Float,1,false);
#ifdef RICOCHEY_VIRAGES_LOCAL
    const auto tempsJeu=virageslocal::ms(tJeu);
    const auto tHDR=virageslocal::Horloge::now();
#endif
    surfaces=[NSMutableDictionary new];chargeur=[[MTKTextureLoader alloc] initWithDevice:gpu];
    dernierStageGPU=-1;
    auto hdr=[[NSBundle mainBundle] URLForResource:@"Neons" withExtension:@"rgba16f"];
    auto pixels=hdr?[NSData dataWithContentsOfURL:hdr]:nil;
    bitume::verifier(pixels.length>8,"Environnement HDR absent");
    uint32_t wh[2];std::memcpy(wh,pixels.bytes,sizeof wh);
    const NSUInteger w=wh[0],h=wh[1];
    bitume::verifier(w>0&&w<=8192&&h>0&&h<=4096&&pixels.length==8+w*h*8,"Environnement HDR invalide");
    auto td=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float width:w height:h mipmapped:YES];
    td.storageMode=MTLStorageModeShared;td.usage=MTLTextureUsageShaderRead;
    lumiereHDR=[gpu newTextureWithDescriptor:td];
    bitume::verifier(lumiereHDR!=nil,"Texture HDR Metal indisponible");
    [lumiereHDR replaceRegion:MTLRegionMake2D(0,0,w,h) mipmapLevel:0 withBytes:static_cast<const char*>(pixels.bytes)+8 bytesPerRow:w*8];
    auto mip=[file commandBuffer];auto charge=[mip blitCommandEncoder];
    [charge generateMipmapsForTexture:lumiereHDR];[charge endEncoding];
#ifdef RICOCHEY_TRIP
    [self surveillerMips:mip];
#endif
    [mip commit];
#ifdef RICOCHEY_VIRAGES_LOCAL
    const auto tempsHDR=virageslocal::ms(tHDR);
    const auto tComposition=virageslocal::Horloge::now();
#endif
#ifdef RICOCHEY_TRIP
    auto composition=imagetrip::nuanceurComposition(gpu,optionsJeu); // le panneau de fin arrive en fondu
    gardeTrip.preparer(gpu,composition);
#else
    auto composition=shader(gpu,@"Composition",optionsJeu);
#endif
    tableau=programme(gpu,composition,@"tableau",@"pixel",true);
    verrePanneau=programme(gpu,composition,@"tableau",@"verrePanneau",true);
    etalonnage=programme(gpu,composition,@"tableau",@"etalonner",false);
    NSError* erreurHalo=nil;halo=[gpu newComputePipelineStateWithFunction:[composition newFunctionWithName:@"halo"] error:&erreurHalo];
    if(!halo)throw std::runtime_error(erreurHalo.localizedDescription.UTF8String);
#ifdef RICOCHEY_VIRAGES_LOCAL
    if(mesureLocale)printf("PROFIL Metal shaders_pipelines %.6f hdr %.6f\n",tempsJeu+virageslocal::ms(tComposition),tempsHDR);
#endif
    auto d=[MTLDepthStencilDescriptor new];
    sansProfondeur=[gpu newDepthStencilStateWithDescriptor:d];d.depthCompareFunction=MTLCompareFunctionLess;
    verre=[gpu newDepthStencilStateWithDescriptor:d]; d.depthWriteEnabled=YES;
    profondeur=[gpu newDepthStencilStateWithDescriptor:d];
    d.depthCompareFunction=MTLCompareFunctionEqual;d.depthWriteEnabled=NO;
    profondeurEgale=[gpu newDepthStencilStateWithDescriptor:d];
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    const auto grille=monoQA||ondeAxialeQA?reliefparoi::maillage<Sommet>(16,144):reliefparoi::maillage<Sommet>();
#else
    const auto grille=reliefparoi::maillage<Sommet>();
#endif
    nbReliefParoi=grille.size();
    reliefParoi=[gpu newBufferWithBytes:grille.data() length:grille.size()*sizeof(Sommet)
                                  options:MTLResourceStorageModeShared];
    bitume::verifier(reliefParoi!=nil,"Maillage de relief indisponible");
    const auto peau=reliefparoi::maillage<Sommet>(40,160);
    nbPeauCapsule=peau.size();
    peauCapsule=[gpu newBufferWithBytes:peau.data() length:peau.size()*sizeof(Sommet)
                                options:MTLResourceStorageModeShared];
    bitume::verifier(peauCapsule!=nil,"Maillage de vision indisponible");
    const auto veine=prismefractal::maillage<Sommet>();
    nbCristauxFractals=veine.size();
    cristauxFractals=[gpu newBufferWithBytes:veine.data() length:veine.size()*sizeof(Sommet)
                                       options:MTLResourceStorageModeShared];
    bitume::verifier(cristauxFractals!=nil,"Veine fractale indisponible");
    for(int rond=0;rond<2;++rond){
        const auto gothique=transeconte::maillage<Sommet>(rond!=0);
        nbArcheConte[rond]=gothique.size();
        archeConte[rond]=[gpu newBufferWithBytes:gothique.data() length:gothique.size()*sizeof(Sommet)
                                        options:MTLResourceStorageModeShared];
        bitume::verifier(archeConte[rond]!=nil,"Maillage du conte indisponible");
    }


#ifdef RICOCHEY_TRIP
    const auto bloc=jeutrip::blocBiseaute<Sommet>();
    blocTrip=[gpu newBufferWithBytes:bloc.data() length:bloc.size()*sizeof(Sommet) options:MTLResourceStorageModeShared];
    bitume::verifier(blocTrip!=nil,"Maillage du bloc indisponible");
#endif
    NSArray* ressources=@[@"Ball",@"",@"Cylinder",@"Cone",@"Pyramid",@"Brick",@"MagnetBody",@"MagnetTips",@"Bumper",
                           @"PickupLife",@"PickupShield",@"PickupX2",@"PickupGeneric"];
    for(int i=0;i<scene::Nombre;++i){
        if(i==scene::ArcadeVitrine){
            const auto m=arcadefantome::vitrine<Sommet>();
            nb[i]=m.size();formes[i]=[gpu newBufferWithBytes:m.data() length:m.size()*sizeof(Sommet) options:MTLResourceStorageModeShared];
        }else if(i==scene::BobineAtelier||i==scene::MasselotteAtelier||i==scene::BobineAtelierLoin){
            const auto m=ateliermagnetique::maillage<Sommet>(i==scene::MasselotteAtelier,i==scene::BobineAtelierLoin);
            nb[i]=m.size();formes[i]=[gpu newBufferWithBytes:m.data() length:m.size()*sizeof(Sommet) options:MTLResourceStorageModeShared];
        }else if(i==scene::MeduseAbyssale){
            const auto m=galerievitree::meduse<Sommet>();
            nb[i]=m.size();formes[i]=[gpu newBufferWithBytes:m.data() length:m.size()*sizeof(Sommet) options:MTLResourceStorageModeShared];
        }else if(i==scene::Capsule||i==scene::Comprime||i==scene::LootPastille||i==scene::LootFiole||i==scene::LootCristal){
            const auto genre=i==scene::Capsule?loot::Gelule:i==scene::Comprime?loot::Cachet:
                i==scene::LootPastille?loot::Pastille:i==scene::LootFiole?loot::Fiole:loot::Cristal;
            const auto m=loot::maillage<Sommet>(genre);
            nb[i]=m.size();formes[i]=[gpu newBufferWithBytes:m.data() length:m.size()*sizeof(Sommet) options:MTLResourceStorageModeShared];
        }else if(i==scene::Bloc||i==scene::ArbreSerre||i==scene::FougereSerre){
            auto m=i==scene::Bloc?cube():serre::maillage<Sommet>(i==scene::FougereSerre);
            nb[i]=m.size();formes[i]=[gpu newBufferWithBytes:m.data() length:m.size()*sizeof(Sommet) options:MTLResourceStorageModeShared];
        }else{
            auto url=[[NSBundle mainBundle] URLForResource:ressources[i] withExtension:@"sommets" subdirectory:@"Maillages"];
            auto m=url?[NSData dataWithContentsOfURL:url]:nil;
            bitume::verifier(m.length && m.length%(3*sizeof(Sommet))==0,"Maillage Unreal absent ou incomplet");
            nb[i]=m.length/sizeof(Sommet);formes[i]=[gpu newBufferWithBytes:m.bytes length:m.length options:MTLResourceStorageModeShared];
            if(i==scene::Brique||i==scene::Cylindre||i==scene::Cone||i==scene::Pyramide||i==scene::Rebond){
                const auto peau=reliefsolide::densifier(static_cast<const Sommet*>(m.bytes),nb[i]);
                peaux[i]=[gpu newBufferWithBytes:peau.data() length:peau.size()*sizeof(Sommet) options:MTLResourceStorageModeShared];
                bitume::verifier(peaux[i]!=nil,"Maillage des obstacles indisponible");
            }
        }
        bitume::verifier(formes[i]!=nil,"Tampon de maillage indisponible");
    }
    const auto ferrures=cockpitmetal::maillage<Sommet>();
    nbFerruresCockpit=ferrures.size();
    ferruresCockpit=[gpu newBufferWithBytes:ferrures.data() length:nbFerruresCockpit*sizeof(Sommet)
                                  options:MTLResourceStorageModeShared];
    bitume::verifier(ferruresCockpit!=nil,"Maillage des ferrures indisponible");
    for(int f=vitrailvortex::Oeil;f<=vitrailvortex::Frequence;++f){
        const auto motif=vitrailvortex::maillage<Sommet>(vitrailvortex::Famille(f));
        nbPrismesSas[f]=motif.size();
        prismesSas[f]=[gpu newBufferWithBytes:motif.data() length:motif.size()*sizeof(Sommet)
                                       options:MTLResourceStorageModeShared];
        bitume::verifier(prismesSas[f]!=nil,"Prismes de sas indisponibles");
    }
#ifdef RICOCHEY_VIRAGES_LOCAL
    if(virageslocal::cache()){
        const auto t=virageslocal::Horloge::now();
        // Même scène de départ que V. Aucune écriture dans la partie active.
        auto support=std::make_unique<Partie>(ERicocheyBareme::Ferro);
        bitume::verifier(support->demarrer(ERicocheyRunMode::Episode1,0,1),"Matériaux du parcours absents");
        scene::Scene apercu;
        apercu.construire(*support,640,414,etat.palette,etat.confort);
        for(const auto& nom:apercu.textures)[self charger:[NSString stringWithUTF8String:nom.c_str()]];
        if(mesureLocale)printf("PROFIL pretextures %.6f\n",virageslocal::ms(t));
    }
#endif
#ifdef RICOCHEY_ESSAI
    auto verreTaille=shader(gpu,@"Semis");
    cristaux.creer(gpu,[&](NSString* s,NSString* f,NSUInteger e){
        return programme(gpu,verreTaille,s,f,true,MTLPixelFormatRGBA16Float,e);
    },echantillons,formes[scene::Bille],nb[scene::Bille]);
#endif
    position=CGPointMake(.5,.5);
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    if(!defiAutoriseQA&&!(test&&std::getenv("RICOCHEY_QA_HORS_ECRAN"))
#ifdef RICOCHEY_VOYAGE_VIRAGE
       &&!campagneQA
#endif
#ifdef RICOCHEY_VIRAGES_LOCAL
       &&!recetteMenu
#endif
    )
#endif
#ifdef RICOCHEY_VOYAGE_DIRECT
    if(!test)
#endif
#ifdef RICOCHEY_TRIP
    // La fenêtre cachée des essais ne fait pas de bruit ; et rien ne sonne avant que l'avertissement soit passé (VueTrip.mm).
    if(!std::getenv("TRIP_CACHEE")&&![self avertissementDu])
#endif
    audio=son::ouvrir();
    [self appliquerAudio];
    return self;
}
#ifdef RICOCHEY_VOYAGE_DIRECT
// Un seul contrôle borné du titre, sans simuler d'entrée ni ouvrir une partie.
-(BOOL)verifierDemarrage{
    if(!test||profil||audio||self.window)return NO;
    self.paused=YES;
    etat.routeVoyageV3=true;
    for(unsigned i=0;i<4;++i)[self drawInMTKView:self];
    return images==4&&etat.ecran==ui::Ecran::Titre&&!profil&&!partieProfil&&!erreurGPU->load();
}
#endif
#ifdef RICOCHEY_TRIP
#include "essai/trip/Poses.mm"
#endif
#ifdef RICOCHEY_ESSAI
#include "essai/Vue.mm"
#endif
#ifdef RICOCHEY_TRIP
#include "essai/trip/VueTrip.mm"
#endif
#ifdef RICOCHEY_KIT_ISOLE
// Deux lancements indépendants sur un domicile jetable. Le rendu reste
// hors écran et la sauvegarde suit le même chemin que le jeu interactif.
-(void)verifierProfilQA:(BOOL)reprise {
    using A=ui::Action;using E=ui::Ecran;using R=routevoyage::Action;
    using profilessai::exiger;
    exiger(test&&profil&&!audio&&!self.window&&etat.ecran==E::Titre,"Titre isolé absent");
    self.paused=YES;
    for(int i=0;i<4;++i)[self drawInMTKView:self];
    exiger(images==4&&etat.porteVoyage().principale==(reprise?R::ReprendreCapsules:R::CreerCapsules),
           "État initial du Voyage inattendu");
    if(!reprise){
        [self agir:{A::Options}];[self agir:{A::Confort}];[self agir:{A::SonActif,0}];
        [self agir:{A::Retour}];
    }
    exiger(etat.confort&&!etat.sonActif,"Réglages de test absents");
    [self agir:etat.confirmerVol()];
    exiger(etat.ecran==E::Jeu&&partie.pointVoyageLoot()&&partie.etat().Stage==int(reprise),"Départ ou reprise invalide");
    if(reprise){
        exiger(partie.sauvegardeVoyage()==partie.pointVoyageLoot()->reprise,"Point V3 différent après reprise");
        [self drawInMTKView:self];
    }else{
        // Regrouper les pas pour limiter le nombre d'images Metal.
        for(int i=0;i<6&&partie.etat().Stage==0;++i){
            reste=5.;[self drawInMTKView:self];
        }
    }
    bool erreur=false;
    auto lu=profil->lireVoyageLoot(erreur);
    exiger(!erreur&&lu&&lu==partie.pointVoyageLoot()&&lu->reprise.section==1&&partie.etat().Stage==1,
           "Point du deuxième sas absent");
    [self agir:{A::Pause}];exiger(etat.ecran==E::Pause,"Pause absente");
    [self agir:{A::Reprendre}];exiger(etat.ecran==E::Jeu,"Reprise absente");
    [self agir:{A::Menu}];
    if(!reprise){
        [self agir:{A::Infini}];[self drawInMTKView:self];
        exiger(partieProfil&&etat.ecran==E::Jeu&&partie.etat().Mode==ERicocheyRunMode::Infinite,"Infini absent");
        [self agir:{A::Menu}];
        exiger(profil->lireVoyageLoot(erreur)==lu&&!erreur,"Point remplacé par Infini");
    }
    [self fermerPartie];
    exiger(etat.ecran==E::Titre&&!erreurGPU->load(),"Retour au titre incomplet");
    printf("PASS Metal %s %s S2 score=%d vies=%d pas=%lld images=%u Confort=1 son=0 menu=1 fenêtre=0\n",
           self.device.name.UTF8String,reprise?"reprise":"création",lu->reprise.score,lu->reprise.vies,
           (long long)lu->reprise.tick,images);
}
#endif
-(void)dealloc{son::fermer();}
-(BOOL)isFlipped{return YES;}
-(BOOL)acceptsFirstResponder{return YES;}
-(void)updateTrackingAreas{
    [super updateTrackingAreas];
    for(NSTrackingArea* t in self.trackingAreas)[self removeTrackingArea:t];
    [self addTrackingArea:[[NSTrackingArea alloc] initWithRect:NSZeroRect options:NSTrackingMouseMoved|NSTrackingInVisibleRect|NSTrackingActiveInKeyWindow owner:self userInfo:nil]];
}
-(void)mettreSouris:(NSEvent*)e{
#ifdef RICOCHEY_TRIP
    if(partie.enTrip()&&etat.ecran==ui::Ecran::Jeu){viseeRelativeTrip=false;appuisTrip.annuler();}
#endif
#ifdef RICOCHEY_VIRAGES_LOCAL
    if(virages)virages->stick=false;
#endif
    auto p=[self convertPoint:e.locationInWindow fromView:nil];
    position=CGPointMake(p.x/std::max(1.,self.bounds.size.width),p.y/std::max(1.,self.bounds.size.height));
    manetteActive=NO;lisse={};
}
-(BOOL)gesteAttract {
    const BOOL actif=attract.geste(CACurrentMediaTime());
    if(actif){
        etat.demo=false;etat.ecran=ui::Ecran::Titre;
        partieProfil=false;reste=0;dernierStageProfil=-1;effetsVisuels={};
        etat.avance=etat.boost=false;[self entreesClavierRelachees];
        manetteActive=NO;lisse={};
    }
    return actif;
}
-(BOOL)prendreEnMainDemo {
    // Prise en main à tout instant sans saut d'état (au sol ou en vol) :
    // conserve exactement l'état simulation, les effets et le flux audio continu.
    if(!etat.demo||!attract.prendreEnMain(CACurrentMediaTime()))return NO;
    partie.prendreEnMainPresentation();
    realisateurDemo.cockpit(partie.etat().Tick);
    const auto [cx,cy]=Partie::curseurDepuisRaquette(partie.etat().Paddle,1.0,1.0);
    position=CGPointMake(cx,cy);
    manetteActive=NO;lisse={};
    etat.demo=false;etat.ecran=ui::Ecran::Jeu;
    [self entreesClavierRelachees];
    return YES;
}
-(void)perdrePremierPlan{
#ifdef RICOCHEY_TRIP
    etat.attenteTitre=0;
#endif
    menu.relacher();
    // Perdre le focus (notifications, autre fenêtre) n'est pas quitter
    // un vol demandé explicitement. La démo d'attente reste annulable.
    if(!attract.presentation())[self gesteAttract];
#ifdef RICOCHEY_VIRAGES_LOCAL
    if(virages){etat.ecran=ui::Ecran::Pause;virages->silence();bloquePad=true;}
#endif
#ifdef RICOCHEY_TRIP
    // Personne devant l'écran : l'essai se met en pause. Pas pendant le passage en plein écran, où macOS
    // peut retirer un instant le premier plan à la fenêtre.
    if(partie.enTrip()){
        entreeTrip=journal::Cause::PremierPlan;
        const bool enJeu=etat.ecran==ui::Ecran::Jeu;
        if(enJeu&&!basculePleinEcran)[self pauserTrip];
        if(!enJeu||etat.ecran==ui::Ecran::Jeu){if(auto* c=journal::carnet())c->s.premierPlanPerdu(CACurrentMediaTime());[self journalArret];}
    }
#endif
    [self entreesClavierRelachees];
    toucheDemo=USHRT_MAX;sourisReperee=false;
}
-(void)demarrerAttract:(int)stage {
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    if(demoObstacleTest)stage=4;
#endif
    if(!partie.demarrer(ERicocheyRunMode::Episode1,stage,etat.difficulte)){
        [self gesteAttract];return;
    }
    partieProfil=false;dernierStageProfil=-1;
    partie.fenetre(self.bounds.size.width,self.bounds.size.height);
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    if(demoObstacleTest){
        const float entree=partie.stage().Gates[0].Z;
        partie.poseQA(entree+partie.focale()-34.f,1000,0,139);
    }
#endif
    etat.ecran=ui::Ecran::Jeu;etat.demo=true;effetsVisuels={};
    etat.nouveauRecord=false;reste=0;
    [self entreesClavierRelachees];lisse={};
}
-(void)demarrerPresentation {
    if(!attract.lancerPresentation(CACurrentMediaTime()))return;
    // La mise en scène fixe son gabarit d'après la fenêtre à son départ.
    partie.fenetre(self.bounds.size.width,self.bounds.size.height);
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    const bool bandeAnnonce=test&&NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_OUVERTURE_NAVETTE"]!=nil;
    const bool okDemo=bandeAnnonce?partie.demarrerPresentationMiseEnSceneQA():
                      demoMetalQA?partie.demarrerPresentation(etat.difficulte,etat.croisiereRapide):
                      partie.demarrerPresentation90(etat.difficulte,etat.croisiereRapide);
    if(!okDemo){
#else
    if(!partie.demarrerPresentation90(etat.difficulte,etat.croisiereRapide)){
#endif
        [self gesteAttract];return;
    }
    etat.baremeScore=int(partie.bareme());
    retourSansEcritureDemo=true;
    etat.mode=int(ERicocheyRunMode::Infinite);
    realisateurDemo.nouveau();
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    plansDemoQA=0;dernierPlanDemoQA=-1;debutPlanDemoQA=0;
#endif
    partieProfil=false;dernierStageProfil=-1;
    etat.ecran=ui::Ecran::Jeu;etat.demo=true;effetsVisuels={};
    etat.nouveauRecord=false;reste=0;
    [self entreesClavierRelachees];lisse={};
    son::lancer();
}
-(void)mouseMoved:(NSEvent*)e{
#ifdef RICOCHEY_TRIP
    etat.attenteTitre=0;
#endif
    const auto p=[self convertPoint:e.locationInWindow fromView:nil];
    if(!sourisReperee||std::abs(p.x-derniereSouris.x)>4||std::abs(p.y-derniereSouris.y)>4){
        derniereSouris=p;sourisReperee=true;if(!attract.presentation())[self gesteAttract];
    }
    [self mettreSouris:e];
}
-(void)mouseDragged:(NSEvent*)e{
    if(attract.presentation())return;
    if(![self gesteAttract])[self mettreSouris:e];
}
-(void)rightMouseDragged:(NSEvent*)e{
    if(attract.presentation())return;
    if(![self gesteAttract])[self mettreSouris:e];
}
-(void)otherMouseDown:(NSEvent*)e{
    if(attract.presentation())return;
    [self gesteAttract];
}
-(void)scrollWheel:(NSEvent*)e{
#ifdef RICOCHEY_TRIP
    etat.attenteTitre=0;
    if(etat.demoTrip){[self accueilTrip];return;}
#endif
    if(attract.presentation())return;
    if(![self gesteAttract])[super scrollWheel:e];
}
-(void)entreesClavierRelachees {
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    defiServiceQA=false;
#ifdef RICOCHEY_VIRAGES_LOCAL
    impulsionLocale=false;
#endif
#endif
    avance=boost=lance=avanceTouche=boostTouche=left=right=haut=bas=NO;
#ifdef RICOCHEY_TRIP
    appuisTrip.annuler();
#endif
}
-(void)routerManette:(EntreePadMac)p active:(BOOL)active {
    using E=ui::Ecran;using A=ui::Action;
    manetteAvance=manetteBoost=NO;
    brut=active?p.axe:FVector2D{};
    brut.X=std::clamp(brut.X,-1.,1.);
    brut.Y=std::clamp(brut.Y,-1.,1.);
#ifdef RICOCHEY_TRIP
    // Le stick sert aussi à naviguer dans la pause. Pour le jeu, chaque
    // commande déjà tenue attend son propre relâchement, comme sous XInput.
    const bool suspendre=!active||etat.ecran!=E::Jeu||(p.menu&&!anciennePause);
    retenirAvancePad=p.avanceBis&&(suspendre||retenirAvancePad);
    retenirBoostPad=p.boostBis&&(suspendre||retenirBoostPad);
    retenirViseePad=FRicocheyGamepadControls::HasDirectionalIntent(p.axe)&&(suspendre||retenirViseePad);
    if(etat.ecran==E::Jeu&&retenirViseePad){manetteActive=NO;brut={};lisse={};}
    const bool servicePad=p.avanceBis&&!ancienneAvancePad&&!retenirAvancePad;
    ancienneAvancePad=p.avanceBis;
#endif
    const bool visee=FRicocheyGamepadControls::HasDirectionalIntent(brut);
    const bool lorsAction=p.avanceBis||p.boostBis;
    const bool a=p.a&&!ancienConfirme,b=p.b&&!ancienRetour,
               pause=p.menu&&!anciennePause, action=lorsAction&&!ancienneActionPad,
               debutVisee=visee&&!ancienneVisee;
    int direction=ui::Etat::directionVol(brut.X,brut.Y);
    // Le stick doit repasser sous 40 % avant de pouvoir se répéter dans le
    // même sens ; ne pas retrigger si l'axe oscille autour de 55 %.
    if(!direction&&std::max(std::abs(brut.X),std::abs(brut.Y))>.40)
        direction=ancienneDirection;
    const bool naviguer=direction&&direction!=ancienneDirection;
    ancienConfirme=p.a;ancienRetour=p.b;anciennePause=p.menu;
    ancienneActionPad=lorsAction;ancienneVisee=visee;ancienneDirection=direction;
#ifdef RICOCHEY_VIRAGES_LOCAL
    const bool y=p.y&&!ancienY;ancienY=p.y;
    if(!active){bloquePad=true;if(virages)virages->relacher();}
    if(active&&(virages||(y&&etat.ecran==E::Titre&&!etat.demo))){
        auto commande=[&](NSString* k,unsigned short code){
            [self keyDown:[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0
                timestamp:CACurrentMediaTime() windowNumber:self.window.windowNumber context:nil
                characters:k charactersIgnoringModifiers:k isARepeat:NO keyCode:code]];
        };
        if(y){if(virages)commande(@"t",17);else commande(@"v",9);bloquePad=true;return;}
        if(pause){commande(@"\033",53);bloquePad=true;return;}
        if(virages->perdu()&&a){commande(@"r",15);bloquePad=true;return;}
        if(bloquePad&&!p.a&&!p.b&&!lorsAction&&!p.menu)bloquePad=false;
        if(!bloquePad&&etat.ecran==E::Jeu)virages->pad(brut.X,brut.Y,p.a||p.avanceBis,p.b||p.boostBis);
        return;
    }
#endif
    if(!p.a)retenirA=false;
    if(!p.b)retenirB=false;
    if(!active){
        retenirA=p.a;retenirB=p.b;
        manetteActive=NO;lisse={};
        return;
    }
#ifdef RICOCHEY_TRIP
    if(b||pause||a)entreeTrip=journal::Cause::Manette;
    if(a||b||pause||action||naviguer||debutVisee){
        etat.attenteTitre=0;
        if(etat.demoTrip){retenirA|=p.a;retenirB|=p.b;[self accueilTrip];return;}
    }
#endif
    const E depart=etat.ecran;
    if(depart!=E::Jeu){
        retenirA|=p.a;retenirB|=p.b;
    }
    if(etat.demo){
        // En Démo pilotée : A/action prend la main sans saut d'état ; B/Menu revient au titre.
        if(attract.presentation()){
            if(b||pause){retenirA|=p.a;retenirB|=p.b;[self gesteAttract];}
            else if(a||action){retenirA|=p.a;[self prendreEnMainDemo];}
            return;
        }
        const bool quitter=a||b||pause||action||naviguer||debutVisee;
        if(quitter){
            retenirA|=p.a;retenirB|=p.b;
            [self gesteAttract];
        }
        return;
    }
    if(depart==E::Jeu){
        if(pause){
            retenirA|=p.a;retenirB|=p.b;
            [self agir:{A::Pause}];return;
        }
#ifdef RICOCHEY_TRIP
        if(a&&[self clicSortieTrip]){
            retenirA=true;retenirAvancePad=p.avanceBis;retenirBoostPad=p.boostBis;
            retenirViseePad|=visee;manetteActive=NO;brut={};lisse={};
            return;
        }
        // Une impulsion lue entre deux pas de la simulation reste disponible,
        // comme un clic ou Espace. Elle ne prolonge pas l'accélération.
        if(partie.enTrip()&&((a&&!retenirA)||servicePad))lance=YES;
#endif
        if(visee)manetteActive=YES;
#ifdef RICOCHEY_TRIP
        if(visee)appuisTrip.annuler();
        manetteAvance=(p.avanceBis&&!retenirAvancePad)||(p.a&&!retenirA);
        manetteBoost=(p.boostBis&&!retenirBoostPad)||(p.b&&!retenirB);
#else
        manetteAvance=p.avanceBis||(p.a&&!retenirA);
        manetteBoost=p.boostBis||(p.b&&!retenirB);
#endif
        return;
    }
#ifdef RICOCHEY_TRIP
    if(etat.avertissement){[self manetteAvertissement:naviguer?direction:0 valider:a retour:b||pause];return;}
#endif
#ifdef RICOCHEY_TRIP
    // La fin : un appui parti juste avant ne relance rien, comme à la souris (clicFinTrip).
    if((a||b)&&partie.enTrip()&&depart==E::Fin&&CACurrentMediaTime()-finTrip<=.45)return;
#endif
    if(b||(pause&&depart==E::Pause)){
        menu.effacerFocus();
        if(depart==E::Pause)[self agir:{A::Reprendre}];
        else if(depart!=E::Titre)[self agir:{A::Retour}];
        return;
    }
    if(naviguer){
        // Le choix de vol déjà affiché sert de point d'ancrage au premier
        // mouvement, pour que droite/bas avance réellement d'une case.
        if(depart==E::Titre&&menu.confirmerFocus(depart).action==A::Aucune)
            menu.tabuler(depart,1,etat.vol);
        menu.tabuler(depart,direction,etat.vol);
        if(depart==E::Titre){
            const auto focus=menu.confirmerFocus(depart).action;
            if(focus==A::Infini)etat.orienterVol(1);
            else if(focus==A::Arcade||focus==A::NouveauVoyage)etat.orienterVol(-1);
        }
    }
    if(a){
        const auto choix=menu.confirmerFocus(depart);
        if(choix.action!=A::Aucune)[self agir:choix];
        else if(depart==E::Titre)[self agir:etat.confirmerVol()];
        else if(depart==E::Pause)[self agir:{A::Reprendre}];
#ifdef RICOCHEY_TRIP
        else if(partie.enTrip()&&depart==E::Fin)[self agir:{A::Rejouer}];
#endif
    }
}
-(void)mettreManette {
    GCController* nouvelle=nil;
    for(GCController* c in GCController.controllers)if(c.extendedGamepad){nouvelle=c;break;}
    const bool branchement=nouvelle!=manette;
    manette=nouvelle;
    auto pad=manette.extendedGamepad;
    if(!pad){[self routerManette:{} active:NO];return;}
    auto axe=[](float x){const float v=std::abs(x);return v>.05f?std::copysign((v-.05f)/.95f,x):0.f;};
    EntreePadMac source;
    source.axe={axe(pad.leftThumbstick.xAxis.value)+axe(pad.rightThumbstick.xAxis.value)+pad.dpad.xAxis.value,
                axe(pad.leftThumbstick.yAxis.value)+axe(pad.rightThumbstick.yAxis.value)+pad.dpad.yAxis.value};
#ifdef RICOCHEY_VIRAGES_LOCAL
    source.y=pad.buttonY.isPressed;
#endif
    source.a=pad.buttonA.isPressed;
    source.b=pad.buttonB.isPressed;
    source.menu=pad.buttonMenu.isPressed;
    source.avanceBis=pad.rightShoulder.isPressed||pad.rightTrigger.value>.5f;
    source.boostBis=pad.buttonX.isPressed||pad.leftShoulder.isPressed||pad.leftTrigger.value>.5f;
    [self routerManette:source active:!branchement&&self.window.isKeyWindow&&!self.window.attachedSheet];
}
-(BOOL)pleinEcranInitial{return etat.pleinEcran;}
-(void)transitionPleinEcran {basculePleinEcran=YES;}
-(void)pleinEcranEchoue {
    basculePleinEcran=NO;
    orientationApresPleinEcran=0;
    etat.pleinEcran=(self.window.styleMask&NSWindowStyleMaskFullScreen)!=0;
    [self enregistrerProfil];
}
-(void)pleinEcranReel:(BOOL)plein {
    basculePleinEcran=NO;
    etat.pleinEcran=plein;
    if(!plein&&orientationApresPleinEcran){
        const BOOL portrait=orientationApresPleinEcran==1;
        orientationApresPleinEcran=0;
        [self dimensionnerFenetre:portrait];
    }
    [self enregistrerProfil];
}
-(void)dimensionnerFenetre:(BOOL)portrait {
    NSWindow* win=self.window;
    NSScreen* ecran=win.screen?:NSScreen.mainScreen;
    if(!win||!ecran)return;
    const NSRect visible=ecran.visibleFrame;
    const auto taille=self.bounds.size;
    if(portrait&&taille.width>taille.height)cadreLarge=win.frame;
    if(!portrait&&!NSIsEmptyRect(cadreLarge)&&NSContainsRect(visible,cadreLarge)){
        const auto restaure=[win contentRectForFrameRect:cadreLarge].size;
        if(restaure.width>restaure.height){
            const auto min=formatfenetre::ajuster({400.,330.},{restaure.width,restaure.height});
            win.contentMinSize=NSMakeSize(min.largeur,min.hauteur);
            [win setFrame:cadreLarge display:YES];
            return;
        }
    }
    // Limiter la zone de contenu, en comptant la barre de titre dans le cadre.
    const NSRect disponible=[win contentRectForFrameRect:NSInsetRect(visible,10.,10.)];
    const auto cible=formatfenetre::proposer({taille.width,taille.height},
        {disponible.size.width,disponible.size.height},portrait);
    if(cible.contenu.largeur<2.||cible.contenu.hauteur<2.)return;
    win.contentMinSize=NSMakeSize(cible.minimum.largeur,cible.minimum.hauteur);
    NSRect cadre=[win frameRectForContentRect:NSMakeRect(0.,0.,cible.contenu.largeur,cible.contenu.hauteur)];
    const auto place=formatfenetre::centrer({NSMinX(visible),NSMinY(visible)},
        {NSWidth(visible),NSHeight(visible)},{NSWidth(cadre),NSHeight(cadre)});
    cadre.origin=NSMakePoint(place.x,place.y);
    [win setFrame:cadre display:YES];
}
-(void)appliquerAudio {
    FRicocheyUserSettings::SfxVolume=etat.effets/100.f;
    FRicocheyUserSettings::MusicVolume=etat.musique/100.f;
    FRicocheyUserSettings::Sensitivity=etat.sensibilite/100.f;
    FRicocheyUserSettings::LanguageIndex=etat.langue;
    son::volumes(etat.sonActif?FRicocheyUserSettings::SfxVolume:0,
                 etat.musiqueActive?FRicocheyUserSettings::MusicVolume:0);
}
-(void)rafraichirProgression {
    if(!profil)return;
    const auto& scores=etat.baremeScore==2?profil->recordsFerro:profil->progression;
    for(int i=0;i<5;++i)etat.records[i]=scores.BestScore(ERicocheyRunMode(i));
    for(int i=0;i<3;++i){
        const auto mode=ERicocheyRunMode(i);
        etat.termines[i]=std::max(profil->progression.HighestStageCleared(mode),
                                 profil->recordsFerro.HighestStageCleared(mode));
    }
}
-(void)enregistrerProfil {
    if(!profil||profil->corrompu())return;
#ifdef RICOCHEY_TRIP
    const int averti=profil->options.avertissement; // la vue n'en a pas de copie
#endif
    profil->options={etat.sonActif,etat.musiqueActive,etat.confort,etat.palette,
        etat.grandHUD,self.bounds.size.height>self.bounds.size.width,etat.pleinEcran,etat.difficulte,etat.croisiereRapide};
#ifdef RICOCHEY_TRIP
    profil->options.avertissement=averti;
    profil->options.demoAuto=etat.autoDemo;profil->options.definition=etat.pleineDefinition;
#endif
    if(!profil->sauver())fprintf(stderr,"Mindball : sauvegarde non écrite.\n");
}
-(void)enregistrerPointVoyage{
    if(etat.routeVoyageV3&&partie.pointVoyageLoot()){
        if(etat.demo||!profil)return;
        if(!profil->sauverVoyageLoot(*partie.pointVoyageLoot()))etat.voyageNonSauve=true;
        const auto sauvegarde=voyagelootui::etat(*profil);
        etat.natureVoyageV3=sauvegarde.nature;etat.sasVoyageV3=sauvegarde.section;
        return; // le codec V1/V2 ne reçoit aucun point V3
    }
    bool ecritureAutorisee=!test;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    if(choixVoyageLootQA&&partie.pointVoyageLootQA()){
        if(!test||etat.demo||!profil)return;
        const auto& point=*partie.pointVoyageLootQA();
        if(profil->sauverVoyageLootQA(point)){
            etat.repriseVoyageV3=point.reprise.section;
            etat.proposerVoyageV3=!point.reprise.terminee();
        }else fprintf(stderr,"Mindball : point de l’essai capsules non écrit.\n");
        return; // ne jamais transmettre ce point au codec V1/V2
    }
    ecritureAutorisee|=ecritureVoyageQA;
#endif
    if(!ecritureAutorisee||etat.demo||!partie.voyageLong()||!profil||!fileVoyage||voyageInvalide)return;
    const auto point=partie.sauvegardeVoyage();
    const auto fichier=profil->destination();
    pointVoyage=point;
    etat.repriseVoyage=point.terminee()?-1:point.section;
    __weak Jeu* vue=self;
    dispatch_async(fileVoyage,^{
        const Profil cible(fichier);
        if(cible.sauverVoyage(point))return;
        dispatch_async(dispatch_get_main_queue(),^{
            Jeu* jeu=vue;
            if(jeu)jeu->etat.voyageNonSauve=true;
            fprintf(stderr,"Mindball : point de Voyage non écrit.\n");
        });
    });
}
-(void)terminerPartie:(BOOL)victoire{
    if(partie.voyageLong()&&victoire)[self enregistrerPointVoyage];
    if(!profil||!partieProfil)return;
    auto mode=partie.etat().Mode;
    const int score=partie.etat().Score;
    const bool ferro=partie.bareme()==ERicocheyBareme::Ferro;
    auto& records=ferro?profil->recordsFerro:profil->progression;
    if(victoire)records.RegisterStageClear(mode,partie.etat().Stage,score);
    etat.nouveauRecord=records.RegisterRunEnd(mode,score);
    if(ferro&&!profil->sauverRecordsFerro())fprintf(stderr,"Mindball : records FERRO non écrits.\n");
    partieProfil=false;
    [self rafraichirProgression];[self enregistrerProfil];
}
-(void)fermerPartie{
    if(fileVoyage)dispatch_sync(fileVoyage,^{});
    if(etat.demo||partie.arcade()||(retourSansEcritureDemo&&etat.ecran==ui::Ecran::Titre))return;
    if(partieProfil)[self terminerPartie:NO];
    else [self enregistrerProfil];
}
-(void)commencer:(int)stage {
    if([self gesteAttract])return;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    if((!test||profilTest)&&!etat.disponible())return;
#else
    if(!test&&!etat.disponible())return;
#endif
    const auto mode=ERicocheyRunMode(etat.mode);
    if(stage<0)stage=profil?std::max(stageReprise(profil->progression,mode),
                                    stageReprise(profil->recordsFerro,mode)):0;
    bool nouveauBareme=true;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    nouveauBareme=!profilTest;
#endif
    partie=Partie{nouveauBareme?ERicocheyBareme::Ferro:ERicocheyBareme::Oracle};
    etat.baremeScore=int(partie.bareme());
    [self rafraichirProgression];
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    const bool recetteMusique=test&&mode==ERicocheyRunMode::Infinite&&
        [NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_MUSIQUE_INFINI"] isEqualToString:@"oui"];
    const bool recetteFantome=test&&mode==ERicocheyRunMode::Infinite&&
        [NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_FANTOME_VOL"] isEqualToString:@"oui"];
    if(!(captureOuvertureQA&&mode==ERicocheyRunMode::Infinite?partie.demarrerInfiniQA(7,0,etat.difficulte):
         recetteFantome?partie.demarrerInfiniQA(27,16,etat.difficulte):
         recetteMusique?partie.demarrerInfiniQA(2,0,etat.difficulte):
                        partie.demarrer(mode,stage,etat.difficulte)))return;
#else
    if(!partie.demarrer(mode,stage,etat.difficulte))return;
#endif
    if(mode==ERicocheyRunMode::Infinite)partie.croisiereRapide(etat.croisiereRapide);
    retourSansEcritureDemo=false;
    dernierStageProfil=partie.etat().Stage;partieProfil=bool(profil);etat.nouveauRecord=false;effetsVisuels={};
    partie.fenetre(self.bounds.size.width,self.bounds.size.height);
    [self entreesClavierRelachees]; lisse={};etat.ecran=ui::Ecran::Jeu;reste=0;
    son::lancer();
}
-(void)commencerVoyageNeuf:(BOOL)neuf {
    if([self gesteAttract])return;
    bool voyageLong=!test;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    if(test&&(repriseVoyageQA||ecritureVoyageQA||choixVoyageLootQA||[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_VOYAGE_LONG"] isEqualToString:@"oui"]||
              [NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_CHOIX_VOL"] isEqualToString:@"voyage"]))voyageLong=true;
#endif
    const bool reprendre=voyageLong&&!neuf&&pointVoyage&&!pointVoyage->terminee();
    partie=Partie{ERicocheyBareme::Ferro};
    if(!(voyageLong?(reprendre?partie.reprendreVoyage(*pointVoyage):partie.demarrerVoyage()):partie.demarrerArcade()))return;
    etat.baremeScore=int(partie.bareme());
    [self rafraichirProgression];
    partie.croisiereRapide(voyageLong&&etat.croisiereRapide);
    if(voyageLong&&!reprendre&&neuf)[self enregistrerPointVoyage];
    if(voyageLong&&test)printf("VOYAGE LONG : %d sections, %.2f km à vitesse normale.\n",partie.nbStages(),partie.longueurVoyage()/100000.);
    partieProfil=false;dernierStageProfil=-1;etat.nouveauRecord=false;effetsVisuels={};
    partie.fenetre(self.bounds.size.width,self.bounds.size.height);
    [self entreesClavierRelachees];lisse={};etat.ecran=ui::Ecran::Jeu;reste=0;
    son::lancer();
}
-(void)commencerArcade{[self commencerVoyageNeuf:NO];}
-(void)confirmerNouveauVoyage{
    if(test||!pointVoyage||pointVoyage->terminee()){[self commencerVoyageNeuf:YES];return;}
    if(self.window.attachedSheet)return;
    const int l=etat.langue;
    auto al=verreui::confirmation(
        l==1?@"Start a new Journey?":l==2?@"¿Empezar un viaje nuevo?":@"Commencer un nouveau Voyage ?",
        l==1?@"This replaces the current Journey checkpoint.":
        l==2?@"Esto reemplaza el punto de guardado del viaje.":@"Le point de reprise actuel sera remplacé.",
        l==1?@"Keep my Journey":l==2?@"Conservar mi viaje":@"Garder mon Voyage",
        l==1?@"Start over":l==2?@"Empezar de nuevo":@"Recommencer",
        etat.confort||NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceTransparency);
    __weak Jeu* vue=self;
    [al beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse r){
        if(r==NSAlertSecondButtonReturn)[vue commencerVoyageNeuf:YES];
    }];
}
-(void)lireEtatVoyageCapsules{
    const auto etatDisque=voyagelootui::etat(*profil);
    etat.natureVoyageV3=etatDisque.nature;etat.sasVoyageV3=etatDisque.section;
}
-(void)entrerVoyageCapsules{
    [self lireEtatVoyageCapsules];
    etat.vol=ui::Vol::Voyage;etat.baremeScore=int(partie.bareme());
    partie.croisiereRapide(etat.croisiereRapide);
    partieProfil=false;dernierStageProfil=-1;etat.nouveauRecord=false;effetsVisuels={};
    partie.fenetre(self.bounds.size.width,self.bounds.size.height);
    [self entreesClavierRelachees];lisse={};etat.ecran=ui::Ecran::Jeu;reste=0;
    son::lancer();
}
-(void)confirmerRejeuVoyageCapsules{
    if(self.window.attachedSheet||!profil||etat.ecran!=ui::Ecran::Titre)return;
    bool invalide=false;
    const auto termine=profil->lireVoyageLoot(invalide);
    if(invalide||!termine||!termine->reprise.terminee()){[self lireEtatVoyageCapsules];return;}
    const int l=etat.langue;
    auto dialogue=verreui::confirmation(
        l==1?@"Start a new Journey?":l==2?@"¿Empezar un viaje nuevo?":@"Commencer un nouveau Voyage ?",
        l==1?@"Your completed Journey will be archived. Your older Journey is not changed.":
        l==2?@"Se archivará el viaje terminado. Tu viaje anterior no cambiará.":
        @"Le Voyage terminé sera archivé. Ton ancien Voyage reste intact.",
        l==1?@"Cancel":l==2?@"Cancelar":@"Annuler",
        l==1?@"New Journey":l==2?@"Nuevo viaje":@"Nouveau Voyage",
        etat.confort||NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceTransparency);
    __weak Jeu* vue=self;
    [dialogue beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse reponse){
        if(reponse!=NSAlertSecondButtonReturn)return;
        Jeu* jeu=vue;
        if(!jeu||!jeu->profil||jeu->etat.ecran!=ui::Ecran::Titre)return;
        uint64 graine=0;arc4random_buf(&graine,sizeof(graine));
        if(voyagelootui::recommencer(*jeu->profil,jeu->partie,*termine,true,graine))
            [jeu entrerVoyageCapsules];
        else{
            [jeu lireEtatVoyageCapsules];
            jeu->etat.voyageNonSauve=true;
        }
    }];
}
-(void)choisirVoyage:(routevoyage::Action)choix{
    using R=routevoyage::Action;using E=ui::Ecran;
    if(!etat.routeVoyageV3||!profil||etat.ecran!=E::Titre)return;
    if(fileVoyage)dispatch_sync(fileVoyage,^{});
    pointVoyage=profil->lireVoyage(voyageInvalide);
    etat.repriseVoyage=pointVoyage&&!pointVoyage->terminee()?pointVoyage->section:-1;
    [self lireEtatVoyageCapsules];
    if(!routevoyage::autorise(etat.porteVoyage(),choix))return;
    if(choix==R::ReprendreAncien){[self commencerArcade];return;}
    if(choix==R::RecommencerCapsules){[self confirmerRejeuVoyageCapsules];return;}
    uint64 graine=0;arc4random_buf(&graine,sizeof(graine));
#if defined(RICOCHEY_VOYAGE_VIRAGE) && defined(RICOCHEY_QA) && RICOCHEY_QA
    if(campagneQA)graine=0x5ba9df300001ULL;
#elif defined(RICOCHEY_KIT_ISOLE)
    if(test)graine=0x5ba9df300001ULL;
#endif
    if(!voyagelootui::lancer(*profil,partie,choix==R::CreerCapsules?-1:etat.sasVoyageV3,graine)){
        [self lireEtatVoyageCapsules];etat.voyageNonSauve=true;return;
    }
    [self entrerVoyageCapsules];
}
-(void)agir:(ui::Clic)c{
    using A=ui::Action;using E=ui::Ecran;
    if(c.action==A::Aucune)return;
    if([self gesteAttract])return;
    son::interface(ERicocheyStinger::UiClick);
    bool reglage=false;
#ifdef RICOCHEY_TRIP
    if(partie.enTrip()){
        etat.attenteTitre=0;
        if(etat.demoTrip||c.action==A::Menu){[self accueilTrip];return;}
        if(etat.ecran==E::Titre){
            if(c.action==A::Jouer||c.action==A::Arcade||c.action==A::Infini||c.action==A::NouveauVoyage||c.action==A::Demonstration){
                etat.demoTrip=c.action==A::Demonstration;
                [self lancerTrip];return;
            }
            if(c.action==A::Quitter){[NSApp terminate:nil];return;}
        }
        if(c.action==A::Options){etat.aideEnPause=etat.ecran==E::Pause;etat.onglet=0;etat.ecran=E::Options;return;}
        if(etat.aideEnPause&&(c.action==A::Difficulte||c.action==A::CroisiereRapide))
            jeutrip::presenter(false,c.action==A::Difficulte?c.valeur:etat.difficulte,c.action==A::CroisiereRapide?c.valeur:etat.croisiereRapide);
        if(c.action==A::Onglet){etat.onglet=c.valeur;return;}
        if(c.action==A::Definition){etat.pleineDefinition=c.valeur;[self enregistrerProfil];return;}
        if(c.action==A::AutoDemo){etat.autoDemo=c.valeur;[self enregistrerProfil];return;}
    }
#endif
    switch(c.action){
        case A::Mode:etat.mode=c.valeur;break;
        case A::Jouer:
            if(c.valeur>=1&&c.valeur<=3)etat.mode=c.valeur-1;
            [self commencer:-1];break;
        case A::Infini:
            if(!etat.infini)break;
            etat.vol=ui::Vol::Infini;etat.mode=int(ERicocheyRunMode::Infinite);[self commencer:-1];break;
        case A::Demonstration:if(etat.ecran==E::Titre)[self demarrerPresentation];break;
        case A::Arcade:etat.vol=ui::Vol::Voyage;
            if(etat.routeVoyageV3)[self choisirVoyage:static_cast<routevoyage::Action>(c.valeur)];
            else [self commencerArcade];break;
        case A::VoyageV3:
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            if(test&&choixVoyageLootQA&&etat.ecran==E::Titre&&etat.proposerVoyageV3&&profil){
                if(voyagelootui::lancer(*profil,partie,c.valeur,arc4random())){
                    etat.vol=ui::Vol::Voyage;etat.baremeScore=int(partie.bareme());
                    partieProfil=false;dernierStageProfil=-1;etat.nouveauRecord=false;effetsVisuels={};
                    partie.fenetre(self.bounds.size.width,self.bounds.size.height);
                    [self entreesClavierRelachees];lisse={};etat.ecran=E::Jeu;reste=0;
                    son::lancer();
                }else{
                    etat.repriseVoyageV3=voyagelootui::choix(*profil);
                    etat.proposerVoyageV3=etat.repriseVoyageV3!=-2;
                }
            }
#endif
            break;
        case A::NouveauVoyage:etat.vol=ui::Vol::Voyage;
            if(etat.routeVoyageV3)[self choisirVoyage:static_cast<routevoyage::Action>(c.valeur)];
            else [self confirmerNouveauVoyage];break;
        case A::CarteJouer:etat.mode=int(ERicocheyRunMode::Episode1);[self commencer:c.valeur];break;
        case A::Carte:etat.ecran=E::Carte;break;
        case A::Options:etat.ecran=E::Options;break;
        case A::Aide:etat.aideEnPause=etat.ecran==E::Pause;etat.ecran=E::Aide;break;
        case A::MiseAJour:
#if !defined(RICOCHEY_KIT_ISOLE) && !defined(RICOCHEY_STORE_PREFLIGHT) && !defined(RICOCHEY_VIRAGES_LOCAL) && (!defined(RICOCHEY_VOYAGE_VIRAGE) || defined(RICOCHEY_VOYAGE_DIRECT))
#ifndef RICOCHEY_ESSAI
            if(!test&&(etat.ecran==E::Titre||etat.ecran==E::Options))miseajour::ouvrir(self.window,etat.langue);
#endif
#endif
            break;
        case A::Retour:
            if(etat.aideEnPause){etat.aideEnPause=false;etat.ecran=E::Pause;break;}
            [[fallthrough]];
        case A::Menu:
#ifdef RICOCHEY_TRIP
            if(partie.enTrip()){[self accueilTrip];break;}
#endif
#ifdef RICOCHEY_ESSAI
            if(partie.essai()){[self lancerEssai:0];break;}
#endif
            etat.aideEnPause=false;[self terminerPartie:NO];etat.ecran=E::Titre;etat.baremeScore=2;
            [self rafraichirProgression];[self entreesClavierRelachees];break;
        case A::Pause:
#ifdef RICOCHEY_TRIP
            if(partie.enTrip()){[self pauserTrip];break;}
#endif
            etat.ecran=E::Pause;[self entreesClavierRelachees];break;
        case A::Reprendre:
#ifdef RICOCHEY_TRIP
            if([self reprendreOuvertureTrip])break;
#endif
            etat.ecran=E::Jeu;break;
        case A::Rejouer:
#ifdef RICOCHEY_TRIP
            if(partie.enTrip()){[self lancerTrip];break;}
#endif
            if(etat.routeVoyageV3&&partie.pointVoyageLoot()){
                const bool perdu=etat.ecran==E::Fin;
                [self agir:{A::Menu}];
                [self choisirVoyage:perdu?routevoyage::Action::ReprendreCapsules:routevoyage::Action::RecommencerCapsules];
                break;
            }
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            if(choixVoyageLootQA&&partie.pointVoyageLootQA()){
                [self agir:{A::Menu}];break;
            }
#endif
            if(partie.voyageLong()||(partie.arcade()&&etat.ecran==E::Victoire))[self commencerArcade];
            else if(etat.ecran==E::Victoire)[self commencer:0];
            else{partie.rejouer();effetsVisuels={};[self entreesClavierRelachees];reste=0;
                 dernierStageProfil=partie.etat().Stage;partieProfil=bool(profil)&&!partie.arcade();
                 etat.nouveauRecord=false;etat.ecran=E::Jeu;son::lancer();}
            break;
        case A::Difficulte:etat.difficulte=c.valeur;reglage=true;break;
        case A::CroisiereRapide:etat.croisiereRapide=c.valeur==1;reglage=true;break;
        case A::Effets:etat.effets=c.valeur;reglage=true;break;
        case A::Musique:etat.musique=c.valeur;reglage=true;break;
        case A::SonActif:etat.sonActif=c.valeur!=0;reglage=true;break;
        case A::MusiqueActive:etat.musiqueActive=c.valeur!=0;reglage=true;break;
        case A::Sensibilite:etat.sensibilite=c.valeur;reglage=true;break;
        case A::Confort:etat.confort=!etat.confort;reglage=true;break;
#ifdef RICOCHEY_TRIP
        case A::Avertissement:reglage=[self choisirAvertissement:c.valeur];break;
#endif
        case A::Palette:etat.palette=!etat.palette;reglage=true;break;
        case A::GrandHUD:etat.grandHUD=!etat.grandHUD;reglage=true;break;
        case A::Langue:etat.langue=c.valeur;reglage=true;break;
        case A::PleinEcran:
            if(!basculePleinEcran){basculePleinEcran=YES;[self.window toggleFullScreen:nil];}
            break;
        case A::Orientation:{
            if(basculePleinEcran)break;
            const auto s=self.bounds.size;
            const BOOL portrait=s.width>=s.height;
            if(self.window.styleMask&NSWindowStyleMaskFullScreen){
                orientationApresPleinEcran=portrait?1:2;
                basculePleinEcran=YES;
                [self.window toggleFullScreen:nil];
            }else{[self dimensionnerFenetre:portrait];reglage=true;}
            break;
        }
        default:break;
    }
    [self appliquerAudio];
    if(reglage)[self enregistrerProfil];
}
-(void)mouseDown:(NSEvent*)e{
#ifdef RICOCHEY_TRIP
    etat.attenteTitre=0;
    if(etat.demoTrip){[self accueilTrip];return;}
#endif
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    if(defiAutoriseQA){[self mettreSouris:e];avance=YES;return;}
#endif

    if(attract.presentation()){
        [self prendreEnMainDemo]; // clic gauche en démo : prise en main immédiate sans saut
        return;
    }
    if([self gesteAttract])return; // clic principal volontaire : revenir au titre
    menu.effacerFocus();
    [self mettreSouris:e];
#ifdef RICOCHEY_TRIP
    entreeTrip=journal::Cause::Souris;
    if([self clicFinTrip:e]||[self clicSortieTrip])return;
#endif
    const auto p=[self convertPoint:e.locationInWindow fromView:nil];
    auto c=menu.presser(p.x,p.y);
    if(c.action!=ui::Action::Aucune){[self agir:c];return;}
    if(etat.ecran==ui::Ecran::Jeu)avance=lance=YES;
}
-(void)mouseUp:(NSEvent*)e{menu.relacher();avance=NO;}
-(void)rightMouseDown:(NSEvent*)e{
#ifdef RICOCHEY_TRIP
    if(etat.demoTrip){[self accueilTrip];return;}
#endif
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    if(defiAutoriseQA){[self mettreSouris:e];defiServiceQA=true;return;}
#endif
    if(attract.presentation())return;
    if(![self gesteAttract])boost=YES;
}
-(void)rightMouseUp:(NSEvent*)e{
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    if(defiAutoriseQA)defiServiceQA=false;
#endif
    boost=NO;
}
-(void)keyDown:(NSEvent*)e{
#ifdef RICOCHEY_TRIP
    entreeTrip=journal::Cause::Touche;
#endif
#if defined(RICOCHEY_QA) && RICOCHEY_QA
#ifdef RICOCHEY_VIRAGES_LOCAL
    if(!e.isARepeat&&!(e.modifierFlags&(NSEventModifierFlagCommand|NSEventModifierFlagControl|NSEventModifierFlagOption))){
        auto k=e.charactersIgnoringModifiers.lowercaseString;
        if(!defiAutoriseQA&&etat.ecran==ui::Ecran::Titre&&[k isEqualToString:@"v"]){
            [self gesteAttract];
            virages=std::make_unique<virageslocal::Session>(recetteMenu);
            defiDirectionQA=volumecouloir::DirectionBanc::combine;
            defiQA=virages->course.instance();defiAutoriseQA=true;
            bloquePad=true;
            [self entreesClavierRelachees];position=CGPointMake(.5,.5);defiTempsQA=0.;
            bitume::verifier(partie.demarrer(ERicocheyRunMode::Episode1,0,1),"Matériaux du tunnel indisponibles");
            etat.ecran=ui::Ecran::Jeu;partieProfil=false;effetsVisuels={};
            return;
        }
        if(virages&&[k isEqualToString:@"t"]){
            defiQA.reset();virages.reset();defiAutoriseQA=false;
            [self entreesClavierRelachees];defiTempsQA=0.;
            etat.ecran=ui::Ecran::Titre;[self gesteAttract];retourMenu=true;
            return;
        }
        if(virages&&[k isEqualToString:@"r"]){
            if(virages->reprendre()){
                defiQA=virages->course.instance();defiTempsQA=0.;etat.ecran=ui::Ecran::Jeu;
                [self entreesClavierRelachees];position=CGPointMake(.5,.5);
            }
            return;
        }
    }
#endif
    if(defiAutoriseQA&&!(e.modifierFlags&(NSEventModifierFlagCommand|NSEventModifierFlagControl|NSEventModifierFlagOption))){
        switch(e.keyCode){
            case 53:
                if(!e.isARepeat){
                    etat.ecran=etat.ecran==ui::Ecran::Pause?ui::Ecran::Jeu:ui::Ecran::Pause;
#ifdef RICOCHEY_VIRAGES_LOCAL
                    if(virages){virages->silence();bloquePad=true;}
#endif
                    [self entreesClavierRelachees];avance=NO;defiTempsQA=0.;
                }return;
            case 36:case 76:
#ifdef RICOCHEY_VIRAGES_LOCAL
                if(virages&&!e.isARepeat&&etat.ecran==ui::Ecran::Jeu)impulsionLocale=true;
#endif
                defiServiceQA=true;return;
            case 49:avanceTouche=YES;return;
            case 123:left=YES;return;
            case 124:right=YES;return;
            case 125:bas=YES;return;
            case 126:haut=YES;return;
            default:
                if(!e.isARepeat&&[e.charactersIgnoringModifiers.lowercaseString isEqualToString:@"r"]){
                    if(raccordVolumeQA){
                        if(!raccordVolumeQA->perdu())return;
                        raccordVolumeQA->reprendre();
                        defiQA=raccordVolumeQA->course.instance();
                    }else defiQA.reset();
#ifdef RICOCHEY_VIRAGES_LOCAL
                    if(virages){virages->silence();bloquePad=true;}
#endif
                    [self entreesClavierRelachees];avance=NO;defiTempsQA=0.;
                }return;
        }
    }
#endif
    if(attract.presentation()){
        if(e.modifierFlags&(NSEventModifierFlagCommand|NSEventModifierFlagControl|NSEventModifierFlagOption)){
            [super keyDown:e];return; // raccourcis macOS inchangés
        }
        if(e.isARepeat)return;
        if(e.keyCode==53){
            [self gesteAttract];toucheDemo=e.keyCode;
            return;
        }
        auto k=e.charactersIgnoringModifiers.lowercaseString;
        if([k isEqualToString:@"k"]){qualiteBasse=!qualiteBasse;return;}
        // Prise en main à tout instant sans saut d'état (Entrée, Espace, Q, S, flèches).
        if(e.keyCode==36||e.keyCode==76){[self prendreEnMainDemo];return;}
        if(e.keyCode==49||[k isEqualToString:@"q"]){
            [self prendreEnMainDemo];avanceTouche=YES;lance=YES;return;
        }
        if([k isEqualToString:@"s"]){[self prendreEnMainDemo];boostTouche=YES;return;}
        if(e.keyCode==123){[self prendreEnMainDemo];left=YES;return;}
        if(e.keyCode==124){[self prendreEnMainDemo];right=YES;return;}
        if(e.keyCode==125){[self prendreEnMainDemo];bas=YES;return;}
        if(e.keyCode==126){[self prendreEnMainDemo];haut=YES;return;}
        return;
    }
    if(e.keyCode==toucheDemo&&e.isARepeat)return;
    if([self gesteAttract]){
        toucheDemo=e.keyCode;
        if(!e.isARepeat&&[e.charactersIgnoringModifiers.lowercaseString isEqualToString:@"u"])
            [self agir:{ui::Action::MiseAJour}];
        return;
    }
    using E=ui::Ecran;using A=ui::Action;
    const auto mod=e.modifierFlags;
    // Raccourcis système/fenêtre non interceptés. Les contrôles natifs
    // d'une feuille de confirmation gardent leur boucle clavier.
    if(mod&(NSEventModifierFlagCommand|NSEventModifierFlagControl|NSEventModifierFlagOption)||
       self.window.attachedSheet){[super keyDown:e];return;}
#ifdef RICOCHEY_TRIP
    if(partie.enTrip()&&e.isARepeat)return; // les commandes maintenues sont lues au pas fixe
    if(etat.avertissement){[self toucheAvertissement:e];return;}
    etat.attenteTitre=0;
    if(etat.demoTrip){[self accueilTrip];return;}
    if(partie.enTrip()&&(etat.ecran==E::Titre||etat.ecran==E::Options)){
        const bool titre=etat.ecran==E::Titre;
        if(e.keyCode==53){if(!titre)[self agir:{A::Retour}];return;}
        if(e.keyCode==36||e.keyCode==76||e.keyCode==49){
            auto focus=menu.confirmerFocus(etat.ecran);
            if(focus.action==A::Aucune&&titre)focus={A::Jouer};
            [self agir:focus];return;
        }
        if(e.keyCode==48||e.keyCode>=123){
            const int sens=e.keyCode==123||e.keyCode==126||(e.keyCode==48&&(mod&NSEventModifierFlagShift))?-1:1;
            if(titre&&sens>0&&menu.confirmerFocus(E::Titre).action==A::Aucune)menu.tabuler(E::Titre,1,etat.vol);
            menu.tabuler(etat.ecran,sens,etat.vol);
        }
        return;
    }
#endif
    auto activerFocus=[&](){
        const auto choix=menu.confirmerFocus(etat.ecran);
        if(choix.action==A::Aucune)return false;
        [self agir:choix];return true;
    };
#ifdef RICOCHEY_TRIP
    [self codeTrip:e];
#endif
    // Le premier geste du stick après une flèche repart du neutre,
    // sans reprendre le mouvement laissé en mémoire avant le clavier.
    using F=jeutrip::Fleches;
    const auto fleche=[&](F::Sens sens){
        manetteActive=NO;lisse={};
#ifdef RICOCHEY_TRIP
        if(partie.enTrip())appuisTrip.noter(sens);
#else
        (void)sens;
#endif
    };
    switch(e.keyCode){
        case 48: // Tab / Maj+Tab, uniquement dans les écrans de commande.
            if(!e.isARepeat)menu.tabuler(etat.ecran,mod&NSEventModifierFlagShift?-1:1,etat.vol);
            break;
        case 53:
            menu.effacerFocus();
            if(etat.ecran==E::Jeu) [self agir:{ui::Action::Pause}];
            else if(etat.ecran==E::Pause) [self agir:{ui::Action::Reprendre}];
            else if(etat.ecran==E::Aide) [self agir:{ui::Action::Retour}];
#ifdef RICOCHEY_TRIP
            else if(partie.enTrip()){} // l'essai n'a pas d'écran titre : le panneau de fin reste
#endif
            else etat.ecran=E::Titre;
            break;
        case 36:case 76:
            if(!e.isARepeat&&!activerFocus()&&etat.ecran==E::Titre) [self agir:etat.confirmerVol()];
            break;
        case 49:
#ifdef RICOCHEY_TRIP
            if([self clicSortieTrip])break;
#endif
            if(etat.ecran==E::Jeu){avanceTouche|=1u;if(!e.isARepeat)lance=YES;}
            else if(!e.isARepeat)activerFocus();
            break;
        case 123:
            if(etat.ecran==E::Titre){menu.effacerFocus();etat.orienterVol(-1);}
            else if(etat.ecran==E::Jeu){left=YES;fleche(F::Gauche);}
            break;
        case 124:
            if(etat.ecran==E::Titre){menu.effacerFocus();etat.orienterVol(1);}
            else if(etat.ecran==E::Jeu){right=YES;fleche(F::Droite);}
            break;
        case 125:
            if(etat.ecran==E::Titre){menu.effacerFocus();etat.orienterVol(1);}
            else if(etat.ecran==E::Jeu){bas=YES;fleche(F::Bas);}
            break;
        case 126:
            if(etat.ecran==E::Titre){menu.effacerFocus();etat.orienterVol(-1);}
            else if(etat.ecran==E::Jeu){haut=YES;fleche(F::Haut);}
            break;
        default: {
            auto k=e.charactersIgnoringModifiers.lowercaseString;
#ifdef RICOCHEY_TRIP
            if([self toucheTrip:e])break;
#endif
#ifdef RICOCHEY_ESSAI
            if([self toucheEssai:e])break;
#endif
            if([k isEqualToString:@"q"]&&etat.ecran==E::Jeu){avanceTouche|=2u;if(!e.isARepeat)lance=YES;}
            else if([k isEqualToString:@"s"]&&etat.ecran==E::Jeu)boostTouche=YES;
            else if([k isEqualToString:@"k"]&&!e.isARepeat)qualiteBasse=!qualiteBasse;
            else if([k isEqualToString:@"d"]){if(!e.isARepeat)[self agir:{ui::Action::Orientation}];}
            else if([k isEqualToString:@"u"]&&!e.isARepeat)[self agir:{ui::Action::MiseAJour}];
            else [super keyDown:e];break;
        }
    }
}
-(void)keyUp:(NSEvent*)e{
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    if(defiAutoriseQA&&(e.keyCode==36||e.keyCode==76)){defiServiceQA=false;return;}
#endif
    if(e.keyCode==toucheDemo){toucheDemo=USHRT_MAX;return;}
    auto k=e.charactersIgnoringModifiers.lowercaseString;
    if(e.keyCode==49)avanceTouche&=~1u;
    else if([k isEqualToString:@"q"])avanceTouche&=~2u;
    else if([k isEqualToString:@"s"])boostTouche=NO;
    else if(e.keyCode==123)left=NO;
    else if(e.keyCode==124)right=NO;
    else if(e.keyCode==125)bas=NO;
    else if(e.keyCode==126)haut=NO;
    else [super keyUp:e];
}
-(void)mtkView:(MTKView*)v drawableSizeWillChange:(CGSize)s{
    (void)s;
    // Le rendu prend toujours les nouvelles dimensions, la simulation ne
    // change de gabarit qu'en choisissant un nouveau vol, jamais à un rebond.
    if(!formatfenetre::figeMonde(etat.ecran>=ui::Ecran::Jeu,etat.aideEnPause))
        partie.fenetre(v.bounds.size.width,v.bounds.size.height);
#ifdef RICOCHEY_TRIP
    // L'essai démarre en fenêtre puis passe en plein écran : tant que la
    // première boule attend sur la vitre, le couloir prend le nouveau format.
    else if(partie.enTrip()&&partie.etat().bBallStuck&&partie.etat().Volleys==0&&
            trip::courant().phase==trip::Phase::Sobre&&trip::courant().rates==0&&trip::courant().voyages==0)
        partie.fenetre(v.bounds.size.width,v.bounds.size.height);
#endif
}
-(NSArray<id<MTLTexture>>*)charger:(NSString*)nom{
    if(nom.length==0) nom=@"riveted_steel";
    if(surfaces[nom])return surfaces[nom];
    NSMutableArray<id<MTLTexture>>* cartes=[NSMutableArray new];
    for(NSString* genre in @[@"BC",@"N"]){
        NSString* fichier=[NSString stringWithFormat:@"T_%@_%@",nom,genre];
        auto url=[[NSBundle mainBundle] URLForResource:fichier withExtension:@"png" subdirectory:@"Surfaces"];
        bitume::verifier(url!=nil,"Texture absente : "+std::string(fichier.UTF8String));
        auto texture=[chargeur newTextureWithContentsOfURL:url options:@{
            MTKTextureLoaderOptionSRGB:@([genre isEqualToString:@"BC"]),MTKTextureLoaderOptionGenerateMipmaps:@YES} error:nil];
        bitume::verifier(texture!=nil,"Texture illisible : "+std::string(fichier.UTF8String));
        [cartes addObject:texture];
    }
    NSString* masque=[NSString stringWithFormat:@"T_%@_ORME",nom];
    auto url=[[NSBundle mainBundle] URLForResource:masque withExtension:@"rgba" subdirectory:@"Surfaces"];
    auto pixels=url?[NSData dataWithContentsOfURL:url]:nil;
    constexpr NSUInteger w=512;
    bitume::verifier(pixels.length==w*w*4,"Masque ORME absent ou incomplet");
    auto d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
        width:w height:w mipmapped:YES];
    d.storageMode=MTLStorageModeShared;d.usage=MTLTextureUsageShaderRead;
    auto orme=[self.device newTextureWithDescriptor:d];
    bitume::verifier(orme!=nil,"Texture ORME indisponible");
    [orme replaceRegion:MTLRegionMake2D(0,0,w,w) mipmapLevel:0 withBytes:pixels.bytes bytesPerRow:w*4];
    auto mip=[file commandBuffer];auto blit=[mip blitCommandEncoder];
    [blit generateMipmapsForTexture:orme];[blit endEncoding];
#ifdef RICOCHEY_TRIP
    [self surveillerMips:mip];chargeeTrip=CACurrentMediaTime();
#endif
    [mip commit];
    [cartes addObject:orme];
    surfaces[nom]=cartes;
    return cartes;
}
#ifdef RICOCHEY_TRIP
#include "essai/trip/Journal.mm"
#include "essai/trip/Solidite.mm"
-(void)drawInMTKView:(MTKView*)v{
    if(test){[self dessinerImageTrip:v];return;}
    // Une erreur sortie d'ici traverserait macOS et fermerait le jeu sans un mot.
    try{[self dessinerImageTrip:v];}catch(const std::exception& e){[self arreterTrip:e.what()];}
}
-(void)dessinerImageTrip:(MTKView*)v{
#else
-(void)drawInMTKView:(MTKView*)v{
#endif
#ifdef RICOCHEY_VIRAGES_LOCAL
    if(presentations){
        try{
            if(finMesurePlanifiee)return;
            // AppKit peut demander un dessin avant la première notification
            // de visibilité. Aucun pas, drawable ou compteur avant celle-ci.
            if(!(self.window.occlusionState&NSWindowOcclusionStateVisible)){
                const auto t=CACurrentMediaTime();
                if(!presentations->premiereDemande)presentations->premiereDemande=t;
                if(!images&&t-presentations->premiereDemande<5.)return;
                fprintf(stderr,"Fenêtre non visible à la soumission %u\n",images);
                exit(98);
            }
            if(!presentations->visible.load()){
                // Surface neutre avant la séquence. Ne pas initialiser le vol,
                // les textures ni le compteur du menu tant que Metal n'a pas
                // confirmé une première présentation. Journaliser chaque essai.
                const auto serie=presentations;
                const double t=CACurrentMediaTime();
                if(!serie->departAmorce)serie->departAmorce=t;
                if(t-serie->departAmorce>5.){fprintf(stderr,"Amorce Metal sans présentation\n");exit(98);}
                if(serie->enAttente.load())return;
                id<CAMetalDrawable> initial=self.currentDrawable;
                if(!initial)return;
                auto pass=[MTLRenderPassDescriptor renderPassDescriptor];
                pass.colorAttachments[0].texture=initial.texture;
                pass.colorAttachments[0].loadAction=MTLLoadActionClear;
                pass.colorAttachments[0].clearColor=MTLClearColorMake(.002,.003,.008,1);
                pass.colorAttachments[0].storeAction=MTLStoreActionStore;
                auto cmd=[file commandBuffer];
                auto enc=[cmd renderCommandEncoderWithDescriptor:pass];
                bitume::verifier(enc!=nil,"Amorce Metal impossible");
                [enc endEncoding];
                const auto numero=++serie->amorces;
                serie->enAttente.store(true);
                [initial addPresentedHandler:^(id<MTLDrawable> ecran){
                    const double v=ecran.presentedTime;
                    printf("AMORCE %u %.9f %.9f\n",numero,t,v);fflush(stdout);
                    if(std::isfinite(v)&&v>=t)serie->visible.store(true);
                    serie->enAttente.store(false);
                }];
                [cmd presentDrawable:initial];[cmd commit];
                return;
            }
            if(!images)printf("VISIBILITE amorces=%u attente_ms=%.3f\n",presentations->amorces,
                1000*(CACurrentMediaTime()-presentations->departAmorce));
            [self dessinerViragesOuJeu:v];
        }catch(const std::exception& e){
            fprintf(stderr,"Présentation %u interrompue : %s\n",images,e.what());
            exit(99);
        }
        return;
    }
    [self dessinerViragesOuJeu:v];
}
-(void)dessinerViragesOuJeu:(MTKView*)v{
#endif
    using E=ui::Ecran;
    @autoreleasepool {
#ifdef RICOCHEY_VIRAGES_LOCAL
        const double debutLocal=mesureLocale?CACurrentMediaTime():0.;
        unsigned pasLocal=0;
#endif
        if(finMesurePlanifiee)return;
#ifdef RICOCHEY_TRIP
        // Une image perdue ne ferme plus le jeu : on redessine tout ce qui était gardé et l'on continue.
        if(partie.enTrip()&&(!test||imagetrip::panneEssai())){if(![self reprendreApresPanne])return;}
        else
#endif
        if(erreurGPU->load())throw std::runtime_error("La file de rendu Metal a échoué.");
#if defined(RICOCHEY_QA) && RICOCHEY_QA
        const bool horsEcran=test&&std::getenv("RICOCHEY_QA_HORS_ECRAN")!=nullptr;
#elif defined(RICOCHEY_VOYAGE_DIRECT)
        const bool horsEcran=test;
#else
        constexpr bool horsEcran=false;
#endif
        auto a=self.bounds.size;
        if(a.width<1||a.height<1)return;
        id<CAMetalDrawable> drawable=nil;
        id<MTLTexture> sortieQA=nil;
        MTLRenderPassDescriptor* pass=nil;
        if(horsEcran){
            unsigned echelle=2;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            if(ondeMetalQA||visionsMetalQA||rythmeMetalQA||demoMetalQA||cronus90MetalQA)echelle=1;
#endif
            const auto largeur=NSUInteger(a.width*echelle),hauteur=NSUInteger(a.height*echelle);
            if(!couleurQAHorsEcran||couleurQAHorsEcran.width!=largeur||couleurQAHorsEcran.height!=hauteur){
                auto d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm_sRGB
                                width:largeur height:hauteur mipmapped:NO];
                d.usage=MTLTextureUsageRenderTarget; d.storageMode=MTLStorageModePrivate;
                couleurQAHorsEcran=[self.device newTextureWithDescriptor:d];
                d.pixelFormat=MTLPixelFormatDepth32Float;
                profondeurQAHorsEcran=[self.device newTextureWithDescriptor:d];
            }
            sortieQA=couleurQAHorsEcran;
            pass=[MTLRenderPassDescriptor renderPassDescriptor];
            pass.colorAttachments[0].texture=sortieQA;
            pass.colorAttachments[0].loadAction=MTLLoadActionClear;
            pass.colorAttachments[0].storeAction=MTLStoreActionStore;
            pass.colorAttachments[0].clearColor=MTLClearColorMake(.002,.003,.008,1);
            pass.depthAttachment.texture=profondeurQAHorsEcran;
            pass.depthAttachment.clearDepth=1;
            pass.depthAttachment.loadAction=MTLLoadActionClear;
            pass.depthAttachment.storeAction=MTLStoreActionDontCare;
        }else{
            drawable=self.currentDrawable;pass=self.currentRenderPassDescriptor;
            if(!pass||!drawable){
#ifdef RICOCHEY_VIRAGES_LOCAL
                if(presentations)++presentations->indisponibles;
#endif
                return;
            }
            sortieQA=drawable.texture;
        }
        if(dispatch_semaphore_wait(fileImages,DISPATCH_TIME_NOW)!=0){
            if(mesureQA)++mesureJeu->filePleine;
#ifdef RICOCHEY_VIRAGES_LOCAL
            if(presentations)++presentations->pleines;
#endif
#ifdef RICOCHEY_TRIP
            if(auto* c=journal::carnet())++c->s.sautees;
#endif
            return;
        }
        // Jusqu’au commit, une exception (texture absente, erreur d’encodage…)
        // n’aura aucun rappel Metal pour rendre la place à la file.
        struct ReservationImage {
            dispatch_semaphore_t file;
            ~ReservationImage(){if(file)dispatch_semaphore_signal(file);}
        } reservationImage{fileImages};
        auto t=CACurrentMediaTime();
        const double dt=ancien?std::min(t-ancien,.1):0;ancien=t;
#ifdef RICOCHEY_TRIP
        if(partie.enTrip()){[self suivreCadence];[self suivreFlecheTrip];}
#endif
#if defined(RICOCHEY_QA) && RICOCHEY_QA
#ifdef RICOCHEY_VIRAGES_LOCAL
        if(!test){
            if(!self.window.isKeyWindow)[self entreesClavierRelachees];
            [self mettreManette];
        }
        if(recetteMenu&&(images==2||(virages&&virages->arrivee()))){
            const bool lancer=images==2;
            bitume::verifier(!lancer||(etat.ecran==E::Titre&&!virages&&!profil),"Titre initial absent");
            NSString* lettre=lancer?@"v":@"t";
            if(padSon){
                if(!lancer)bitume::verifier(virages->sons==27,"Nombre de sons");
                [self routerManette:{.y=true} active:YES];[self routerManette:{} active:YES];
                if(!lancer){
                    bitume::verifier(!virageslocal::Session::crete(),"Effet au menu");
                    const bool muetQA=std::getenv("RICOCHEY_QA_PAD_MUET")!=nullptr;
                    bitume::verifier(etat.confort==muetQA&&etat.sonActif!=muetQA,"Options modifiees");
                    puts(muetQA?"PASS pad Confort et muet, 27 evenements silencieux":
                                "PASS pad Y, stick, A, X, Menu, reprise, 27 PCM, silence");
                }
            }else [self keyDown:[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0 timestamp:t
                windowNumber:self.window.windowNumber context:nil characters:lettre charactersIgnoringModifiers:lettre
                isARepeat:NO keyCode:lancer?9:17]];
            bitume::verifier(lancer?bool(virages):retourMenu,"Transition depuis le titre absente");
        }
#endif
        if(defiAutoriseQA&&!defiQA){
            bitume::verifier(partie.demarrer(ERicocheyRunMode::Episode1,0,1),"Support de matériaux du défi indisponible");
            defiQA=raccordVolumeQA?raccordVolumeQA->course.instance():std::make_shared<challenger::Defi>(414,260,defiDirectionQA,ascenseurPhaseQA,navetteVolumeQA);
            etat.ecran=E::Jeu;etat.confort=true;partieProfil=false;
            printf("DÉFI VOLUME : vrai banc Metal ; profil=%d ; production inchangée.\n",int(bool(profil)));
            if(!horsEcran)self.window.title=@"Ricochey · Défi des virages (QA)";
        }
        if(repriseVoyageQA&&images==6){
            // Le scénario contrôle une sauvegarde réellement écrite par
            // le jeu, pas seulement la possibilité de lire une fiche figée.
            bool corrompu=false;
            const auto attendu=profil->lireVoyage(corrompu);
            const bool affichage=attendu&&etat.ecran==E::Titre&&
                etat.repriseVoyage==attendu->section;
            [self agir:{ui::Action::Arcade}];
            const auto v=partie.etat();
            const auto restaure=partie.sauvegardeVoyage();
            const bool ok=!corrompu&&affichage&&attendu->section>0&&partie.voyageLong()&&
                etat.ecran==E::Jeu&&v.Stage==attendu->section&&v.Travel==0.&&
                v.Speed==0.f&&v.BallDepth==0.f&&!v.bBallStuck&&restaure==*attendu;
            printf("REPRISE VOYAGE NATIVE : section=%d score=%d vies=%d polarité=%d bouclier=%d ; barème=%d ; correct=%d.\n",
                   v.Stage+1,v.Score,v.Lives,partie.polariteVoyage(),int(v.bShield),int(partie.bareme()),int(ok));
            exit(ok?0:16);
        }
        if(profilTest&&images==6){
            const bool modifier=[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_ACTION"] isEqualToString:@"modifier"];
            if(modifier){
                [self agir:{ui::Action::Options}];
                [self agir:{ui::Action::Effets,44}];
                [self agir:{ui::Action::Sensibilite,170}];
                [self agir:{ui::Action::Retour}];
            }
            [self agir:{ui::Action::Jouer}];
            printf("UI profil : écran=%d ; stage=%d ; records=%d ; effets=%d ; sensibilité=%d\n",
                int(etat.ecran),partie.etat().Stage+1,etat.records[0],etat.effets,etat.sensibilite);
            exit(etat.ecran==ui::Ecran::Jeu&&partie.etat().Stage==6&&etat.records[0]==4200
                &&etat.effets==44&&etat.sensibilite==170?0:5);
        }
        const bool dubVolQA=test&&poseUnreal&&[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_POSE"] hasPrefix:@"dub-vol"];
        NSString* ageDubQA=dubVolQA?NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_MIRAGE_AGE"]:nil;

        const bool fractalVolQA=test&&poseUnreal&&[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_POSE"] isEqualToString:@"fractal-vol"];
        const bool oeilVolQA=test&&poseUnreal&&[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_POSE"] isEqualToString:@"oeil-vol"];
        const bool ramureVolQA=test&&poseUnreal&&[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_POSE"] isEqualToString:@"ramure-vol"];
        const bool conteVolQA=dubVolQA||ramureVolQA||oeilVolQA||fractalVolQA||(test&&poseUnreal&&[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_POSE"] isEqualToString:@"conte-vol"]);
        NSString* photoOnde=nil;
        NSString* photoVision=nil;
        NSString* photoRythme=nil;
        NSString* photoDemo=nil;
#ifdef RICOCHEY_VOYAGE_VIRAGE
        const auto* poseRythme=rythmeMetalQA&&images>0?&posesRythmeQA.at(images-1):nullptr;
        const auto* priseDemo=demoMetalQA&&images&&images<=capturesDemoQA.size()?
                              &capturesDemoQA[images-1]:nullptr;
        const auto* reference=priseDemo?&referencesDemoQA.at(priseDemo->index):nullptr;
        const auto retraitDemo=priseDemo&&priseDemo->retrait?std::string_view(priseDemo->retrait):std::string_view{};
        unsigned dessinsNavette=0,verrieres=0;
        const double debutCpuFrame=CACurrentMediaTime();
        const auto* poseCronus90=cronus90MetalQA&&images>0&&images<=posesCronus90QA.size()?
                                 &posesCronus90QA[images-1]:nullptr;
        if(cronus90MetalQA){
            if(images==1){
                bitume::verifier(!audio&&!profil&&etat.ecran==E::Titre,"Accès matériel imprévu Cronus90");
                etat.palette=etat.croisiereRapide=false;etat.difficulte=1;
                [self agir:{ui::Action::Demonstration}];
                bitume::verifier(attract.presentation()&&etat.demo&&partie.presentation90(),"Démo Cronus 90 s absente");
                printf("CRONUS90 Metal %s %.0fx%.0f qualite=%s confort=%d video=%d images=%zu\n",
                       self.device.name.UTF8String,a.width,a.height,qualiteBasse?"basse":"haute",
                       int(etat.confort),int(cronus90VideoQA),posesCronus90QA.size());
            }
            if(poseCronus90){
                if(poseCronus90->prendreEnMain&&attract.presentation()){
                    const auto avant=democronus::Instantane::lire(partie.etat());
                    bitume::verifier([self prendreEnMainDemo],"Échec prise en main Cronus90");
                    const auto apres=democronus::Instantane::lire(partie.etat());
                    bitume::verifier(avant==apres,"Saut d'état à la prise en main Metal");
                    avance=YES;
                    printf("PRISE_EN_MAIN_METAL tick=%lld plan_cockpit=%d travel=%.2f\n",
                           (long long)apres.tick,int(!realisateurDemo.plan),apres.travel);
                }
                if(!poseCronus90->nom.empty())
                    photoDemo=[NSString stringWithFormat:@"%s.png",poseCronus90->nom.c_str()];
            }
        }else if(demoMetalQA){
            if(images==1){
                bitume::verifier(a.width==1100&&a.height==690&&!audio&&!profil&&etat.ecran==E::Titre,
                                "Format ou accès matériel imprévu");
                etat.palette=etat.confort=etat.croisiereRapide=false;etat.difficulte=1;
                [self agir:{ui::Action::Demonstration}];
                bitume::verifier(attract.presentation()&&etat.demo&&!partieProfil,"Démo absente du titre");
                printf("DEMO Metal %s 1100x690 hors écran, menu sans profil ni son, images=%zu\n",
                       self.device.name.UTF8String,capturesDemoQA.size());
            }
            if(reference)photoDemo=priseDemo->retrait?
                [NSString stringWithFormat:@"Temoin-%s-%s.png",reference->nom.c_str(),priseDemo->retrait]:
                [NSString stringWithFormat:@"%s.png",reference->nom.c_str()];
        }else if(poseRythme){
            if(images==1){
                bitume::verifier(a.width==1100&&a.height==690,"Format de rythme incorrect");
                etat.ecran=E::Jeu;etat.palette=false;
                printf("RYTHME Metal %s 1100x690 hors écran, sans profil, images=%zu\n",
                    self.device.name.UTF8String,posesRythmeQA.size());
            }
            partie=poseRythme->jeu;effetsVisuels=poseRythme->effets;etat.confort=poseRythme->confort;
            photoRythme=[NSString stringWithFormat:@"%s.png",poseRythme->nom.c_str()];
        }else
#endif
        if(visionsMetalQA&&images>0){
            if(images==1){
                bitume::verifier(a.width==1100&&a.height==690,"Format de comparaison incorrect");
                visionsMetalQA->preparer();etat.ecran=E::Jeu;etat.palette=false;
                printf("VISIONS Metal %s 1100x690 hors écran, sans profil\n",self.device.name.UTF8String);
            }
            const bool plat=visionsMetalQA->plats;
            const auto& pose=visionsMetalQA->poses.at((images-1)/(plat?1:2));
            const bool temoin=!plat&&(images%2)==0;
            partie=pose.jeu;effetsVisuels=pose.effets;collecteVision=pose.collecte;etat.confort=pose.confort;
            if(temoin){
                effetsVisuels.arcade=0;effetsVisuels.capsuleSon=ERicocheyPowerUpKind::Other;
            }
            photoVision=[NSString stringWithFormat:@"Vision-%s%@-%05d-%@.png",pose.nom.c_str(),
                pose.decor?@"-Decor":pose.confort?@"-Confort":@"",pose.ms,plat?@"plat":temoin?@"temoin":@"active"];
        }else if(ondeMetalQA&&images>0){
            auto& onde=*ondeMetalQA;
            if(images==1){
                bitume::verifier(a.width==1100&&a.height==690,"Format de comparaison incorrect");
                onde.preparer(partie);etat.ecran=E::Jeu;etat.palette=false;
                printf("METAL %s 1100x690 hors écran, sans profil\n",self.device.name.UTF8String);
            }
            const unsigned k=(images-1)/2;
            const bool temoin=(images%2)==0;
            etat.confort=k+1==std::size(onde.ms);
            effetsVisuels=onde.contact;
            effetsVisuels.avancer(onde.ms[k]*.001f,etat.confort);
            if(temoin)effetsVisuels.fronts={};
            photoOnde=[NSString stringWithFormat:@"Onde-%@%@-%04u-%@.png",
                onde.cible==OndeMetalQA::Obstacle?@"Obstacle":onde.cible==OndeMetalQA::Porte?@"Porte":@"Mur",
                etat.confort?@"-Confort":@"",onde.ms[k],temoin?@"temoin":@"active"];
        }else if(poseUnreal&&images==1){
            [self commencer:niveauUnreal-1];
            NSString* pose=NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_POSE"];
            if([pose hasPrefix:@"vitrail-"]){
                bitume::verifier(partie.demarrerVoyage(5),"Réacteur QA indisponible");
                partie.fenetre(self.bounds.size.width,self.bounds.size.height);
                NSString* capsule=NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_VITRAIL_CAPSULE"];
                if(capsule){
                    // Événement réel du moteur : une capsule de test sur la
                    // trajectoire centrale, pas un appel direct à bonus().
                    auto original=partie.stage(), exercice=original;
                    FRicocheyPowerUpData objet;
                    objet.Id="vitre-qa";objet.Z=3;
                    objet.Kind=[capsule UTF8String];
                    exercice.PowerUps.Add(objet);partie.sectionCoqueQA(exercice);
                    partie.poseQA(8,42,2500,25);
                    FRicocheyInputFrame trajectoire{};
                    trajectoire.bPaddleAbsolute=true;
                    partie.pas(trajectoire);
                    collecteVision.avancer(partie);
                    effetsVisuels.pas(partie,{.15f,.46f,1.f,1.f},etat.confort);
                    bitume::verifier(collecteVision.active,"Événement de capsule du vitrail absent");
                    const auto ageQA=NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_MIRAGE_AGE"];
                    effetsVisuels.avancer(ageQA?std::clamp(ageQA.doubleValue,0.,20.):.36f,etat.confort);
                    partie.sectionCoqueQA(original);
                    printf("VITRAIL : capsule ramassée ; famille=%d ; dose=%.3f.\n",
                           int(vitrailvortex::vision(collecteVision.genre)),collecteVision.dose(effetsVisuels,etat.confort));
                }
                const bool rasant=[pose isEqualToString:@"vitrail-rasant"]||
                    [pose isEqualToString:@"vitrail-compact"];
                partie.poseQA(rasant?308.:8.,1090,2500,rasant?25.83:25.);
            }else if(conteVolQA){
                if(dubVolQA)bitume::verifier(partie.demarrerVoyage(1),"Chambre Dub indisponible");
                else if(oeilVolQA||ramureVolQA)
                    bitume::verifier(partie.reprendreVoyage({.section=74,.vies=5,.bareme=2}),"Salle Bleue indisponible");
                else if(NSString* section=NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_CONTE_VOYAGE"]){
                    // Reprise de banc en mémoire, sans toucher à la sauvegarde du joueur.
                    voyage::Reprise reprise{.section=section.intValue-1,.vies=5,.bareme=2};
                    bitume::verifier(partie.reprendreVoyage(reprise),"Reprise Conte Voyage indisponible");
                }
                partie.fenetre(self.bounds.size.width,self.bounds.size.height);
                const auto& bonus=partie.stage().PowerUps;
                const FString genre=dubVolQA?"ganja":ramureVolQA?"realite-rouge":oeilVolQA?"realite-bleue":fractalVolQA?"fog":"glue";
                const auto type=dubVolQA?ERicocheyPowerUpKind::Ganja:ramureVolQA?ERicocheyPowerUpKind::RealiteRouge:oeilVolQA?ERicocheyPowerUpKind::RealiteBleue:fractalVolQA?ERicocheyPowerUpKind::Fog:ERicocheyPowerUpKind::Glue;
                const auto choix=std::find_if(bonus.begin(),bonus.end(),[&](const auto& b){return b.Kind==genre;});
                bitume::verifier(choix!=bonus.end(),"Vision : bonus absent dans ce niveau publié");
                // Le niveau et son objet sont intacts. Positionner le banc
                // juste au-delà du bonus, puis appliquer une entrée normale.
                const float debut=choix->Z+2.f;
                const auto demi=partie.monde();
                const float r=partie.demiRaquette();
                partie.poseQA(debut,(oeilVolQA||ramureVolQA)?60.f:500.f,0,9.f);
                FRicocheyInputFrame in{};
                in.bPaddleAbsolute=true;
                in.PaddleX=std::clamp(choix->X/std::max(40.f,float(demi.X)-r),-1.f,1.f);
                in.PaddleY=std::clamp(-choix->Y/std::max(40.f,float(demi.Y)-r),-1.f,1.f);
                if(oeilVolQA||ramureVolQA){in.PaddleX=(ramureVolQA?-208.f:208.f)/float(demi.X);in.PaddleY=34.f/float(demi.Y);}
                partie.pas(in);
                collecteVision.avancer(partie);
                effetsVisuels.pas(partie,{.15f,.46f,1.f,1.f},etat.confort);
                bitume::verifier(collecteVision.active&&effetsVisuels.capsuleSon==type,
                                 "Conte : la capsule publiée n'a pas été ramassée");
                if(ageDubQA)effetsVisuels.avancer(std::clamp(ageDubQA.doubleValue,0.,20.),etat.confort);
                printf("VISION VOL : %s du niveau %d ramassé à %.2f (position niveau inchangée).\n",
                       genre.c_str(),partie.etat().Stage+1,partie.etat().Travel);
            }else if([pose hasPrefix:@"objets-bonus-"]){
                auto exercice=partie.stage();
                exercice.Gates.Reset();exercice.Obstacles.Reset();exercice.Magnets.Reset();exercice.PowerUps.Reset();
                const char* genres[]={"life","bigger","glue","fog","shield"};
                for(int k=0;k<5;++k){
                    FRicocheyPowerUpData objet;
                    objet.Id=FString::Printf("loot-qa-%d",k);objet.Kind=genres[k];
                    objet.X=(k%3-1)*155.f;objet.Y=k<3?-104.f:71.f;objet.Z=835.f;
                    exercice.PowerUps.Add(objet);
                }
                FRicocheyPowerUpData collecte;
                collecte.Id="loot-qa-limite";collecte.Kind="bigger";collecte.Z=3.f;
                exercice.PowerUps.Add(collecte);partie.sectionCoqueQA(exercice);
                partie.fenetre(a.width,a.height);
                loot::temoin=[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_OBJETS_ANCIENS"] isEqualToString:@"oui"];
                loot::temoinV43=[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_OBJETS_V43"] isEqualToString:@"oui"];
                partie.poseQA(8,42,2500,25);
                FRicocheyInputFrame entree{};entree.bPaddleAbsolute=true;
                partie.pas(entree);
                bitume::verifier(partie.pris(5),"Collecte réelle manquante");
                for(int k=0;k<5;++k)bitume::verifier(!partie.pris(k),"Bonus témoin collecté trop tôt");
                printf("OBJETS BONUS : cinq corps visibles et une prise réelle ; témoin=%d.\n",int(loot::temoin));
                partie.poseQA(290,780,1000,25);
            }else if([pose isEqualToString:@"fantome"]){
                bitume::verifier(partie.demarrerInfiniQA(27,16),"Arcade fantôme QA indisponible");
                partie.fenetre(a.width,a.height);
                partie.poseQA(352,1800,1000,139);
            }else if([pose isEqualToString:@"atelier"]){
                bitume::verifier(partie.demarrerInfiniQA(27,14),"Atelier QA indisponible");
                partie.fenetre(a.width,a.height);
                partie.poseQA(352,1800,1000,139);
            }else if([pose isEqualToString:@"bassin"]){
                bitume::verifier(partie.demarrerInfiniQA(27,8),"Bassin QA indisponible");
                partie.fenetre(a.width,a.height);
                partie.poseQA(352,1800,1000,139);
            }else if([pose isEqualToString:@"alternateur"]){
                bitume::verifier(partie.reprendreVoyage({cloisonbriques::sectionPrisme,0,0,5,0,false}),"Alternateur QA indisponible");
                partie.fenetre(a.width,a.height);
                partie.poseQA(2170,810,1000,139);
            }else if([pose isEqualToString:@"briques"]){
                bitume::verifier(partie.demarrerVoyage(4),"Cloison QA indisponible");
                partie.fenetre(a.width,a.height);
                if([NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_BRIS"] isEqualToString:@"oui"]){
                    // Une capture après de vrais pas et de vrais rebonds.
                    // Variante témoin séparée, sans toucher au profil joueur.
                    const int niveau=partie.etat().Stage;
                    const int debut=partie.stage().Obstacles.Num()-cloisonbriques::cases;
                    int casses=0,contacts=0;
                    for(int i=0;i<1800&&partie.etat().Stage==niveau;++i){
                        auto commande=partie.pilote();commande.bBoost=false;commande.bAdvance=true;
                        if(partie.etat().bBallStuck){commande.bLaunch=true;commande.bAdvance=false;}
                        partie.pas(commande);contacts+=partie.impactObstacle()>=debut;
                        casses=0;
                        for(int k=debut;k<debut+int(cloisonbriques::cases);++k)casses+=partie.casse(k);
                        if(casses>=2&&partie.etat().Travel>2310.f)break;
                    }
                    bitume::verifier(partie.etat().Stage==niveau&&casses>=2&&contacts>=2,"Cloison non brisée en vol");
                    printf("CLOISON : %d briques enlevées, %d vrais contacts ; distance %.1f.\n",casses,contacts,partie.etat().Travel);
                    partie.poseQA(2310,810,1000,139,true);
                }else partie.poseQA(2310,810,1000,139);
            }else if([pose isEqualToString:@"serre"]){
                bitume::verifier(partie.demarrerVoyage(3),"Serre QA indisponible");
                partie.fenetre(a.width,a.height);
                const auto distance=NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_SERRE_DISTANCE"];
                partie.poseQA(distance?std::clamp(distance.doubleValue,300.,2000.):1680.,1380,1000,139);
            }else if([pose isEqualToString:@"chrome"])
                partie.poseQA(1250,100,8888,42);
            else if([pose isEqualToString:@"trame-amiga"]){
                const int niveau=std::clamp(niveauUnreal,3,5)-1;
                bitume::verifier(partie.reprendreVoyage({.section=niveau,.vies=5,.bareme=2}),"Trame Amiga indisponible");
                partie.fenetre(a.width,a.height);
                const auto& g=partie.stage().Gates[niveau==2?0:1];
                partie.poseQA(g.Z-750.f,80.f,0,9.f);
            }
            else if([pose isEqualToString:@"porte"]&&partie.stage().Gates.Num()>0){
                const int index=std::clamp([NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_PORTE"] intValue]-1,
                    0,partie.stage().Gates.Num()-1);
                NSString* decalage=NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_DELTA_PORTE"];
                NSString* phase=NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_TEMPS_PORTE"];
                partie.poseQA(std::max(0.f,partie.stage().Gates[index].Z+(decalage?decalage.floatValue:-520.f)),
                    1280,1000,phase?phase.floatValue:139);
            }else partie.poseQA(0,1250,1000,139);
            NSString* arcade=NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_ARCADE"];
            if([arcade isEqualToString:@"boost"])partie.boostVisuelQA(1.f);
            else if(arcade){
                using B=ERicocheyPowerUpKind;
                effetsVisuels.bonus([arcade isEqualToString:@"rangee"]?B::X2:
                    [arcade isEqualToString:@"orbites"]?B::Multi:B::Shield);
                effetsVisuels.avancer(.39f,etat.confort);
            }
        }
        NSString* retourQA=test&&poseUnreal?NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_RETOUR_LUMINEUX"]:nil;
        if([retourQA isEqualToString:@"intense"]&&images>=2){
            if(images==2){partie.boostVisuelQA(1.f);
                effetsVisuels.bonus(ERicocheyPowerUpKind::Multi);
                effetsVisuels.avancer(.43f,etat.confort);
            }else effetsVisuels.avancer(1.f/30.f,etat.confort);
            // Séquence à caméra invariante : l'alerte gagne chaque image
            // et le contact subit le filtre de la boucle ordinaire.
            const float x=float(partie.monde().X)-25.f;
            const float z=float(partie.etat().Travel)+980.f;
            effetsVisuels.contact({x,0,z,0},{.4f,.82f,1,1},2,1,images,etat.confort);
            effetsVisuels.victoire=effetsVisuels.danger=1.f;
            menu.signalMaxQA();
        }
        const bool gele=poseUnreal&&(!conteVolQA||ageDubQA!=nil);
        NSString* volumeQA=test&&gele?NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_POSE"]:nil;
        const bool defiActif=bool(defiQA),capturesRaccord=bool(raccordVolumeQA);
        const bool bancVolume=defiActif||[volumeQA hasPrefix:@"volume-"];
        const bool volumeMobile=[volumeQA hasPrefix:@"volume-mobile"];
        if(volumeMobile&&images<=2)horlogeVolume=t;
        const double sVolume=volumeMobile?std::max(0.,t-horlogeVolume)*volumecouloir::vitesseBanc:-392.;
        const bool verifierDemo=demoTest, verifierEffets=effetsTest, verifierFissure=fissureTest, verifierRaccord=raccordTest;
        if(verifierFissure&&images==12)[self commencer:2];
        if(verifierFissure&&images==16)partie.poseQA(0,700,0,.001f);
#else
        const bool gele=false,verifierDemo=false,verifierEffets=false,verifierFissure=false,verifierRaccord=false;
        constexpr bool volumeMobile=false,conteVolQA=false,defiActif=false,capturesRaccord=false;
#endif
#if defined(RICOCHEY_QA) && RICOCHEY_QA
        NSString* choixTitreQA=test?NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_CHOIX_VOL"]:nil;
        if(images==1&&[choixTitreQA isEqualToString:@"infini"])
            etat.orienterVol(ui::Etat::directionVol(.90,0));
        if(images==1&&captureParoiQA&&[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_CAPTURE_FRONT"] isEqualToString:@"compact"])
            [self.window setContentSize:NSMakeSize(440,680)];
#else
        constexpr bool choixTitreQA=false,choixVoyageLootQA=false;
#endif
        bool verifierClavier=false,verifierManette=false,manetteCompacte=false;
        bool verifierCroisiere=false;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
        verifierClavier=test&&[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_CLAVIER"] isEqualToString:@"oui"];
        verifierCroisiere=verifierClavier&&[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_VERIF_CROISIERE"] isEqualToString:@"oui"];
        NSString* modeManetteQA=test?NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_MANETTE"]:nil;
        verifierManette=[modeManetteQA isEqualToString:@"compact"]||[modeManetteQA isEqualToString:@"paysage"];
        manetteCompacte=[modeManetteQA isEqualToString:@"compact"];
        if(verifierManette){
            using A=ui::Action;
            auto entree=[&](EntreePadMac p){[self routerManette:p active:YES];};
            auto exige=[&](bool ok,const char* nom){
                if(!ok){fprintf(stderr,"MANETTE QA image %u : %s\n",images,nom);exit(52);}
            };
            auto vise=[&](A cible){return menu.confirmerFocus(etat.ecran).action==cible;};
            switch(images){
            case 1:
                if(manetteCompacte)[self.window setContentSize:NSMakeSize(440,680)];
                entree({});break;
            case 4:entree({.axe={0,-1}});exige(vise(A::Infini),"Croix bas : Infini");break;
            case 5:entree({.axe={0,-.52}});exige(vise(A::Infini),"Axe tenu : pas de nouvelle sélection");break;
            case 6:entree({.axe={0,-1}});exige(vise(A::Infini),"Hystérésis : pas de double avance");break;
            case 8:entree({.a=true});exige(etat.ecran==E::Jeu&&partie.etat().Mode==ERicocheyRunMode::Infinite&&!manetteAvance,"A ouvre Infini sans avancer");break;
            case 9:entree({.a=true});exige(etat.ecran==E::Jeu&&!manetteAvance,"A maintenu à l'entrée ne fait pas avancer");break;
            case 11:entree({.a=true});exige(manetteAvance,"A neuf en jeu avance normalement");break;
            case 12:entree({.a=true,.menu=true});exige(etat.ecran==E::Pause&&!manetteAvance,"Pause coupe les entrées de jeu");break;
            case 13:entree({.a=true});exige(etat.ecran==E::Pause,"A tenu ne traverse pas Pause");break;
            case 15:entree({.axe={0,-1}});exige(vise(A::Reprendre),"Croix : Reprendre");break;
            case 17:entree({.a=true});exige(etat.ecran==E::Jeu&&!manetteAvance,"A reprend sans avancer");break;
            case 18:entree({.a=true});exige(!manetteAvance,"A maintenu après reprise");break;
            case 20:entree({.menu=true});exige(etat.ecran==E::Pause,"Menu met en pause");break;
            case 22:entree({.axe={0,-1}});exige(vise(A::Reprendre),"Première commande de Pause");break;
            case 24:entree({.axe={0,1}});exige(vise(A::Menu),"Navigation inverse vers Accueil");break;
            case 26:entree({.a=true});exige(etat.ecran==E::Titre,"A revient au pont");break;
            case 27:entree({.a=true});exige(etat.ecran==E::Titre,"A tenu au pont ne relance rien");break;
            case 29:entree({.axe={0,-1}});exige(vise(A::Demonstration),"Croix : Démo");break;
            case 31:entree({.a=true});exige(etat.demo&&attract.presentation()&&!partieProfil,"A lance la Démo");break;
            case 32:entree({.a=true});exige(etat.demo,"A maintenu ne quitte pas la Démo");break;
            case 33:{
                entree({.axe={.82,-.79},.avanceBis=true});
                exige(etat.demo,"Une direction et une gâchette ne quittent pas la Démo");
                [self perdrePremierPlan];
                exige(etat.demo,"Le défocus ne quitte pas la Démo");
                auto c=CGEventCreateScrollWheelEvent(nullptr,kCGScrollEventUnitPixel,1,1);
                [self scrollWheel:[NSEvent eventWithCGEvent:c]];CFRelease(c);
                exige(etat.demo,"La molette ne quitte pas la Démo");
                break;
            }
            case 34:entree({.b=true});exige(etat.ecran==E::Titre&&!etat.demo,"B neuf quitte la Démo");break;
            case 35:entree({.b=true});exige(etat.ecran==E::Titre&&!manetteBoost,"B maintenu ne déclenche pas de boost");break;
            case 37:entree({.axe={0,-1}});exige(vise(A::Demonstration),"Retour de Démo : sélection cohérente");break;
            case 39:entree({.axe={0,-1}});exige(vise(A::Aide),"Croix : Aide");break;
            case 41:entree({.a=true});exige(etat.ecran==E::Aide,"A ouvre l’Aide");break;
            case 43:entree({.b=true});exige(etat.ecran==E::Titre,"B quitte l’Aide");break;
            case 45:case 47:entree({.axe={0,-1}});break;
            case 49:entree({.axe={0,-1}});exige(vise(A::Options),"Croix : Options");break;
            case 51:entree({.a=true});exige(etat.ecran==E::Options,"A ouvre Options");break;
            case 53:entree({.axe={0,-1}});exige(vise(A::Retour),"Options : Retour");break;
            case 55:entree({.axe={0,-1}});exige(vise(A::Confort),"Options : Confort");break;
            case 57:entree({.a=true});exige(etat.confort,"A règle le Confort");break;
            case 58:entree({.a=true});exige(etat.confort,"A tenu ne rebascule pas");break;
            case 60:entree({.b=true});exige(etat.ecran==E::Titre,"B quitte Options");break;
            case 62:entree({.axe={-1,0}});exige(vise(A::Arcade),"Croix gauche sélectionne Voyage");break;
            case 64:entree({.a=true});exige(etat.ecran==E::Jeu&&partie.voyageLong()&&partie.nbStages()==160&&!manetteAvance,"A lance le Voyage 160 sans avancer");break;
            case 65:entree({.a=true});exige(!manetteAvance,"A tenu en Voyage ne fait pas avancer");break;
            case 67:entree({.avanceBis=true});exige(manetteAvance,"Gâchette d’avance indépendante");break;
            case 68:entree({.menu=true});exige(etat.ecran==E::Pause,"Pause du Voyage");break;
            case 69:entree({.b=true});exige(etat.ecran==E::Jeu&&!manetteBoost,"B reprend sans donner de boost");break;
            case 70:entree({.b=true});exige(!manetteBoost,"B tenu pendant la reprise reste inhibé");break;
            case 72:entree({.b=true});exige(manetteBoost,"Nouveau B en jeu donne le boost");break;
            default:entree({});break;
            }
        }
        if([NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_ORIENTATION"] isEqualToString:@"oui"]){
            using A=ui::Action;using E=ui::Ecran;
            auto frappe=[&](BOOL repetee){
                [self keyDown:[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0
                    timestamp:t windowNumber:self.window.windowNumber context:nil characters:@"d"
                    charactersIgnoringModifiers:@"d" isARepeat:repetee keyCode:2]];
            };
            auto exige=[&](bool ok,const char* nom){
                if(!ok){fprintf(stderr,"ORIENTATION QA image %u : %s\n",images,nom);exit(57);}
            };
            auto cadreCorrect=[&]{
                const auto cadre=self.window.frame,visible=self.window.screen.visibleFrame;
                return NSContainsRect(visible,cadre)&&std::abs(NSMidX(cadre)-NSMidX(visible))<=1.&&
                    std::abs(NSMidY(cadre)-NSMidY(visible))<=1.&&self.bounds.size.height>self.bounds.size.width;
            };
            switch(images){
            case 2:{
                NSRect vis=self.window.screen.visibleFrame;
                NSRect depart=[self.window frameRectForContentRect:NSMakeRect(0,0,740,490)];
                depart.origin=NSMakePoint(NSMinX(vis)+24,NSMinY(vis)+26);
                [self.window setFrame:depart display:YES];
                orientationDepartQA=self.window.frame;
                frappe(NO);
                exige(cadreCorrect(),"D : portrait centré depuis une fenêtre décentrée");
                orientationPortraitQA=self.window.frame;
                break;
            }
            case 3:frappe(YES);exige(NSEqualRects(orientationPortraitQA,self.window.frame),"répétition ignorée");break;
            case 4:{
                NSPoint point=NSZeroPoint;bool trouve=false;
                for(CGFloat y=0;y<100&&!trouve;y+=2)for(CGFloat x=0;x<self.bounds.size.width&&!trouve;x+=2){
                    if(menu.clic(x,y).action==A::Orientation){point=NSMakePoint(x,y);trouve=true;}
                }
                exige(trouve,"bouton portrait trouvé");
                [self mouseDown:[NSEvent mouseEventWithType:NSEventTypeLeftMouseDown
                    location:[self convertPoint:point toView:nil] modifierFlags:0 timestamp:t
                    windowNumber:self.window.windowNumber context:nil eventNumber:229 clickCount:1 pressure:1.]];
                exige(NSEqualRects(orientationDepartQA,self.window.frame),"clic : cadre paysage restauré");
                [self agir:{A::Options}];break;
            }
            case 8:frappe(NO);exige(etat.ecran==E::Options&&cadreCorrect(),"D dans Options : Options préservé");break;
            case 10:frappe(NO);exige(etat.ecran==E::Options&&NSEqualRects(orientationDepartQA,self.window.frame),"deuxième D dans Options");
                [self agir:{A::Retour}];
                if(etat.routeVoyageV3){
                    etat.vol=ui::Vol::Voyage;[self agir:etat.confirmerVol()];
                    exige(partie.voyageLong()&&partie.pointVoyageLoot().has_value(),"Orientation sur le Voyage V3");
                }else [self commencerArcade];
                break;
            case 14:{
                const auto avant=partie.etat();const auto trace=partie.trajectoireQA();
                const auto monde=partie.monde();
                frappe(NO);
                exige(etat.ecran==E::Jeu&&cadreCorrect(),"D en Voyage : portrait");
                frappe(NO);
                exige(etat.ecran==E::Jeu&&NSEqualRects(orientationDepartQA,self.window.frame)&&
                       partie.etat().Tick==avant.Tick&&partie.trajectoireQA()==trace&&partie.monde()==monde,
                       "D en Voyage : réversibilité sans changer la partie");
                frappe(NO);
                exige(cadreCorrect()&&partie.monde()==monde,"retour portrait pendant le vrai Voyage");
                [self agir:{A::Confort}];
                [self agir:{A::Pause}];
                exige(etat.ecran==E::Pause&&etat.confort,"vraie Pause depuis le portrait");
                break;
            }
            case 15:{
                const auto trace=partie.trajectoireQA();const auto monde=partie.monde();
                frappe(NO);
                exige(etat.ecran==E::Pause&&NSEqualRects(orientationDepartQA,self.window.frame)&&
                    partie.trajectoireQA()==trace&&partie.monde()==monde,"D en Pause Confort : monde inchangé");
                [self agir:{A::Reprendre}];
                exige(etat.ecran==E::Jeu&&etat.confort&&partie.monde()==monde,"vraie reprise en paysage");
                printf("ORIENTATION NATIVE : portrait %.0f×%.0f centré ; paysage %.0f×%.0f restauré ; clic et D, Option et Voyage/Pause/Confort ; répétition ignorée.\n",
                       orientationPortraitQA.size.width,orientationPortraitQA.size.height,orientationDepartQA.size.width,orientationDepartQA.size.height);
                exit(0);
            }
            default:break;
            }
        }
        if(verifierClavier){
            auto frappe=[&](unsigned short code,bool maj=false){
                // Événements internes au Jeu d'essai : ni frappe du bureau,
                // ni sous-processus de saisie, ni profil réel.
                auto event=[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint
                    modifierFlags:maj?NSEventModifierFlagShift:0 timestamp:t windowNumber:self.window.windowNumber
                    context:nil characters:@"" charactersIgnoringModifiers:@"" isARepeat:NO keyCode:code];
                [self keyDown:event];
            };
            auto exige=[&](bool ok,const char* action){
                if(!ok){fprintf(stderr,"CLAVIER QA, frame %u : %s\n",images,action);exit(23);}
            };
            using A=ui::Action;
            switch(images){
            case 1:[self.window setContentSize:NSMakeSize(440,680)];break;
            case 4:frappe(48);exige(menu.confirmerFocus(E::Titre).action==A::Arcade,"Tab Voyage");break;
            case 5:frappe(48);exige(menu.confirmerFocus(E::Titre).action==A::Infini,"Tab Infini");break;
            case 6:frappe(48);exige(menu.confirmerFocus(E::Titre).action==A::Demonstration,"Tab Démo");break;
            case 7:frappe(48);exige(menu.confirmerFocus(E::Titre).action==A::Aide,"Tab Aide");break;
            case 8:frappe(48);exige(menu.confirmerFocus(E::Titre).action==A::Options,"Tab Options");break;
            case 9:frappe(36);exige(etat.ecran==E::Options,"Entrée Options");break;
            case 10:frappe(48);exige(menu.confirmerFocus(E::Options).action==A::Retour,"Tab Retour");break;
            case 11:frappe(48);exige(menu.confirmerFocus(E::Options).action==A::Confort,"Tab Confort");break;
            case 12:frappe(49);exige(etat.confort,"Espace active Confort");break;
            case 13:{
                for(int i=0;i<36&&menu.confirmerFocus(E::Options).action!=A::CroisiereRapide;++i)frappe(48);
                exige(menu.confirmerFocus(E::Options).action==A::CroisiereRapide,"Tab Croisière rapide");
                const bool attendu=!etat.croisiereRapide;
                frappe(36);exige(etat.croisiereRapide==attendu,"Entrée règle Croisière rapide");
                if(verifierCroisiere)printf("CROISIÈRE MENU : %d -> %d.\n",!attendu,attendu);
                if(profil){
                    Profil relu(profil->destination());
                    exige(relu.lire()&&relu.options.croisiereRapide==attendu,"Croisière rapide sauvegardée");
                }
                break;
            }
            case 14:frappe(53);exige(etat.ecran==E::Titre,"Échap retour au titre");break;
            case 15:frappe(36);exige(etat.ecran==E::Jeu&&partie.arcade(),"Entrée lance Voyage");break;
            case 18:frappe(53);exige(etat.ecran==E::Pause,"Échap pause");break;
            case 19:frappe(48);exige(menu.confirmerFocus(E::Pause).action==A::Reprendre,"Tab Reprendre");break;
            case 20:frappe(48,true);exige(menu.confirmerFocus(E::Pause).action==A::Menu,"Maj+Tab Menu");break;
            case 21:frappe(48,true);exige(menu.confirmerFocus(E::Pause).action==A::Aide,"Maj+Tab Aide");break;
            case 22:frappe(36);exige(etat.ecran==E::Aide&&etat.aideEnPause,"Aide depuis Pause");break;
            case 23:frappe(53);exige(etat.ecran==E::Pause&&!etat.aideEnPause,"Échap retourne à Pause");break;
            case 24:frappe(48);exige(menu.confirmerFocus(E::Pause).action==A::Reprendre,"Tab Reprendre");break;
            case 25:frappe(49);exige(etat.ecran==E::Jeu&&etat.confort,"Espace reprend la partie");break;
            default:break;
            }
        }
#endif
#if defined(RICOCHEY_QA) && RICOCHEY_QA
        NSString* entreeV3=horsEcran&&choixVoyageLootQA?
            NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_CLIC_V3"]:nil;
        if(entreeV3){
            using A=ui::Action;
            auto exige=[&](bool ok,const char* raison){
                if(!ok){fprintf(stderr,"V3 NATIVE image %u : %s\n",images,raison);exit(63);}
            };
            auto clic=[&](NSEventType type,NSPoint cible){
                return [NSEvent mouseEventWithType:type
                    location:[self convertPoint:cible toView:nil] modifierFlags:0 timestamp:t
                    windowNumber:self.window.windowNumber context:nil eventNumber:31 clickCount:1 pressure:1.f];
            };
            auto frappe=[&](NSEventType type,unsigned short code,NSString* libelle,NSEventModifierFlags mod=0){
                auto e=[NSEvent keyEventWithType:type location:NSZeroPoint modifierFlags:mod
                    timestamp:t windowNumber:self.window.windowNumber context:nil characters:libelle
                    charactersIgnoringModifiers:libelle isARepeat:NO keyCode:code];
                if(type==NSEventTypeKeyDown)[self keyDown:e];else [self keyUp:e];
            };
            const auto& e=partie.etat();
            const BOOL clavier=[entreeV3 isEqualToString:@"clavier"];
            switch(images){
            case 5:{
                exige(etat.ecran==E::Titre&&etat.proposerVoyageV3&&etat.repriseVoyage==4&&
                      etat.confirmerVol().action==A::Arcade,"Voyage normal reste la reprise par défaut du titre");
                exige(etat.repriseVoyageV3==(clavier?5:-1),"libellé chargé du bon fichier");
                if(clavier){
                    frappe(NSEventTypeKeyDown,48,@"\t",NSEventModifierFlagShift);
                    exige(menu.confirmerFocus(E::Titre).action==A::VoyageV3,"Maj+Tab sélectionne l’essai capsules");
                    frappe(NSEventTypeKeyDown,36,@"\r");
                }else{
                    NSPoint cible=NSZeroPoint;bool trouve=false;
                    for(double y=4;y<a.height&&!trouve;y+=4)
                        for(double x=4;x<a.width&&!trouve;x+=4)
                            if(menu.clic(x,y).action==A::VoyageV3){cible=NSMakePoint(x,y);trouve=true;}
                    exige(trouve,"bonne zone de clic");
                    [self mouseDown:clic(NSEventTypeLeftMouseDown,cible)];
                    [self mouseUp:clic(NSEventTypeLeftMouseUp,cible)];
                }
                exige(etat.ecran==E::Jeu&&!partieProfil&&partie.pointVoyageLootQA()&&e.Stage==(clavier?5:0)&&
                      e.Score==(clavier?1234:0)&&e.Travel==0.,"la vraie action lance la bonne partie");
                printf("DÉPART V3 %s : section %d, score %d, pas %lld ; profil joueur=%d.\n",
                  clavier?"Maj+Tab+Entrée":"clic",e.Stage+1,e.Score,(long long)e.Tick,int(partieProfil));
                break;
            }
            case 15:
                exige(e.Travel==0.&&e.Tick>=(clavier?3020:20),"dix images au repos sans pousser");
                [self mouseMoved:clic(NSEventTypeMouseMoved,NSMakePoint(a.width*.77,a.height*.52))];
                frappe(NSEventTypeKeyDown,49,@" ");
                break;
            case 44:
                exige(e.Travel>1.&&std::abs(e.Paddle.X)>.05,"visée souris et poussée Espace effectivement appliquées");
                frappe(NSEventTypeKeyUp,49,@" ");
                printf("PILOTAGE V3 : 20 pas sans poussée, puis trajet %.2f, raquette %.3f, pas %lld.\n",
                  e.Travel,e.Paddle.X,(long long)e.Tick);
                break;
            case 45:
                frappe(NSEventTypeKeyDown,53,@"\033");
                exige(etat.ecran==E::Pause,"Échap met en pause");
                break;
            case 46:
                exige(e.Travel>1.&&etat.ecran==E::Pause&&!avanceTouche&&!partieProfil&&!erreurGPU->load(),"pause finale sans pousser");
                printf("PORT V3 : vrai hit-test, geste et pause ; aucune présentation AppKit. correct=1\n");
                fflush(stdout);exit(0);
            default:break;
            }
        }
#endif
#ifdef RICOCHEY_TRIP
        if(!partie.enTrip())
#endif
#ifdef RICOCHEY_ESSAI
        if(!partie.essai())
#endif
        if(test&&!defiActif&&!verifierClavier&&!verifierManette&&!gele&&!verifierDemo&&!verifierFissure&&!conteVolQA&&!choixVoyageLootQA&&images==12){
#if defined(RICOCHEY_QA) && RICOCHEY_QA
#ifdef RICOCHEY_VOYAGE_VIRAGE
            if(campagneQA){
                bitume::verifier(etat.ecran==E::Titre&&etat.porteVoyage().principale==routevoyage::Action::CreerCapsules,
                                 "Titre de campagne ou profil neuf absent");
                etat.vol=ui::Vol::Voyage;
                [self agir:etat.confirmerVol()];
                bitume::verifier(etat.ecran==E::Jeu&&partie.pointVoyageLoot()&&partie.etat().Stage==0,"Voyage V3 non lancé");
            }else
#endif
            if([choixTitreQA isEqualToString:@"demo"]){
                NSString* entree=NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_DEMO_ENTREE"];
                if([entree isEqualToString:@"clavier"]){
                    auto frappe=[&](unsigned short code,NSString* libelle){
                        NSEvent* e=[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0
                            timestamp:t windowNumber:self.window.windowNumber context:nil characters:libelle
                            charactersIgnoringModifiers:libelle isARepeat:NO keyCode:code];
                        [self keyDown:e];
                    };
                    menu.effacerFocus();
                    for(int i=0;i<16&&menu.confirmerFocus(E::Titre).action!=ui::Action::Demonstration;++i)
                        frappe(48,@"\t");
                    if(menu.confirmerFocus(E::Titre).action!=ui::Action::Demonstration)exit(34);
                    frappe(36,@"\r");
                }else if([entree isEqualToString:@"clic"]){
                    NSPoint cible=NSZeroPoint;bool trouve=false;
                    for(double y=4;y<self.bounds.size.height&&!trouve;y+=8)
                        for(double x=4;x<self.bounds.size.width&&!trouve;x+=8)
                            if(menu.clic(x,y).action==ui::Action::Demonstration){cible=NSMakePoint(x,y);trouve=true;}
                    if(!trouve)exit(35);
                    const auto fenetre=[self convertPoint:cible toView:nil];
                    NSEvent* e=[NSEvent mouseEventWithType:NSEventTypeLeftMouseDown
                        location:fenetre modifierFlags:0 timestamp:t windowNumber:self.window.windowNumber
                        context:nil eventNumber:1 clickCount:1 pressure:1.f];
                    [self mouseDown:e];
                }else [self agir:{ui::Action::Demonstration}];
                if(!attract.presentation()||!etat.demo||partieProfil)exit(31);
                printf("DÉPART TITRE : circuit de démonstration ; %u s.\n",Partie::secondesPresentation);
            }else if([choixTitreQA isEqualToString:@"serre"]){
                [self agir:{ui::Action::Arcade}];
                bitume::verifier(partie.demarrerVoyage(3),"Serre QA indisponible");
                partie.fenetre(a.width,a.height);
            }else if(choixTitreQA){
                const bool infini=[choixTitreQA isEqualToString:@"infini"];
                if(infini&&[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_FANTOME_VOL"] isEqualToString:@"oui"]){
                    // Emprunter le vrai hit-test du pont et le routage souris.
                    NSPoint cible=NSZeroPoint;bool trouve=false;
                    for(double y=4;y<self.bounds.size.height&&!trouve;y+=8)
                        for(double x=4;x<self.bounds.size.width&&!trouve;x+=8)
                            if(menu.clic(x,y).action==ui::Action::Infini){cible=NSMakePoint(x,y);trouve=true;}
                    if(!trouve)exit(55);
                    NSEvent* e=[NSEvent mouseEventWithType:NSEventTypeLeftMouseDown
                        location:[self convertPoint:cible toView:nil] modifierFlags:0 timestamp:t windowNumber:self.window.windowNumber
                        context:nil eventNumber:1 clickCount:1 pressure:1.f];
                    [self mouseDown:e];
                    const bool theme=partie.stage().Theme.ArcadeFantome;
                    printf("ARCADE FANTÔME : lancement par clic Infini, secteur %d, décor=%d, profil réel=%d.\n",
                        partie.etat().Stage+1,int(theme),int(partieProfil));
                    if(!theme||partieProfil)exit(54);
                }else [self agir:etat.confirmerVol()];
                const bool bon=etat.ecran==E::Jeu&&(infini?
                    partie.etat().Mode==ERicocheyRunMode::Infinite:
                    partie.arcade()&&partie.nbStages()==160);
                printf("DÉPART TITRE : %s ; %d sections ; correct=%d.\n",infini?"Infini":"Voyage",partie.nbStages(),int(bon));
                if(!bon)exit(8);
            }else if(ecritureVoyageQA)
                [self agir:{ui::Action::NouveauVoyage}];
            else if(!traceArcade.empty()||
                     [NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_VOYAGE_LONG"] isEqualToString:@"oui"])
                [self agir:{ui::Action::Arcade}];
            else
#endif
            [self commencer:int(departQA)];
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            if(verifierRaccord)partie.poseQA(partie.stage().Span-150,1000,0,139);
#endif
        }
#ifndef RICOCHEY_VIRAGES_LOCAL
        if(!test&&!defiActif){if(!self.window.isKeyWindow)[self entreesClavierRelachees];[self mettreManette];}
#endif
        // Plus de lancement implicite d’un ancien épisode au titre public.
#ifdef RICOCHEY_TRIP
        if(etat.ecran==E::Titre&&!test&&self.window.isKeyWindow)[self avancerTitreTrip:dt];
        const int demoStage=partie.enTrip()?-1:attract.prochain(t,etat.ecran==E::Titre,verifierDemo);
#else
        const int demoStage=attract.prochain(t,etat.ecran==E::Titre,verifierDemo);
#endif
        if(demoStage>=0)[self demarrerAttract:demoStage];
#if defined(RICOCHEY_QA) && RICOCHEY_QA
        if(stressArcade&&etat.ecran==E::Jeu&&images>=24&&images%90==24){
            using B=ERicocheyPowerUpKind;
            constexpr B choix[]{B::X2,B::Multi,B::Shield,B::Fast};
            effetsVisuels.bonus(choix[(images/90)%4]);
        }
#endif
#if defined(RICOCHEY_QA) && RICOCHEY_QA
        if(defiActif){
            auto frappe=[&](NSEventType type,unsigned short code,NSString* libelle){
                auto evt=[NSEvent keyEventWithType:type location:NSZeroPoint modifierFlags:0
                    timestamp:t windowNumber:self.window.windowNumber context:nil characters:libelle
                    charactersIgnoringModifiers:libelle isARepeat:NO keyCode:code];
                if(type==NSEventTypeKeyDown)[self keyDown:evt];else [self keyUp:evt];
            };
            if(defiRecetteQA||ascenseurRecetteQA||navetteVolumeQA){
                if(images==4){
                    defiTickPauseQA=defiQA->etat().tick;
                    frappe(NSEventTypeKeyDown,53,@"\033");
                }else if(images==6){
                    bitume::verifier(etat.ecran==E::Pause&&defiQA->etat().tick==defiTickPauseQA,
                                     "Défi : Échap n'a pas suspendu le pas réel");
                    defiPauseVerifieeQA=true;
                    frappe(NSEventTypeKeyDown,53,@"\033");
                    frappe(NSEventTypeKeyDown,49,@" ");
                }
            }
#ifdef RICOCHEY_VIRAGES_LOCAL
            if(virages){
                if(padSon&&images==3){
                    [self routerManette:{.menu=true} active:YES];
                    bitume::verifier(etat.ecran==E::Pause&&defiQA->etat().tick==1,"Pause manette");
                    [self routerManette:{} active:YES];
                }
                if(padSon&&images==4){
                    bitume::verifier(defiQA->etat().tick==1,"Pas pendant la pause");
                    [self routerManette:{.menu=true} active:YES];[self routerManette:{} active:YES];
                    bitume::verifier(etat.ecran==E::Jeu,"Reprise manette");
                }
                if(recetteMenu&&virages->perdu()){
                    if(padSon){[self routerManette:{.a=true} active:YES];[self routerManette:{} active:YES];}
                    else frappe(NSEventTypeKeyDown,15,@"r");
                }
                if(etat.ecran==E::Jeu){
                    defiTempsQA=recetteMenu?(mesureLocale?2:32)*challenger::dt:std::min(.1,defiTempsQA+dt);
                    while(defiTempsQA>=challenger::dt&&!virages->arret()){
                        if(recetteMenu){
                            const auto o=virages->suivant();
                            if(padSon){
                                [self routerManette:{.axe={(o.x-320)/320.,(207-o.y)/207.},.a=o.avance,.boostBis=o.action} active:YES];
                            }else{
                                const auto pt=[self convertPoint:NSMakePoint(o.x,o.y) toView:nil];
                                [self mouseMoved:[NSEvent mouseEventWithType:NSEventTypeMouseMoved location:pt modifierFlags:0
                                    timestamp:t windowNumber:self.window.windowNumber context:nil eventNumber:1 clickCount:0 pressure:0.f]];
                                if(o.avance!=bool(avanceTouche))frappe(o.avance?NSEventTypeKeyDown:NSEventTypeKeyUp,49,@" ");
                                if(o.action!=defiServiceQA)frappe(o.action?NSEventTypeKeyDown:NSEventTypeKeyUp,36,@"\r");
                            }
                        }
                        FRicocheyInputFrame in{};
                        Partie::souris(in,position.x,position.y,1,1);
                        in.bAdvance=avance||avanceTouche;in.bLaunch=defiServiceQA||impulsionLocale;
                        impulsionLocale=false;
                        virages->pas(in);defiTempsQA-=challenger::dt;
                        ++pasLocal;
                        if(padSon&&images==2)break;
                        if(recetteMenu&&!mesureLocale&&virages->temoin->photo())break;
                    }
                }
            }else
#endif
            if(raccordVolumeQA){
                auto& seq=*raccordVolumeQA;
                if(seq.perdu())frappe(NSEventTypeKeyDown,15,@"r");
                for(int i=0;i<32&&!seq.fin()&&!seq.perdu();++i){
                    const auto o=seq.commande();
                    const auto pt=[self convertPoint:NSMakePoint(o.x,o.y) toView:nil];
                    auto souris=[NSEvent mouseEventWithType:NSEventTypeMouseMoved location:pt modifierFlags:0
                        timestamp:t windowNumber:self.window.windowNumber context:nil eventNumber:1 clickCount:0 pressure:0.f];
                    [self mouseMoved:souris];
                    if(o.avance!=bool(avanceTouche))frappe(o.avance?NSEventTypeKeyDown:NSEventTypeKeyUp,49,@" ");
                    if(o.action!=defiServiceQA)frappe(o.action?NSEventTypeKeyDown:NSEventTypeKeyUp,36,@"\r");
                    FRicocheyInputFrame in{};
                    Partie::souris(in,position.x,position.y,1,1);
                    in.bAdvance=avance||avanceTouche;in.bLaunch=defiServiceQA;
                    seq.pas(o,in);
                    if(seq.photo())break;
                }
            }else if(etat.ecran==E::Jeu&&!defiQA->etat().termine){
                const auto planDefi=defiRecetteQA?defirecette::plan(defiDirectionQA):std::nullopt;
                const auto tick=defiQA->etat().tick;
                const bool captureNavette=(tick>=96&&tick<112)||tick>=260;
                defiTempsQA+=navetteVolumeQA?(captureNavette?1.:8.)*challenger::dt:
                          ascenseurRecetteQA?(tick<64?8.:1.)*challenger::dt:
                          planDefi?(planDefi->vertical()?32.:16.)*challenger::dt:dt;
                while(defiTempsQA>=challenger::dt&&!defiQA->etat().termine){
                    const auto avant=defiQA->etat();
                    if(navetteVolumeQA){
                        if(avant.tick==0){
                            frappe(NSEventTypeKeyDown,49,@" ");frappe(NSEventTypeKeyDown,36,@"\r");
                        }else if(avant.tick==1){
                            frappe(NSEventTypeKeyUp,36,@"\r");
                            const auto ordre=navetterecette::commande(*navetteVolumeQA,avant.tick);
                            const auto p=[self convertPoint:NSMakePoint(a.width*.5,a.height*(.5-.5*ordre.PaddleY)) toView:nil];
                            auto evt=[NSEvent mouseEventWithType:NSEventTypeMouseMoved location:p modifierFlags:0
                                timestamp:t windowNumber:self.window.windowNumber context:nil eventNumber:1 clickCount:0 pressure:0.f];
                            [self mouseMoved:evt];
                        }else if(*navetteVolumeQA==navetterecette::Cas::Pince&&avant.tick==navetterecette::arretPincement)
                            frappe(NSEventTypeKeyUp,49,@" ");
                    }else if(ascenseurRecetteQA){
                        if(avant.tick==0||avant.tick==ascenseurrecette::service+1){
                            const auto ordre=ascenseurrecette::commande(*defiQA->porteMobile(),avant.tick,414,260);
                            const auto p=[self convertPoint:NSMakePoint(a.width*(.5+.5*ordre.PaddleX),
                                       a.height*(.5-.5*ordre.PaddleY)) toView:nil];
                            auto evt=[NSEvent mouseEventWithType:NSEventTypeMouseMoved location:p modifierFlags:0
                                timestamp:t windowNumber:self.window.windowNumber context:nil eventNumber:1 clickCount:0 pressure:0.f];
                            [self mouseMoved:evt];
                        }
                        if(avant.tick==0)frappe(NSEventTypeKeyDown,49,@" ");
                        else if(avant.tick==ascenseurrecette::service){
                            frappe(NSEventTypeKeyUp,49,@" ");frappe(NSEventTypeKeyDown,36,@"\r");
                        }else if(avant.tick==ascenseurrecette::service+1)frappe(NSEventTypeKeyUp,36,@"\r");
                    }else if(planDefi){
                        if(avant.tick==0)frappe(NSEventTypeKeyDown,49,@" ");
                        if(avant.tick==planDefi->service)frappe(NSEventTypeKeyDown,36,@"\r");
                        else if(avant.tick==planDefi->service+1)frappe(NSEventTypeKeyUp,36,@"\r");
                        else if(avant.tick==planDefi->arme){
                            frappe(NSEventTypeKeyDown,36,@"\r");
                            if(defiRecetteQA==2){
                                const auto p=[self convertPoint:NSMakePoint(a.width*(.5+.5*planDefi->eviterX),
                                     a.height*(.5-.5*planDefi->eviterY)) toView:nil];
                                auto souris=[NSEvent mouseEventWithType:NSEventTypeMouseMoved location:p modifierFlags:0
                                   timestamp:t windowNumber:self.window.windowNumber context:nil eventNumber:1 clickCount:0 pressure:0.f];
                                [self mouseMoved:souris];
                            }
                        }
                    }
                    FRicocheyInputFrame in{};
                    if(left||right||haut||bas){
                        in.PaddleX=int(right)-int(left);in.PaddleY=int(haut)-int(bas);
                    }else Partie::souris(in,position.x,position.y,1,1);
                    in.bAdvance=avance||avanceTouche;in.bLaunch=defiServiceQA;
                    if(planDefi){
                        const auto temoin=defirecette::commandes(*planDefi,avant.tick,defiRecetteQA==2);
                        bitume::verifier(in.bPaddleAbsolute==temoin.bPaddleAbsolute&&
                            in.bAdvance==temoin.bAdvance&&in.bLaunch==temoin.bLaunch&&
                            in.PaddleX==temoin.PaddleX&&in.PaddleY==temoin.PaddleY,
                            "Défi : les commandes AppKit diffèrent de la trace CPU");
                    }
                    if(navetteVolumeQA){
                        const auto temoin=navetterecette::commande(*navetteVolumeQA,avant.tick);
                        bitume::verifier(in.bPaddleAbsolute==temoin.bPaddleAbsolute&&
                            in.bAdvance==temoin.bAdvance&&in.bLaunch==temoin.bLaunch&&
                            in.PaddleX==temoin.PaddleX&&in.PaddleY==temoin.PaddleY,
                            "Navette : commandes AppKit et CPU différentes");
                    }else if(ascenseurRecetteQA){
                        const auto temoin=ascenseurrecette::commande(*defiQA->porteMobile(),avant.tick,414,260);
                        bitume::verifier(in.bPaddleAbsolute==temoin.bPaddleAbsolute&&
                            in.bAdvance==temoin.bAdvance&&in.bLaunch==temoin.bLaunch&&
                            in.PaddleX==temoin.PaddleX&&in.PaddleY==temoin.PaddleY,
                            "Ascenseur : commandes AppKit et CPU différentes");
                    }
                    defiQA->pas(in);defiTempsQA-=challenger::dt;
                    const auto& apres=defiQA->etat();
                    if(planDefi&&!avant.tenue&&!apres.tenue&&defiQA->contacts().empty()){
                        const auto dm=volumecouloir::avant(apres.raquette)-volumecouloir::avant(avant.raquette);
                        if(volumecouloir::dot(dm,dm)>1.e-12)++defiRotationsQA;
                    }
                    for(const auto& evt:defiQA->contacts()){
                        if(evt.genre==challenger::Event::Prise)defiPriseQA=true;
                        if(evt.genre==challenger::Event::Sortie)defiPerduQA=true;
                        if(navetteVolumeQA){
                            using C=challenger::Event;
                            bitume::verifier(evt.genre!=C::Budget&&evt.genre!=C::NavetteSuspendue&&evt.genre!=C::Ascenseur&&
                                             evt.genre!=C::Raquette&&evt.genre!=C::Sortie,
                                             "Navette : résultat inattendu au lieu du témoin CPU");
                            if(evt.genre==C::BordNavette||evt.genre==C::PerteNavette){
                                navetteBordsQA+=evt.genre==C::BordNavette;navettePertesQA+=evt.genre==C::PerteNavette;
                                navetteEvenementQA=apres.tick;
                                bitume::verifier(apres.vitesse.x==avant.vitesse.x&&apres.vitesse.y==avant.vitesse.y&&
                                   apres.vitesse.z==avant.vitesse.z,"La navette a altéré la vitesse de la bille distante");
                                bitume::verifier(sasmobilemonde::norme(apres.bille-(avant.bille+avant.vitesse*challenger::dt))
                                    <=64.*std::numeric_limits<double>::epsilon()*sasmobilemonde::norme(apres.bille),
                                    "La perte navette a déplacé la bille distante");
                                printf("NAVETTE CONTACT : %u %d s=%.9f ; bille s=%.9f ; vitesse Z=%.9f.\n",
                                         apres.tick,int(evt.genre),apres.arc,apres.bille.z,apres.vitesse.z);
                            }
                        }
                        if(ascenseurRecetteQA){
                            bitume::verifier(evt.genre!=challenger::Event::Budget&&evt.genre!=challenger::Event::MurOuSas,
                                             "Ascenseur : état indécidable ou faux ancien sas statique");
                            if(evt.genre==challenger::Event::Ascenseur){
                                ++ascenseurImpactsQA;ascenseurTickQA=apres.tick;
                                ascenseurTempsQA=defiQA->tempsPorte()-challenger::dt+evt.t;
                                printf("ASCENSEUR CHOC : tick %u temps %.9f XYZ=(%.8f %.8f %.8f) Y=%.9f.\n",
                                    apres.tick,ascenseurTempsQA,evt.position.x,evt.position.y,evt.position.z,
                                    defiQA->porteMobile()->ouverture(ascenseurTempsQA).Y);
                            }
                        }
                        if(planDefi){
                            bitume::verifier(evt.genre!=challenger::Event::Budget,"Défi : résultat de collision indécidable");
                            if(evt.genre==challenger::Event::Prise||evt.genre==challenger::Event::Sortie){
                                defiEvenementQA=apres.tick;
                                const bool prise=evt.genre==challenger::Event::Prise;
                                bitume::verifier(prise? (apres.tick==planDefi->prise&&
                                    std::abs(evt.t-planDefi->heure)<=challenger::dt/65536.):apres.tick==planDefi->rate,
                                    "Défi : le contact diverge de son témoin CPU");
                            }
                            printf("DÉFI CONTACT : %u %d t=%.9f XYZ=(%.6f %.6f %.6f).\n",
                                   defiQA->etat().tick,int(evt.genre),evt.t,evt.position.x,evt.position.y,evt.position.z);
                        }
                    }
                }
            }
        }
#endif
#if defined(RICOCHEY_VOYAGE_VIRAGE) && defined(RICOCHEY_QA) && RICOCHEY_QA
        if(campagneQA&&etat.ecran==E::Fin){
            bitume::verifier(!repriseCourbe&&gardeCourbe&&partie.etat().Stage==1&&partie.etat().Travel>4000.,
                             "Défaite inattendue");
            printf("FIN tick=%lld s=%.3f\n",(long long)partie.etat().Tick,partie.etat().Travel);
            [self agir:{ui::Action::Rejouer}];
            bitume::verifier(etat.ecran==E::Jeu&&partie.sauvegardeVoyage()==gardeCourbe->reprise&&
                partie.pointVoyageLoot()==gardeCourbe&&partie.etat().Travel==0.,"Reprise différente du point");
            repriseCourbe=true;
        }
#endif
        if(!defiActif&&etat.ecran==E::Jeu&&(!gele
#if defined(RICOCHEY_VOYAGE_VIRAGE) && defined(RICOCHEY_QA) && RICOCHEY_QA
            ||demoMetalQA||cronus90MetalQA
#endif
        )){
#if defined(RICOCHEY_VOYAGE_VIRAGE) && defined(RICOCHEY_QA) && RICOCHEY_QA
            if(cronus90MetalQA&&poseCronus90){
                const int64 cible=poseCronus90->tick;
                bitume::verifier(cible>=partie.etat().Tick,"Retour temporel Cronus90");
                reste=(double(cible-partie.etat().Tick)+.25)/120.;
            }else if(demoMetalQA){
                // Avancer la vraie boucle jusqu'au repère, sans substituer son état.
                // Un témoin redessine exactement le même pas.
                const int64 cible=reference?reference->jeu.etat().Tick:120*Partie::secondesPresentation;
                bitume::verifier(cible>=partie.etat().Tick,"Retour temporel de la Démo");
                reste=(double(cible-partie.etat().Tick)+.25)/120.;
            }else if(campagneQA||(horsEcran&&[choixTitreQA isEqualToString:@"demo"]&&
                [NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_DEMO_COMPLETE"] isEqualToString:@"oui"]))
                reste+=8./120.; // huit pas fixes pour chaque image de contrôle hors écran
            else
#endif
#ifdef RICOCHEY_TRIP
            reste+=(test&&!attract.presentation())||imagetrip::pasFixe()?1./60.:dt;
#else
            reste+=test&&!attract.presentation()?1./60.:dt;
#endif
            while(reste>=1./120.&&etat.ecran==E::Jeu){
#ifdef RICOCHEY_TRIP
                if(departSonTrip)[self sonnerDepartTrip];
                jeutrip::enConfort()=etat.confort;
#endif
                if(etat.demo){
                    const int obstacle=partie.obstructionDemo();
                    if(obstacle){
#if defined(RICOCHEY_QA) && RICOCHEY_QA
                        if(demoObstacleTest){
                            const float oeil=float(partie.etat().Travel)-partie.focale();
                            const bool avant=obstacle==1&&oeil<partie.stage().Gates[0].Z;
                            NSString* chemin=NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_PROFIL"];
                            const bool inchange=profilAvantDemo==profil->progression.ToCompactString()&&
                                [octetsAvantDemo isEqualToData:[NSData dataWithContentsOfFile:chemin]];
                            [self gesteAttract];
                            printf("DEMO OCCLUSION : devant la porte=%d ; retour au titre=%d ; profil intact=%d\n",
                                int(avant),int(etat.ecran==E::Titre),int(inchange));
                            exit(avant&&etat.ecran==E::Titre&&inchange?0:11);
                        }
#endif
                        [self gesteAttract];break;
                    }
                }
                FRicocheyInputFrame in{};
#ifdef RICOCHEY_TRIP
                const bool robotDuJeu=!partie.essai()&&!partie.enTrip();
#elif defined(RICOCHEY_ESSAI)
                const bool robotDuJeu=!partie.essai();
#else
                constexpr bool robotDuJeu=true;
#endif
                if(robotDuJeu&&voyagelootui::pilotageAuto(etat.demo,test,verifierManette,choixVoyageLootQA)){
                    if(attract.presentation())
                        in=partie.presentation90()?partie.pilotePresentation90():partie.pilotePresentation();
#ifdef RICOCHEY_CANDIDAT_VOYAGE
                    else if(piloteVoyage.prevoir(partie)){
                        const auto taille=self.bounds.size;
                        in=piloteVoyage.pas(partie,std::max(1,int(std::lround(taille.width))),
                                                 std::max(1,int(std::lround(taille.height))));
                    }
#endif
                    else in=partie.pilote();
                    if(etat.demo&&!attract.presentation()&&partie.etat().bBallStuck){
                        // Entrée normale de relance ; la démo ne garde pas
                        // l'exemption de collision de la balle collée en avançant.
                        in.bBoost=in.bAdvance=false;in.bLaunch=true;
                    }
                }
                else {
                    using Pad=FRicocheyGamepadControls;
                    const float sensibilite=FRicocheyUserSettings::Sensitivity;
                    using F=jeutrip::Fleches;
                    auto direction=F::masque(left,right,haut,bas);
#ifdef RICOCHEY_TRIP
                    if(partie.enTrip()){
                        direction=appuisTrip.lire(direction);
                        if(manetteActive||direction)viseeRelativeTrip=true;
                    }
#endif
                    if(manetteActive){
                        lisse=Pad::SmoothStick(lisse,Pad::ShapeStick(brut),1.f/120);
                        in.PaddleX=lisse.X*Pad::MovementGain*sensibilite;
                        in.PaddleY=lisse.Y*Pad::MovementGain*sensibilite;
                    }else if(direction){
                        in.PaddleX=F::x(direction)*sensibilite;
                        in.PaddleY=F::y(direction)*sensibilite;
                    }
#ifdef RICOCHEY_TRIP
                    else if(!partie.enTrip()||!viseeRelativeTrip)
#else
                    else
#endif
                        Partie::souris(in,position.x,position.y,1,1);
                    in.bAdvance=avance||avanceTouche||manetteAvance;
                    in.bBoost=boost||boostTouche||manetteBoost;
                    in.bLaunch=lance;lance=NO;
                }
#if defined(RICOCHEY_QA) && RICOCHEY_QA
                if(stressArcade)in.bAdvance=in.bBoost=true;
                if(test&&[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_FANTOME_VOL"] isEqualToString:@"oui"])
                    in.bBoost=false;
                if(!traceArcade.empty()){
                    if(size_t(partie.etat().Tick)>=traceArcade.size()){fprintf(stderr,"Trace arcade terminée sans victoire\n");exit(13);}
                    in=traceArcade[partie.etat().Tick];
                }
#endif
#if defined(RICOCHEY_QA) && RICOCHEY_QA
                if(verifierCroisiere){in.bAdvance=true;in.bBoost=false;in.bPaddleAbsolute=true;in.PaddleX=in.PaddleY=0;}
#endif
#if defined(RICOCHEY_VOYAGE_VIRAGE) && defined(RICOCHEY_QA) && RICOCHEY_QA
                if(campagneQA){
                    const auto& e=partie.etat();
                    in=partie.pilote();
                    in.bBoost=false;in.bAdvance=!e.bBallStuck;in.bLaunch=e.bBallStuck;
                    if(!repriseCourbe&&e.Stage==1&&e.Travel>4000.){
                        in.PaddleX=e.Ball.X>0?-1:1;in.PaddleY=e.Ball.Y>0?-1:1;
                    }
                }
#endif
                etat.avance=in.bAdvance;etat.boost=in.bBoost;
                const int ancienArcade=partie.ciblesArcade(), ancienneSalle=partie.etat().Stage;
#ifdef RICOCHEY_ESSAI
                if(auto* m=partie.essai()){
                    const auto son=son::phaseMusicale();
                    m->battement(son.phaseTemps,son.audible);
                    if(robotEssai){
                        auto c=m->piloter(7,.18f);
                        // Personne aux commandes : la vitre reste dans un coin.
                        if(std::getenv("ESSAI_ABSENT")){c.x=.95f;c.y=.95f;}
                        in={};in.bPaddleAbsolute=true;in.PaddleX=c.x;in.PaddleY=c.y;
                        in.bAdvance=c.avance!=0;in.bLaunch=c.lance!=0;
                    }
                }
#endif
#ifdef RICOCHEY_TRIP
                if(partie.enTrip()&&(robotEssai||etat.demoTrip)){in=partie.piloteTrip(etat.demoTrip?jeutrip::RobotPrisme:scenarioTrip);jeutrip::secouer(in,partie.temps());etat.avance=in.bAdvance;etat.boost=false;}
#endif
                partie.pas(in);
#ifdef RICOCHEY_TRIP
                // Le son lit l'état du trip à chaque pas, puis les faits du pas.
                if(partie.enTrip()){jeutrip::sonner(partie.jeuTrip());[self journalPas];in.bBoost=false;} // ni vaisseau ni poussée
#endif
                etat.boost=in.bBoost&&partie.boost()>.02f&&partie.chocCoque()<=.08f&&!partie.etat().bBallStuck;
                menu.pas(partie);son::pas(partie,etat.boost,!etat.demo||attract.presentation());
                if(partie.arcade()){
                    if(partie.ciblesArcade()!=ancienArcade)effetsVisuels.accentArcade(ERicocheyPowerUpKind::X2);
                    else if(partie.chapitreVoyage(partie.etat().Stage)!=partie.chapitreVoyage(ancienneSalle))effetsVisuels.accentArcade(ERicocheyPowerUpKind::Shield);
                }
                const auto teinte=scene::Scene::paletteNeon(partie.stage().Theme,etat.palette);
                collecteVision.avancer(partie);
                effetsVisuels.pas(partie,{teinte.x,teinte.y,teinte.z,teinte.w},etat.confort,qualiteBasse);
                if(attract.presentation())
                    realisateurDemo.pas(partie,true,etat.confort||basculePleinEcran,
                        a.width,a.height,effetsVisuels.doseCapsule(etat.confort)>.001f);

#if defined(RICOCHEY_QA) && RICOCHEY_QA
                if(captureFrontQA&&!departFrontQA){
                    const auto& ev=partie.evenements();
                    const auto rebond=std::find_if(ev.begin(),ev.end(),[](const auto& e){
                        return e.Type==ERicocheySimEvent::WallBounce&&(e.Aux&1)!=0&&std::abs(e.Ball.Y)<.78;
                    });
                    const auto& contacts=partie.contactsVisuels();
                    const auto porte=std::find_if(contacts.begin(),contacts.end(),[](const auto& c){
                        return c.genre==ContactVisuel::Porte;
                    });
                    const int indice=partie.impactPorte();
                    const auto& portes=partie.stage().Gates;
                    const bool percee=indice>=0&&indice<portes.Num()&&!portes[indice].Holes.empty();
                    const bool solide=capturePorteQA?porte!=contacts.end()&&(!captureOuvertureQA||percee):!contacts.empty();
                    if(captureParoiQA?rebond!=ev.end():solide)for(const auto& f:effetsVisuels.fronts)if(f.age==0.f){
                        if(captureParoiQA){
                            const auto p=fx::Effets::impactParoi(*rebond,partie.etat().Travel,partie.monde());
                            if(std::hypot(f.origine.x-p.x,f.origine.y-p.y,f.origine.z-p.z)>.02f)continue;
                        }
                        if(capturePorteQA){
                            const auto p=fx::Effets::position(porte->bille,porte->surface,partie.monde());
                            if(std::hypot(f.origine.x-p.x,f.origine.y-p.y,f.origine.z-p.z)>.02f)continue;
                        }
                        departFrontQA=images;
                        porteFrontQA=capturePorteQA?indice:-1;
                        printf("FRONT : %s au pas %llu, image %u, source %.2f %.2f %.2f.\n",
                            captureParoiQA?"rebond de paroi":capturePorteQA?"rebond de porte":"contact solide",
                            (unsigned long long)partie.etat().Tick,images,f.origine.x,f.origine.y,f.origine.z);
                        break;
                    }
                }
#endif
                maxEtincelles=std::max(maxEtincelles,effetsVisuels.nombre());
                for(auto& ev:partie.evenements()) {
#ifdef RICOCHEY_CANDIDAT_VOYAGE
                    if(horsEcran&&ev.Type==ERicocheySimEvent::PowerUp)
                        printf("COLLECTE section=%d tick=%lld\n",partie.etat().Stage+1,(long long)partie.etat().Tick);
#endif
                    if(ev.Type==ERicocheySimEvent::GateHit||ev.Type==ERicocheySimEvent::ObstacleHit||ev.Type==ERicocheySimEvent::BumperHit)++impacts;
                }
                reste-=1./120.;
                if(partie.voyageLong()&&!partie.victoire()&&partie.etat().Stage!=ancienneSalle)[self enregistrerPointVoyage];
#if defined(RICOCHEY_QA) && RICOCHEY_QA
#ifdef RICOCHEY_VOYAGE_VIRAGE
                if(campagneQA&&partie.etat().Stage!=ancienneSalle){
                    bool invalide=false;
                    const auto lu=profil->lireVoyageLoot(invalide);
                    bitume::verifier(!invalide&&lu&&lu==partie.pointVoyageLoot()&&lu->reprise==partie.sauvegardeVoyage(),"Sas absent du disque");
                    if(ancienneSalle==0)gardeCourbe=lu;
                    printf("SAS %d tick=%lld vies=%d score=%d\n",lu->reprise.section+1,(long long)lu->reprise.tick,lu->reprise.vies,lu->reprise.score);
                    break;
                }
#endif
                if(ecritureVoyageQA&&partie.etat().Stage==1){
                    dispatch_sync(fileVoyage,^{});
                    bool invalide=false;
                    auto lu=profil->lireVoyage(invalide);
                    const bool ok=!invalide&&lu&&*lu==partie.sauvegardeVoyage();
                    printf("SAUVEGARDE VOYAGE NATIVE : section=%d score=%d vies=%d ; identique=%d.\n",
                        partie.etat().Stage+1,partie.etat().Score,partie.etat().Lives,int(ok));
                    exit(ok?0:17);
                }
#endif
                if(partieProfil&&dernierStageProfil>=0&&partie.etat().Stage!=dernierStageProfil){
                    const bool ferro=partie.bareme()==ERicocheyBareme::Ferro;
                    auto& records=ferro?profil->recordsFerro:profil->progression;
                    records.RegisterStageClear(partie.etat().Mode,dernierStageProfil,partie.etat().Score);
                    if(ferro&&!profil->sauverRecordsFerro())fprintf(stderr,"Mindball : records FERRO non écrits.\n");
                    dernierStageProfil=partie.etat().Stage;
                    [self rafraichirProgression];[self enregistrerProfil];
                }
#ifdef RICOCHEY_TRIP
                if(etat.demoTrip&&partie.perdu()){[self accueilTrip];break;}
#endif
                if(etat.demo){
                    const unsigned dureeDemo=partie.presentation90()?Partie::secondesPresentation90:Partie::secondesPresentation;
                    if(attract.aRendre(t,partie.perdu()||partie.victoire())||
                        (attract.presentation()&&partie.etat().Tick>=120*dureeDemo))
                        [self gesteAttract];
                }else if(partie.victoire()){[self terminerPartie:YES];etat.ecran=E::Victoire;}
                else if(partie.perdu()){
                    [self terminerPartie:NO];etat.ecran=E::Fin;
#ifdef RICOCHEY_TRIP
                    finTrip=CACurrentMediaTime();fonduFinTrip=0.f;
#endif
                }
            }
        }
        if(etat.ecran==E::Victoire||etat.ecran==E::Fin){
            effetsVisuels.avancer(float(dt),etat.confort);
            menu.tempsEffets(float(dt));
#ifdef RICOCHEY_TRIP
            fonduFinTrip=std::min(1.f,fonduFinTrip+float(test?1./60.:dt)/.3f);
#endif
        }
        if(etat.demo&&attract.aRendre(t,false))[self gesteAttract];
        son::ambiance(etat.ecran==E::Jeu&&(!etat.demo||attract.presentation()),etat.boost,partie.etat().Lives,partie.arcade()?partie.ciblesArcade():-1);
        son::filtreBonus(etat.ecran==E::Jeu&&(!etat.demo||attract.presentation())?effetsVisuels.deformationSon(etat.confort):0.f,effetsVisuels.capsuleSon,
                         son::VarianteCapsule::Classique,etat.confort);
        if(etat.ecran!=E::Pause){
            const bool enVol=etat.ecran==E::Jeu&&(!etat.demo||attract.presentation());
            const int atelier=enVol?partie.stage().Theme.AtelierMusical:-1;
            if(atelier>=0)son::infini(atelier);
            else {
                const bool voyage=partie.arcade()&&(enVol||etat.ecran==E::Victoire);
                son::voyage(voyage,partie.ciblesArcade(),partie.chapitreVoyage(partie.etat().Stage),etat.ecran==E::Victoire,partie.boost()>.38f,partie.etat().PierceTime>0,partie.polariteVoyage());
            }
        }
#if defined(RICOCHEY_QA) && RICOCHEY_QA
        if(demoTest&&!demoObstacleTest&&etat.demo&&partie.etat().Tick>=60){
            const auto avant=partie.etat();
            const bool automatique=avant.Tick>=60&&avant.Travel>20&&avant.Stage==0&&!partieProfil;
            auto e=[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0
                timestamp:t windowNumber:self.window.windowNumber context:nil characters:@"\r"
                charactersIgnoringModifiers:@"\r" isARepeat:NO keyCode:36];
            [self keyDown:e];
            auto rep=[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0
                timestamp:t windowNumber:self.window.windowNumber context:nil characters:@"\r"
                charactersIgnoringModifiers:@"\r" isARepeat:YES keyCode:36];
            [self keyDown:rep];
            [self fermerPartie]; // quitter après un retour titre ne récrit pas le profil.
            auto chemin=NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_PROFIL"];
            const bool inchange=profilAvantDemo==profil->progression.ToCompactString()&&
                [octetsAvantDemo isEqualToData:[NSData dataWithContentsOfFile:chemin]];
            printf("DEMO : stage=%d ; distance=%.2f ; geste Entrée consommé=%d ; profil identique=%d\n",
                avant.Stage+1,avant.Travel,int(etat.ecran==E::Titre&&!etat.demo),int(inchange));
            exit(automatique&&etat.ecran==E::Titre&&!etat.demo&&inchange?0:7);
        }
        if(demoTest&&images>=720){fprintf(stderr,"Démo QA non déclenchée\n");exit(8);}
#endif
        self.clearColor=MTLClearColorMake(.002,.003,.008,1);
        auto cmd=[file commandBuffer];
        if(!cmd)throw std::runtime_error("Tampon de commandes Metal indisponible.");
        const bool enJeu=etat.ecran>=E::Jeu;
        const float rect[4]={0,0,1,1};
        const bool presentation=etat.ecran==E::Jeu&&etat.demo&&attract.presentation()&&!partieProfil;
        const bool cadreNavette=realisationdemo::format(a.width,a.height)&&!etat.confort&&!basculePleinEcran;
        const auto plan=realisateurDemo.plan;
#if defined(RICOCHEY_VOYAGE_VIRAGE) && defined(RICOCHEY_QA) && RICOCHEY_QA
        std::optional<fx::Effets> effetsAvantRetrait;
        if(reference){
            bitume::verifier(presentation&&!profil&&partie.etat().Tick==reference->jeu.etat().Tick&&
                partie.trajectoireQA()==reference->jeu.trajectoireQA()&&plan.genre==reference->plan.genre&&
                etat.boost==reference->boost&&effetsVisuels.doseCapsule(false)==reference->effets.doseCapsule(false),
                "Le client ne suit plus la présentation");
            if(retraitDemo=="onde"||retraitDemo=="capsule"){
                effetsAvantRetrait=effetsVisuels;
                if(retraitDemo=="onde")effetsVisuels.fronts={};
                else {effetsVisuels.arcade=0;effetsVisuels.capsuleSon=ERicocheyPowerUpKind::Other;}
            }
        }
#endif
        // Préparer le véritable vaisseau aussi tôt que possible ; aucune
        // géométrie ajoutée lors de la simulation ou de la coupe.
        if(presentation&&cadreNavette&&!lotsNavette[0]){
            const auto maille=navetter01::maillage<Sommet>();
            for(size_t k=0;k<maille.size();++k){
                lotsNavette[k]=[self.device newBufferWithBytes:maille[k].data()
                    length:maille[k].size()*sizeof(Sommet) options:MTLResourceStorageModeShared];
                sommetsNavette[k]=maille[k].size();
                if(!lotsNavette[k])break;
            }
        }
        const bool montrerNavette=presentation&&cadreNavette&&bool(plan)&&
                                   lotsNavette[navetter01::Verriere]!=nil;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
        NSString* verificationNavette=test?NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_OUVERTURE_NAVETTE"]:nil;
        NSString* photoNavette=nil;
        const bool verifierFilm=test&&[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_FILM_VRAI"] isEqualToString:@"oui"];
        if(verifierFilm&&presentation){
            const auto tick=partie.etat().Tick;
            const int genre=montrerNavette?int(plan.genre):0;
            if(genre!=dernierPlanDemoQA){
                printf("FILM VRAI : pas %lld secteur %d angle %d précédent %lld pas.\n",
                    (long long)tick,partie.etat().Stage+1,genre,
                    (long long)(tick-debutPlanDemoQA));
                dernierPlanDemoQA=genre;debutPlanDemoQA=tick;
            }
            if(tick-debutPlanDemoQA>=30&&!(plansDemoQA&(1u<<genre))){
                photoNavette=[NSString stringWithFormat:@"Film-%d.png",genre];
                plansDemoQA|=1u<<genre;
            }
        }
        if(verificationNavette&&presentation){
            const auto& e=partie.etat();
            if(montrerNavette&&navetteImagesQA++==0){
                photoNavette=@"Navette-Dehors.png";
                printf("DÉMO NAVETTE : extérieur au tick %lld, trajet %.3f, vue %.0fx%.0f (%zux%zu GPU), profil=%d.\n",
                  (long long)e.Tick,e.Travel,a.width,a.height,sortieQA.width,sortieQA.height,int(partieProfil));
            }
            if(!navetteCockpitQA&&!montrerNavette&&navetteImagesQA>0){
                photoNavette=@"Navette-Cockpit.png";navetteCockpitQA=true;
                printf("DÉMO NAVETTE : cockpit au tick %lld, trajet %.3f.\n",(long long)e.Tick,e.Travel);
            }
        }
#endif
        id<MTLTexture> imageFinale=sceneHDR; // ce que lisent le halo, l'étalonnage et le verre des panneaux
        if(enJeu){
#ifdef RICOCHEY_TRIP
            // L'essai dessine le jeu dans une image plafonnée, agrandie d'un coup par l'étalonnage ;
            // l'affichage, lui, est composé après, à la définition de l'écran.
            auto taille=imagetrip::plafonner(sortieQA.width,sortieQA.height,!partie.enTrip()||etat.pleineDefinition);
            marcheTrip=0;
            if(partie.enTrip()&&!etat.pleineDefinition&&ciblesTrip.preparer(self.device,{taille.width,taille.height},echantillons)){
                // Image souple : la marche choisie par la règle, avec ses images de travail déjà prêtes.
                const int nombre=int(ciblesTrip.marches.size());
                if(soupleTrip.derniere()!=nombre-1)soupleTrip.echelle(nombre);
                marcheTrip=imagetrip::marcheImposee()>=0?std::min(imagetrip::marcheImposee(),nombre-1):soupleTrip.marche();
                const auto& m=ciblesTrip.marches[size_t(marcheTrip)];
                taille={m.largeur,m.hauteur};
                using C=imagetrip::Cibles;
                const auto& c=ciblesTrip.jeux[size_t(marcheTrip)].t;
                sceneHDR=c[C::Scene];haloHDR=c[C::Halo];sceneMulti=c[C::Multi];sceneMultiZ=c[C::MultiZ];sceneZ=c[C::SceneZ];
                sceneVoile=c[C::Voile];presencesHDR=c[C::Presences];presencesZ=c[C::PresencesZ];refletHDR=c[C::Reflet];refletZ=c[C::RefletZ];
            }else if(!ciblesTrip.jeux.empty())ciblesTrip={}; // pleine définition : le jeu reprend des images à lui
            imageTrip=CGSizeMake(taille.width,taille.height);
            const auto w=taille.width,h=taille.height;
#else
            const auto w=sortieQA.width,h=sortieQA.height;
#endif
            if(!sceneHDR||sceneHDR.width!=w||sceneHDR.height!=h){
                auto d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float width:w height:h mipmapped:NO];
                d.storageMode=MTLStorageModePrivate;d.usage=MTLTextureUsageRenderTarget|MTLTextureUsageShaderRead;
                sceneHDR=[self.device newTextureWithDescriptor:d];
#ifdef RICOCHEY_TRIP
                d.width=imagetrip::coteHalo(w);d.height=imagetrip::coteHalo(h);
#else
                d.width=std::max<NSUInteger>(1,w/4);d.height=std::max<NSUInteger>(1,h/4);
#endif
                d.usage=MTLTextureUsageShaderWrite|MTLTextureUsageShaderRead;
                haloHDR=[self.device newTextureWithDescriptor:d];
                bitume::verifier(sceneHDR&&haloHDR,"Surfaces HDR indisponibles");
                if(echantillons>1){
                    auto multi=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float width:w height:h mipmapped:NO];
                    multi.textureType=MTLTextureType2DMultisample;multi.sampleCount=echantillons;
                    multi.storageMode=MTLStorageModePrivate;multi.usage=MTLTextureUsageRenderTarget;
#ifdef RICOCHEY_TRIP
                    sceneMulti=imagetrip::Cibles::individuelle(self.device,multi);
#else
                    sceneMulti=[self.device newTextureWithDescriptor:multi];
#endif
                    multi.pixelFormat=MTLPixelFormatDepth32Float;
#ifdef RICOCHEY_TRIP
                    sceneMultiZ=imagetrip::Cibles::individuelle(self.device,multi);
#else
                    sceneMultiZ=[self.device newTextureWithDescriptor:multi];
#endif
                    bitume::verifier(sceneMulti&&sceneMultiZ,"Anticrénelage HDR indisponible");
                }
#ifdef RICOCHEY_TRIP
                sceneZ=sceneVoile=presencesHDR=presencesZ=nil; // refaites à la nouvelle taille au premier besoin
#endif
            }
            bool fondu=true,atmosphere=true,repere=true,spectacle=true,condensation=true,galeries=false,lodAtelier=true;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            fondu=!test||![NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_FONDU"] isEqualToString:@"non"];
            atmosphere=!test||![NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_PROFONDEUR"] isEqualToString:@"non"];
            repere=!test||![NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_TEMPO"] isEqualToString:@"non"];
            spectacle=!test||![NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_SPECTACLE"] isEqualToString:@"non"];
            condensation=!test||![NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_CONDENSATION"] isEqualToString:@"non"];
            // Les galeries vitrées restent des scènes de comparaison, non jouables
            // via la version normale. Le témoin impose les parois pleines.
            galeries=test&&!ondeMetalQA&&!visionsMetalQA&&!rythmeMetalQA&&!demoMetalQA&&![NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_BASSIN"] isEqualToString:@"non"]&&
                (NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_POSE"]!=nil||
                 [NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_FANTOME_VOL"] isEqualToString:@"oui"]);
            lodAtelier=!test||![NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_LOD_ATELIER"] isEqualToString:@"non"];
#endif
#ifdef RICOCHEY_ESSAI
            galeries=partie.essai()!=nullptr;
            if(robotEssai&&!test&&dt>0)ecartsEssai.push_back(dt*1000);
#endif
            const fx::Effets* effetsDuMonde=&effetsVisuels;
            bool vueFixe=gele;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            // Le temps de la simulation est figé, la caméra reste celle du Voyage.
            if(ondeMetalQA||visionsMetalQA||rythmeMetalQA||demoMetalQA||cronus90MetalQA)vueFixe=false;
            // Une dose explicitement fixée isole le compositeur, sans les
            // autres lumières et particules produites par la collecte.
            if(test&&gele&&NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_MIRAGE_AGE"])
                effetsDuMonde=nullptr;
#endif
            if(etat.demo||vueFixe||etat.ecran==E::Titre)suiviSasMobile={};
            bool activerBaie=true;
            if(test&&[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_BAIE"] isEqualToString:@"non"]){
                galeries=false;activerBaie=false;
            }
            sceneJeu.construire(partie,a.width,a.height,etat.palette,etat.confort,effetsDuMonde,fondu,atmosphere,
                repere,spectacle,condensation,galeries,lodAtelier,etat.demo||vueFixe||etat.ecran==E::Titre?nullptr:&suiviSasMobile,
                !etat.demo&&!vueFixe&&etat.ecran>=E::Jeu,qualiteBasse,activerBaie);
#ifdef RICOCHEY_TRIP
            // Les objets du trip et les vitres jumelles, avec les formes du jeu.
            const bool astralTrip=imagetrip::astral(partie.enTrip());
            jeutrip::dessiner(sceneJeu,partie);
            jeutrip::viderCouloir(sceneJeu,partie);
#endif
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            if(test&&gele&&[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_MIRAGE_MULTI"] isEqualToString:@"oui"]){
                // Deux billes supplémentaires pour la photo app native :
                // vues par le vrai moteur, aucun changement de simulation.
                const auto& c=sceneJeu.vue;
                const float f=c.projection.z/c.monde.y, aspect=c.projection.x/c.projection.y;
                for(scene::V uvz:{scene::V{.141f,.241f,519.f,0},scene::V{.864f,.746f,560.f,0}}){
                    sceneJeu.poser(scene::Bille,scene::Chrome,
                        {c.oeil.x+(2.f*uvz.x-1.f)*uvz.z*aspect/f,
                         c.oeil.y+(2.f*uvz.y-1.f)*uvz.z/f,c.oeil.z+uvz.z},
                        {54,54,54},{1,1,1,1});
                }
            }
#endif
            if(montrerNavette){
                sceneJeu.vue.oeil={plan.oeil.x,plan.oeil.y,plan.oeil.z,0.f};
                sceneJeu.vue.projection.z=plan.focale;
            }
            const auto sonVisible=son::phaseMusicale();
            bool vibre=!gele&&sonVisible.audible&&etat.musiqueActive&&etat.musique>0&&
                       etat.ecran==E::Jeu&&(!etat.demo||attract.presentation())&&!etat.confort;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            // Comparaison des pixels du seul choc : la phase audio du
            // matériel reste asynchrone par rapport au pas déterministe.
            if(detailAmorceQA)vibre=false;
#endif
            if(vibre){
#if defined(RICOCHEY_QA) && RICOCHEY_QA
                if(test&&sonVisible.phaseTemps!=dernierTempsMusical){
                    ++phasesAudioQA;
                    if(sonVisible.phaseTemps+0.5f<dernierTempsMusical)++passagesTempsQA;
                }
#endif
                dernierTempsMusical=sonVisible.phaseTemps;
                derniereMesureMusicale=sonVisible.phaseMesure;
            }
            intensiteTempo=etat.confort?0.f:std::lerp(intensiteTempo,vibre?1.f:0.f,float(std::min(1.,dt*8.)));
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            const float basseAvant=intensiteBasses;
#endif
            // Le décor suit le dernier tampon terminé. La caméra, le
            // HUD et les collisions ne reçoivent jamais cette valeur.
            intensiteBasses=etat.confort?0.f:std::lerp(intensiteBasses,vibre?sonVisible.basses:0.f,
                float(std::min(1.,dt*22.)));
            sceneJeu.reflet.rythme={dernierTempsMusical,derniereMesureMusicale,intensiteTempo,intensiteBasses};
#ifdef RICOCHEY_TRIP
            if(partie.enTrip())jeutrip::accorderCadre(sceneJeu,intensiteBasses,dernierTempsMusical,
                vibre&&!trip::horsJeu(trip::courant())&&partie.jeuTrip().vive<.01f);
#endif
            sceneJeu.reflet.pulsation=pulsationVoyage.suivre(sonVisible,float(dt),vibre&&partie.voyageLong());
#ifdef RICOCHEY_ESSAI
            if(const auto* m=partie.essai()){
                cristaux.preparer(*m,sceneJeu.vue.oeil,partie.demiRaquette(),
                    etat.ecran==E::Pause?0.f:test?1.f/60.f:float(dt),partie.temps(),
                    dernierTempsMusical,intensiteBasses*intensiteTempo,etat.confort);
                cristaux.envoyer(self.device);
            }
#endif
#if defined(RICOCHEY_QA) && RICOCHEY_QA && defined(RICOCHEY_VOYAGE_VIRAGE)
            if(poseRythme){
                sceneJeu.reflet.rythme=poseRythme->rythme;
                sceneJeu.reflet.pulsation=poseRythme->pulsation;
            }
#endif
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            if(test){
                maximumBassesQA=std::max(maximumBassesQA,intensiteBasses);
                if(std::abs(basseAvant-intensiteBasses)>.003f)++variationsBassesQA;
            }
#endif
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            if(test&&!ondeImpactVerifieeQA&&sceneJeu.reflet.onde.w>.16f&&
               [NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_ONDE_IMPACT"] isEqualToString:@"oui"]){
                const auto o=sceneJeu.reflet.onde;
                printf("ONDE IMPACT NATIVE : source monde (%.2f,%.2f,%.2f), progression %.3f.\n",o.x,o.y,o.z,o.w-.001f);
                ondeImpactVerifieeQA=true;
            }
#endif

#if defined(RICOCHEY_QA) && RICOCHEY_QA
            if(bancVolume){
                sceneJeu.objets.clear();sceneJeu.portes.clear();
                sceneJeu.reflet={};sceneJeu.contactsSol={};
                sceneJeu.reflet.atmosphere={.00012f,0,.68f,1.f};
                sceneJeu.reflet.sections={7000.f,0,0,0};
                sceneJeu.vue.oeil={0,0,-392.f,0};sceneJeu.vue.monde.z=0;
                sceneJeu.vue.neon={.26f,.70f,1.f,1.f};
            }
#endif
            std::vector<const scene::Dessin*> fondus;
            for(const auto& o:sceneJeu.objets)
                if(o.pose.teinte.w<1.f&&(int(o.pose.centre.w)==scene::Porte||int(o.pose.centre.w)==scene::Obstacle))fondus.push_back(&o);
            std::stable_sort(fondus.begin(),fondus.end(),[](const auto* x,const auto* y){
                const auto prof=[](const scene::Dessin& o){
                    return o.pose.centre.z+(o.porte>=0?.5f*o.pose.angles.w:0.f);
                };
                return prof(*x)>prof(*y);
            });
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            if(test&&[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_SUIVI_FONDU"] isEqualToString:@"oui"]&&
                partie.etat().Stage==int(departQA)&&partie.stage().Gates.Num()>0){
                const auto& gate=partie.stage().Gates[0];
                const float fin=gate.Z+std::clamp(gate.Thickness,40.f,700.f);
                const float z=float(partie.etat().Travel),oeil=sceneJeu.vue.oeil.z;
                float alpha=-1.f;
                for(const auto& o:sceneJeu.objets)if(o.porte>=0&&sceneJeu.portes[o.porte].cle==0){
                    alpha=o.pose.teinte.w;break;
                }
                if(z>=gate.Z-400.f&&oeil<=fin+180.f)
                    printf("FONDU %u %.3f %.3f %.3f %.3f %.6f\n",images,z,oeil,gate.Z,fin,alpha);
            }
#endif
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            if(test&&[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_SUIVI_TEMPO"] isEqualToString:@"oui"]){
                const int cible=std::max(0,[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_PORTE"] intValue]-1);
                for(const auto& o:sceneJeu.objets)if(o.porte>=0&&sceneJeu.portes[o.porte].cle==cible){
                    const auto& g=sceneJeu.portes[o.porte];
                    if(g.trous.Num()==1){
                        const auto& h=g.trous[0];const auto& a=o.pose.ouvertures[0].cadre;
                        printf("TEMPO %u %.6f %.5f %.5f %.5f %.5f %.5f %.5f %.5f %.5f\n",
                            images,partie.temps(),h.X,h.Y,h.Width,h.Height,a.x,a.y,a.z,a.w);
                    }
                    break;
                }
            }
#endif
            poses=unsigned(sceneJeu.objets.size());
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            if(bancVolume)poses=volumeMobile?16:10;
#endif
            if(dernierStageGPU!=partie.etat().Stage){portesGPU.clear();dernierStageGPU=partie.etat().Stage;}
            const auto lumiere=effetsVisuels.lumiere(etat.confort);
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            if(ondeAxialeQA&&partie.arcade()&&!etat.confort){
                sceneJeu.reflet.sections.z=lumiere.position.z;
                sceneJeu.reflet.sections.w=std::min(.85f,lumiere.position.w);
            }
#endif
#ifdef RICOCHEY_VIRAGES_LOCAL
            const auto debutCartes=virageslocal::Horloge::now();
#endif
            auto cartes0=[self charger:[NSString stringWithUTF8String:sceneJeu.textures[0].c_str()]];
            auto cartes1=[self charger:[NSString stringWithUTF8String:sceneJeu.textures[1].c_str()]];
#ifdef RICOCHEY_VIRAGES_LOCAL
            if(mesureLocale&&virages&&(framesLocales==0||framesLocales==261))
                printf("PROFIL textures %u %.6f\n",framesLocales+1,virageslocal::ms(debutCartes));
#endif
            const bool reflets=!sansRefletQA&&!qualiteBasse&&!montrerNavette
#if defined(RICOCHEY_QA) && RICOCHEY_QA
                &&!bancVolume
#endif
#ifdef RICOCHEY_TRIP
                &&imagetrip::refletSol(trip::courant(),etat.confort)
#endif
                ;
            const float solY=sceneJeu.vue.monde.y-3.5f;
            const auto rw=std::max<NSUInteger>(1,w/2),rh=std::max<NSUInteger>(1,h/2);
            if(reflets&&(!refletHDR||refletHDR.width!=rw||refletHDR.height!=rh)){
                auto d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float width:rw height:rh mipmapped:YES];
                d.storageMode=MTLStorageModePrivate;d.usage=MTLTextureUsageRenderTarget|MTLTextureUsageShaderRead;
                refletHDR=[self.device newTextureWithDescriptor:d];
                d.pixelFormat=MTLPixelFormatDepth32Float;d.mipmapLevelCount=1;d.usage=MTLTextureUsageRenderTarget;
#ifdef RICOCHEY_TRIP
                refletZ=imagetrip::Cibles::individuelle(self.device,d);
#else
                refletZ=[self.device newTextureWithDescriptor:d];
#endif
                bitume::verifier(refletHDR&&refletZ,"Surfaces de reflet indisponibles");
            }
            bool reliefActif=true,cockpitActif=true;
            bool eclairageCockpit=true;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            reliefActif=!test||![NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_RELIEF_3D"] isEqualToString:@"non"];
            cockpitActif=(!test||![NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_COCKPIT_3D"] isEqualToString:@"non"])&&
                         (!navetteVolumeQA||defiQA->coqueVisible());
            eclairageCockpit=!test||![NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_COCKPIT_LUMIERE"] isEqualToString:@"non"];
#endif
            bool optiqueSas=true;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            if(test){
                const auto env=NSProcessInfo.processInfo.environment;
                optiqueSas=![env[@"RICOCHEY_QA_PRISMES_SAS"] isEqualToString:@"non"];
                if([env[@"RICOCHEY_QA_OCULUS"] isEqualToString:@"non"])
                    for(auto& o:sceneJeu.objets)if(o.porte>=0)o.pose.ouvertures[0].rotation.w=0.f;
            }
#endif
            vitrailvortex::Appui prisme{};
            float doseSas=0.f;
            if(optiqueSas&&collecteVision.dose(effetsVisuels,etat.confort)>.001f){
                if(partie.ancreVoyage(5))prisme=vitrailvortex::appui(sceneJeu,0.f);
                else if(partie.suivant()&&partie.ancreVoyage(5,partie.indiceSuivant()))
                    prisme=vitrailvortex::appui(sceneJeu,partie.stage().Span);
                if(prisme.porte)doseSas=collecteVision.dose(effetsVisuels,etat.confort);
            }
            const auto familleSas=doseSas>.001f?vitrailvortex::vision(collecteVision.genre):vitrailvortex::Aucune;
            const auto tickVision=partie.etat().Tick;
            float ageVision=tickVision<collecteVision.tickCollecte?0.f:
                float((tickVision-collecteVision.tickCollecte)*FRicocheySimulation::FixedDeltaSeconds);
            bool projectionSol=true;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            if(test){
                const auto env=NSProcessInfo.processInfo.environment;
                projectionSol=![env[@"RICOCHEY_QA_ILLUSION_SOL"] isEqualToString:@"non"];
                if(NSString* t=env[@"RICOCHEY_QA_ILLUSION_AGE"])ageVision=t.floatValue;
            }
#endif
            const auto illusion=projectionSol?illusionsol::params(collecteVision,
                effetsVisuels,sceneJeu.vue,etat.confort,ageVision):scene::V{};
            struct {scene::V dose;std::array<float,16> sas;} volumeCapsule{};
#ifdef RICOCHEY_TRIP
            // Image des trips : l'état unique est lu ici, une fois par image, puis
            // envoyé aux nuanceurs. Pendant un trip c'est lui qui transforme le
            // couloir : la vision chronométrée de la capsule se tait.
            if(partie.enTrip()&&!imagetrip::pasFixe()&&trip::finie(trip::courant()))
                imagetrip::avancerMatin(test?1.f/60.f:float(dt));
            const auto& etatTrip=trip::courant();
            if(avecLieux){imagetrip::lieux().preparer(etatTrip);[self poserLieu:etatTrip confort:etat.confort];}
            const bool tripRelief=imagetrip::relief(etatTrip);
            const float doseCapsule=imagetrip::enTrip(etatTrip)?0.f:effetsVisuels.doseCapsule(etat.confort);
            float bouleTrip[4]{},vitreTrip[4]{sceneJeu.reflet.raquette.x,sceneJeu.reflet.raquette.y,
                float(partie.etat().Travel)+FRicocheyOriginalArtSpec::PaddleDepth,partie.demiRaquette()};
            // La boule manquée qui file derrière la vitre n'est pas « la boule » : prise pour elle,
            // elle passait tout près de l'œil et son ombre couvrait l'image, puis disparaissait d'un
            // coup avec elle (28 % de lumière en plus en une image, 0,9 s après chaque raté).
            if(!partie.enTrip()||!partie.etat().bServiceDiffere)
            for(const auto& o:sceneJeu.objets)if(o.forme==scene::Bille&&int(o.pose.centre.w)==scene::Chrome){
                bouleTrip[0]=o.pose.centre.x;bouleTrip[1]=o.pose.centre.y;bouleTrip[2]=o.pose.centre.z;
                bouleTrip[3]=.5f*o.pose.taille.x;break;
            }
            const bool tripEnvolPlein=imagetrip::envolPlein(etatTrip,etat.confort)||imagetrip::couloirCache(etatTrip,etat.confort);
            auto tamponTrip=imagetrip::tampon(etatTrip,imagetrip::battement(dernierTempsMusical,
                derniereMesureMusicale,intensiteTempo,etatTrip.genre),etat.confort,bouleTrip,vitreTrip,
                2.f*sceneJeu.vue.monde.y/std::max(1.f,sceneJeu.vue.projection.z*float(h)),
                astralTrip,float(w)/std::max(1.f,float(h)));
            if(partie.enTrip()){
                const auto& tour=partie.jeuTrip().tour;
                tamponTrip.tour[0]=tour.x;tamponTrip.tour[1]=tour.y;tamponTrip.tour[2]=tour.z;tamponTrip.tour[3]=tour.age;
            }
            imagetrip::cloisons(tamponTrip,sceneJeu,partie.jeuTrip());
            jeutrip::signaler(tamponTrip,partie);
#else
            constexpr bool tripRelief=false;
            const float doseCapsule=effetsVisuels.doseCapsule(etat.confort);
#endif
            using FamilleBonus=ERicocheyPowerUpKind;
            const auto capsuleVolume=effetsVisuels.capsuleSon;
            bool premiersReliefs=true;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            if(test&&[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_RELIEFS_PRECOCES"] isEqualToString:@"non"])
                premiersReliefs=false;
#endif
            using Relief=fx::Effets::Relief;
            int varianteVolume=fx::Effets::reliefCapsule(capsuleVolume,premiersReliefs);
            const bool sculpter=doseCapsule>.001f&&fx::Effets::visionSculptee(capsuleVolume);
            const bool conte=doseCapsule>.001f&&varianteVolume==Relief::Conte;
            const bool prismeFractal=doseCapsule>.001f&&varianteVolume==Relief::Cristaux;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            if(capsuleVolume==FamilleBonus::Ganja&&test&&[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_DUB_VISUEL"] isEqualToString:@"non"])
                varianteVolume=0;
#endif
            if(doseCapsule>.001f||sceneJeu.reflet.pulsation.x>.001f||tripRelief){
                std::vector<std::pair<float,float>> repere;
                repere.reserve(sceneJeu.portes.size());
                for(const auto& o:sceneJeu.objets)if(o.porte>=0){
                    const float z=o.pose.centre.z;
                    repere.emplace_back(std::abs(z-sceneJeu.vue.oeil.z),z);
                }
                std::sort(repere.begin(),repere.end());
                const auto n=std::min(repere.size(),volumeCapsule.sas.size());
                for(size_t i=0;i<n;++i)volumeCapsule.sas[i]=repere[i].second;
                volumeCapsule.dose={doseCapsule,effetsVisuels.dureeVision*(1.f-effetsVisuels.arcade),
                                    float(effetsVisuels.motif+varianteVolume),float(n)};
#if defined(RICOCHEY_QA) && RICOCHEY_QA
                if(test&&[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_VOLUME_TEINTE"] isEqualToString:@"non"])
                    volumeCapsule.dose.z+=4.f; // même volume, lumière normale pour le comparatif.
#endif
            }
            static_assert(sizeof(volumeCapsule)==5*sizeof(scene::V));
            // Vrai choix bleu uniquement : un matériau de paroi, pas un écran HUD.
            bool glyphes=collecteVision.active&&collecteVision.genre==FamilleBonus::RealiteBleue&&
                capsuleVolume==FamilleBonus::RealiteBleue&&doseCapsule>.001f;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            if(test&&[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_GLYPHES"] isEqualToString:@"non"])
                glyphes=false;
#endif
            const scene::V matrice{glyphes?doseCapsule:0.f,ageVision,
                dernierTempsMusical,intensiteTempo};
#ifdef RICOCHEY_TRIP
            // Une cloison dont l'ouverture bouge est retaillée, une demi-milliseconde chacune, et il y en a cinq à la fois :
            // on les taille ensemble, une par cœur, et seulement quand leur bord a bougé d'un tiers de pixel.
            const auto jeuPorte=[&](const scene::Dessin& o){
                return partie.enTrip()?.33f*tamponTrip.reglages[1]*std::max(0.f,o.pose.centre.z-sceneJeu.vue.oeil.z):0.f;
            };
            if(partie.enTrip()&&!tripEnvolPlein){
                struct Taille {PorteGPU* g;const scene::PorteActive* p;bool dense;std::vector<portes::Sommet> mesh;};
                std::vector<Taille> tailles;
                for(const auto& o:sceneJeu.objets)if(o.porte>=0){
                    const auto& p=sceneJeu.portes[o.porte];auto& g=portesGPU[p.cle];
                    const bool dense=sculpter||tripRelief||reliefsolide::dalle(o.pose.centre.z,p.epaisseur,sceneJeu.reflet.onde)||
                                     reliefsolide::dalle(o.pose.centre.z,p.epaisseur,sceneJeu.reflet.ondeBis);
                    if((g.dense!=dense||!g.meme(p,jeuPorte(o)))&&std::none_of(tailles.begin(),tailles.end(),[&](const Taille& t){return t.g==&g;}))
                        tailles.push_back({&g,&p,dense,{}});
                }
                if(!tailles.empty()){
                    auto* t=tailles.data();
                    dispatch_apply(tailles.size(),dispatch_get_global_queue(QOS_CLASS_USER_INTERACTIVE,0),^(size_t i){
                        const auto& p=*t[i].p;
                        t[i].mesh=portes::maillage(p.largeur,p.hauteur,p.epaisseur,p.trous);
                        if(t[i].dense)t[i].mesh=reliefporte::densifier(t[i].mesh);
                    });
                    for(auto& x:tailles){
                        if(x.mesh.empty())continue; // la passe du dessin la retentera et s'en passera
                        auto& g=*x.g;const auto& p=*x.p;
                        g.dense=x.dense;
                        g.buffer=[self.device newBufferWithBytes:x.mesh.data() length:x.mesh.size()*sizeof(portes::Sommet) options:MTLResourceStorageModeShared];
                        bitume::verifier(g.buffer!=nil,"Tampon de porte indisponible");
                        g.taille=x.mesh.size();g.w=p.largeur;g.h=p.hauteur;g.profondeur=p.epaisseur;g.trous=p.trous;
                    }
                }
                static const bool trace=std::getenv("TRIP_TAILLES")!=nullptr;
                if(trace)printf("tailles %zu\n",tailles.size());
            }
#endif
            auto rendre=[&](MTLRenderPassDescriptor* p,bool miroir){
                auto enc=[cmd renderCommandEncoderWithDescriptor:p];
                if(miroir&&rh>=8){
                    const auto limite=rh/2-3;
                    [enc setScissorRect:MTLScissorRect{0,limite,rw,rh-limite}];
                }
                const float plan[4]={miroir?1.f:0.f,solY,reflets&&!miroir?float(w):0.f,reflets&&!miroir?float(h):0.f};
                [enc setVertexBytes:&sceneJeu.vue length:sizeof sceneJeu.vue atIndex:2];
                const float planNavette[]{-1.f,plan[1],realisateurDemo.plan.lacet,realisateurDemo.plan.tangage};
                [enc setVertexBytes:montrerNavette&&!miroir?planNavette:plan length:sizeof plan atIndex:3];
                const scene::V fronts[]={sceneJeu.reflet.onde,sceneJeu.reflet.ondeBis};
                const scene::V inactifs[2]{};
                [enc setVertexBytes:(reliefActif?fronts:inactifs) length:sizeof fronts atIndex:4];
                [enc setVertexBytes:&sceneJeu.reflet.rythme length:sizeof sceneJeu.reflet.rythme atIndex:5];
                [enc setVertexBytes:&sceneJeu.reflet.pulsation length:sizeof sceneJeu.reflet.pulsation atIndex:9];
                [enc setVertexBytes:&volumeCapsule length:sizeof volumeCapsule atIndex:8];
                [enc setFragmentBytes:&volumeCapsule length:sizeof volumeCapsule atIndex:8];
                [enc setFragmentBytes:&sceneJeu.vue length:sizeof sceneJeu.vue atIndex:2];
                [enc setFragmentBytes:&sceneJeu.reflet length:sizeof sceneJeu.reflet atIndex:3];
                [enc setFragmentBytes:&lumiere length:sizeof lumiere atIndex:4];
                [enc setFragmentBytes:plan length:sizeof plan atIndex:5];
                [enc setFragmentBytes:&sceneJeu.contactsSol length:sizeof sceneJeu.contactsSol atIndex:6];
                [enc setFragmentBytes:&illusion length:sizeof illusion atIndex:7];
                [enc setFragmentBytes:&matrice length:sizeof matrice atIndex:9];
#ifdef RICOCHEY_TRIP
                [enc setVertexBytes:&tamponTrip length:sizeof tamponTrip atIndex:10];
                [enc setFragmentBytes:&tamponTrip length:sizeof tamponTrip atIndex:10];
#endif
                [enc setFragmentTexture:cartes0[0] atIndex:3];[enc setFragmentTexture:cartes1[0] atIndex:4];
                [enc setFragmentTexture:lumiereHDR atIndex:5];
                [enc setFragmentTexture:reflets&&!miroir?refletHDR:lumiereHDR atIndex:6];
            auto dessiner=[&](const scene::Dessin& o){
                auto cartes=o.secteur?cartes1:cartes0;
                [enc setFragmentTexture:cartes[0] atIndex:0];[enc setFragmentTexture:cartes[1] atIndex:1];[enc setFragmentTexture:cartes[2] atIndex:2];
                const int f=o.forme;
                id<MTLBuffer> sommets=formes[f];
                NSUInteger compte=nb[f];
#ifdef RICOCHEY_TRIP
                if(f==scene::Bloc&&int(o.pose.centre.w)==scene::Obstacle){
                    sommets=blocTrip;compte=blocTrip.length/sizeof(Sommet);
                }
#endif
                if(int(o.pose.centre.w)==scene::Obstacle&&peaux[f]&&
                   (sculpter||(tripRelief&&!miroir)||reliefsolide::atteint(o.pose.centre,o.pose.taille,fronts[0])||
                    reliefsolide::atteint(o.pose.centre,o.pose.taille,fronts[1]))){
                    sommets=peaux[f];compte=sommets.length/sizeof(Sommet);
                }
                if(o.porte>=0){
                    const auto& p=sceneJeu.portes[o.porte];
                    auto& g=portesGPU[p.cle];
                    const bool dense=sculpter||tripRelief||reliefsolide::dalle(o.pose.centre.z,p.epaisseur,fronts[0])||
                                     reliefsolide::dalle(o.pose.centre.z,p.epaisseur,fronts[1]);
#ifdef RICOCHEY_TRIP
                    const float jeu=jeuPorte(o);
#else
                    constexpr float jeu=0.f;
#endif
                    if(g.dense!=dense||!g.meme(p,jeu)){
                        auto mesh=portes::maillage(p.largeur,p.hauteur,p.epaisseur,p.trous);
                        if(dense)mesh=reliefporte::densifier(mesh);
                        g.dense=dense;
                        if(mesh.empty())return;
                        g.buffer=[self.device newBufferWithBytes:mesh.data() length:mesh.size()*sizeof(portes::Sommet) options:MTLResourceStorageModeShared];
                        bitume::verifier(g.buffer!=nil,"Tampon de porte indisponible");
                        g.taille=mesh.size();g.w=p.largeur;g.h=p.hauteur;g.profondeur=p.epaisseur;g.trous=p.trous;
                    }
                    sommets=g.buffer;compte=g.taille;
                }
                auto emitter=[&](const scene::Pose& pose,id<MTLBuffer> m,NSUInteger n){
                    [enc setVertexBuffer:m offset:0 atIndex:0];
                    [enc setVertexBytes:&pose length:sizeof pose atIndex:1];
                    [enc setFragmentBytes:&o.pose length:sizeof o.pose atIndex:1];
                    [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:n];
                };
                const auto dessinerPeau=[&](){
                    if(f==scene::Bloc&&
                       int(o.pose.centre.w)<=scene::Sol&&o.pose.taille.z>180.f){
                        const auto& c=o.pose.centre;
                        const auto& t=o.pose.taille;
                        const auto& d=sceneJeu.vue.monde;
                        const int face=t.x<=5.f&&std::abs(std::abs(c.x)-d.x)<8.f?(c.x<0.f?-1:1):
                                       t.y<=5.f&&std::abs(std::abs(c.y)-d.y)<8.f?(c.y<0.f?-2:2):0;
                        if(face){
                            auto pose=o.pose;
                            pose.ouvertures[1].rotation.w=float(face);
#ifdef RICOCHEY_TRIP
                            // Relief d'un trip : une paroi qui commence à plus de 18 m de
                            // l'œil prend un maillage quatre fois plus léger (mailles de
                            // 35 cm environ), le même champ y est lu aux sommets.
                            // Les sommets partagés par plusieurs triangles ne sont pliés qu'une fois :
                            // même image, deux à trois fois moins de travail (0,8 ms par image au niveau 3).
                            if(tripRelief&&volumeCapsule.dose.x<=.001f){
                                static Maille pres,loin;
                                const bool auLoin=c.z-.5f*t.z-sceneJeu.vue.oeil.z>1800.f;
                                auto& m=auLoin?loin:pres;
                                if(!m.sommets)m=auLoin?Maille(self.device,24,96):Maille(self.device,40,160);
                                if(m.sommets){
                                    [enc setVertexBuffer:m.sommets offset:0 atIndex:0];
                                    [enc setVertexBytes:&pose length:sizeof pose atIndex:1];
                                    [enc setFragmentBytes:&o.pose length:sizeof o.pose atIndex:1];
                                    [enc drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:m.compte
                                        indexType:MTLIndexTypeUInt16 indexBuffer:m.indices indexBufferOffset:0];
                                    return true;
                                }
                            }
#endif
                            emitter(pose,peauCapsule,nbPeauCapsule);
                            return true;
                        }
                    }
                    return false;
                };
                // Le reflet du sol, flou et à demi-taille, garde la coque plate pendant
                // un trip : moitié moins de sommets à plier, et on ne le voit pas.
                if((volumeCapsule.dose.x>.001f||(tripRelief&&!miroir))&&dessinerPeau())return;
                const auto& forme=o.pose;
                const float centreZ=forme.centre.z-sceneJeu.vue.oeil.z;
                const float demiZ=.5f*forme.taille.z;
                const bool musical=sceneJeu.reflet.pulsation.x>.001f&&centreZ+demiZ>105.f&&centreZ-demiZ<4400.f;
                if(reliefActif&&f==scene::Bloc&&int(o.pose.centre.w)<=scene::Sol){
                    int face=0;
                    reliefparoi::Intervalle zone{};
                    for(const auto onde:fronts){
                        const int f=reliefparoi::face(o.pose.centre,o.pose.taille,sceneJeu.vue.monde,onde);
                        if(!f)continue;
                        const auto z=reliefparoi::zone(o.pose.centre,o.pose.taille,f,onde);
                        if(face){zone.debut=std::min(zone.debut,z.debut);zone.fin=std::max(zone.fin,z.fin);}
                        else{zone=z;face=f;}
                    }
                    if(face&&zone.fin-zone.debut>.01f){
                        auto tranche=[&](float a,float b,bool courbe){
                            if(b-a<=.01f)return;
                            auto pose=o.pose;
                            pose.centre.z=(a+b)*.5f;pose.taille.z=b-a;
                            pose.ouvertures[1].rotation.w=(courbe||musical)?float(face):0.f;
                            emitter(pose,(courbe||musical)?reliefParoi:sommets,(courbe||musical)?nbReliefParoi:compte);
                        };
                        const float demi=o.pose.taille.z*.5f;
                        tranche(o.pose.centre.z-demi,zone.debut,false);
                        tranche(zone.debut,zone.fin,true);
                        tranche(zone.fin,o.pose.centre.z+demi,false);
                        return;
                    }
                }
                if(musical&&dessinerPeau())return;
                emitter(o.pose,sommets,compte);
            };
            [enc setRenderPipelineState:miroir?renduReflet:rendu];[enc setDepthStencilState:profondeur];
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            if(bancVolume){
                namespace volume=volumecouloir;
                struct TamponBanc {id<MTLBuffer> buffer=nil;NSUInteger compte=0;};
                static std::array<TamponBanc,5+std::size(volume::portesBanc)> surfacesBanc;
                const auto w=defiActif?414.f:sceneJeu.vue.monde.x,h=defiActif?260.f:sceneJeu.vue.monde.y;
                auto direction=defiActif?defiDirectionQA:volume::DirectionBanc::combine;
                if([volumeQA isEqualToString:@"volume-droit"])direction=volume::DirectionBanc::ligne;
                if([volumeQA hasSuffix:@"gauche"])direction=volume::DirectionBanc::gauche;
                if([volumeQA hasSuffix:@"droite"])direction=volume::DirectionBanc::droite;
                if([volumeQA hasSuffix:@"haut"])direction=volume::DirectionBanc::monte;
                if([volumeQA hasSuffix:@"bas"])direction=volume::DirectionBanc::descend;
                const volume::PoseBanc trajet(w,h,direction);
                const int fond=int(surfacesBanc.size())-1;
                if(!surfacesBanc[0].buffer){
#ifdef RICOCHEY_VIRAGES_LOCAL
                    const auto debutFixe=virageslocal::Horloge::now();
#endif
                    auto charger=[&](int i,const auto& mesh){
                        const auto m=[self.device newBufferWithBytes:mesh.data()
                            length:mesh.size()*sizeof(mesh[0]) options:MTLResourceStorageModeShared];
                        bitume::verifier(m!=nil,"Maillage courbe QA inaccessible");
                        surfacesBanc[i]={m,mesh.size()};
                    };
#ifdef RICOCHEY_VIRAGES_LOCAL
                    if(virages&&virageslocal::cache()){
                        const auto& fixe=virageslocal::fixe();
                        for(int i=0;i<4;++i)charger(i,fixe.parois[i]);
                        for(int j=1;j<int(std::size(volume::portesBanc));++j)charger(j+4,fixe.sas[j]);
                        charger(fond,fixe.sas.back());
                    }else
#endif
                    {
                        const auto tube=volume::peau(trajet,w,h,volume::coupesBanc());
                        for(int i=0;i<4;++i)charger(i,tube[i]);
                        for(int j=(defiActif&&defiQA->porteMobile())?1:0;j<int(std::size(volume::portesBanc));++j)
                            charger(j+4,volume::porte(trajet,w,h,float(volume::epaisseurBanc),
                                volume::portesBanc[j],volume::ouvertureBanc(j,w,h)));
                        charger(fond,volume::porte(trajet,w,h,float(volume::epaisseurBanc),
                            volume::finBanc-volume::epaisseurBanc,{}));
                    }
#ifdef RICOCHEY_VIRAGES_LOCAL
                    if(mesureLocale)printf("PROFIL maillage %.6f\n",virageslocal::ms(debutFixe));
#endif
                    printf("VOLUME : 4 parois et %zu sas maillés ; trajet partagé ; reflets plans exclus.\n",std::size(volume::portesBanc));
                }
                constexpr scene::V teintes[]={{.13f,.24f,.39f,1},{.29f,.19f,.42f,1},{.17f,.26f,.42f,1},{.18f,.28f,.42f,1}};
                constexpr scene::V sas[]={{.31f,.50f,.67f,1},{.47f,.32f,.59f,1},{.34f,.45f,.68f,1}};
                const auto v3=[](volume::Point p){return scene::V{float(p.x),float(p.y),float(p.z),0};};
                const auto axes=[&](volume::Repere f){return std::array{v3(f.x),v3(f.y),v3(volume::avant(f))};};
                const auto identite=axes(trajet(0));
                const auto abscisse=defiActif?defiQA->etat().arc:std::min(sVolume,volume::finBanc-500.);
                const auto oeil=defiActif?defiQA->etat().oeil:trajet(abscisse);
                const auto repereVue=axes(oeil);
                auto vueMonde=sceneJeu.vue;
                vueMonde.oeil=v3(oeil.origine);
                vueMonde.monde={w,h,float(abscisse),vueMonde.monde.w};
                [enc setRenderPipelineState:renduVolume];
                [enc setVertexBytes:&vueMonde length:sizeof vueMonde atIndex:2];
                [enc setFragmentBytes:&vueMonde length:sizeof vueMonde atIndex:2];
                [enc setVertexBytes:&repereVue length:sizeof repereVue atIndex:6];
                [enc setFragmentTexture:cartes0[0] atIndex:0];[enc setFragmentTexture:cartes0[1] atIndex:1];
                [enc setFragmentTexture:cartes0[2] atIndex:2];
                auto emitter=[&](const scene::Pose& p,id<MTLBuffer> m,NSUInteger n,const auto& repere){
                    [enc setVertexBytes:&repere length:sizeof repere atIndex:7];
                    [enc setVertexBuffer:m offset:0 atIndex:0];
                    [enc setVertexBytes:&p length:sizeof p atIndex:1];
                    [enc setFragmentBytes:&p length:sizeof p atIndex:1];
                    [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:n];
                };
                for(int i=0;i<int(surfacesBanc.size());++i){
                    if(i==4&&defiActif&&defiQA->porteMobile())continue; // ne jamais superposer l'ancien sas
                    scene::Pose p{};
                    p.centre.w=i>=4?scene::Porte:i==3?scene::Sol:scene::Paroi;
                    p.taille={1,1,1,0};p.teinte=i==fond?scene::V{.11f,.15f,.27f,1}:i>=4?sas[(i-4)%3]:teintes[i];p.matiere={.3f,.6f,.2f,i==3?2.f:0.f};
                    if(i==3)p.ouvertures[0].rotation.w=1.f;
                    emitter(p,surfacesBanc[i].buffer,surfacesBanc[i].compte,identite);
                }
                if(defiActif&&defiQA->porteMobile()){
                    const auto& asc=*defiQA->porteMobile();
                    const auto phase=defiQA->tempsPorte();
                    const auto mesh=asc.maillage(phase);  // source du balayage CPU, pas une deuxième loi
                    auto buffer=[self.device newBufferWithBytes:mesh.data()
                        length:mesh.size()*sizeof(mesh[0]) options:MTLResourceStorageModeShared];
                    bitume::verifier(buffer&&mesh.size()>30,"Ascenseur : géométrie Metal vide");
                    scene::Pose p{};
                    p.centre.w=scene::Porte;p.taille={1,1,1,0};
                    p.teinte={.43f,.57f,.72f,1};p.matiere={.3f,.6f,.2f,0};
                    emitter(p,buffer,mesh.size(),identite);
                    if(ascenseurRecetteQA){
                        ++ascenseurImagesQA;
                        const auto e=defiQA->etat();
                        const auto y=asc.ouverture(phase).Y;
                        const bool choc=e.tick==ascenseurTickQA&&ascenseurImpactsQA>0;
                        if(choc)bitume::verifier(std::abs(y-asc.ouverture(ascenseurTempsQA).Y)<=
                            asc.vitesseMax()*(phase-ascenseurTempsQA)+.001,
                            "Ascenseur : phase rendue incompatible avec le choc du pas");
                        printf("ASCENSEUR METAL : tick %u temps %.9f Y=%.9f ; %zu triangles ; choc=%d.\n",
                              e.tick,phase,y,mesh.size()/3,int(choc));
                    }
                }
                if(defiActif){
                    const auto& e=defiQA->etat();
                    if(!e.termine){
                        // La bille ne traverse JAMAIS l'adaptateur (x,y,s).
                        // Les octets de centre réellement envoyés à Metal portent XYZ.
                        scene::Pose b{};
                        b.centre=v3(e.bille);b.centre.w=scene::Chrome;
                        const float diametre=float(2.*challenger::R);
                        b.taille={diametre,diametre,diametre,0};b.teinte={1,1,1,1};
                        emitter(b,formes[scene::Bille],nb[scene::Bille],identite);
                        if(navetteVolumeQA&&!defiQA->coqueVisible()){
                            const auto p=volume::enVue(oeil,e.bille);
                            const auto inv=volume::enVue(oeil,{b.centre.x,b.centre.y,b.centre.z});
                            const auto erreur=std::hypot(inv.x-p.x,inv.y-p.y,inv.z-p.z);
                            bitume::verifier(erreur<=defirecette::borneFlottant(b.centre.x,b.centre.y,b.centre.z)+
                                64.*std::numeric_limits<double>::epsilon()*p.z&&p.z>100.,
                                "Navette : la bille distante n'est plus dessinée après la perte");
                            ++navetteBilleApresQA;
                            printf("NAVETTE BILLE METAL : %u après perte XYZ=(%.8f %.8f %.8f) éc=%.9f.\n",
                                e.tick,b.centre.x,b.centre.y,b.centre.z,erreur);
                        }
                        if(defiRecetteQA){
                            const auto p=volume::enVue(oeil,e.bille);
                            const auto inv=volume::enVue(oeil,{b.centre.x,b.centre.y,b.centre.z});
                            const auto erreur=std::hypot(inv.x-p.x,inv.y-p.y,inv.z-p.z);
                            const auto borne=defirecette::borneFlottant(b.centre.x,b.centre.y,b.centre.z);
                            const auto residu=32.*std::numeric_limits<double>::epsilon()*
                                std::max({1.,std::abs(e.bille.x),std::abs(e.bille.y),std::abs(e.bille.z)});
                            bitume::verifier(erreur<=borne+residu,"Le rendu n'a pas reçu XYZ monde");
                            defiErreurMaxQA=std::max(defiErreurMaxQA,erreur);
                            const auto plan=defirecette::plan(defiDirectionQA);
                            defiBilleVueQA|=!e.tenue&&e.arc>(plan->vertical()?3100.:900.)&&p.z>100&&
                                          std::abs(plan->vertical()?p.y:p.x)>10.;
                            ++defiImagesQA;
                            printf("DÉFI POSE METAL : %u arc=%.6f XYZ=(%.6f %.6f %.6f) vue=(%.6f %.6f %.6f) éc=%.9f.\n",
                                   e.tick,e.arc,b.centre.x,b.centre.y,b.centre.z,inv.x,inv.y,inv.z,erreur);
                        }
                    }
                    const float demi=float(challenger::largeurRaquette),bord=6.f;
                    if(defiQA->coqueVisible())for(float signe:{-1.f,1.f})for(bool cote:{false,true}){
                        scene::Pose p{};
                        p.centre=v3(e.raquette.placer(cote?signe*(demi-bord/2):0.,cote?0.:signe*(demi-bord/2)));
                        p.centre.w=scene::Cadre;p.taille=cote?scene::V{bord,demi*2,8,0}:scene::V{demi*2,bord,8,0};
                        p.teinte=e.tenue?scene::V{.53f,.78f,.95f,1}:scene::V{.16f,.45f,.68f,1};
                        emitter(p,formes[scene::Bloc],nb[scene::Bloc],axes(e.raquette));
                    }
                }else if(volumeMobile){
                    auto objet=[&](double x,double y,double s,scene::V t,scene::V c,scene::Surface mat,scene::Forme forme){
                        const auto r=trajet(s);scene::Pose p{};
                        p.centre=v3(r.placer(x,y));p.centre.w=float(mat);
                        p.taille=t;p.teinte=c;
                        emitter(p,formes[forme],nb[forme],axes(r));
                    };
                    const double pad=abscisse+382.,phase=abscisse*.005;
                    const float x=float(64.*std::sin(phase)),y=float(36.*std::sin(phase*.58));
                    const float demi=partie.demiRaquette(),bord=6.f;
                    objet(x+52.*std::sin(phase+1.),y*.4,
                        pad+530.+130.*std::cos(phase*.76),{80,80,80,0},{1,1,1,1},scene::Chrome,scene::Bille);
                    objet(-x*.6,y+48.*std::cos(phase),pad+790.,
                        {80,80,80,0},{1,1,1,1},scene::Chrome,scene::Bille);
                    for(float signe:{-1.f,1.f}){
                        objet(x+signe*(demi-bord/2),y,pad,{bord,demi*2,8,0},{.16f,.45f,.68f,1},scene::Cadre,scene::Bloc);
                        objet(x,y+signe*(demi-bord/2),pad,{demi*2,bord,8,0},{.16f,.45f,.68f,1},scene::Cadre,scene::Bloc);
                    }
                }
                // HUD et ferrures restent imperméables au virage : ils
                // reprennent la vue caméra neutre et le pipeline courant.
                [enc setVertexBytes:&sceneJeu.vue length:sizeof sceneJeu.vue atIndex:2];
                [enc setFragmentBytes:&sceneJeu.vue length:sizeof sceneJeu.vue atIndex:2];
                [enc setRenderPipelineState:rendu];
            }
#endif
            int variante=-1;
            for(const auto& o:sceneJeu.objets){
                const int mat=int(o.pose.centre.w);
                if(scene::apresRencontres(mat)||mat==scene::ObjetTrip||o.pose.teinte.w<1.f)continue;
                if(miroir&&(mat==scene::Sol||mat==scene::Cadre))continue;
#ifdef RICOCHEY_TRIP
                // Envol installé : le couloir entier montrerait l'autre monde,
                // pixel pour pixel comme le fond. On ne garde que la boule, la
                // vitre, les objets à prendre, les étincelles et ce fond.
                if(tripEnvolPlein&&mat!=scene::Chrome&&mat!=scene::Cadre&&mat!=scene::Bonus&&
                   mat!=scene::Etincelle&&mat!=scene::FondTrip)continue;
#endif
#if defined(RICOCHEY_QA) && RICOCHEY_QA
                const bool normal=!bancVolume;
#else
                constexpr bool normal=true;
#endif
#ifdef RICOCHEY_TRIP
                const int demandee=normal&&(mat==scene::Obstacle||(variantesMatiere&&mat>=scene::Paroi&&mat<=scene::Porte))?mat:-1;
#else
                const int demandee=normal&&variantesMatiere&&mat>=scene::Paroi&&mat<=scene::Porte?mat:-1;
#endif
                if(demandee!=variante){
                    [enc setRenderPipelineState:demandee<0?(miroir?renduReflet:rendu):
                        (miroir?refletMatiere[demandee]:renduMatiere[demandee])];
                    variante=demandee;
                }
                dessiner(o);
            }
            if(variante>=0)[enc setRenderPipelineState:miroir?renduReflet:rendu];
            auto dessinerNavette=[&](size_t k){
#if defined(RICOCHEY_VOYAGE_VIRAGE) && defined(RICOCHEY_QA) && RICOCHEY_QA
                if(retraitDemo=="navette")return;
                ++dessinsNavette;verrieres+=k==navetter01::Verriere;
#endif
                const auto& m=navetter01::materiaux[k];
                scene::Pose ext{};
                ext.centre={0.f,0.f,realisationdemo::positionNavette(partie),21.f};
                ext.taille={1.f,1.f,1.f,0.f};
                ext.teinte={m.couleur[0],m.couleur[1],m.couleur[2],m.couleur[3]};
                ext.matiere={m.rugosite,m.metal,m.emission,float(k)};
                [enc setVertexBuffer:lotsNavette[k] offset:0 atIndex:0];
                [enc setVertexBytes:&ext length:sizeof ext atIndex:1];
                [enc setFragmentBytes:&ext length:sizeof ext atIndex:1];
                [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:sommetsNavette[k]];
            };
            if(montrerNavette&&!miroir)
                for(size_t k=0;k<navetter01::Verriere;++k)dessinerNavette(k);

            // Une instanciation à l'avant de l'œil, pas de collision ni
            // d'objet mondial dans le miroir du sol. Le HUD reste en surimpression.
#ifdef RICOCHEY_TRIP
            if(imagetrip::cockpit(partie.enTrip()))
#endif
            if(!miroir&&cockpitActif&&!montrerNavette){
                auto p=cockpitmetal::montage(sceneJeu.vue,etat.confort);
                p.matiere.w=eclairageCockpit?1.f:0.f;
                [enc setVertexBuffer:ferruresCockpit offset:0 atIndex:0];
                [enc setVertexBytes:&p length:sizeof p atIndex:1];
                [enc setFragmentBytes:&p length:sizeof p atIndex:1];
                [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:nbFerruresCockpit];
            }
            // Enregistrer uniquement la face visible de chaque obstacle
            // dans la profondeur, puis colorier exactement ces échantillons.
            // Le fond et les obstacles plus éloignés sont déjà dessinés.
            for(const auto* o:fondus){
#ifdef RICOCHEY_TRIP
                if(tripEnvolPlein)break;
#endif
                [enc setRenderPipelineState:miroir?masqueReflet:masqueObstacle];
                [enc setDepthStencilState:profondeur];dessiner(*o);
#ifdef RICOCHEY_TRIP
                if(int(o->pose.centre.w)==scene::Obstacle)[enc setRenderPipelineState:miroir?solideFonduReflet:solideFondu];
                else
#endif
                [enc setRenderPipelineState:miroir?refletTransparent:transparent];
                [enc setDepthStencilState:profondeurEgale];dessiner(*o);
            }
#ifdef RICOCHEY_TRIP
            // On se pose dans un trip : là où il n'est pas encore construit, le ciel du vol quitté, par le programme de son lieu.
            if(!miroir&&quitteTrip){
                [enc setRenderPipelineState:quitteTrip];[enc setDepthStencilState:profondeurEgale];
                for(const auto& o:sceneJeu.objets){
                    const int mat=int(o.pose.centre.w);
                    if((mat<=scene::Obstacle||mat==scene::Fer||mat==scene::Ligne||mat==scene::FondTrip)&&o.pose.teinte.w>.004f)dessiner(o);
                }
                [enc setRenderPipelineState:rendu];[enc setDepthStencilState:profondeur];
            }
#endif
#ifdef RICOCHEY_ESSAI
            if(partie.essai())cristaux.dessiner(enc,miroir);
#endif
            if(!miroir){
#ifdef RICOCHEY_TRIP
                // Le cadre de la vitre qui s'efface au sommet d'un trip : comme un obstacle en fondu, sa face visible seule.
                for(const auto& o:sceneJeu.objets)
                    if(int(o.pose.centre.w)==scene::Cadre&&o.pose.teinte.w<1.f&&o.pose.teinte.w>.004f){
                        [enc setRenderPipelineState:masqueObstacle];[enc setDepthStencilState:profondeur];dessiner(o);
                        [enc setRenderPipelineState:o.pose.matiere.x>0.f?cadreVif:transparent];[enc setDepthStencilState:profondeurEgale];dessiner(o);
                    }
#endif
#ifdef RICOCHEY_TRIP
                // Les objets des trips (essai/trip/Objets.metal) : profondeur testée et écrite pour que la boule reste devant.
                if(objetTrip)for(const auto& o:sceneJeu.objets)if(int(o.pose.centre.w)==scene::ObjetTrip){
                    [enc setRenderPipelineState:objetTrip];[enc setDepthStencilState:verre];dessiner(o);
                }
                // Le gardien et ce qui flotte vers la vitre (essai/trip/rencontres).
                jeutrip::dessinerRencontres(enc,profondeur,partie,sceneJeu,etat.confort,float(h));
#endif
                [enc setRenderPipelineState:transparent];[enc setDepthStencilState:verre];
                if(familleSas!=vitrailvortex::Aucune){
                    // Échos optiques autour de l'ouverture réelle, dans
                    // le monde et avec occlusion. Pas d'écriture profondeur.
                    const auto p=vitrailvortex::montage(prisme,familleSas,doseSas);
                    [enc setVertexBuffer:prismesSas[familleSas] offset:0 atIndex:0];
                    [enc setVertexBytes:&p length:sizeof p atIndex:1];
                    [enc setFragmentBytes:&p length:sizeof p atIndex:1];
                    [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:nbPrismesSas[familleSas]];
                }
                auto oeil=oeilsas::construire(sceneJeu,effetsVisuels,etat.confort);
#if defined(RICOCHEY_QA) && RICOCHEY_QA
                if(oeilVolQA&&[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_OEIL_TEMOIN"] isEqualToString:@"oui"])
                    oeil.nombre=0;
                if(oeilVolQA&&images%20==0)
                    printf("OEIL : image=%u tick=%llu distance=%.2f traits=%zu dose=%.4f.\n",images,
                           static_cast<unsigned long long>(partie.etat().Tick),partie.etat().Travel,oeil.nombre,doseCapsule);
#endif
                if(oeil.nombre){
                    [enc setVertexBuffer:formes[scene::Bloc] offset:0 atIndex:0];
                    for(size_t i=0;i<oeil.nombre;++i){
                        const auto& p=oeil.traits[i];
                        [enc setVertexBytes:&p length:sizeof p atIndex:1];
                        [enc setFragmentBytes:&p length:sizeof p atIndex:1];
                        [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:nb[scene::Bloc]];
                    }
                }
                auto ramure=ramuresas::construire(sceneJeu,effetsVisuels,etat.confort);
#if defined(RICOCHEY_QA) && RICOCHEY_QA
                if(ramureVolQA&&[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_RAMURE_TEMOIN"] isEqualToString:@"oui"])
                    ramure.nombre=0;
                if(ramureVolQA&&images%20==0)
                    printf("RAMURE : image=%u tick=%llu distance=%.2f traits=%zu dose=%.4f.\n",images,
                           static_cast<unsigned long long>(partie.etat().Tick),partie.etat().Travel,ramure.nombre,doseCapsule);
#endif
                if(ramure.nombre){
                    [enc setVertexBuffer:formes[scene::Bloc] offset:0 atIndex:0];
                    for(size_t i=0;i<ramure.nombre;++i){
                        const auto& p=ramure.poses[i];
                        [enc setVertexBytes:&p length:sizeof p atIndex:1];
                        [enc setFragmentBytes:&p length:sizeof p atIndex:1];
                        [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:nb[scene::Bloc]];
                    }
                }
                if(conte){
                    unsigned arches=0;
                    for(const auto& o:sceneJeu.objets)if(o.porte>=0){
                        const auto& porte=sceneJeu.portes[o.porte];
                        const auto p=transeconte::montage(o,porte,sceneJeu.vue,doseCapsule);
                        if(p.teinte.w<=.001f)continue;
                        const int rond=porte.trous[0].Shape=="round";
                        [enc setVertexBuffer:archeConte[rond] offset:0 atIndex:0];
                        [enc setVertexBytes:&p length:sizeof p atIndex:1];
                        [enc setFragmentBytes:&p length:sizeof p atIndex:1];
                        [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:nbArcheConte[rond]];
                        ++arches;
                    }
#if defined(RICOCHEY_QA) && RICOCHEY_QA
                    if(test&&((gele&&images==7)||(conteVolQA&&images%60==0)))printf("CONTE : %u arches tridimensionnelles, %zu triangles par arche.\n",arches,nbArcheConte[0]/3);
#endif
                }
                if(prismeFractal){
                    const float oeil=sceneJeu.vue.oeil.z;
                    constexpr float distance=720.f;
                    const float repere=std::floor((oeil+350.f)/distance)*distance;
                    int groupes=0;
                    for(int i=0;i<prismefractal::limite/2;++i){
                        const float z=repere+(i+1)*distance;
                        // Réserver les colliers des sas et garder les
                        // veines ancrées au tunnel, pas au pare-brise.
                        bool sas=false;
                        for(int j=0;j<int(volumeCapsule.dose.w);++j)
                            if(std::abs(z-volumeCapsule.sas[j])<205.f)sas=true;
                        if(sas)continue;
                        for(float cote:{-1.f,1.f}){
                            const float x=cote*sceneJeu.vue.monde.x;
                            const bool paroi=std::any_of(sceneJeu.objets.begin(),sceneJeu.objets.end(),[&](const auto& o){
                                return int(o.pose.centre.w)==scene::Paroi&&o.pose.taille.x<=5.f&&
                                    std::abs(o.pose.centre.x-x)<8.f&&
                                    std::abs(o.pose.centre.z-z)<o.pose.taille.z*.5f;
                            });
                            if(!paroi)continue;
                            const float h=.24f+.19f*std::sin(z*.008f+cote);
                            const auto p=prismefractal::montage(z,cote,h,sceneJeu.vue,doseCapsule);
                            if(p.teinte.w<=.001f)continue;
                            [enc setVertexBuffer:cristauxFractals offset:0 atIndex:0];
                            [enc setVertexBytes:&p length:sizeof p atIndex:1];
                            [enc setFragmentBytes:&p length:sizeof p atIndex:1];
                            [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:nbCristauxFractals];
                            ++groupes;
                        }
                    }
#if defined(RICOCHEY_QA) && RICOCHEY_QA
                    if(test&&images%60==0)printf("FRACTAL : %d veines, %zu triangles chacune.\n",groupes,nbCristauxFractals/3);
#endif
                }
                for(const auto& o:sceneJeu.objets)
                    if(scene::apresRencontres(int(o.pose.centre.w)))dessiner(o);
                if(montrerNavette)dessinerNavette(navetter01::Verriere);

            }
                [enc endEncoding];
            };
            if(reflets){
                auto miroir=[MTLRenderPassDescriptor renderPassDescriptor];
                miroir.colorAttachments[0].texture=refletHDR;
                miroir.colorAttachments[0].loadAction=MTLLoadActionClear;
                miroir.colorAttachments[0].storeAction=MTLStoreActionStore;
                miroir.colorAttachments[0].clearColor=MTLClearColorMake(.013,.018,.032,1);
                miroir.depthAttachment.texture=refletZ;
                miroir.depthAttachment.loadAction=MTLLoadActionClear;
                miroir.depthAttachment.storeAction=MTLStoreActionDontCare;
                miroir.depthAttachment.clearDepth=1;
                rendre(miroir,true);
                auto mip=[cmd blitCommandEncoder];[mip generateMipmapsForTexture:refletHDR];[mip endEncoding];
            }
            MTLRenderPassDescriptor* jeuPass=[pass copy];
            if(echantillons>1){
                jeuPass.colorAttachments[0].texture=sceneMulti;
                jeuPass.colorAttachments[0].resolveTexture=sceneHDR;
                jeuPass.colorAttachments[0].storeAction=MTLStoreActionMultisampleResolve;
                jeuPass.depthAttachment.texture=sceneMultiZ;
                jeuPass.depthAttachment.storeAction=MTLStoreActionDontCare;
            }else{
                jeuPass.colorAttachments[0].texture=sceneHDR;
                jeuPass.colorAttachments[0].storeAction=MTLStoreActionStore;
            }
#ifdef RICOCHEY_TRIP
            // Ce qui flotte dans l'air et ce qui passe sur l'image a besoin de la distance du décor.
            const bool avecVoile=voileTrip&&imagetrip::voile(etatTrip,astralTrip)&&!jeutrip::dansSalle(partie); // sans pipeline : témoin « non »
            // Le garde-fou aussi : il ne fait filer que les parois, pas ce qui se tient devant.
            const bool avecFond=avecVoile||!imagetrip::film(etatTrip);
            if(avecFond){
                auto d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatDepth32Float width:w height:h mipmapped:NO];
                d.storageMode=MTLStorageModePrivate;d.usage=MTLTextureUsageRenderTarget|MTLTextureUsageShaderRead;
                if(!sceneZ){
                    sceneZ=[self.device newTextureWithDescriptor:d];
                    bitume::verifier(sceneZ,"Profondeur de la scène indisponible");
                }
                if(avecVoile&&!sceneVoile){
                    d.pixelFormat=MTLPixelFormatRGBA16Float;
                    sceneVoile=[self.device newTextureWithDescriptor:d];
                    d.width=std::max<NSUInteger>(1,w/2);d.height=std::max<NSUInteger>(1,h/2);
                    presencesHDR=[self.device newTextureWithDescriptor:d];
                    d.pixelFormat=MTLPixelFormatR32Float;
                    presencesZ=[self.device newTextureWithDescriptor:d];
                    bitume::verifier(sceneVoile&&presencesHDR&&presencesZ,"Surfaces du voile indisponibles");
                }
                if(echantillons>1){
                    jeuPass.depthAttachment.resolveTexture=sceneZ;
                    jeuPass.depthAttachment.storeAction=MTLStoreActionMultisampleResolve;
                    jeuPass.depthAttachment.depthResolveFilter=MTLMultisampleDepthResolveFilterSample0;
                }else{
                    jeuPass.depthAttachment.texture=sceneZ;
                    jeuPass.depthAttachment.storeAction=MTLStoreActionStore;
                }
            }
#endif
            rendre(jeuPass,false);
            imageFinale=sceneHDR;
#ifdef RICOCHEY_TRIP
            const bool plan=avecVoile&&(imagetrip::ouverture(etatTrip,etat.confort)||imagetrip::matin(etatTrip));
            if(!plan)plateauTrip.liberer();
            if(avecVoile){
                id<MTLTexture> presence=presencesHDR;
                if(plan){
                    presence=plateauTrip.dessiner(cmd,etatTrip,tamponTrip,sceneHDR,sceneMulti,sceneMultiZ,profondeur,echantillons);
                }else{
                auto passe=[MTLRenderPassDescriptor renderPassDescriptor];
                passe.colorAttachments[0].texture=presencesHDR;passe.colorAttachments[1].texture=presencesZ;
                for(int i=0;i<2;++i){
                    passe.colorAttachments[i].loadAction=MTLLoadActionDontCare;
                    passe.colorAttachments[i].storeAction=MTLStoreActionStore;
                }
                const float part=imagetrip::partPresences(etatTrip,etat.confort);
                tamponTrip.feu[2]=std::max(1.f,std::floor(presencesHDR.width*part));
                tamponTrip.feu[3]=std::max(1.f,std::floor(presencesHDR.height*part));
                auto e=[cmd renderCommandEncoderWithDescriptor:passe];
                [e setViewport:MTLViewport{0,0,tamponTrip.feu[2],tamponTrip.feu[3],0,1}];
                [e setRenderPipelineState:imagetrip::lieux().presences(etatTrip,int(imagetrip::genrePresences(etatTrip,etat.confort)))];
                [e setFragmentBytes:&sceneJeu.vue length:sizeof sceneJeu.vue atIndex:0];
                [e setFragmentBytes:&tamponTrip length:sizeof tamponTrip atIndex:1];
                [e setFragmentTexture:sceneZ atIndex:0];
                [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
                [e endEncoding];
                }
                auto passe=[MTLRenderPassDescriptor renderPassDescriptor];
                passe.colorAttachments[0].texture=sceneVoile;
                passe.colorAttachments[0].loadAction=MTLLoadActionDontCare;
                passe.colorAttachments[0].storeAction=MTLStoreActionStore;
                auto e=[cmd renderCommandEncoderWithDescriptor:passe];
                [e setRenderPipelineState:voileTrip];
                [e setFragmentBytes:&sceneJeu.vue length:sizeof sceneJeu.vue atIndex:0];
                [e setFragmentBytes:&tamponTrip length:sizeof tamponTrip atIndex:1];
                [e setFragmentTexture:sceneHDR atIndex:0];[e setFragmentTexture:sceneZ atIndex:1];
                [e setFragmentTexture:presence atIndex:2];[e setFragmentTexture:presencesZ atIndex:3];
                [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
                [e endEncoding];
                imageFinale=sceneVoile;
            }
            imageFinale=perceptionTrip.passer(cmd,imageFinale,sceneJeu.vue,tamponTrip,etatTrip,etat.confort,
                float((test&&!attract.presentation())||imagetrip::pasFixe()?1./60.:dt),images,etat.ecran==E::Pause);
#endif
            auto c=[cmd computeCommandEncoder];
            [c setComputePipelineState:halo];
            [c setTexture:imageFinale atIndex:0];[c setTexture:haloHDR atIndex:1];
            [c dispatchThreads:MTLSizeMake(haloHDR.width,haloHDR.height,1)
                threadsPerThreadgroup:MTLSizeMake(8,8,1)];
            [c endEncoding];
        }
#ifdef RICOCHEY_TRIP
        id<MTLRenderCommandEncoder> enc=nil; // ouvert après le garde-fou, qui lit l'image finie
#else
        auto enc=[cmd renderCommandEncoderWithDescriptor:pass];
#endif
        if(enJeu){
            auto onde=sceneJeu.reflet.arcade;
            auto optique=sceneJeu.reflet.optique;
            bool ecran=!montrerNavette;
            unsigned limiteMasques=optiquebilles::maximum;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            const auto env=NSProcessInfo.processInfo.environment;
            if(test&&[env[@"RICOCHEY_QA_ECRAN"] isEqualToString:@"non"])ecran=false;
            if(test&&[env[@"RICOCHEY_QA_MASQUE_MULTI"] isEqualToString:@"non"])limiteMasques=1;
            if(test&&gele&&env[@"RICOCHEY_QA_MIRAGE_AGE"]){
                const auto signal=effetsVisuels.intensiteArcade(partie.boost(),etat.confort);
                const auto signature=effetsVisuels.signatureVision;
                onde={signal.x,signal.y,signal.z,signal.w};
                optique={signature.x,signature.y,signature.z,signature.w};
            }
#endif
            bool refraction=true;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            if(test&&[env[@"RICOCHEY_QA_REFRACTION"] isEqualToString:@"non"])refraction=false;
#endif
            const auto reglage=optiqueecran::construire(sceneJeu,partie,effetsVisuels,etat.confort,
                intensiteTempo,dernierTempsMusical,onde,optique,ecran,limiteMasques,refraction);
#ifdef RICOCHEY_TRIP
            // Le filtre anti-éclairs reste actif sur le fond immobile.
            const float pasGarde=etat.ecran==E::Pause?0.f:
                float((test&&!attract.presentation())||imagetrip::pasFixe()?1./60.:dt);
            gardeTrip.passer(cmd,imageFinale,haloHDR,&reglage,sizeof reglage,imagetrip::film(trip::courant())?nil:sceneZ,sceneJeu,float(sortieQA.width)/float(sortieQA.height),
                pasGarde,images,etat.confort,partie.etat().bBallStuck,imagetrip::film(trip::courant()));
            enc=[cmd renderCommandEncoderWithDescriptor:pass];
            [enc setFragmentBytes:&gardeTrip.u length:sizeof gardeTrip.u atIndex:3];[enc setFragmentTexture:gardeTrip.correction atIndex:2];
            [enc setFragmentTexture:gardeTrip.forces atIndex:3];[enc setFragmentTexture:sceneZ atIndex:4];
#endif
            [enc setDepthStencilState:sansProfondeur];[enc setRenderPipelineState:etalonnage];
            [enc setVertexBytes:rect length:sizeof rect atIndex:0];
            [enc setFragmentBytes:&reglage length:sizeof reglage atIndex:1];
            [enc setFragmentTexture:imageFinale atIndex:0];[enc setFragmentTexture:haloHDR atIndex:1];
            [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6];
        }
#ifdef RICOCHEY_TRIP
        if(!enc)enc=[cmd renderCommandEncoderWithDescriptor:pass];
#endif
        // Lecteur du réglage macOS, pas une modification système. Le
        // diaphragme FERRO est neutre et opaque en Confort ou en accès.
        bool temoinPlat=false;
#ifdef RICOCHEY_TRIP
        if(test&&panneauPose!=imagetrip::Panneau::Aucun){
            etat.reduireTransparence=panneauPose==imagetrip::Panneau::Opaque;
            temoinPlat=panneauPose==imagetrip::Panneau::Plat;
        }else
#endif
        if(images<2||images%60==0)
            etat.reduireTransparence=NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceTransparency;
#ifdef RICOCHEY_TRIP
        const float presence=partie.enTrip()&&etat.ecran==E::Fin?fonduFinTrip*fonduFinTrip*(3.f-2.f*fonduFinTrip):1.f;
        const scene::V ecranTrip{presence,etat.confort?0.f:float(etat.tempsTitre),float(a.width/a.height),
            partie.enTrip()&&etat.ecran==E::Titre?1.f:0.f};
        [enc setFragmentBytes:&ecranTrip length:sizeof ecranTrip atIndex:2];
#endif
        if(!sansTableauQA&&!temoinPlat&&verreui::diffusion(etat.ecran>=E::Pause,etat.confort,etat.reduireTransparence)){
            const bool portrait=a.height>a.width;
#ifdef RICOCHEY_TRIP
            const auto panneau=verreui::dialogue(portrait,partie.enTrip()&&etat.ecran==E::Pause,partie.enTrip()&&etat.ecran==E::Fin,partie.enTrip()&&etat.ecran==E::Fin&&trip::courant().matin);
#else
            const auto panneau=verreui::dialogue(portrait);
#endif
            const auto v=verreui::uniformes(panneau,portrait,float(sortieQA.width),float(sortieQA.height),partie);
            [enc setRenderPipelineState:verrePanneau];[enc setDepthStencilState:sansProfondeur];
            [enc setVertexBytes:v.cadre length:sizeof v.cadre atIndex:0];
            [enc setFragmentBytes:v.cadre length:sizeof v.cadre atIndex:0];
            [enc setFragmentBytes:v.mesure length:sizeof v.mesure atIndex:1];
            [enc setFragmentTexture:imageFinale atIndex:0];
            [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6];
        }
        if(!sansTableauQA){
#ifdef RICOCHEY_TRIP
        // Dans l'essai, l'affichage est dessiné à la définition de l'écran, et seulement quand il change.
        const bool netTrip=partie.enTrip();
        const float finesse=netTrip?float(sortieQA.width/a.width):1.f;
        const int w=netTrip?int(sortieQA.width):int(std::max(1.,std::round(a.width))),
                  h=netTrip?int(sortieQA.height):int(std::max(1.,std::round(a.height)));
        std::vector<double> marque;
        if(netTrip){
            const auto& e=trip::courant();
            marque={double(w),double(h),double(etat.ecran),double(etat.confort),double(etat.reduireTransparence),
                double(etat.pleineDefinition),double(etat.langue),double(etat.avertissement),double(etat.langueAvertissement),double(e.voyages),double(trip::horsJeu(e))};
            // Une série de photos peut alterner le témoin nu et Trip à temps arrêté.
            // Le cadre dessiné par Menu.mm dépend aussi du mode de vue.
            marque.push_back(double(imagetrip::astral(partie.enTrip())));
            // « sobre » et « +nu » sont tous deux hors de l'astral. Seul « sobre » porte le cockpit.
            marque.push_back(double(imagetrip::cockpit(netTrip)));
            etat.marquerOptions(marque);
            jeutrip::marquer(marque,partie.jeuTrip().aventure,trip::horsJeu(trip::courant()));
            for(double x:menu.marque())marque.push_back(x);
        }
        auto image=affichageTrip;
        if(!netTrip||!image||marque!=marqueTrip){
        image=toile.ouvrir(self.device,w,h,finesse);
#else
        const int w=int(std::max(1.,std::round(a.width))), h=int(std::max(1.,std::round(a.height)));
        auto image=toile.ouvrir(self.device,w,h,1);
#endif
        auto affichage=etat;
        affichage.planExterieurDemo=montrerNavette;
#if defined(RICOCHEY_VOYAGE_VIRAGE) && defined(RICOCHEY_QA) && RICOCHEY_QA
        if(retraitDemo=="turbo")affichage.boost=false;
#endif
#if defined(RICOCHEY_QA) && RICOCHEY_QA
        if(defiActif){
            NSString* titre=defiQA->etat().termine?@"Bille perdue · R recommence":
                etat.ecran==E::Pause?@"En pause · Échap reprend":@"Défi des virages · QA";
            if(navetteVolumeQA){
                if(!defiQA->coqueVisible())titre=@"Navette perdue au sas · bille en vol";
                else if(navetteBordsQA)titre=@"Ascenseur fermé · navette arrêtée";
                else if(defiQA->etat().arc>defiQA->porteMobile()->front()+defiQA->porteMobile()->epaisseur())
                    titre=@"Ascenseur franchi · navette et raquette";
                else titre=@"Essai navette · ascenseur mobile";
            }
#ifdef RICOCHEY_VIRAGES_LOCAL
            if(virages) titre=virages->arrivee()?@"Arrivée · T pour revenir au pont":
                virages->perdu()?@"Perdu · R pour repartir · T pour le pont":
                virages->arret()?@"Passage incertain · T pour le pont":
                etat.ecran==E::Pause?@"Pause · Échap reprend · T pour le pont":
                @"Virages · T pour le pont";
#endif
            ui::Menu::bandeauQA(toile.ctx,12,10,std::min(330.,a.width-24),titre.UTF8String,etat);
            ui::Menu::bandeauQA(toile.ctx,12,a.height-36,std::min(530.,a.width-24),
                "A/Espace avance · X/Entrée sert/attrape · Stick/souris · Menu/Échap",etat);
        }else
#endif
        menu.dessiner(toile.ctx,a.width,a.height,affichage,partie);
#ifdef RICOCHEY_VIRAGES_LOCAL
        if(etat.ecran==E::Titre){
            const bool portrait=a.height>a.width;
            ui::Menu::bandeauQA(toile.ctx,portrait?a.width*.64:a.width*.23,portrait?a.height*.098:10,
                std::min(190.,a.width*(portrait?.32:.30)),"V / Y   VIRAGES  ·  LOCAL",etat);
        }
#endif
        [image replaceRegion:MTLRegionMake2D(0,0,w,h) mipmapLevel:0 withBytes:CGBitmapContextGetData(toile.ctx) bytesPerRow:w*4];
#ifdef RICOCHEY_TRIP
        // La marque est relue après le dessin : ouvrir un écran efface la sélection du clavier.
        affichageTrip=netTrip?image:nil;
        if(netTrip){
            const auto m=menu.marque();
            std::copy(m.begin(),m.end(),marque.end()-m.size());marqueTrip=marque;
        }
        }
#endif
        [enc setRenderPipelineState:tableau];[enc setDepthStencilState:sansProfondeur];
        [enc setVertexBytes:rect length:sizeof rect atIndex:0];
        [enc setFragmentTexture:image atIndex:0];
        [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6];
        }
        [enc endEncoding];
        NSString* dossier=NSProcessInfo.processInfo.environment[@"RICOCHEY_CAPTURES"];
        id<MTLBuffer> pixels=nil;
        const auto tex=sortieQA;
        const NSUInteger stride=(tex.width*4+255)&~NSUInteger(255);
#ifdef RICOCHEY_ESSAI
        id<MTLBuffer> pixelsEssai=nil;
        if(photoEssai){
            pixelsEssai=[self.device newBufferWithLength:stride*tex.height options:MTLResourceStorageModeShared];
            auto b=[cmd blitCommandEncoder];
            [b copyFromTexture:tex sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0,0,0)
                sourceSize:MTLSizeMake(tex.width,tex.height,1) toBuffer:pixelsEssai destinationOffset:0
                destinationBytesPerRow:stride destinationBytesPerImage:stride*tex.height];
            [b endEncoding];
        }
        const auto cpuFin=CACurrentMediaTime();
#ifdef RICOCHEY_TRIP
        if(auto* c=journal::carnet())c->s.processeur(cpuFin-t);
#endif
#endif
        const bool clip=test&&NSProcessInfo.processInfo.environment[@"RICOCHEY_CLIP"]!=nil;
        const bool clipImage=clip&&images>=12&&images%4==0;
        const bool imageDemo=verifierDemo&&etat.demo&&partie.etat().Tick==40;
        bool imageFx=false;
        int imageRaccord=0;
        bool imageArcade=false,arcadeGagne=false,imageResonance=false,imageEssaim=false,imageCapsule=false;
        NSString* photoVoyage=nil;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
        arcadeGagne=!traceArcade.empty()&&partie.arcade()&&partie.victoire()&&etat.ecran==E::Victoire;
        imageResonance=!traceArcade.empty()&&partie.etat().Stage==1&&!deuxiemeArcadeCapturee&&partie.etat().Travel>380;
        if(imageResonance)deuxiemeArcadeCapturee=true;
        imageEssaim=!traceArcade.empty()&&partie.etat().Stage==2&&!troisiemeArcadeCapturee&&partie.etat().Travel>740;
        if(imageEssaim)troisiemeArcadeCapturee=true;
        imageCapsule=!traceArcade.empty()&&partie.etat().Stage==2&&!capsuleCapturee&&partie.etat().Travel>270;
        if(imageCapsule)capsuleCapturee=true;
        if(!traceArcade.empty()&&partie.etat().Stage>=3&&partie.etat().Stage<=6&&partie.etat().Travel>1250){
            const int bit=1<<partie.etat().Stage;
            if(!(photosVoyage&bit)){
                photosVoyage|=bit;
                NSArray<NSString*>* noms=@[@"Observatoire",@"Dephaseur",@"Reacteur",@"Horizon"];
                photoVoyage=[noms[partie.etat().Stage-3] stringByAppendingPathExtension:@"png"];
            }
        }
        imageArcade=!traceArcade.empty()&&(images==20||images==300||arcadeGagne||imageResonance||imageEssaim||imageCapsule||photoVoyage);
#endif
#if defined(RICOCHEY_QA) && RICOCHEY_QA
        if(verifierRaccord&&etat.ecran==E::Jeu&&dossier){
            if(captures==2&&partie.etat().Stage==int(departQA)&&partie.etat().Travel>=partie.stage().Span-70)imageRaccord=1;
            if(captures==3&&partie.etat().Stage==int(departQA)+1&&partie.etat().Travel>=40)imageRaccord=2;
        }
        if(verifierEffets&&!captureFrontQA&&!retourQA&&effetsVisuels.generation&&!imageImpact){imageImpact=images+1;imageFx=true;}
#endif
        const bool imageFissure=verifierFissure&&!effetsVisuels.fissures.empty();
#if defined(RICOCHEY_QA) && RICOCHEY_QA
        NSString* photoClavier=photoDemo?:photoRythme?:photoVision?:photoOnde?:photoNavette;
#ifdef RICOCHEY_VOYAGE_VIRAGE
        if(photoDemo){
            const auto& c=sceneJeu.vue;
            const auto& e=partie.etat();
            int sol=-1;
            for(const auto& o:sceneJeu.objets)if(!o.secteur&&int(o.pose.centre.w)==scene::Sol){
                sol=int(o.pose.ouvertures[0].rotation.w);break;
            }
            const bool dessinee=bool(plan)&&retraitDemo!="navette";
            bitume::verifier(sol>=0&&montrerNavette==bool(plan)&&verrieres==unsigned(dessinee)&&
                dessinsNavette==(dessinee?unsigned(navetter01::Nombre):0u),"Cadrage de la navette");
            printf("IMAGE %s section=%d tick=%lld distance=%.9f oeil=%.9g,%.9g,%.9g,%.9g projection=%.9g,%.9g,%.9g,%.9g "
                   "plan=%d navette=%d sol=%d dessins=%u verriere=%u turbo=%d dose=%.7f fronts=%.7f,%.7f\n",
                   photoDemo.UTF8String,e.Stage+1,(long long)e.Tick,e.Travel,c.oeil.x,c.oeil.y,c.oeil.z,c.oeil.w,
                   c.projection.x,c.projection.y,c.projection.z,c.projection.w,int(plan.genre),int(dessinee),sol,
                   dessinsNavette,verrieres,int(etat.boost&&retraitDemo!="turbo"),effetsVisuels.doseCapsule(false),
                   sceneJeu.reflet.onde.w,sceneJeu.reflet.ondeBis.w);
            if(effetsAvantRetrait)effetsVisuels=*effetsAvantRetrait;
        }
        if(photoRythme){
            const auto& c=sceneJeu.vue;
            const auto& e=partie.etat();
            const auto& r=sceneJeu.reflet.rythme;
            const auto& p=sceneJeu.reflet.pulsation;
            bitume::verifier(tex.width==1100&&tex.height==690,"Texture de rythme incorrecte");
            printf("IMAGE %s taille=%zux%zu section=%d pas=%llu distance=%.6f vue=%.9g,%.9g,%.9g,%.9g focale=%.9g "
                   "demiHauteur=%.9g confort=%d rythme=%.9g,%.9g,%.9g,%.9g pulsation=%.9g,%.9g,%.9g,%.9g\n",
                   photoRythme.UTF8String,tex.width,tex.height,e.Stage+1,(unsigned long long)e.Tick,e.Travel,
                   c.oeil.x,c.oeil.y,c.oeil.z,c.oeil.w,c.projection.z,c.monde.y,int(etat.confort),
                   r.x,r.y,r.z,r.w,p.x,p.y,p.z,p.w);
        }
#endif
        if(photoVision){
            const auto& c=sceneJeu.vue;
            const auto& e=partie.etat();
            printf("IMAGE %s section=%d pas=%llu distance=%.3f vue=%.3f,%.3f,%.3f focale=%.3f dose=%.6f fronts=%.5f,%.5f\n",
                photoVision.UTF8String,e.Stage+1,(unsigned long long)e.Tick,e.Travel,c.oeil.x,c.oeil.y,c.oeil.z,
                c.projection.z,effetsVisuels.doseCapsule(etat.confort),sceneJeu.reflet.onde.w,sceneJeu.reflet.ondeBis.w);
        }
        if(photoOnde){
            const auto& c=sceneJeu.vue;
            if(images==1&&ondeMetalQA->cible==OndeMetalQA::Porte){
                const auto indice=partie.impactPorte();
                auto p=std::find_if(sceneJeu.portes.begin(),sceneJeu.portes.end(),[&](const auto& g){return g.cle==indice;});
                bitume::verifier(p!=sceneJeu.portes.end()&&p->trous.Num()==1,"Ouverture absente du rendu");
                const auto& h=p->trous[0];
                printf("PORTE i=%d taille=%.3f,%.3f,%.3f trou=%s centre=%.5f,%.5f taille=%.5f,%.5f angle=%.5f\n",
                    indice,p->largeur,p->hauteur,p->epaisseur,h.Shape.c_str(),h.X,h.Y,h.Width,h.Height,h.Rotation);
            }
            printf("IMAGE %s vue=%.3f,%.3f,%.3f focale=%.3f demiHauteur=%.3f fronts=%.5f,%.5f\n",
                photoOnde.UTF8String,c.oeil.x,c.oeil.y,c.oeil.z,c.projection.z,c.monde.y,
                sceneJeu.reflet.onde.w,sceneJeu.reflet.ondeBis.w);
        }
#ifdef RICOCHEY_VOYAGE_VIRAGE
        if(campagneQA){
            if(etat.ecran==E::Fin)photoClavier=@"Fin.png";
            if(repriseCourbe&&partie.etat().Stage==1&&photosCourbe<3&&partie.etat().Travel>=std::array{4200.,4950.,5650.}[photosCourbe]){
                bitume::verifier(sceneJeu.vue.oeil.w>0&&sceneJeu.vue.oeil.x==0&&sceneJeu.vue.oeil.y==0,"Projection de la courbe absente");
                photoClavier=@[@"Entree.png",@"Milieu.png",@"Sortie.png"][photosCourbe++];
                printf("COURBE %.3f oeil=%.3f ancre=%.3f\n",partie.etat().Travel,sceneJeu.vue.oeil.z,sceneJeu.vue.oeil.w);
            }
        }
#endif
#ifdef RICOCHEY_VIRAGES_LOCAL
        if(recetteMenu&&dossier){
            if(images==1||retourMenu)photoClavier=retourMenu?@"Pont-retour.png":@"Pont.png";
            if(virages&&virages->temoin->photo())photoClavier=[NSString stringWithFormat:@"Vol-%04u.png",defiQA->etat().tick];
        }
#endif
        if(raccordVolumeQA&&dossier&&raccordVolumeQA->photo())
            photoClavier=[NSString stringWithFormat:@"Raccord-%u-%04u.png",raccordVolumeQA->course.reprises(),defiQA->etat().tick];
        if(navetteVolumeQA&&dossier&&defiQA){
            const auto tick=defiQA->etat().tick;
            if(tick==106||tick==271||tick==272||tick==navetterecette::fin)
                photoClavier=[NSString stringWithFormat:@"Navette-%d-%03u.png",int(*navetteVolumeQA),tick];
        }
        if(ascenseurRecetteQA&&dossier&&defiQA){
            const auto tick=defiQA->etat().tick;
            if(tick==74||tick==89||tick==ascenseurrecette::fin||defiPerduQA)
                photoClavier=[NSString stringWithFormat:@"Ascenseur-%d-%03u.png",int(*ascenseurPhaseQA),tick];
        }
        if(defiRecetteQA&&dossier&&(images==3||images==19||defiPriseQA||defiPerduQA))
            photoClavier=[NSString stringWithFormat:@"Defi-%s-%02u.png",defiRecetteQA==1?"prise":"rate",images];

#else
        NSString* photoClavier=nil;
#endif
        unsigned retoursQA=0;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
        constexpr double capturesVolume[]{400.,1310.,2130.,2710.,3480.,4310.,4880.,5500.};
        if(volumeMobile&&dossier&&captures<std::size(capturesVolume)&&sVolume>=capturesVolume[captures]){
            photoClavier=[NSString stringWithFormat:@"Volume-%02u.png",captures+1];
            printf("VOLUME MOBILE : capture %u, s %.1f cm, vitesse nominale %.0f cm/s, focale %.2f.\n",
                   captures+1,sVolume,volumecouloir::vitesseBanc,partie.focale(etat.confort));
        }
        constexpr unsigned phasesFront[]{0,3,7,13,18,22,27,32,55,72};
        if(departFrontQA&&images>=departFrontQA){
            const auto age=images-departFrontQA;
            if((detailAmorceQA&&(age==1||age==2))||
               std::find(std::begin(phasesFront),std::end(phasesFront),age)!=std::end(phasesFront)){
                photoClavier=[NSString stringWithFormat:@"Front-%02u.png",age];
                if(captureOuvertureQA)for(const auto& p:sceneJeu.portes)if(p.cle==porteFrontQA){
                    printf("OUVERTURE %02u : porte=%d, épaisseur=%.3f, gabarit=%.3f×%.3f, trous=%d\n",
                        age,p.cle,p.epaisseur,p.largeur,p.hauteur,p.trous.Num());
                    for(const auto& h:p.trous)
                        printf("   %s x=%.5f y=%.5f l=%.5f h=%.5f rot=%.5f\n",
                            h.Shape.c_str(),h.X,h.Y,h.Width,h.Height,h.Rotation);
                }
            }
        }
        if(ramureVolQA&&(images==3||images==62||images==102||images==122||images==142||images==162||images==182||images==222))
            photoClavier=[NSString stringWithFormat:@"Ramure-%03u.png",images];
        if(oeilVolQA&&(images==3||images==22||images==42||images==62||images==82||images==102||images==142))
            photoClavier=[NSString stringWithFormat:@"Oeil-%03u.png",images];
        if(retourQA&&images>=2&&images<=8){
            photoClavier=[NSString stringWithFormat:@"Retour-%02u.png",images];
            retoursQA=7;
        }else if(retourQA)retoursQA=7;
#endif
        if(verifierManette){
            if(images==24)photoClavier=@"Pad-Pause.png";
            if(images==29)photoClavier=@"Pad-Titre-Demo.png";
            if(images==41)photoClavier=@"Pad-Aide.png";
            if(images==57)photoClavier=@"Pad-Options-Confort.png";
            if(images==73)photoClavier=@"Pad-Voyage.png";
        }
        if(verifierClavier){
            if(images==6)photoClavier=@"Clavier-Titre.png";
            if(images==12)photoClavier=@"Clavier-Confort.png";
            if(images==20)photoClavier=@"Clavier-Pause.png";
            if(images==34)photoClavier=@"Clavier-Instruments.png";
        }
            if(test&&dossier&&(photoClavier||(!capturesRaccord&&!verifierClavier&&!verifierManette&&
           (imageArcade||imageRaccord||imageFissure||imageFx||imageDemo||
            (gele?(!volumeMobile&&!retoursQA&&images==8):images==3||images==(verifierRaccord?12u:170u)||clipImage))))){
            pixels=[self.device newBufferWithLength:stride*tex.height options:MTLResourceStorageModeShared];
            auto b=[cmd blitCommandEncoder];
            [b copyFromTexture:tex sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0,0,0)
                sourceSize:MTLSizeMake(tex.width,tex.height,1) toBuffer:pixels destinationOffset:0
                destinationBytesPerRow:stride destinationBytesPerImage:stride*tex.height];
            [b endEncoding];
        }
#ifdef RICOCHEY_VIRAGES_LOCAL
        if(presentations){
            const auto serie=presentations;
            const auto indice=images;
            if(indice==0){serie->largeur=sortieQA.width;serie->hauteur=sortieQA.height;}
            bitume::verifier(indice<serie->serie.size()&&drawable&&!horsEcran&&
                (self.window.occlusionState&NSWindowOcclusionStateVisible)&&
                sortieQA.width==serie->largeur&&sortieQA.height==serie->hauteur,"Affichage absent, masqué ou redimensionné");
            serie->serie[indice]={debutLocal,0,pasLocal};
            dispatch_group_enter(serie->groupe);
            [drawable addPresentedHandler:^(id<MTLDrawable> image){
                serie->serie[indice].visible=image.presentedTime;
                dispatch_group_leave(serie->groupe);
            }];
        }
#endif
        const bool compter=mesureQA&&images>=30&&etat.ecran==E::Jeu;
        if(compter){
            auto m=mesureJeu;
            ++m->soumises;
            const int secteur=partie.etat().Stage;
            if(m->raccords.empty()||m->raccords.back().first!=secteur)
                m->raccords.emplace_back(secteur,images);
            [drawable addPresentedHandler:^(id<MTLDrawable> presentation){
                const double t=presentation.presentedTime;
                const std::lock_guard garde(m->verrou);
                if(t>0)m->image.push_back(t);else ++m->absentes;
            }];
        }
        const auto controle=erreurGPU;
        const auto m=compter?mesureJeu:nullptr;
        const auto libre=fileImages;
#ifdef RICOCHEY_TRIP
        const auto suivi=suiviTrip;
        const unsigned long long numero=images;
        const int marcheDessinee=marcheTrip;
        const bool panne=imagetrip::panneEssai()&&partie.enTrip()&&images%unsigned(imagetrip::panneEssai())==0;
        suivi->envoyee(numero,t,CACurrentMediaTime(),marcheDessinee);
        if(!horsEcran)[drawable addPresentedHandler:^(id<MTLDrawable> montree){suivi->montree(numero,montree.presentedTime);}];
#endif
        [cmd addCompletedHandler:^(id<MTLCommandBuffer> fini){
            if(m&&fini.GPUEndTime>fini.GPUStartTime){
                const std::lock_guard garde(m->verrou);
                m->gpu.push_back(1000*(fini.GPUEndTime-fini.GPUStartTime));
            }
#ifdef RICOCHEY_TRIP
            const bool ratee=panne||fini.status==MTLCommandBufferStatusError;
            suivi->finie(numero,CACurrentMediaTime(),!ratee,fini.GPUStartTime,fini.GPUEndTime);
            if(ratee){
                fprintf(stderr,"Metal : %s (image %llu)\n",panne?"panne d'essai":fini.error.localizedDescription.UTF8String,numero);
                controle->store(true);
            }
#else
            if(fini.status==MTLCommandBufferStatusError){
                fprintf(stderr,"Metal : %s\n",fini.error.localizedDescription.UTF8String);
                controle->store(true);
            }
#endif
            dispatch_semaphore_signal(libre);
        }];
        if(!horsEcran)[cmd presentDrawable:drawable];[cmd commit];
        reservationImage.file=nil; // Le rappel de fin de la commande s’en charge.
        if(horsEcran){
            [cmd waitUntilCompleted];
#ifdef RICOCHEY_TRIP
            // Pendant l'essai des pannes, une image ratée ne donne ni photo ni mesure. Sinon, l'arrêt reste immédiat.
            if(imagetrip::panneEssai()&&partie.enTrip()){
                if([self panneHorsEcran:panne commande:cmd]){++images;return;}
            }else
#endif
            bitume::verifier(cmd.status==MTLCommandBufferStatusCompleted,"Échec du rendu hors écran");
#ifdef RICOCHEY_ESSAI
            gpuEssai.push_back(1000*(cmd.GPUEndTime-cmd.GPUStartTime));cpuEssai.push_back(1000*(cpuFin-t));
            if(pixelsEssai&&!png(pixelsEssai,tex.width,tex.height,stride,photoEssai))fprintf(stderr,"Capture refusée\n");
            photoEssai=nil;
#endif
#if defined(RICOCHEY_VOYAGE_VIRAGE) && defined(RICOCHEY_QA) && RICOCHEY_QA
            if(cronus90MetalQA&&poseCronus90){
                cronus90CpuMs.push_back((CACurrentMediaTime()-debutCpuFrame)*1000.0);
                if(cmd.GPUEndTime>cmd.GPUStartTime)
                    cronus90GpuMs.push_back((cmd.GPUEndTime-cmd.GPUStartTime)*1000.0);
            }
#endif
        }
        // Seule une lecture CPU de la texture de capture est bloquante.
        if(pixels||attenteGPU)[cmd waitUntilCompleted];
        if(pixels){
            auto fichier=photoClavier?:photoVoyage?:imageArcade?(arcadeGagne?@"Arcade-Victoire.png":imageResonance?@"Arcade-Résonance.png":imageEssaim?@"Arcade-Essaim.png":imageCapsule?@"Arcade-Capsule.png":images==20?@"Arcade-Entree.png":@"Arcade-Rangée.png"):imageRaccord==1?@"Raccord-Avant.png":imageRaccord==2?@"Raccord-Apres.png":imageFissure?@"Fissure.png":imageFx?@"Impact.png":imageDemo?@"Demo.png":gele?@"Pose-Unreal.png":clipImage?[NSString stringWithFormat:@"Avance-%04u.png",images]:(images==3?@"Menu.png":@"Tunnel.png");
            if(png(pixels,tex.width,tex.height,stride,[dossier stringByAppendingPathComponent:fichier])&&!clipImage)++captures;
        }
        ++images;
#if defined(RICOCHEY_VOYAGE_VIRAGE) && defined(RICOCHEY_QA) && RICOCHEY_QA
        if(campagneQA&&repriseCourbe&&partie.etat().Stage==2){
            bitume::verifier(photosCourbe==3&&captures>=6&&cmd.status==MTLCommandBufferStatusCompleted,"Captures incomplètes");
            [self agir:{ui::Action::Menu}];
            bitume::verifier(etat.ecran==E::Titre,"Retour au titre");
            printf("PASS Voyage Metal hors écran, défaite, reprise, courbe et sas 3, retour au titre, images=%u\n",images);
            exit(0);
        }
        if(campagneQA&&images>=limiteQA)exit(86);
#endif
#if defined(RICOCHEY_QA) && RICOCHEY_QA
#ifdef RICOCHEY_VIRAGES_LOCAL
        if(presentations&&pasLocal)++framesLocales;
        else if(mesureLocale&&pasLocal){
            bitume::verifier(cmd.status==MTLCommandBufferStatusCompleted,"Commande Metal inachevée");
            printf("CADENCE Metal %u %u %.6f %.6f\n",++framesLocales,pasLocal,
                (CACurrentMediaTime()-debutLocal)*1000.,(cmd.GPUEndTime-cmd.GPUStartTime)*1000.);
        }
        if(recetteMenu&&retourMenu){
            bitume::verifier(!mesureLocale||framesLocales==1010,"Mesure incomplète");
            bitume::verifier(!profil&&!defiQA&&!virages&&etat.ecran==E::Titre,"Retour au pont invalide");
            if(presentations){
                bitume::verifier(images==1013,"Séquence de présentation incomplète");
                finMesurePlanifiee=true;self.paused=YES;
                const auto serie=presentations;
                dispatch_group_notify(serie->groupe,dispatch_get_main_queue(),^{
                    const bool complet=serie->bilan();fflush(stdout);
                    if(!complet||controle->load()){fprintf(stderr,"Présentation absente ou invalide\n");exit(96);}
                    puts("PASS menu V, perte, R, arrivee, T, titre, profil absent.");
                    exit(0);
                });
                dispatch_after(dispatch_time(DISPATCH_TIME_NOW,5*NSEC_PER_SEC),dispatch_get_main_queue(),^{
                    fprintf(stderr,"Notification de présentation manquante\n");exit(97);
                });
                return;
            }
            printf("PASS menu V, perte, R, arrivee, T, titre, profil absent.\n");exit(0);
        }
#endif
        if(raccordVolumeQA&&raccordVolumeQA->fin()){
            raccordVolumeQA->valider();
            bitume::verifier(!profil&&(!dossier||captures==8),"Raccord : profil ou captures incorrects");
            exit(0);
        }
        if(defiActif&&navetteVolumeQA&&(defiQA->etat().tick>=navetterecette::fin||images>=115||defiQA->etat().termine)){
            using N=navetterecette::Cas;
            const auto cas=*navetteVolumeQA;
            const auto& e=defiQA->etat();
            const auto& porte=*defiQA->porteMobile();
            const bool casOK=cas==N::Ouvert?(navetteBordsQA==0&&navettePertesQA==0&&e.arc>porte.front()+porte.epaisseur()):
                cas==N::Ferme?(navetteBordsQA==1&&navettePertesQA==0&&navetteEvenementQA==106&&e.arc+382.+4.<porte.front()):
                    (navetteBordsQA==0&&navettePertesQA==1&&navetteEvenementQA==272&&navetteBilleApresQA>=20&&!defiQA->coqueVisible());
            const bool ok=casOK&&e.tick==navetterecette::fin&&!e.termine&&defiPauseVerifieeQA&&!profil&&
                sasmobilemonde::norme(e.bille-volumecouloir::Point{-68.02510241,0.,2351.91432847})<1.e-7&&
                cmd.status==MTLCommandBufferStatusCompleted;
            printf("NAVETTE FERRO HORS ÉCRAN : mode %d pas %u arc %.9f bord %u perte %u événement %u bille après %u pause %d XYZ=(%.9f %.9f %.9f) correct=%d.\n",
                   int(cas),e.tick,e.arc,navetteBordsQA,navettePertesQA,navetteEvenementQA,navetteBilleApresQA,
                   int(defiPauseVerifieeQA),e.bille.x,e.bille.y,e.bille.z,int(ok));
            fflush(stdout);exit(ok?0:63);
        }
        if(defiActif&&ascenseurRecetteQA&&(defiQA->etat().tick>=ascenseurrecette::fin||defiPerduQA||images>=100)){
            using P=ascenseurrecette::Phase;
            const auto phase=*ascenseurPhaseQA;
            const auto& e=defiQA->etat();
            const auto attentes=phase==P::Libre?(ascenseurImpactsQA==0&&!defiPerduQA&&e.bille.z>1100.):
                phase==P::Fermee?(ascenseurImpactsQA==1&&ascenseurTickQA==77&&defiPerduQA&&e.tick==99):
                    (ascenseurImpactsQA==1&&ascenseurTickQA==89&&!defiPerduQA&&e.bille.z>1100.&&e.vitesse.y>100.);
            const bool ok=attentes&&defiPauseVerifieeQA&&!profil&&ascenseurImagesQA>15&&
                cmd.status==MTLCommandBufferStatusCompleted;
            printf("ASCENSEUR FERRO HORS ÉCRAN : phase %d, tick %u, images %u, impacts %u à %u, pause=%d correct=%d.\n",
                    int(phase),e.tick,ascenseurImagesQA,ascenseurImpactsQA,ascenseurTickQA,int(defiPauseVerifieeQA),int(ok));
            fflush(stdout);exit(ok?0:62);
        }
        if(defiActif&&defiRecetteQA&&(defiPriseQA||defiPerduQA||images>=48)){
            const bool ok=defiBilleVueQA&&defiPauseVerifieeQA&&defiImagesQA>10&&defiRotationsQA>=25&&!profil&&
                cmd.status==MTLCommandBufferStatusCompleted&&
                (defiRecetteQA==1?defiPriseQA&&!defiPerduQA:defiPerduQA&&!defiPriseQA);
            printf("DÉFI METAL HORS ÉCRAN : sens=%d images=%u pas=%u événement=%u rotation=%u prise=%d raté=%d pause=%d XYZ=%d écart_cm=%.9f correct=%d.\n",
                    int(defiDirectionQA),defiImagesQA,defiQA->etat().tick,defiEvenementQA,defiRotationsQA,
                    int(defiPriseQA),int(defiPerduQA),int(defiPauseVerifieeQA),int(defiBilleVueQA),defiErreurMaxQA,int(ok));
            fflush(stdout);exit(ok?0:61);
        }
#endif
        if(verifierManette&&images==76){
            const auto cible=manetteCompacte?NSMakeSize(440,680):NSMakeSize(1100,690);
            const bool ok=std::abs(a.width-cible.width)<1&&std::abs(a.height-cible.height)<1&&
                etat.ecran==E::Jeu&&etat.confort&&(!dossier||captures==5)&&!manetteAvance&&!manetteBoost;
            printf("MANETTE NATIVE SIMULÉE : Infini, Démo, Aide, Options, Confort, Pause et Voyage 160 ; "
                   "A/B maintenus sans action parasite ; %.0f × %.0f ; captures=%u ; correct=%d.\n",
                   a.width,a.height,captures,int(ok));
            fflush(stdout);exit(ok?0:53);
        }
        if(verifierCroisiere&&images==62){
            const auto v=partie.etat().Speed;
            const bool ok=partie.voyageLong()&&v==(etat.croisiereRapide?525.f:500.f);
            printf("CROISIÈRE NATIVE : App Voyage, choix=%d, vitesse=%.2f u/s, correct=%d.\n",
                   int(etat.croisiereRapide),v,int(ok));
            fflush(stdout);exit(ok?0:56);
        }
        if(verifierClavier&&!verifierCroisiere&&images==42){
            const bool ok=a.width<=440.1&&a.height<=680.1&&a.height>640&&etat.ecran==E::Jeu&&etat.confort&&
                (!dossier||captures==4);
            printf("CLAVIER NATIF: Tab/Maj+Tab, Entrée/Espace, Options, Confort, Voyage et Pause ; %.0f × %.0f, %u captures, correct=%d.\n",
                  a.width,a.height,captures,int(ok));
            fflush(stdout);exit(ok?0:24);
        }
        if(arcadeGagne){
            const bool ok=partie.ciblesArcade()==6&&partie.sortieArcade()&&!partieProfil;
            printf("ARCADE NATIVE : cibles=%d, sas=%d, victoire=%d, score=%d, vies=%d, pas=%llu, profil isolé=%d, charge=%d, charge expirée=%d, polarité=%d.\n",
                partie.ciblesArcade(),partie.etat().Stage+1,int(partie.victoire()),partie.etat().Score,partie.etat().Lives,
                (unsigned long long)partie.etat().Tick,int(!partieProfil),int(partie.chargePrise()),int(partie.chargeExpiree()),partie.polariteVoyage());
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            const auto musique=son::detail::mesuresVoyage();
            printf("MUSIQUE NATIVE : ponts=%u, scenes=%u.\n",musique.ponts,musique.cues);
#endif
            if(mesureQA){
                finMesurePlanifiee=true;self.paused=YES;
                auto m=mesureJeu;const unsigned prevues=images-30;const double limiteCadence=cadenceMaxQA;
                dispatch_after(dispatch_time(DISPATCH_TIME_NOW,300*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
                    printf("Parcours complet : %u images attendues en mesure.\n",prevues);
                    const bool cadence=m->lire(prevues,limiteCadence);fflush(stdout);exit(!ok?14:cadence?0:18);
                });
                return;
            }
            exit(ok?0:14);
        }
        if(imageRaccord)printf("Raccord %s: stage %d, distance %.2f, image %u\n",imageRaccord==1?"avant":"après",partie.etat().Stage+1,partie.etat().Travel,images);
        if(imageFissure){
            printf("Fissure visible : vies=%d, fissures=%zu, profil réel non utilisé.\n",
                   partie.etat().Lives,effetsVisuels.fissures.size());
            exit(captures>=2&&effetsVisuels.fissures.size()==1?0:5);
        }
#if defined(RICOCHEY_QA) && RICOCHEY_QA
        if(volumeMobile&&sVolume>=5530.){
            printf("VOLUME MOBILE TERMINÉ : %.2f s ; %u images ; %u captures.\n",
                   sVolume/volumecouloir::vitesseBanc,images,captures);
            exit(!dossier||captures==std::size(capturesVolume)?0:54);
        }
#endif
#if defined(RICOCHEY_QA) && RICOCHEY_QA
#ifdef RICOCHEY_VOYAGE_VIRAGE
        if(cronus90MetalQA){
            if(images<=posesCronus90QA.size())return;
            auto pct=[](std::vector<double> v,int p){
                if(v.empty())return 0.0;
                std::sort(v.begin(),v.end());
                const size_t idx=std::min(v.size()-1,(v.size()*size_t(p)+99)/100-1);
                return v[idx];
            };
            printf("MESURE_CRONUS90 GPU=%s taille=%.0fx%.0f qualite=%s confort=%d n=%zu cpu_p50=%.3f cpu_p95=%.3f cpu_p99=%.3f gpu_p50=%.3f gpu_p95=%.3f gpu_p99=%.3f\n",
                   self.device.name.UTF8String,a.width,a.height,qualiteBasse?"basse":"haute",int(etat.confort),
                   cronus90CpuMs.size(),
                   pct(cronus90CpuMs,50),pct(cronus90CpuMs,95),pct(cronus90CpuMs,99),
                   pct(cronus90GpuMs,50),pct(cronus90GpuMs,95),pct(cronus90GpuMs,99));
            printf("PASS Cronus90 Metal %u captures\n",captures);
            fflush(stdout);exit(0);
        }
        if(demoMetalQA){
            if(images<=1+capturesDemoQA.size())return;
            bitume::verifier(!profil&&captures==capturesDemoQA.size()&&!etat.demo&&!attract.actif()&&
                etat.ecran==E::Titre&&partie.etat().Tick==120*Partie::secondesPresentation,
                "Retour de Démo absent ou série incomplète");
            printf("PASS Démo Metal 21600 pas, %u captures, retour au titre sans profil\n",captures);
            exit(0);
        }
        if(rythmeMetalQA){
            if(images<=posesRythmeQA.size())return;
            bitume::verifier(captures==posesRythmeQA.size()&&!profil,"Comparaison de rythme incomplète");
            printf("PASS %u captures de rythme Metal\n",captures);
            exit(0);
        }
#endif
        if(visionsMetalQA){
            if(images<=visionsMetalQA->attendues())return;
            bitume::verifier(captures==visionsMetalQA->attendues()&&!profil,"Comparaison des visions incomplète");
            printf("PASS %u captures des visions Metal\n",captures);
            exit(0);
        }
        if(ondeMetalQA){
            if(images<=OndeMetalQA::images)return;
            bitume::verifier(captures==OndeMetalQA::images&&!profil,"Comparaison Metal incomplète");
            printf("PASS %u captures de l’onde Metal\n",captures);
            exit(0);
        }
#endif
        if(gele&&!volumeMobile&&images>=(mesureQA?limiteQA:9u)){
            printf("Pose QA ; stage %d ; distance=%.2f ; bille=%.2f ; zoom=%.4f ; %zu x %zu ; objets=%u\n",
                partie.etat().Stage+1,partie.etat().Travel,partie.etat().BallDepth,partie.focale(etat.confort),tex.width,tex.height,poses);
            const bool ok=!dossier||captures==(retoursQA?retoursQA:1u);
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            if([NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_POSE"] isEqualToString:@"atelier"]){
                unsigned nDetail=0,nLoin=0,nMobile=0;
                for(const auto& o:sceneJeu.objets){
                    nDetail+=o.forme==scene::BobineAtelier;
                    nLoin+=o.forme==scene::BobineAtelierLoin;
                    nMobile+=o.forme==scene::MasselotteAtelier;
                }
                printf("Atelier : %u bobines détaillées + %u simplifiées ; %u axes ; %zu triangles de machines par passe.\n",
                    nDetail,nLoin,nMobile,(nDetail*nb[scene::BobineAtelier]+nLoin*nb[scene::BobineAtelierLoin]+
                    nMobile*nb[scene::MasselotteAtelier])/3);
            }
            if(mesureQA){
                finMesurePlanifiee=true;self.paused=YES;
                const auto m=mesureJeu;
                const unsigned prevues=images-30;
                const double seuil=cadenceMaxQA;
                dispatch_after(dispatch_time(DISPATCH_TIME_NOW,300*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
                    const bool cadre=m->lire(prevues,seuil);fflush(stdout);exit(!ok?4:cadre?0:18);
                });
                return;
            }
#endif
            exit(ok?0:4);
        }
#if defined(RICOCHEY_QA) && RICOCHEY_QA
        const bool presentationQA=[choixTitreQA isEqualToString:@"demo"];
        const bool presentationCompleteQA=presentationQA&&
            [NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_DEMO_COMPLETE"] isEqualToString:@"oui"];
        if(presentationCompleteQA&&images>12&&!etat.demo){
            const auto tick=partie.etat().Tick;
            const bool fini=etat.ecran==E::Titre&&!partieProfil&&partie.etat().Stage>=6&&
                tick==120*Partie::secondesPresentation&&!partie.perdu()&&!partie.victoire();
            if(verifierFilm&&profil){
                [self fermerPartie];
                printf("FILM VRAI : fermeture du profil de recette.\n");
            }
            printf("DÉMONSTRATION NATIVE COMPLÈTE : %lld pas, secteur %d, retour au titre=%d.\n",
                static_cast<long long>(tick),partie.etat().Stage+1,int(fini));
            if(mesureQA){
                finMesurePlanifiee=true;self.paused=YES;
                const auto m=mesureJeu;
                const auto w=tex.width,h=tex.height,aa=echantillons;
                const double seuil=cadenceMaxQA;
                dispatch_after(dispatch_time(DISPATCH_TIME_NOW,300*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
                    printf("Mode %zu × %zu, MSAA %zu× ; %u images soumises après amorce.\n",w,h,aa,m->soumises);
                    for(const auto &[secteur,image]:m->raccords)
                        printf("Démo : secteur %d à l’image soumise %u.\n",secteur+1,image);
                    const bool cadre=m->lire(m->soumises,seuil);fflush(stdout);exit(!fini?33:cadre?0:18);
                });
                return;
            }
            exit(fini?0:33);
        }
        if(presentationQA&&!presentationCompleteQA&&images>=240){
            const auto tick=partie.etat().Tick;
            const auto distance=partie.etat().Travel;
            const auto stage=partie.etat().Stage;
            const bool vol=etat.demo&&attract.presentation()&&!partieProfil&&tick>=120&&distance>100.;
            NSEvent* esc=[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0
                timestamp:t windowNumber:self.window.windowNumber context:nil characters:@"\033"
                charactersIgnoringModifiers:@"\033" isARepeat:NO keyCode:53];
            [self keyDown:esc];
            const bool retour=etat.ecran==E::Titre&&!etat.demo;
            printf("DÉMONSTRATION NATIVE : secteur=%d distance=%.2f pas=%lld ; retour Échap=%d, profil désactivé=%d.\n",
                stage+1,distance,static_cast<long long>(tick),int(retour),int(!partieProfil));
            if(verificationNavette){
                const bool exterieurAttendu=![verificationNavette isEqualToString:@"confort"]&&
                                           ![verificationNavette isEqualToString:@"portrait"];
                const bool cadre=(navetteImagesQA>0)==exterieurAttendu&&navetteCockpitQA;
                printf("DÉMO NAVETTE : %u images en extérieur, cockpit=%d, cadre=%d.\n",
                  navetteImagesQA,int(navetteCockpitQA),int(cadre));
                if(!cadre)exit(59);
            }
            exit(vol&&retour&&!partieProfil?0:32);
        }
#endif
        bool attendreArcade=false;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
        attendreArcade=!traceArcade.empty()||presentationCompleteQA;
#endif
        if(test&&!defiActif&&!volumeMobile&&!verifierDemo&&!attendreArcade&&images>=limiteQA){
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            if(conteVolQA){
                const auto& e=partie.etat();
                printf("%s VOL : dernier trajet %.2f ; pas %llu ; dose %.3f\n",
                       dubVolQA?"DUB":fractalVolQA?"FRACTAL":"CONTE",e.Travel,
                       (unsigned long long)e.Tick,effetsVisuels.doseCapsule(etat.confort));
                exit(e.Tick>100?0:34);
            }
            if(ecritureVoyageQA){fprintf(stderr,"Sas suivant non atteint en qualification de sauvegarde.\n");exit(17);}
#endif
            if(verifierFissure){fprintf(stderr,"Fissure QA non détectée.\n");exit(5);}
            fprintf(stdout,"GPU=%s menu=12 images=%u objets=%u pas=%llu impacts=%u audio=%s captures=%u lumières=%u max_étincelles=%u\n",self.device.name.UTF8String,images,poses,(unsigned long long)partie.etat().Tick,impacts,audio?"sortie ouverte":"indisponible",captures,effetsVisuels.generation,maxEtincelles);
            unsigned capturesAttendues=verifierRaccord?4u:verifierEffets?3u:2u;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            if(captureFrontQA)capturesAttendues=2u+std::size(phasesFront)+(detailAmorceQA?2u:0u);
#endif
            bool ok=poses&&partie.etat().Tick>100&&(choixTitreQA|| (verifierRaccord?partie.etat().Stage==int(departQA)+1:impacts>0))&&
                (!dossier||captures==capturesAttendues);
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            if(captureFrontQA)ok=ok&&departFrontQA>0;
#endif
            if(verifierEffets)ok=ok&&effetsVisuels.generation>0&&(etat.confort?maxEtincelles==0:maxEtincelles>0);
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            if([NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_PHASE_REELLE"] isEqualToString:@"oui"]){
                printf("Tempo vers le décor : %u phases audio distinctes ; %u nouveaux temps ; intensité %.2f.\n",
                       phasesAudioQA,passagesTempsQA,intensiteTempo);
                ok=ok&&(etat.confort?(phasesAudioQA==0&&intensiteTempo==0.f):(phasesAudioQA>30&&passagesTempsQA>=2));
            }
            if([NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_ONDE_IMPACT"] isEqualToString:@"oui"])
                ok=ok&&(etat.confort?!ondeImpactVerifieeQA:ondeImpactVerifieeQA);
            if([NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_MUSIQUE_INFINI"] isEqualToString:@"oui"]){
                const auto m=son::detail::mesuresVoyage();
                const unsigned ateliers=m.cues&musique::masqueInfini();
                const unsigned n=unsigned(__builtin_popcount(ateliers));
                const auto morceaux=unsigned(__builtin_popcount(m.morceaux&~1u));
                printf("DÉRIVE MUSICALE : %u ateliers joués, %u morceaux, %u ponts ; disposition=0x%x.\n",n,morceaux,m.ponts,ateliers);
                ok=ok&&n>=2&&morceaux>=2&&m.ponts>=2;
                printf("DÉCOR SUR LES BASSES : %u variations ; crête %.3f.\n",variationsBassesQA,maximumBassesQA);
                ok=ok&&(etat.confort?(variationsBassesQA==0&&maximumBassesQA==0.f):
                    (variationsBassesQA>30&&maximumBassesQA>.07f));
            }
            if(stressArcade)printf("Stress arcade : %u déclenchements, distance %.3f, score %d, vies %d.\n",
                effetsVisuels.bonusVisuels,partie.etat().Travel,partie.etat().Score,partie.etat().Lives);
#endif
            if(mesureQA){
                finMesurePlanifiee=true;self.paused=YES;
                auto m=mesureJeu;
                const auto w=sortieQA.width,h=sortieQA.height;
                const auto aa=echantillons;
                const unsigned total=limiteQA-30;const double limiteCadence=cadenceMaxQA;
                dispatch_after(dispatch_time(DISPATCH_TIME_NOW,300*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
                    printf("Mode %zu × %zu, MSAA %zu× ; %u images prévues en mesure.\n",w,h,aa,total);
                    const bool cadence=m->lire(total,limiteCadence);fflush(stdout);exit(!ok?3:cadence?0:18);
                });
                return;
            }
            fflush(stdout);exit(ok?0:3);
        }
    }
}
@end

#ifdef RICOCHEY_ESSAI
#include "essai/Bande.hpp"
#endif
#ifdef RICOCHEY_TRIP
#include "essai/trip/BandeTrip.hpp"
#endif
@interface MindballApp : NSObject<NSApplicationDelegate,NSWindowDelegate>
@property (nonatomic,weak) Jeu* jeu;
#ifdef RICOCHEY_TRIP
@property (nonatomic) BOOL pleinEcranRepondu; // macOS a fini le passage en plein écran, ou l'a refusé
#endif
@end
@implementation MindballApp
-(BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication*)app{return YES;}
#ifdef RICOCHEY_TRIP
// Le son s'arrête avant que le programme ne range ses données : sinon le fil audio pouvait les lire en train de disparaître.
-(void)applicationWillTerminate:(NSNotification*)notification{
    if(auto* c=journal::carnet()){ // le journal d'abord : il est petit, et rien de ce qui suit ne peut le perdre
        const auto type=NSApp.currentEvent.type;
        c->finir(!c->fermeture.empty()?c->fermeture:type==NSEventTypeKeyDown?"touche (Cmd+Q)":
            type==NSEventTypeLeftMouseUp||type==NSEventTypeLeftMouseDown?"menu Quitter":"demandée par macOS (Dock, extinction)");
    }
    [self.jeu fermerPartie];son::fermer();
}
-(void)windowWillClose:(NSNotification*)notification{if(auto* c=journal::carnet())if(c->fermeture.empty())c->fermeture="fenêtre fermée";}
#else
-(void)applicationWillTerminate:(NSNotification*)notification{[self.jeu fermerPartie];}
#endif
-(void)windowWillEnterFullScreen:(NSNotification*)notification{[self.jeu transitionPleinEcran];}
-(void)windowWillExitFullScreen:(NSNotification*)notification{[self.jeu transitionPleinEcran];}
#ifdef RICOCHEY_TRIP
-(void)windowDidFailToEnterFullScreen:(NSWindow*)window{self.pleinEcranRepondu=YES;[self.jeu pleinEcranEchoue];}
-(void)windowDidEnterFullScreen:(NSNotification*)notification{self.pleinEcranRepondu=YES;[self.jeu pleinEcranReel:YES];}
#else
-(void)windowDidFailToEnterFullScreen:(NSWindow*)window{[self.jeu pleinEcranEchoue];}
-(void)windowDidEnterFullScreen:(NSNotification*)notification{[self.jeu pleinEcranReel:YES];}
#endif
-(void)windowDidFailToExitFullScreen:(NSWindow*)window{[self.jeu pleinEcranEchoue];}
-(void)windowDidExitFullScreen:(NSNotification*)notification{[self.jeu pleinEcranReel:NO];}
-(void)windowDidResignKey:(NSNotification*)notification{[self.jeu perdrePremierPlan];}
@end
#ifdef RICOCHEY_TRIP
#include "essai/trip/LancementTrip.hpp"
#endif

int main(int argc,char** argv){
    @autoreleasepool {
        try {
#ifdef RICOCHEY_TRIP
            // --pilote parfait | debutant-souris | habitue-souris : qui tient la vitre
            // dans --photos, --bande et --bilan. Se place n'importe où ; TRIP_PILOTE fait pareil.
            if(const char* p=std::getenv("TRIP_PILOTE");p&&!jeutrip::choisirPilote(p)){
                fprintf(stderr,"Pilote inconnu : parfait, debutant-souris ou habitue-souris.\n");return 2;
            }
            for(int i=1;i<argc;++i)if(!strcmp(argv[i],"--pilote")){
                if(i+1>=argc||!jeutrip::choisirPilote(argv[i+1])){
                    fprintf(stderr,"Pilote inconnu : parfait, debutant-souris ou habitue-souris.\n");return 2;
                }
                for(int j=i;j+2<=argc;++j)argv[j]=argv[j+2];
                argc-=2;break;
            }
#endif
            bool essai=argc>1&&strcmp(argv[1],"--essai")==0;
#ifdef RICOCHEY_VOYAGE_DIRECT
            if(essai){fprintf(stderr,"Le mode d’essai exige le candidat isolé.\n");return 2;}
            if(argc>1&&strcmp(argv[1],"--verifier-demarrage")==0){
                if(argc!=2)return 2;
                essai=true;
            }
#ifdef RICOCHEY_ESSAI
            // Même programme, sans fenêtre, son ni sauvegarde.
            const bool photosEssai=argc>2&&strcmp(argv[1],"--photos")==0;
            if(photosEssai)essai=true;
#ifdef RICOCHEY_TRIP
            if(argc>2&&strcmp(argv[1],"--bande")==0)return bandeTrip(argc-2,argv+2);
            if(argc>2&&strcmp(argv[1],"--bilan")==0)return bilanTrip(argc-2,argv+2);
            const bool mesureEssai=std::getenv("TRIP_CACHEE")!=nullptr; // fenêtre jamais montrée (LancementTrip.hpp) : rien dans le Dock
#else
            if(argc>2&&strcmp(argv[1],"--bande")==0)return bandeEssai(argc-2,argv+2);
            // Vraie fenêtre et vraie cadence, muette et en arrière-plan.
            const bool mesureEssai=argc>1&&strcmp(argv[1],"--mesurer")==0;
#endif
#endif
#endif
#ifdef RICOCHEY_KIT_ISOLE
            profilessai::exiger([NSBundle.mainBundle.bundleIdentifier isEqualToString:@"fr.estrasse.ricochey.qa.attentes"],
                                "Identifiant du kit absent");
            if(profilessai::verification()){
                if(argc!=3||strcmp(argv[1],"--verifier-profil-qa")||
                   (strcmp(argv[2],"neuf")&&strcmp(argv[2],"reprise")))return 2;
                essai=true;
            }
#endif
#ifdef RICOCHEY_TRIP
            // Photos des trips dans des états forcés, hors écran : essai/trip/Poses.mm.
            const bool posesTrip=argc>3&&strcmp(argv[1],"--poses")==0;
            if(posesTrip)essai=true;
#endif
            auto app=[NSApplication sharedApplication];
            auto delegue=[MindballApp new];app.delegate=delegue;
#ifdef RICOCHEY_ESSAI
            [app setActivationPolicy:essai||mesureEssai?NSApplicationActivationPolicyAccessory:NSApplicationActivationPolicyRegular];
#else
            [app setActivationPolicy:essai?NSApplicationActivationPolicyAccessory:NSApplicationActivationPolicyRegular];
#endif
            auto gpu=MTLCreateSystemDefaultDevice();
            bitume::verifier(gpu,"Metal n’a pas trouvé de GPU");
#ifdef RICOCHEY_TRIP
            // Le vrai lancement : une fenêtre noire tout de suite, le jeu dedans dès que les nuanceurs sont prêts.
            if(!essai)return ouvrirTrip(app,delegue,gpu);
#endif
            auto vue=[[Jeu alloc] initAvecGPU:gpu test:essai];delegue.jeu=vue;
#ifdef RICOCHEY_VOYAGE_DIRECT
            if(essai){
#ifdef RICOCHEY_TRIP
                if(posesTrip)return [vue photographierPoses:argc-2 choix:argv+2];
#endif
#ifdef RICOCHEY_KIT_ISOLE
                if(profilessai::verification()){
                    [vue verifierProfilQA:!strcmp(argv[2],"reprise")];
                    return 0;
                }
#endif
#ifdef RICOCHEY_TRIP
                if(photosEssai)return [vue photographierTrip:argc-2 choix:argv+2];
#elif defined(RICOCHEY_ESSAI)
                if(photosEssai)return [vue photographierEssai:argc-2 choix:argv+2];
#endif
                if(![vue verifierDemarrage])return 3;
                printf("Démarrage Metal %s, quatre images du titre, sans fenêtre, profil ni audio.\n",gpu.name.UTF8String);
                return 0;
            }
#endif
            auto win=[[NSWindow alloc] initWithContentRect:vue.frame styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskResizable|NSWindowStyleMaskMiniaturizable backing:NSBackingStoreBuffered defer:NO];
            auto barre=[NSMenu new];auto application=[NSMenuItem new];[barre addItem:application];
            auto commandes=[NSMenu new];[commandes addItemWithTitle:@"Quitter Ricochey" action:@selector(terminate:) keyEquivalent:@"q"];application.submenu=commandes;app.mainMenu=barre;
            win.delegate=delegue;win.releasedWhenClosed=NO;win.title=@"Ricochey · FERRO";
#ifdef RICOCHEY_ESSAI
            win.title=@"Ricochey Essai · Les rebonds qui construisent";
#endif
#ifdef RICOCHEY_TRIP
            win.title=@TRIP_NOM;
#endif
#ifdef RICOCHEY_VIRAGES_LOCAL
            win.title=@"Ricochey · Virages locaux · V depuis le pont · Sans sauvegarde";
#endif
#ifdef RICOCHEY_CANDIDAT_VOYAGE
            win.title=@"Ricochey · Voyage C1 · 0.1.11 (56) · Profil temporaire";
#elif defined(RICOCHEY_VOYAGE_VIRAGE) && !defined(RICOCHEY_VOYAGE_DIRECT)
            win.title=@"Ricochey · Voyage local · Profil temporaire";
#endif
#ifdef RICOCHEY_KIT_ISOLE
            win.title=@"Ricochey QA Attentes · Profil de test isolé";
#endif
            win.contentMinSize=NSMakeSize(400,330);win.contentView=vue;[win center];
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            if(essai&&std::getenv("RICOCHEY_QA_HORS_ECRAN")){
                printf("QA HORS ÉCRAN : aucune présentation AppKit.\n");
                const auto choix=NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_CLIC_V3"];
                if([choix isEqualToString:@"clavier"])[win setContentSize:NSMakeSize(440,680)];
                const unsigned limite=
#ifdef RICOCHEY_VOYAGE_VIRAGE
                    [vue limiteSerieQA]?:
                    std::getenv("RICOCHEY_QA_CAMPAGNE")?2001:
                    std::getenv("RICOCHEY_QA_DEMO_COMPLETE")?3000:
#endif
#ifdef RICOCHEY_VIRAGES_LOCAL
                    std::getenv("RICOCHEY_QA_CADENCE")?1024:
#endif
                    // Le scénario manette commun se termine à l’image 76.
                    std::getenv("RICOCHEY_QA_MANETTE")?80:
                    (std::getenv("RICOCHEY_QA_MENU_VIRAGES")||[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_DEFI_VOLUME"] isEqualToString:@"raccord"]||std::getenv("RICOCHEY_QA_ASCENSEUR_RECETTE")||std::getenv("RICOCHEY_QA_NAVETTE_VOLUME"))?128:64;
                for(unsigned i=0;i<limite;++i)[vue drawInMTKView:vue];
                return 95;
            }
#endif
#ifdef RICOCHEY_ESSAI
            if(mesureEssai){
                win.ignoresMouseEvents=YES;[win orderBack:nil];
                [vue mesurerEssai:argc>2?std::atof(argv[2]):20 salle:argc>3?unsigned(std::atoi(argv[3])-1):0];
                [app run];
                app.delegate=nil;
                return 0;
            }
#endif
            if(vue.frame.size.height>vue.frame.size.width)[vue dimensionnerFenetre:YES];
#ifdef RICOCHEY_VIRAGES_LOCAL
            if(essai&&std::getenv("RICOCHEY_QA_PRESENTATIONS_VIRAGES")){
                // Fenêtre accessoire de mesure sans activation, ni prise de la souris.
                win.ignoresMouseEvents=YES;
                [win orderFrontRegardless];
            }else
#endif
            { [win makeKeyAndOrderFront:nil];[win makeFirstResponder:vue]; }
#ifdef RICOCHEY_TRIP
            [vue lancerTrip];
#elif defined(RICOCHEY_ESSAI)
            [vue lancerEssai:0];
#endif
            if(!essai){
                [app activate];
#ifdef RICOCHEY_ESSAI
                // Plein écran : macOS réserve alors les cœurs rapides au jeu.
                [win toggleFullScreen:nil];
#else
                if([vue pleinEcranInitial])[win toggleFullScreen:nil];
#endif
            }
            [app run];
            app.delegate=nil;
            return 0;
        }catch(const std::exception& e){fprintf(stderr,"Mindball : %s\n",e.what());return 2;}
    }
}
