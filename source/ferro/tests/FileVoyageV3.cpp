#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#include "../windows/DepotVoyageV3.hpp"
#include "../windows/FileVoyageV3.hpp"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <future>
#include <iterator>
#include <stdexcept>
#include <thread>
#include <vector>

namespace {
using namespace std::chrono_literals;
namespace fs=std::filesystem;
using Point=voyage::loot::Point;
using Attendu=std::optional<Point>;
using Depot=win::DepotVoyageV3;
using File=win::FileVoyageV3;

void exiger(bool ok,const char* message){
    if(!ok)throw std::runtime_error(message);
}

struct Dossier {
    fs::path racine=fs::temp_directory_path()/(L"Ricochey-FileV3-"+
        std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64()));
    Dossier(){exiger(CreateDirectoryW(racine.c_str(),nullptr)!=0,"dossier temporaire deja occupe");}
    ~Dossier(){std::error_code e;fs::remove_all(racine,e);}
};

// Points témoins de disque, sans fabriquer de Partie ni ouvrir le profil joueur.
Point sas(int n){
    Point p{{.bareme=2},0x5ba9df300001ULL};
    p.reprise.section=n;
    p.reprise.tick=2431*n;
    p.reprise.score=192*n;
    p.reprise.bouclier=(n%2)!=0;
    return p;
}
fs::path fichier(const fs::path& base){return base/L"Voyage-Prisme-Loot3.sauve";}
std::string octets(const fs::path& base){
    std::ifstream f(fichier(base),std::ios::binary);
    exiger(f.is_open(),"lecture du fichier V3");
    return std::string(std::istreambuf_iterator<char>{f},{});
}
bool reprise(const fs::path& base,int n){
    const auto lu=Depot(base).lire();
    return lu.point==sas(n)&&routevoyage::orienter(false,lu.etat).principale==
           routevoyage::Action::ReprendreCapsules&&octets(base)==voyage::loot::encoder(sas(n));
}

// Simuler une E/S en attente par un verrou commandé par le test. Une borne
// de secours évite de bloquer le processus si proposer devient synchrone.
struct DisqueLent {
    std::promise<void> entree,sortie;
    bool attendre(){
        entree.set_value();
        return sortie.get_future().wait_for(5s)==std::future_status::ready;
    }
    void demarre(){exiger(entree.get_future().wait_for(5s)==std::future_status::ready,"aucune ecriture");}
    void liberer(){sortie.set_value();}
};

void comparer(const fs::path& racine){
    const auto direct=racine/L"direct",fifo=racine/L"fifo";
    Depot a(direct),b(fifo);
    exiger(a.sauver(sas(0),{})&&b.sauver(sas(0),{}),"creation V3");
    DisqueLent temoin;
    auto synchrone=std::async(std::launch::async,[&]{
        if(!temoin.attendre())return false;
        for(int i=1;i<=3;++i)if(!a.sauver(sas(i),sas(i-1)))return false;
        return true;
    });
    temoin.demarre();
    const auto bloque=synchrone.wait_for(50ms);
    temoin.liberer();
    exiger(bloque==std::future_status::timeout&&synchrone.get()&&reprise(direct,3),"temoin synchrone");

    DisqueLent lent;
    std::vector<int> ordre;
    File file([&](const Point& p,const Attendu& attendu){
        if(ordre.empty()&&!lent.attendre())return false;
        ordre.push_back(p.reprise.section);
        return b.sauver(p,attendu);
    });
    exiger(file.proposer(sas(1),sas(0)),"premier sas");
    lent.demarre();
    // Les trois propositions doivent revenir AVANT la libération du disque.
    exiger(file.proposer(sas(2),sas(1))&&file.proposer(sas(3),sas(2))&&
           !file.erreur()&&reprise(fifo,0),"jeu bloque ou point publie trop tot");
    std::promise<void> debut;
    auto lecteur=std::async(std::launch::async,[&]{
        debut.set_value();
        return file.vider()&&reprise(fifo,3);
    });
    debut.get_future().wait();
    const auto attend=lecteur.wait_for(50ms);
    lent.liberer();
    exiger(attend==std::future_status::timeout&&lecteur.get(),"lecture avant la fin de la file");
    exiger(ordre==std::vector<int>{1,2,3}&&octets(direct)==octets(fifo)&&file.vider(),
           "ordre, octets ou seconde vidange incorrects");
    std::puts("V3 synchrone retenue, FIFO 1/2/3 proposee pendant le blocage, lecture apres vidange et octets identiques.");
}

void fermeture(const fs::path& base){
    Depot d(base);
    exiger(d.sauver(sas(0),{}),"creation avant fermeture");
    DisqueLent lent;
    std::promise<void> fin;
    auto joueur=std::async(std::launch::async,[&]{
        File file([&](const Point& p,const Attendu& attendu){
            if(p.reprise.section==1&&!lent.attendre())return false;
            return d.sauver(p,attendu);
        });
        const bool ok=file.proposer(sas(1),sas(0))&&file.proposer(sas(2),sas(1));
        fin.set_value();
        return ok; // Seul le destructeur attend les deux enregistrements.
    });
    lent.demarre();
    fin.get_future().wait();
    const auto attend=joueur.wait_for(50ms);
    lent.liberer();
    exiger(attend==std::future_status::timeout&&joueur.get()&&reprise(base,2),"fermeture prematuree");
    std::puts("V3 fermeture pendant une ecriture, les deux sas ont ete sauves avant le retour du destructeur.");
}

// Capacité de la file seule. Les autres cas vérifient le dépôt natif.
void capacite(){
    DisqueLent lent;
    int prochain=1;
    File file([&](const Point& p,const Attendu& attendu){
        if(prochain==1&&!lent.attendre())return false;
        if(p!=sas(prochain)||attendu!=sas(prochain-1))return false;
        ++prochain;
        return true;
    });
    exiger(file.proposer(sas(1),sas(0)),"debut de file");
    lent.demarre();
    for(int i=2;i<=voyage::sections;++i)
        exiger(file.proposer(sas(i),sas(i-1)),"file prematurement saturee");
    exiger(!file.proposer(sas(1),sas(0)),"ecrasement de la tete");
    lent.liberer();
    exiger(file.vider()&&prochain==voyage::sections+1,"perte durant le tour de file");
    std::puts("V3 capacite de 160 passages, debordement refuse sans perdre une entree.");
}

#ifdef RICOCHEY_CANDIDAT_VOYAGE
void retenter(const fs::path& base,bool concurrent){
    Depot d(base);
    exiger(d.sauver(sas(0),{}),"creation du temoin de nouvel essai");
    DisqueLent lent;
    std::vector<int> ordre;
    File file([&](const Point& point,const Attendu& attendu){
        ordre.push_back(point.reprise.section);
        if(ordre.size()==1){lent.attendre();return false;}
        return d.sauver(point,attendu);
    });
    exiger(file.proposer(sas(1),sas(0)),"premier envoi");
    lent.demarre();
    exiger(!file.retenter()&&file.proposer(sas(2),sas(1))&&file.proposer(sas(3),sas(2)),"file avant erreur");
    lent.liberer();
    const auto limite=std::chrono::steady_clock::now()+5s;
    while(file.occupee()&&std::chrono::steady_clock::now()<limite)std::this_thread::sleep_for(1ms);
    exiger(file.erreur()&&!file.occupee()&&reprise(base,0),"perte du temoin apres erreur");
    exiger(!file.proposerEnVol(sas(4),sas(1))&&file.proposerEnVol(sas(4),sas(3))&&file.erreur(),
           "sas suivant perdu ou chaine invalide acceptee");
    if(concurrent)exiger(d.sauver(sas(5),sas(0)),"point concurrent");
    exiger(file.retenter(),"nouvel essai impossible");
    if(concurrent){
        exiger(!file.vider()&&reprise(base,5)&&ordre==std::vector<int>{1,1},"ecrasement concurrent");
    }else{
        exiger(file.vider()&&!file.retenter()&&reprise(base,4)&&ordre==std::vector<int>{1,1,2,3,4},"ordre au nouvel essai");
    }
}
#endif

void incident(const fs::path& base){
    Depot d(base);
    exiger(d.sauver(sas(0),{})&&d.sauver(sas(1),sas(0)),"point avant incident");
    const auto avant=octets(base);
    DisqueLent lent;
    std::atomic<int> appels=0;
    File file([&](const Point& p,const Attendu& attendu){
        if(++appels==1&&!lent.attendre())return false;
        return d.sauver(p,attendu);
    });
    {
        // Garder l'ancien V3 lisible mais interdire son remplacement atomique.
        win::Poignee verrou(CreateFileW(fichier(base).c_str(),GENERIC_READ,FILE_SHARE_READ,
            nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr));
        exiger(bool(verrou),"verrou du temoin");
        exiger(file.proposer(sas(2),sas(1)),"premiere proposition avant incident");
        lent.demarre();
        exiger(file.proposer(sas(3),sas(2))&&file.proposer(sas(4),sas(3)),"sas en attente refuses");
        lent.liberer();
        const auto limite=std::chrono::steady_clock::now()+5s;
        while(!file.erreur()&&std::chrono::steady_clock::now()<limite)std::this_thread::sleep_for(1ms);
        exiger(file.erreur()&&!file.proposer(sas(5),sas(4))&&file.erreur(),"erreur non persistante");
        exiger(!file.vider()&&!file.erreur()&&appels==1,"suite traitee apres echec ou erreur non rearmee");
    }
    exiger(octets(base)==avant&&reprise(base,1),"point perdu apres echec");
    for(const auto& f:fs::directory_iterator(base))exiger(f.path()==fichier(base),"residu temporaire");
    exiger(file.proposer(sas(2),sas(1))&&file.vider()&&appels==2&&reprise(base,2),"nouvel essai impossible");
    std::puts("V3 remplacement refuse, suivants abandonnes, ancien point intact et nouvelle tentative valide.");
}
}

int main(){
    try{
        Dossier d;
        comparer(d.racine);
        fermeture(d.racine/L"fermeture");
        incident(d.racine/L"incident");
        capacite();
#ifdef RICOCHEY_CANDIDAT_VOYAGE
        retenter(d.racine/L"essai",false);
        retenter(d.racine/L"conflit",true);
        std::puts("V3 nouvel essai 1/1/2/3/4 avec un sas apres panne et refus de remplacer un point concurrent.");
#endif
        return 0;
    }catch(const std::exception& e){
        std::fprintf(stderr,"FileVoyageV3: %s\n",e.what());
        return 1;
    }
}
