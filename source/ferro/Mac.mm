#import <Cocoa/Cocoa.h>
#import <MetalKit/MetalKit.h>
#import <GameController/GameController.h>
#import <ImageIO/ImageIO.h>
#include "Menu.hpp"
#include "MiseAJour.hpp"
#include "ReliefParoi.hpp"
#include "Scene.hpp"
#include "PoseSerre.hpp"
#include "Son.hpp"
#include "Portes.hpp"
#include "Profil.hpp"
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

struct Sommet {scene::V p,n;};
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
// Deux silhouettes originales lues à distance : gélule et comprimé
// biseauté. Le format de sommet existant porte le marquage de la surface.
static std::vector<Sommet> pilule(bool capsule){
    struct Anneau{float axe,rayon,nAxial,nRadial;};
    std::vector<Anneau> profil;
    if(capsule){
        for(int demi:{-1,1})for(int r=0;r<=6;++r){
            const float angle=PI*.5f*(float(r)/6.f+(demi<0?-1.f:0.f));
            const float t=std::sin(angle),u=std::cos(angle);
            profil.push_back({demi*.255f+.245f*t,.245f*std::max(0.f,u),t,u});
        }
    }else{
        profil={{-.171f,0,-1,0},{-.171f,.376f,-1,0},{-.128f,.48f,-.63f,.7766f},
                {.128f,.48f,.63f,.7766f},{.171f,.376f,1,0},{.171f,0,1,0}};
    }
    constexpr int faces=28;
    auto sommet=[&](size_t r,int i){
        const auto a=profil[r];
        const float g=i*(2.f*PI/faces),c=std::cos(g),s=std::sin(g);
        const float x=a.rayon*c,z=a.rayon*s,nx=a.nRadial*c,nz=a.nRadial*s;
        if(capsule)return Sommet{{x,a.axe,z,a.axe},{nx,a.nAxial,nz,x}};
        return Sommet{{x,z,a.axe,x},{nx,nz,a.nAxial,z}};
    };
    std::vector<Sommet> mesh;mesh.reserve((profil.size()-1)*faces*6);
    for(size_t r=0;r+1<profil.size();++r)for(int i=0;i<faces;++i){
        const auto a=sommet(r,i),b=sommet(r,i+1),c=sommet(r+1,i+1),d=sommet(r+1,i);
        mesh.insert(mesh.end(),{a,b,c,a,c,d});
    }
    return mesh;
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
static id<MTLLibrary> shader(id<MTLDevice> d,NSString* nom){
    auto url=[[NSBundle mainBundle] URLForResource:nom withExtension:@"metal"];
    if(!url) throw std::runtime_error("Shader absent");
    NSError* err=nil;
    auto texte=[NSString stringWithContentsOfURL:url encoding:NSUTF8StringEncoding error:&err];
    if(!texte) throw std::runtime_error(err.localizedDescription.UTF8String);
    auto lib=[d newLibraryWithSource:texte options:nil error:&err];
    if(!lib) throw std::runtime_error(err.localizedDescription.UTF8String);
    return lib;
}
static id<MTLRenderPipelineState> programme(id<MTLDevice> gpu,id<MTLLibrary> lib,NSString* vs,NSString* fs,bool melange,MTLPixelFormat format=MTLPixelFormatBGRA8Unorm_sRGB,NSUInteger echantillons=1,bool couleur=true){
    auto d=[MTLRenderPipelineDescriptor new];
    d.vertexFunction=[lib newFunctionWithName:vs];d.fragmentFunction=[lib newFunctionWithName:fs];
    d.depthAttachmentPixelFormat=MTLPixelFormatDepth32Float;d.rasterSampleCount=echantillons;
    auto c=d.colorAttachments[0];c.pixelFormat=format;c.blendingEnabled=melange;
    c.writeMask=couleur?MTLColorWriteMaskAll:MTLColorWriteMaskNone;
    c.sourceRGBBlendFactor=MTLBlendFactorOne;c.destinationRGBBlendFactor=MTLBlendFactorOneMinusSourceAlpha;
    c.sourceAlphaBlendFactor=MTLBlendFactorOne;c.destinationAlphaBlendFactor=MTLBlendFactorOneMinusSourceAlpha;
    NSError* error=nil;auto p=[gpu newRenderPipelineStateWithDescriptor:d error:&error];
    if(!p)throw std::runtime_error(error.localizedDescription.UTF8String);
    return p;
}

struct MesureJeu {
    std::mutex verrou;
    std::vector<double> image, gpu;
    unsigned absentes=0;
    unsigned filePleine=0;
    void lire(){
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
    }
};

struct PorteGPU {
    id<MTLBuffer> buffer=nil;
    NSUInteger taille=0;
    float w=0,h=0,profondeur=0;
    TArray<FRicocheyHoleData> trous;
    bool meme(const scene::PorteActive& porte) const {
        if(!buffer||w!=porte.largeur||h!=porte.hauteur||profondeur!=porte.epaisseur||trous.Num()!=porte.trous.Num())return false;
        for(int i=0;i<trous.Num();++i){
            const auto& a=trous[i];const auto& b=porte.trous[i];
            if(a.X!=b.X||a.Y!=b.Y||a.Width!=b.Width||a.Height!=b.Height||a.Shape!=b.Shape||a.Rotation!=b.Rotation)return false;
        }
        return true;
    }
};

@interface Jeu : MTKView<MTKViewDelegate>
-(instancetype)initAvecGPU:(id<MTLDevice>)gpu test:(BOOL)test;
-(void)fermerPartie;
-(BOOL)pleinEcranInitial;
-(void)pleinEcranReel:(BOOL)plein;
-(void)perdrePremierPlan;
@end

@implementation Jeu {
    id<MTLBuffer> reliefParoi;
    NSUInteger nbReliefParoi;
    float intensiteTempo, dernierTempsMusical, derniereMesureMusicale;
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
    bool repriseVoyageQA;
#endif
    int dernierStageProfil;
    bool partieProfil;
    demo::Cycle attract;
    fx::Effets effetsVisuels;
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
    id<MTLCommandQueue> file;
    id<MTLRenderPipelineState> rendu, transparent, renduReflet, refletTransparent, masqueObstacle, masqueReflet, tableau, etalonnage;
    id<MTLComputePipelineState> halo;
    id<MTLTexture> sceneHDR, haloHDR, refletHDR, refletZ, sceneMulti, sceneMultiZ;
    NSUInteger echantillons;
    bool sansRefletQA,sansTableauQA,sansAAQA,mesureQA,finMesurePlanifiee;
    std::shared_ptr<MesureJeu> mesureJeu;
    unsigned limiteQA,departQA;
    NSMutableDictionary<NSString*,NSArray<id<MTLTexture>>*>* surfaces;
    MTKTextureLoader* chargeur;
    id<MTLTexture> lumiereHDR;
    std::map<int,PorteGPU> portesGPU;
    int dernierStageGPU;
    id<MTLDepthStencilState> profondeur, sansProfondeur, verre, profondeurEgale;
    id<MTLBuffer> formes[scene::Nombre];
    NSUInteger nb[scene::Nombre];
    double ancien,reste;
    BOOL avance,boost,lance,test;
    BOOL avanceTouche,boostTouche,left,right,haut,bas;
    BOOL manetteActive,manetteAvance,manetteBoost,ancienConfirme,anciennePause;
    int ancienneDirection;
    FVector2D brut,lisse;
    GCController* manette;
    BOOL audio,poseSerre;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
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
-(instancetype)initAvecGPU:(id<MTLDevice>)gpu test:(BOOL)essai{
    if(!(self=[super initWithFrame:NSMakeRect(0,0,1100,690) device:gpu])) return nil;
    test=essai;limiteQA=240;departQA=0;
    dernierStageProfil=-1;partieProfil=false;toucheDemo=USHRT_MAX;
    NSString* cheminProfil=nil;
    if(!test){
        auto repertoire=[NSFileManager.defaultManager URLsForDirectory:NSApplicationSupportDirectory inDomains:NSUserDomainMask].firstObject;
        auto chemin=[[repertoire URLByAppendingPathComponent:@"Ricochey FERRO" isDirectory:YES] URLByAppendingPathComponent:@"Profil.plist"];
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
            profilTest=!demoTest&&!repriseVoyageQA;cheminProfil=fichier.path;
            if(demoTest)octetsAvantDemo=[NSData dataWithContentsOfURL:fichier];
        }
    }
#endif
    if(cheminProfil){
        profil.emplace(cheminProfil.UTF8String);
        fileVoyage=dispatch_queue_create("fr.estrasse.ricochey.voyage",DISPATCH_QUEUE_SERIAL);
        pointVoyage=profil->lireVoyage(voyageInvalide);
        etat.repriseVoyage=pointVoyage&&!pointVoyage->terminee()?pointVoyage->section:-1;
        etat.voyageNonSauve=voyageInvalide;
        if(profil&&!profil->lire())fprintf(stderr,"Ricochey : profil illisible, original conservé.\n");
        if(profil){
            const auto& op=profil->options;
            etat.sonActif=op.son;etat.musiqueActive=op.musique;
            etat.confort=op.confort;etat.palette=op.palette;etat.grandHUD=op.grandHUD;
            etat.pleinEcran=op.pleinEcran;etat.difficulte=op.difficulte;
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
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    auto env=NSProcessInfo.processInfo.environment;
    attenteGPU=test&&[env[@"RICOCHEY_QA_GPU_SYNC"] isEqualToString:@"oui"];
    sansRefletQA=test&&[env[@"RICOCHEY_QA_REFLET"] isEqualToString:@"non"];
    sansTableauQA=test&&[env[@"RICOCHEY_QA_TABLEAU"] isEqualToString:@"non"];
    sansAAQA=test&&[env[@"RICOCHEY_QA_AA"] isEqualToString:@"non"];
    mesureQA=test&&[env[@"RICOCHEY_QA_MESURE"] isEqualToString:@"oui"];
    if(mesureQA){
        mesureJeu=std::make_shared<MesureJeu>();
        const int n=[env[@"RICOCHEY_QA_IMAGES"] intValue];
        if(n>0)limiteQA=unsigned(std::clamp(n,240,6000));
        departQA=unsigned(std::clamp([env[@"RICOCHEY_QA_STAGE"] intValue]-1,0,49));
    }
    effetsTest=test&&env[@"RICOCHEY_QA_FX"]!=nil;
    fissureTest=effetsTest&&[env[@"RICOCHEY_QA_FX"] isEqualToString:@"fissure"];
    if(effetsTest)etat.confort=[env[@"RICOCHEY_QA_FX"] isEqualToString:@"confort"];
    poseUnreal=test&&env[@"RICOCHEY_QA_POSE"]!=nil;
    poseSerre=poseUnreal&&[env[@"RICOCHEY_QA_POSE"] isEqualToString:@"serre"];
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
        auto s=poseSerre?CGSizeMake(poseserre::Largeur,poseserre::Hauteur):[env[@"RICOCHEY_QA_POSE"] isEqualToString:@"chrome"]?CGSizeMake(1376,774):CGSizeMake(956,440);
        self.frame=NSMakeRect(0,0,s.width,s.height);
        self.autoResizeDrawable=NO;self.drawableSize=s;
    }
#endif
    self.delegate=self; self.preferredFramesPerSecond=60;
    if(test)self.framebufferOnly=NO;
    self.colorPixelFormat=MTLPixelFormatBGRA8Unorm_sRGB;self.depthStencilPixelFormat=MTLPixelFormatDepth32Float;
    self.clearColor=MTLClearColorMake(.002,.003,.008,1);self.clearDepth=1;
    file=[gpu newCommandQueue];
    auto jeu=shader(gpu,@"Jeu");
    echantillons=!sansAAQA&&[gpu supportsTextureSampleCount:4]?4:1;
    rendu=programme(gpu,jeu,@"tunnel",@"surface",false,MTLPixelFormatRGBA16Float,echantillons);
    transparent=programme(gpu,jeu,@"tunnel",@"surface",true,MTLPixelFormatRGBA16Float,echantillons);
    renduReflet=echantillons==1?rendu:programme(gpu,jeu,@"tunnel",@"surface",false,MTLPixelFormatRGBA16Float);
    refletTransparent=echantillons==1?transparent:programme(gpu,jeu,@"tunnel",@"surface",true,MTLPixelFormatRGBA16Float);
    masqueObstacle=programme(gpu,jeu,@"tunnel",@"profondeurObstacle",false,MTLPixelFormatRGBA16Float,echantillons,false);
    masqueReflet=echantillons==1?masqueObstacle:programme(gpu,jeu,@"tunnel",@"profondeurObstacle",false,MTLPixelFormatRGBA16Float,1,false);
    surfaces=[NSMutableDictionary new];chargeur=[[MTKTextureLoader alloc] initWithDevice:gpu];
    dernierStageGPU=-1;
    auto hdr=[[NSBundle mainBundle] URLForResource:@"Neons" withExtension:@"rgba16f"];
    auto pixels=hdr?[NSData dataWithContentsOfURL:hdr]:nil;
    bitume::verifier(pixels.length>8,"Environnement HDR Ricochey absent");
    uint32_t wh[2];std::memcpy(wh,pixels.bytes,sizeof wh);
    const NSUInteger w=wh[0],h=wh[1];
    bitume::verifier(w>0&&w<=8192&&h>0&&h<=4096&&pixels.length==8+w*h*8,"Environnement HDR Ricochey invalide");
    auto td=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float width:w height:h mipmapped:YES];
    td.storageMode=MTLStorageModeShared;td.usage=MTLTextureUsageShaderRead;
    lumiereHDR=[gpu newTextureWithDescriptor:td];
    bitume::verifier(lumiereHDR!=nil,"Texture HDR Metal indisponible");
    [lumiereHDR replaceRegion:MTLRegionMake2D(0,0,w,h) mipmapLevel:0 withBytes:static_cast<const char*>(pixels.bytes)+8 bytesPerRow:w*8];
    auto mip=[file commandBuffer];auto charge=[mip blitCommandEncoder];
    [charge generateMipmapsForTexture:lumiereHDR];[charge endEncoding];[mip commit];
    auto composition=shader(gpu,@"Composition");
    tableau=programme(gpu,composition,@"tableau",@"pixel",true);
    etalonnage=programme(gpu,composition,@"tableau",@"etalonner",false);
    NSError* erreurHalo=nil;halo=[gpu newComputePipelineStateWithFunction:[composition newFunctionWithName:@"halo"] error:&erreurHalo];
    if(!halo)throw std::runtime_error(erreurHalo.localizedDescription.UTF8String);
    auto d=[MTLDepthStencilDescriptor new];
    sansProfondeur=[gpu newDepthStencilStateWithDescriptor:d];d.depthCompareFunction=MTLCompareFunctionLess;
    verre=[gpu newDepthStencilStateWithDescriptor:d]; d.depthWriteEnabled=YES;
    profondeur=[gpu newDepthStencilStateWithDescriptor:d];
    d.depthCompareFunction=MTLCompareFunctionEqual;d.depthWriteEnabled=NO;
    profondeurEgale=[gpu newDepthStencilStateWithDescriptor:d];
    const auto grille=reliefparoi::maillage<Sommet>();
    nbReliefParoi=grille.size();
    reliefParoi=[gpu newBufferWithBytes:grille.data() length:grille.size()*sizeof(Sommet)
                                  options:MTLResourceStorageModeShared];
    bitume::verifier(reliefParoi!=nil,"Maillage de relief indisponible");
    NSArray* ressources=@[@"Ball",@"",@"Cylinder",@"Cone",@"Pyramid",@"Brick",@"MagnetBody",@"MagnetTips",@"Bumper",
                           @"PickupLife",@"PickupShield",@"PickupX2",@"PickupGeneric"];
    for(int i=0;i<scene::Nombre;++i){
        if(i==scene::Bloc||i==scene::Capsule||i==scene::Comprime||i==scene::ArbreSerre||i==scene::FougereSerre){
            auto m=i==scene::Bloc?cube():(i==scene::ArbreSerre||i==scene::FougereSerre)?
                serre::maillage<Sommet>(i==scene::FougereSerre):pilule(i==scene::Capsule);
            nb[i]=m.size();formes[i]=[gpu newBufferWithBytes:m.data() length:m.size()*sizeof(Sommet) options:MTLResourceStorageModeShared];
        }else{
            auto url=[[NSBundle mainBundle] URLForResource:ressources[i] withExtension:@"sommets" subdirectory:@"Maillages"];
            auto m=url?[NSData dataWithContentsOfURL:url]:nil;
            bitume::verifier(m.length && m.length%(3*sizeof(Sommet))==0,"Maillage Unreal absent ou incomplet");
            nb[i]=m.length/sizeof(Sommet);formes[i]=[gpu newBufferWithBytes:m.bytes length:m.length options:MTLResourceStorageModeShared];
        }
        bitume::verifier(formes[i]!=nil,"Tampon de maillage indisponible");
    }
    position=CGPointMake(.5,.5);
    audio=son::ouvrir();
    [self appliquerAudio];
    return self;
}
-(void)dealloc{son::fermer();}
-(BOOL)isFlipped{return YES;}
-(BOOL)acceptsFirstResponder{return YES;}
-(void)updateTrackingAreas{
    [super updateTrackingAreas];
    for(NSTrackingArea* t in self.trackingAreas)[self removeTrackingArea:t];
    [self addTrackingArea:[[NSTrackingArea alloc] initWithRect:NSZeroRect options:NSTrackingMouseMoved|NSTrackingInVisibleRect|NSTrackingActiveInKeyWindow owner:self userInfo:nil]];
}
-(void)mettreSouris:(NSEvent*)e{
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
-(void)perdrePremierPlan{
    [self gesteAttract];[self entreesClavierRelachees];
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
-(void)mouseMoved:(NSEvent*)e{
    const auto p=[self convertPoint:e.locationInWindow fromView:nil];
    if(!sourisReperee||std::abs(p.x-derniereSouris.x)>4||std::abs(p.y-derniereSouris.y)>4){
        derniereSouris=p;sourisReperee=true;[self gesteAttract];
    }
    [self mettreSouris:e];
}
-(void)mouseDragged:(NSEvent*)e{if(![self gesteAttract])[self mettreSouris:e];}
-(void)rightMouseDragged:(NSEvent*)e{if(![self gesteAttract])[self mettreSouris:e];}
-(void)otherMouseDown:(NSEvent*)e{[self gesteAttract];}
-(void)scrollWheel:(NSEvent*)e{if(![self gesteAttract])[super scrollWheel:e];}
-(void)entreesClavierRelachees {
    avance=boost=lance=avanceTouche=boostTouche=left=right=haut=bas=NO;
}
-(void)mettreManette {
    using E=ui::Ecran;
    GCController* nouvelle=nil;
    for(GCController* c in GCController.controllers)if(c.extendedGamepad){nouvelle=c;break;}
    if(nouvelle!=manette){manette=nouvelle;manetteActive=NO;lisse={};
        anciennePause=ancienConfirme=NO;ancienneDirection=0;}
    auto pad=manette.extendedGamepad;
    manetteAvance=manetteBoost=NO;brut={};
    if(!pad||!self.window.isKeyWindow)return;
    auto axe=[](float x){const float v=std::abs(x);return v>.05f?std::copysign((v-.05f)/.95f,x):0.f;};
    brut={axe(pad.leftThumbstick.xAxis.value)+axe(pad.rightThumbstick.xAxis.value)+pad.dpad.xAxis.value,
          axe(pad.leftThumbstick.yAxis.value)+axe(pad.rightThumbstick.yAxis.value)+pad.dpad.yAxis.value};
    brut.X=std::clamp(brut.X,-1.,1.);brut.Y=std::clamp(brut.Y,-1.,1.);
    if(FRicocheyGamepadControls::HasDirectionalIntent(brut))manetteActive=YES;
    const bool a=pad.buttonA.isPressed, pause=pad.buttonMenu.isPressed;
    const bool avancePad=a||pad.rightShoulder.isPressed||pad.rightTrigger.value>.5f;
    const bool boostPad=pad.buttonB.isPressed||pad.buttonX.isPressed||pad.leftShoulder.isPressed||pad.leftTrigger.value>.5f;
    const int direction=ui::Etat::directionVol(brut.X,brut.Y);
    if(FRicocheyGamepadControls::HasDirectionalIntent(brut)||avancePad||boostPad||pause){
        if([self gesteAttract]){ancienConfirme=a;anciennePause=pause;ancienneDirection=direction;return;}
    }
    if(etat.ecran==E::Titre){
        if(direction&&direction!=ancienneDirection)etat.orienterVol(direction);
        if(a&&!ancienConfirme)[self agir:etat.confirmerVol()];
    }else if(etat.ecran==E::Jeu){
        if(pause&&!anciennePause)[self agir:{ui::Action::Pause}];
        manetteAvance=avancePad;manetteBoost=boostPad;
    }else if(etat.ecran==E::Pause){
        if((pause&&!anciennePause)||(a&&!ancienConfirme))[self agir:{ui::Action::Reprendre}];
    }
    ancienneDirection=direction;anciennePause=pause;ancienConfirme=a;
}
-(BOOL)pleinEcranInitial{return etat.pleinEcran;}
-(void)pleinEcranReel:(BOOL)plein {etat.pleinEcran=plein;[self enregistrerProfil];}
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
    for(int i=0;i<5;++i)etat.records[i]=profil->progression.BestScore(ERicocheyRunMode(i));
    for(int i=0;i<3;++i)etat.termines[i]=profil->progression.HighestStageCleared(ERicocheyRunMode(i));
}
-(void)enregistrerProfil {
    if(!profil||profil->corrompu())return;
    profil->options={etat.sonActif,etat.musiqueActive,etat.confort,etat.palette,
        etat.grandHUD,self.bounds.size.height>self.bounds.size.width,etat.pleinEcran,etat.difficulte};
    if(!profil->sauver())fprintf(stderr,"Ricochey : sauvegarde non écrite.\n");
}
-(void)enregistrerPointVoyage{
    if(test||etat.demo||!partie.voyageLong()||!profil||!fileVoyage||voyageInvalide)return;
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
            fprintf(stderr,"Ricochey : point de Voyage non écrit.\n");
        });
    });
}
-(void)terminerPartie:(BOOL)victoire{
    if(partie.voyageLong()&&victoire)[self enregistrerPointVoyage];
    if(!profil||!partieProfil)return;
    auto mode=partie.etat().Mode;
    const int score=partie.etat().Score;
    if(victoire)profil->progression.RegisterStageClear(mode,partie.etat().Stage,score);
    etat.nouveauRecord=profil->progression.RegisterRunEnd(mode,score);
    partieProfil=false;
    [self rafraichirProgression];[self enregistrerProfil];
}
-(void)fermerPartie{
    if(fileVoyage)dispatch_sync(fileVoyage,^{});
    if(etat.demo||partie.arcade())return;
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
    if(stage<0) stage=profil?stageReprise(profil->progression,mode):0;
    if(!partie.demarrer(mode,stage,etat.difficulte))return;
    dernierStageProfil=partie.etat().Stage;partieProfil=bool(profil);etat.nouveauRecord=false;effetsVisuels={};
    partie.fenetre(self.bounds.size.width,self.bounds.size.height);
    [self entreesClavierRelachees]; lisse={};etat.ecran=ui::Ecran::Jeu;reste=0;
    son::lancer();
}
-(void)commencerVoyageNeuf:(BOOL)neuf {
    if([self gesteAttract])return;
    bool voyageLong=!test;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    if(test&&(repriseVoyageQA||[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_VOYAGE_LONG"] isEqualToString:@"oui"]||
              [NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_CHOIX_VOL"] isEqualToString:@"voyage"]))voyageLong=true;
#endif
    const bool reprendre=voyageLong&&!neuf&&pointVoyage&&!pointVoyage->terminee();
    if(!(voyageLong?(reprendre?partie.reprendreVoyage(*pointVoyage):partie.demarrerVoyage()):partie.demarrerArcade()))return;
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
    auto al=[NSAlert new];
    al.messageText=l==1?@"Start a new Journey?":l==2?@"¿Empezar un viaje nuevo?":@"Commencer un nouveau Voyage ?";
    al.informativeText=l==1?@"This replaces the current Journey checkpoint.":
        l==2?@"Esto reemplaza el punto de guardado del viaje.":@"Le point de reprise actuel sera remplacé.";
    [al addButtonWithTitle:l==1?@"Keep my Journey":l==2?@"Conservar mi viaje":@"Garder mon Voyage"];
    [al addButtonWithTitle:l==1?@"Start over":l==2?@"Empezar de nuevo":@"Recommencer"];
    __weak Jeu* vue=self;
    [al beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse r){
        if(r==NSAlertSecondButtonReturn)[vue commencerVoyageNeuf:YES];
    }];
}
-(void)agir:(ui::Clic)c{
    using A=ui::Action;using E=ui::Ecran;
    if(c.action==A::Aucune)return;
    if([self gesteAttract])return;
    son::interface(ERicocheyStinger::UiClick);
    bool reglage=false;
    switch(c.action){
        case A::Mode:etat.mode=c.valeur;break;
        case A::Jouer:
            if(c.valeur>=1&&c.valeur<=3)etat.mode=c.valeur-1;
            [self commencer:-1];break;
        case A::Infini:
            if(!etat.infini)break;
            etat.vol=ui::Vol::Infini;etat.mode=int(ERicocheyRunMode::Infinite);[self commencer:-1];break;
        case A::Arcade:etat.vol=ui::Vol::Voyage;[self commencerArcade];break;
        case A::NouveauVoyage:etat.vol=ui::Vol::Voyage;[self confirmerNouveauVoyage];break;
        case A::CarteJouer:etat.mode=int(ERicocheyRunMode::Episode1);[self commencer:c.valeur];break;
        case A::Carte:etat.ecran=E::Carte;break;
        case A::Options:etat.ecran=E::Options;break;
        case A::Aide:etat.ecran=E::Aide;break;
        case A::MiseAJour:if(!test&&(etat.ecran==E::Titre||etat.ecran==E::Options))miseajour::ouvrir(self.window,etat.langue);break;
        case A::Retour:case A::Menu:[self terminerPartie:NO];etat.ecran=E::Titre;[self entreesClavierRelachees];break;
        case A::Pause:etat.ecran=E::Pause;[self entreesClavierRelachees];break;
        case A::Reprendre:etat.ecran=E::Jeu;break;
        case A::Rejouer:
            if(partie.voyageLong()||(partie.arcade()&&etat.ecran==E::Victoire))[self commencerArcade];
            else if(etat.ecran==E::Victoire)[self commencer:0];
            else{partie.rejouer();effetsVisuels={};[self entreesClavierRelachees];reste=0;
                 dernierStageProfil=partie.etat().Stage;partieProfil=bool(profil)&&!partie.arcade();
                 etat.nouveauRecord=false;etat.ecran=E::Jeu;son::lancer();}
            break;
        case A::Difficulte:etat.difficulte=c.valeur;reglage=true;break;
        case A::Effets:etat.effets=c.valeur;reglage=true;break;
        case A::Musique:etat.musique=c.valeur;reglage=true;break;
        case A::SonActif:etat.sonActif=c.valeur!=0;reglage=true;break;
        case A::MusiqueActive:etat.musiqueActive=c.valeur!=0;reglage=true;break;
        case A::Sensibilite:etat.sensibilite=c.valeur;reglage=true;break;
        case A::Confort:etat.confort=!etat.confort;reglage=true;break;
        case A::Palette:etat.palette=!etat.palette;reglage=true;break;
        case A::GrandHUD:etat.grandHUD=!etat.grandHUD;reglage=true;break;
        case A::Langue:etat.langue=c.valeur;reglage=true;break;
        case A::PleinEcran:etat.pleinEcran=!etat.pleinEcran;[self.window toggleFullScreen:nil];reglage=true;break;
        case A::Orientation:{
            auto s=self.bounds.size;[self.window setContentSize:NSMakeSize(s.height,s.width)];reglage=true;break;
        }
        default:break;
    }
    [self appliquerAudio];
    if(reglage)[self enregistrerProfil];
}
-(void)mouseDown:(NSEvent*)e{
    if([self gesteAttract])return;
    [self mettreSouris:e];
    const auto p=[self convertPoint:e.locationInWindow fromView:nil];
    auto c=menu.clic(p.x,p.y);
    if(c.action!=ui::Action::Aucune){[self agir:c];return;}
    if(etat.ecran==ui::Ecran::Jeu)avance=lance=YES;
}
-(void)mouseUp:(NSEvent*)e{avance=NO;}
-(void)rightMouseDown:(NSEvent*)e{if(![self gesteAttract])boost=YES;}
-(void)rightMouseUp:(NSEvent*)e{boost=NO;}
-(void)keyDown:(NSEvent*)e{
    if(e.keyCode==toucheDemo&&e.isARepeat)return;
    if([self gesteAttract]){
        toucheDemo=e.keyCode;
        if(!e.isARepeat&&[e.charactersIgnoringModifiers.lowercaseString isEqualToString:@"u"])
            [self agir:{ui::Action::MiseAJour}];
        return;
    }
    using E=ui::Ecran;
    switch(e.keyCode){
        case 53:
            if(etat.ecran==E::Jeu) [self agir:{ui::Action::Pause}];
            else if(etat.ecran==E::Pause) [self agir:{ui::Action::Reprendre}];
            else etat.ecran=E::Titre;
            break;
        case 36:if(etat.ecran==E::Titre&&!e.isARepeat) [self agir:etat.confirmerVol()];break;
        case 49:if(etat.ecran==E::Jeu){avanceTouche=YES;if(!e.isARepeat)lance=YES;}break;
        case 123:if(etat.ecran==E::Titre)etat.orienterVol(-1);else{left=YES;manetteActive=NO;}break;
        case 124:if(etat.ecran==E::Titre)etat.orienterVol(1);else{right=YES;manetteActive=NO;}break;
        case 125:if(etat.ecran==E::Titre)etat.orienterVol(1);else{bas=YES;manetteActive=NO;}break;
        case 126:if(etat.ecran==E::Titre)etat.orienterVol(-1);else{haut=YES;manetteActive=NO;}break;
        default: {
            auto k=e.charactersIgnoringModifiers.lowercaseString;
            if([k isEqualToString:@"q"]&&etat.ecran==E::Jeu){avanceTouche=YES;if(!e.isARepeat)lance=YES;}
            else if([k isEqualToString:@"s"]&&etat.ecran==E::Jeu)boostTouche=YES;
            else if([k isEqualToString:@"d"]&&!e.isARepeat)[self agir:{ui::Action::Orientation}];
            else if([k isEqualToString:@"u"]&&!e.isARepeat)[self agir:{ui::Action::MiseAJour}];
            else [super keyDown:e];break;
        }
    }
}
-(void)keyUp:(NSEvent*)e{
    if(e.keyCode==toucheDemo){toucheDemo=USHRT_MAX;return;}
    auto k=e.charactersIgnoringModifiers.lowercaseString;
    if(e.keyCode==49||[k isEqualToString:@"q"])avanceTouche=NO;
    else if([k isEqualToString:@"s"])boostTouche=NO;
    else if(e.keyCode==123)left=NO;
    else if(e.keyCode==124)right=NO;
    else if(e.keyCode==125)bas=NO;
    else if(e.keyCode==126)haut=NO;
    else [super keyUp:e];
}
-(void)mtkView:(MTKView*)v drawableSizeWillChange:(CGSize)s{partie.fenetre(v.bounds.size.width,v.bounds.size.height);}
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
    [blit generateMipmapsForTexture:orme];[blit endEncoding];[mip commit];
    [cartes addObject:orme];
    surfaces[nom]=cartes;
    return cartes;
}
-(void)drawInMTKView:(MTKView*)v{
    using E=ui::Ecran;
    @autoreleasepool {
        if(finMesurePlanifiee)return;
        if(erreurGPU->load())throw std::runtime_error("La file de rendu Metal a échoué.");
        auto drawable=self.currentDrawable;
        auto pass=self.currentRenderPassDescriptor;
        if(!pass||!drawable)return;
        auto a=self.bounds.size;
        if(a.width<1||a.height<1)return;
        if(dispatch_semaphore_wait(fileImages,DISPATCH_TIME_NOW)!=0){
            if(mesureQA)++mesureJeu->filePleine;
            return;
        }
        auto t=CACurrentMediaTime();
        const double dt=ancien?std::min(t-ancien,.1):0;ancien=t;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
        if(repriseVoyageQA&&images==6){
            [self agir:{ui::Action::Arcade}];
            const auto v=partie.etat();
            const bool ok=partie.voyageLong()&&v.Stage==105&&v.Score==43210&&v.Lives==3&&v.Tick==8712&&
                v.bShield&&partie.polariteVoyage()==1;
            printf("REPRISE VOYAGE NATIVE : section=%d score=%d vies=%d polarité=%d bouclier=%d ; correct=%d.\n",
                   v.Stage+1,v.Score,v.Lives,partie.polariteVoyage(),int(v.bShield),int(ok));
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
        if(poseUnreal&&images==1){
            if(poseSerre){
                bitume::verifier(poseserre::ouvrir(partie),"Pose Serre indisponible");
                partieProfil=NO;etat.ecran=E::Jeu;etat.demo=NO;
            }else{
            [self commencer:niveauUnreal-1];
            NSString* pose=NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_POSE"];
            if([pose isEqualToString:@"chrome"])
                partie.poseQA(1250,100,8888,42);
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
        }
        const bool gele=poseUnreal;
        const bool verifierDemo=demoTest, verifierEffets=effetsTest, verifierFissure=fissureTest, verifierRaccord=raccordTest;
        if(verifierFissure&&images==12)[self commencer:2];
        if(verifierFissure&&images==16)partie.poseQA(0,700,0,.001f);
#else
        const bool gele=false,verifierDemo=false,verifierEffets=false,verifierFissure=false,verifierRaccord=false;
#endif
#if defined(RICOCHEY_QA) && RICOCHEY_QA
        NSString* choixTitreQA=test?NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_CHOIX_VOL"]:nil;
        if(images==1&&[choixTitreQA isEqualToString:@"infini"])
            etat.orienterVol(ui::Etat::directionVol(.90,0));
#else
        constexpr bool choixTitreQA=false;
#endif
        if(test&&!gele&&!verifierDemo&&!verifierFissure&&images==12){
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            if(choixTitreQA){
                const bool infini=[choixTitreQA isEqualToString:@"infini"];
                [self agir:etat.confirmerVol()];
                const bool bon=etat.ecran==E::Jeu&&(infini?
                    partie.etat().Mode==ERicocheyRunMode::Infinite:
                    partie.arcade()&&partie.nbStages()==160);
                printf("DÉPART TITRE : %s ; %d sections ; correct=%d.\n",infini?"Infini":"Voyage",partie.nbStages(),int(bon));
                if(!bon)exit(8);
            }else if(!traceArcade.empty()||[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_VOYAGE_LONG"] isEqualToString:@"oui"])
                [self agir:{ui::Action::Arcade}];
            else
#endif
            [self commencer:int(departQA)];
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            if(verifierRaccord)partie.poseQA(partie.stage().Span-150,1000,0,139);
#endif
        }
        if(!test){if(!self.window.isKeyWindow)[self entreesClavierRelachees];[self mettreManette];}
        // Plus de lancement implicite d’un ancien épisode au titre public.
        const int demoStage=attract.prochain(t,etat.ecran==E::Titre,verifierDemo);
        if(demoStage>=0)[self demarrerAttract:demoStage];
#if defined(RICOCHEY_QA) && RICOCHEY_QA
        if(stressArcade&&etat.ecran==E::Jeu&&images>=24&&images%90==24){
            using B=ERicocheyPowerUpKind;
            constexpr B choix[]{B::X2,B::Multi,B::Shield,B::Fast};
            effetsVisuels.bonus(choix[(images/90)%4]);
        }
#endif
        if(etat.ecran==E::Jeu&&!gele){
            reste+=test?1./60.:dt;
            while(reste>=1./120.&&etat.ecran==E::Jeu){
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
                if(etat.demo||test){
                    in=partie.pilote();
                    if(etat.demo&&partie.etat().bBallStuck){
                        // Entrée normale de relance ; la démo ne garde pas
                        // l'exemption de collision de la balle collée en avançant.
                        in.bBoost=in.bAdvance=false;in.bLaunch=true;
                    }
                }
                else {
                    using Pad=FRicocheyGamepadControls;
                    const float sensibilite=FRicocheyUserSettings::Sensitivity;
                    if(manetteActive){
                        lisse=Pad::SmoothStick(lisse,Pad::ShapeStick(brut),1.f/120);
                        in.PaddleX=lisse.X*Pad::MovementGain*sensibilite;
                        in.PaddleY=lisse.Y*Pad::MovementGain*sensibilite;
                    }else if(left||right||haut||bas){
                        in.PaddleX=(int(right)-int(left))*sensibilite;
                        in.PaddleY=(int(haut)-int(bas))*sensibilite;
                    }else Partie::souris(in,position.x,position.y,1,1);
                    in.bAdvance=avance||avanceTouche||manetteAvance;
                    in.bBoost=boost||boostTouche||manetteBoost;
                    in.bLaunch=lance;lance=NO;
                }
#if defined(RICOCHEY_QA) && RICOCHEY_QA
                if(stressArcade)in.bAdvance=in.bBoost=true;
                if(!traceArcade.empty()){
                    if(size_t(partie.etat().Tick)>=traceArcade.size()){fprintf(stderr,"Trace arcade terminée sans victoire\n");exit(13);}
                    in=traceArcade[partie.etat().Tick];
                }
#endif
                etat.avance=in.bAdvance;etat.boost=in.bBoost;
                const int ancienArcade=partie.ciblesArcade(), ancienneSalle=partie.etat().Stage;
                partie.pas(in);
                etat.boost=in.bBoost&&partie.boost()>.02f&&partie.chocCoque()<=.08f&&!partie.etat().bBallStuck;
                menu.pas(partie);son::pas(partie,etat.boost,!etat.demo);
                if(partie.arcade()){
                    if(partie.ciblesArcade()!=ancienArcade)effetsVisuels.bonus(ERicocheyPowerUpKind::X2);
                    else if(partie.chapitreVoyage(partie.etat().Stage)!=partie.chapitreVoyage(ancienneSalle))effetsVisuels.bonus(ERicocheyPowerUpKind::Shield);
                }
                const auto teinte=scene::Scene::paletteNeon(partie.stage().Theme,etat.palette);
                effetsVisuels.pas(partie,{teinte.x,teinte.y,teinte.z,teinte.w},etat.confort);
                maxEtincelles=std::max(maxEtincelles,effetsVisuels.nombre());
                for(auto& ev:partie.evenements()) {
                    if(ev.Type==ERicocheySimEvent::GateHit||ev.Type==ERicocheySimEvent::ObstacleHit||ev.Type==ERicocheySimEvent::BumperHit)++impacts;
                }
                reste-=1./120.;
                if(partie.voyageLong()&&!partie.victoire()&&partie.etat().Stage!=ancienneSalle)[self enregistrerPointVoyage];
                if(partieProfil&&dernierStageProfil>=0&&partie.etat().Stage!=dernierStageProfil){
                    profil->progression.RegisterStageClear(partie.etat().Mode,dernierStageProfil,partie.etat().Score);
                    dernierStageProfil=partie.etat().Stage;
                    [self rafraichirProgression];[self enregistrerProfil];
                }
                if(etat.demo){
                    if(attract.aRendre(t,partie.perdu()||partie.victoire()))[self gesteAttract];
                }else if(partie.victoire()){[self terminerPartie:YES];etat.ecran=E::Victoire;}
                else if(partie.perdu()){[self terminerPartie:NO];etat.ecran=E::Fin;}
            }
        }
        if(etat.ecran==E::Victoire||etat.ecran==E::Fin){
            effetsVisuels.avancer(float(dt),etat.confort);
            menu.tempsEffets(float(dt));
        }
        if(etat.demo&&attract.aRendre(t,false))[self gesteAttract];
        son::ambiance(etat.ecran==E::Jeu&&!etat.demo,etat.boost,partie.etat().Lives,partie.arcade()?partie.ciblesArcade():-1);
        son::filtreBonus(etat.ecran==E::Jeu&&!etat.demo?effetsVisuels.deformationSon(etat.confort):0.f);
        if(etat.ecran!=E::Pause){
            const bool voyage=partie.arcade()&&(etat.ecran==E::Jeu||etat.ecran==E::Victoire);
            son::voyage(voyage,partie.ciblesArcade(),partie.chapitreVoyage(partie.etat().Stage),etat.ecran==E::Victoire,partie.boost()>.38f,partie.etat().PierceTime>0,partie.polariteVoyage());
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
        const bool enJeu=etat.ecran>=E::Jeu;
        const float rect[4]={0,0,1,1};
        if(enJeu){
            const auto w=drawable.texture.width,h=drawable.texture.height;
            if(!sceneHDR||sceneHDR.width!=w||sceneHDR.height!=h){
                auto d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float width:w height:h mipmapped:NO];
                d.storageMode=MTLStorageModePrivate;d.usage=MTLTextureUsageRenderTarget|MTLTextureUsageShaderRead;
                sceneHDR=[self.device newTextureWithDescriptor:d];
                d.width=std::max<NSUInteger>(1,w/4);d.height=std::max<NSUInteger>(1,h/4);
                d.usage=MTLTextureUsageShaderWrite|MTLTextureUsageShaderRead;
                haloHDR=[self.device newTextureWithDescriptor:d];
                bitume::verifier(sceneHDR&&haloHDR,"Surfaces HDR indisponibles");
                if(echantillons>1){
                    auto multi=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float width:w height:h mipmapped:NO];
                    multi.textureType=MTLTextureType2DMultisample;multi.sampleCount=echantillons;
                    multi.storageMode=MTLStorageModePrivate;multi.usage=MTLTextureUsageRenderTarget;
                    sceneMulti=[self.device newTextureWithDescriptor:multi];
                    multi.pixelFormat=MTLPixelFormatDepth32Float;
                    sceneMultiZ=[self.device newTextureWithDescriptor:multi];
                    bitume::verifier(sceneMulti&&sceneMultiZ,"Anticrénelage HDR indisponible");
                }
            }
            bool fondu=true,atmosphere=true,repere=true,spectacle=true;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            fondu=!test||![NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_FONDU"] isEqualToString:@"non"];
            atmosphere=!test||![NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_PROFONDEUR"] isEqualToString:@"non"];
            repere=!test||![NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_TEMPO"] isEqualToString:@"non"];
            spectacle=!test||![NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_SPECTACLE"] isEqualToString:@"non"];
#endif
            sceneJeu.construire(partie,a.width,a.height,etat.palette,etat.confort,&effetsVisuels,fondu,atmosphere,repere,spectacle);
            const auto sonVisible=son::phaseMusicale();
            const bool vibre=sonVisible.audible&&etat.musiqueActive&&etat.musique>0&&
                       etat.ecran==E::Jeu&&!etat.demo&&!etat.confort;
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
            sceneJeu.reflet.rythme={dernierTempsMusical,derniereMesureMusicale,intensiteTempo,0};
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            if(test&&!ondeImpactVerifieeQA&&sceneJeu.reflet.onde.w>.16f&&
               [NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_ONDE_IMPACT"] isEqualToString:@"oui"]){
                const auto o=sceneJeu.reflet.onde;
                printf("ONDE IMPACT NATIVE : source monde (%.2f,%.2f,%.2f), progression %.3f.\n",o.x,o.y,o.z,o.w-.001f);
                ondeImpactVerifieeQA=true;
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
            if(dernierStageGPU!=partie.etat().Stage){portesGPU.clear();dernierStageGPU=partie.etat().Stage;}
            const auto lumiere=effetsVisuels.lumiere(etat.confort);
            auto cartes0=[self charger:[NSString stringWithUTF8String:sceneJeu.textures[0].c_str()]];
            auto cartes1=[self charger:[NSString stringWithUTF8String:sceneJeu.textures[1].c_str()]];
            const bool reflets=!sansRefletQA;
            const float solY=sceneJeu.vue.monde.y-3.5f;
            const auto rw=std::max<NSUInteger>(1,w/2),rh=std::max<NSUInteger>(1,h/2);
            if(reflets&&(!refletHDR||refletHDR.width!=rw||refletHDR.height!=rh)){
                auto d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float width:rw height:rh mipmapped:YES];
                d.storageMode=MTLStorageModePrivate;d.usage=MTLTextureUsageRenderTarget|MTLTextureUsageShaderRead;
                refletHDR=[self.device newTextureWithDescriptor:d];
                d.pixelFormat=MTLPixelFormatDepth32Float;d.mipmapLevelCount=1;d.usage=MTLTextureUsageRenderTarget;
                refletZ=[self.device newTextureWithDescriptor:d];
                bitume::verifier(refletHDR&&refletZ,"Surfaces de reflet indisponibles");
            }
            bool reliefActif=true;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            reliefActif=!test||![NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_RELIEF_3D"] isEqualToString:@"non"];
#endif
            auto rendre=[&](MTLRenderPassDescriptor* p,bool miroir){
                auto enc=[cmd renderCommandEncoderWithDescriptor:p];
                if(miroir&&rh>=8){
                    const auto limite=rh/2-3;
                    [enc setScissorRect:MTLScissorRect{0,limite,rw,rh-limite}];
                }
                const float plan[4]={miroir?1.f:0.f,solY,reflets&&!miroir?float(w):0.f,reflets&&!miroir?float(h):0.f};
                [enc setVertexBytes:&sceneJeu.vue length:sizeof sceneJeu.vue atIndex:2];
                [enc setVertexBytes:plan length:sizeof plan atIndex:3];
                const scene::V fronts[]={sceneJeu.reflet.onde,sceneJeu.reflet.ondeBis};
                [enc setVertexBytes:fronts length:sizeof fronts atIndex:4];
                [enc setVertexBytes:&sceneJeu.reflet.rythme length:sizeof sceneJeu.reflet.rythme atIndex:5];
                [enc setFragmentBytes:&sceneJeu.vue length:sizeof sceneJeu.vue atIndex:2];
                [enc setFragmentBytes:&sceneJeu.reflet length:sizeof sceneJeu.reflet atIndex:3];
                [enc setFragmentBytes:&lumiere length:sizeof lumiere atIndex:4];
                [enc setFragmentBytes:plan length:sizeof plan atIndex:5];
                [enc setFragmentBytes:&sceneJeu.contactsSol length:sizeof sceneJeu.contactsSol atIndex:6];
                [enc setFragmentTexture:cartes0[0] atIndex:3];[enc setFragmentTexture:cartes1[0] atIndex:4];
                [enc setFragmentTexture:lumiereHDR atIndex:5];
                [enc setFragmentTexture:reflets&&!miroir?refletHDR:lumiereHDR atIndex:6];
            auto dessiner=[&](const scene::Dessin& o){
                auto cartes=o.secteur?cartes1:cartes0;
                [enc setFragmentTexture:cartes[0] atIndex:0];[enc setFragmentTexture:cartes[1] atIndex:1];[enc setFragmentTexture:cartes[2] atIndex:2];
                const int f=o.forme;
                id<MTLBuffer> sommets=formes[f];
                NSUInteger compte=nb[f];
                if(o.porte>=0){
                    const auto& p=sceneJeu.portes[o.porte];
                    auto& g=portesGPU[p.cle];
                    if(!g.meme(p)){
                        const auto mesh=portes::maillage(p.largeur,p.hauteur,p.epaisseur,p.trous);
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
                if(reliefActif&&f==scene::Bloc&&int(o.pose.centre.w)==scene::Paroi){
                    int face=0;
                    reliefparoi::Intervalle zone{};
                    for(const auto onde:fronts){
                        const int f=reliefparoi::face(o.pose.centre,o.pose.taille,sceneJeu.vue.monde,onde);
                        if(!f)continue;
                        const auto z=reliefparoi::patch(o.pose.centre.z,o.pose.taille.z,onde.z,onde.w);
                        if(face){zone.debut=std::min(zone.debut,z.debut);zone.fin=std::max(zone.fin,z.fin);}
                        else{zone=z;face=f;}
                    }
                    if(face&&zone.fin-zone.debut>.01f){
                        auto tranche=[&](float a,float b,bool courbe){
                            if(b-a<=.01f)return;
                            auto pose=o.pose;
                            pose.centre.z=(a+b)*.5f;pose.taille.z=b-a;
                            pose.ouvertures[1].rotation.w=courbe?float(face):0.f;
                            emitter(pose,courbe?reliefParoi:sommets,courbe?nbReliefParoi:compte);
                        };
                        const float demi=o.pose.taille.z*.5f;
                        tranche(o.pose.centre.z-demi,zone.debut,false);
                        tranche(zone.debut,zone.fin,true);
                        tranche(zone.fin,o.pose.centre.z+demi,false);
                        return;
                    }
                }
                emitter(o.pose,sommets,compte);
            };
            [enc setRenderPipelineState:miroir?renduReflet:rendu];[enc setDepthStencilState:profondeur];
            for(const auto& o:sceneJeu.objets){
                const int mat=int(o.pose.centre.w);
                if(mat==scene::Verre||mat==scene::Fissure||o.pose.teinte.w<1.f)continue;
                if(miroir&&(mat==scene::Sol||mat==scene::Cadre))continue;
                dessiner(o);
            }
            // Enregistrer uniquement la face visible de chaque obstacle
            // dans la profondeur, puis colorier exactement ces échantillons.
            // Le fond et les obstacles plus éloignés sont déjà dessinés.
            for(const auto* o:fondus){
                [enc setRenderPipelineState:miroir?masqueReflet:masqueObstacle];
                [enc setDepthStencilState:profondeur];dessiner(*o);
                [enc setRenderPipelineState:miroir?refletTransparent:transparent];
                [enc setDepthStencilState:profondeurEgale];dessiner(*o);
            }
            if(!miroir){
                [enc setRenderPipelineState:transparent];[enc setDepthStencilState:verre];
                for(const auto& o:sceneJeu.objets)
                    if(int(o.pose.centre.w)==scene::Verre||int(o.pose.centre.w)==scene::Fissure)dessiner(o);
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
            rendre(jeuPass,false);
            auto c=[cmd computeCommandEncoder];
            [c setComputePipelineState:halo];
            [c setTexture:sceneHDR atIndex:0];[c setTexture:haloHDR atIndex:1];
            [c dispatchThreads:MTLSizeMake(haloHDR.width,haloHDR.height,1)
                threadsPerThreadgroup:MTLSizeMake(8,8,1)];
            [c endEncoding];
        }
        auto enc=[cmd renderCommandEncoderWithDescriptor:pass];
        if(enJeu){
            const auto& theme=partie.stage().Theme.Light;
            const float expo=partie.arcade()?-.20f:partie.etat().Stage==0||theme=="bright"?.34f:theme=="dark"?-.05f:.10f;
            const auto onde=sceneJeu.reflet.arcade;
            scene::V bille{.5f,.5f,0,0};
            for(const auto& o:sceneJeu.objets)if(int(o.pose.centre.w)==scene::Chrome){
                const auto& v=sceneJeu.vue;
                const float z=std::max(2.f,o.pose.centre.z-v.oeil.z);
                const float focale=v.projection.z/(v.monde.y*z);
                bille={.5f+.5f*(o.pose.centre.x-v.oeil.x)*focale*v.projection.y/v.projection.x,
                       .5f+.5f*(o.pose.centre.y-v.oeil.y)*focale,0,0};
                break;
            }
            float ecran=1.f;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            if(test&&[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_ECRAN"] isEqualToString:@"non"])ecran=0.f;
#endif
            const scene::V reglage[4]={
                {expo+.55f*effetsVisuels.victoire*effetsVisuels.victoire,
                 (etat.confort?.04f:.06f)+.20f*(etat.confort?.4f:1.f)*effetsVisuels.danger,0,0},
                {onde.x*ecran*(1.f-.12f*intensiteTempo+.12f*intensiteTempo*(.5f+.5f*std::cos(2.f*PI*dernierTempsMusical))),
                 onde.y*ecran,partie.temps(),onde.w},bille,sceneJeu.reflet.optique};
            [enc setDepthStencilState:sansProfondeur];[enc setRenderPipelineState:etalonnage];
            [enc setVertexBytes:rect length:sizeof rect atIndex:0];
            [enc setFragmentBytes:reglage length:sizeof reglage atIndex:1];
            [enc setFragmentTexture:sceneHDR atIndex:0];[enc setFragmentTexture:haloHDR atIndex:1];
            [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6];
        }
        if(!sansTableauQA){
        const int w=int(std::max(1.,std::round(a.width))), h=int(std::max(1.,std::round(a.height)));
        auto image=toile.ouvrir(self.device,w,h,1);
        menu.dessiner(toile.ctx,a.width,a.height,etat,partie);
        [image replaceRegion:MTLRegionMake2D(0,0,w,h) mipmapLevel:0 withBytes:CGBitmapContextGetData(toile.ctx) bytesPerRow:w*4];
        [enc setRenderPipelineState:tableau];[enc setDepthStencilState:sansProfondeur];
        [enc setVertexBytes:rect length:sizeof rect atIndex:0];
        [enc setFragmentTexture:image atIndex:0];
        [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6];
        }
        [enc endEncoding];
        NSString* dossier=NSProcessInfo.processInfo.environment[@"RICOCHEY_CAPTURES"];
        id<MTLBuffer> pixels=nil;
        const auto tex=drawable.texture;
        const NSUInteger stride=(tex.width*4+255)&~NSUInteger(255);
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
        if(verifierEffets&&effetsVisuels.generation&&!imageImpact){imageImpact=images+1;imageFx=true;}
#endif
        const bool imageFissure=verifierFissure&&!effetsVisuels.fissures.empty();
        if(test&&dossier&&(imageArcade||imageRaccord||imageFissure||imageFx||imageDemo||(gele?images==8:(images==3||images==(verifierRaccord?12u:170u)||clipImage)))){
            pixels=[self.device newBufferWithLength:stride*tex.height options:MTLResourceStorageModeShared];
            auto b=[cmd blitCommandEncoder];
            [b copyFromTexture:tex sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0,0,0)
                sourceSize:MTLSizeMake(tex.width,tex.height,1) toBuffer:pixels destinationOffset:0
                destinationBytesPerRow:stride destinationBytesPerImage:stride*tex.height];
            [b endEncoding];
        }
        const bool compter=mesureQA&&images>=30&&etat.ecran==E::Jeu;
        if(compter){
            auto m=mesureJeu;
            [drawable addPresentedHandler:^(id<MTLDrawable> presentation){
                const double t=presentation.presentedTime;
                const std::lock_guard garde(m->verrou);
                if(t>0)m->image.push_back(t);else ++m->absentes;
            }];
        }
        const auto controle=erreurGPU;
        const auto m=compter?mesureJeu:nullptr;
        const auto libre=fileImages;
        [cmd addCompletedHandler:^(id<MTLCommandBuffer> fini){
            if(m&&fini.GPUEndTime>fini.GPUStartTime){
                const std::lock_guard garde(m->verrou);
                m->gpu.push_back(1000*(fini.GPUEndTime-fini.GPUStartTime));
            }
            if(fini.status==MTLCommandBufferStatusError){
                fprintf(stderr,"Metal : %s\n",fini.error.localizedDescription.UTF8String);
                controle->store(true);
            }
            dispatch_semaphore_signal(libre);
        }];
        [cmd presentDrawable:drawable];[cmd commit];
        // Seule une lecture CPU de la texture de capture est bloquante.
        if(pixels||attenteGPU)[cmd waitUntilCompleted];
        if(pixels){
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            if(poseSerre)poseserre::rapport(partie,sceneJeu);
#endif
            auto fichier=photoVoyage?:imageArcade?(arcadeGagne?@"Arcade-Victoire.png":imageResonance?@"Arcade-Résonance.png":imageEssaim?@"Arcade-Essaim.png":imageCapsule?@"Arcade-Capsule.png":images==20?@"Arcade-Entree.png":@"Arcade-Rangée.png"):imageRaccord==1?@"Raccord-Avant.png":imageRaccord==2?@"Raccord-Apres.png":imageFissure?@"Fissure.png":imageFx?@"Impact.png":imageDemo?@"Demo.png":gele?(poseSerre?@"Pose-Serre-Metal.png":@"Pose-Unreal.png"):clipImage?[NSString stringWithFormat:@"Avance-%04u.png",images]:(images==3?@"Menu.png":@"Tunnel.png");
            if(png(pixels,tex.width,tex.height,stride,[dossier stringByAppendingPathComponent:fichier])&&!clipImage)++captures;
        }
        ++images;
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
                auto m=mesureJeu;const unsigned prevues=images-31;
                dispatch_after(dispatch_time(DISPATCH_TIME_NOW,300*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
                    printf("Parcours complet : %u images attendues en mesure.\n",prevues);
                    m->lire();fflush(stdout);exit(ok?0:14);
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
        if(gele&&images>=9){
            printf("Pose QA ; stage %d ; distance=%.2f ; bille=%.2f ; zoom=%.4f ; %zu x %zu\n",
                partie.etat().Stage+1,partie.etat().Travel,partie.etat().BallDepth,partie.focale(),tex.width,tex.height);
            exit(captures==1?0:4);
        }
        bool attendreArcade=false;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
        attendreArcade=!traceArcade.empty();
#endif
        if(test&&!verifierDemo&&!attendreArcade&&images>=limiteQA){
            if(verifierFissure){fprintf(stderr,"Fissure QA non détectée.\n");exit(5);}
            fprintf(stdout,"GPU=%s menu=12 images=%u objets=%u pas=%llu impacts=%u audio=%s captures=%u lumières=%u max_étincelles=%u\n",self.device.name.UTF8String,images,poses,(unsigned long long)partie.etat().Tick,impacts,audio?"sortie ouverte":"indisponible",captures,effetsVisuels.generation,maxEtincelles);
            bool ok=poses&&partie.etat().Tick>100&&(choixTitreQA|| (verifierRaccord?partie.etat().Stage==int(departQA)+1:impacts>0))&&(!dossier||captures==(verifierRaccord?4u:verifierEffets?3u:2u));
            if(verifierEffets)ok=ok&&effetsVisuels.generation>0&&(etat.confort?maxEtincelles==0:maxEtincelles>0);
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            if([NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_PHASE_REELLE"] isEqualToString:@"oui"]){
                printf("Tempo vers le décor : %u phases audio distinctes ; %u nouveaux temps ; intensité %.2f.\n",
                       phasesAudioQA,passagesTempsQA,intensiteTempo);
                ok=ok&&(etat.confort?(phasesAudioQA==0&&intensiteTempo==0.f):(phasesAudioQA>30&&passagesTempsQA>=2));
            }
            if([NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_ONDE_IMPACT"] isEqualToString:@"oui"])
                ok=ok&&(etat.confort?!ondeImpactVerifieeQA:ondeImpactVerifieeQA);
            if(stressArcade)printf("Stress arcade : %u déclenchements, distance %.3f, score %d, vies %d.\n",
                effetsVisuels.bonusVisuels,partie.etat().Travel,partie.etat().Score,partie.etat().Lives);
#endif
            if(mesureQA){
                finMesurePlanifiee=true;self.paused=YES;
                auto m=mesureJeu;
                const auto w=drawable.texture.width,h=drawable.texture.height;
                const auto aa=echantillons;
                const unsigned total=limiteQA-30;
                dispatch_after(dispatch_time(DISPATCH_TIME_NOW,300*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
                    printf("Mode %zu × %zu, MSAA %zu× ; %u images prévues en mesure.\n",w,h,aa,total);
                    m->lire();fflush(stdout);exit(ok?0:3);
                });
                return;
            }
            fflush(stdout);exit(ok?0:3);
        }
    }
}
@end

@interface RicocheyApp : NSObject<NSApplicationDelegate,NSWindowDelegate>
@property (nonatomic,weak) Jeu* jeu;
@end
@implementation RicocheyApp
-(BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication*)app{return YES;}
-(void)applicationWillTerminate:(NSNotification*)notification{[self.jeu fermerPartie];}
-(void)windowDidEnterFullScreen:(NSNotification*)notification{[self.jeu pleinEcranReel:YES];}
-(void)windowDidExitFullScreen:(NSNotification*)notification{[self.jeu pleinEcranReel:NO];}
-(void)windowDidResignKey:(NSNotification*)notification{[self.jeu perdrePremierPlan];}
@end

int main(int argc,char** argv){
    @autoreleasepool {
        try {
            const bool essai=argc>1&&strcmp(argv[1],"--essai")==0;
            auto app=[NSApplication sharedApplication];
            auto delegue=[RicocheyApp new];app.delegate=delegue;
            [app setActivationPolicy:essai?NSApplicationActivationPolicyAccessory:NSApplicationActivationPolicyRegular];
            auto gpu=MTLCreateSystemDefaultDevice();
            bitume::verifier(gpu,"Metal n’a pas trouvé de GPU");
            auto vue=[[Jeu alloc] initAvecGPU:gpu test:essai];delegue.jeu=vue;
            auto win=[[NSWindow alloc] initWithContentRect:vue.frame styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskResizable|NSWindowStyleMaskMiniaturizable backing:NSBackingStoreBuffered defer:NO];
            auto barre=[NSMenu new];auto application=[NSMenuItem new];[barre addItem:application];
            auto commandes=[NSMenu new];[commandes addItemWithTitle:@"Quitter Ricochey" action:@selector(terminate:) keyEquivalent:@"q"];application.submenu=commandes;app.mainMenu=barre;
            win.delegate=delegue;win.releasedWhenClosed=NO;win.title=@"Ricochey · FERRO";
            win.contentMinSize=NSMakeSize(400,330);win.contentView=vue;[win center];
            [win makeKeyAndOrderFront:nil];[win makeFirstResponder:vue];
            if(!essai){
                [app activate];
                if([vue pleinEcranInitial])[win toggleFullScreen:nil];
            }
            [app run];
            app.delegate=nil;
            return 0;
        }catch(const std::exception& e){fprintf(stderr,"Ricochey: %s\n",e.what());return 2;}
    }
}
