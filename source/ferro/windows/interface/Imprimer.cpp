// Outil de préparation sur Mac. Les libellés sont ceux que le jeu dessine
// réellement. Aucun fichier de police, alphabet ni écran de jeu dans le paquet.
#include "Hud.hpp"
#include "Police.hpp"
#include "../../essai/trip/tests/MainSimulee.hpp"
#include "../../Partie.hpp"
#include <fstream>
#include <iostream>
#include <set>
#include <map>

using Libelle = std::pair<std::string,bool>;
static std::map<Libelle,std::set<int>> textes;

void ui::toile::relever(const FString& s,bool gras,double taille){
    // Tailles physiques des familles de fenêtres, y compris à double densité.
    // Les positions et les couleurs ne font jamais partie des masques.
    auto& corps=textes[{s,gras}];
    for(double large:{960.,1280.,1920.})for(double dpi:{1.,2.})
        corps.insert(int(std::clamp(std::round(taille*(large/dpi/956.)*1.16),5.,256.)*dpi));
}

// Seul le jeu connaît ses états et ses traductions. L’outil Rust de Ferro
// reçoit des lignes UTF-8 entières, sans position ni géométrie d’écran.
int main(int argc,char** argv){
    if(argc!=3)return 2;
    Partie jeu{ERicocheyBareme::Ferro};
    if(!jeu.demarrerTrip())return 1;
    trip::courant().sortie=1;
    ui::Etat vue;
    auto& a=jeu.aventureEssai();
    auto visiter=[&](ui::Ecran e){
        vue.ecran=e;
        ui::Hud hud;
        hud.dessiner(956,440,vue,jeu,1.);
        hud.dessiner(440,956,vue,jeu,1.);
    };
    const bool pause=std::string_view(argv[2])=="--imprimer-pause";
    for(int langue=0;langue<3;++langue){
        vue.langue=langue;
        a={};
        for(int n=0;n<nuit::kHeures;++n){
            vue.confort=n%2!=0;
            a.laNuit.heures=n;
            visiter(pause?ui::Ecran::Pause:ui::Ecran::Fin);
            if(!pause){
                visiter(ui::Ecran::Jeu);
                vue.grandHUD=true;
                visiter(ui::Ecran::Jeu);
                vue.grandHUD=false;
            }
        }
        if(pause)continue;
        a.laNuit.aube=true;
        a.laNuit.heures=nuit::kHeures;
        visiter(ui::Ecran::Fin);
        a={};
        a.choix=2.f;
        for(int i=0;i<bonus::kCharmes;i+=2){
            a.offre={i,(i+1)%bonus::kCharmes};
            visiter(ui::Ecran::Jeu);
        }
        a={};
        using A=jeutrip::Aventure;
        auto message=[&](int sorte,int nombre){
            for(int i=0;i<nombre;++i){
                a.message={sorte,i,.6f,true};
                visiter(ui::Ecran::Jeu);
            }
        };
        message(A::Trouve,bonus::kLoots);
        // Les légendes sont composées en jeu à partir de la famille et de l’effet.
        // Explorer les deux signes des seize alliages dans chaque langue.
        for(int i=0;i<bonus::kLoots;++i){
            a.message={A::Trouve,i,.6f,true};
            a.alliage.objet=i;
            a.alliage.reste=4.f;
            for(int j=0;j<16;++j){
                a.alliage.indice=j;
                visiter(ui::Ecran::Jeu);
            }
        }
        a.alliage={};
        message(A::Secret,secret::kSecrets);
        for(int s:{A::Sauve,A::Vaincu,A::Parti,A::Souffle,A::Finie,A::Releve})message(s,1);
        a={};
        vue.demoTrip=true;
        visiter(ui::Ecran::Jeu);
        vue.demoTrip=false;
    }
    if(!pause)for(const auto* nom:{"BRAISES","EMBERS","BRASAS","SILLAGE","WAKE","ESTELA"}){
        ui::toile::relever(nom,true,10.5);
    }
    if(!pause){
        // Fragments des scores et compteurs, y compris les valeurs générées en jeu.
        for(int i=0;i<10;++i)for(double taille:{12.,13.,15.,21.})
            ui::toile::relever(std::to_string(i),true,taille);
        for(const auto* nom:{"TOI","YOU","TÚ","RIVAL"})ui::toile::relever(nom,true,12.);
        for(const auto* nom:{"Carnet  ","Notebook  ","Cuaderno  ","/","  (+",")"})
            for(double taille:{13.,15.})ui::toile::relever(nom,true,taille);
    }
    if(textes.empty())return 1;
    std::ofstream f(argv[1],std::ios::binary);
    f.exceptions(std::ios::failbit|std::ios::badbit);
    for(const auto& [libelle,corps]:textes){
        const auto& [s,gras]=libelle;
        if(s.find_first_of("\r\n")!=s.npos||s.empty())return 1;
        for(const auto point:corps)f<<point<<' ';
        f<<'\t'<<gras<<s<<'\n';
    }
    f.close();
}
