#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include "Direct3D.hpp"
#include <cstdio>

int main(int argc,char** argv){
    try{
        if(argc!=4)throw std::runtime_error("Usage : ControleSatin RessourcesTemoin RessourcesCandidat Preuves");
        const std::filesystem::path preuves=argv[3];
        std::filesystem::create_directories(preuves);
        win::Moteur temoin(nullptr,true,argv[1]), candidat(nullptr,true,argv[2]);
        if(!temoin.warp()||!candidat.warp())throw std::runtime_error("WARP obligatoire.");
        std::puts("Direct3D11 WARP sans HWND ; les deux shaders PS5 ont été compilés par D3DCompileFromFile.");
        constexpr unsigned w=956,h=440;
        temoin.dimensionner(w,h);candidat.dimensionner(w,h);
        struct Cas { const char* nom; int tick; bool normal,confort; float hauteur; };
        for(auto cas:{Cas{"ouverte",95,false,false,318.f},Cas{"retrecie",443,false,false,178.08f},
                      Cas{"normal",95,true,false,361.f},Cas{"confort",95,false,true,318.f},
                      Cas{"confort-retrecie",443,false,true,178.08f}}){
            Partie jeu;
            if(!jeu.reprendreVoyageLoot({{.section=cas.normal?2:3,.vies=5,.tick=cas.tick,.bareme=2},32018}))
                throw std::runtime_error("Reprise V3 indisponible.");
            jeu.fenetre(w,h);
            const auto& portes=jeu.stage().Gates;
            int no=0;
            for(;no<portes.Num();++no){
                const auto& g=portes[no];
                if(cas.normal?(g.Id=="l02_g00"&&g.Cover=="amiga-dalle"):
                    (g.Id=="l03_g01"&&g.Cover=="amiga-volets"&&g.Holes.Num()==1&&g.Holes[0].Mode=="double_guillotine"))break;
            }
            if(no==portes.Num())throw std::runtime_error("Le vrai sas de la campagne est absent.");
            const auto& g=portes[no];
            jeu.poseQA(g.Z-535.f,80.f,0,jeu.temps());
            scene::Scene plan;
            plan.construire(jeu,w,h,false,cas.confort);
            const auto it=std::find_if(plan.objets.begin(),plan.objets.end(),[&](const auto& o){
                return o.porte>=0&&plan.portes[o.porte].cle==no;});
            if(it==plan.objets.end()||plan.portes[it->porte].trous.Num()!=1||
               it->pose.ouvertures[0].rotation.x!=(cas.normal?0.f:1.f)||jeu.etat().Tick!=cas.tick)
                throw std::runtime_error("Un autre état est arrivé au renderer.");
            const auto& ouvert=plan.portes[it->porte].trous[0];
            if(std::abs(ouvert.Height-cas.hauteur)>.03f)throw std::runtime_error("La hauteur de phase est incorrecte.");
            std::printf("%s : %s section %d, tick %d, t %.4f, trajet %.2f ; ouverture %.2fx%.2f\n",
                        cas.nom,g.Id.c_str(),jeu.etat().Stage+1,cas.tick,jeu.temps(),jeu.etat().Travel,ouvert.Width,ouvert.Height);
            for(auto [gpu,nom]:{std::pair{&temoin,"temoin"},std::pair{&candidat,"candidat"}}){
                // Ambiance, matière, sas, bille et sol réels. Pas de HUD
                // ni de miroir pour juger précisément la surface de face.
                gpu->rendre(plan,true,false,false,false);
                if(gpu->couleurs(preuves/(std::string(cas.nom)+"-"+nom+".bmp"))<1000)
                    throw std::runtime_error("Image WARP vide.");
            }
        }
        return 0;
    }catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());return 2;}
}
