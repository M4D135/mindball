#pragma once
#include "../ViragesLocal.hpp"
#include "RenduVirages.hpp"

namespace virageslocal {
// Fenêtre du jeu conservée. Le banc WARP fournit ses pixels au même
// tampon GDI que le pont, sans créer de fenêtre ou de swapchain séparée.
struct Vue {
    Session vol;
    std::shared_ptr<renduvirages::GPU> gpu;
    std::vector<renduvirages::Vert> fixe;
    std::vector<unsigned char> bgr;
    bool avance=false,action=false,impulsion=false,pause=false;
    int x=320,y=207;
    void relacher(){avance=action=impulsion=false;}
    Vue(bool controle,const std::shared_ptr<renduvirages::GPU>& pret)
        :vol(controle),gpu(pret?pret:std::make_shared<renduvirages::GPU>()){
        const auto depart=Horloge::now();
        using namespace volumecouloir;
        const auto& piste=vol.course.defi().piste();
        auto ajouter=[&](const auto& mesh,unsigned m){
            for(const auto& s:mesh)fixe.push_back({s.p[0],s.p[1],s.p[2],m});
        };
        if(cache()){
            for(const auto& face:virageslocal::fixe().parois)ajouter(face,1);
            const auto& sas=virageslocal::fixe().sas;
            for(size_t i=1;i<sas.size();++i)ajouter(sas[i],2);
        }else{
        for(const auto& face:peau(piste,414,260,coupesBanc()))ajouter(face,1);
        for(size_t j=1;j<std::size(portesBanc);++j)
            ajouter(porte(piste,414,260,float(epaisseurBanc),portesBanc[j],ouvertureBanc(j,414,260)),2);
        ajouter(porte(piste,414,260,float(epaisseurBanc),finBanc-epaisseurBanc,{}),2);
        }
        if(mesures())std::printf("PROFIL maillage %.6f\n",ms(depart));
    }
    void viser(int px,int py,int w,int h){
        if(w<1||h<1)return;
        vol.stick=false;
        x=std::clamp(int(std::round(640.*px/w)),0,640);
        y=std::clamp(int(std::round(414.*py/h)),0,414);
    }
    void touche(WPARAM touche,bool bas,bool front){
        if(touche==VK_ESCAPE&&front){pause=!pause;relacher();vol.silence();}
        if(touche=='R'&&front&&vol.reprendre()){pause=false;relacher();x=320;y=207;}
        if(pause)return;
        if(touche==VK_SPACE)avance=bas;
        if(touche==VK_RETURN){action=bas;impulsion|=front;}
    }
    void pas(){
        if(pause||vol.arret())return;
        FRicocheyInputFrame in{};
        Partie::souris(in,x,y,640,414);
        in.bAdvance=avance;in.bLaunch=action||impulsion;impulsion=false;
        vol.pas(in);
    }
    void rendre(){
        auto scene=fixe;
        const auto& d=vol.course.defi();
        const auto& e=d.etat();
        for(const auto& s:d.porteMobile()->maillage(d.tempsPorte()))
            scene.push_back({s.p[0],s.p[1],s.p[2],2});
        if(d.coqueVisible())renduvirages::pad(scene,e.raquette);
        if(!e.termine)renduvirages::sphere(scene,e.bille);
        bgr=gpu->frame(scene,e.oeil);
        for(size_t i=0;i<bgr.size();i+=3)std::swap(bgr[i],bgr[i+2]);
    }
    void peindre(HDC dc,int w,int h)const{
        if(bgr.empty())return;
        BITMAPINFO info{};
        auto& b=info.bmiHeader;b.biSize=sizeof(b);b.biWidth=640;b.biHeight=-414;b.biPlanes=1;b.biBitCount=24;
        StretchDIBits(dc,0,0,w,h,0,0,640,414,bgr.data(),&info,DIB_RGB_COLORS,SRCCOPY);
        SetBkColor(dc,RGB(10,25,44));SetTextColor(dc,RGB(242,250,255));
        const auto titre=vol.arrivee()?L" Arrivée · T pour le pont ":vol.perdu()?L" Perdu · R pour repartir · T pour le pont ":
            vol.arret()?L" Passage incertain · T pour le pont ":pause?L" Pause · Échap reprend · T pour le pont ":L" Virages · T pour le pont ";
        TextOutW(dc,12,12,titre,lstrlenW(titre));
        const auto aide=L" Viser : stick/souris   Prise : X/Entrée   Avance : A/Espace   Pause : Menu/Échap   R : reprise ";
        TextOutW(dc,12,h-30,aide,lstrlenW(aide));
    }
};
}
