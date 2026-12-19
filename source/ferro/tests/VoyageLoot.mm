#import <Foundation/Foundation.h>
#include "Partie.hpp"
#include "Profil.hpp"
#include "LootEnVol.hpp"
#include "VoyageLootUI.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <cstdio>

using voyagelootui::pilotageAuto;
static_assert(!pilotageAuto(false,true,false,true)); // V3 reste interactif même hors recette manette
static_assert(!pilotageAuto(false,true,true,false)); // recette manette inchangée
static_assert(!pilotageAuto(false,false,false,false)); // joueur ordinaire
static_assert(pilotageAuto(true,true,false,true)); // Démo, même dans une session de QA V3
static_assert(pilotageAuto(true,false,false,false)); // Démo sans QA
static_assert(pilotageAuto(false,true,false,false)); // autres recettes inchangées

using P=voyage::loot::Point;
constexpr uint64 graine=0x5ba9df300001ULL;
static const voyage::Reprise ancien1{2,0,42,4,125,false,1}, ancien2{4,0,326,6,168,true,2};
static std::string octets(const std::filesystem::path& nom){
    std::ifstream f(nom,std::ios::binary);
    return {std::istreambuf_iterator<char>(f),{}};
}
static FRicocheyInputFrame ordre(const Partie& p){
    auto in=p.pilote();in.bAdvance=!p.etat().bBallStuck;in.bBoost=false;
    in.bLaunch=p.etat().bBallStuck;
    return in;
}
int main(int argc,char** argv){
    @autoreleasepool {
        assert(argc==3);
        const std::string action=argv[2];
        const std::filesystem::path base=std::filesystem::path(argv[1]).parent_path();
        Profil profil(argv[1]);
        Partie p, normal(ERicocheyBareme::Ferro); p.fenetre(1100,690);normal.fenetre(1100,690);
        bool corrompu=false;
        if(action=="ecrire"){
            assert(profil.sauverVoyage(ancien1)&&profil.sauverVoyage(ancien2));
            const bool slotOccupe=profil.lireVoyageLootQA(corrompu).has_value()||corrompu;
            assert(!slotOccupe);
            assert(!p.demarrerVoyageLootQA(false,false,graine));
            assert(voyagelootui::choix(profil)==-1);
            assert(!voyagelootui::lancer(profil,p,5,graine));
            assert(voyagelootui::lancer(profil,p,-1,graine));
            // Le vrai moteur doit différencier une entrée au repos et une
            // relance/poussée, sinon le test pourrait accepter un pilote forcé.
            Partie attente=p, souris=p;
            FRicocheyInputFrame commande{};
            Partie::souris(commande,.83,.44,1,1);
            commande.bLaunch=true;
            commande.bAdvance=true;
            auto entree=[&](Partie& cible,FRicocheyInputFrame humaine){
                cible.pas(pilotageAuto(false,true,false,true)?cible.pilote():humaine);
            };
            for(int i=0;i<60;++i){entree(attente,{});entree(souris,commande);commande.bLaunch=false;}
            assert(attente.etat().Travel==0);
            assert(souris.etat().Travel>attente.etat().Travel);
            assert(souris.trajectoireQA()!=attente.trajectoireQA());
            puts("V3 interactif : l’ordre souris + relance/poussée agit, sans entrée le départ ne bouge pas.");
            assert(voyagelootui::choix(profil)==0);
            assert(!voyagelootui::lancer(profil,p,-1,graine+1));
            assert(normal.demarrerVoyage());
            Partie premierRechargement;
            premierRechargement.fenetre(1100,690);
            assert(premierRechargement.reprendreVoyageLootQA(*p.pointVoyageLootQA()));
            // Sans capsule traduite dans le prologue, ni l'opt-in ni une
            // reprise du point vierge ne doivent faire avancer le RNG.
            auto test=p;
            for(int i=0;i<240;++i){
                const auto commande=ordre(normal);
                normal.pas(commande);test.pas(commande);premierRechargement.pas(commande);
                assert(normal.trajectoireQA()==test.trajectoireQA());
                assert(normal.trajectoireQA()==premierRechargement.trajectoireQA());
            }
            unsigned places=0;
            for(int i=0;i<voyage::sections;++i){
                const auto& a=normal.sectionVoyageQA(i); const auto& b=p.sectionVoyageQA(i);
                assert(a.Span==b.Span&&a.Name==b.Name&&a.Gates.Num()==b.Gates.Num()&&a.Obstacles.Num()==b.Obstacles.Num());
                for(int j=0;j<a.Gates.Num();++j)assert(a.Gates[j].Z==b.Gates[j].Z&&a.Gates[j].Thickness==b.Gates[j].Thickness);
                for(int j=0;j<a.Obstacles.Num();++j)assert(a.Obstacles[j].Z==b.Obstacles[j].Z&&a.Obstacles[j].X==b.Obstacles[j].X);
                for(int j=0;j<std::min(a.PowerUps.Num(),b.PowerUps.Num());++j){
                    const auto& x=a.PowerUps[j]; const auto& y=b.PowerUps[j];
                    if(x.X==y.X&&x.Y==y.Y&&x.Z==y.Z)continue;
                    assert(lootvol::emplacementLibre(b,{y.X,y.Y,y.Z}));++places;
                }
            }
            assert(places>25);
            int prises=0, premier=-1;
            for(int i=0;i<20000&&!p.perdu()&&p.etat().Stage<5;++i){
                auto in=ordre(p);
                const int avant=p.etat().Stage;
                p.pas(in);
                if(avant==p.etat().Stage&&p.lootEnVol())for(const auto& e:p.evenements())if(e.Type==ERicocheySimEvent::PowerUp){
                    if(!prises)premier=p.etat().Stage;
                    assert(p.pointVoyageLootQA()->reprise.tick<p.etat().Tick);
                    assert(p.pointVoyageLootQA()->reprise.score<p.etat().Score);
                    ++prises;
                }
            }
            fprintf(stderr,"Voyage neuf: s%d t%lld prises %d (première s%d), %u objets déplacés.\n",
                    p.etat().Stage,(long long)p.etat().Tick,prises,premier,places);
            assert(p.etat().Stage==5&&prises>0&&premier<5&&!p.perdu());
            assert(p.pointVoyageLootQA()->reprise==p.sauvegardeVoyage());
            assert(profil.sauverVoyageLootQA(*p.pointVoyageLootQA()));
        }else if(action=="relire"){
            const auto v3=profil.lireVoyageLootQA(corrompu);
            assert(!corrompu&&v3&&v3->reprise.section==5&&v3->graine==graine);
            assert(!p.demarrerVoyageLootQA(true,true,graine+1));
            assert(voyagelootui::choix(profil)==5);
            assert(!voyagelootui::lancer(profil,p,4,graine+1));
            assert(voyagelootui::lancer(profil,p,5,graine+1));
            assert(p.sauvegardeVoyage()==v3->reprise&&p.etat().Stage==5&&p.etat().Travel==0);
            Partie temoin;assert(temoin.demarrerVoyageLootQA(true,false,graine));
            const auto& a=p.stage().PowerUps; const auto& b=temoin.sectionVoyageQA(5).PowerUps;
            assert(a.Num()==b.Num());
            for(int i=0;i<a.Num();++i)assert(a[i].X==b[i].X&&a[i].Y==b[i].Y&&a[i].Z==b[i].Z);
            auto perime=*v3;--perime.reprise.section;
            assert(!profil.sauverVoyageLootQA(perime));
            perime=*v3;++perime.graine;
            assert(!profil.sauverVoyageLootQA(perime));
            p.pas({});
            for(const auto& e:p.evenements())assert(e.Type!=ERicocheySimEvent::PowerUp);
            assert(p.etat().Score==v3->reprise.score&&*p.pointVoyageLootQA()==*v3);
            for(int i=0;i<14000&&!p.perdu()&&p.etat().Stage<7;++i)p.pas(ordre(p));
            assert(!p.perdu()&&p.etat().Stage==7&&p.pointVoyageLootQA()->reprise==p.sauvegardeVoyage());
            assert(profil.sauverVoyageLootQA(*p.pointVoyageLootQA()));
            fprintf(stderr,"Reprise séparée: s%d → s%d t%lld, graine stable.\n",v3->reprise.section,p.etat().Stage,(long long)p.etat().Tick);
            auto termine=*p.pointVoyageLootQA();
            termine.reprise.section=voyage::sections;
            assert(profil.sauverVoyageLootQA(termine));
            assert(voyagelootui::choix(profil)==-2);
            assert(!voyagelootui::lancer(profil,p,-1,graine));
            assert(profil.lireVoyageLootQA(corrompu)==termine&&!corrompu);
            // Un slot corrompu ne devient jamais un nouveau départ de force.
            const auto nom=base/voyage::loot::fichier;
            std::ofstream(nom,std::ios::binary)<<"octets-illisibles";
            assert(!profil.lireVoyageLootQA(corrompu)&&corrompu&&!profil.sauverVoyageLootQA(*v3));
            assert(voyagelootui::choix(profil)==-2);
            assert(!voyagelootui::lancer(profil,p,-1,graine));
            assert(octets(nom)=="octets-illisibles");
        }else assert(false);
        assert(octets(base/"Voyage-Prisme.sauve")==voyage::encoder(ancien1));
        assert(octets(base/"Voyage-Prisme-FERRO2.sauve")==voyage::encoder(ancien2));
        assert(profil.lireVoyage(corrompu)==ancien2&&!corrompu);
        puts("V1/V2 strictement identiques, V3 autonome.");
    }
}
