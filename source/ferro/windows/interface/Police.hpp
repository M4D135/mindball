#pragma once
#include "essai/trip/Nom.hpp"
#include "Toile.hpp"
#include "Consignes.hpp"
#include <stdexcept>
#include <string>
#include <string_view>
#ifdef __APPLE__
#include <CoreText/CoreText.h>
#endif

namespace ui::toile {
struct Mesure { double largeur,haut,bas; };

// Proportions de la ligne du menu d’origine, mesurées sur le Mac.
// Sous Windows, GDI dessine le masque avec une police locale.
inline Mesure mesureLigne(double largeur,double corps,bool gras){
    return {largeur,corps*(gras?.975:.952),corps*(gras?.217:.213)};
}

#ifdef _WIN32
inline std::wstring unicode(std::string_view s){
    const int n=MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),nullptr,0);
    std::wstring u(n,L'\0');
    if(n)MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),u.data(),n);
    return u;
}
inline std::string minusculesTrip(const char* s){
    std::wstring u=unicode(s);
    if(u.empty())return {};
    CharLowerBuffW(u.data(),DWORD(u.size()));
    CharUpperBuffW(u.data(),1);
    const int n=WideCharToMultiByte(CP_UTF8,0,u.data(),int(u.size()),nullptr,0,nullptr,nullptr);
    std::string t(n,'\0');
    WideCharToMultiByte(CP_UTF8,0,u.data(),int(u.size()),t.data(),n,nullptr,nullptr);
    return t;
}

// L'anticrénelage LCD coloré d'une fenêtre opaque ne convient pas à une
// texture transparente. On rasterise chaque ligne comme un masque gris à
// triple définition, puis on l'applique à la couleur avec son propre alpha.
class Police {
    static constexpr int N=3;
    HDC dc{};
    HFONT police{};
    HFONT initiale{};
    TEXTMETRICW mesures{};
    bool titre, pause, arial=false;
    double consigne, bouton, entete, legende;
    struct Ligne {
        std::wstring texte;
        std::vector<int> pas;
        int largeur=0;
    };
    // ExtTextOut ne rapproche pas les paires de capitales tout seul.
    // Le centrage et le tracé doivent partager la même avance.
    Ligne composer(std::string_view s) const {
        Ligne l{unicode(s)};
        SIZE dim{};
        const auto& u=l.texte;
        if(arial&&legende>0.){
            l.largeur=pasLegende(u,legende,l.pas);
            if(l.largeur>0)return l;
        }
        if(consigne>0.){
            l.largeur=pasConsigne(u,consigne,l.pas);
            if(l.largeur>0)return l;
        }
        // En haut à gauche, garder le point de départ choisi par le jeu.
        // Seule la progression des lettres rejoint celle des boutons.
        if(bouton>0.||(entete>0.&&titrePause(u))){
            l.largeur=pasBouton(u,bouton>0.?bouton:entete,l.pas);
            if(l.largeur>0)return l;
        }
        GetTextExtentPoint32W(dc,u.data(),int(u.size()),&dim);
        l.largeur=dim.cx;
        if(!titre||u.size()<2||!std::all_of(u.begin(),u.end(),[](wchar_t c){return c>=L'A'&&c<=L'Z';}))return l;
        const DWORD n=GetKerningPairsW(dc,0,nullptr);
        if(!n)return l;
        std::vector<KERNINGPAIR> paires(n);
        const auto count=GetKerningPairsW(dc,n,paires.data());
        if(!count)return l;
        for(size_t i=1;i<u.size();++i){
            const auto fin=paires.begin()+count;
            const auto paire=std::find_if(paires.begin(),fin,[&](const KERNINGPAIR& p){
                return p.wFirst==u[i-1]&&p.wSecond==u[i];
            });
            if(paire==fin||!paire->iKernAmount)continue;
            if(l.pas.empty()){
                std::vector<int> cumul(u.size());
                if(!GetTextExtentExPointW(dc,u.data(),int(u.size()),0,nullptr,cumul.data(),&dim))return l;
                for(size_t j=u.size()-1;j>0;--j)cumul[j]-=cumul[j-1];
                l.pas=std::move(cumul);
            }
            l.pas[i-1]+=paire->iKernAmount;
            l.largeur+=paire->iKernAmount;
        }
        return l;
    }
public:
    Police(double taille,bool gras,bool ligne=false,bool centre=false,bool enPause=false)
        :titre(gras),pause(enPause),consigne(ligne&&!gras?taille*N:0.),bouton(centre&&gras?taille*N:0.),
         entete(ligne&&gras?taille*N:0.),legende(centre&&!gras?taille*N:0.){
        dc=CreateCompatibleDC(nullptr);
        if(!dc)throw std::runtime_error(TRIP_NOM " : contexte de texte indisponible");
        auto creer=[&](const wchar_t* famille){
            return CreateFontW(-std::max(1,int(std::lround(taille*N))),0,0,0,gras?FW_BOLD:FW_NORMAL,
                FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_TT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,
                DEFAULT_PITCH|FF_SWISS,famille);
        };
        police=creer(L"Helvetica Neue");
        initiale=static_cast<HFONT>(SelectObject(dc,police));
        wchar_t famille[LF_FACESIZE]{};
        if(!GetTextFaceW(dc,LF_FACESIZE,famille)||lstrcmpiW(famille,L"Helvetica Neue")){
            if(initiale)SelectObject(dc,initiale);
            if(police)DeleteObject(police);
            police=creer(L"Arial");
            arial=true;
            initiale=static_cast<HFONT>(SelectObject(dc,police));
        }
        GetTextMetricsW(dc,&mesures);
        SetTextAlign(dc,TA_LEFT|TA_BASELINE);
        SetTextColor(dc,RGB(255,255,255));
        SetBkColor(dc,RGB(0,0,0));
    }
    Police(const Police&)=delete;
    ~Police(){
        if(initiale)SelectObject(dc,initiale);
        DeleteDC(dc);
        if(police)DeleteObject(police);
    }
    Mesure mesurer(std::string_view s) const {
        return {double(composer(s).largeur)/N,double(mesures.tmAscent)/N,double(mesures.tmDescent)/N};
    }
    void tracer(Image& img,std::string_view s,double x,double base,FLinearColor c) const {
        if(s.empty()||c.A<=0)return;
        const auto ligne=composer(s);
        const auto& u=ligne.texte;
        const Mesure m{double(ligne.largeur)/N,double(mesures.tmAscent)/N,double(mesures.tmDescent)/N};
        const int px=int(std::floor(x))-2,py=int(std::floor(base-m.haut))-2;
        const int w=int(std::ceil(m.largeur))+6,h=int(std::ceil(m.haut+m.bas))+6;
        BITMAPINFO b{};
        b.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
        b.bmiHeader.biWidth=w*N;b.bmiHeader.biHeight=-h*N;
        b.bmiHeader.biPlanes=1;b.bmiHeader.biBitCount=32;b.bmiHeader.biCompression=BI_RGB;
        void* masque{};
        const auto surface=CreateDIBSection(dc,&b,DIB_RGB_COLORS,&masque,nullptr,0);
        if(!surface)throw std::runtime_error(TRIP_NOM " : masque de texte indisponible");
        const auto avant=SelectObject(dc,surface);
        RECT aire{0,0,w*N,h*N};
        const int retrait=pause?retraitTitrePause(u,entete/N,arial):0;
        ExtTextOutW(dc,int(std::lround((x-px)*N))-retrait,int(std::lround((base-py)*N)),ETO_OPAQUE,&aire,u.data(),UINT(u.size()),ligne.pas.empty()?nullptr:ligne.pas.data());
        GdiFlush();
        const auto* lignes=static_cast<const std::uint8_t*>(masque);
        // Compenser le repli Arial uniquement sur les lignes aux avances
        // calibrées. Le compteur, les petits corps et les autres polices
        // gardent le masque d'origine.
        const bool centre=bouton>0.;
        const bool grandTitre=entete>0. && titrePause(u) && !estEtape(u);
        const double corps=(centre?bouton:grandTitre?entete:std::max(consigne,legende))/N;
        const double renfort=arial&&!ligne.pas.empty()?std::clamp((corps-10.)*.1,0.,1.):0.;
        const double contraste=pause&&arial&&!ligne.pas.empty()
            ?contrastePause(u,std::max(entete/N,corps),titre,centre,c.A):0.;
        const double outil=centre?renfortOutil(u,corps,pause,arial):0.;
        const auto couverture=[&](int x0,int y0){
            const auto* p=lignes+4*(y0*w*N+x0);
            unsigned cumul=0,renforce=0;
            for(int t=0;t<N;++t)for(int r=0;r<N;++r){
                const auto* q=p+4*(t*w*N+r);
                cumul+=*q;
                if(renfort>0.)renforce+=titre
                    ?encreGrasse(q,x0+r,y0+t,w*N,centre)
                    :encreConsigne(q,4*w*N,x0+r+1<w*N,y0+t+1<h*N);
            }
            return (cumul*(1.-renfort)+renforce*renfort)/(N*N*255);
        };
        img.region({double(px),double(py),double(w),double(h)},0,[&](int i,int j){
            const int x0=(i-px)*N, y0=(j-py)*N;
            double a=couverture(x0,y0);
            if(outil>0.&&x0+N<w*N)
                a=encreOutil(a,couverture(x0+N,y0),outil);
            if(a>0.)img.deposer(i,j,c,encrePause(a,contraste));
        });
        SelectObject(dc,avant);
        DeleteObject(surface);
    }
};
#elif defined(__APPLE__)
// Permet de tester exactement la même toile et les mêmes clics sur le Mac du
// développement, avec les glyphes de la version de référence.
inline std::string minusculesTrip(const char* s){
    auto src=CFStringCreateWithCString(nullptr,s,kCFStringEncodingUTF8);
    auto m=CFStringCreateMutableCopy(nullptr,0,src);
    CFRelease(src);
    CFStringLowercase(m,nullptr);
    if(CFStringGetLength(m)){
        const auto u=CFStringGetCharacterAtIndex(m,0);
        auto tete=CFStringCreateMutable(nullptr,0);
        CFStringAppendCharacters(tete,&u,1);
        CFStringUppercase(tete,nullptr);
        CFStringReplace(m,CFRangeMake(0,1),tete);
        CFRelease(tete);
    }
    char texte[256]{};
    CFStringGetCString(m,texte,sizeof texte,kCFStringEncodingUTF8);CFRelease(m);
    return texte;
}
class Police {
    CTFontRef police;
    CTLineRef composer(std::string_view s) const{
        auto texte=CFStringCreateWithBytes(nullptr,reinterpret_cast<const UInt8*>(s.data()),s.size(),kCFStringEncodingUTF8,false);
        const void* cles[]={kCTFontAttributeName,kCTForegroundColorFromContextAttributeName};
        const void* valeurs[]={police,kCFBooleanTrue};
        auto attributs=CFDictionaryCreate(nullptr,cles,valeurs,2,&kCFTypeDictionaryKeyCallBacks,&kCFTypeDictionaryValueCallBacks);
        auto riche=CFAttributedStringCreate(nullptr,texte,attributs);
        auto ligne=CTLineCreateWithAttributedString(riche);
        CFRelease(riche);CFRelease(attributs);CFRelease(texte);
        return ligne;
    }
public:
    Police(double taille,bool gras):police(CTFontCreateWithName(gras?CFSTR("HelveticaNeue-Bold"):CFSTR("HelveticaNeue"),taille,nullptr)){}
    Police(const Police&)=delete;
    ~Police(){CFRelease(police);}
    Mesure mesurer(std::string_view s) const{
        auto ligne=composer(s);
        CGFloat a=0,b=0;
        const double w=CTLineGetTypographicBounds(ligne,&a,&b,nullptr);
        CFRelease(ligne);
        return {w,a,b};
    }
    void tracer(Image& img,std::string_view s,double x,double base,FLinearColor c) const{
        if(s.empty()||c.A<=0)return;
        auto espace=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        auto ctx=CGBitmapContextCreate(img.pixels.data(),img.w,img.h,8,img.w*4,espace,
            std::uint32_t(kCGBitmapByteOrder32Little)|kCGImageAlphaPremultipliedFirst);
        CGColorSpaceRelease(espace);
        if(!ctx)throw std::runtime_error(TRIP_NOM " : masque de texte indisponible");
        auto ligne=composer(s);
        CGContextSetRGBFillColor(ctx,c.R,c.G,c.B,c.A);
        CGContextSetTextPosition(ctx,x,img.h-base);
        CTLineDraw(ligne,ctx);
        CFRelease(ligne);
        CGContextRelease(ctx);
    }
};
#else
#error "La toile nécessite GDI sous Windows ou CoreText pour sa comparaison sur Mac."
#endif

struct Libelle {
    Rectangle cadre;
    double corps;
    float couleur[4];
    std::uint32_t largeur,hauteur;
};
static_assert(sizeof(Libelle)==64 && offsetof(Libelle,couleur)==40);
extern "C" bool trip_libelle(const Libelle&,const char*,std::size_t,bool,bool,std::uint8_t*,std::size_t,bool);

#ifdef TRIP_IMPRIMER_LIBELLES
void relever(const FString&,bool,double);
#endif

inline void FDrawCanvas::ecrire(Rectangle r,const FString& s,double taille,FLinearColor c,bool gras,bool centre){
    if(s.empty()||c.A<=0)return;
#ifdef TRIP_IMPRIMER_LIBELLES
    relever(s,gras,taille*k);return;
#endif
    const auto corps=std::clamp(std::round(taille*k*1.16),5.,256.)*ctx.dpi;
    {
        const auto encre=srgb(c);
        const Libelle l{r,corps,{encre.R,encre.G,encre.B,encre.A},std::uint32_t(ctx.w),std::uint32_t(ctx.h)};
        if(trip_libelle(l,s.data(),s.size(),gras,centre,ctx.pixels.data(),ctx.pixels.size(),pause))return;
    }
#ifdef _WIN32
    Police police(corps,gras,!centre,centre,pause);
    const auto m=mesureLigne(police.mesurer(s).largeur,corps,gras);
#else
    Police police(corps,gras);
    const auto m=police.mesurer(s);
#endif
    const double e=centre?std::min({1.,r.w/std::max(1.,m.largeur),r.h/std::max(1.,m.haut+m.bas)}):1.;
    const double x=centre?r.x+.5*(r.w-m.largeur*e):r.x;
    const double base=centre?r.y+.5*(r.h+(m.haut-m.bas)*e):r.y+m.haut;
#ifdef _WIN32
    if(e<1.)Police(corps*e,gras,!centre,centre,pause).tracer(ctx,s,x,base,srgb(c));
#else
    if(e<1.)Police(corps*e,gras).tracer(ctx,s,x,base,srgb(c));
#endif
    else police.tracer(ctx,s,x,base,srgb(c));
}

inline float paragrapheTrip(FDrawCanvas& c,float x,float y,float w,const char* texte,float taille,
                             FLinearColor couleur,bool gras,bool montrer,bool centre=false){
    const double corps=taille*c.k*1.16,ligne=std::ceil(corps*1.36),dpi=c.ctx.dpi;
    Police police(corps*dpi,gras);
    const std::string_view s(texte);
    struct Mot {std::size_t debut,fin;double largeur;};
    std::vector<Mot> mots;
    for(std::size_t i=0;i<s.size();){
        auto fin=s.find(' ',i);
        if(fin==s.npos)fin=s.size();
        mots.push_back({i,fin,police.mesurer(s.substr(i,fin-i)).largeur});
        i=fin+1;
    }
    const double espace=police.mesurer(" ").largeur;
    auto couper=[&](double limite,bool peindre){
        int n=0;
        for(std::size_t i=0;i<mots.size();++n){
            const auto debut=mots[i].debut;
            double longueur=mots[i++].largeur;
            while(i<mots.size() && longueur+espace+mots[i].largeur<=limite)
                longueur+=espace+mots[i++].largeur;
            if(peindre){
                auto l=s.substr(debut,mots[i-1].fin-debut);
                const double dx=centre?.5*(w*c.sx*dpi-police.mesurer(l).largeur):0.;
                police.tracer(c.ctx,l,x*c.sx*dpi+dx,(y*c.sy+n*ligne+corps*.98)*dpi,srgb(couleur));
            }
        }
        return n;
    };
    double largeur=w*c.sx*dpi;
    for(const int n=couper(largeur,false);n>1 && largeur>.5*w*c.sx*dpi && couper(.98*largeur,false)==n;)largeur*=.98;
    return float(couper(largeur,montrer)*ligne/c.sy);
}
}
