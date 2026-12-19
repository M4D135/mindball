#import <Cocoa/Cocoa.h>
#import <MetalKit/MetalKit.h>
#import <ImageIO/ImageIO.h>
#include "Menu.hpp"
#include "Scene.hpp"
#include "Son.hpp"
#include "moteur/Toile.hpp"
#include <cstdio>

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
static std::vector<Sommet> sphere(){
    std::vector<Sommet> m;
    for(int y=0;y<16;++y)for(int x=0;x<32;++x)for(int i:{0,1,2,0,2,3}){
        float a=PI*(y+(i>=2))/16.f,b=2*PI*(x+(i==1||i==2))/32.f;
        scene::V n{std::sin(a)*std::cos(b),std::cos(a),std::sin(a)*std::sin(b)};
        m.push_back({{.5f*n.x,.5f*n.y,.5f*n.z},n});
    }
    return m;
}
static void facette(std::vector<Sommet>& m,scene::V a,scene::V b,scene::V c){
    const scene::V u{b.x-a.x,b.y-a.y,b.z-a.z},v{c.x-a.x,c.y-a.y,c.z-a.z};
    const scene::V n{u.y*v.z-u.z*v.y,u.z*v.x-u.x*v.z,u.x*v.y-u.y*v.x};
    if(n.x*n.x+n.y*n.y+n.z*n.z<1e-10)return;
    for(auto p:{a,b,c})m.push_back({p,n});
}
static std::vector<Sommet> maillage(scene::Forme f){
    if(f==scene::Bille)return sphere();
    if(f==scene::Bloc)return cube();
    std::vector<Sommet> m;
    const int n=f==scene::Pyramide||f==scene::Cristal?4:32;
    const float da=2*PI/n;
    auto disque=[&](float a,float h,float r=0.5f){return scene::V{r*std::cos(a),h,r*std::sin(a)};};
    if(f==scene::Anneau||f==scene::Aimant){
        const bool aimant=f==scene::Aimant;
        auto point=[&](int i,int j){
            const float a=aimant?PI*.25f+PI*1.5f*i/n:i*da;
            const float b=PI*.25f+j*PI/4;
            const float r=.36f+.13f*std::cos(b);
            return aimant?disque(a,.65f*std::sin(b),r):scene::V{r*std::cos(a),r*std::sin(a),.12f*std::sin(b)};
        };
        for(int i=0;i<n;++i)for(int j=0;j<8;++j){
            const auto a=point(i,j),b=point(i+1,j),c=point(i+1,j+1),d=point(i,j+1);
            facette(m,a,b,c);facette(m,a,c,d);
        }
        if(aimant)for(int i:{0,n})for(int j=1;j<7;++j)
            facette(m,point(i,0),point(i,j),point(i,j+1));
        return m;
    }
    const float y=f==scene::Cristal?0.f:.5f;
    const float phase=f==scene::Pyramide?PI*.25f:0;
    const float rayon=f==scene::Pyramide?.70710678f:.5f;
    for(int i=0;i<n;++i){
        const float u=phase+i*da,v=u+da;
        const auto a=disque(u,y,rayon),b=disque(v,y,rayon);
        facette(m,{0,y,0},b,a);
        if(f==scene::Cylindre){
            const auto c=disque(u,-.5f),d=disque(v,-.5f);
            facette(m,a,b,d);facette(m,a,d,c);facette(m,{0,-.5f,0},c,d);
        }else{
            facette(m,a,b,{0,-.5f,0});
            if(f==scene::Cristal)facette(m,b,a,{0,.5f,0});
        }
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
static id<MTLRenderPipelineState> programme(id<MTLDevice> gpu,id<MTLLibrary> lib,NSString* vs,NSString* fs,bool melange){
    auto d=[MTLRenderPipelineDescriptor new];
    d.vertexFunction=[lib newFunctionWithName:vs];d.fragmentFunction=[lib newFunctionWithName:fs];
    d.depthAttachmentPixelFormat=MTLPixelFormatDepth32Float;
    auto c=d.colorAttachments[0];c.pixelFormat=bitume::format;c.blendingEnabled=melange;
    c.sourceRGBBlendFactor=MTLBlendFactorOne;c.destinationRGBBlendFactor=MTLBlendFactorOneMinusSourceAlpha;
    c.sourceAlphaBlendFactor=MTLBlendFactorOne;c.destinationAlphaBlendFactor=MTLBlendFactorOneMinusSourceAlpha;
    NSError* error=nil;auto p=[gpu newRenderPipelineStateWithDescriptor:d error:&error];
    if(!p)throw std::runtime_error(error.localizedDescription.UTF8String);
    return p;
}

@interface Jeu : MTKView<MTKViewDelegate>
-(instancetype)initAvecGPU:(id<MTLDevice>)gpu test:(BOOL)test;
@end

@implementation Jeu {
    Partie partie;
    ui::Etat etat;
    ui::Menu menu;
    bitume::Toile toile;
    scene::Scene sceneJeu;
    id<MTLCommandQueue> file;
    id<MTLRenderPipelineState> rendu, transparent, tableau;
    NSMutableDictionary<NSString*,NSArray<id<MTLTexture>>*>* surfaces;
    MTKTextureLoader* chargeur;
    id<MTLDepthStencilState> profondeur, sansProfondeur, verre;
    id<MTLBuffer> formes[scene::Nombre];
    NSUInteger nb[scene::Nombre];
    double ancien,reste;
    BOOL avance,boost,lance,test;
    BOOL audio;
    CGPoint position;
    unsigned images,poses,impacts,captures;
}
-(instancetype)initAvecGPU:(id<MTLDevice>)gpu test:(BOOL)essai{
    if(!(self=[super initWithFrame:NSMakeRect(0,0,1100,690) device:gpu])) return nil;
    test=essai;
    self.delegate=self; self.preferredFramesPerSecond=60;
    if(test)self.framebufferOnly=NO;
    self.colorPixelFormat=bitume::format;self.depthStencilPixelFormat=MTLPixelFormatDepth32Float;
    self.clearColor=MTLClearColorMake(.017,.019,.045,1);self.clearDepth=1;
    file=[gpu newCommandQueue];
    auto jeu=shader(gpu,@"Jeu");
    rendu=programme(gpu,jeu,@"tunnel",@"surface",false);
    transparent=programme(gpu,jeu,@"tunnel",@"surface",true);
    surfaces=[NSMutableDictionary new];chargeur=[[MTKTextureLoader alloc] initWithDevice:gpu];
    tableau=programme(gpu,shader(gpu,@"Composition"),@"tableau",@"pixel",true);
    auto d=[MTLDepthStencilDescriptor new];
    sansProfondeur=[gpu newDepthStencilStateWithDescriptor:d];d.depthCompareFunction=MTLCompareFunctionLess;
    verre=[gpu newDepthStencilStateWithDescriptor:d]; d.depthWriteEnabled=YES;
    profondeur=[gpu newDepthStencilStateWithDescriptor:d];
    for(int i=0;i<scene::Nombre;++i){auto m=maillage(scene::Forme(i));nb[i]=m.size();formes[i]=[gpu newBufferWithBytes:m.data() length:m.size()*sizeof(Sommet) options:MTLResourceStorageModeShared];}
    position=CGPointMake(.5,.5);
    audio=son::ouvrir();
    son::volumes(etat.effets/100.f,etat.musique/100.f);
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
}
-(void)mouseMoved:(NSEvent*)e{[self mettreSouris:e];}
-(void)mouseDragged:(NSEvent*)e{[self mettreSouris:e];}
-(void)commencer:(int)stage {
    if(!test && !etat.disponible())return;
    if(!partie.demarrer(ERicocheyRunMode(etat.mode),stage,etat.difficulte))return;
    partie.fenetre(self.bounds.size.width,self.bounds.size.height);
    avance=boost=lance=NO;etat.ecran=ui::Ecran::Jeu;reste=0;
    son::lancer();
}
-(void)agir:(ui::Clic)c{
    using A=ui::Action;using E=ui::Ecran;
    if(c.action==A::Aucune)return;
    son::interface(ERicocheyStinger::UiClick);
    switch(c.action){
        case A::Mode:etat.mode=c.valeur;break;
        case A::Jouer:[self commencer:0];break;
        case A::CarteJouer:[self commencer:c.valeur];break;
        case A::Carte:etat.ecran=E::Carte;break;
        case A::Options:etat.ecran=E::Options;break;
        case A::Aide:etat.ecran=E::Aide;break;
        case A::Retour:case A::Menu:etat.ecran=E::Titre;avance=boost=lance=NO;break;
        case A::Pause:etat.ecran=E::Pause;avance=boost=lance=NO;break;
        case A::Reprendre:etat.ecran=E::Jeu;break;
        case A::Rejouer:[self commencer:0];break;
        case A::Difficulte:etat.difficulte=c.valeur;break;
        case A::Effets:etat.effets=c.valeur;break;
        case A::Musique:etat.musique=c.valeur;break;
        case A::Confort:etat.confort=!etat.confort;break;
        case A::Palette:etat.palette=!etat.palette;break;
        case A::GrandHUD:etat.grandHUD=!etat.grandHUD;break;
        case A::Langue:etat.langue=c.valeur;break;
        case A::PleinEcran:[self.window toggleFullScreen:nil];break;
        case A::Orientation:{
            auto s=self.bounds.size;[self.window setContentSize:NSMakeSize(s.height,s.width)];break;
        }
        default:break;
    }
    son::volumes(etat.effets/100.f,etat.musique/100.f);
}
-(void)mouseDown:(NSEvent*)e{
    [self mettreSouris:e];
    const auto p=[self convertPoint:e.locationInWindow fromView:nil];
    auto c=menu.clic(p.x,p.y);
    if(c.action!=ui::Action::Aucune){[self agir:c];return;}
    if(etat.ecran==ui::Ecran::Jeu)avance=lance=YES;
}
-(void)mouseUp:(NSEvent*)e{avance=NO;}
-(void)rightMouseDown:(NSEvent*)e{boost=YES;}
-(void)rightMouseUp:(NSEvent*)e{boost=NO;}
-(void)keyDown:(NSEvent*)e{
    using E=ui::Ecran;
    switch(e.keyCode){
        case 53:
            if(etat.ecran==E::Jeu) [self agir:{ui::Action::Pause}];
            else if(etat.ecran==E::Pause) [self agir:{ui::Action::Reprendre}];
            else etat.ecran=E::Titre;
            break;
        case 36:if(etat.ecran==E::Titre) [self commencer:0];break;
        case 49:if(etat.ecran==E::Jeu){avance=YES;if(!e.isARepeat)lance=YES;}break;
        default: {
            auto k=e.charactersIgnoringModifiers.lowercaseString;
            if([k isEqualToString:@"q"]&&etat.ecran==E::Jeu){avance=YES;if(!e.isARepeat)lance=YES;}
            else if([k isEqualToString:@"s"]&&etat.ecran==E::Jeu)boost=YES;
            else if([k isEqualToString:@"d"]&&!e.isARepeat)[self agir:{ui::Action::Orientation}];
            else [super keyDown:e];break;
        }
    }
}
-(void)keyUp:(NSEvent*)e{
    auto k=e.charactersIgnoringModifiers.lowercaseString;
    if(e.keyCode==49||[k isEqualToString:@"q"])avance=NO;
    else if([k isEqualToString:@"s"])boost=NO;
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
            MTKTextureLoaderOptionSRGB:@NO,MTKTextureLoaderOptionGenerateMipmaps:@YES} error:nil];
        bitume::verifier(texture!=nil,"Texture illisible : "+std::string(fichier.UTF8String));
        [cartes addObject:texture];
    }
    surfaces[nom]=cartes;
    return cartes;
}
-(void)drawInMTKView:(MTKView*)v{
    using E=ui::Ecran;
    @autoreleasepool {
        auto drawable=self.currentDrawable;
        auto pass=self.currentRenderPassDescriptor;
        if(!pass||!drawable)return;
        auto a=self.bounds.size;
        if(a.width<1||a.height<1)return;
        auto t=CACurrentMediaTime();
        const double dt=ancien?std::min(t-ancien,.1):0;ancien=t;
        if(test&&images==12)[self commencer:0];
        if(etat.ecran==E::Jeu){
            reste+=test?1./60.:dt;
            while(reste>=1./120.&&etat.ecran==E::Jeu){
                FRicocheyInputFrame in{};
                if(test)in=partie.pilote();
                else {Partie::souris(in,position.x,position.y,1,1);in.bAdvance=avance;in.bBoost=boost;in.bLaunch=lance;lance=NO;}
                etat.avance=in.bAdvance;etat.boost=in.bBoost;
                partie.pas(in);menu.pas(partie);son::pas(partie,in.bBoost);
                for(auto& ev:partie.evenements()) {
                    if(ev.Type==ERicocheySimEvent::GateHit||ev.Type==ERicocheySimEvent::ObstacleHit||ev.Type==ERicocheySimEvent::BumperHit)++impacts;
                }
                reste-=1./120.;
                if(partie.victoire())etat.ecran=E::Victoire;
                else if(partie.perdu())etat.ecran=E::Fin;
            }
        }
        son::ambiance(etat.ecran==E::Jeu,boost,partie.etat().Lives);
        self.clearColor=MTLClearColorMake(.017,.019,.045,1);
        auto cmd=[file commandBuffer];
        auto enc=[cmd renderCommandEncoderWithDescriptor:pass];
        if(etat.ecran>=E::Jeu){
            sceneJeu.construire(partie,a.width,a.height,etat.palette,etat.confort);
            poses=unsigned(sceneJeu.objets.size());
            [enc setRenderPipelineState:rendu];[enc setDepthStencilState:profondeur];
            [enc setVertexBytes:&sceneJeu.vue length:sizeof sceneJeu.vue atIndex:2];
            [enc setFragmentBytes:&sceneJeu.vue length:sizeof sceneJeu.vue atIndex:2];
            auto cartes0=[self charger:[NSString stringWithUTF8String:sceneJeu.textures[0].c_str()]];
            auto cartes1=[self charger:[NSString stringWithUTF8String:sceneJeu.textures[1].c_str()]];
            for(bool vitre:{false,true}){
            [enc setRenderPipelineState:vitre?transparent:rendu];[enc setDepthStencilState:vitre?verre:profondeur];
            for(const auto& o:sceneJeu.objets){
                if((int(o.pose.centre.w)==scene::Verre)!=vitre)continue;
                auto cartes=o.secteur?cartes1:cartes0;
                [enc setFragmentTexture:cartes[0] atIndex:0];[enc setFragmentTexture:cartes[1] atIndex:1];
                const int f=o.forme;
                [enc setVertexBuffer:formes[f] offset:0 atIndex:0];
                [enc setVertexBytes:&o.pose length:sizeof o.pose atIndex:1];
                [enc setFragmentBytes:&o.pose length:sizeof o.pose atIndex:1];
                [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:nb[f]];
            }}
        }
        const int w=int(std::max(1.,std::round(a.width))), h=int(std::max(1.,std::round(a.height)));
        auto image=toile.ouvrir(self.device,w,h,1);
        menu.dessiner(toile.ctx,a.width,a.height,etat,partie);
        [image replaceRegion:MTLRegionMake2D(0,0,w,h) mipmapLevel:0 withBytes:CGBitmapContextGetData(toile.ctx) bytesPerRow:w*4];
        [enc setRenderPipelineState:tableau];[enc setDepthStencilState:sansProfondeur];
        const float rect[4]={0,0,1,1};[enc setVertexBytes:rect length:sizeof rect atIndex:0];
        [enc setFragmentTexture:image atIndex:0];
        [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6];
        [enc endEncoding];
        NSString* dossier=NSProcessInfo.processInfo.environment[@"RICOCHEY_CAPTURES"];
        id<MTLBuffer> pixels=nil;
        const auto tex=drawable.texture;
        const NSUInteger stride=(tex.width*4+255)&~NSUInteger(255);
        const bool clip=test&&NSProcessInfo.processInfo.environment[@"RICOCHEY_CLIP"]!=nil;
        const bool clipImage=clip&&images>=12&&images%4==0;
        if(test&&dossier&&(images==3||images==170||clipImage)){
            pixels=[self.device newBufferWithLength:stride*tex.height options:MTLResourceStorageModeShared];
            auto b=[cmd blitCommandEncoder];
            [b copyFromTexture:tex sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0,0,0)
                sourceSize:MTLSizeMake(tex.width,tex.height,1) toBuffer:pixels destinationOffset:0
                destinationBytesPerRow:stride destinationBytesPerImage:stride*tex.height];
            [b endEncoding];
        }
        [cmd presentDrawable:drawable];[cmd commit];
        [cmd waitUntilCompleted];
        if(cmd.status==MTLCommandBufferStatusError)throw std::runtime_error(cmd.error.localizedDescription.UTF8String);
        if(pixels){
            auto fichier=clipImage?[NSString stringWithFormat:@"Avance-%04u.png",images]:(images==3?@"Menu.png":@"Tunnel.png");
            if(png(pixels,tex.width,tex.height,stride,[dossier stringByAppendingPathComponent:fichier])&&!clipImage)++captures;
        }
        ++images;
        if(test&&images>=240){
            fprintf(stdout,"GPU=%s menu=12 images=%u objets=%u pas=%llu impacts=%u audio=%s captures=%u\n",self.device.name.UTF8String,images,poses,(unsigned long long)partie.etat().Tick,impacts,audio?"sortie ouverte":"indisponible",captures);
            fflush(stdout);exit(poses&&partie.etat().Tick>100&&impacts&&(!dossier||captures==2)?0:3);
        }
    }
}
@end

@interface RicocheyApp : NSObject<NSApplicationDelegate>
@end
@implementation RicocheyApp
-(BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication*)app{return YES;}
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
            auto vue=[[Jeu alloc] initAvecGPU:gpu test:essai];
            auto win=[[NSWindow alloc] initWithContentRect:vue.frame styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskResizable|NSWindowStyleMaskMiniaturizable backing:NSBackingStoreBuffered defer:NO];
            auto barre=[NSMenu new];auto application=[NSMenuItem new];[barre addItem:application];
            auto commandes=[NSMenu new];[commandes addItemWithTitle:@"Quitter Ricochey" action:@selector(terminate:) keyEquivalent:@"q"];application.submenu=commandes;app.mainMenu=barre;
            win.releasedWhenClosed=NO;win.title=@"Ricochey · FERRO";
            win.contentMinSize=NSMakeSize(400,330);win.contentView=vue;[win center];
            [win makeKeyAndOrderFront:nil];[win makeFirstResponder:vue];
            if(!essai)[app activate];
            [app run];
            app.delegate=nil;
            return 0;
        }catch(const std::exception& e){fprintf(stderr,"Ricochey: %s\n",e.what());return 2;}
    }
}
