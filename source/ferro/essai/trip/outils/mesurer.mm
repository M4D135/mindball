// mesurer : chiffres sur les photos des trips.
//   mesurer <témoin.png> <image.png>...   compare chaque image au témoin (le niveau 0)
//   mesurer --suite <a.png> <b.png>...    écart de lumière d'une image à la suivante
//   mesurer --film <a.png> <b.png>...     pareil sur une partie entière (une image par 1/60 s) :
//                                         seulement le résumé, les pires images et le rouge
// Pour chaque image :
//   centre  : part des pixels du centre (rectangle central, moitié de la largeur et
//             de la hauteur) dont une couleur s'écarte du témoin de plus de 8/255 ;
//   image   : la même part sur toute l'image ;
//   lumière : luminance moyenne (Rec. 709, valeurs linéaires), et son écart au témoin ;
//   rouge   : part des pixels éclairés où R/(R+V+B) dépasse 0,75.
//   absolu  : le même écart, en part de la pleine lumière de l'écran : c'est lui qui dit si un écart se voit.
// ÉCLAIRS (épilepsie photosensible), règle WCAG 2.3.1 ; le texte exact et les simplifications sont en tête de eclairs.hpp :
//   mesurer --eclairs <dossier d'images à 60 par seconde> [--images <préfixe des planches>] [--garder <fichier.cases>]
//           [--case 8|16|32] [--seuil 0.10] [--nom <nom>] [--battement <par seconde>]   code 3 si non conforme
//   mesurer --eclairs-comparer <sans musique> <avec musique>    ce que le battement change à l'image
//   mesurer --eclairs-essais <dossier jetable>                  films fabriqués dont on connaît la réponse
// Construire : xcrun clang++ -std=c++20 -O2 -fobjc-arc mesurer.mm -framework Foundation -framework ImageIO -framework CoreGraphics -lcompression -o mesurer
#import <Foundation/Foundation.h>
#import <ImageIO/ImageIO.h>
#import <CoreGraphics/CoreGraphics.h>
#include <compression.h>
#include <vector>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
struct Image { int w=0,h=0; std::vector<unsigned char> p; };
// Une image de film écrite par capture.mm ; faux si c'en est une autre.
static bool lireFilm(const char* chemin,Image& im){
    FILE* f=std::fopen(chemin,"rb");if(!f)return false;
    char marque[8];uint32_t t[2];
    if(std::fread(marque,1,8,f)!=8||std::memcmp(marque,"RICOFILM",8)||std::fread(t,4,2,f)!=2||t[0]>16384||t[1]>16384){std::fclose(f);return false;}
    std::fseek(f,0,SEEK_END);const long n=std::ftell(f)-16;std::fseek(f,16,SEEK_SET);
    const size_t w=t[0],h=t[1];std::vector<unsigned char> serre(n>0?n:0),brut(w*h*3);
    const bool lu=n>0&&std::fread(serre.data(),1,n,f)==size_t(n)&&compression_decode_buffer(brut.data(),brut.size(),serre.data(),n,nullptr,COMPRESSION_LZ4)==brut.size();
    std::fclose(f);if(!lu)return true; // abîmée : l'image reste vide, « illisible »
    im.w=int(w);im.h=int(h);im.p.resize(w*h*4);
    for(size_t y=0;y<h;++y)for(size_t x=0;x<w;++x){
        unsigned char* p=&im.p[(y*w+x)*4];const unsigned char* d=&brut[(y*w+x)*3];
        for(int i=0;i<3;++i)p[i]=static_cast<unsigned char>(d[i]+(y?p[i-long(w)*4]:0));
        p[3]=255;
    }
    return true;
}
static Image lire(const char* chemin){
    Image im;
    if(lireFilm(chemin,im))return im;
    auto s=CGImageSourceCreateWithURL((__bridge CFURLRef)[NSURL fileURLWithPath:@(chemin)],nullptr);
    if(!s)return im;
    auto g=CGImageSourceCreateImageAtIndex(s,0,nullptr);CFRelease(s);
    if(!g)return im;
    im.w=int(CGImageGetWidth(g));im.h=int(CGImageGetHeight(g));im.p.resize(size_t(im.w)*im.h*4);
    auto e=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    auto x=CGBitmapContextCreate(im.p.data(),im.w,im.h,8,im.w*4,e,kCGImageAlphaNoneSkipLast);
    CGContextSetBlendMode(x,kCGBlendModeCopy);
    CGContextDrawImage(x,CGRectMake(0,0,im.w,im.h),g);
    CGContextRelease(x);CGColorSpaceRelease(e);CGImageRelease(g);
    return im;
}
static double lin(unsigned char v){const double c=v/255.;return c<=.04045?c/12.92:std::pow((c+.055)/1.055,2.4);}
static double lumiere(const Image& a){
    double s=0;
    for(size_t i=0;i<a.p.size();i+=4)s+=.2126*lin(a.p[i])+.7152*lin(a.p[i+1])+.0722*lin(a.p[i+2]);
    return s/(double(a.w)*a.h);
}
#include "eclairs.hpp"
int main(int c,char** v){@autoreleasepool{
    if(c<3)return 2;
    if(!strncmp(v[1],"--eclairs",9))return eclairs::principal(c,v);
    if(!strcmp(v[1],"--suite")){
        double avant=-1,pire=0;
        for(int i=2;i<c;++i){
            const auto a=lire(v[i]);if(a.p.empty()){fprintf(stderr,"illisible : %s\n",v[i]);return 1;}
            const double l=lumiere(a);
            if(avant>=0){const double e=100*std::abs(l-avant)/std::max(avant,1e-6);pire=std::max(pire,e);
                printf("%-44s lumière %.4f, écart à la précédente %5.2f %% (%.2f %% de la pleine lumière)\n",strrchr(v[i],'/')?strrchr(v[i],'/')+1:v[i],l,e,100*std::abs(l-avant));}
            else printf("%-44s lumière %.4f\n",strrchr(v[i],'/')?strrchr(v[i],'/')+1:v[i],l);
            avant=l;
        }
        printf("plus grand écart d'une image à la suivante : %.2f %%\n",pire);
        return 0;
    }
    if(!strcmp(v[1],"--film")){
        struct Ligne{double ecart;const char* nom;double lumiere,absolu;};
        std::vector<Ligne> lignes;
        double avant=-1,rougeMax=0,sombre=1e9,claire=0;const char* nomRouge="";
        for(int i=2;i<c;++i){
            const auto a=lire(v[i]);if(a.p.empty()){fprintf(stderr,"illisible : %s\n",v[i]);return 1;}
            const double l=lumiere(a);
            long rouge=0,eclaires=0;
            for(size_t k=0;k<a.p.size();k+=4){
                const int somme=a.p[k]+a.p[k+1]+a.p[k+2];
                if(somme>90){++eclaires;rouge+=a.p[k]>.75*somme;}
            }
            const double r=eclaires?100.*rouge/eclaires:0.;
            if(r>rougeMax){rougeMax=r;nomRouge=v[i];}
            sombre=std::min(sombre,l);claire=std::max(claire,l);
            if(avant>=0)lignes.push_back({100*std::abs(l-avant)/std::max(avant,1e-6),v[i],l,100*std::abs(l-avant)});
            avant=l;
        }
        std::sort(lignes.begin(),lignes.end(),[](const Ligne& x,const Ligne& y){return x.ecart>y.ecart;});
        const size_t n=lignes.size();
        printf("%d images ; écart de lumière d'une image à la suivante : pire %.2f %%, 99 %% des images sous %.2f %%, médiane %.2f %%\n",
            c-2,n?lignes[0].ecart:0.,n?lignes[n/100].ecart:0.,n?lignes[n/2].ecart:0.);
        printf("images au-dessus de 10 %% : %zu ; lumière moyenne de %.4f à %.4f\n",
            size_t(std::count_if(lignes.begin(),lignes.end(),[](const Ligne& x){return x.ecart>10.;})),sombre,claire);
        for(size_t i=0;i<std::min<size_t>(6,n);++i)printf("  %-40s écart %5.2f %%, soit %.2f %% de la pleine lumière (lumière %.4f)\n",lignes[i].nom,lignes[i].ecart,lignes[i].absolu,lignes[i].lumiere);
        const auto pireAbsolu=std::max_element(lignes.begin(),lignes.end(),[](const Ligne& x,const Ligne& y){return x.absolu<y.absolu;});
        if(n)printf("pire écart absolu : %.2f %% de la pleine lumière (%s)\n",pireAbsolu->absolu,pireAbsolu->nom);
        printf("rouge saturé (R/(R+V+B) au-dessus de 0,75), pire image : %.2f %% des pixels éclairés (%s)\n",rougeMax,nomRouge);
        return 0;
    }
    const auto t=lire(v[1]);if(t.p.empty()){fprintf(stderr,"témoin illisible\n");return 1;}
    const double lt=lumiere(t);
    printf("%-34s lumière %.4f (témoin)\n",strrchr(v[1],'/')?strrchr(v[1],'/')+1:v[1],lt);
    for(int k=2;k<c;++k){
        const auto a=lire(v[k]);
        if(a.w!=t.w||a.h!=t.h){fprintf(stderr,"taille différente : %s\n",v[k]);continue;}
        long centre=0,nc=0,tout=0,rouge=0,eclaires=0;
        for(int y=0;y<a.h;++y)for(int x=0;x<a.w;++x){
            const size_t i=(size_t(y)*a.w+x)*4;
            const int d=std::max({std::abs(a.p[i]-t.p[i]),std::abs(a.p[i+1]-t.p[i+1]),std::abs(a.p[i+2]-t.p[i+2])});
            const bool change=d>8;
            tout+=change;
            if(x>=a.w/4&&x<a.w*3/4&&y>=a.h/4&&y<a.h*3/4){++nc;centre+=change;}
            const int somme=a.p[i]+a.p[i+1]+a.p[i+2];
            if(somme>90){++eclaires;rouge+=a.p[i]>.75*somme;}
        }
        const double l=lumiere(a);
        printf("%-34s centre %5.1f %%  image %5.1f %%  lumière %.4f (%+5.1f %%)  rouge %.2f %%\n",
            strrchr(v[k],'/')?strrchr(v[k],'/')+1:v[k],100.*centre/nc,100.*tout/(double(a.w)*a.h),l,100*(l-lt)/lt,
            eclaires?100.*rouge/eclaires:0.);
    }
    return 0;
}}
