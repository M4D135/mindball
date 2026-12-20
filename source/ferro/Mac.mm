#import <Cocoa/Cocoa.h>
#import <MetalKit/MetalKit.h>
#import <GameController/GameController.h>
#import <ImageIO/ImageIO.h>
#include "Menu.hpp"
#include "VerreUI.hpp"
#if !defined(RICOCHEY_STORE_PREFLIGHT)
#include "MiseAJour.hpp"
#endif
#include "ReliefParoi.hpp"
#include "TranseConte.hpp"
#include "OeilSas.hpp"
#include "RamureSas.hpp"
#include "PrismeFractal.hpp"
#include "Scene.hpp"
#include "CockpitMetal.hpp"
#include "NavetteR01.hpp"
#include "RealisationDemo.hpp"
#include "FormatFenetre.hpp"
#include "OptiqueBilles.hpp"
#include "OptiquePassage.hpp"
#include "VitrailVortex.hpp"
#include "IllusionSol.hpp"
#include "Son.hpp"
#include "HorlogeMusique.hpp"
#include "Portes.hpp"
#if defined(RICOCHEY_QA) && RICOCHEY_QA
#include "VolumeCouloir.hpp"
#include "tests/DefiVolumeRecette.hpp"
#include "tests/RaccordQA.hpp"
#ifdef RICOCHEY_VIRAGES_LOCAL
#include "ViragesLocal.hpp"
#endif
#endif
#include "Profil.hpp"
#include "VoyageLootUI.hpp"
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
static id<MTLRenderPipelineState> programme(id<MTLDevice> gpu,id<MTLLibrary> lib,NSString* vs,NSString* fs,bool melange,MTLPixelFormat format=MTLPixelFormatBGRA8Unorm_sRGB,NSUInteger echantillons=1,bool couleur=true,int matiere=-1){
    auto d=[MTLRenderPipelineDescriptor new];
    d.vertexFunction=[lib newFunctionWithName:vs];
    if(![fs isEqualToString:@"surface"])d.fragmentFunction=[lib newFunctionWithName:fs];
    else{
        auto valeurs=[MTLFunctionConstantValues new];
        [valeurs setConstantValue:&matiere type:MTLDataTypeInt atIndex:0];
        NSError* err=nil;
        d.fragmentFunction=[lib newFunctionWithName:fs constantValues:valeurs error:&err];
        if(!d.fragmentFunction)throw std::runtime_error(err.localizedDescription.UTF8String);
    }
    d.depthAttachmentPixelFormat=MTLPixelFormatDepth32Float;d.rasterSampleCount=echantillons;
    auto c=d.colorAttachments[0];c.pixelFormat=format;c.blendingEnabled=melange;
    c.writeMask=couleur?MTLColorWriteMaskAll:MTLColorWriteMaskNone;
    c.sourceRGBBlendFactor=MTLBlendFactorOne;c.destinationRGBBlendFactor=MTLBlendFactorOneMinusSourceAlpha;
    c.sourceAlphaBlendFactor=MTLBlendFactorOne;c.destinationAlphaBlendFactor=MTLBlendFactorOneMinusSourceAlpha;
    NSError* error=nil;auto p=[gpu newRenderPipelineStateWithDescriptor:d error:&error];
    if(!p)throw std::runtime_error(error.localizedDescription.UTF8String);
    return p;
}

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
-(void)transitionPleinEcran;
-(void)pleinEcranEchoue;
-(void)dimensionnerFenetre:(BOOL)portrait;
-(void)perdrePremierPlan;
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
    id<MTLCommandQueue> file;
    id<MTLRenderPipelineState> rendu, transparent, renduReflet, refletTransparent, masqueObstacle, masqueReflet, tableau, etalonnage, verrePanneau;
    id<MTLRenderPipelineState> renduMatiere[3], refletMatiere[3];
    bool variantesMatiere;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    bool ondeAxialeQA,captureFrontQA,captureParoiQA,capturePorteQA,captureOuvertureQA,detailAmorceQA;
    unsigned departFrontQA;
    int porteFrontQA;
    NSRect orientationDepartQA,orientationPortraitQA;
#endif
    id<MTLComputePipelineState> halo;
    id<MTLTexture> sceneHDR, haloHDR, refletHDR, refletZ, sceneMulti, sceneMultiZ;
    NSUInteger echantillons;
    bool sansRefletQA,sansTableauQA,sansAAQA,mesureQA,finMesurePlanifiee;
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
    id<MTLBuffer> formes[scene::Nombre];
    id<MTLBuffer> ferruresCockpit;
    NSUInteger nbFerruresCockpit;
    id<MTLBuffer> prismesSas[5];
    NSUInteger nbPrismesSas[5];
    NSUInteger nb[scene::Nombre];
    double ancien,reste;
    BOOL avance,boost,lance,test;
    BOOL avanceTouche,boostTouche,left,right,haut,bas;
    BOOL manetteActive,manetteAvance,manetteBoost,ancienConfirme,anciennePause;
    bool ancienRetour,ancienneActionPad,ancienneVisee,retenirA,retenirB;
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
    NSDictionary* styleVirages;
    NSDictionary* stylePont;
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
#else
    if(!test){
#ifdef RICOCHEY_CANDIDAT_VOYAGE
        auto repertoire=[NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:@"Ricochey-Voyage-C1"] isDirectory:YES];
#elif defined(RICOCHEY_VOYAGE_VIRAGE)
        auto repertoire=[NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:@"Ricochey-Voyage-Local"] isDirectory:YES];
#else
        auto repertoire=[NSFileManager.defaultManager URLsForDirectory:NSApplicationSupportDirectory inDomains:NSUserDomainMask].firstObject;
#endif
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
#ifdef RICOCHEY_VOYAGE_VIRAGE
    etat.routeVoyageV3=!test||campagneQA;
#ifdef RICOCHEY_CANDIDAT_VOYAGE
    if(test&&cheminProfil&&envDefi[@"RICOCHEY_QA_HORS_ECRAN"]&&[envDefi[@"RICOCHEY_QA_ORIENTATION"] isEqualToString:@"oui"])
        etat.routeVoyageV3=true;
#endif
    if(test&&etat.routeVoyageV3)profilTest=false;
#else
    etat.routeVoyageV3=!test;
#endif
#endif
    if(etat.routeVoyageV3&&!cheminProfil)etat.natureVoyageV3=routevoyage::EtatV3::Invalide;
    if(cheminProfil){
        profil.emplace(cheminProfil.UTF8String);
        fileVoyage=dispatch_queue_create("fr.estrasse.ricochey.voyage",DISPATCH_QUEUE_SERIAL);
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
        if(profil&&!profil->lire())fprintf(stderr,"Ricochey : profil illisible, original conservé.\n");
        if(profil){
            if(!profil->lireRecordsFerro())fprintf(stderr,"Ricochey : records FERRO illisibles, original conservé.\n");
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
        self.frame=NSMakeRect(0,0,s.width,s.height);
        self.autoResizeDrawable=NO;self.drawableSize=s;
    }
#endif
    self.delegate=self; self.preferredFramesPerSecond=60;
    if(test)self.framebufferOnly=NO;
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
    const bool vifOffQA=[vifQA isEqualToString:@"non"];
    const bool transeTemoin=test&&[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_TRANSE_FORTE"] isEqualToString:@"non"];
    if(volume||ondeAxialeQA||monoQA||francheQA||vifOffQA||transeTemoin){
        optionsJeu=[MTLCompileOptions new];
        NSMutableDictionary* macros=[NSMutableDictionary new];
        if(volume)macros[@"RICOCHEY_QA_VOLUME"]=@1;
        if(ondeAxialeQA)macros[@"RICOCHEY_QA_ONDE_AXIALE"]=@1;
        if(monoQA||ondeAxialeQA)macros[@"RICOCHEY_QA_ONDE_MONO"]=@1;
        if(francheQA)macros[@"RICOCHEY_QA_ONDE_FRANCHE"]=@1;
        if(vifOffQA)macros[@"RICOCHEY_QA_IMPACT_VIF_OFF"]=@1;
        if(transeTemoin)macros[@"RICOCHEY_QA_TRANSE_TEMOIN"]=@1;
        optionsJeu.preprocessorMacros=macros;
    }
#endif
#ifdef RICOCHEY_VIRAGES_LOCAL
    virageslocal::preparer();
    const auto tJeu=virageslocal::Horloge::now();
#endif
    auto jeu=shader(gpu,@"Jeu",optionsJeu);
    echantillons=!sansAAQA&&[gpu supportsTextureSampleCount:4]?4:1;
    variantesMatiere=[gpu supportsFamily:MTLGPUFamilyApple7];
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    if(test&&[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_VARIANTES_MATIERE"] isEqualToString:@"non"])
        variantesMatiere=false;
#endif
    // Les trois matériaux couvrent l'essentiel des pixels du corridor.
    // Les shader variants écartent les chemins des autres matériaux sans
    // raccourcir ni déplacer les passages HDR, reflets, MSAA et halo.
    if(variantesMatiere)for(int matiere=0;matiere<3;++matiere){
        renduMatiere[matiere]=programme(gpu,jeu,@"tunnel",@"surface",false,MTLPixelFormatRGBA16Float,echantillons,true,matiere);
        refletMatiere[matiere]=echantillons==1?renduMatiere[matiere]:
            programme(gpu,jeu,@"tunnel",@"surface",false,MTLPixelFormatRGBA16Float,1,true,matiere);
    }
    rendu=programme(gpu,jeu,@"tunnel",@"surface",false,MTLPixelFormatRGBA16Float,echantillons);
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    if(volume)renduVolume=programme(gpu,jeu,@"tunnelVolume",@"surface",false,MTLPixelFormatRGBA16Float,echantillons);
#endif
    transparent=programme(gpu,jeu,@"tunnel",@"surface",true,MTLPixelFormatRGBA16Float,echantillons);
    renduReflet=echantillons==1?rendu:programme(gpu,jeu,@"tunnel",@"surface",false,MTLPixelFormatRGBA16Float);
    refletTransparent=echantillons==1?transparent:programme(gpu,jeu,@"tunnel",@"surface",true,MTLPixelFormatRGBA16Float);
    masqueObstacle=programme(gpu,jeu,@"tunnel",@"profondeurObstacle",false,MTLPixelFormatRGBA16Float,echantillons,false);
    masqueReflet=echantillons==1?masqueObstacle:programme(gpu,jeu,@"tunnel",@"profondeurObstacle",false,MTLPixelFormatRGBA16Float,1,false);
#ifdef RICOCHEY_VIRAGES_LOCAL
    const auto tempsJeu=virageslocal::ms(tJeu);
    const auto tHDR=virageslocal::Horloge::now();
#endif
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
#ifdef RICOCHEY_VIRAGES_LOCAL
    const auto tempsHDR=virageslocal::ms(tHDR);
    const auto tComposition=virageslocal::Horloge::now();
#endif
    auto composition=shader(gpu,@"Composition",optionsJeu);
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
    const auto peau=reliefparoi::maillage<Sommet>(14,72);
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
    // Conserver les polices pendant tout le vol. Un fournisseur AppKit
    // indisponible ne doit jamais introduire de nil dans un littéral.
    auto texte=[&](NSFont* police,NSColor* fond){
        NSMutableDictionary* style=[NSMutableDictionary new];
        style[NSFontAttributeName]=police?:[NSFont systemFontOfSize:12];
        style[NSForegroundColorAttributeName]=NSColor.whiteColor;
        if(fond)style[NSBackgroundColorAttributeName]=fond;
        return [style copy];
    };
    styleVirages=texte([NSFont monospacedSystemFontOfSize:12 weight:NSFontWeightMedium],nil);
    stylePont=texte([NSFont boldSystemFontOfSize:13],[NSColor colorWithRed:.06 green:.28 blue:.36 alpha:1]);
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
-(void)perdrePremierPlan{
    // Perdre le focus (notifications, autre fenêtre) n'est pas quitter
    // un vol demandé explicitement. La démo d'attente reste annulable.
    if(!attract.presentation())[self gesteAttract];
#ifdef RICOCHEY_VIRAGES_LOCAL
    if(virages){etat.ecran=ui::Ecran::Pause;virages->silence();bloquePad=true;}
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
    if(!(bandeAnnonce?partie.demarrerPresentationMiseEnSceneQA():
                      partie.demarrerPresentation(etat.difficulte,etat.croisiereRapide))){
#else
    if(!partie.demarrerPresentation(etat.difficulte,etat.croisiereRapide)){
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
}
-(void)routerManette:(EntreePadMac)p active:(BOOL)active {
    using E=ui::Ecran;using A=ui::Action;
    manetteAvance=manetteBoost=NO;
    brut=active?p.axe:FVector2D{};
    brut.X=std::clamp(brut.X,-1.,1.);
    brut.Y=std::clamp(brut.Y,-1.,1.);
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
    const E depart=etat.ecran;
    if(depart!=E::Jeu){
        retenirA|=p.a;retenirB|=p.b;
    }
    if(etat.demo){
        // La présentation du bouton continue pendant une dérive de
        // stick, un trigger ou le bouton qui vient de la lancer.
        const bool quitter=attract.presentation()?b||pause:a||b||pause||action||naviguer||debutVisee;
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
        if(visee)manetteActive=YES;
        manetteAvance=p.avanceBis||(p.a&&!retenirA);
        manetteBoost=p.boostBis||(p.b&&!retenirB);
        return;
    }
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
    profil->options={etat.sonActif,etat.musiqueActive,etat.confort,etat.palette,
        etat.grandHUD,self.bounds.size.height>self.bounds.size.width,etat.pleinEcran,etat.difficulte,etat.croisiereRapide};
    if(!profil->sauver())fprintf(stderr,"Ricochey : sauvegarde non écrite.\n");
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
        }else fprintf(stderr,"Ricochey : point de l’essai capsules non écrit.\n");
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
            fprintf(stderr,"Ricochey : point de Voyage non écrit.\n");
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
    if(ferro&&!profil->sauverRecordsFerro())fprintf(stderr,"Ricochey : records FERRO non écrits.\n");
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
    auto dialogue=[NSAlert new];
    dialogue.messageText=l==1?@"Start a new Journey?":l==2?@"¿Empezar un viaje nuevo?":@"Commencer un nouveau Voyage ?";
    dialogue.informativeText=l==1?@"Your completed Journey will be archived. Your older Journey is not changed.":
        l==2?@"Se archivará el viaje terminado. Tu viaje anterior no cambiará.":
        @"Le Voyage terminé sera archivé. Ton ancien Voyage reste intact.";
    [dialogue addButtonWithTitle:l==1?@"Cancel":l==2?@"Cancelar":@"Annuler"].keyEquivalent=@"\r";
    [dialogue addButtonWithTitle:l==1?@"New Journey":l==2?@"Nuevo viaje":@"Nouveau Voyage"].keyEquivalent=@"";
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
#ifdef RICOCHEY_VOYAGE_VIRAGE
    if(campagneQA)graine=0x5ba9df300001ULL;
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
#if !defined(RICOCHEY_STORE_PREFLIGHT) && !defined(RICOCHEY_VIRAGES_LOCAL) && !defined(RICOCHEY_VOYAGE_VIRAGE)
            if(!test&&(etat.ecran==E::Titre||etat.ecran==E::Options))miseajour::ouvrir(self.window,etat.langue);
#endif
            break;
        case A::Retour:
            if(etat.aideEnPause){etat.aideEnPause=false;etat.ecran=E::Pause;break;}
            [[fallthrough]];
        case A::Menu:etat.aideEnPause=false;[self terminerPartie:NO];etat.ecran=E::Titre;etat.baremeScore=2;
            [self rafraichirProgression];[self entreesClavierRelachees];break;
        case A::Pause:etat.ecran=E::Pause;[self entreesClavierRelachees];break;
        case A::Reprendre:etat.ecran=E::Jeu;break;
        case A::Rejouer:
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
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    if(defiAutoriseQA){[self mettreSouris:e];avance=YES;return;}
#endif

    if([self gesteAttract])return; // clic principal volontaire : revenir au titre
    menu.effacerFocus();
    [self mettreSouris:e];
    const auto p=[self convertPoint:e.locationInWindow fromView:nil];
    auto c=menu.clic(p.x,p.y);
    if(c.action!=ui::Action::Aucune){[self agir:c];return;}
    if(etat.ecran==ui::Ecran::Jeu)avance=lance=YES;
}
-(void)mouseUp:(NSEvent*)e{avance=NO;}
-(void)rightMouseDown:(NSEvent*)e{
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
        if(e.keyCode==53&&!e.isARepeat){
            [self gesteAttract];toucheDemo=e.keyCode;
        }else if(e.modifierFlags&(NSEventModifierFlagCommand|NSEventModifierFlagControl|NSEventModifierFlagOption))
            [super keyDown:e]; // raccourcis macOS inchangés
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
    auto activerFocus=[&](){
        const auto choix=menu.confirmerFocus(etat.ecran);
        if(choix.action==A::Aucune)return false;
        [self agir:choix];return true;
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
            else etat.ecran=E::Titre;
            break;
        case 36:case 76:
            if(!e.isARepeat&&!activerFocus()&&etat.ecran==E::Titre) [self agir:etat.confirmerVol()];
            break;
        case 49:
            if(etat.ecran==E::Jeu){avanceTouche=YES;if(!e.isARepeat)lance=YES;}
            else if(!e.isARepeat)activerFocus();
            break;
        case 123:
            if(etat.ecran==E::Titre){menu.effacerFocus();etat.orienterVol(-1);}
            else if(etat.ecran==E::Jeu){left=YES;manetteActive=NO;}
            break;
        case 124:
            if(etat.ecran==E::Titre){menu.effacerFocus();etat.orienterVol(1);}
            else if(etat.ecran==E::Jeu){right=YES;manetteActive=NO;}
            break;
        case 125:
            if(etat.ecran==E::Titre){menu.effacerFocus();etat.orienterVol(1);}
            else if(etat.ecran==E::Jeu){bas=YES;manetteActive=NO;}
            break;
        case 126:
            if(etat.ecran==E::Titre){menu.effacerFocus();etat.orienterVol(-1);}
            else if(etat.ecran==E::Jeu){haut=YES;manetteActive=NO;}
            break;
        default: {
            auto k=e.charactersIgnoringModifiers.lowercaseString;
            if([k isEqualToString:@"q"]&&etat.ecran==E::Jeu){avanceTouche=YES;if(!e.isARepeat)lance=YES;}
            else if([k isEqualToString:@"s"]&&etat.ecran==E::Jeu)boostTouche=YES;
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
    if(e.keyCode==49||[k isEqualToString:@"q"])avanceTouche=NO;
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
    [blit generateMipmapsForTexture:orme];[blit endEncoding];[mip commit];
    [cartes addObject:orme];
    surfaces[nom]=cartes;
    return cartes;
}
-(void)drawInMTKView:(MTKView*)v{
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
        if(erreurGPU->load())throw std::runtime_error("La file de rendu Metal a échoué.");
#if defined(RICOCHEY_QA) && RICOCHEY_QA
        const bool horsEcran=test&&std::getenv("RICOCHEY_QA_HORS_ECRAN")!=nullptr;
#else
        constexpr bool horsEcran=false;
#endif
        auto a=self.bounds.size;
        if(a.width<1||a.height<1)return;
        id<CAMetalDrawable> drawable=nil;
        id<MTLTexture> sortieQA=nil;
        MTLRenderPassDescriptor* pass=nil;
        if(horsEcran){
            const auto largeur=NSUInteger(a.width*2),hauteur=NSUInteger(a.height*2);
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
            return;
        }
        auto t=CACurrentMediaTime();
        const double dt=ancien?std::min(t-ancien,.1):0;ancien=t;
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
        if(poseUnreal&&images==1){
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
        const int demoStage=attract.prochain(t,etat.ecran==E::Titre,verifierDemo);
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
#ifdef RICOCHEY_VOYAGE_VIRAGE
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
        if(!defiActif&&etat.ecran==E::Jeu&&!gele){
#ifdef RICOCHEY_VOYAGE_VIRAGE
            if(campagneQA||(horsEcran&&[choixTitreQA isEqualToString:@"demo"]&&
                [NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_DEMO_COMPLETE"] isEqualToString:@"oui"]))
                reste+=8./120.; // huit pas fixes pour chaque image de contrôle hors écran
            else
#endif
            reste+=test&&!attract.presentation()?1./60.:dt;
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
                if(voyagelootui::pilotageAuto(etat.demo,test,verifierManette,choixVoyageLootQA)){
                    in=attract.presentation()?partie.pilotePresentation():partie.pilote();
                    if(etat.demo&&!attract.presentation()&&partie.etat().bBallStuck){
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
#ifdef RICOCHEY_VOYAGE_VIRAGE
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
                partie.pas(in);
                etat.boost=in.bBoost&&partie.boost()>.02f&&partie.chocCoque()<=.08f&&!partie.etat().bBallStuck;
                menu.pas(partie);son::pas(partie,etat.boost,!etat.demo||attract.presentation());
                if(partie.arcade()){
                    if(partie.ciblesArcade()!=ancienArcade)effetsVisuels.accentArcade(ERicocheyPowerUpKind::X2);
                    else if(partie.chapitreVoyage(partie.etat().Stage)!=partie.chapitreVoyage(ancienneSalle))effetsVisuels.accentArcade(ERicocheyPowerUpKind::Shield);
                }
                const auto teinte=scene::Scene::paletteNeon(partie.stage().Theme,etat.palette);
                collecteVision.avancer(partie);
                effetsVisuels.pas(partie,{teinte.x,teinte.y,teinte.z,teinte.w},etat.confort);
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
                    if(ferro&&!profil->sauverRecordsFerro())fprintf(stderr,"Ricochey : records FERRO non écrits.\n");
                    dernierStageProfil=partie.etat().Stage;
                    [self rafraichirProgression];[self enregistrerProfil];
                }
                if(etat.demo){
                    if(attract.aRendre(t,partie.perdu()||partie.victoire())||
                        (attract.presentation()&&partie.etat().Tick>=120*Partie::secondesPresentation))
                        [self gesteAttract];
                }else if(partie.victoire()){[self terminerPartie:YES];etat.ecran=E::Victoire;}
                else if(partie.perdu()){[self terminerPartie:NO];etat.ecran=E::Fin;}
            }
        }
        if(etat.ecran==E::Victoire||etat.ecran==E::Fin){
            effetsVisuels.avancer(float(dt),etat.confort);
            menu.tempsEffets(float(dt));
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
        const bool enJeu=etat.ecran>=E::Jeu;
        const float rect[4]={0,0,1,1};
        const bool presentation=etat.ecran==E::Jeu&&etat.demo&&attract.presentation()&&!partieProfil;
        const bool cadreNavette=realisationdemo::format(a.width,a.height)&&!etat.confort&&!basculePleinEcran;
        const auto plan=realisateurDemo.plan;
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
        if(enJeu){
            const auto w=sortieQA.width,h=sortieQA.height;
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
            bool fondu=true,atmosphere=true,repere=true,spectacle=true,condensation=true,galeries=false,lodAtelier=true;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            fondu=!test||![NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_FONDU"] isEqualToString:@"non"];
            atmosphere=!test||![NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_PROFONDEUR"] isEqualToString:@"non"];
            repere=!test||![NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_TEMPO"] isEqualToString:@"non"];
            spectacle=!test||![NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_SPECTACLE"] isEqualToString:@"non"];
            condensation=!test||![NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_CONDENSATION"] isEqualToString:@"non"];
            // Les galeries vitrées restent des scènes de comparaison, non jouables
            // via la version normale. Le témoin impose les parois pleines.
            galeries=test&&![NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_BASSIN"] isEqualToString:@"non"]&&
                (NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_POSE"]!=nil||
                 [NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_FANTOME_VOL"] isEqualToString:@"oui"]);
            lodAtelier=!test||![NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_LOD_ATELIER"] isEqualToString:@"non"];
#endif
            const fx::Effets* effetsDuMonde=&effetsVisuels;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            // Une dose explicitement fixée isole le compositeur, sans les
            // autres lumières et particules produites par la collecte.
            if(test&&gele&&NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_MIRAGE_AGE"])
                effetsDuMonde=nullptr;
#endif
            if(etat.demo||gele||etat.ecran==E::Titre)suiviSasMobile={};
            sceneJeu.construire(partie,a.width,a.height,etat.palette,etat.confort,effetsDuMonde,fondu,atmosphere,
                repere,spectacle,condensation,galeries,lodAtelier,etat.demo||gele||etat.ecran==E::Titre?nullptr:&suiviSasMobile,
                !etat.demo&&!gele&&etat.ecran>=E::Jeu);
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
            const bool reflets=!sansRefletQA&&!montrerNavette
#if defined(RICOCHEY_QA) && RICOCHEY_QA
                &&!bancVolume
#endif
                ;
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
            const float doseCapsule=effetsVisuels.doseCapsule(etat.confort);
            using FamilleBonus=ERicocheyPowerUpKind;
            const auto capsuleVolume=effetsVisuels.capsuleSon;
            bool premiersReliefs=true;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            if(test&&[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_RELIEFS_PRECOCES"] isEqualToString:@"non"])
                premiersReliefs=false;
#endif
            using Relief=fx::Effets::Relief;
            int varianteVolume=fx::Effets::reliefCapsule(capsuleVolume,premiersReliefs);
            const bool conte=doseCapsule>.001f&&varianteVolume==Relief::Conte;
            const bool prismeFractal=doseCapsule>.001f&&varianteVolume==Relief::Cristaux;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            if(capsuleVolume==FamilleBonus::Ganja&&test&&[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_DUB_VISUEL"] isEqualToString:@"non"])
                varianteVolume=0;
#endif
            if(doseCapsule>.001f){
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
                [enc setVertexBytes:fronts length:sizeof fronts atIndex:4];
                [enc setVertexBytes:&sceneJeu.reflet.rythme length:sizeof sceneJeu.reflet.rythme atIndex:5];
                [enc setVertexBytes:&volumeCapsule length:sizeof volumeCapsule atIndex:8];
                [enc setFragmentBytes:&volumeCapsule length:sizeof volumeCapsule atIndex:8];
                [enc setFragmentBytes:&sceneJeu.vue length:sizeof sceneJeu.vue atIndex:2];
                [enc setFragmentBytes:&sceneJeu.reflet length:sizeof sceneJeu.reflet atIndex:3];
                [enc setFragmentBytes:&lumiere length:sizeof lumiere atIndex:4];
                [enc setFragmentBytes:plan length:sizeof plan atIndex:5];
                [enc setFragmentBytes:&sceneJeu.contactsSol length:sizeof sceneJeu.contactsSol atIndex:6];
                [enc setFragmentBytes:&illusion length:sizeof illusion atIndex:7];
                [enc setFragmentBytes:&matrice length:sizeof matrice atIndex:9];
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
                if(volumeCapsule.dose.x>.001f&&f==scene::Bloc&&
                   int(o.pose.centre.w)<=scene::Sol&&o.pose.taille.z>180.f){
                    const auto& c=o.pose.centre;
                    const auto& t=o.pose.taille;
                    const auto& d=sceneJeu.vue.monde;
                    const int face=t.x<=5.f&&std::abs(std::abs(c.x)-d.x)<8.f?(c.x<0.f?-1:1):
                                   t.y<=5.f&&std::abs(std::abs(c.y)-d.y)<8.f?(c.y<0.f?-2:2):0;
                    if(face){
                        auto pose=o.pose;
                        pose.ouvertures[1].rotation.w=float(face);
                        emitter(pose,peauCapsule,nbPeauCapsule);
                        return;
                    }
                }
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
                if(mat==scene::Verre||mat==scene::Fissure||o.pose.teinte.w<1.f)continue;
                if(miroir&&(mat==scene::Sol||mat==scene::Cadre))continue;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
                const bool normal=!bancVolume;
#else
                constexpr bool normal=true;
#endif
                const int demandee=normal&&variantesMatiere&&mat>=scene::Paroi&&mat<=scene::Porte?mat:-1;
                if(demandee!=variante){
                    [enc setRenderPipelineState:demandee<0?(miroir?renduReflet:rendu):
                        (miroir?refletMatiere[demandee]:renduMatiere[demandee])];
                    variante=demandee;
                }
                dessiner(o);
            }
            if(variante>=0)[enc setRenderPipelineState:miroir?renduReflet:rendu];
            auto dessinerNavette=[&](size_t k){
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
                [enc setRenderPipelineState:miroir?masqueReflet:masqueObstacle];
                [enc setDepthStencilState:profondeur];dessiner(*o);
                [enc setRenderPipelineState:miroir?refletTransparent:transparent];
                [enc setDepthStencilState:profondeurEgale];dessiner(*o);
            }
            if(!miroir){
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
                    if(int(o.pose.centre.w)==scene::Verre||int(o.pose.centre.w)==scene::Fissure)dessiner(o);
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
            auto onde=sceneJeu.reflet.arcade;
            auto optique=sceneJeu.reflet.optique;
            float ecran=montrerNavette?0.f:1.f;
            unsigned limiteMasques=optiquebilles::maximum;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            const auto env=NSProcessInfo.processInfo.environment;
            if(test&&[env[@"RICOCHEY_QA_ECRAN"] isEqualToString:@"non"])ecran=0.f;
            if(test&&[env[@"RICOCHEY_QA_MASQUE_MULTI"] isEqualToString:@"non"])limiteMasques=1;
            if(test&&gele&&env[@"RICOCHEY_QA_MIRAGE_AGE"]){
                const auto signal=effetsVisuels.intensiteArcade(partie.boost(),etat.confort);
                const auto signature=effetsVisuels.signatureVision;
                onde={signal.x,signal.y,signal.z,signal.w};
                optique={signature.x,signature.y,signature.z,signature.w};
            }
#endif
            // Le monde 3D continue de se déformer ; la perception ne
            // distord que le décor périphérique déjà rendu.
            if(effetsVisuels.capsuleActive())onde.x=0.f;
            const float ox=onde.x*ecran*(1.f-.12f*intensiteTempo+
                .12f*intensiteTempo*(.5f+.5f*std::cos(2.f*PI*dernierTempsMusical)));
            const float oy=onde.y*ecran;
            float dose=effetsVisuels.doseCapsule(etat.confort)*ecran;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            if(test&&[env[@"RICOCHEY_QA_REFRACTION"] isEqualToString:@"non"])dose=0.f;
#endif
            const auto masques=.89f*ox+.61f*oy+dose>.001f?optiquebilles::construire(sceneJeu,limiteMasques):
                                                            optiquebilles::Masques{};
            std::array<scene::V,2> cadres{};
            optiquepassage::Rectangles sas{};
            if(dose>.001f){
                const auto& c=sceneJeu.vue;
                const auto& simulation=partie.etat();
                const float a=partie.demiRaquette();
                const float d=float(simulation.Travel)+FRicocheyOriginalArtSpec::PaddleDepth-c.oeil.z;
                if(d>2.f){
                    const float sv=.5f*c.projection.z/(c.monde.y*d),su=sv*c.projection.y/c.projection.x;
                    const auto projeterCadre=[&](FVector2D p){
                        const auto x=float(p.X)*std::max(40.f,c.monde.x-a);
                        const auto y=-float(p.Y)*std::max(40.f,c.monde.y-a);
#ifdef RICOCHEY_VOYAGE_VIRAGE
                        constexpr float epaisseurPlaque=FRicocheyOriginalArtSpec::PaddleDepth;
                        const float z=float(simulation.Travel)+epaisseurPlaque;
                        if(optiquevirage::actif(c,z+epaisseurPlaque*.5f))
                            return optiquevirage::raquette(c,x,y,a,z);
#endif
                        return scene::V{.5f+(x-c.oeil.x)*su,.5f+(y-c.oeil.y)*sv,a*su,a*sv};
                    };
                    cadres[0]=projeterCadre(simulation.Paddle);
                    if(simulation.bTwinActive)cadres[1]=projeterCadre(simulation.TwinPaddle);
                }
                sas=optiquepassage::construire(sceneJeu);
            }
            using Capsule=ERicocheyPowerUpKind;
            const auto genre=effetsVisuels.capsuleSon;
            const float optiqueForte=dose>.001f?(genre==Capsule::Glue?8.f:genre==Capsule::Fog?16.f:0.f):0.f;
            struct {scene::V base,onde,bonus;std::array<scene::V,optiquebilles::maximum> billes;
                    std::array<scene::V,2> cadres;optiquepassage::Rectangles sas;} reglage{
                {expo,etat.confort?.04f:.06f,float(masques.nombre),dose},
                {ox,oy,partie.temps(),onde.w+optiqueForte},optique,masques.zones,cadres,sas};
            static_assert(sizeof(reglage)==15*sizeof(scene::V));
            [enc setDepthStencilState:sansProfondeur];[enc setRenderPipelineState:etalonnage];
            [enc setVertexBytes:rect length:sizeof rect atIndex:0];
            [enc setFragmentBytes:&reglage length:sizeof reglage atIndex:1];
            [enc setFragmentTexture:sceneHDR atIndex:0];[enc setFragmentTexture:haloHDR atIndex:1];
            [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6];
        }
        // Lecteur du réglage macOS, pas une modification système. Le
        // diaphragme FERRO est neutre et opaque en Confort ou en accès.
        if(images<2||images%60==0)
            etat.reduireTransparence=NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceTransparency;
        if(!sansTableauQA&&verreui::diffusion(etat.ecran>=E::Pause,etat.confort,etat.reduireTransparence)){
            const bool portrait=a.height>a.width;
            const auto panneau=verreui::dialogue(portrait);
            const float w=portrait?440.f:956.f,h=portrait?956.f:440.f;
            const float cadre[]{panneau.x/w,panneau.y/h,panneau.w/w,panneau.h/h};
            const float sx=float(sortieQA.width)/w,sy=float(sortieQA.height)/h;
            const auto& theme=partie.stage().Theme.Light;
            const float exposition=partie.arcade()?-.20f:partie.etat().Stage==0||theme=="bright"?.34f:theme=="dark"?-.05f:.10f;
            const float mesures[]{panneau.w*sx,panneau.h*sy,panneau.rayon*std::min(sx,sy),exposition};
            [enc setRenderPipelineState:verrePanneau];[enc setDepthStencilState:sansProfondeur];
            [enc setVertexBytes:cadre length:sizeof cadre atIndex:0];
            [enc setFragmentBytes:cadre length:sizeof cadre atIndex:0];
            [enc setFragmentBytes:mesures length:sizeof mesures atIndex:1];
            [enc setFragmentTexture:sceneHDR atIndex:0];
            [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6];
        }
        if(!sansTableauQA){
        const int w=int(std::max(1.,std::round(a.width))), h=int(std::max(1.,std::round(a.height)));
        auto image=toile.ouvrir(self.device,w,h,1);
        auto affichage=etat;
        affichage.planExterieurDemo=montrerNavette;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
        if(defiActif){
            auto ctx=[NSGraphicsContext graphicsContextWithCGContext:toile.ctx flipped:YES];
            [NSGraphicsContext saveGraphicsState];[NSGraphicsContext setCurrentContext:ctx];
#ifdef RICOCHEY_VIRAGES_LOCAL
            NSDictionary* style=styleVirages;
#else
            NSDictionary* style=@{NSFontAttributeName:[NSFont monospacedSystemFontOfSize:12 weight:NSFontWeightMedium],
                                  NSForegroundColorAttributeName:NSColor.whiteColor};
#endif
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
            [titre drawAtPoint:NSMakePoint(16,14) withAttributes:style];
            [@"A/Espace avance · X/Entrée sert/attrape · Stick/souris · Menu/Échap"
                drawAtPoint:NSMakePoint(16,a.height-27) withAttributes:style];
            [NSGraphicsContext restoreGraphicsState];
        }else
#endif
        menu.dessiner(toile.ctx,a.width,a.height,affichage,partie);
#ifdef RICOCHEY_VIRAGES_LOCAL
        if(etat.ecran==E::Titre){
            [NSGraphicsContext saveGraphicsState];
            [NSGraphicsContext setCurrentContext:[NSGraphicsContext graphicsContextWithCGContext:toile.ctx flipped:YES]];
            [@" V / Y   VIRAGES  ·  LOCAL " drawAtPoint:NSMakePoint(a.width*.245,10) withAttributes:stylePont];
            [NSGraphicsContext restoreGraphicsState];
        }
#endif
        [image replaceRegion:MTLRegionMake2D(0,0,w,h) mipmapLevel:0 withBytes:CGBitmapContextGetData(toile.ctx) bytesPerRow:w*4];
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
        NSString* photoClavier=photoNavette;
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
        if(!horsEcran)[cmd presentDrawable:drawable];[cmd commit];
        if(horsEcran)[cmd waitUntilCompleted];
        // Seule une lecture CPU de la texture de capture est bloquante.
        if(pixels||attenteGPU)[cmd waitUntilCompleted];
        if(pixels){
            auto fichier=photoClavier?:photoVoyage?:imageArcade?(arcadeGagne?@"Arcade-Victoire.png":imageResonance?@"Arcade-Résonance.png":imageEssaim?@"Arcade-Essaim.png":imageCapsule?@"Arcade-Capsule.png":images==20?@"Arcade-Entree.png":@"Arcade-Rangée.png"):imageRaccord==1?@"Raccord-Avant.png":imageRaccord==2?@"Raccord-Apres.png":imageFissure?@"Fissure.png":imageFx?@"Impact.png":imageDemo?@"Demo.png":gele?@"Pose-Unreal.png":clipImage?[NSString stringWithFormat:@"Avance-%04u.png",images]:(images==3?@"Menu.png":@"Tunnel.png");
            if(png(pixels,tex.width,tex.height,stride,[dossier stringByAppendingPathComponent:fichier])&&!clipImage)++captures;
        }
        ++images;
#ifdef RICOCHEY_VOYAGE_VIRAGE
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

@interface RicocheyApp : NSObject<NSApplicationDelegate,NSWindowDelegate>
@property (nonatomic,weak) Jeu* jeu;
@end
@implementation RicocheyApp
-(BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication*)app{return YES;}
-(void)applicationWillTerminate:(NSNotification*)notification{[self.jeu fermerPartie];}
-(void)windowWillEnterFullScreen:(NSNotification*)notification{[self.jeu transitionPleinEcran];}
-(void)windowWillExitFullScreen:(NSNotification*)notification{[self.jeu transitionPleinEcran];}
-(void)windowDidFailToEnterFullScreen:(NSWindow*)window{[self.jeu pleinEcranEchoue];}
-(void)windowDidFailToExitFullScreen:(NSWindow*)window{[self.jeu pleinEcranEchoue];}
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
#ifdef RICOCHEY_VIRAGES_LOCAL
            win.title=@"Ricochey · Virages locaux · V depuis le pont · Sans sauvegarde";
#endif
#ifdef RICOCHEY_CANDIDAT_VOYAGE
            win.title=@"Ricochey · Voyage C1 · 0.1.9 (54) · Profil temporaire";
#elif defined(RICOCHEY_VOYAGE_VIRAGE)
            win.title=@"Ricochey · Voyage local · Profil temporaire";
#endif
            win.contentMinSize=NSMakeSize(400,330);win.contentView=vue;[win center];
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            if(essai&&std::getenv("RICOCHEY_QA_HORS_ECRAN")){
                printf("QA HORS ÉCRAN : aucune présentation AppKit.\n");
                const auto choix=NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_CLIC_V3"];
                if([choix isEqualToString:@"clavier"])[win setContentSize:NSMakeSize(440,680)];
                const unsigned limite=
#ifdef RICOCHEY_VOYAGE_VIRAGE
                    std::getenv("RICOCHEY_QA_CAMPAGNE")?2001:
                    std::getenv("RICOCHEY_QA_DEMO_COMPLETE")?3000:
#endif
#ifdef RICOCHEY_VIRAGES_LOCAL
                    std::getenv("RICOCHEY_QA_CADENCE")?1024:
                    std::getenv("RICOCHEY_QA_MANETTE")?80:
#endif
                    (std::getenv("RICOCHEY_QA_MENU_VIRAGES")||[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_DEFI_VOLUME"] isEqualToString:@"raccord"]||std::getenv("RICOCHEY_QA_ASCENSEUR_RECETTE")||std::getenv("RICOCHEY_QA_NAVETTE_VOLUME"))?128:64;
                for(unsigned i=0;i<limite;++i)[vue drawInMTKView:vue];
                return 95;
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
