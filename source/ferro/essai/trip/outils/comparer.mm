// comparer : deux images, ou deux dossiers de même contenu, au pixel près.
//   comparer <a.png> <b.png>          écart le plus grand (sur 255), écart moyen, pixels à plus de 1/255, PSNR
//   comparer --dossiers <a> <b>       pareil pour chaque photo de <b> qui a une photo de même instant dans <a>
//                                     (« 012-0034.5s-… » : le numéro peut différer, l'instant et la phase non)
// Construire : xcrun clang++ -std=c++20 -O2 -fobjc-arc comparer.mm -framework Foundation -framework ImageIO -framework CoreGraphics -o comparer
#import <Foundation/Foundation.h>
#import <ImageIO/ImageIO.h>
#import <CoreGraphics/CoreGraphics.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>
struct Image { int w=0,h=0; std::vector<unsigned char> p; };
static Image lire(NSString* chemin){
    Image im;
    auto s=CGImageSourceCreateWithURL((__bridge CFURLRef)[NSURL fileURLWithPath:chemin],nullptr);
    if(!s)return im;
    auto g=CGImageSourceCreateImageAtIndex(s,0,nullptr);CFRelease(s);
    if(!g)return im;
    im.w=int(CGImageGetWidth(g));im.h=int(CGImageGetHeight(g));im.p.resize(size_t(im.w)*im.h*4);
    auto e=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    auto x=CGBitmapContextCreate(im.p.data(),im.w,im.h,8,im.w*4,e,uint32_t(kCGImageAlphaNoneSkipLast));
    CGContextSetBlendMode(x,kCGBlendModeCopy);CGContextDrawImage(x,CGRectMake(0,0,im.w,im.h),g);
    CGContextRelease(x);CGColorSpaceRelease(e);CGImageRelease(g);
    return im;
}
static int pire(NSString* a,NSString* b,const char* nom){
    const auto x=lire(a),y=lire(b);
    if(!x.w||x.w!=y.w||x.h!=y.h){printf("%-44s : images illisibles ou de tailles différentes\n",nom);return 255;}
    int m=0;double somme=0,carre=0;size_t plus=0;
    for(size_t i=0;i<x.p.size();i+=4){
        int ici=0;
        for(int k=0;k<3;++k){const int d=std::abs(int(x.p[i+k])-int(y.p[i+k]));ici=std::max(ici,d);somme+=d;carre+=d*d;}
        m=std::max(m,ici);plus+=ici>1;
    }
    const double n=3.*x.w*x.h;
    printf("%-44s : écart le plus grand %3d/255, moyen %.4f/255, pixels à plus de 1/255 : %zu (%.4f %%), PSNR %.2f dB\n",
        nom,m,somme/n,plus,300.*double(plus)/n,carre>0?10*std::log10(255.*255.*n/carre):99.);
    return m;
}
int main(int n,char** a){
    @autoreleasepool{
        if(n==3)return pire(@(a[1]),@(a[2]),[@(a[2]) lastPathComponent].UTF8String)>1;
        if(n!=4||strcmp(a[1],"--dossiers"))return 2;
        const auto instant=[](NSString* f){const auto t=f.stringByDeletingPathExtension;const auto r=[t rangeOfString:@"-"];return std::string(r.location==NSNotFound?t.UTF8String:[t substringFromIndex:r.location+1].UTF8String);};
        std::map<std::string,NSString*> temoins;
        auto lire=[&](NSString* d){return [[[NSFileManager.defaultManager contentsOfDirectoryAtPath:d error:nil] pathsMatchingExtensions:@[@"png"]] sortedArrayUsingSelector:@selector(compare:)];};
        for(NSString* f in lire(@(a[2])))temoins.emplace(instant(f),f);
        int comparees=0,ratees=0,sans=0;
        for(NSString* f in lire(@(a[3]))){
            const auto t=temoins.find(instant(f));
            if(t==temoins.end()){++sans;printf("%-44s : pas de témoin\n",f.UTF8String);continue;}
            ++comparees;
            ratees+=pire([@(a[2]) stringByAppendingPathComponent:t->second],[@(a[3]) stringByAppendingPathComponent:f],f.UTF8String)>1;
        }
        printf("%d photos comparées, %d à plus de 1/255, %d sans témoin\n",comparees,ratees,sans);
        return ratees||sans?1:0;
    }
}
