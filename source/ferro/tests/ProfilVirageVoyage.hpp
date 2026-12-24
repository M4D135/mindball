#pragma once
// Test disque du Voyage. Chaque ouverture crée une Partie et un dépôt neufs.
// Le seul point de départ V3 est un Voyage lancé depuis le début.
#include "Partie.hpp"
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <stdexcept>

namespace profilvirage {
namespace fs=std::filesystem;
using Point=voyage::loot::Point;
constexpr uint64 graine=0x5ba9df300001ULL;
constexpr voyage::Reprise v1{3,0,42,4,125,false,1},v2{4,0,326,6,168,true,2};

inline void exige(bool ok,const char* raison){
    if(!ok)throw std::runtime_error(raison);
}

inline auto fichiers(const fs::path& dossier){
    std::map<std::string,std::string> octets;
    for(const auto& f:fs::directory_iterator(dossier)){
        exige(f.is_regular_file()&&!f.is_symlink(),"fichier de profil inattendu");
        std::ifstream in(f.path(),std::ios::binary);
        exige(in.is_open(),"lecture profil");
        std::string b(std::istreambuf_iterator<char>{in},{});
        exige(!b.empty()&&b.size()==f.file_size(),"lecture incomplete");
        octets.emplace(f.path().filename().string(),std::move(b));
    }
    return octets;
}

inline void avancer(Partie& p,bool rater=false){
    auto entree=p.pilote();
    const auto& e=p.etat();
    entree.bAdvance=!e.bBallStuck;
    entree.bBoost=false;
    entree.bLaunch=e.bBallStuck;
    if(rater){
        entree.PaddleX=e.Ball.X>0?-1.f:1.f;
        entree.PaddleY=e.Ball.Y>0?-1.f:1.f;
    }
    p.pas(entree);
}

template<class Depot>
void verifier(const fs::path& racine){
    // Ne jamais ouvrir un répertoire existant, y compris pour rejouer le test.
    exige(fs::create_directory(racine),"racine de recette deja occupee");
    const auto dossier=racine/"profil";
    exige(fs::create_directory(dossier),"creation profil isole");
    exige(Depot(dossier).temoins(),"initialisation V1/V2");
    auto attendus=fichiers(dossier);
    exige(attendus.at("Voyage-Prisme.sauve")==voyage::encoder(v1)&&
          attendus.at("Voyage-Prisme-FERRO2.sauve")==voyage::encoder(v2),"temoins initiaux");
    const std::string nom(voyage::loot::fichier);
    auto comparer=[&](const char* phase,const Point& point){
        attendus[nom]=voyage::loot::encoder(point);
        const auto lus=fichiers(dossier);
        exige(lus==attendus,"profil ou sauvegarde modifie hors passage");
        // Conserver les octets réellement relus hors du profil testé.
        std::ofstream preuve(racine/(std::string(phase)+".sauve"),std::ios::binary);
        preuve<<lus.at(nom);
        preuve.close();
        exige(bool(preuve),"archivage du point");
        std::printf("%s %s",phase,lus.at(nom).c_str());
    };
    auto reprendre=[&](Partie& p,const Point& point){
        exige(Depot(dossier).ouvrir(p,point.reprise.section),"relecture disque");
        p.fenetre(1280,828);
        const auto& e=p.etat();
        exige(p.voyageLong()&&p.pointVoyageLoot()==point&&p.sauvegardeVoyage()==point.reprise&&
              e.Stage==point.reprise.section&&e.Travel==0&&e.Speed==0&&e.BallDepth==0&&
              !e.bBallStuck&&!e.bServiceDiffere&&!p.perdu()&&!p.victoire(),"reprise incorrecte");
#ifdef RICOCHEY_VOYAGE_VIRAGE
        const double entree=p.debutVirageVoyage();
        if(e.Stage==1){
            exige(entree>0.&&entree<p.stage().Span,"virage absent a la reprise");
            std::printf("Entree du virage a %.3f cm dans la section 2/160\n",entree);
        }else exige(entree==0.,"virage residuel dans la section suivante");
#endif
    };
    auto franchir=[&](Partie& p,int section){
        const auto precedent=p.pointVoyageLoot();
        exige(precedent&&precedent->reprise.section==section&&precedent->graine==graine&&
              precedent->plan==voyage::loot::planBilleEtRaquette,"point de depart");
        for(int n=0;n<120*90&&p.etat().Stage==section&&!p.perdu();++n){
            exige(p.pointVoyageLoot()==precedent,"sauvegarde en vol");
            avancer(p);
        }
        const auto suivant=p.pointVoyageLoot();
        exige(!p.perdu()&&suivant&&p.etat().Stage==section+1&&suivant->reprise.section==section+1&&
              suivant->reprise.tick>precedent->reprise.tick&&suivant->reprise==p.sauvegardeVoyage()&&
              suivant->graine==graine&&suivant->plan==precedent->plan,"passage non acquis");
        exige(Depot(dossier).sauver(*suivant,*precedent),"ecriture du sas");
        return *suivant;
    };

    const Point avant=[&]{
        Partie p;
        exige(Depot(dossier).ouvrir(p,-1),"depart Voyage avec capsules");
        p.fenetre(1280,828);
        exige(p.nbStages()==160&&std::abs(p.longueurVoyage()-1800000.)<8.,"duree nominale");
        std::printf("Voyage %d sections, %.3f cm, %.4f min a 500 cm/s\n",
                    p.nbStages(),p.longueurVoyage(),p.longueurVoyage()/30000.);
        return franchir(p,0);
    }();
    comparer("avant",avant);
    {
        Partie p;
        reprendre(p,avant);
        int rates=0;
        for(int n=0;n<120*90&&p.etat().Stage==1&&!p.perdu();++n){
            const bool ecarter=p.etat().Travel>4000.;
            avancer(p,ecarter);
            for(const auto& evt:p.evenements())if(evt.Type==ERicocheySimEvent::PaddleMiss&&ecarter)++rates;
            exige(p.pointVoyageLoot()==avant,"le rate a avance le point de reprise");
        }
        exige(rates>0&&p.perdu()&&p.etat().Stage==1&&p.etat().Travel>4000.,"defaite attendue");
        std::printf("Defaite au tick %lld a %.3f cm, %d rates volontaires\n",
                    static_cast<long long>(p.etat().Tick),p.etat().Travel,rates);
    }
    comparer("apres-defaite",avant);
    const Point apres=[&]{
        Partie p;
        reprendre(p,avant);
        comparer("reprise",avant);
        return franchir(p,1);
    }();
    exige(!Depot(dossier).sauver(avant,apres),"retour a un checkpoint obsolete accepte");
    Partie suite;
    reprendre(suite,apres);
    comparer("apres-passage",apres);
    std::puts("V1/V2 identiques, V3 intacte apres defaite, sas 2 puis sas 3 relus sur disque.");
}
}
