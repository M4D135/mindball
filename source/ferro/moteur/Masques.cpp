// Les PNG ORME ne sont pas des images à afficher : le canal A contient
// l'émission et ne doit jamais prémultiplier les trois autres canaux.
#include <zlib.h>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <vector>
#include <string>

using Octet=unsigned char;
using Donnees=std::vector<Octet>;
static uint32_t lire(const Octet* p){
    return uint32_t(p[0])<<24|uint32_t(p[1])<<16|uint32_t(p[2])<<8|uint32_t(p[3]);
}
static Octet paeth(int a,int b,int c){
    const int p=a+b-c, pa=std::abs(p-a),pb=std::abs(p-b),pc=std::abs(p-c);
    return Octet(pa<=pb&&pa<=pc?a:pb<=pc?b:c);
}
static Donnees rgba(const Donnees& png,unsigned cible){
    constexpr std::array<Octet,8> signature{137,80,78,71,13,10,26,10};
    if(png.size()<45||!std::equal(signature.begin(),signature.end(),png.begin())
        ||lire(&png[8])!=13||std::string(png.begin()+12,png.begin()+16)!="IHDR")
        throw std::runtime_error("En-tête PNG invalide");
    const unsigned w=lire(&png[16]), h=lire(&png[20]);
    if(w!=h||w>8192||w<cible||w%cible||png[24]!=8||png[25]!=6||png[26]||png[27]||png[28])
        throw std::runtime_error("Le PNG ORME doit être carré, RGBA8 non entrelacé");
    Donnees zip;
    for(size_t i=8;i+12<=png.size();){
        const uint32_t n=lire(&png[i]);
        if(n>png.size()-i-12)throw std::runtime_error("Bloc PNG tronqué");
        const std::string type(png.begin()+i+4,png.begin()+i+8);
        if(type=="IDAT")zip.insert(zip.end(),png.begin()+i+8,png.begin()+i+8+n);
        if(type=="IEND")break;
        i+=12+size_t(n);
    }
    const size_t rang=size_t(w)*4+1;
    Donnees pixels(rang*h);
    uLongf longueur=pixels.size();
    if(uncompress(pixels.data(),&longueur,zip.data(),zip.size())!=Z_OK||longueur!=pixels.size())
        throw std::runtime_error("Pixels PNG incomplets");
    for(unsigned y=0;y<h;++y){
        auto* ligne=pixels.data()+y*rang+1;
        const int filtre=ligne[-1];
        if(filtre>4)throw std::runtime_error("Filtre PNG inconnu");
        if(filtre==0)continue;
        const auto* precedent=y?ligne-rang:nullptr;
        for(unsigned x=0;x<w*4;++x){
            int a=x>=4?ligne[x-4]:0,b=y?precedent[x]:0,c=y&&x>=4?precedent[x-4]:0;
            ligne[x]+=filtre==1?a:filtre==2?b:filtre==3?(a+b)/2:paeth(a,b,c);
        }
    }
    const unsigned k=w/cible, nb=k*k;
    Donnees out(size_t(cible)*cible*4);
    for(unsigned y=0;y<cible;++y)for(unsigned x=0;x<cible;++x){
        unsigned sum[4]={};
        for(unsigned j=0;j<k;++j){
            const auto* p=pixels.data()+(y*k+j)*rang+x*k*4+1;
            for(unsigned i=0;i<k;++i)for(int c=0;c<4;++c)sum[c]+=p[i*4+c];
        }
        for(int c=0;c<4;++c)out[(y*cible+x)*4+c]=Octet((sum[c]+nb/2)/nb);
    }
    return out;
}
int main(int argc,char** argv){
    if(argc!=3)return 2;
    try{
        std::ifstream src(argv[1],std::ios::binary);
        const auto out=rgba(Donnees(std::istreambuf_iterator<char>(src),{}),512);
        std::ofstream dst(argv[2],std::ios::binary|std::ios::trunc);
        if(!dst.write(reinterpret_cast<const char*>(out.data()),out.size()))throw std::runtime_error("Écriture ORME");
    }catch(const std::exception& e){std::cerr<<argv[1]<<": "<<e.what()<<"\n";return 1;}
}
