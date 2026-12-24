#pragma once
// Dessin de l'essai : cristaux, éclats, boule teintée, trajet annoncé.
// S'insère entre les objets opaques du jeu et ses transparences.
#include "Semis.hpp"

namespace essai {
using scene::V;
class Cristaux {
    struct Instance {V centre,demi,origine,vie,divers;};
    struct Image {V boule,teinteBoule,vitre,temps;std::array<V,5> teintes;};
    struct Coin {V coin,normale;};
    struct Trait {V a,b,teinte;};
    struct Repere {V centre,teinte,forme;};
    static constexpr int nx=6,ny=3,tampons=3;
    static constexpr float largeur=2*422.f/nx,hauteur=2*220.f/ny,profondeurCase=200.f;

    id<MTLRenderPipelineState> cristal[2]{},eclat[2]{},boule[2]{},trait=nil,repere=nil;
    id<MTLDepthStencilState> ecrire=nil,lire=nil,derriere=nil;
    id<MTLBuffer> maille=nil,sphere=nil,lots[tampons]{};
    NSUInteger sommets=0,sommetsSphere=0;
    int courant=0;
    Image image{};
    std::vector<Instance> entiers,brises;
    std::vector<Trait> traits;
    std::vector<Repere> reperes;
    bool bouleVue=false,bouleCachee=false;
    // Bords animés : une matière rejointe s'étend au lieu de sauter.
    struct Bords {std::array<float,6> v{};bool vus=false,avant=false;};
    std::vector<Bords> bords;
    std::vector<uint8_t> couleurs,jeunes;
    unsigned salle=~0u;
    int profondeurGrille=0;

    static std::vector<Coin> taille(){
        // Six faces, douze biseaux, huit coins. Le quatrième nombre de `coin`
        // dit quelle face garde son plan ; celui de `normale`, quelles faces
        // doivent être libres pour que la pièce existe.
        std::vector<Coin> m;
        const auto coin=[](int face,float a,float b){
            const int k=face/2;float p[3];
            p[k]=face&1?1.f:-1.f;p[(k+1)%3]=a;p[(k+2)%3]=b;
            return V{p[0],p[1],p[2],float(face)};
        };
        const auto bit=[](int axe,float s){return 1u<<(2*axe+(s>0?1:0));};
        for(int f=0;f<6;++f){
            const int k=f/2;const float s=f&1?1.f:-1.f;
            float n[3]{};n[k]=s;
            const V normale{n[0],n[1],n[2],float(bit(k,s))};
            const V q[4]={coin(f,-1,-1),coin(f,1,-1),coin(f,1,1),coin(f,-1,1)};
            for(int i:{0,1,2,0,2,3})m.push_back({q[i],normale});
        }
        for(int k=0;k<3;++k){
            const int a=(k+1)%3,b=(k+2)%3;
            for(float sa:{-1.f,1.f})for(float sb:{-1.f,1.f}){
                float n[3]{};n[a]=sa;n[b]=sb;
                const V normale{n[0],n[1],n[2],float(bit(a,sa)|bit(b,sb))};
                const auto pointe=[&](int face,float long_){
                    float p[3];p[k]=long_;p[a]=sa;p[b]=sb;
                    return V{p[0],p[1],p[2],float(2*face+((face==a?sa:sb)>0?1:0))};
                };
                const V q[4]={pointe(a,-1),pointe(a,1),pointe(b,1),pointe(b,-1)};
                for(int i:{0,1,2,0,2,3})m.push_back({q[i],normale});
            }
        }
        for(float x:{-1.f,1.f})for(float y:{-1.f,1.f})for(float z:{-1.f,1.f}){
            const V normale{x,y,z,float(bit(0,x)|bit(1,y)|bit(2,z))};
            m.push_back({{x,y,z,float(x>0?1:0)},normale});
            m.push_back({{x,y,z,float(y>0?3:2)},normale});
            m.push_back({{x,y,z,float(z>0?5:4)},normale});
        }
        return m;
    }
    int indice(int x,int y,int z) const {return x+nx*(y+ny*z);}
    int couleur(int x,int y,int z) const {
        if(x<0||x>=nx||y<0||y>=ny||z<0||z>=profondeurGrille)return 0;
        return couleurs[size_t(indice(x,y,z))];
    }
    static bool traverse(const V& a,const V& b,const std::array<float,3>& bas,const std::array<float,3>& haut,float marge){
        float t0=0,t1=1;
        const float p[3]{a.x,a.y,a.z},d[3]{b.x-a.x,b.y-a.y,b.z-a.z};
        for(int k=0;k<3;++k){
            const float lo=bas[k]-marge,hi=haut[k]+marge;
            if(std::abs(d[k])<1e-4f){if(p[k]<lo||p[k]>hi)return false;continue;}
            float u=(lo-p[k])/d[k],v=(hi-p[k])/d[k];if(u>v)std::swap(u,v);
            t0=std::max(t0,u);t1=std::min(t1,v);if(t0>t1)return false;
        }
        return true;
    }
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
        const auto m=taille();sommets=m.size();
        maille=[gpu newBufferWithBytes:m.data() length:m.size()*sizeof(Coin) options:MTLResourceStorageModeShared];
        sphere=bille;sommetsSphere=nbBille;
    }
    size_t nombre() const {return entiers.size();}
    size_t eclats() const {return brises.size();}
    size_t portions() const {return traits.size();}

    void preparer(const Moteur& m,const V& oeil,float demiVitre,float dt,double temps,
                  float phase,float basses,bool confort){
        const auto& e=m.etat();
        const auto vus=m.cristaux();
        entiers.clear();brises.clear();traits.clear();reperes.clear();
        // Grille des couleurs présentes, celles qui vont éclater comprises.
        int fin=1;
        for(size_t i=0;i<vus.n;++i)fin=std::max(fin,int(vus.p[i].cellule[2])+1);
        std::vector<SemisCristal> tous(vus.p,vus.p+vus.n);
        const auto loin=m.horizon();
        for(size_t i=0;i<loin.n;++i)fin=std::max(fin,int(loin.p[i].cellule[2])+1);
        tous.insert(tous.end(),loin.p,loin.p+loin.n);
        profondeurGrille=fin;
        const size_t cases=size_t(nx*ny*fin);
        couleurs.assign(cases,0);jeunes.assign(cases,0);
        if(salle!=e.salle){bords.clear();salle=e.salle;}
        if(bords.size()<cases)bords.resize(cases);
        for(auto& b:bords){b.avant=b.vus;b.vus=false;}
        for(const auto& c:tous)if(c.eclat<=0){
            const auto i=size_t(indice(c.cellule[0],c.cellule[1],c.cellule[2]));
            couleurs[i]=c.couleur;jeunes[i]=c.age<.34f;
        }
        const float suivre=1.f-std::exp(-dt*17.f);
        const float avancee=recul;
        for(const auto& c:tous){
            const int x=c.cellule[0],y=c.cellule[1],z=c.cellule[2];
            const uint32_t graine=uint32_t(x*73856093)^uint32_t(y*19349663)^uint32_t(z*83492791);
            const float hasard=float(graine%9973u)/9973.f;
            Instance g{};
            std::array<float,6> b{c.min[0],c.max[0],c.min[1],c.max[1],c.min[2],c.max[2]};
            if(c.eclat>0){
                if(c.eclat>=1)continue;
                g.centre={(b[0]+b[1])*.5f,(b[2]+b[3])*.5f,(b[4]+b[5])*.5f+avancee,float(c.couleur)};
                g.demi={(b[1]-b[0])*.5f,(b[3]-b[2])*.5f,(b[5]-b[4])*.5f,0};
                g.origine={c.origine[0],c.origine[1],c.origine[2]+avancee,c.eclat};
                g.vie={9,0,2,1};g.divers={hasard,0,0,0};
                if(g.centre.z>oeil.z)brises.push_back(g);
                continue;
            }
            auto& bord=bords[size_t(indice(x,y,z))];
            if(!bord.avant)bord.v=b;
            else for(int k=0;k<6;++k)bord.v[k]+=(b[k]-bord.v[k])*suivre;
            bord.vus=true;b=bord.v;
            if(b[5]+avancee<oeil.z+30.f||b[4]>oeil.z+9800.f)continue;
            unsigned caches=0,joints=0;
            const bool jeune=c.age<.34f;
            for(int k=0;k<3;++k)for(int s=0;s<2;++s){
                int q[3]{x,y,z};q[k]+=s?1:-1;
                const unsigned bit=1u<<(2*k+s);
                const bool paroi=(k==0&&(q[0]<0||q[0]>=nx))||(k==1&&(q[1]<0||q[1]>=ny));
                if(jeune){
                    // Tant qu'il sort, seule sa base est cachée.
                    if(k==c.axe&&(s?1:-1)==-c.sens)caches|=bit;
                    continue;
                }
                if(paroi){caches|=bit;continue;}
                const int autre=couleur(q[0],q[1],q[2]);
                if(!autre)continue;
                if(!jeunes[size_t(indice(q[0],q[1],q[2]))])caches|=bit;
                if(autre!=c.couleur)joints|=bit;
            }
            g.centre={(b[0]+b[1])*.5f,(b[2]+b[3])*.5f,(b[4]+b[5])*.5f+avancee,float(c.couleur)};
            g.demi={(b[1]-b[0])*.5f,(b[3]-b[2])*.5f,(b[5]-b[4])*.5f,float(caches)};
            g.vie={c.age,c.note,float(c.axe),float(c.sens)};
            g.divers={hasard,0,float(joints),9.f};
            entiers.push_back(g);
        }
        const auto bo=m.boule();
        const auto t=teinte(e.boule_couleur);
        bouleVue=e.presence!=0;
        image.boule={bo[0],bo[1],bo[2],bouleVue?1.f:0.f};
        image.teinteBoule={t.r,t.g,t.b,e.phase==SemisService?.55f:1.05f};
        image.vitre={e.vitre[0],e.vitre[1],e.distance,demiVitre};
        image.temps={float(std::fmod(temps,3600.)),phase,basses,confort?1.f:0.f};
        for(int i=0;i<5;++i){const auto c=teinte(i);image.teintes[size_t(i)]={c.r,c.g,c.b,1};}
        annoncer(m,avancee);
        // Du plus loin au plus près, en cases depuis l'œil : ordre exact
        // pour des boîtes rangées sur une même grille.
        const auto rang=[&](const Instance& i){
            return std::abs(i.centre.x-oeil.x)/largeur+std::abs(i.centre.y-oeil.y)/hauteur+(i.centre.z-oeil.z)/profondeurCase;
        };
        std::sort(entiers.begin(),entiers.end(),[&](const auto& a,const auto& b){return rang(a)>rang(b);});
        // La boule reste lisible quand une matière passe devant elle.
        bouleCachee=false;
        if(bouleVue)for(const auto& i:entiers){
            if(i.centre.z-i.demi.z>=image.boule.z)continue;
            if(traverse({oeil.x,oeil.y,e.distance+30.f,0},image.boule,
                {i.centre.x-i.demi.x,i.centre.y-i.demi.y,i.centre.z-i.demi.z},
                {i.centre.x+i.demi.x,i.centre.y+i.demi.y,i.centre.z+i.demi.z},20.f)){bouleCachee=true;break;}
        }
        // Les deux couleurs suivantes, posées sur le cadre de la vitre.
        if(!m.fini())for(int k=0;k<2;++k){
            Instance g{};
            const float a=k?10.f:14.5f;
            g.centre={e.vitre[0]+demiVitre-16.f-float(k)*31.f,e.vitre[1]-demiVitre-a-1.f,e.distance+a+2.f,float(e.file[k+1])};
            g.demi={a,a,a,0};
            g.vie={9,.42f,2,-1};g.divers={.37f+.21f*float(k),0,0,3.f};
            entiers.push_back(g);
        }
    }
    void envoyer(id<MTLDevice> gpu){
        courant=(courant+1)%tampons;
        const size_t taille=(entiers.size()+brises.size()+1)*sizeof(Instance);
        auto& lot=lots[courant];
        if(!lot||lot.length<taille)
            lot=[gpu newBufferWithLength:std::max<size_t>(taille*3/2,512*sizeof(Instance)) options:MTLResourceStorageModeShared];
        auto* p=static_cast<Instance*>(lot.contents);
        std::copy(entiers.begin(),entiers.end(),p);
        std::copy(brises.begin(),brises.end(),p+entiers.size());
    }
    void dessiner(id<MTLRenderCommandEncoder> enc,bool miroir) const {
        const int i=miroir?1:0;
        float cachee=0;
        [enc setVertexBytes:&image length:sizeof image atIndex:10];
        [enc setFragmentBytes:&image length:sizeof image atIndex:10];
        const auto teindre=[&](id<MTLDepthStencilState> z){
            [enc setRenderPipelineState:boule[i]];[enc setDepthStencilState:z];
            [enc setVertexBuffer:sphere offset:0 atIndex:0];
            [enc setFragmentBytes:&cachee length:sizeof cachee atIndex:11];
            [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:sommetsSphere];
        };
        if(bouleVue)teindre(lire);
        if(!entiers.empty()){
            [enc setRenderPipelineState:cristal[i]];[enc setDepthStencilState:ecrire];
            [enc setVertexBuffer:maille offset:0 atIndex:0];
            [enc setVertexBuffer:lots[courant] offset:0 atIndex:1];
            [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:sommets instanceCount:entiers.size()];
        }
        if(!brises.empty()){
            [enc setRenderPipelineState:eclat[i]];[enc setDepthStencilState:ecrire];
            [enc setVertexBuffer:maille offset:0 atIndex:0];
            [enc setVertexBuffer:lots[courant] offset:entiers.size()*sizeof(Instance) atIndex:1];
            [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:sommets instanceCount:brises.size()*18];
        }
        if(miroir)return;
        if(bouleVue&&bouleCachee){cachee=1;teindre(derriere);}
        for(const bool cache:{true,false}){
            const float part=cache?.30f:1.f;
            [enc setFragmentBytes:&part length:sizeof part atIndex:11];
            [enc setDepthStencilState:cache?derriere:lire];
            if(!traits.empty()){
                [enc setRenderPipelineState:trait];
                [enc setVertexBytes:traits.data() length:traits.size()*sizeof(Trait) atIndex:1];
                [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6 instanceCount:traits.size()];
            }
            if(!reperes.empty()){
                [enc setRenderPipelineState:repere];
                [enc setVertexBytes:reperes.data() length:reperes.size()*sizeof(Repere) atIndex:1];
                [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6 instanceCount:reperes.size()];
            }
        }
    }
private:
    void annoncer(const Moteur& m,float avancee){
        const auto& e=m.etat();
        const auto a=m.arrivee();
        // Sans aide, le jeu montre seulement où la boule revient.
        const bool vol=e.phase==SemisVol&&a.vue;
        const float retour=e.vitesse[2]<0?1.f:.42f;
        const auto suivante=teinte(e.file[0]);
        if(vol){
            const float pres=std::clamp(1.f-a.delai/1.5f,0.f,1.f);
            reperes.push_back({{a.p[0],a.p[1],e.distance+10.f,43.f},
                {suivante.r,suivante.g,suivante.b,(.26f+.74f*pres)*retour},{0,std::clamp(a.delai/1.1f,0.f,1.f),0,0}});
        }
        if(!m.aide||(e.phase!=SemisVol&&e.phase!=SemisService))return;
        const auto p=m.prevision(m.aide);
        if(p.n<2)return;
        const float force=e.phase==SemisService?.95f:std::clamp(1.25f-p.delai*.55f,.30f,1.f)*(retour>.9f?1.f:.55f);
        const auto c=teinte(p.p[0].couleur);
        float s=0;
        for(size_t i=0;i+1<p.n;++i){
            const auto& u=p.p[i];const auto& v=p.p[i+1];
            const float fondu=1.f-.24f*float(i);
            Trait t{{u.p[0],u.p[1],u.p[2]+avancee,5.2f-.7f*float(i)},{v.p[0],v.p[1],v.p[2]+avancee,s},
                    {c.r,c.g,c.b,force*fondu}};
            traits.push_back(t);
            s+=std::hypot(v.p[0]-u.p[0],v.p[1]-u.p[1],v.p[2]-u.p[2]);
            const float genre=v.genre==1?1.f:v.genre==2?2.f:v.genre==4?3.f:-1.f;
            if(genre>0)reperes.push_back({{v.p[0],v.p[1],v.p[2]+avancee,genre==3?64.f:genre==2?40.f:30.f},
                {c.r,c.g,c.b,force*fondu*1.1f},{genre,0,0,0}});
            if(v.genre==2)allumer(u,v,force);
        }
    }
    // Les cristaux que le prochain passage brisera s'éclairent.
    void allumer(const SemisEtape& avant,const SemisEtape& choc,float force){
        const float d[3]{choc.p[0]-avant.p[0],choc.p[1]-avant.p[1],choc.p[2]-avant.p[2]};
        const float n=std::max(1.f,std::hypot(d[0],d[1],d[2]));
        const float q[3]{choc.p[0]+d[0]/n*6.f,choc.p[1]+d[1]/n*6.f,choc.p[2]+d[2]/n*6.f};
        const int x=int(std::floor(q[0]/largeur+nx*.5f)),y=int(std::floor(q[1]/hauteur+ny*.5f)),z=int(std::floor(q[2]/profondeurCase));
        if(couleur(x,y,z)!=choc.couleur)return;
        std::vector<uint8_t> vu(couleurs.size(),0);
        std::vector<std::array<int,3>> file{{x,y,z}};
        vu[size_t(indice(x,y,z))]=1;
        for(size_t i=0;i<file.size();++i)for(int k=0;k<6;++k){
            auto c=file[i];c[size_t(k/2)]+=k&1?1:-1;
            if(couleur(c[0],c[1],c[2])!=choc.couleur||vu[size_t(indice(c[0],c[1],c[2]))])continue;
            vu[size_t(indice(c[0],c[1],c[2]))]=1;file.push_back(c);
        }
        for(auto& i:entiers){
            const int a=int(std::floor(i.centre.x/largeur+nx*.5f)),b=int(std::floor(i.centre.y/hauteur+ny*.5f)),
                      c=int(std::floor((i.centre.z-recul)/profondeurCase));
            if(a>=0&&a<nx&&b>=0&&b<ny&&c>=0&&c<profondeurGrille&&vu[size_t(indice(a,b,c))])i.divers.y=std::max(i.divers.y,force);
        }
    }
};
}
