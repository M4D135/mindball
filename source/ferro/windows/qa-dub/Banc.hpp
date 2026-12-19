#pragma once
#include "../Direct3D.hpp"
#include <fstream>
namespace bancdubdirectionnel {
inline int essayer(const std::filesystem::path& journal,bool warp){
    std::ofstream out(journal);
    if(!out)throw std::runtime_error("Journal Dub directionnel inaccessible");
    const auto exige=[&](bool ok,const char* preuve){
        out<<(ok?"OK ":"ECHEC ")<<preuve<<'\n';out.flush();
        if(!ok)throw std::runtime_error(preuve);
    };
    exige(warp,"Comparatif hors fenêtre sur WARP, sans mesure de cadence");
    const auto dossiers=journal.parent_path();
    win::Moteur temoin(nullptr,true,dossiers/L"A");
    win::Moteur candidat(nullptr,true,dossiers/L"B");
    exige(temoin.warp()&&candidat.warp(),"Deux compilations D3D11 Shader Model 5 et périphériques WARP");
    for(bool compact:{false,true}){
        const unsigned w=compact?440:1100,h=compact?680:690;
        Partie repere,jeu;
        exige(repere.demarrerVoyage(1)&&jeu.reprendreVoyage(repere.sauvegardeVoyage()),
              "Vraie Chambre de résonance reprise");
        jeu.fenetre(w,h);temoin.dimensionner(w,h);candidat.dimensionner(w,h);
        const auto& objets=jeu.stage().PowerUps;
        const auto capsule=std::find_if(objets.begin(),objets.end(),[](const auto& b){
            return b.Id=="capsule-ganja"&&b.Kind=="ganja";
        });
        exige(capsule!=objets.end(),"Capsule Ganja authored dans la vraie Chambre");
        jeu.poseQA(capsule->Z+1.f,42,1000,25);
        fx::Effets collecte;
        const auto avant=collecte;
        unsigned prises=0;
        for(int i=0;i<120&&!collecte.capsuleActive();++i){
            FRicocheyInputFrame in{};in.bPaddleAbsolute=true;
            const auto demi=jeu.monde();
            if(i>0){in.PaddleX=capsule->X/demi.X;in.PaddleY=-capsule->Y/demi.Y;}
            jeu.pas(in);collecte.pas(jeu,{.4f,.82f,1,1},false);
            for(const auto& evt:jeu.evenements())if(evt.Type==ERicocheySimEvent::PowerUp&&
                evt.Aux==int(ERicocheyPowerUpKind::Ganja))++prises;
        }
        exige(prises==1&&collecte.capsuleActive()&&collecte.capsuleSon==ERicocheyPowerUpKind::Ganja,
              "Vraie collecte simulée Ganja, aucun événement injecté");
        fx::Effets actif;actif.commencerVision(collecte.capsuleSon,collecte.visionRamassee);
        actif.avancer(1.6f,false);
        auto fin=actif;fin.avancer(15.f,false);
        exige(actif.doseCapsule(false)>.95f&&avant.doseCapsule(false)==0.f&&fin.doseCapsule(false)==0.f,
              "Doses plateau / avant / fin vérifiées");
        exige(jeu.reprendreVoyage(voyage::Reprise{36,0,0,5,0,false}),"Vrai secteur 37 d'obstacles Voyage");
        jeu.fenetre(w,h);
        const auto& solides=jeu.stage().Obstacles;
        const auto caisse=std::find_if(solides.begin(),solides.end(),[](const auto& o){return o.Id=="l35_o00";});
        exige(caisse!=solides.end(),"Obstacle l35_o00 authored du secteur 37");
        float dernierSas=0.f;
        for(const auto& g:jeu.stage().Gates){
            const float arriere=g.Z+std::clamp(g.Thickness,40.f,700.f);
            if(arriere<caisse->Z)dernierSas=std::max(dernierSas,arriere);
        }
        const float oeilApres=dernierSas+(compact?55.f:105.f);
        exige(dernierSas>0.f&&caisse->Z-oeilApres>250.f,"Pose après la dalle occultante (6e33fd3)");
        jeu.poseQA(oeilApres+jeu.focale(false),110.f,0.f,25.f);
        const auto trajet=jeu.trajectoireQA();
        const auto centre=FRicocheyLevelPack::EffectiveObstacleCenter(*caisse,jeu.temps(),jeu.monde());
        const float milieu=caisse->Z+caisse->Depth*.5f;
        const auto correspond=[&](const auto& dessin){
            const auto& c=dessin.pose.centre;
            return dessin.secteur==0&&int(c.w)==scene::Obstacle&&std::abs(c.z-milieu)<.01f
                &&std::abs(c.x-centre.X)<.01f&&std::abs(c.y-centre.Y)<.01f;
        };
        const auto fmt=std::wstring(compact?L"Compact-":L"Paysage-");
        const auto capturer=[&](const wchar_t* phase,const fx::Effets& effet,bool calme,bool omettre=false){
            scene::Scene plan;
            plan.construire(jeu,float(w),float(h),false,calme,&effet,true,true,true,true);
            const auto o=std::find_if(plan.objets.begin(),plan.objets.end(),correspond);
            exige(o!=plan.objets.end()&&std::count_if(plan.objets.begin(),plan.objets.end(),correspond)==1
                  &&plan.vue.oeil.z>dernierSas&&plan.vue.oeil.z<caisse->Z-200.f,
                  "La caméra fixe voit l'unique vraie caisse après le sas");
            if(omettre)plan.objets.erase(o);
            const auto volume=win::volumeCapsule(plan,effet,calme);
            if(calme||&effet!=&actif)exige(volume.dose.x==0.f,"Volume nul pour contrôle négatif");
            else exige(volume.dose.x>.95f&&volume.dose.z>=40.f&&volume.dose.z<44.f,"Même phase Dub active");
            const auto mk=[&](win::Moteur& gpu,const wchar_t* prefixe){
                // Pas de projection optique écran ni de reflet : la seule
                // différence de couleur sur la face provient du shader.
                gpu.rendre(plan,true,false,false,false,true,true,volume);
                exige(gpu.couleurs(dossiers/(prefixe+fmt+phase+L".bmp"))>500,"Capture WARP non vide");
            };
            mk(temoin,L"A-");
            if(!omettre)mk(candidat,L"B-");
        };
        capturer(L"Avant",avant,false);
        capturer(L"Actif",actif,false);
        capturer(L"Omis",actif,false,true);
        capturer(L"Fin",fin,false);
        capturer(L"Confort",actif,true);
        exige(jeu.trajectoireQA()==trajet,"Toutes les phases partagent pose et trajectoire");
        out<<"HASH "<<w<<'x'<<h<<' '<<std::hex<<trajet<<std::dec<<'\n';
    }
    out<<"COMPARE-WARP terminer\n";
    return 0;
}
}
