#pragma once
#include <windows.h>
#include <gdiplus.h>
#undef interface // Le SDK COM le définit ; son::interface est une fonction C++.

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <memory>
#include <string>

#include "../RouteVoyage.hpp"
#include <optional>

namespace win {
enum class CibleAccueil { Aucune, Voyage, Infini, Nouveau, Aide, Options, Demo };
class ImagePont {
    ULONG_PTR session=0;
    std::unique_ptr<Gdiplus::Image> photo;
public:
    ImagePont()=default;
    ImagePont(const ImagePont&)=delete;
    ImagePont& operator=(const ImagePont&)=delete;
    ~ImagePont(){photo.reset();if(session)Gdiplus::GdiplusShutdown(session);}
    void ouvrir(const std::filesystem::path& fichier){
        Gdiplus::GdiplusStartupInput config;
        if(!session&&Gdiplus::GdiplusStartup(&session,&config,nullptr)!=Gdiplus::Ok)return;
        auto originale=std::make_unique<Gdiplus::Image>(fichier.c_str());
        if(originale->GetLastStatus()==Gdiplus::Ok&&originale->GetWidth()>0&&originale->GetHeight()>0)
            photo=std::move(originale);
    }
    Gdiplus::Image* image()const{return photo.get();}
};
struct Accueil {
    int w,h;
    bool reprise,infiniChoisi,avertissement;
    CibleAccueil focus=CibleAccueil::Aucune;
    int langue=0;
    std::wstring version;
    std::optional<routevoyage::Action> route;
    bool secondaire=false;
    const wchar_t* libelleSecondaire=nullptr;
    bool confort=false;
    bool deuxRoutes()const{return !route?reprise:secondaire;}
    const wchar_t* tr(const wchar_t* fr,const wchar_t* en,const wchar_t* es)const{return langue==1?en:langue==2?es:fr;}
    bool vertical() const {return h>w;}
    struct Rect {
        float x,y,w,h;
        bool contient(float a,float b)const{return a>=x&&a<x+w&&b>=y&&b<y+h;}
    };
    float sx()const{return w/(vertical()?440.f:1280.f);}
    float sy()const{return h/(vertical()?956.f:720.f);}
    float marge()const{return vertical()?24.f:42.f;}
    Rect panneau()const{return vertical()?Rect{24,175,392,244}:Rect{543,97,695,473};}
    Rect photo()const{auto p=panneau();return {p.x+5,p.y+7,p.w-10,p.h-14};}
    float coin()const{return vertical()?20.f:38.f;}
    // Même recadrage cover que le pupitre Metal, centre vertical 0,49.
    Rect recadrage(float largeur,float hauteur)const{
        const auto p=photo();
        const float iw=p.w*sx(),ih=p.h*sy(),k=std::max(iw/largeur,ih/hauteur);
        return {p.x*sx()+(iw-largeur*k)*.5f,p.y*sy()+ih*.5f-hauteur*k*.49f,largeur*k,hauteur*k};
    }
    Rect carte(bool infini)const{return vertical()?Rect{24,476+(infini?149.f:0.f),392,134}:
        Rect{42,273+(infini?144.f:0.f),461,130};}
    Rect action(bool infini)const{
        const auto r=carte(infini);
        return {r.x+(vertical()?71.f:82.f),r.y+r.h-38,!infini&&deuxRoutes()?147.f:188.f,28};
    }
    Rect nouveau()const{
        const auto r=carte(false),a=action(false);
        const auto x=a.x+a.w+10;
        return {x,a.y,r.x+r.w-14-x,28};
    }
    Rect demo()const{return vertical()?Rect{33,783,177,68}:Rect{51,612,269,44};}
    Rect aide()const{return vertical()?Rect{219,783,80,68}:Rect{329,612,126,44};}
    Rect options()const{return vertical()?Rect{308,783,90,68}:Rect{464,612,143,44};}
    CibleAccueil cible(int x,int y)const{
        if(sx()<=0||sy()<=0)return CibleAccueil::Aucune;
        const float a=x/sx(),b=y/sy();
        if(deuxRoutes()&&nouveau().contient(a,b))return CibleAccueil::Nouveau;
        if(carte(false).contient(a,b))return CibleAccueil::Voyage;
        if(carte(true).contient(a,b))return CibleAccueil::Infini;
        if(aide().contient(a,b))return CibleAccueil::Aide;
        if(options().contient(a,b))return CibleAccueil::Options;
        if(demo().contient(a,b))return CibleAccueil::Demo;
        return CibleAccueil::Aucune;
    }
    void dessiner(HDC dc,int sas,Gdiplus::Image* image)const{
        if(sx()<=0||sy()<=0)return;
        using namespace Gdiplus;
        const bool v=vertical();
        const float W=v?440.f:1280.f,m=marge(),u=std::min(sx(),sy()),trait=std::max(1.f,u);
        constexpr COLORREF nuit=RGB(7,22,35),encre=RGB(246,251,255),calme=RGB(201,221,238),
          cyan=RGB(83,232,218),ambre=RGB(255,168,97),glace=RGB(182,222,255);
        const auto X=[&](float x){return int(std::lround(x*sx()));};
        const auto Y=[&](float y){return int(std::lround(y*sy()));};
        const auto pixels=[&](Rect r){return RectF(r.x*sx(),r.y*sy(),r.w*sx(),r.h*sy());};
        const auto ton=[](COLORREF c,BYTE alpha=255){return Color(alpha,GetRValue(c),GetGValue(c),GetBValue(c));};
        const auto arrondi=[](GraphicsPath& p,RectF r,float rayon){
            const auto d=std::min({rayon*2,r.Width,r.Height});
            p.AddArc(r.X,r.Y,d,d,180.f,90.f);
            p.AddArc(r.GetRight()-d,r.Y,d,d,270.f,90.f);
            p.AddArc(r.GetRight()-d,r.GetBottom()-d,d,d,0.f,90.f);
            p.AddArc(r.X,r.GetBottom()-d,d,d,90.f,90.f);
            p.CloseFigure();
        };
        const Rect barre{m,v?774.f:603.f,W-2*m,v?87.f:62.f};
        const Rect identite{m,15,134,34},edition{W-m-166,15,166,34};
        const Rect alerte{v?24.f:m,v?911.f:677.f,v?392.f:410.f,31};
        const float band=v?57.f:68.f;
        const auto disponible=[&](bool infini){return infini||route!=routevoyage::Action::Aucune;};
        {
            Graphics g(dc);
            g.SetSmoothingMode(SmoothingModeAntiAlias);
            g.Clear(Color(255,7,18,35));
            // La lumière et les couleurs proviennent du pont lui-même. Une seule
            // miniature suffit pour la diffusion, même sur un grand écran.
            Bitmap lueur(14,9,PixelFormat32bppPARGB);
            bool diffuse=false;
            if(image&&!confort&&lueur.GetLastStatus()==Ok){
                Graphics miniature(&lueur);
                miniature.SetInterpolationMode(InterpolationModeBilinear);
                diffuse=miniature.DrawImage(image,0,0,14,9)==Ok;
            }
            const auto reflet=[&](RectF r,float zoom){
                if(!diffuse)return;
                const float a=14.f/w,b=9.f/h;
                const float x=a*(r.X+r.Width*(1-zoom)*.5f),y=b*(r.Y+r.Height*(1-zoom)*.5f);
                ImageAttributes bord;
                bord.SetWrapMode(WrapModeTileFlipXY);
                g.DrawImage(&lueur,r,x,y,r.Width*a*zoom,r.Height*b*zoom,UnitPixel,&bord);
            };
            g.SetInterpolationMode(InterpolationModeBilinear);
            reflet(RectF(0,0,float(w),float(h)),1.f);
            LinearGradientBrush voile(PointF(0,0),PointF(float(w),float(h)),
                Color(188,3,18,39),Color(232,6,16,31));
            g.FillRectangle(&voile,0,0,w,h);

            // Toute la géométrie est arrondie en pixels physiques pour ne pas
            // écraser les angles dans les fenêtres portrait raccourcies.
            enum class Matiere {Verre,Carte,Active,Action};
            const auto panneauVerre=[&](Rect cadre,float rayon,COLORREF teinte,Matiere mat,CibleAccueil cible=CibleAccueil::Aucune){
                const auto r=pixels(cadre);
                const bool action=mat==Matiere::Action,active=mat==Matiere::Active;
                const bool carte=active||mat==Matiere::Carte;
                GraphicsPath forme;
                arrondi(forme,r,rayon*u);
                if(carte&&!confort){
                    auto ombre=r;
                    ombre.Y+=4*u;
                    GraphicsPath sousFace;
                    arrondi(sousFace,ombre,rayon*u);
                    SolidBrush fond(Color(44,0,4,15));
                    g.FillPath(&fond,&sousFace);
                    const auto etat=g.Save();
                    g.SetClip(&forme);
                    reflet(r,.88f);
                    g.Restore(etat);
                }
                const auto haut=PointF(r.X,r.Y),bas=PointF(r.X,r.GetBottom());
                const auto opacite=confort?245:(carte?211:154);
                LinearGradientBrush fond(haut,bas,action?ton(teinte):Color(opacite,24,46,68),
                    action?ton(teinte,225):Color(opacite,6,18,34));
                g.FillPath(&fond,&forme);
                if(active){
                    LinearGradientBrush halo(haut,PointF(r.GetRight(),r.GetBottom()),ton(teinte,58),ton(teinte,5));
                    g.FillPath(&halo,&forme);
                }
                if(!confort){
                    // Éclat directionnel puis retour de lumière au bas du verre.
                    LinearGradientBrush refletHaut(haut,bas,ton(encre,0),ton(encre,0));
                    const Color tons[]={ton(encre,action?108:45),ton(glace,action?32:10),ton(glace,0),ton(teinte,17)};
                    const REAL positions[]={0.f,.18f,.64f,1.f};
                    refletHaut.SetInterpolationColors(tons,positions,4);
                    g.FillPath(&refletHaut,&forme);
                }
                LinearGradientBrush bord(haut,PointF(r.GetRight(),r.GetBottom()),ton(encre,180),ton(teinte,60));
                const Color gamme[]={ton(encre,196),ton(teinte,active?240:95),ton(teinte,active?143:36),ton(glace,157)};
                const REAL points[]={0.f,.29f,.68f,1.f};
                bord.SetInterpolationColors(gamme,points,4);
                Pen ourlet(&bord,trait*(active?1.6f:1.f));
                g.DrawPath(&ourlet,&forme);
                if(cible!=CibleAccueil::Aucune&&focus==cible){
                    auto externe=r;
                    externe.Inflate(3*u,3*u);
                    GraphicsPath contour;
                    arrondi(contour,externe,(rayon+3)*u);
                    Pen selection(ton(encre),std::max(1.5f,u*2));
                    g.DrawPath(&selection,&contour);
                }
            };
            const auto hublot=panneau();
            panneauVerre(hublot,28,glace,Matiere::Carte);
            const auto etat=g.Save();
            GraphicsPath masque;
            const auto vitre=pixels(photo());
            arrondi(masque,vitre,22*u);
            g.SetClip(&masque);
            if(image){
                const auto r=recadrage(float(image->GetWidth()),float(image->GetHeight()));
                g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
                g.SetPixelOffsetMode(PixelOffsetModeHalf);
                g.DrawImage(image,RectF(r.x,r.y,r.w,r.h));
            }else{
                // Même repli filaire en l'absence de la photo du jeu.
                const float cx=vitre.X+vitre.Width*.54f,cy=vitre.Y+vitre.Height*.53f;
                Pen gauche(ton(cyan),trait),droite(ton(ambre),trait);
                for(float t:{.05f,.28f,.49f,.65f,.78f,.86f,.92f,.96f,.99f}){
                    const float x=std::lerp(vitre.X,cx,t),a=std::lerp(vitre.GetRight(),cx,t);
                    const float y=std::lerp(vitre.Y,cy,t),b=std::lerp(vitre.GetBottom(),cy,t);
                    g.DrawLine(&gauche,x,b,x,y);g.DrawLine(&gauche,x,y,a,y);
                    g.DrawLine(&droite,a,y,a,b);g.DrawLine(&droite,x,b,a,b);
                }
            }
            g.Restore(etat);
            Pen filet(ton(encre,110),trait);
            g.DrawPath(&filet,&masque);

            panneauVerre(identite,17,glace,Matiere::Verre);
            if(!version.empty())panneauVerre(edition,17,glace,Matiere::Verre);
            SolidBrush balise(ton(cyan));
            g.FillEllipse(&balise,(m+19)*sx()-4*u,32*sy()-4*u,8*u,8*u);
            const float hauteur=v?151.f:200.f;
            Pen guide(ton(cyan),3*trait),point(ton(ambre),3*trait);
            guide.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
            point.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
            g.DrawLine(&guide,m*sx(),hauteur*sy(),(m+38)*sx(),hauteur*sy());
            g.DrawLine(&point,(m+47)*sx(),hauteur*sy(),(m+56)*sx(),hauteur*sy());

            for(bool infini:{false,true}){
                const auto r=carte(infini);
                const auto accent=infini?cyan:ambre;
                const bool choisie=infini==infiniChoisi;
                panneauVerre(r,22,accent,choisie?Matiere::Active:Matiere::Carte,
                             infini?CibleAccueil::Infini:CibleAccueil::Voyage);
                panneauVerre(action(infini),14,accent,choisie&&disponible(infini)?Matiere::Action:Matiere::Verre);
                if(!infini&&deuxRoutes())panneauVerre(nouveau(),14,glace,Matiere::Verre,CibleAccueil::Nouveau);
                // Rail de sélection opaque, distinct du halo et du focus clavier.
                if(choisie){
                    auto rail=pixels({r.x,r.y+r.h*.31f,5.f,r.h*.38f});
                    rail.Width=std::max(3.f,rail.Width);
                    GraphicsPath marque;
                    arrondi(marque,rail,2.5f*u);
                    SolidBrush plein(ton(accent));
                    g.FillPath(&plein,&marque);
                }
                Pen separateur(ton(glace,60),trait);
                g.DrawLine(&separateur,(r.x+band)*sx(),(r.y+17)*sy(),(r.x+band)*sx(),(r.y+r.h-17)*sy());
                const float x=(r.x+band*.54f)*sx(),y=(r.y+r.h*.59f)*sy();
                Pen icone(ton(accent),2*trait);
                if(infini){
                    for(float sens:{-1.f,1.f}){
                        const auto d=sens*16*u;
                        g.DrawBezier(&icone,x,y,x+d*.52f,y+sens*10*u,x+d,y+sens*8*u,x+d,y);
                        g.DrawBezier(&icone,x+d,y,x+d,y-sens*8*u,x+d*.52f,y-sens*10*u,x,y);
                    }
                }else{
                    for(const float s:{1.f,.55f}){
                        GraphicsPath porte;
                        arrondi(porte,{x-14*u*s,y-12*u*s,28*u*s,24*u*s},4*u*s);
                        g.DrawPath(&icone,&porte);
                    }
                    SolidBrush bille(ton(encre));
                    g.FillEllipse(&bille,x-2*u,y-2*u,4*u,4*u);
                }
            }
            panneauVerre(barre,25,glace,Matiere::Verre);
            panneauVerre(demo(),17,ambre,Matiere::Verre,CibleAccueil::Demo);
            panneauVerre(aide(),17,glace,Matiere::Verre,CibleAccueil::Aide);
            panneauVerre(options(),17,glace,Matiere::Verre,CibleAccueil::Options);
            if(avertissement)panneauVerre(alerte,15,ambre,Matiere::Verre);
            const auto d=demo();
            const auto px=(d.x+21)*sx(),py=(d.y+d.h*.5f)*sy();
            const PointF play[]={{px-4*u,py-6*u},{px+6*u,py},{px-4*u,py+6*u}};
            SolidBrush lecture(ton(ambre));
            g.FillPolygon(&lecture,play,3);
            Pen rond(ton(ambre,185),trait);
            g.DrawEllipse(&rond,px-11*u,py-11*u,22*u,22*u);
            Pen signe(ton(glace),1.6f*trait);
            signe.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
            for(bool reglage:{false,true}){
                const auto r=reglage?options():aide();
                const auto x=(r.x+(v?r.w*.5f:23.f))*sx(),y=(r.y+(v?21.f:r.h*.5f))*sy();
                if(reglage){
                    for(int i=-1;i<=1;++i){
                        const float b=y+i*6*u,a=x+(i==0?4.f:-4.f)*u;
                        g.DrawLine(&signe,x-9*u,b,a-2*u,b);
                        g.DrawLine(&signe,a+2*u,b,x+9*u,b);
                        g.DrawEllipse(&signe,a-2*u,b-2*u,4*u,4*u);
                    }
                }else{
                    g.DrawEllipse(&signe,x-9*u,y-9*u,18*u,18*u);
                    g.DrawBezier(&signe,x-2.8f*u,y-3*u,x-1*u,y-9*u,x+6*u,y-3*u,x+1*u,y);
                    g.DrawLine(&signe,x+1*u,y,x,y+1.5f*u);
                    SolidBrush puce(ton(glace));
                    g.FillEllipse(&puce,x-u,y+3.5f*u,2*u,2*u);
                }
            }
        }
        auto texte=[&](Rect r,const wchar_t* t,int taille,COLORREF couleur,bool fort,bool centre=false){
            RECT rr{X(r.x),Y(r.y),X(r.x+r.w),Y(r.y+r.h)};
            // Un client portrait raccourci ne doit pas rapetisser les
            // petites lettres autant que ses panneaux. Ajuster à la boîte
            // et au vrai texte, surtout pour les traductions longues.
            const float echelle=v&&taille<=19?std::min(sx(),std::max(.82f,sy())):std::min(sx(),sy());
            const int pixel=std::max(1,std::min(int(std::lround(echelle*taille)),int(rr.bottom-rr.top-2)));
            const auto creer=[&](int size){
                return CreateFontW(-size,0,0,0,fort?(taille>26?FW_BOLD:FW_SEMIBOLD):FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
                    OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH|FF_SWISS,L"Segoe UI");
            };
            auto police=creer(pixel);
            const auto old=SelectObject(dc,police);
            SIZE mesure{};
            GetTextExtentPoint32W(dc,t,lstrlenW(t),&mesure);
            if(mesure.cx>rr.right-rr.left&&mesure.cx>0){
                const auto ajustee=creer(std::max(1,int(pixel*(rr.right-rr.left)/mesure.cx)));
                SelectObject(dc,ajustee);DeleteObject(police);police=ajustee;
            }
            SetTextColor(dc,couleur);SetBkMode(dc,TRANSPARENT);
            DrawTextW(dc,t,-1,&rr,DT_SINGLELINE|DT_NOPREFIX|DT_VCENTER|DT_END_ELLIPSIS|(centre?DT_CENTER:DT_LEFT));
            SelectObject(dc,old);DeleteObject(police);
        };
        // Les libellés natifs restent nets au-dessus du verre, sans transformer les
        // glyphes ni les zones des boutons avec la diffusion de l'image.
#ifdef RICOCHEY_CANDIDAT_VOYAGE
        texte({m+30,15,93,34},L"VOYAGE C1",v?13:14,encre,true,true);
#else
        texte({m+29,15,97,34},L"FERRO   /   R-01",v?13:14,encre,true,true);
#endif
        const auto plaque=version.empty()?std::wstring{}:tr(L"VERSION ",L"VERSION ",L"VERSIÓN ")+version;
        if(!plaque.empty())texte(edition,plaque.c_str(),v?13:14,calme,true,true);
        texte({m-2,v?78.f:105.f,v?398.f:495.f,v?71.f:93.f},L"RICOCHEY",v?53:69,encre,true);
        texte({m,v?442.f:239.f,250,27},tr(L"DESTINATIONS",L"DESTINATIONS",L"DESTINOS"),v?15:16,calme,true);
        for(bool infini:{false,true}){
            const auto r=carte(infini);
            const bool choisie=infini==infiniChoisi,relire=!infini&&reprise;
            const float txt=r.x+band+14.f;
            texte({r.x+7,r.y+16,band-11,19},infini?L"02":L"01",14,infini?cyan:ambre,true,true);
            texte({txt,r.y+5,r.x+r.w-txt-11,44},infini?tr(L"Infini",L"Endless",L"Infinito"):tr(L"Voyage",L"Journey",L"Viaje"),v?31:35,encre,true);
            const auto relance=std::wstring(tr(L"Reprise au sas ",L"Resume at airlock ",L"Continuar en esclusa "))+std::to_wstring(sas)+L" / 160";
            texte({txt,r.y+48,r.x+r.w-txt-11,27},infini?tr(L"Parcours sans fin, généré à chaque vol",L"A new endless route on each flight",L"Ruta sin fin, distinta en cada vuelo"):
                relire?relance.c_str():tr(L"Campagne · 160 sections · 3 boss",L"Campaign · 160 stages · 3 bosses",L"Campaña · 160 tramos · 3 jefes"),v?15:16,calme,false);
            texte(action(infini),infini?tr(L"DÉCOLLER",L"TAKE OFF",L"DESPEGAR"):route==routevoyage::Action::Aucune?
                 tr(L"INDISPONIBLE",L"UNAVAILABLE",L"NO DISPONIBLE"):route==routevoyage::Action::RecommencerCapsules?
                 tr(L"RECOMMENCER",L"RESTART",L"REINICIAR"):relire?
                 tr(L"REPRENDRE",L"CONTINUE",L"CONTINUAR"):tr(L"COMMENCER",L"BEGIN",L"EMPEZAR"),v?14:15,
                 disponible(infini)?(choisie?nuit:encre):calme,true,true);
            if(!infini&&deuxRoutes()){
                auto autre=nouveau();autre.x+=7;autre.w-=14;
                texte(autre,libelleSecondaire?libelleSecondaire:tr(L"NOUVEAU",L"NEW RUN",L"NUEVA"),v?13:14,encre,true,true);
            }
        }
        const auto d=demo();
        texte({d.x+41,d.y+(v?6.f:2.f),d.w-49,v?33.f:23.f},tr(L"Démo",L"Demo",L"Demo"),v?19:16,encre,true);
        texte({d.x+41,d.y+(v?35.f:22.f),d.w-49,20},tr(L"Vol automatique",L"Autopilot",L"Vuelo automático"),v?13:12,calme,false);
        const auto bouton=[&](Rect r,const wchar_t* t){
            if(v){r.y+=32;r.h-=36;r.x+=4;r.w-=8;}
            else{r.x+=28;r.w-=38;}
            texte(r,t,v?15:16,encre,true,true);
        };
        bouton(aide(),tr(L"Aide",L"Help",L"Ayuda"));
        bouton(options(),tr(L"Options",L"Options",L"Opciones"));
        const Rect aideClavier=v?Rect{m,875,W-2*m,26}:Rect{624,612,W-m-641,44};
        texte(aideClavier,tr(L"TAB / CROIX : CHOISIR   ·   ENTRÉE / A : OUVRIR",
               L"TAB / D-PAD: SELECT   ·   ENTER / A: OPEN",L"TAB / CRUCETA: ELEGIR   ·   INTRO / A: ABRIR"),v?12:13,calme,true,true);
        if(avertissement)texte(alerte,tr(L"Sauvegarde Voyage indisponible",
               L"Journey save unavailable",L"Guardado de viaje no disponible"),v?13:14,ambre,true,true);
    }
};
}
