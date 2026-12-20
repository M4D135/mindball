#pragma once
#include "../ViragesLocal.hpp"
#include "PresentationVirages.hpp"

namespace virageslocal {
struct Vue {
    Session vol;
    std::shared_ptr<renduvirages::GPU> gpu;
    const unsigned lecturesDepart;
    std::unique_ptr<Presentation> direct;
    std::vector<renduvirages::Vert> fixe;
    std::vector<unsigned char> bgr;
    bool avance=false,action=false,impulsion=false,pause=false;
    int x=320,y=207;
    void relacher(){avance=action=impulsion=false;}
    Vue(bool controle,const std::shared_ptr<renduvirages::GPU>& pret,Sortie sortie,HWND parent,int w,int h)
        :vol(controle),gpu(pret?pret:std::make_shared<renduvirages::GPU>(sortie)),lecturesDepart(gpu->lectures){
        exiger(controle||!textureQA(sortie),"Texture reservee a la recette");
        if(presentation(sortie))direct=std::make_unique<Presentation>(parent,*gpu,w,h);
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
    ~Vue(){
        if(direct){
            std::printf("DXGI fin presents=%u occultes=%u lectures=%u\n",direct->presents,direct->masques,gpu->lectures-lecturesDepart);
            std::fflush(stdout);
        }
    }
    void viser(int px,int py,int w,int h){
        if(direct){const int b=Presentation::bande(h);py-=b;h-=2*b;}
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
    void rendre(std::vector<unsigned char>* captureQA=nullptr,bool synchroniserQA=false){
        auto scene=fixe;
        const auto& d=vol.course.defi();
        const auto& e=d.etat();
        for(const auto& s:d.porteMobile()->maillage(d.tempsPorte()))
            scene.push_back({s.p[0],s.p[1],s.p[2],2});
        if(d.coqueVisible())renduvirages::pad(scene,e.raquette);
        if(!e.termine)renduvirages::sphere(scene,e.bille);
        if(direct){
            gpu->dessiner(scene,e.oeil,direct->cible.Get());
            // Le seul accès CPU à la chaîne est demandé par une capture QA.
            if(captureQA&&vol.temoin)*captureQA=gpu->lire(direct->tampon.Get());
            direct->presenter(*gpu,bool(vol.temoin),synchroniserQA);
            return;
        }
        if(textureQA(gpu->sortie)){
            gpu->dessiner(scene,e.oeil,gpu->view.Get());
            if(captureQA)*captureQA=gpu->lire(gpu->target.Get());
            return;
        }
        bgr=gpu->frame(scene,e.oeil);
        if(captureQA)*captureQA=bgr;
        for(size_t i=0;i<bgr.size();i+=3)std::swap(bgr[i],bgr[i+2]);
    }
    void peindre(HDC dc,int w,int h)const{
        if(direct){
            const auto fond=static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
            RECT haut{0,0,w,Presentation::bande(h)},bas{0,h-Presentation::bande(h),w,h};
            FillRect(dc,&haut,fond);FillRect(dc,&bas,fond);
        }else{
            if(bgr.empty())return;
            BITMAPINFO info{};
            auto& b=info.bmiHeader;b.biSize=sizeof(b);b.biWidth=640;b.biHeight=-414;b.biPlanes=1;b.biBitCount=24;
            StretchDIBits(dc,0,0,w,h,0,0,640,414,bgr.data(),&info,DIB_RGB_COLORS,SRCCOPY);
        }
        SetBkColor(dc,RGB(10,25,44));SetTextColor(dc,RGB(242,250,255));
        const auto titre=vol.arrivee()?L" Arrivée · T pour le pont ":vol.perdu()?L" Perdu · R pour repartir · T pour le pont ":
            vol.arret()?L" Passage incertain · T pour le pont ":pause?L" Pause · Échap reprend · T pour le pont ":L" Virages · T pour le pont ";
        TextOutW(dc,12,direct?8:12,titre,lstrlenW(titre));
        if(direct){
            const auto mode=gpu->sortie==Sortie::Materiel?L" D3D11 HARDWARE ":L" WARP logiciel ";
            TextOutW(dc,std::max(12,w-168),8,mode,lstrlenW(mode));
        }
        const auto aide=L" Viser : stick/souris   Prise : X/Entrée   Avance : A/Espace   Pause : Menu/Échap   R : reprise ";
        TextOutW(dc,12,h-30,aide,lstrlenW(aide));
    }
};
}
