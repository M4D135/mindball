// eclairs.hpp : contrôle des éclairs (risque d'épilepsie photosensible) sur un film de 60 images par seconde. Inclus par mesurer.mm.
//
// LA RÈGLE APPLIQUÉE : WCAG 2.3.1 « pas plus de trois éclairs, ou sous le seuil », écrite de mémoire, sans réseau.
//  1. Luminance relative : L = 0,2126 R + 0,7152 G + 0,0722 B, R, G et B linéaires (sRGB défait) ; 1 = la pleine lumière de l'écran.
//  2. Éclair (seuil général) : deux changements opposés d'au moins 0,10 de L, l'état sombre de chacun étant sous 0,80.
//  3. Éclair rouge : deux changements opposés où intervient un rouge saturé, R/(R+V+B) >= 0,8 en valeurs linéaires. On compte selon les
//     deux écritures de la règle et on garde la plus sévère : (R-V-B) x 320 change de plus de 20 (WCAG 2.0 et 2.1, négatif compté 0) ;
//     ou l'écart entre les deux états passe 0,2 dans le diagramme u'v' de 1976 (WCAG 2.2).
//  4. Limite : pas plus de trois éclairs dans une seconde, quelle qu'elle soit. Trois éclairs = six changements ; au septième, c'est non.
//  5. Surface : ne comptent que les éclairs simultanés qui couvrent ensemble au moins un quart (21 824 pixels) d'un rectangle de
//     341 x 256 pixels placé n'importe où, l'image étant ramenée à 1024 pixels de large. C'est 3,2 % de notre image (1024 x 662) : une
//     zone de 10 % d'un seul tenant est donc déjà trop grande ; 10 % éparpillés sur toute l'image ne le sont pas.
// CE QUI EST SIMPLIFIÉ
//  a. L'image est découpée en cases ; on suit la couleur moyenne (linéaire) de chaque case. Trois tailles, l'une après l'autre : 32, 16
//     et 8 pixels. Un détail plus petit que la case qui clignote y est dilué : 32 pixels ne voit que les grandes masses et laisse passer
//     des traits et des facettes ; 8 pixels est la plus proche de la règle, qui n'excuse que les motifs plus fins que 0,1 degré (3 à 4
//     pixels). Un film n'est dit conforme que s'il l'est aux trois tailles.
//  b. Un changement est daté de l'image où il atteint 0,10 depuis le dernier extrême. Un fondu lent compte comme un changement brusque
//     (la règle ne dit rien de la vitesse) : c'est plus sévère.
//  c. Deux comptes, et le plus grand décide :
//     « sur place »  : une même case compte ses propres changements ; il faut un quart de rectangle de cases qui en ont autant, dans la même
//                      seconde, même si elles ne clignotent pas exactement ensemble (plus sévère que la règle) ;
//     « d'ensemble » : dans un rectangle, un quart de la surface monte (ou descend) en moins d'un dixième de seconde, puis l'inverse, même si
//                      ce ne sont pas les mêmes cases (une onde, un objet qui passe).
//     Le verdict prend le plus sévère des deux. La ligne VERDICT donne aussi le second seul : c'est la lecture à la lettre (« simultanés »).
//     Un film qui ne dépasse que « sur place », avec les petites cases, scintille par endroits sans que l'image batte : à corriger ensuite.
//  d. Le rectangle glisse de case en case et fait 352 x 256 pixels (344 avec les cases de 8) : un peu plus grand, donc plus sévère.
//  e. Le motif régulier (rayures, WCAG n'en parle pas dans 2.3.1) n'est pas contrôlé. La luminance est celle du fichier, pas celle de
//     l'écran du joueur ; la distance de vue est celle que suppose la règle.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include <dispatch/dispatch.h>
#include <sys/stat.h>

namespace eclairs {
constexpr double kChange=.10,kSombre=.80,kRougeS=20./320.,kRougeSature=.8,kRougeUV=.2;
constexpr int kLargeur=1024,kRectL=341,kRectH=256,kSeconde=60,kEnsemble=6; // 6 images : un dixième de seconde
constexpr double kSurface=kRectL*kRectH*.25;
constexpr int kFine=8; // les cases gardées sur disque ; 16 et 32 les regroupent

struct Film{
    int images=0,cols=0,lignes=0,cote=kFine;double hauteur=0;
    std::vector<float> rvb;            // images x lignes x cols x 3, linéaires
    std::vector<std::string> noms;     // chemins des images
    double surface(int x,int y)const{return std::min<double>(cote,kLargeur-double(x)*cote)*std::min<double>(cote,hauteur-double(y)*cote);}
    const float* en(int t,int c)const{return &rvb[(size_t(t)*lignes*cols+c)*3];}
};
inline double lum(const float* p){return .2126*p[0]+.7152*p[1]+.0722*p[2];}

inline bool lireFilm(Film& f){
    if(f.noms.empty())return false;
    if(f.noms.front().ends_with(".cases")){
        static_assert(kLargeur==1024&&kFine==8);
        f.images=int(f.noms.size());f.hauteur=662;f.cols=128;f.lignes=83;
        constexpr size_t n=128*83*3;
        f.rvb.resize(f.noms.size()*n);
        for(size_t i=0;i<f.noms.size();++i){
            const auto& p=f.noms[i];
            auto* entree=std::fopen(p.c_str(),"rb");if(!entree)return false;
            char marque[8];
            auto* d=f.rvb.data()+i*n;
            const bool ok=std::fread(marque,1,8,entree)==8&&!std::memcmp(marque,"MB8x662\0",8)&&
                          std::fread(d,sizeof(float),n,entree)==n&&std::fgetc(entree)==EOF&&!std::ferror(entree);
            std::fclose(entree);
            if(!ok||!std::all_of(d,d+n,[](float v){return v>=0.f&&v<=1.f;})){
                fprintf(stderr,"Grille de mesure incorrecte : %s\n",p.c_str());
                return false;
            }
        }
        return true;
    }
    const auto un=lire(f.noms[0].c_str());if(un.p.empty())return false;
    f.images=int(f.noms.size());f.hauteur=double(un.h)*kLargeur/un.w;
    f.cote=kFine;f.cols=(kLargeur+kFine-1)/kFine;f.lignes=int(std::ceil(f.hauteur/kFine-1e-9));
    f.rvb.assign(size_t(f.images)*f.lignes*f.cols*3,0.f);
    std::array<float,256> table;for(int i=0;i<256;++i)table[i]=float(lin((unsigned char)i));
    const float* tab=table.data();Film* F=&f;
    __block int fautes=0;const int w=un.w,h=un.h;
    dispatch_apply(size_t(f.images),dispatch_get_global_queue(QOS_CLASS_UTILITY,0),^(size_t t){@autoreleasepool{
        const auto a=lire(F->noms[t].c_str());
        if(a.w!=w||a.h!=h){fprintf(stderr,"illisible ou d'une autre taille : %s\n",F->noms[t].c_str());__sync_fetch_and_add(&fautes,1);return;}
        std::vector<double> s(size_t(F->lignes)*F->cols*4,0.);
        for(int y=0;y<h;++y){
            const int cy=std::min(F->lignes-1,int((y+.5)*kLargeur/w/kFine));
            for(int x=0;x<w;++x){
                double* d=&s[(size_t(cy)*F->cols+std::min(F->cols-1,int((x+.5)*kLargeur/w/kFine)))*4];
                const unsigned char* p=&a.p[(size_t(y)*w+x)*4];
                d[0]+=tab[p[0]];d[1]+=tab[p[1]];d[2]+=tab[p[2]];d[3]+=1;
            }
        }
        float* o=&F->rvb[t*size_t(F->lignes)*F->cols*3];
        for(int c=0;c<F->lignes*F->cols;++c)for(int k=0;k<3;++k)o[c*3+k]=float(s[size_t(c)*4+k]/std::max(1.,s[size_t(c)*4+3]));
    }});
    return fautes==0;
}
inline bool garder(const Film& f,const char* chemin){
    auto* s=std::fopen(chemin,"wb");if(!s)return false;
    std::fprintf(s,"ECLAIRS1 %d %d %d %.6f\n",f.images,f.cols,f.lignes,f.hauteur);
    for(const auto& n:f.noms)std::fprintf(s,"%s\n",n.c_str());
    const bool ok=std::fwrite(f.rvb.data(),sizeof(float),f.rvb.size(),s)==f.rvb.size();
    return std::fclose(s)==0&&ok;
}
inline bool reprendre(Film& f,const char* chemin){
    auto* s=std::fopen(chemin,"rb");if(!s)return false;
    char ligne[4096];bool ok=std::fgets(ligne,sizeof ligne,s)&&std::sscanf(ligne,"ECLAIRS1 %d %d %d %lf",&f.images,&f.cols,&f.lignes,&f.hauteur)==4;
    for(int i=0;ok&&i<f.images;++i){ok=std::fgets(ligne,sizeof ligne,s)!=nullptr;if(ok){std::string n=ligne;n.pop_back();f.noms.push_back(n);}}
    if(ok){f.rvb.resize(size_t(f.images)*f.cols*f.lignes*3);ok=std::fread(f.rvb.data(),sizeof(float),f.rvb.size(),s)==f.rvb.size();}
    std::fclose(s);return ok;
}
inline Film regrouper(const Film& f,int cote){ // cases de « cote » pixels, multiple de 8
    const int k=cote/kFine;if(k<=1)return f;
    Film g;g.images=f.images;g.cote=cote;g.hauteur=f.hauteur;g.noms=f.noms;
    g.cols=(f.cols+k-1)/k;g.lignes=(f.lignes+k-1)/k;g.rvb.assign(size_t(g.images)*g.cols*g.lignes*3,0.f);
    for(int t=0;t<f.images;++t){
        std::vector<double> s(size_t(g.cols)*g.lignes,0.);float* o=&g.rvb[size_t(t)*g.cols*g.lignes*3];
        for(int y=0;y<f.lignes;++y)for(int x=0;x<f.cols;++x){
            const double a=f.surface(x,y);const int c=y/k*g.cols+x/k;const float* p=f.en(t,y*f.cols+x);
            s[size_t(c)]+=a;for(int j=0;j<3;++j)o[c*3+j]+=float(a*p[j]);
        }
        for(size_t c=0;c<s.size();++c)for(int j=0;j<3;++j)o[c*3+j]/=float(s[c]);
    }
    return g;
}

struct Changement{int image;int sens;float de,a;}; // de l'extrême quitté à l'extrême atteint ensuite
using Suite=std::vector<Changement>;
// Suite des changements opposés d'un signal : chaque fois qu'il s'écarte de « seuil » de son dernier extrême, dans l'autre sens.
template<class V,class Ok> inline Suite changements(int n,double seuil,V valeur,Ok permis){
    Suite s;int sens=0;double bas=valeur(0),haut=bas;
    for(int t=1;t<n;++t){
        const double v=valeur(t);
        if(sens>=0){
            haut=std::max(haut,v);
            if(haut-v>=seuil-1e-7&&permis(t,v,haut)){if(!s.empty())s.back().a=float(haut);s.push_back({t,-1,float(haut),float(v)});sens=-1;bas=v;continue;}
        }
        if(sens<=0){
            bas=std::min(bas,v);
            if(v-bas>=seuil-1e-7&&permis(t,bas,v)){if(!s.empty())s.back().a=float(bas);s.push_back({t,1,float(bas),float(v)});sens=1;haut=v;}
        }
    }
    if(!s.empty())s.back().a=float(sens>0?haut:bas);
    return s;
}
inline void uv(const float* p,double& u,double& v){ // un peu de blanc ajouté : le noir n'a pas de couleur
    const double r=p[0]+.005,g=p[1]+.005,b=p[2]+.005;
    const double X=.4124*r+.3576*g+.1805*b,Y=.2126*r+.7152*g+.0722*b,Z=.0193*r+.1192*g+.9505*b,d=X+15*Y+3*Z;
    u=4*X/d;v=9*Y/d;
}
inline bool sature(const float* p){return p[0]>=.02f&&p[0]>=kRougeSature*(p[0]+p[1]+p[2]);}
inline Suite general(const Film& f,int c,double seuil){
    return changements(f.images,seuil,[&](int t){return lum(f.en(t,c));},[](int,double sombre,double){return sombre<kSombre;});
}
inline Suite rouge(const Film& f,int c){
    // Première écriture : (R-V-B) x 320 change de plus de 20 et l'état rouge est saturé.
    std::vector<char> rouges(size_t(f.images),0);bool un=false;
    for(int t=0;t<f.images;++t){rouges[size_t(t)]=sature(f.en(t,c));un|=rouges[size_t(t)]!=0;}
    if(!un)return {};
    Suite a;{
        int sens=0;auto S=[&](int t){const float* p=f.en(t,c);return std::max(0.,double(p[0])-p[1]-p[2]);};
        double bas=S(0),haut=bas;bool hautRouge=rouges[0];
        for(int t=1;t<f.images;++t){
            const double v=S(t);
            if(sens>=0){
                if(v>haut)haut=v;
                hautRouge|=rouges[size_t(t)]!=0;
                if(haut-v>kRougeS&&hautRouge){if(!a.empty())a.back().a=float(haut);a.push_back({t,-1,float(haut),float(v)});sens=-1;bas=v;hautRouge=false;continue;}
            }
            if(sens<=0){
                bas=std::min(bas,v);
                if(v-bas>kRougeS&&rouges[size_t(t)]){if(!a.empty())a.back().a=float(bas);a.push_back({t,1,float(bas),float(v)});sens=1;haut=v;hautRouge=true;}
            }
        }
    }
    // Seconde écriture : entrer dans un rouge saturé, ou en sortir, avec plus de 0,2 d'écart en u'v'.
    Suite b;{
        bool dedans=rouges[0];double ur=0,vr=0,uo=0,vo=0;uv(f.en(0,c),ur,vr);uo=ur;vo=vr;
        for(int t=1;t<f.images;++t){
            double u,v;uv(f.en(t,c),u,v);
            if(!dedans){
                // l'état le plus éloigné du rouge pur depuis la sortie
                if(std::hypot(u-.4507,v-.5229)>std::hypot(uo-.4507,vo-.5229)){uo=u;vo=v;}
                if(rouges[size_t(t)]&&std::hypot(u-uo,v-vo)>kRougeUV){b.push_back({t,1,0,f.en(t,c)[0]});dedans=true;ur=u;vr=v;}
            }else{
                if(std::hypot(u-.4507,v-.5229)<std::hypot(ur-.4507,vr-.5229)){ur=u;vr=v;}
                if(std::hypot(u-ur,v-vr)>kRougeUV){b.push_back({t,-1,0,f.en(t,c)[0]});dedans=false;uo=u;vo=v;}
            }
        }
    }
    return a.size()>=b.size()?a:b;
}

struct Rect{int x=0,y=0,l=0,h=0;};
struct Instant{int place=0,ensemble=0;Rect rPlace,rEnsemble;double touchee=0,surface=0;}; // comptes en changements, dans la seconde qui finit ici
struct Mesure{std::vector<Instant> t;std::vector<Suite> cases;};

inline Mesure compter(const Film& f,std::vector<Suite> cases){
    Mesure m;m.cases=std::move(cases);m.t.resize(size_t(f.images));
    const int C=f.cols,H=f.lignes,rl=std::min(C,int(std::ceil(double(kRectL)/f.cote))),rh=std::min(H,int(std::ceil(double(kRectH)/f.cote)));
    std::vector<double> aire(size_t(C)*H);double toute=0;
    for(int y=0;y<H;++y)for(int x=0;x<C;++x)toute+=aire[size_t(y)*C+x]=f.surface(x,y);
    std::vector<std::vector<std::pair<int,int>>> par(size_t(f.images)); // par image : (case, sens)
    for(size_t c=0;c<m.cases.size();++c)for(const auto& k:m.cases[c])par[size_t(k.image)].push_back({int(c),k.sens});
    std::vector<int> n(size_t(C)*H,0);
    std::vector<double> I(size_t(C+1)*(H+1)),J(I.size());
    const auto integrer=[&](std::vector<double>& s,auto poids){
        for(int y=0;y<H;++y){double l=0;for(int x=0;x<C;++x){l+=poids(y*C+x)*aire[size_t(y)*C+x];s[size_t(y+1)*(C+1)+x+1]=s[size_t(y)*(C+1)+x+1]+l;}}
    };
    const auto dans=[&](const std::vector<double>& s,int x,int y){
        return s[size_t(y+rh)*(C+1)+x+rl]-s[size_t(y)*(C+1)+x+rl]-s[size_t(y+rh)*(C+1)+x]+s[size_t(y)*(C+1)+x];};
    // « D'ensemble » : par rectangle, dernier sens retenu, son image, et les images des événements.
    const int rx=C-rl+1,ry=H-rh+1;
    struct Etat{int sens=0,image=-1;std::vector<int> ev;};std::vector<Etat> etats(size_t(rx)*ry);
    std::vector<int> dernierHaut(size_t(C)*H,-1000),dernierBas(dernierHaut);
    for(int t=0;t<f.images;++t){
        auto& o=m.t[size_t(t)];
        for(auto [c,s]:par[size_t(t)]){++n[size_t(c)];(s>0?dernierHaut:dernierBas)[size_t(c)]=t;}
        if(t>=kSeconde)for(auto [c,s]:par[size_t(t-kSeconde)])--n[size_t(c)];
        int haut=0;double touche=0;
        for(size_t c=0;c<n.size();++c){haut=std::max(haut,n[c]);if(n[c]>=2)touche+=aire[c];}
        o.touchee=touche/toute;
        for(int k=haut;k>=1&&!o.place;--k){
            integrer(I,[&](int c){return n[size_t(c)]>=k?1.:0.;});double mieux=0;
            for(int y=0;y<ry;++y)for(int x=0;x<rx;++x)if(const double a=dans(I,x,y);a>=kSurface&&a>mieux){mieux=a;o.place=k;o.rPlace={x,y,rl,rh};}
            if(o.place)o.surface=I.back()/toute;
        }
        // Une case ne sert que si elle a changé après le dernier événement du rectangle ; le plus grand des deux sens l'emporte.
        bool bouge=false;for(int d=0;d<kEnsemble&&t-d>=0&&!bouge;++d)bouge=!par[size_t(t-d)].empty();
        if(bouge){
            // D'abord sans regarder le dernier événement du rectangle (une somme, vite faite) : s'il n'y a pas la surface, rien à compter.
            integrer(I,[&](int c){return dernierHaut[size_t(c)]>t-kEnsemble?1.:0.;});
            integrer(J,[&](int c){return dernierBas[size_t(c)]>t-kEnsemble?1.:0.;});
            const auto *pI=&I,*pJ=&J,*pA=&aire;const auto *pH=&dernierHaut,*pB=&dernierBas;auto* pE=&etats;
            dispatch_apply(size_t(ry),dispatch_get_global_queue(QOS_CLASS_UTILITY,0),^(size_t yy){
                const int y=int(yy);
                const auto somme=[&](const std::vector<double>& s,int x){
                    return s[size_t(y+rh)*(C+1)+x+rl]-s[size_t(y)*(C+1)+x+rl]-s[size_t(y+rh)*(C+1)+x]+s[size_t(y)*(C+1)+x];};
                for(int x=0;x<rx;++x){
                    auto& e=(*pE)[size_t(y)*rx+x];double h=somme(*pI,x),b=somme(*pJ,x);
                    if(h<kSurface&&b<kSurface)continue;
                    if(e.image>t-kEnsemble){
                        h=b=0;
                        for(int j=y;j<y+rh;++j)for(int i=x;i<x+rl;++i){
                            const size_t c=size_t(j)*C+i;
                            if((*pH)[c]>e.image)h+=(*pA)[c];
                            if((*pB)[c]>e.image)b+=(*pA)[c];
                        }
                    }
                    const int s=h>=kSurface&&h>b?1:b>=kSurface&&b>h?-1:0;
                    if(s&&s!=e.sens){e.sens=s;e.image=t;e.ev.push_back(t);}
                }
            });
        }
        for(int y=0;y<ry;++y)for(int x=0;x<rx;++x){
            const auto& ev=etats[size_t(y)*rx+x].ev;int k=0;
            for(size_t i=ev.size();i-->0&&ev[i]>t-kSeconde;)++k;
            if(k>o.ensemble){o.ensemble=k;o.rEnsemble={x,y,rl,rh};}
        }
    }
    return m;
}
inline std::string court(const std::string& s){const auto i=s.rfind('/');return i==std::string::npos?s:s.substr(i+1);}
inline const char* endroit(const Film& f,Rect r){
    static thread_local char b[80];
    const double x=(r.x+.5*r.l)/f.cols,y=(r.y+.5*r.h)/f.lignes;
    std::snprintf(b,sizeof b,"%s%s",y<.42?"en haut":y>.58?"en bas":"à mi-hauteur",x<.42?", à gauche":x>.58?", à droite":", au centre");return b;
}
inline int pire(const Instant& i){return std::max(i.place,i.ensemble);}
inline double moyenne(const Film& f,int t,Rect r){
    double s=0,a=0;for(int y=r.y;y<r.y+r.h;++y)for(int x=r.x;x<r.x+r.l;++x){const double k=f.surface(x,y);s+=k*lum(f.en(t,y*f.cols+x));a+=k;}return s/a;
}
// Une planche de huit images de la seconde, le rectangle en cause entouré.
inline void planche(const Film& f,int fin,Rect r,const std::string& sortie){
    const int debut=std::max(0,fin-kSeconde+1);std::vector<int> choix;
    // Les extrêmes de lumière du rectangle d'abord, puis des images régulières.
    int sens=0;double e=moyenne(f,debut,r);int ou=debut;choix.push_back(debut);
    for(int t=debut+1;t<=fin;++t){
        const double v=moyenne(f,t,r);
        if((sens>=0&&v>e)||(sens<=0&&v<e)){if(!sens&&std::abs(v-e)>.01)sens=v>e?1:-1;if(sens){e=v;ou=t;}}
        else if(sens&&std::abs(v-e)>.02){choix.push_back(ou);sens=-sens;e=v;ou=t;}
    }
    if(choix.size()>8)choix.resize(8);
    for(int i=0;choix.size()<8&&i<8;++i){const int t=debut+(fin-debut)*i/7;if(std::find(choix.begin(),choix.end(),t)==choix.end())choix.push_back(t);}
    std::sort(choix.begin(),choix.end());
    const int w=640,h=int(w*f.hauteur/kLargeur),n=int(choix.size()),lignes=(n+3)/4;
    auto esp=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    auto x=CGBitmapContextCreate(nullptr,4*w,lignes*h,8,0,esp,kCGImageAlphaNoneSkipLast);
    printf("    images : ");
    for(int i=0;i<n;++i){
        auto lue=lire(f.noms[size_t(choix[size_t(i)])].c_str());
        auto c=lue.p.empty()?nullptr:CGBitmapContextCreate(lue.p.data(),lue.w,lue.h,8,lue.w*4,esp,kCGImageAlphaNoneSkipLast);
        auto g=c?CGBitmapContextCreateImage(c):nullptr;if(c)CGContextRelease(c);
        const double ox=i%4*w,oy=(lignes-1-i/4)*h,k=double(w)/kLargeur*f.cote;
        if(g){CGContextDrawImage(x,CGRectMake(ox,oy,w,h),g);CGImageRelease(g);}
        CGContextSetRGBStrokeColor(x,1,1,0,1);CGContextSetLineWidth(x,2);
        CGContextStrokeRect(x,CGRectMake(ox+r.x*k,oy+h-std::min<double>(h,(r.y+r.h)*k),r.l*k,std::min<double>(h,(r.y+r.h)*k)-r.y*k));
        printf("%s%.2f s",i?", ":"",choix[size_t(i)]/60.);
    }
    printf("\n");
    auto g=CGBitmapContextCreateImage(x);
    auto d=CGImageDestinationCreateWithURL((__bridge CFURLRef)[NSURL fileURLWithPath:@(sortie.c_str())],CFSTR("public.png"),1,nullptr);
    if(d){CGImageDestinationAddImage(d,g,nullptr);CGImageDestinationFinalize(d);CFRelease(d);}
    CGImageRelease(g);CGContextRelease(x);CGColorSpaceRelease(esp);
}
inline double plusGrand(const Film& f,const Mesure& m,int fin,Rect r){ // plus grand changement d'une case du rectangle dans la seconde
    double g=0;for(int y=r.y;y<r.y+r.h;++y)for(int x=r.x;x<r.x+r.l;++x)
        for(const auto& k:m.cases[size_t(y)*f.cols+x])if(k.image<=fin&&k.image>fin-kSeconde)g=std::max(g,double(std::abs(k.a-k.de)));
    return g;
}
// Rend le pire compte, en changements. « images » : préfixe des planches, vide pour s'en passer.
struct Reponse{int general=0,rouge=0,ensemble=0;bool conforme=true;}; // ensemble : le plus grand compte « d'ensemble » seul
inline Reponse juger(const Film& fine,const std::string& nom,int cote,double seuil,const std::string& images,int dire){ // dire : 0 rien, 1 le compte et les dépassements, 2 tout, 3 les pires moments seulement
    const Film f=regrouper(fine,cote);const int N=f.cols*f.lignes;
    std::vector<Suite> a((size_t)N),b((size_t)N);
    auto *pa=&a,*pb=&b;const Film* pf=&f;
    dispatch_apply(size_t(N),dispatch_get_global_queue(QOS_CLASS_UTILITY,0),^(size_t c){(*pa)[c]=general(*pf,int(c),seuil);(*pb)[c]=rouge(*pf,int(c));});
    const Mesure g=compter(f,std::move(a)),r=compter(f,std::move(b));
    Reponse rep;
    const auto dernier=[](const Mesure& m){int t=0;for(int i=0;i<int(m.t.size());++i)if(pire(m.t[size_t(i)])>pire(m.t[size_t(t)])||(pire(m.t[size_t(i)])==pire(m.t[size_t(t)])&&m.t[size_t(i)].touchee>m.t[size_t(t)].touchee))t=i;return t;};
    const int tg=dernier(g),tr=dernier(r);
    rep.general=pire(g.t[size_t(tg)]);rep.rouge=pire(r.t[size_t(tr)]);rep.conforme=rep.general<=6&&rep.rouge<=6;
    for(const auto* m:{&g,&r})for(const auto& i:m->t)rep.ensemble=std::max(rep.ensemble,i.ensemble);
    if(!dire)return rep;
    if(dire<3)printf("== %s : %s (%d images, %.1f s, cases de %d pixels, seuil %.2f)\n",nom.c_str(),rep.conforme?"CONFORME":"NON CONFORME",f.images,f.images/60.,cote,seuil);
    const auto ligne=[&](const char* quoi,const Mesure& m,int t){
        const auto& i=m.t[size_t(t)];
        if(!pire(i)){printf("  %s : aucun changement assez grand sur une surface suffisante\n",quoi);return;}
        const Rect z=i.place>=i.ensemble?i.rPlace:i.rEnsemble;
        printf("  %s : %.1f par seconde au pire (sur place %.1f, d'ensemble %.1f), seconde qui finit à %.2f s (%s), %s (x %d, y %d) ; au moins un éclair sur %.0f %% de l'image\n",
            quoi,pire(i)/2.,i.place/2.,i.ensemble/2.,t/60.,court(f.noms[size_t(t)]).c_str(),endroit(f,z),z.x*f.cote,z.y*f.cote,100*i.touchee);
    };
    if(dire<3){ligne("éclairs",g,tg);ligne("éclairs rouges",r,tr);}
    if(dire==2){
    double absolu=0,relatif=0,avant=-1;int quand=0,quandR=0,plus=0;const Rect tout{0,0,f.cols,f.lignes};
    double casePire=0;int caseT=0,caseC=0;
    for(int t=0;t<f.images;++t){
        const double l=moyenne(f,t,tout);
        if(avant>=0){if(std::abs(l-avant)>absolu){absolu=std::abs(l-avant);quand=t;}
            const double q=std::abs(l-avant)/std::max(avant,1e-6);plus+=q>.1;if(q>relatif){relatif=q;quandR=t;}
            for(int c=0;c<N;++c)if(const double d=std::abs(lum(f.en(t,c))-lum(f.en(t-1,c)));d>casePire){casePire=d;caseT=t;caseC=c;}}
        avant=l;
    }
    printf("  image entière, d'une image à la suivante : %.2f %% de la pleine lumière au pire (à %.2f s) ; ancien chiffre : %.1f %% de la lumière de l'image (à %.2f s, lumière %.4f), %d images au-dessus de 10 %%\n",
        100*absolu,quand/60.,100*relatif,quandR/60.,moyenne(f,quandR,tout),plus);
    printf("  case qui change le plus d'une image à la suivante : %.1f %% de la pleine lumière à %.2f s (x %d, y %d)\n",100*casePire,caseT/60.,caseC%f.cols*f.cote,caseC/f.cols*f.cote);
    }
    // Les moments à deux éclairs par seconde ou plus, regroupés.
    if(dire<3)for(const auto* m:{&g,&r}){
        int debut=-1,mieux=0,n=0;
        for(int t=0;t<=f.images;++t){
            const bool fort=t<f.images&&pire(m->t[size_t(t)])>=4;
            if(fort){if(debut<0)debut=mieux=t;if(pire(m->t[size_t(t)])>pire(m->t[size_t(mieux)]))mieux=t;}
            else if(debut>=0){
                const auto& i=m->t[size_t(mieux)];if(dire<2&&pire(i)<=6){debut=-1;continue;}const Rect z=i.place>=i.ensemble?i.rPlace:i.rEnsemble;
                if(n++<40)printf("  %s%s de %.2f à %.2f s : %.1f par seconde (sur place %.1f, d'ensemble %.1f), %s (x %d, y %d), %.0f %% de l'image, plus grand changement %.2f, %s\n",pire(i)>6?"DÉPASSE ":"approche ",m==&g?"":"rouge ",
                    std::max(0,debut-kSeconde+1)/60.,(t-1)/60.,pire(i)/2.,i.place/2.,i.ensemble/2.,endroit(f,z),z.x*f.cote,z.y*f.cote,100*i.touchee,m==&g?plusGrand(f,*m,mieux,z):0.,court(f.noms[size_t(mieux)]).c_str());
                debut=-1;
            }
        }
        if(n>40)printf("  ... et %d autres moments\n",n-40);
    }
    if(images.empty())return rep;
    // Les trois pires moments, à une seconde au moins les uns des autres.
    std::vector<int> pris;
    for(int k=0;k<3;++k){
        double mieux=-1;int ou=-1;
        for(int t=std::min(f.images,kSeconde)-1;t<f.images;++t){
            if(std::any_of(pris.begin(),pris.end(),[&](int p){return std::abs(p-t)<kSeconde;}))continue;
            const double s=std::max(pire(g.t[size_t(t)]),pire(r.t[size_t(t)]))+.9*std::max(g.t[size_t(t)].touchee,r.t[size_t(t)].touchee);
            if(s>mieux){mieux=s;ou=t;}
        }
        if(ou<0||mieux<=0)break;
        pris.push_back(ou);
        const auto& i=pire(r.t[size_t(ou)])>pire(g.t[size_t(ou)])?r.t[size_t(ou)]:g.t[size_t(ou)];
        const Rect z=!pire(i)?Rect{0,0,f.cols,f.lignes}:i.place>=i.ensemble?i.rPlace:i.rEnsemble;
        printf("  pire moment %d : seconde qui finit à %.2f s, %.1f éclairs, %s, plus grand changement %.2f\n",k+1,ou/60.,pire(i)/2.,court(f.noms[size_t(ou)]).c_str(),plusGrand(f,g,ou,z));
        planche(f,ou,z,images+"-pire-"+std::to_string(k+1)+".png");
    }
    return rep;
}
// Le même film avec et sans la musique : ce que le battement change, et rien d'autre.
inline int comparer(const Film& a,const Film& b){
    const Film x=regrouper(a,32),y=regrouper(b,32);const int n=std::min(x.images,y.images),N=x.cols*x.lignes;
    if(x.cols!=y.cols||x.lignes!=y.lignes)return 1;
    struct Groupe{int n=0;double image=0,caseMax=0;int tI=0,tC=0,c=0;};
    std::vector<std::pair<std::string,Groupe>> g;int decales=0;
    for(int t=0;t<n;++t){
        const auto na=court(x.noms[size_t(t)]),nb=court(y.noms[size_t(t)]);decales+=na!=nb;
        const auto i=na.find("-n");const std::string cle=i==std::string::npos?"?":na.substr(i+1,na.rfind('.')-i-1);
        auto it=std::find_if(g.begin(),g.end(),[&](const auto& p){return p.first==cle;});if(it==g.end()){g.push_back({cle,{}});it=g.end()-1;}
        auto& q=it->second;++q.n;double s=0,aire=0;
        for(int c=0;c<N;++c){const double d=lum(y.en(t,c))-lum(x.en(t,c)),k=x.surface(c%x.cols,c/x.cols);s+=k*d;aire+=k;if(std::abs(d)>q.caseMax){q.caseMax=std::abs(d);q.tC=t;q.c=c;}}
        if(std::abs(s/aire)>q.image){q.image=std::abs(s/aire);q.tI=t;}
    }
    printf("%d images comparées, %d d'un autre état de jeu. Écart dû à la musique, en part de la pleine lumière :\n",n,decales);
    for(const auto& [cle,q]:g)printf("  %-18s %5d images : image entière %.3f %% au plus (à %.2f s), case %.2f %% au plus (à %.2f s, x %d, y %d)\n",cle.c_str(),q.n,100*q.image,q.tI/60.,100*q.caseMax,q.tC/60.,q.c%x.cols*32,q.c/x.cols*32);
    return 0;
}
// Force d'une fréquence dans la lumière : amplitude crête à crête du terme de Fourier, sur des tranches de trois secondes.
inline void battement(const Film& a,double hz){
    const Film f=regrouper(a,32);const int N=f.cols*f.lignes,L=180;
    const auto force=[&](auto v,int t0,double h){
        double m=0,p=0,re=0,im=0;for(int i=0;i<L;++i)m+=v(t0+i);m/=L;
        for(int i=0;i<L;++i)p+=(i-(L-1)/2.)*(v(t0+i)-m);p/=L*(double(L)*L-1)/12.;
        double w=0;for(int i=0;i<L;++i){const double e=.5-.5*cos(2*M_PI*(i+.5)/L),x=(v(t0+i)-m-p*(i-(L-1)/2.))*e;w+=e;re+=x*cos(2*M_PI*h*i/60);im+=x*sin(2*M_PI*h*i/60);}
        return 4*std::hypot(re,im)/w;
    };
    double image=0,temoin=0,casse=0;int ti=0,tc=0,cc=0;
    for(int t=0;t+L<=f.images;t+=30){
        const auto tout=[&](int i){return moyenne(f,i,{0,0,f.cols,f.lignes});};
        const double v=force(tout,t,hz),w=std::max(force(tout,t,hz*.7),force(tout,t,hz*1.4));
        if(v>image){image=v;ti=t;temoin=w;}
        for(int c=0;c<N;++c)if(const double q=force([&](int i){return lum(f.en(i,c));},t,hz);q>casse){casse=q;tc=t;cc=c;}
    }
    printf("  %.3f par seconde : image entière %.3f %% de la pleine lumière crête à crête au pire (à %.1f s ; fréquences voisines %.3f %%), case %.2f %% (à %.1f s, x %d, y %d)\n",
        hz,100*image,ti/60.,100*temoin,100*casse,tc/60.,cc%f.cols*32,cc/f.cols*32);
}

// Films d'essai : l'outil doit rendre la bonne réponse sur chacun.
inline int essais(const std::string& dossier){
    struct Cas{const char* nom;bool conforme;int general,rouge;double hz;int forme;std::array<double,3> clair,sombre;const char* pourquoi;}; // attendus en changements ; -1 : libre
    const std::array<double,3> blanc{1,1,1},noir{0,0,0};
    const Cas cas[]{
        {"plein-2",true,4,0,2,0,blanc,noir,"tout l'écran, 2 par seconde : permis"},
        {"plein-3",true,6,0,3,0,blanc,noir,"tout l'écran, 3 par seconde : permis, tout juste"},
        {"plein-4",false,8,0,4,0,blanc,noir,"tout l'écran, 4 par seconde : interdit"},
        {"plein-5",false,10,0,5,0,blanc,noir,"tout l'écran, 5 par seconde : interdit"},
        {"epars-10",true,0,0,5,1,blanc,noir,"10 % de l'image, éparpillés, 5 par seconde : permis"},
        {"bloc-3",true,0,0,5,2,blanc,noir,"3 % d'un seul tenant, 5 par seconde : permis (sous un quart du rectangle)"},
        {"bloc-10",false,10,0,5,3,blanc,noir,"10 % d'un seul tenant, 5 par seconde : interdit (il remplit le quart du rectangle)"},
        {"epars-30",false,10,0,5,4,blanc,noir,"30 % éparpillés, 5 par seconde : interdit"},
        {"bloc-30",false,10,0,5,5,blanc,noir,"30 % d'un seul tenant, 5 par seconde : interdit"},
        {"rouge-4",false,8,8,4,0,{1,0,0},noir,"rouge saturé et noir, 4 par seconde : interdit"},
        {"rouge-sombre-4",false,0,8,4,0,{.30,0,0},noir,"rouge saturé trop sombre pour le seuil général, 4 par seconde : interdit par le seuil rouge seul"},
        {"orange-4",true,0,0,4,0,{.16,.05,.02},noir,"orange sombre non saturé, 4 par seconde : permis"},
        {"faible-5",true,0,0,5,0,{.29,.29,.29},{.20,.20,.20},"écart de 0,09, 5 par seconde : permis"},
        {"clair-5",true,0,0,5,0,blanc,{.85,.85,.85},"état sombre à 0,85, 5 par seconde : permis"},
        {"noir-relatif",true,0,0,10,0,{.004,.004,.004},{.0008,.0008,.0008},"lumière multipliée par cinq dans le noir, 10 par seconde : permis"},
        {"bruit-sombre",true,0,0,0,6,{.003,.003,.003},noir,"image fixe très sombre avec du bruit : permis"},
        {"rayures-5",false,-1,0,5,7,blanc,noir,"bandes qui défilent, chaque point clignote 5 fois par seconde : interdit"},
    };
    int fautes=0;const int w=1024,h=662,n=150;
    printf("Films d'essai : %d x %d pixels, %d images, PNG relus comme ceux du jeu.\n",w,h,n);
    for(const auto& c:cas){@autoreleasepool{
        const std::string d=dossier+"/"+c.nom;
        [NSFileManager.defaultManager createDirectoryAtPath:@(d.c_str()) withIntermediateDirectories:YES attributes:nil error:nil];
        Film f;unsigned graine=7;
        const auto code=[](double x){return (unsigned char)std::lround(255*(x<=.0031308?12.92*x:1.055*std::pow(x,1/2.4)-.055));};
        for(int t=0;t<n;++t){@autoreleasepool{
            std::vector<unsigned char> p(size_t(w)*h*4,255);
            const bool allume=c.hz>0&&std::fmod(t*c.hz/60.+1e-9,1.)<.5;
            for(int y=0;y<h;++y)for(int x=0;x<w;++x){
                const int i=x/32,j=y/32;const auto s=(i*3+j*7)%10;bool a=allume;
                if(c.forme==1)a&=s<1;else if(c.forme==4)a&=s<3;
                else if(c.forme==2)a&=i>=10&&i<15&&j>=5&&j<9;                     // 160 x 128
                else if(c.forme==3)a&=x>=256&&x<256+260&&y>=160&&y<160+260;       // 10 %
                else if(c.forme==5)a&=x>=200&&x<200+640&&y>=100&&y<100+318;       // 30 %
                else if(c.forme==7)a=std::fmod(x/256.+t*c.hz/60.,1.)<.5;
                double k[3];for(int q=0;q<3;++q)k[q]=a?c.clair[size_t(q)]:c.sombre[size_t(q)];
                if(c.forme==6){graine=graine*1664525u+1013904223u;const double b=c.clair[0]*(graine>>16&255)/255.*2;k[0]=k[1]=k[2]=b;}
                for(int q=0;q<3;++q)p[(size_t(y)*w+x)*4+q]=code(k[q]);
            }
            char nom[32];std::snprintf(nom,sizeof nom,"/%03d-essai.png",t+1);
            auto esp=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);auto x=CGBitmapContextCreate(p.data(),w,h,8,w*4,esp,kCGImageAlphaNoneSkipLast);
            auto g=CGBitmapContextCreateImage(x);auto o=CGImageDestinationCreateWithURL((__bridge CFURLRef)[NSURL fileURLWithPath:@((d+nom).c_str())],CFSTR("public.png"),1,nullptr);
            CGImageDestinationAddImage(o,g,nullptr);CGImageDestinationFinalize(o);CFRelease(o);CGImageRelease(g);CGContextRelease(x);CGColorSpaceRelease(esp);
            f.noms.push_back(d+nom);
        }}
        const bool lu=lireFilm(f);
        for(int cote:{32,16,8}){
            const auto r=juger(f,c.nom,cote,kChange,"",0);
            const bool ok=lu&&r.conforme==c.conforme&&(c.general<0||r.general==c.general)&&r.rouge==c.rouge;fautes+=!ok;
            printf("  %-5s cases de %2d : %-15s %4.1f éclairs, %4.1f rouges par seconde, %-12s : %s\n",ok?"juste":"FAUX",cote,c.nom,r.general/2.,r.rouge/2.,r.conforme?"conforme":"non conforme",c.pourquoi);
        }
        [NSFileManager.defaultManager removeItemAtPath:@(d.c_str()) error:nil];
    }}
    printf("films d'essai : %d réponse%s fausse%s\n",fautes,fautes>1?"s":"",fautes>1?"s":"");
    return fautes?1:0;
}

// mesurer --eclairs <dossier d'images | fichier.cases> [--case 8|16|32] [--seuil 0.10] [--images préfixe] [--garder fichier.cases] [--nom nom] [--battement par-seconde]
inline int principal(int c,char** v){
    if(!strcmp(v[1],"--eclairs-essais"))return essais(v[2]);
    const auto charger=[](const char* chemin,Film& f){
        struct stat s{};if(stat(chemin,&s))return false;
        if(!S_ISDIR(s.st_mode))return reprendre(f,chemin);
        for(NSString* n in [[NSFileManager.defaultManager contentsOfDirectoryAtPath:@(chemin) error:nil] sortedArrayUsingComparator:^(NSString* a,NSString* b){return [@(a.intValue) compare:@(b.intValue)];}])
            if(([n hasSuffix:@".png"]||[n hasSuffix:@".cases"])&&![n hasPrefix:@"."]&&![n containsString:@"-pause"]&&isdigit([n characterAtIndex:0]))f.noms.push_back(std::string(chemin)+"/"+n.UTF8String);
        return lireFilm(f);
    };
    Film f;if(!charger(v[2],f)){fprintf(stderr,"film illisible : %s\n",v[2]);return 1;}
    if(!strcmp(v[1],"--eclairs-comparer")){Film g;if(c<4||!charger(v[3],g))return 1;return comparer(f,g);}
    int cote=0;double seuil=kChange;std::string images,nom=court(v[2]);std::vector<double> hz;
    for(int i=3;i+1<c;i+=2){
        if(!strcmp(v[i],"--case"))cote=atoi(v[i+1]);else if(!strcmp(v[i],"--seuil"))seuil=atof(v[i+1]);
        else if(!strcmp(v[i],"--images"))images=v[i+1];else if(!strcmp(v[i],"--nom"))nom=v[i+1];
        else if(!strcmp(v[i],"--battement"))hz.push_back(atof(v[i+1]));
        else if(!strcmp(v[i],"--garder")){if(!garder(f,v[i+1])){fprintf(stderr,"écriture refusée : %s\n",v[i+1]);return 1;}}
        else{fprintf(stderr,"option inconnue : %s\n",v[i]);return 2;}
    }
    if(!images.empty()&&!f.noms.empty()&&f.noms[0].ends_with(".cases")){
        fprintf(stderr,"Les grilles de mesure ne conservent pas les photos. Refilmer sans CASES=1 pour les planches.\n");
        return 2;
    }
    if(cote%kFine||cote<0){fprintf(stderr,"--case : un multiple de 8\n");return 2;}
    bool conforme=true;
    if(cote)conforme=juger(f,nom,cote,seuil,images,2).conforme;
    else{
        std::string tailles;int pireTaille=32,haut=0,ensemble=0;
        for(int k:{32,16,8}){
            const auto r=juger(f,nom,k,seuil,"",k==32?2:1);const int p=std::max(r.general,r.rouge);ensemble=std::max(ensemble,r.ensemble);
            conforme&=r.conforme;if(p>haut){haut=p;pireTaille=k;}
            char b[80];std::snprintf(b,sizeof b,"%s%.1f (cases de %d)",tailles.empty()?"":", ",p/2.,k);tailles+=b;
        }
        printf("VERDICT %s : %s ; éclairs par seconde au pire : %s ; en ne comptant que les éclairs simultanés : %.1f\n",nom.c_str(),conforme?"CONFORME":"NON CONFORME",tailles.c_str(),ensemble/2.);
        if(!images.empty()){printf("Pires moments, vus avec les cases de %d :\n",pireTaille);juger(f,nom,pireTaille,seuil,images,3);}
    }
    for(double h:hz)battement(f,h);
    return conforme?0:3;
}
}
