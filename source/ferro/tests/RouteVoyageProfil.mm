#import <Foundation/Foundation.h>
#include "VoyageLootUI.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <map>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/wait.h>
#include <unistd.h>

using E=routevoyage::EtatV3;
using A=routevoyage::Action;
static std::string octets(const std::filesystem::path& nom){
    std::ifstream f(nom,std::ios::binary);
    return {std::istreambuf_iterator<char>(f),{}};
}
static auto contenus(const std::filesystem::path& dossier){
    std::map<std::string,std::string> resultat;
    for(const auto& e:std::filesystem::directory_iterator(dossier)){
        assert(!e.is_symlink()&&e.is_regular_file());
        resultat.emplace(e.path().filename().string(),octets(e.path()));
    }
    return resultat;
}
const voyage::loot::Point termine{{voyage::sections,0,4242,4,10000,false,2},88};
static pid_t lanceProcessus(char** argv,const char* commande){
    const auto pid=fork();
    assert(pid>=0);
    if(pid==0){
        execl(argv[0],argv[0],argv[1],commande,static_cast<char*>(nullptr));
        _exit(127);
    }
    return pid;
}
static int resultat(pid_t pid){
    int statut=0;assert(waitpid(pid,&statut,0)==pid&&WIFEXITED(statut));
    return WEXITSTATUS(statut);
}
int main(int argc,char** argv){
    @autoreleasepool {
        assert(argc==3);
        const std::string phase=argv[2];
        const std::filesystem::path dossier=std::filesystem::path(argv[1]).parent_path();
        const auto nomV3=dossier/voyage::loot::fichier;
        const voyage::Reprise v1{3,0,42,4,125,false,1},v2{4,0,326,6,168,true,2};
        Profil profil(argv[1]);Partie partie;
        if(phase=="processus-a"||phase=="processus-b"){
            return voyagelootui::recommencer(profil,partie,termine,true,phase=="processus-a"?91:92)?0:71;
        }
        if(phase=="processus-relecture"){
            bool invalide=false;
            const auto v3=profil.lireVoyageLoot(invalide);
            assert(!invalide&&v3&&voyage::loot::autoriseRaquette(*v3)&&(v3->graine==91||v3->graine==92)&&
                   v3->reprise==voyage::Reprise{.bareme=2});
            assert(voyagelootui::lancer(profil,partie,0,33)&&partie.pointVoyageLoot()==v3);
            assert(octets(dossier/"Voyage-Prisme-Loot3-Archive-0000000000000058.sauve")==voyage::loot::encoder(termine));
            return 0;
        }
        using namespace voyage::loot;
        if(phase=="ancienne-v3"){
            assert(profil.sauverVoyage(v1)&&profil.sauverVoyage(v2));
            const voyage::loot::Point vierge{{.bareme=2},202,planBille};
            assert(!profil.sauverVoyageLoot(vierge)); // pas de nouveau plan1 via le produit
            const std::string ancien="RICOCHEY-PRISME-LOOT/3\n1,202\nRICOCHEY-PRISME/2\n0,0,0,5,0,0\n";
            std::ofstream(nomV3,std::ios::binary)<<ancien;
            Partie p1;
            assert(voyagelootui::lancer(profil,p1,0,1)&&p1.pointVoyageLoot()==vierge&&
                   !autoriseRaquette(*p1.pointVoyageLoot()));
            assert(octets(nomV3)==ancien);
            auto auSas=vierge;
            auSas.reprise={5,0,1234,5,3000,false,2};
            auto mutation=auSas;mutation.plan=planBilleEtRaquette;
            assert(!profil.sauverVoyageLoot(mutation)&&octets(nomV3)==ancien);
            assert(profil.sauverVoyageLoot(auSas));
            assert(octets(nomV3).starts_with("RICOCHEY-PRISME-LOOT/3\n1,202\n"));
        }else if(phase=="ancienne-v3-redemarrage"){
            assert(voyagelootui::lancer(profil,partie,5,7));
            const auto v3=*partie.pointVoyageLoot();
            assert(v3.plan==planBille&&v3.graine==202&&!autoriseRaquette(v3)&&v3.reprise.score==1234);
            auto plan2=v3;plan2.plan=planBilleEtRaquette;
            Partie temoin;assert(temoin.reprendreVoyageLoot(plan2));
            assert(partie.stage().Span==temoin.stage().Span&&
                   partie.stage().PowerUps.Num()==temoin.stage().PowerUps.Num()&&partie.stage().PowerUps.Num()>0);
            for(int i=0;i<partie.stage().PowerUps.Num();++i){
                const auto& a=partie.stage().PowerUps[i];const auto& b=temoin.stage().PowerUps[i];
                assert(a.Id==b.Id&&a.Kind==b.Kind&&a.X==b.X&&a.Y==b.Y&&a.Z==b.Z);
            }
            auto ancien=v3;ancien.reprise.section=voyage::sections;
            assert(profil.sauverVoyageLoot(ancien));
            const auto avant=contenus(dossier);
            assert(voyagelootui::recommencer(profil,partie,ancien,true,203));
            assert(partie.pointVoyageLoot()->plan==planBilleEtRaquette&&
                   autoriseRaquette(*partie.pointVoyageLoot())&&partie.pointVoyageLoot()->graine==203);
            auto apres=contenus(dossier);
            assert(apres.at("Voyage-Prisme-Loot3-Archive-00000000000000ca.sauve")==avant.at(nomV3.filename().string()));
            assert(apres.at(nomV3.filename().string()).starts_with("RICOCHEY-PRISME-LOOT/3\n2,203\n"));
            apres.erase("Voyage-Prisme-Loot3-Archive-00000000000000ca.sauve");apres.erase(nomV3.filename().string());
            auto voisins=avant;voisins.erase(nomV3.filename().string());
            assert(apres==voisins);
            puts("V3 plan 1 vierge et avancée conservées, mêmes placements que plan 2, ancienne archive exacte.");
        }else if(phase=="neuf"){
            assert(profil.sauverVoyage(v1)&&profil.sauverVoyage(v2));
            assert(voyagelootui::etat(profil).nature==E::Absent);
            assert(routevoyage::orienter(true,E::Absent).principale==A::ReprendreAncien);
            bool invalide=false;
            const auto v2relu=profil.lireVoyage(invalide);
            assert(!invalide&&v2relu==v2&&partie.reprendreVoyage(*v2relu)&&!partie.pointVoyageLoot()&&!partie.lootEnVol());
            const auto fichiersAnciens=contenus(dossier);
            assert(voyagelootui::lancer(profil,partie,-1,88)&&partie.pointVoyageLoot()&&partie.pointVoyageLoot()->graine==88);
            assert(autoriseRaquette(*partie.pointVoyageLoot()));
            assert(!voyagelootui::lancer(profil,partie,-1,89));
            auto fichiersApres=contenus(dossier);
            assert(fichiersApres.erase(nomV3.filename().string())==1&&fichiersApres==fichiersAnciens);
            auto avance=*partie.pointVoyageLoot();
            avance.reprise={5,0,1234,5,3000,false,2};
            assert(profil.sauverVoyageLoot(avance));
        }else if(phase=="redemarrage"){
            const auto choix=voyagelootui::etat(profil);
            assert(choix.nature==E::Actif&&choix.section==5);
            assert(routevoyage::orienter(true,choix.nature).secondaire==A::ReprendreAncien);
            assert(voyagelootui::lancer(profil,partie,5,89));
            assert(partie.pointVoyageLoot()->graine==88&&partie.etat().Stage==5&&partie.etat().Score==1234);
            bool invalide=false;
            const auto v2relu=profil.lireVoyage(invalide);
            assert(!invalide&&v2relu==v2&&partie.reprendreVoyage(*v2relu)&&!partie.pointVoyageLoot()&&!partie.lootEnVol());
            assert(profil.sauverVoyageLoot(termine)&&voyagelootui::etat(profil).nature==E::Termine);
            assert(!voyagelootui::lancer(profil,partie,-1,89));
            const auto fichiersFinis=contenus(dossier);
            assert(!voyagelootui::recommencer(profil,partie,termine,false,90));
            assert(contenus(dossier)==fichiersFinis);
            const auto archive=dossier/"Voyage-Prisme-Loot3-Archive-0000000000000058.sauve";
            std::ofstream(archive)<<"fichier voisin conflictuel";
            const auto conflit=contenus(dossier);
            assert(!voyagelootui::recommencer(profil,partie,termine,true,90)&&contenus(dossier)==conflit);
            assert(std::filesystem::remove(archive));
            // Un autre processus sous verrou voit un refus net, sans fichier.
            const int verrou=open(dossier.c_str(),O_RDONLY|O_DIRECTORY|O_CLOEXEC);
            assert(verrou>=0&&flock(verrou,LOCK_EX|LOCK_NB)==0);
            assert(resultat(lanceProcessus(argv,"processus-a"))==71&&contenus(dossier)==fichiersFinis);
            assert(close(verrou)==0);
            // Simule une interruption juste après l’archivage, puis lance
            // deux vraies instances en concurrence sur le même point attendu.
            std::filesystem::create_hard_link(nomV3,archive);
            const auto a=lanceProcessus(argv,"processus-a");
            const auto b=lanceProcessus(argv,"processus-b");
            const auto sa=resultat(a),sb=resultat(b);
            assert((sa==0&&sb==71)||(sa==71&&sb==0));
            auto resultatCourse=contenus(dossier);
            assert(resultatCourse.at(archive.filename().string())==fichiersFinis.at(nomV3.filename().string()));
            auto initial=profil.lireVoyageLoot(invalide);
            assert(!invalide&&initial&&initial->graine==(sa==0?91:92)&&initial->reprise==voyage::Reprise{.bareme=2});
            assert(!profil.sauverVoyageLoot(termine)); // ancien processus retardé
            assert(resultatCourse.erase(archive.filename().string())==1);
            auto anciens=fichiersFinis;
            resultatCourse.erase(nomV3.filename().string());anciens.erase(nomV3.filename().string());
            assert(resultatCourse==anciens);
            // Redémarrage direct du nouveau Voyage depuis le point créé.
            assert(resultat(lanceProcessus(argv,"processus-relecture"))==0);
            puts("Annulation, archive étrangère, verrou externe, deux processus concurrents, archive après interruption et nouveau départ vérifiés.");
            // Fichier invalide, y compris lien cassé : ne pas le remplacer.
            std::filesystem::remove(nomV3);
            std::filesystem::create_symlink(dossier/"absent",nomV3);
            assert(voyagelootui::etat(profil).nature==E::Invalide);
            assert(!voyagelootui::lancer(profil,partie,-1,89)&&std::filesystem::is_symlink(nomV3));
            std::filesystem::remove(nomV3);
            const std::string futur="RICOCHEY-PRISME-LOOT/3\n3,202\nRICOCHEY-PRISME/2\n0,0,0,5,0,0\n";
            std::ofstream(nomV3)<<futur;
            assert(voyagelootui::etat(profil).nature==E::Invalide);
            const auto avant=contenus(dossier);
            assert(!voyagelootui::lancer(profil,partie,-1,89)&&octets(nomV3)==futur);
            assert(!voyagelootui::recommencer(profil,partie,termine,true,90));
            assert(contenus(dossier)==avant);
        }else assert(false);
        assert(octets(dossier/"Voyage-Prisme.sauve")==voyage::encoder(v1));
        assert(octets(dossier/"Voyage-Prisme-FERRO2.sauve")==voyage::encoder(v2));
        printf("Route Voyage %s : V1/V2 byte-identiques ; V3 autonome.\n",phase.c_str());
    }
}
