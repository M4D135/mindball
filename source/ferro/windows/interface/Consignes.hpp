#pragma once
#include <string_view>
#include <vector>

// Les avances, le crénage et le contraste du masque de secours sont dans
// ferro_arcade::lettrage::consignes. Une avance par unité de texte native.
namespace ui::toile {
extern "C" {
    int ferro_avances(int,const wchar_t*,size_t,double,int*);
    bool ferro_etape_pause(const wchar_t*,size_t);
    bool ferro_titre_pause(const wchar_t*,size_t);
    int ferro_retrait_pause(const wchar_t*,size_t,double,bool);
    double ferro_contraste_pause(const wchar_t*,size_t,double,bool,bool,float);
    double ferro_renfort_outil(const wchar_t*,size_t,double,bool,bool);
    unsigned ferro_encre_consigne(const unsigned char*,int,bool,bool);
    unsigned ferro_encre_grasse(const unsigned char*,int,int,int,bool);
    double ferro_encre_pause(double,double);
    double ferro_encre_outil(double,double,double);
}
inline int avances(int mode,std::wstring_view s,double corps,std::vector<int>& pas){
    pas.resize(s.size());
    const int largeur=ferro_avances(mode,s.data(),s.size(),corps,pas.data());
    if(!largeur)pas.clear();
    return largeur;
}
inline int pasConsigne(std::wstring_view s,double t,std::vector<int>& p){return avances(0,s,t,p);}
inline int pasLegende(std::wstring_view s,double t,std::vector<int>& p){return avances(1,s,t,p);}
inline int pasBouton(std::wstring_view s,double t,std::vector<int>& p){return avances(2,s,t,p);}
inline bool estEtape(std::wstring_view s){return ferro_etape_pause(s.data(),s.size());}
inline bool titrePause(std::wstring_view s){return ferro_titre_pause(s.data(),s.size());}
inline int retraitTitrePause(std::wstring_view s,double t,bool a){return ferro_retrait_pause(s.data(),s.size(),t,a);}
inline double contrastePause(std::wstring_view s,double t,bool g,bool c,float a){return ferro_contraste_pause(s.data(),s.size(),t,g,c,a);}
inline double renfortOutil(std::wstring_view s,double t,bool p,bool a){return ferro_renfort_outil(s.data(),s.size(),t,p,a);}
inline unsigned encreConsigne(const unsigned char* p,int pas,bool d,bool b){return ferro_encre_consigne(p,pas,d,b);}
inline unsigned encreGrasse(const unsigned char* p,int x,int y,int w,bool c){return ferro_encre_grasse(p,x,y,w,c);}
inline double encrePause(double c,double k){return ferro_encre_pause(c,k);}
inline double encreOutil(double c,double d,double f){return ferro_encre_outil(c,d,f);}
}
