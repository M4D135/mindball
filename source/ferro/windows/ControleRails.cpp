#define NOMINMAX
#define WIN32_LEAN_AND_MEAN

#include "Direct3D.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <tuple>


int main(int argc,char** argv){
    try{
        if(argc!=3)throw std::runtime_error("Usage : ControleRails Ressources NouveauDossier");
        const std::filesystem::path ressources=argv[1],preuves=argv[2];
        std::filesystem::create_directories(preuves);
        win::Moteur gpu(nullptr,true,ressources);
        if(!gpu.warp())throw std::runtime_error("WARP obligatoire.");
        std::puts("Direct3D11 WARP sans HWND ; surface ps_5_0 compilée par D3DCompileFromFile et créée.");
        constexpr unsigned w=1100,h=690;
        gpu.dimensionner(w,h);
        Partie p;
        for(auto [avant,chapitre,nom]:{std::tuple{78,3,"Observatoire"},std::tuple{131,5,"Vortex"}}){
            for(int indice:{avant,avant+1}){
                if(!p.reprendreVoyage({.section=indice,.vies=5,.bareme=2}))throw std::runtime_error("Parcours Voyage absent.");
                p.fenetre(w,h);
                int tick=0;
                for(;tick<120*210&&!p.perdu()&&p.etat().Stage==indice;++tick){
                    auto commande=p.pilote();commande.bAdvance=true;commande.bLaunch=p.etat().bBallStuck;
                    p.pas(commande);
                }
                if(p.etat().Stage!=indice+1)throw std::runtime_error("Le vrai pilote ne franchit pas le sas.");
                std::printf("Franchissement sans pose : %d -> %d en %d pas.\n",indice+1,indice+2,tick);
            }
            if(!p.reprendreVoyage({.section=avant,.vies=5,.bareme=2})||
               !p.ancreVoyage(chapitre,p.indiceSuivant()))throw std::runtime_error("Raccord Voyage absent.");
            p.fenetre(w,h);
            p.poseQA(p.stage().Span-52.f,1090.f,2500,25.f);
            const auto v=p.etat();
            scene::Scene temoin,candidat;
            if(_putenv_s("RICOCHEY_QA_RACCORD_NEON_TEMOIN","1"))throw std::runtime_error("Témoin non sélectionné.");
            temoin.construire(p,w,h,false,false);
            if(_putenv_s("RICOCHEY_QA_RACCORD_NEON_TEMOIN",""))throw std::runtime_error("Candidat non sélectionné.");
            candidat.construire(p,w,h,false,false);
            if(std::memcmp(&temoin.vue,&candidat.vue,sizeof(candidat.vue))||
                temoin.objets.size()!=candidat.objets.size()||temoin.portes.size()!=candidat.portes.size()||
                p.etat().Tick!=v.Tick||p.etat().Travel!=v.Travel)
                throw std::runtime_error("Pose ou simulation divergente.");
            unsigned rails=0;
            for(size_t i=0;i<temoin.objets.size();++i){
                auto copie=candidat.objets[i];
                const auto& t=temoin.objets[i];
                if(std::memcmp(&copie.pose,&t.pose,sizeof(t.pose))){
                    if(copie.pose.centre.w!=float(scene::Ligne)||copie.pose.matiere.w!=1.f)
                        throw std::runtime_error("Objet modifié hors rail.");
                    copie.pose.matiere=t.pose.matiere;copie.pose.ouvertures[1]=t.pose.ouvertures[1];++rails;
                }
                if(copie.forme!=t.forme||copie.porte!=t.porte||copie.secteur!=t.secteur||
                   std::memcmp(&copie.pose,&t.pose,sizeof(t.pose)))throw std::runtime_error("Pose objet divergente.");
            }
            if(rails!=8)throw std::runtime_error("Huit rails attendus pour les deux sections.");
            for(auto [phase,plan]:{std::pair{"temoin",&temoin},std::pair{"candidat",&candidat},
                                      std::pair{"temoin-bis",&temoin},std::pair{"candidat-bis",&candidat}}){
                // Surface réelle sans HUD/miroir : le reflet ne doit pas
                // être confondu avec la qualification du rail lui-même.
                gpu.rendre(*plan,true,false,false,false);
                if(gpu.couleurs(preuves/(std::string(nom)+"-"+phase+".bmp"))<1000)
                    throw std::runtime_error("Image WARP vide.");
            }
#if defined(RICOCHEY_QA_RAILS_DIAGNOSTIC)
            const auto produire=[&](const scene::Scene& plan,char phase){
                gpu.rendre(plan,true,false,false,false);
                auto trame=gpu.instantaneRailsQA();
                const std::string prefixe=std::string(nom)+"-"+phase;
                gpu.ecrireEtapeRailsQA(trame.scene.Get(),preuves/(prefixe+"-scene.rgba16f"));
                gpu.ecrireEtapeRailsQA(trame.halo.Get(),preuves/(prefixe+"-halo.rgba16f"));
                return trame;
            };
            const auto a=produire(temoin,'A'),b=produire(candidat,'B');
            const std::array<const win::Moteur::EtapesRailsQA*,2> etapes{&a,&b};
            for(unsigned s:{0u,1u})for(unsigned h:{0u,1u}){
                gpu.recomposerRailsQA(*etapes[s],*etapes[h]);
                const std::string pair{char('A'+s),char('A'+h)};
                gpu.couleurs(preuves/(std::string(nom)+"-"+pair+".bmp"));
            }
#endif
            std::printf("%s : %d -> %d, trajet %.2f / %.2f, horloge %.3f, %u rails, A/B sauvegardé.\n",
                        nom,avant+1,p.indiceSuivant()+1,v.Travel,p.stage().Span,p.temps(),rails);
        }
        return 0;
    }catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());return 2;}
}
