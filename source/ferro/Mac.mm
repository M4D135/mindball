#include <chrono>
#include <thread>
#import <Cocoa/Cocoa.h>
#import <MetalKit/MetalKit.h>
#import <GameController/GameController.h>
#import <ImageIO/ImageIO.h>
#include "Menu.hpp"
#include "VerreUI.hpp"
#include "VerreConfirmation.hpp"
#include "MiseAJour.hpp"
#include "ReliefParoi.hpp"
#include "essai/trip/Geometrie.hpp"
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
};

struct Sommet {scene::V p,n;};
// La grille de reliefparoi::maillage, chaque sommet écrit une seule fois. Les carreaux sont rangés par
// bandes de huit : la carte graphique retrouve les sommets de la ligne d'avant au lieu de les refaire.
struct Maille {
    id<MTLBuffer> sommets=nil,indices=nil;
    NSUInteger compte=0;
    Maille()=default;
    Maille(id<MTLDevice> gpu,int nt,int nz){
        std::vector<uint16_t> t;
        const auto v=reliefparoi::maillage<Sommet>(nt,nz,&t);
        compte=t.size();
        sommets=[gpu newBufferWithBytes:v.data() length:v.size()*sizeof(Sommet) options:MTLResourceStorageModeShared];
        indices=[gpu newBufferWithBytes:t.data() length:t.size()*sizeof(uint16_t) options:MTLResourceStorageModeShared];
        if(!indices)sommets=nil;
    }
};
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
// Image des trips : tampon envoyé aux nuanceurs, chargement de leurs fichiers.
#include "essai/trip/ImageTrip.hpp"
#include "essai/trip/Avertissement.hpp"
#include "essai/trip/Lieux.hpp"
#include "essai/trip/NuanceursTrip.hpp"
#include "essai/trip/Plateau.hpp"
#include "essai/trip/Garde.hpp"
#include "essai/trip/Perception.hpp"
#include "essai/trip/Solidite.hpp"
#include "essai/Cristaux.hpp"
#include <map>
#include <string>
#include "essai/trip/DessinTrip.hpp"
#include "essai/trip/DessinRencontre.hpp"
#include "essai/trip/PoseRencontre.hpp"
#include "essai/trip/RelaisSon.hpp"
#include "essai/trip/Carnet.hpp"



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
-(void)fermerPartie;
-(BOOL)pleinEcranInitial;
-(void)pleinEcranReel:(BOOL)plein;
-(void)transitionPleinEcran;
-(void)pleinEcranEchoue;
-(void)dimensionnerFenetre:(BOOL)portrait;
-(void)perdrePremierPlan;
-(void)lancerSansPremierPlan;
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
    int photosVoyage;
    Partie partie;
    std::optional<Profil> profil;
    std::optional<voyage::Reprise> pointVoyage;
    dispatch_queue_t fileVoyage;
    bool voyageInvalide;
    int dernierStageProfil;
    bool partieProfil;
    bool retourSansEcritureDemo;
    demo::Cycle attract;
    realisationdemo::Realisateur realisateurDemo;
    id<MTLBuffer> lotsNavette[navetter01::Nombre];
    NSUInteger sommetsNavette[navetter01::Nombre];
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
    id<MTLRenderPipelineState> renduMatiere[4], refletMatiere[4];
    bool variantesMatiere;
    id<MTLComputePipelineState> halo;
    // Passes plein écran des trips (essai/trip/Voile.metal).
    id<MTLRenderPipelineState> voileTrip, objetTrip, cadreVif, solideFondu, solideFonduReflet, quitteTrip;
    bool avecLieux;
    imagetrip::Plateau plateauTrip;
    id<MTLTexture> sceneZ, sceneVoile, presencesHDR, presencesZ;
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
    id<MTLBuffer> blocTrip;
    id<MTLBuffer> ferruresCockpit;
    NSUInteger nbFerruresCockpit;
    id<MTLBuffer> prismesSas[5];
    NSUInteger nbPrismesSas[5];
    NSUInteger nb[scene::Nombre];
    essai::Cristaux cristaux;
    std::vector<double> gpuEssai,cpuEssai,ecartsEssai;
    NSString* photoEssai;
    BOOL robotEssai; // captures et mesures : personne ne tient la souris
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
    double ancien,reste;
    BOOL avance,boost,lance,test;
    // Deux touches peuvent être enfoncées et relâchées dans n’importe quel ordre.
    unsigned avanceTouche;
    BOOL boostTouche,left,right,haut,bas;
    BOOL manetteActive,manetteAvance,manetteBoost,ancienConfirme,anciennePause;
    bool ancienRetour,ancienneActionPad,ancienneVisee,retenirA,retenirB;
    bool ancienneAvancePad,retenirAvancePad,retenirBoostPad,retenirViseePad;
    int ancienneDirection;
    FVector2D brut,lisse;
    GCController* manette;
    BOOL audio;
    NSRect cadreLarge;
    BOOL basculePleinEcran;
    int orientationApresPleinEcran; // 0 aucune, 1 portrait, 2 paysage
    CGPoint position;
    unsigned images,poses,impacts,captures;
}
// Les programmes du lieu où l'on est, et celui du ciel qu'on quitte (essai/trip/Lieux.hpp).
- (void)poserLieu:(const trip::Etat&)e confort:(bool)confort {
    auto& tous=imagetrip::lieux();const auto& p=tous.surface(e);const auto* q=tous.quitte(e,confort);
    rendu=p.rendu;transparent=p.transparent;renduReflet=p.renduReflet;refletTransparent=p.refletTransparent;
    for(int m=0;m<4;++m){renduMatiere[m]=p.renduMatiere[m];refletMatiere[m]=p.refletMatiere[m];}
    solideFondu=p.solideFondu;solideFonduReflet=p.solideFonduReflet;quitteTrip=q?q->quitte:nil;voileTrip=tous.voile(e,confort);
}
-(instancetype)initAvecGPU:(id<MTLDevice>)gpu test:(BOOL)essai{
    if(!(self=[super initWithFrame:NSMakeRect(0,0,1100,690) device:gpu])) return nil;
    test=essai;limiteQA=240;departQA=0;
    dernierStageProfil=-1;partieProfil=false;toucheDemo=USHRT_MAX;
    NSString* cheminProfil=nil;
    if(!test){
        auto repertoire=[NSFileManager.defaultManager URLsForDirectory:NSApplicationSupportDirectory inDomains:NSUserDomainMask].firstObject;
        // Même dossier que celui utilisé pour le premier affichage.
        auto chemin=[[repertoire URLByAppendingPathComponent:@TRIP_NOM isDirectory:YES] URLByAppendingPathComponent:@"Profil.plist"];
        if(chemin)cheminProfil=chemin.path;
    }
    etat.routeVoyageV3=!test;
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
        if(profil&&!profil->lire())fprintf(stderr,"Mindball : profil illisible, original conservé.\n");
        if(profil){
            if(!profil->lireRecordsFerro())fprintf(stderr,"Mindball : records FERRO illisibles, original conservé.\n");
            etat.baremeScore=2;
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
    }
    // Même discipline que la toile de Bitume : au plus deux commandes en
    // vol sur la même file. Les textures HUD tournent sur trois entrées.
    fileImages=dispatch_semaphore_create(2);
    erreurGPU=std::make_shared<std::atomic_bool>(false);
    suiviTrip=std::make_shared<imagetrip::Suivi>();
    if(!profil||!profil->options.avertissement)etat.langue=FRicocheyUserSettings::LanguageIndex=avertissement::langue();
    if(profil){etat.autoDemo=profil->options.demoAuto;etat.pleineDefinition=profil->options.definition;}
    self.delegate=self; self.preferredFramesPerSecond=60;
    if(test)self.framebufferOnly=NO;
    // Comme dans le jeu d'origine, l'écran reçoit les couleurs sans conversion : sur un écran à couleurs étendues, les rouges et
    // les verts sont plus vifs que sur les photos. TRIP_SRGB=1 montre exactement les couleurs des photos, pour comparer à l'œil.
    if(!test&&std::getenv("TRIP_SRGB")){auto espace=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);self.colorspace=espace;CGColorSpaceRelease(espace);}
    self.colorPixelFormat=MTLPixelFormatBGRA8Unorm_sRGB;self.depthStencilPixelFormat=MTLPixelFormatDepth32Float;
    self.clearColor=MTLClearColorMake(.002,.003,.008,1);self.clearDepth=1;
    file=[gpu newCommandQueue];
    MTLCompileOptions* optionsJeu=nil;
    imagetrip::prechauffer(gpu); // déjà fait, d'un autre fil, au vrai lancement (LancementTrip.hpp)
    const imagetrip::Chrono chronoVue{"la vue du jeu"};
    auto jeu=imagetrip::nuanceurJeu(gpu,optionsJeu);
    echantillons=!sansAAQA&&[gpu supportsTextureSampleCount:4]?4:1;
    variantesMatiere=[gpu supportsFamily:MTLGPUFamilyApple7];
    // Les trois matériaux couvrent l'essentiel des pixels du corridor.
    // Les shader variants écartent les chemins des autres matériaux sans
    // raccourcir ni déplacer les passages HDR, reflets, MSAA et halo.
    avecLieux=[jeu.functionNames containsObject:@"voileSommet"];
    if(avecLieux){
        if(optionsJeu||!imagetrip::lieux().ouvert())imagetrip::lieux().ouvrir(gpu,jeu,echantillons,variantesMatiere);
        rencontre::dessins().ouvrir(gpu,echantillons,NSProcessInfo.processInfo.environment[@"RICOCHEY_TRIP_NUANCEURS"]);
        [self poserLieu:trip::Etat{} confort:false];
    }else{
    if(variantesMatiere)for(int matiere=0;matiere<3;++matiere){
        renduMatiere[matiere]=programme(gpu,jeu,@"tunnel",@"surface",false,MTLPixelFormatRGBA16Float,echantillons,true,matiere);
        refletMatiere[matiere]=echantillons==1?renduMatiere[matiere]:
            programme(gpu,jeu,@"tunnel",@"surface",false,MTLPixelFormatRGBA16Float,1,true,matiere);
    }
    rendu=programme(gpu,jeu,@"tunnel",@"surface",false,MTLPixelFormatRGBA16Float,echantillons);
    }
    if(!avecLieux){
    transparent=programme(gpu,jeu,@"tunnel",@"surface",true,MTLPixelFormatRGBA16Float,echantillons);
    renduReflet=echantillons==1?rendu:programme(gpu,jeu,@"tunnel",@"surface",false,MTLPixelFormatRGBA16Float);
    refletTransparent=echantillons==1?transparent:programme(gpu,jeu,@"tunnel",@"surface",true,MTLPixelFormatRGBA16Float);
    }
    masqueObstacle=programme(gpu,jeu,@"tunnel",@"profondeurObstacle",false,MTLPixelFormatRGBA16Float,echantillons,false);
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
    masqueReflet=echantillons==1?masqueObstacle:programme(gpu,jeu,@"tunnel",@"profondeurObstacle",false,MTLPixelFormatRGBA16Float,1,false);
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
    [self surveillerMips:mip];
    [mip commit];
    auto composition=imagetrip::nuanceurComposition(gpu,optionsJeu); // le panneau de fin arrive en fondu
    gardeTrip.preparer(gpu,composition);
    tableau=programme(gpu,composition,@"tableau",@"pixel",true);
    verrePanneau=programme(gpu,composition,@"tableau",@"verrePanneau",true);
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


    const auto bloc=jeutrip::blocBiseaute<Sommet>();
    blocTrip=[gpu newBufferWithBytes:bloc.data() length:bloc.size()*sizeof(Sommet) options:MTLResourceStorageModeShared];
    bitume::verifier(blocTrip!=nil,"Maillage du bloc indisponible");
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
            auto m=i==scene::Bloc?reliefparoi::cube<Sommet>():serre::maillage<Sommet>(i==scene::FougereSerre);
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
    auto verreTaille=shader(gpu,@"Semis");
    cristaux.creer(gpu,[&](NSString* s,NSString* f,NSUInteger e){
        return programme(gpu,verreTaille,s,f,true,MTLPixelFormatRGBA16Float,e);
    },echantillons,formes[scene::Bille],nb[scene::Bille]);
    position=CGPointMake(.5,.5);
    if(!test)
    // La fenêtre cachée des essais ne fait pas de bruit ; et rien ne sonne avant que l'avertissement soit passé (VueTrip.mm).
    if(!std::getenv("TRIP_CACHEE")&&![self avertissementDu])
    audio=son::ouvrir();
    [self appliquerAudio];
    return self;
}
// Un seul contrôle borné du titre, sans simuler d'entrée ni ouvrir une partie.
-(BOOL)verifierDemarrage{
    if(!test||profil||audio||self.window)return NO;
    self.paused=YES;
    etat.routeVoyageV3=true;
    for(unsigned i=0;i<4;++i)[self drawInMTKView:self];
    return images==4&&etat.ecran==ui::Ecran::Titre&&!profil&&!partieProfil&&!erreurGPU->load();
}
#include "essai/trip/Poses.mm"
#include "essai/Vue.mm"
#include "essai/trip/VueTrip.mm"
-(void)dealloc{son::fermer();}
-(BOOL)isFlipped{return YES;}
-(BOOL)acceptsFirstResponder{return YES;}
-(void)updateTrackingAreas{
    [super updateTrackingAreas];
    for(NSTrackingArea* t in self.trackingAreas)[self removeTrackingArea:t];
    [self addTrackingArea:[[NSTrackingArea alloc] initWithRect:NSZeroRect options:NSTrackingMouseMoved|NSTrackingInVisibleRect|NSTrackingActiveInKeyWindow owner:self userInfo:nil]];
}
-(void)mettreSouris:(NSEvent*)e{
    if(partie.enTrip()&&etat.ecran==ui::Ecran::Jeu){viseeRelativeTrip=false;appuisTrip.annuler();}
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
    etat.attenteTitre=0;
    menu.relacher();
    // Perdre le focus (notifications, autre fenêtre) n'est pas quitter
    // un vol demandé explicitement. La démo d'attente reste annulable.
    if(!attract.presentation())[self gesteAttract];
    // Personne devant l'écran : l'essai se met en pause. Pas pendant le passage en plein écran, où macOS
    // peut retirer un instant le premier plan à la fenêtre.
    if(partie.enTrip()){
        entreeTrip=journal::Cause::PremierPlan;
        const bool enJeu=etat.ecran==ui::Ecran::Jeu;
        if(enJeu&&!basculePleinEcran)[self pauserTrip];
        if(!enJeu||etat.ecran==ui::Ecran::Jeu){if(auto* c=journal::carnet())c->s.premierPlanPerdu(CACurrentMediaTime());[self journalArret];}
    }
    [self entreesClavierRelachees];
    toucheDemo=USHRT_MAX;sourisReperee=false;
}
-(void)demarrerAttract:(int)stage {
    if(!partie.demarrer(ERicocheyRunMode::Episode1,stage,etat.difficulte)){
        [self gesteAttract];return;
    }
    partieProfil=false;dernierStageProfil=-1;
    partie.fenetre(self.bounds.size.width,self.bounds.size.height);
    etat.ecran=ui::Ecran::Jeu;etat.demo=true;effetsVisuels={};
    etat.nouveauRecord=false;reste=0;
    [self entreesClavierRelachees];lisse={};
}
-(void)demarrerPresentation {
    if(!attract.lancerPresentation(CACurrentMediaTime()))return;
    // La mise en scène fixe son gabarit d'après la fenêtre à son départ.
    partie.fenetre(self.bounds.size.width,self.bounds.size.height);
    if(!partie.demarrerPresentation90(etat.difficulte,etat.croisiereRapide)){
        [self gesteAttract];return;
    }
    etat.baremeScore=int(partie.bareme());
    retourSansEcritureDemo=true;
    etat.mode=int(ERicocheyRunMode::Infinite);
    realisateurDemo.nouveau();
    partieProfil=false;dernierStageProfil=-1;
    etat.ecran=ui::Ecran::Jeu;etat.demo=true;effetsVisuels={};
    etat.nouveauRecord=false;reste=0;
    [self entreesClavierRelachees];lisse={};
    son::lancer();
}
-(void)mouseMoved:(NSEvent*)e{
    etat.attenteTitre=0;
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
    etat.attenteTitre=0;
    if(etat.demoTrip){[self accueilTrip];return;}
    if(attract.presentation())return;
    if(![self gesteAttract])[super scrollWheel:e];
}
-(void)entreesClavierRelachees {
    avance=boost=lance=avanceTouche=boostTouche=left=right=haut=bas=NO;
    appuisTrip.annuler();
}
-(void)routerManette:(EntreePadMac)p active:(BOOL)active {
    using E=ui::Ecran;using A=ui::Action;
    manetteAvance=manetteBoost=NO;
    brut=active?p.axe:FVector2D{};
    brut.X=std::clamp(brut.X,-1.,1.);
    brut.Y=std::clamp(brut.Y,-1.,1.);
    // Le stick sert aussi à naviguer dans la pause. Pour le jeu, chaque
    // commande déjà tenue attend son propre relâchement, comme sous XInput.
    const bool suspendre=!active||etat.ecran!=E::Jeu||(p.menu&&!anciennePause);
    retenirAvancePad=p.avanceBis&&(suspendre||retenirAvancePad);
    retenirBoostPad=p.boostBis&&(suspendre||retenirBoostPad);
    retenirViseePad=FRicocheyGamepadControls::HasDirectionalIntent(p.axe)&&(suspendre||retenirViseePad);
    if(etat.ecran==E::Jeu&&retenirViseePad){manetteActive=NO;brut={};lisse={};}
    const bool servicePad=p.avanceBis&&!ancienneAvancePad&&!retenirAvancePad;
    ancienneAvancePad=p.avanceBis;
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
    if(!p.a)retenirA=false;
    if(!p.b)retenirB=false;
    if(!active){
        retenirA=p.a;retenirB=p.b;
        manetteActive=NO;lisse={};
        return;
    }
    if(b||pause||a)entreeTrip=journal::Cause::Manette;
    if(a||b||pause||action||naviguer||debutVisee){
        etat.attenteTitre=0;
        if(etat.demoTrip){retenirA|=p.a;retenirB|=p.b;[self accueilTrip];return;}
    }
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
        if(a&&[self clicSortieTrip]){
            retenirA=true;retenirAvancePad=p.avanceBis;retenirBoostPad=p.boostBis;
            retenirViseePad|=visee;manetteActive=NO;brut={};lisse={};
            return;
        }
        // Une impulsion lue entre deux pas de la simulation reste disponible,
        // comme un clic ou Espace. Elle ne prolonge pas l'accélération.
        if(partie.enTrip()&&((a&&!retenirA)||servicePad))lance=YES;
        if(visee)manetteActive=YES;
        if(visee)appuisTrip.annuler();
        manetteAvance=(p.avanceBis&&!retenirAvancePad)||(p.a&&!retenirA);
        manetteBoost=(p.boostBis&&!retenirBoostPad)||(p.b&&!retenirB);
        return;
    }
    if(etat.avertissement){[self manetteAvertissement:naviguer?direction:0 valider:a retour:b||pause];return;}
    // La fin : un appui parti juste avant ne relance rien, comme à la souris (clicFinTrip).
    if((a||b)&&partie.enTrip()&&depart==E::Fin&&CACurrentMediaTime()-finTrip<=.45)return;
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
        else if(partie.enTrip()&&depart==E::Fin)[self agir:{A::Rejouer}];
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
    const int averti=profil->options.avertissement; // la vue n'en a pas de copie
    profil->options={etat.sonActif,etat.musiqueActive,etat.confort,etat.palette,
        etat.grandHUD,self.bounds.size.height>self.bounds.size.width,etat.pleinEcran,etat.difficulte,etat.croisiereRapide};
    profil->options.avertissement=averti;
    profil->options.demoAuto=etat.autoDemo;profil->options.definition=etat.pleineDefinition;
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
    if(!test&&!etat.disponible())return;
    const auto mode=ERicocheyRunMode(etat.mode);
    if(stage<0)stage=profil?std::max(stageReprise(profil->progression,mode),
                                    stageReprise(profil->recordsFerro,mode)):0;
    bool nouveauBareme=true;
    partie=Partie{nouveauBareme?ERicocheyBareme::Ferro:ERicocheyBareme::Oracle};
    etat.baremeScore=int(partie.bareme());
    [self rafraichirProgression];
    if(!partie.demarrer(mode,stage,etat.difficulte))return;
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
            break;
        case A::NouveauVoyage:etat.vol=ui::Vol::Voyage;
            if(etat.routeVoyageV3)[self choisirVoyage:static_cast<routevoyage::Action>(c.valeur)];
            else [self confirmerNouveauVoyage];break;
        case A::CarteJouer:etat.mode=int(ERicocheyRunMode::Episode1);[self commencer:c.valeur];break;
        case A::Carte:etat.ecran=E::Carte;break;
        case A::Options:etat.ecran=E::Options;break;
        case A::Aide:etat.aideEnPause=etat.ecran==E::Pause;etat.ecran=E::Aide;break;
        case A::MiseAJour:
            break;
        case A::Retour:
            if(etat.aideEnPause){etat.aideEnPause=false;etat.ecran=E::Pause;break;}
            [[fallthrough]];
        case A::Menu:
            if(partie.enTrip()){[self accueilTrip];break;}
            if(partie.essai()){[self lancerEssai:0];break;}
            etat.aideEnPause=false;[self terminerPartie:NO];etat.ecran=E::Titre;etat.baremeScore=2;
            [self rafraichirProgression];[self entreesClavierRelachees];break;
        case A::Pause:
            if(partie.enTrip()){[self pauserTrip];break;}
            etat.ecran=E::Pause;[self entreesClavierRelachees];break;
        case A::Reprendre:
            if([self reprendreOuvertureTrip])break;
            etat.ecran=E::Jeu;break;
        case A::Rejouer:
            if(partie.enTrip()){[self lancerTrip];break;}
            if(etat.routeVoyageV3&&partie.pointVoyageLoot()){
                const bool perdu=etat.ecran==E::Fin;
                [self agir:{A::Menu}];
                [self choisirVoyage:perdu?routevoyage::Action::ReprendreCapsules:routevoyage::Action::RecommencerCapsules];
                break;
            }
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
        case A::Avertissement:reglage=[self choisirAvertissement:c.valeur];break;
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
    etat.attenteTitre=0;
    if(etat.demoTrip){[self accueilTrip];return;}

    if(attract.presentation()){
        [self prendreEnMainDemo]; // clic gauche en démo : prise en main immédiate sans saut
        return;
    }
    if([self gesteAttract])return; // clic principal volontaire : revenir au titre
    menu.effacerFocus();
    [self mettreSouris:e];
    entreeTrip=journal::Cause::Souris;
    if([self clicFinTrip:e]||[self clicSortieTrip])return;
    const auto p=[self convertPoint:e.locationInWindow fromView:nil];
    auto c=menu.presser(p.x,p.y);
    if(c.action!=ui::Action::Aucune){[self agir:c];return;}
    if(etat.ecran==ui::Ecran::Jeu)avance=lance=YES;
}
-(void)mouseUp:(NSEvent*)e{menu.relacher();avance=NO;}
-(void)rightMouseDown:(NSEvent*)e{
    if(etat.demoTrip){[self accueilTrip];return;}
    if(attract.presentation())return;
    if(![self gesteAttract])boost=YES;
}
-(void)rightMouseUp:(NSEvent*)e{
    boost=NO;
}
-(void)keyDown:(NSEvent*)e{
    entreeTrip=journal::Cause::Touche;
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
    auto activerFocus=[&](){
        const auto choix=menu.confirmerFocus(etat.ecran);
        if(choix.action==A::Aucune)return false;
        [self agir:choix];return true;
    };
    [self codeTrip:e];
    // Le premier geste du stick après une flèche repart du neutre,
    // sans reprendre le mouvement laissé en mémoire avant le clavier.
    using F=jeutrip::Fleches;
    const auto fleche=[&](F::Sens sens){
        manetteActive=NO;lisse={};
        if(partie.enTrip())appuisTrip.noter(sens);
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
            else if(partie.enTrip()){} // l'essai n'a pas d'écran titre : le panneau de fin reste
            else etat.ecran=E::Titre;
            break;
        case 36:case 76:
            if(!e.isARepeat&&!activerFocus()&&etat.ecran==E::Titre) [self agir:etat.confirmerVol()];
            break;
        case 49:
            if([self clicSortieTrip])break;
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
            if([self toucheTrip:e])break;
            if([self toucheEssai:e])break;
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
    // L'essai démarre en fenêtre puis passe en plein écran : tant que la
    // première boule attend sur la vitre, le couloir prend le nouveau format.
    else if(partie.enTrip()&&partie.etat().bBallStuck&&partie.etat().Volleys==0&&
            trip::courant().phase==trip::Phase::Sobre&&trip::courant().rates==0&&trip::courant().voyages==0)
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
    [blit generateMipmapsForTexture:orme];[blit endEncoding];
    [self surveillerMips:mip];chargeeTrip=CACurrentMediaTime();
    [mip commit];
    [cartes addObject:orme];
    surfaces[nom]=cartes;
    return cartes;
}
#include "essai/trip/Journal.mm"
#include "essai/trip/Solidite.mm"
-(void)drawInMTKView:(MTKView*)v{
    if(test){[self dessinerImageTrip:v];return;}
    // Une erreur sortie d'ici traverserait macOS et fermerait le jeu sans un mot.
    try{[self dessinerImageTrip:v];}catch(const std::exception& e){[self arreterTrip:e.what()];}
}
-(void)dessinerImageTrip:(MTKView*)v{
    using E=ui::Ecran;
    @autoreleasepool {
        if(finMesurePlanifiee)return;
        // Une image perdue ne ferme plus le jeu : on redessine tout ce qui était gardé et l'on continue.
        if(partie.enTrip()&&(!test||imagetrip::panneEssai())){if(![self reprendreApresPanne])return;}
        else
        if(erreurGPU->load())throw std::runtime_error("La file de rendu Metal a échoué.");
        const bool horsEcran=test;
        auto a=self.bounds.size;
        if(a.width<1||a.height<1)return;
        id<CAMetalDrawable> drawable=nil;
        id<MTLTexture> sortieQA=nil;
        MTLRenderPassDescriptor* pass=nil;
        if(horsEcran){
            unsigned echelle=2;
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
                return;
            }
            sortieQA=drawable.texture;
        }
        if(dispatch_semaphore_wait(fileImages,DISPATCH_TIME_NOW)!=0){
            if(mesureQA)++mesureJeu->filePleine;
            if(auto* c=journal::carnet())++c->s.sautees;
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
        if(partie.enTrip()){[self suivreCadence];[self suivreFlecheTrip];}
        const bool gele=false,verifierDemo=false,verifierEffets=false,verifierFissure=false,verifierRaccord=false;
        constexpr bool volumeMobile=false,conteVolQA=false,defiActif=false,capturesRaccord=false;
        constexpr bool choixTitreQA=false,choixVoyageLootQA=false;
        bool verifierClavier=false,verifierManette=false,manetteCompacte=false;
        bool verifierCroisiere=false;
        if(!partie.enTrip())
        if(!partie.essai())
        if(test&&!defiActif&&!verifierClavier&&!verifierManette&&!gele&&!verifierDemo&&!verifierFissure&&!conteVolQA&&!choixVoyageLootQA&&images==12){
            [self commencer:int(departQA)];
        }
        if(!test&&!defiActif){if(!self.window.isKeyWindow)[self entreesClavierRelachees];[self mettreManette];}
        // Plus de lancement implicite d’un ancien épisode au titre public.
        if(etat.ecran==E::Titre&&!test&&self.window.isKeyWindow)[self avancerTitreTrip:dt];
        const int demoStage=partie.enTrip()?-1:attract.prochain(t,etat.ecran==E::Titre,verifierDemo);
        if(demoStage>=0)[self demarrerAttract:demoStage];
        if(!defiActif&&etat.ecran==E::Jeu&&(!gele
        )){
            reste+=(test&&!attract.presentation())||imagetrip::pasFixe()?1./60.:dt;
            while(reste>=1./120.&&etat.ecran==E::Jeu){
                if(departSonTrip)[self sonnerDepartTrip];
                jeutrip::enConfort()=etat.confort;
                if(etat.demo){
                    const int obstacle=partie.obstructionDemo();
                    if(obstacle){
                        [self gesteAttract];break;
                    }
                }
                FRicocheyInputFrame in{};
                const bool robotDuJeu=!partie.essai()&&!partie.enTrip();
                if(robotDuJeu&&voyagelootui::pilotageAuto(etat.demo,test,verifierManette,choixVoyageLootQA)){
                    if(attract.presentation())
                        in=partie.presentation90()?partie.pilotePresentation90():partie.pilotePresentation();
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
                    if(partie.enTrip()){
                        direction=appuisTrip.lire(direction);
                        if(manetteActive||direction)viseeRelativeTrip=true;
                    }
                    if(manetteActive){
                        lisse=Pad::SmoothStick(lisse,Pad::ShapeStick(brut),1.f/120);
                        in.PaddleX=lisse.X*Pad::MovementGain*sensibilite;
                        in.PaddleY=lisse.Y*Pad::MovementGain*sensibilite;
                    }else if(direction){
                        in.PaddleX=F::x(direction)*sensibilite;
                        in.PaddleY=F::y(direction)*sensibilite;
                    }
                    else if(!partie.enTrip()||!viseeRelativeTrip)
                        Partie::souris(in,position.x,position.y,1,1);
                    in.bAdvance=avance||avanceTouche||manetteAvance;
                    in.bBoost=boost||boostTouche||manetteBoost;
                    in.bLaunch=lance;lance=NO;
                }
                etat.avance=in.bAdvance;etat.boost=in.bBoost;
                const int ancienArcade=partie.ciblesArcade(), ancienneSalle=partie.etat().Stage;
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
                if(partie.enTrip()&&(robotEssai||etat.demoTrip)){in=partie.piloteTrip(etat.demoTrip?jeutrip::RobotPrisme:scenarioTrip);jeutrip::secouer(in,partie.temps());etat.avance=in.bAdvance;etat.boost=false;}
                partie.pas(in);
                // Le son lit l'état du trip à chaque pas, puis les faits du pas.
                if(partie.enTrip()){jeutrip::sonner(partie.jeuTrip());[self journalPas];in.bBoost=false;} // ni vaisseau ni poussée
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

                maxEtincelles=std::max(maxEtincelles,effetsVisuels.nombre());
                for(auto& ev:partie.evenements()) {
                    if(ev.Type==ERicocheySimEvent::GateHit||ev.Type==ERicocheySimEvent::ObstacleHit||ev.Type==ERicocheySimEvent::BumperHit)++impacts;
                }
                reste-=1./120.;
                if(partie.voyageLong()&&!partie.victoire()&&partie.etat().Stage!=ancienneSalle)[self enregistrerPointVoyage];
                if(partieProfil&&dernierStageProfil>=0&&partie.etat().Stage!=dernierStageProfil){
                    const bool ferro=partie.bareme()==ERicocheyBareme::Ferro;
                    auto& records=ferro?profil->recordsFerro:profil->progression;
                    records.RegisterStageClear(partie.etat().Mode,dernierStageProfil,partie.etat().Score);
                    if(ferro&&!profil->sauverRecordsFerro())fprintf(stderr,"Mindball : records FERRO non écrits.\n");
                    dernierStageProfil=partie.etat().Stage;
                    [self rafraichirProgression];[self enregistrerProfil];
                }
                if(etat.demoTrip&&partie.perdu()){[self accueilTrip];break;}
                if(etat.demo){
                    const unsigned dureeDemo=partie.presentation90()?Partie::secondesPresentation90:Partie::secondesPresentation;
                    if(attract.aRendre(t,partie.perdu()||partie.victoire())||
                        (attract.presentation()&&partie.etat().Tick>=120*dureeDemo))
                        [self gesteAttract];
                }else if(partie.victoire()){[self terminerPartie:YES];etat.ecran=E::Victoire;}
                else if(partie.perdu()){
                    [self terminerPartie:NO];etat.ecran=E::Fin;
                    finTrip=CACurrentMediaTime();fonduFinTrip=0.f;
                }
            }
        }
        if(etat.ecran==E::Victoire||etat.ecran==E::Fin){
            // Une photo de fin ne doit pas faire vieillir les effets figés
            // selon le temps réel écoulé depuis la photo précédente.
            if(!imagetrip::vuePose())
            {
                effetsVisuels.avancer(float(dt),etat.confort);
                menu.tempsEffets(float(dt));
            }
            fonduFinTrip=std::min(1.f,fonduFinTrip+float(test?1./60.:dt)/.3f);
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
        self.clearColor=MTLClearColorMake(.002,.003,.008,1);
        auto cmd=[file commandBuffer];
        if(!cmd)throw std::runtime_error("Tampon de commandes Metal indisponible.");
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
        id<MTLTexture> imageFinale=sceneHDR; // ce que lisent le halo, l'étalonnage et le verre des panneaux
        if(enJeu){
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
            if(!sceneHDR||sceneHDR.width!=w||sceneHDR.height!=h){
                auto d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float width:w height:h mipmapped:NO];
                d.storageMode=MTLStorageModePrivate;d.usage=MTLTextureUsageRenderTarget|MTLTextureUsageShaderRead;
                sceneHDR=[self.device newTextureWithDescriptor:d];
                d.width=imagetrip::coteHalo(w);d.height=imagetrip::coteHalo(h);
                d.usage=MTLTextureUsageShaderWrite|MTLTextureUsageShaderRead;
                haloHDR=[self.device newTextureWithDescriptor:d];
                bitume::verifier(sceneHDR&&haloHDR,"Surfaces HDR indisponibles");
                if(echantillons>1){
                    auto multi=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float width:w height:h mipmapped:NO];
                    multi.textureType=MTLTextureType2DMultisample;multi.sampleCount=echantillons;
                    multi.storageMode=MTLStorageModePrivate;multi.usage=MTLTextureUsageRenderTarget;
                    sceneMulti=imagetrip::Cibles::individuelle(self.device,multi);
                    multi.pixelFormat=MTLPixelFormatDepth32Float;
                    sceneMultiZ=imagetrip::Cibles::individuelle(self.device,multi);
                    bitume::verifier(sceneMulti&&sceneMultiZ,"Anticrénelage HDR indisponible");
                }
                sceneZ=sceneVoile=presencesHDR=presencesZ=nil; // refaites à la nouvelle taille au premier besoin
            }
            bool fondu=true,atmosphere=true,repere=true,spectacle=true,condensation=true,galeries=false,lodAtelier=true;
            galeries=partie.essai()!=nullptr;
            if(robotEssai&&!test&&dt>0)ecartsEssai.push_back(dt*1000);
            const fx::Effets* effetsDuMonde=&effetsVisuels;
            bool vueFixe=gele;
            if(etat.demo||vueFixe||etat.ecran==E::Titre)suiviSasMobile={};
            bool activerBaie=true;
            if(test&&[NSProcessInfo.processInfo.environment[@"RICOCHEY_QA_BAIE"] isEqualToString:@"non"]){
                galeries=false;activerBaie=false;
            }
            sceneJeu.construire(partie,a.width,a.height,etat.palette,etat.confort,effetsDuMonde,fondu,atmosphere,
                repere,spectacle,condensation,galeries,lodAtelier,etat.demo||vueFixe||etat.ecran==E::Titre?nullptr:&suiviSasMobile,
                !etat.demo&&!vueFixe&&etat.ecran>=E::Jeu,qualiteBasse,activerBaie);
            // Les objets du trip et les vitres jumelles, avec les formes du jeu.
            const bool astralTrip=imagetrip::astral(partie.enTrip());
            jeutrip::dessiner(sceneJeu,partie);
            jeutrip::viderCouloir(sceneJeu,partie);
            if(montrerNavette){
                sceneJeu.vue.oeil={plan.oeil.x,plan.oeil.y,plan.oeil.z,0.f};
                sceneJeu.vue.projection.z=plan.focale;
            }
            const auto sonVisible=son::phaseMusicale();
            bool vibre=!gele&&sonVisible.audible&&etat.musiqueActive&&etat.musique>0&&
                       etat.ecran==E::Jeu&&(!etat.demo||attract.presentation())&&!etat.confort;
            if(vibre){
                dernierTempsMusical=sonVisible.phaseTemps;
                derniereMesureMusicale=sonVisible.phaseMesure;
            }
            intensiteTempo=etat.confort?0.f:std::lerp(intensiteTempo,vibre?1.f:0.f,float(std::min(1.,dt*8.)));
            // Le décor suit le dernier tampon terminé. La caméra, le
            // HUD et les collisions ne reçoivent jamais cette valeur.
            intensiteBasses=etat.confort?0.f:std::lerp(intensiteBasses,vibre?sonVisible.basses:0.f,
                float(std::min(1.,dt*22.)));
            sceneJeu.reflet.rythme={dernierTempsMusical,derniereMesureMusicale,intensiteTempo,intensiteBasses};
            if(partie.enTrip())jeutrip::accorderCadre(sceneJeu,intensiteBasses,dernierTempsMusical,
                vibre&&!trip::horsJeu(trip::courant())&&partie.jeuTrip().vive<.01f);
            sceneJeu.reflet.pulsation=pulsationVoyage.suivre(sonVisible,float(dt),vibre&&partie.voyageLong());
            if(const auto* m=partie.essai()){
                cristaux.preparer(*m,sceneJeu.vue.oeil,partie.demiRaquette(),
                    etat.ecran==E::Pause?0.f:test?1.f/60.f:float(dt),partie.temps(),
                    dernierTempsMusical,intensiteBasses*intensiteTempo,etat.confort);
                cristaux.envoyer(self.device);
            }

            std::vector<const scene::Dessin*> fondus;
            for(const auto& o:sceneJeu.objets)
                if(o.pose.teinte.w<1.f&&(int(o.pose.centre.w)==scene::Porte||int(o.pose.centre.w)==scene::Obstacle))fondus.push_back(&o);
            std::stable_sort(fondus.begin(),fondus.end(),[](const auto* x,const auto* y){
                const auto prof=[](const scene::Dessin& o){
                    return o.pose.centre.z+(o.porte>=0?.5f*o.pose.angles.w:0.f);
                };
                return prof(*x)>prof(*y);
            });
            poses=unsigned(sceneJeu.objets.size());
            if(dernierStageGPU!=partie.etat().Stage){portesGPU.clear();dernierStageGPU=partie.etat().Stage;}
            const auto lumiere=effetsVisuels.lumiere(etat.confort);
            auto cartes0=[self charger:[NSString stringWithUTF8String:sceneJeu.textures[0].c_str()]];
            auto cartes1=[self charger:[NSString stringWithUTF8String:sceneJeu.textures[1].c_str()]];
            const bool reflets=!sansRefletQA&&!qualiteBasse&&!montrerNavette
                &&imagetrip::refletSol(trip::courant(),etat.confort)
                ;
            const float solY=sceneJeu.vue.monde.y-3.5f;
            const auto rw=std::max<NSUInteger>(1,w/2),rh=std::max<NSUInteger>(1,h/2);
            if(reflets&&(!refletHDR||refletHDR.width!=rw||refletHDR.height!=rh)){
                auto d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float width:rw height:rh mipmapped:YES];
                d.storageMode=MTLStorageModePrivate;d.usage=MTLTextureUsageRenderTarget|MTLTextureUsageShaderRead;
                refletHDR=[self.device newTextureWithDescriptor:d];
                d.pixelFormat=MTLPixelFormatDepth32Float;d.mipmapLevelCount=1;d.usage=MTLTextureUsageRenderTarget;
                refletZ=imagetrip::Cibles::individuelle(self.device,d);
                bitume::verifier(refletHDR&&refletZ,"Surfaces de reflet indisponibles");
            }
            bool reliefActif=true,cockpitActif=true;
            bool eclairageCockpit=true;
            bool optiqueSas=true;
            vitrailvortex::Appui prisme{};
            float doseSas=0.f;
            if(optiqueSas&&collecteVision.dose(effetsVisuels,etat.confort)>.001f){
                prisme=vitrailvortex::appui(partie,sceneJeu);
                if(prisme.porte)doseSas=collecteVision.dose(effetsVisuels,etat.confort);
            }
            const auto familleSas=doseSas>.001f?vitrailvortex::vision(collecteVision.genre):vitrailvortex::Aucune;
            const auto tickVision=partie.etat().Tick;
            float ageVision=tickVision<collecteVision.tickCollecte?0.f:
                float((tickVision-collecteVision.tickCollecte)*FRicocheySimulation::FixedDeltaSeconds);
            bool projectionSol=true;
            const auto illusion=projectionSol?illusionsol::params(collecteVision,
                effetsVisuels,sceneJeu.vue,etat.confort,ageVision):scene::V{};
            struct {scene::V dose;std::array<float,16> sas;} volumeCapsule{};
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
            using FamilleBonus=ERicocheyPowerUpKind;
            const auto capsuleVolume=effetsVisuels.capsuleSon;
            bool premiersReliefs=true;
            using Relief=fx::Effets::Relief;
            int varianteVolume=fx::Effets::reliefCapsule(capsuleVolume,premiersReliefs);
            const bool sculpter=doseCapsule>.001f&&fx::Effets::visionSculptee(capsuleVolume);
            const bool conte=doseCapsule>.001f&&varianteVolume==Relief::Conte;
            const bool prismeFractal=doseCapsule>.001f&&varianteVolume==Relief::Cristaux;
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
            }
            static_assert(sizeof(volumeCapsule)==5*sizeof(scene::V));
            // Vrai choix bleu uniquement : un matériau de paroi, pas un écran HUD.
            bool glyphes=collecteVision.active&&collecteVision.genre==FamilleBonus::RealiteBleue&&
                capsuleVolume==FamilleBonus::RealiteBleue&&doseCapsule>.001f;
            const scene::V matrice{glyphes?doseCapsule:0.f,ageVision,
                dernierTempsMusical,intensiteTempo};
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
                [enc setVertexBytes:&tamponTrip length:sizeof tamponTrip atIndex:10];
                [enc setFragmentBytes:&tamponTrip length:sizeof tamponTrip atIndex:10];
                [enc setFragmentTexture:cartes0[0] atIndex:3];[enc setFragmentTexture:cartes1[0] atIndex:4];
                [enc setFragmentTexture:lumiereHDR atIndex:5];
                [enc setFragmentTexture:reflets&&!miroir?refletHDR:lumiereHDR atIndex:6];
            auto dessiner=[&](const scene::Dessin& o){
                auto cartes=o.secteur?cartes1:cartes0;
                [enc setFragmentTexture:cartes[0] atIndex:0];[enc setFragmentTexture:cartes[1] atIndex:1];[enc setFragmentTexture:cartes[2] atIndex:2];
                const int f=o.forme;
                id<MTLBuffer> sommets=formes[f];
                NSUInteger compte=nb[f];
                if(f==scene::Bloc&&int(o.pose.centre.w)==scene::Obstacle){
                    sommets=blocTrip;compte=blocTrip.length/sizeof(Sommet);
                }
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
                    const float jeu=jeuPorte(o);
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
            int variante=-1;
            for(const auto& o:sceneJeu.objets){
                const int mat=int(o.pose.centre.w);
                if(scene::apresRencontres(mat)||mat==scene::ObjetTrip||o.pose.teinte.w<1.f)continue;
                if(miroir&&(mat==scene::Sol||mat==scene::Cadre))continue;
                // Envol installé : le couloir entier montrerait l'autre monde,
                // pixel pour pixel comme le fond. On ne garde que la boule, la
                // vitre, les objets à prendre, les étincelles et ce fond.
                if(tripEnvolPlein&&mat!=scene::Chrome&&mat!=scene::Cadre&&mat!=scene::Bonus&&
                   mat!=scene::Etincelle&&mat!=scene::FondTrip)continue;
                constexpr bool normal=true;
                const int demandee=normal&&(mat==scene::Obstacle||(variantesMatiere&&mat>=scene::Paroi&&mat<=scene::Porte))?mat:-1;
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
            if(imagetrip::cockpit(partie.enTrip()))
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
                if(tripEnvolPlein)break;
                [enc setRenderPipelineState:miroir?masqueReflet:masqueObstacle];
                [enc setDepthStencilState:profondeur];dessiner(*o);
                if(int(o->pose.centre.w)==scene::Obstacle)[enc setRenderPipelineState:miroir?solideFonduReflet:solideFondu];
                else
                [enc setRenderPipelineState:miroir?refletTransparent:transparent];
                [enc setDepthStencilState:profondeurEgale];dessiner(*o);
            }
            // On se pose dans un trip : là où il n'est pas encore construit, le ciel du vol quitté, par le programme de son lieu.
            if(!miroir&&quitteTrip){
                [enc setRenderPipelineState:quitteTrip];[enc setDepthStencilState:profondeurEgale];
                for(const auto& o:sceneJeu.objets){
                    const int mat=int(o.pose.centre.w);
                    if((mat<=scene::Obstacle||mat==scene::Fer||mat==scene::Ligne||mat==scene::FondTrip)&&o.pose.teinte.w>.004f)dessiner(o);
                }
                [enc setRenderPipelineState:rendu];[enc setDepthStencilState:profondeur];
            }
            if(partie.essai())cristaux.dessiner(enc,miroir);
            if(!miroir){
                // Le cadre de la vitre qui s'efface au sommet d'un trip : comme un obstacle en fondu, sa face visible seule.
                for(const auto& o:sceneJeu.objets)
                    if(int(o.pose.centre.w)==scene::Cadre&&o.pose.teinte.w<1.f&&o.pose.teinte.w>.004f){
                        [enc setRenderPipelineState:masqueObstacle];[enc setDepthStencilState:profondeur];dessiner(o);
                        [enc setRenderPipelineState:o.pose.matiere.x>0.f?cadreVif:transparent];[enc setDepthStencilState:profondeurEgale];dessiner(o);
                    }
                // Les objets des trips (essai/trip/Objets.metal) : profondeur testée et écrite pour que la boule reste devant.
                if(objetTrip)for(const auto& o:sceneJeu.objets)if(int(o.pose.centre.w)==scene::ObjetTrip){
                    [enc setRenderPipelineState:objetTrip];[enc setDepthStencilState:verre];dessiner(o);
                }
                // Le gardien et ce qui flotte vers la vitre (essai/trip/rencontres).
                jeutrip::dessinerRencontres(enc,profondeur,partie,sceneJeu,etat.confort,float(h));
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
                }
                if(prismeFractal){
                    const auto veines=prismefractal::parois(sceneJeu,volumeCapsule.sas,int(volumeCapsule.dose.w),doseCapsule);
                    const int groupes=veines.n;
                    for(int i=0;i<groupes;++i){
                        const auto& p=veines.poses[i];
                        [enc setVertexBuffer:cristauxFractals offset:0 atIndex:0];
                        [enc setVertexBytes:&p length:sizeof p atIndex:1];
                        [enc setFragmentBytes:&p length:sizeof p atIndex:1];
                        [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:nbCristauxFractals];
                    }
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
            rendre(jeuPass,false);
            imageFinale=sceneHDR;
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
            auto c=[cmd computeCommandEncoder];
            [c setComputePipelineState:halo];
            [c setTexture:imageFinale atIndex:0];[c setTexture:haloHDR atIndex:1];
            [c dispatchThreads:MTLSizeMake(haloHDR.width,haloHDR.height,1)
                threadsPerThreadgroup:MTLSizeMake(8,8,1)];
            [c endEncoding];
        }
        id<MTLRenderCommandEncoder> enc=nil; // ouvert après le garde-fou, qui lit l'image finie
        if(enJeu){
            auto onde=sceneJeu.reflet.arcade;
            auto optique=sceneJeu.reflet.optique;
            bool ecran=!montrerNavette;
            unsigned limiteMasques=optiquebilles::maximum;
            bool refraction=true;
            const auto reglage=optiqueecran::construire(sceneJeu,partie,effetsVisuels,etat.confort,
                intensiteTempo,dernierTempsMusical,onde,optique,ecran,limiteMasques,refraction);
            // Le filtre anti-éclairs reste actif sur le fond immobile.
            const float pasGarde=etat.ecran==E::Pause?0.f:
                float((test&&!attract.presentation())||imagetrip::pasFixe()?1./60.:dt);
            gardeTrip.passer(cmd,imageFinale,haloHDR,&reglage,sizeof reglage,imagetrip::film(trip::courant())?nil:sceneZ,sceneJeu,float(sortieQA.width)/float(sortieQA.height),
                pasGarde,images,etat.confort,partie.etat().bBallStuck,imagetrip::film(trip::courant()));
            enc=[cmd renderCommandEncoderWithDescriptor:pass];
            [enc setFragmentBytes:&gardeTrip.u length:sizeof gardeTrip.u atIndex:3];[enc setFragmentTexture:gardeTrip.correction atIndex:2];
            [enc setFragmentTexture:gardeTrip.forces atIndex:3];[enc setFragmentTexture:sceneZ atIndex:4];
            [enc setDepthStencilState:sansProfondeur];[enc setRenderPipelineState:etalonnage];
            [enc setVertexBytes:rect length:sizeof rect atIndex:0];
            [enc setFragmentBytes:&reglage length:sizeof reglage atIndex:1];
            [enc setFragmentTexture:imageFinale atIndex:0];[enc setFragmentTexture:haloHDR atIndex:1];
            [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6];
        }
        if(!enc)enc=[cmd renderCommandEncoderWithDescriptor:pass];
        // Lecteur du réglage macOS, pas une modification système. Le
        // diaphragme FERRO est neutre et opaque en Confort ou en accès.
        bool temoinPlat=false;
        if(test&&panneauPose!=imagetrip::Panneau::Aucun){
            etat.reduireTransparence=panneauPose==imagetrip::Panneau::Opaque;
            temoinPlat=panneauPose==imagetrip::Panneau::Plat;
        }else
        if(images<2||images%60==0)
            etat.reduireTransparence=NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceTransparency;
        const float presence=partie.enTrip()&&etat.ecran==E::Fin?fonduFinTrip*fonduFinTrip*(3.f-2.f*fonduFinTrip):1.f;
        const scene::V ecranTrip{presence,etat.confort?0.f:float(etat.tempsTitre),float(a.width/a.height),
            partie.enTrip()&&etat.ecran==E::Titre?1.f:0.f};
        [enc setFragmentBytes:&ecranTrip length:sizeof ecranTrip atIndex:2];
        if(!sansTableauQA&&!temoinPlat&&verreui::diffusion(etat.ecran>=E::Pause,etat.confort,etat.reduireTransparence)){
            const bool portrait=a.height>a.width;
            const auto panneau=verreui::dialogue(portrait,partie.enTrip()&&etat.ecran==E::Pause,partie.enTrip()&&etat.ecran==E::Fin,partie.enTrip()&&etat.ecran==E::Fin&&trip::courant().matin);
            const auto v=verreui::uniformes(panneau,portrait,float(sortieQA.width),float(sortieQA.height),partie);
            [enc setRenderPipelineState:verrePanneau];[enc setDepthStencilState:sansProfondeur];
            [enc setVertexBytes:v.cadre length:sizeof v.cadre atIndex:0];
            [enc setFragmentBytes:v.cadre length:sizeof v.cadre atIndex:0];
            [enc setFragmentBytes:v.mesure length:sizeof v.mesure atIndex:1];
            [enc setFragmentTexture:imageFinale atIndex:0];
            [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6];
        }
        if(!sansTableauQA){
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
        auto affichage=etat;
        affichage.planExterieurDemo=montrerNavette;
        menu.dessiner(toile.ctx,a.width,a.height,affichage,partie);
        [image replaceRegion:MTLRegionMake2D(0,0,w,h) mipmapLevel:0 withBytes:CGBitmapContextGetData(toile.ctx) bytesPerRow:w*4];
        // La marque est relue après le dessin : ouvrir un écran efface la sélection du clavier.
        affichageTrip=netTrip?image:nil;
        if(netTrip){
            const auto m=menu.marque();
            std::copy(m.begin(),m.end(),marque.end()-m.size());marqueTrip=marque;
        }
        }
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
        if(auto* c=journal::carnet())c->s.processeur(cpuFin-t);
        const bool clip=test&&NSProcessInfo.processInfo.environment[@"RICOCHEY_CLIP"]!=nil;
        const bool clipImage=clip&&images>=12&&images%4==0;
        const bool imageDemo=verifierDemo&&etat.demo&&partie.etat().Tick==40;
        bool imageFx=false;
        int imageRaccord=0;
        bool imageArcade=false,arcadeGagne=false,imageResonance=false,imageEssaim=false,imageCapsule=false;
        NSString* photoVoyage=nil;
        const bool imageFissure=verifierFissure&&!effetsVisuels.fissures.empty();
        NSString* photoClavier=nil;
        unsigned retoursQA=0;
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
        const auto suivi=suiviTrip;
        const unsigned long long numero=images;
        const int marcheDessinee=marcheTrip;
        const bool panne=imagetrip::panneEssai()&&partie.enTrip()&&images%unsigned(imagetrip::panneEssai())==0;
        suivi->envoyee(numero,t,CACurrentMediaTime(),marcheDessinee);
        if(!horsEcran)[drawable addPresentedHandler:^(id<MTLDrawable> montree){suivi->montree(numero,montree.presentedTime);}];
        [cmd addCompletedHandler:^(id<MTLCommandBuffer> fini){
            if(m&&fini.GPUEndTime>fini.GPUStartTime){
                const std::lock_guard garde(m->verrou);
                m->gpu.push_back(1000*(fini.GPUEndTime-fini.GPUStartTime));
            }
            const bool ratee=panne||fini.status==MTLCommandBufferStatusError;
            suivi->finie(numero,CACurrentMediaTime(),!ratee,fini.GPUStartTime,fini.GPUEndTime);
            if(ratee){
                fprintf(stderr,"Metal : %s (image %llu)\n",panne?"panne d'essai":fini.error.localizedDescription.UTF8String,numero);
                controle->store(true);
            }
            dispatch_semaphore_signal(libre);
        }];
        if(!horsEcran)[cmd presentDrawable:drawable];[cmd commit];
        reservationImage.file=nil; // Le rappel de fin de la commande s’en charge.
        if(horsEcran){
            [cmd waitUntilCompleted];
            // Pendant l'essai des pannes, une image ratée ne donne ni photo ni mesure. Sinon, l'arrêt reste immédiat.
            if(imagetrip::panneEssai()&&partie.enTrip()){
                if([self panneHorsEcran:panne commande:cmd]){++images;return;}
            }else
            bitume::verifier(cmd.status==MTLCommandBufferStatusCompleted,"Échec du rendu hors écran");
            gpuEssai.push_back(1000*(cmd.GPUEndTime-cmd.GPUStartTime));cpuEssai.push_back(1000*(cpuFin-t));
            if(pixelsEssai&&!png(pixelsEssai,tex.width,tex.height,stride,photoEssai))fprintf(stderr,"Capture refusée\n");
            photoEssai=nil;
        }
        // Seule une lecture CPU de la texture de capture est bloquante.
        if(pixels||attenteGPU)[cmd waitUntilCompleted];
        if(pixels){
            auto fichier=photoClavier?:photoVoyage?:imageArcade?(arcadeGagne?@"Arcade-Victoire.png":imageResonance?@"Arcade-Résonance.png":imageEssaim?@"Arcade-Essaim.png":imageCapsule?@"Arcade-Capsule.png":images==20?@"Arcade-Entree.png":@"Arcade-Rangée.png"):imageRaccord==1?@"Raccord-Avant.png":imageRaccord==2?@"Raccord-Apres.png":imageFissure?@"Fissure.png":imageFx?@"Impact.png":imageDemo?@"Demo.png":gele?@"Pose-Unreal.png":clipImage?[NSString stringWithFormat:@"Avance-%04u.png",images]:(images==3?@"Menu.png":@"Tunnel.png");
            if(png(pixels,tex.width,tex.height,stride,[dossier stringByAppendingPathComponent:fichier])&&!clipImage)++captures;
        }
        ++images;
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
        if(gele&&!volumeMobile&&images>=(mesureQA?limiteQA:9u)){
            printf("Pose QA ; stage %d ; distance=%.2f ; bille=%.2f ; zoom=%.4f ; %zu x %zu ; objets=%u\n",
                partie.etat().Stage+1,partie.etat().Travel,partie.etat().BallDepth,partie.focale(etat.confort),tex.width,tex.height,poses);
            const bool ok=!dossier||captures==(retoursQA?retoursQA:1u);
            exit(ok?0:4);
        }
        bool attendreArcade=false;
        if(test&&!defiActif&&!volumeMobile&&!verifierDemo&&!attendreArcade&&images>=limiteQA){
            if(verifierFissure){fprintf(stderr,"Fissure QA non détectée.\n");exit(5);}
            fprintf(stdout,"GPU=%s menu=12 images=%u objets=%u pas=%llu impacts=%u audio=%s captures=%u lumières=%u max_étincelles=%u\n",self.device.name.UTF8String,images,poses,(unsigned long long)partie.etat().Tick,impacts,audio?"sortie ouverte":"indisponible",captures,effetsVisuels.generation,maxEtincelles);
            unsigned capturesAttendues=verifierRaccord?4u:verifierEffets?3u:2u;
            bool ok=poses&&partie.etat().Tick>100&&(choixTitreQA|| (verifierRaccord?partie.etat().Stage==int(departQA)+1:impacts>0))&&
                (!dossier||captures==capturesAttendues);
            if(verifierEffets)ok=ok&&effetsVisuels.generation>0&&(etat.confort?maxEtincelles==0:maxEtincelles>0);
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

#include "essai/Bande.hpp"
#include "essai/trip/BandeTrip.hpp"
@interface MindballApp : NSObject<NSApplicationDelegate,NSWindowDelegate>
@property (nonatomic,weak) Jeu* jeu;
@property (nonatomic) BOOL pleinEcranRepondu; // macOS a fini le passage en plein écran, ou l'a refusé
@end
@implementation MindballApp
-(BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication*)app{return YES;}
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
-(void)windowWillEnterFullScreen:(NSNotification*)notification{[self.jeu transitionPleinEcran];}
-(void)windowWillExitFullScreen:(NSNotification*)notification{[self.jeu transitionPleinEcran];}
-(void)windowDidFailToEnterFullScreen:(NSWindow*)window{self.pleinEcranRepondu=YES;[self.jeu pleinEcranEchoue];}
-(void)windowDidEnterFullScreen:(NSNotification*)notification{self.pleinEcranRepondu=YES;[self.jeu pleinEcranReel:YES];}
-(void)windowDidFailToExitFullScreen:(NSWindow*)window{[self.jeu pleinEcranEchoue];}
-(void)windowDidExitFullScreen:(NSNotification*)notification{[self.jeu pleinEcranReel:NO];}
-(void)windowDidResignKey:(NSNotification*)notification{[self.jeu perdrePremierPlan];}
@end
#include "essai/trip/LancementTrip.hpp"

int main(int argc,char** argv){
    @autoreleasepool {
        try {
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
            bool essai=argc>1&&strcmp(argv[1],"--essai")==0;
            if(essai){fprintf(stderr,"Le mode d’essai exige le candidat isolé.\n");return 2;}
            if(argc>1&&strcmp(argv[1],"--verifier-demarrage")==0){
                if(argc!=2)return 2;
                essai=true;
            }
            // Même programme, sans fenêtre, son ni sauvegarde.
            const bool photosEssai=argc>2&&strcmp(argv[1],"--photos")==0;
            if(photosEssai)essai=true;
            if(argc>2&&strcmp(argv[1],"--bande")==0)return bandeTrip(argc-2,argv+2);
            if(argc>2&&strcmp(argv[1],"--bilan")==0)return bilanTrip(argc-2,argv+2);
            const bool mesureEssai=std::getenv("TRIP_CACHEE")!=nullptr; // fenêtre jamais montrée (LancementTrip.hpp) : rien dans le Dock
            // Photos des trips dans des états forcés, hors écran : essai/trip/Poses.mm.
            const bool posesTrip=argc>3&&strcmp(argv[1],"--poses")==0;
            if(posesTrip)essai=true;
            auto app=[NSApplication sharedApplication];
            auto delegue=[MindballApp new];app.delegate=delegue;
            [app setActivationPolicy:essai||mesureEssai?NSApplicationActivationPolicyAccessory:NSApplicationActivationPolicyRegular];
            auto gpu=MTLCreateSystemDefaultDevice();
            bitume::verifier(gpu,"Metal n’a pas trouvé de GPU");
            // Le vrai lancement : une fenêtre noire tout de suite, le jeu dedans dès que les nuanceurs sont prêts.
            if(!essai)return ouvrirTrip(app,delegue,gpu);
            auto vue=[[Jeu alloc] initAvecGPU:gpu test:essai];delegue.jeu=vue;
            if(essai){
                if(posesTrip)return [vue photographierPoses:argc-2 choix:argv+2];
                if(photosEssai)return [vue photographierTrip:argc-2 choix:argv+2];
                if(![vue verifierDemarrage])return 3;
                printf("Démarrage Metal %s, quatre images du titre, sans fenêtre, profil ni audio.\n",gpu.name.UTF8String);
                return 0;
            }
            auto win=[[NSWindow alloc] initWithContentRect:vue.frame styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskResizable|NSWindowStyleMaskMiniaturizable backing:NSBackingStoreBuffered defer:NO];
            auto barre=[NSMenu new];auto application=[NSMenuItem new];[barre addItem:application];
            auto commandes=[NSMenu new];[commandes addItemWithTitle:@"Quitter Ricochey" action:@selector(terminate:) keyEquivalent:@"q"];application.submenu=commandes;app.mainMenu=barre;
            win.delegate=delegue;win.releasedWhenClosed=NO;win.title=@"Ricochey · FERRO";
            win.title=@"Ricochey Essai · Les rebonds qui construisent";
            win.title=@TRIP_NOM;
            win.contentMinSize=NSMakeSize(400,330);win.contentView=vue;[win center];
            if(mesureEssai){
                win.ignoresMouseEvents=YES;[win orderBack:nil];
                [vue mesurerEssai:argc>2?std::atof(argv[2]):20 salle:argc>3?unsigned(std::atoi(argv[3])-1):0];
                [app run];
                app.delegate=nil;
                return 0;
            }
            if(vue.frame.size.height>vue.frame.size.width)[vue dimensionnerFenetre:YES];
            { [win makeKeyAndOrderFront:nil];[win makeFirstResponder:vue]; }
            [vue lancerTrip];
            if(!essai){
                [app activate];
                // Plein écran : macOS réserve alors les cœurs rapides au jeu.
                [win toggleFullScreen:nil];
            }
            [app run];
            app.delegate=nil;
            return 0;
        }catch(const std::exception& e){fprintf(stderr,"Mindball : %s\n",e.what());return 2;}
    }
}
