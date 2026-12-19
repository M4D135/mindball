#define NOMINMAX
#include <windows.h>
#include <shlobj.h>
#include "DepotVoyageV3.hpp"
#include <cassert>
#include <cstdio>
#include <fstream>

int main(){
    using namespace voyage::loot;
    const auto d=std::filesystem::temp_directory_path()/(L"Ricochey-V3-disque-QA-"+
        std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64()));
    assert(CreateDirectoryW(d.c_str(),nullptr));
    struct Fin{std::filesystem::path d;~Fin(){std::error_code e;std::filesystem::remove_all(d,e);}} retire{d};
    auto lire=[](const auto& p){std::ifstream f(p,std::ios::binary);return std::string(std::istreambuf_iterator<char>(f),{});};
    auto ecrire=[](const auto& p,const std::string& s){std::ofstream f(p,std::ios::binary);f<<s;assert(bool(f));};
    const auto v1=d/L"Voyage-Prisme.sauve",v2=d/L"Voyage-Prisme-FERRO2.sauve",v3=d/L"Voyage-Prisme-Loot3.sauve";
    ecrire(v1,"temoin historique 1");ecrire(v2,"temoin historique 2");
    win::DepotVoyageV3 a(d),b(d);
    const Point premier{{.bareme=2},0x0123456789abcdefULL},neuf{{.bareme=2},9};
    auto fin=premier;fin.reprise.section=160;fin.reprise.tick=150000;fin.reprise.vies=3;
    assert(a.lire().etat==win::DepotVoyageV3::Etat::Absent&&a.sauver(premier,{}));
    assert(!b.sauver(neuf,{})&&a.sauver(fin,premier)&&!b.sauver(fin,premier));
    const auto octets=lire(v3);auto archive=a.archive(premier.graine);
    assert(!a.renouveler(fin,neuf,false)&&lire(v3)==octets&&!std::filesystem::exists(archive));
    ecrire(archive,octets); // Mêmes octets, autre fichier : on le refuse.
    assert(!a.renouveler(fin,neuf,true)&&lire(v3)==octets);
    assert(std::filesystem::remove(archive));
    assert(CreateHardLinkW(archive.c_str(),v3.c_str(),nullptr)); // panne après archive
    assert(a.renouveler(fin,neuf,true)&&lire(archive)==octets&&a.lire().point==neuf);
    assert(!b.renouveler(fin,premier,true));
    ecrire(v3,"corrompu");
    assert(a.lire().etat==win::DepotVoyageV3::Etat::Invalide&&!a.sauver(premier,{})&&lire(v3)=="corrompu");
    assert(lire(v1)=="temoin historique 1"&&lire(v2)=="temoin historique 2");
    puts("V3: annulation, concurrence, archive exacte, panne intermédiaire, corruption et V1/V2 intacts.");
}
