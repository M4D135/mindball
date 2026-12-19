#define NOMINMAX
#include <windows.h>
#include <shlobj.h>
#include <shellapi.h>
#include "DepotVoyageV3.hpp"
#include <cassert>
#include <cstdio>
#include <fstream>

namespace {
using namespace voyage::loot;
using Etat=win::DepotVoyageV3::Etat;
const Point premier{{.bareme=2},0x0123456789abcdefULL},neuf{{.bareme=2},9};
const Point fin{{.section=160,.vies=3,.tick=150000,.bareme=2},premier.graine};
constexpr DWORD refus=71;

auto lire(const std::filesystem::path& p){
    std::ifstream f(p,std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(f),{});
}
void ecrire(const std::filesystem::path& p,const std::string& s){
    std::ofstream f(p,std::ios::binary);f<<s;assert(bool(f));
}
struct Arguments {
    int n=0;
    PWSTR* v=CommandLineToArgvW(GetCommandLineW(),&n);
    ~Arguments(){if(v)LocalFree(v);}
};
std::wstring executable(){
    std::array<wchar_t,32768> buf{};const auto n=GetModuleFileNameW(nullptr,buf.data(),DWORD(buf.size()));
    assert(n&&n<buf.size());return {buf.data(),n};
}
HANDLE lance(const std::wstring& arguments){
    const auto exe=executable();auto commande=L"\""+exe+L"\" "+arguments;
    STARTUPINFOW start{};start.cb=sizeof(start);PROCESS_INFORMATION p{};
    assert(CreateProcessW(exe.c_str(),commande.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&start,&p));
    CloseHandle(p.hThread);return p.hProcess;
}
DWORD resultat(HANDLE enfant){
    const auto attente=WaitForSingleObject(enfant,15000);
    if(attente!=WAIT_OBJECT_0){
        TerminateProcess(enfant,77);WaitForSingleObject(enfant,1000);
        std::fprintf(stderr,"Enfant V3 sans resultat, attente=%lu\n",static_cast<unsigned long>(attente));
        std::abort();
    }
    DWORD code=0;assert(GetExitCodeProcess(enfant,&code));return code;
}
int enfant(const Arguments& args){
    assert(args.n>=4);
    const std::filesystem::path d(args.v[2]);
    win::DepotVoyageV3 depot(d);
    const std::wstring_view phase(args.v[1]);
    const bool choixA=std::wstring_view(args.v[3])==L"A";
    const Point nouveau{{.bareme=2},choixA?91U:92U};
    if(phase==L"--relire"){
        assert(args.n==4);
        const auto resultat=depot.lire();
        assert(resultat.etat==Etat::Actif&&resultat.point==nouveau);
        assert(lire(depot.archive(premier.graine))==encoder(fin));
        assert(lire(d/L"Voyage-Prisme.sauve")=="temoin historique 1"&&
               lire(d/L"Voyage-Prisme-FERRO2.sauve")=="temoin historique 2");
        puts("Nouvel exe : gagnant, archive exacte et V1/V2 relus.");
        return 0;
    }
    if(phase==L"--course"){
        assert(args.n==6);
        win::Poignee depart(OpenEventW(SYNCHRONIZE,FALSE,args.v[4]));
        win::Poignee pret(OpenEventW(EVENT_MODIFY_STATE,FALSE,args.v[5]));
        assert(depart&&pret&&SetEvent(pret.get()));
        assert(WaitForSingleObject(depart.get(),10000)==WAIT_OBJECT_0);
    }else assert(phase==L"--sous-verrou"&&args.n==4);
    return depot.renouveler(fin,nouveau,true)?0:refus;
}
}

int main(){
    Arguments args;assert(args.v);
    if(args.n>1)return enfant(args);
    const auto nonce=std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64());
    const auto d=std::filesystem::temp_directory_path()/(L"Ricochey-V3-disque-QA-"+nonce);
    assert(CreateDirectoryW(d.c_str(),nullptr));
    struct Fin{std::filesystem::path d;~Fin(){std::error_code e;std::filesystem::remove_all(d,e);}} retire{d};
    wchar_t racine[MAX_PATH]{},systeme[64]{};DWORD drapeaux=0;
    assert(GetVolumePathNameW(d.c_str(),racine,MAX_PATH));
    assert(GetVolumeInformationW(racine,nullptr,0,nullptr,nullptr,&drapeaux,systeme,64));
    printf("Volume de la fixture Windows: %ls (reparse=%s, hardlinks=%s).\n",systeme,
           drapeaux&FILE_SUPPORTS_REPARSE_POINTS?"oui":"non",drapeaux&FILE_SUPPORTS_HARD_LINKS?"oui":"non");
    const auto v1=d/L"Voyage-Prisme.sauve",v2=d/L"Voyage-Prisme-FERRO2.sauve",v3=d/L"Voyage-Prisme-Loot3.sauve";
    ecrire(v1,"temoin historique 1");ecrire(v2,"temoin historique 2");
    win::DepotVoyageV3 a(d),b(d);
    assert(a.lire().etat==Etat::Absent&&a.sauver(premier,{}));
    assert(!b.sauver(neuf,{})&&a.sauver(fin,premier)&&!b.sauver(fin,premier));
    const auto octets=lire(v3);auto archive=a.archive(premier.graine);
    assert(!a.renouveler(fin,neuf,false)&&lire(v3)==octets&&!std::filesystem::exists(archive));
    ecrire(archive,octets); // Mêmes octets, autre fichier : on le refuse.
    assert(!a.renouveler(fin,neuf,true)&&lire(v3)==octets);
    assert(std::filesystem::remove(archive));
    const auto dossier=L" \""+d.wstring()+L"\" ";
    {
        win::Poignee tenu(CreateMutexW(nullptr,FALSE,win::DepotVoyageV3::nomMutex()));
        assert(tenu&&WaitForSingleObject(tenu.get(),1000)==WAIT_OBJECT_0);
        win::Poignee bloque(lance(L"--sous-verrou"+dossier+L"A"));
        const auto code=resultat(bloque.get());
        assert(ReleaseMutex(tenu.get()));
        assert(code==refus&&lire(v3)==octets&&!std::filesystem::exists(archive));
        puts("Processus sous verrou externe : refus, aucun changement.");
    }
    assert(CreateHardLinkW(archive.c_str(),v3.c_str(),nullptr)); // panne après archive
    const auto nom=L"Local\\Estrasse.RicocheyFERRO.VoyageV3.QA."+nonce;
    win::Poignee go(CreateEventW(nullptr,TRUE,FALSE,nom.c_str()));
    win::Poignee pretA(CreateEventW(nullptr,TRUE,FALSE,(nom+L".A").c_str()));
    win::Poignee pretB(CreateEventW(nullptr,TRUE,FALSE,(nom+L".B").c_str()));
    assert(go&&pretA&&pretB);
    win::Poignee pa(lance(L"--course"+dossier+L"A "+nom+L" "+nom+L".A"));
    win::Poignee pb(lance(L"--course"+dossier+L"B "+nom+L" "+nom+L".B"));
    HANDLE prets[]{pretA.get(),pretB.get()};
    assert(WaitForMultipleObjects(2,prets,TRUE,10000)==WAIT_OBJECT_0&&SetEvent(go.get()));
    const auto ra=resultat(pa.get()),rb=resultat(pb.get());
    assert((ra==0&&rb==refus)||(rb==0&&ra==refus));
    puts("Deux processus simultanés : un seul renouvellement.");
    assert(lire(archive)==octets&&!b.renouveler(fin,neuf,true));
    win::Poignee relecteur(lance(L"--relire"+dossier+(ra==0?L"A":L"B")));
    assert(resultat(relecteur.get())==0);
    ecrire(v3,"corrompu");
    assert(a.lire().etat==Etat::Invalide&&!a.sauver(premier,{})&&lire(v3)=="corrompu");
    assert(std::filesystem::remove(v3));
    const auto cible=d/L"Cible inexistante";
    bool lien=CreateSymbolicLinkW(v3.c_str(),cible.c_str(),0x2)!=0; // Sans élévation si le runner le permet.
    if(!lien&&GetLastError()==ERROR_INVALID_PARAMETER)
        lien=CreateSymbolicLinkW(v3.c_str(),cible.c_str(),0)!=0; // Ne pas confondre drapeau indisponible et privilège absent.
    if(lien){
        const auto attributs=GetFileAttributesW(v3.c_str());
        assert(attributs!=INVALID_FILE_ATTRIBUTES&&(attributs&FILE_ATTRIBUTE_REPARSE_POINT));
        assert(!std::filesystem::exists(cible)&&a.lire().etat==Etat::Invalide&&
               !a.sauver(premier,{})&&!a.renouveler(fin,neuf,true)&&GetFileAttributesW(v3.c_str())==attributs);
        assert(DeleteFileW(v3.c_str()));
        puts("Lien brisé/reparse réel : refus, lien intact.");
    }else{
        const auto e=GetLastError();
        assert(e==ERROR_PRIVILEGE_NOT_HELD||e==ERROR_NOT_SUPPORTED||e==ERROR_INVALID_PARAMETER||e==ERROR_ACCESS_DENIED);
        printf("SKIP lien brisé/reparse : création interdite/non prise en charge (Win32 %lu).\n",static_cast<unsigned long>(e));
    }
    assert(lire(v1)=="temoin historique 1"&&lire(v2)=="temoin historique 2");
    puts("V3: annulation, concurrence réelle, archive exacte, panne intermédiaire, corruption et V1/V2 intacts.");
}
