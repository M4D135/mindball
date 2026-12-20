#pragma once
#include <windows.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace win {
// Un pochoir par instrument, réutilisé quand les chiffres changent. La DIB est
// BGRA. Son alpha décrit la courbure du verre, pas l'opacité de la scène.
// Le texte GDI et les détails opaques ont un alpha nul.
class VerreCockpit {
    struct Ligne {int x, n;};
    struct Plaque {
        int largeur=0, hauteur=0;
        COLORREF teinte=0;
        bool confort=false;
        std::vector<Ligne> lignes;
        std::vector<std::uint32_t> bgra;
        void preparer(int w,int h,COLORREF couleur,bool sobre){
            if(w==largeur&&h==hauteur&&couleur==teinte&&sobre==confort)return;
            largeur=w;hauteur=h;teinte=couleur;confort=sobre;
            lignes.clear();bgra.clear();
            lignes.reserve(h);bgra.reserve(w*h);
            const float rayon=std::min({23.f,h*.36f,w*.25f});
            const auto sat=[](float x){return std::clamp(x,0.f,1.f);};
            for(int j=0;j<h;++j){
                const float v=(j+.5f)/h;
                const float dy=std::max(0.f,rayon-std::min(j+.5f,h-j-.5f));
                const int ix=int(rayon-std::sqrt(std::max(0.f,rayon*rayon-dy*dy)));
                lignes.push_back({ix,w-2*ix});
                for(int i=ix;i<w-ix;++i){
                    const float u=(i+.5f)/w;
                    const float x=std::min(i+.5f,w-i-.5f),y=std::min(j+.5f,h-j-.5f);
                    const float dx=std::max(0.f,rayon-x);
                    const float d=dx*dy>0.f?rayon-std::sqrt(dx*dx+dy*dy):std::min(x,y);
                    const float bord=sat(1.48f-d);
                    const float levre=sat(1.f-d/5.5f);
                    const float reflet=sat(1.f-std::abs(.20f-u-.22f*v)*2.25f);
                    const float lueur=(1-v)*(1-v)*(.5f+.5f*reflet);
                    const float blanc=bord*(38+94*lueur+52*u*v)+levre*levre*23+
                        (sobre?6:15)*lueur;
                    const float accent=.036f+.10f*(1-u)*v+.32f*bord;
                    const auto canal=[&](float base,float ton){
                        return std::uint32_t(std::clamp((base+blanc+accent*ton)*sat(d+.5f),0.f,255.f));
                    };
                    const unsigned masque=sobre?0u:unsigned(128+118*levre);
                    bgra.push_back(masque<<24|canal(8,GetRValue(couleur))<<16|
                                   canal(19,GetGValue(couleur))<<8|canal(34,GetBValue(couleur)));
                }
            }
        }
    };
    std::array<Plaque,5> plaques;
public:
    enum Emplacement { Gauche,Droite,Cap,Conseil,Dialogue };
    void poser(Emplacement place,void* pixels,int largeur,int hauteur,int x,int y,int w,int h,COLORREF ton,bool sobre){
        if(x<0||y<0||w<=0||h<=0||x+w>largeur||y+h>hauteur)return;
        auto& p=plaques[place];
        p.preparer(w,h,ton,sobre);
        // Le GDI peut encore avoir des commandes en attente sur cette DIB.
        GdiFlush();
        auto dst=static_cast<std::uint32_t*>(pixels)+y*largeur+x;
        const auto* src=p.bgra.data();
        for(const auto& l:p.lignes){
            std::copy_n(src,l.n,dst+l.x);
            src+=l.n;dst+=largeur;
        }
    }
};
}
