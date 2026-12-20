#pragma once
#include "../RepriseVoyage.hpp"
#include <array>
#include <atomic>
#include <condition_variable>
#include <filesystem>
#include <mutex>
#include <thread>

namespace win {
#ifdef RICOCHEY_KIT_ESSAI
inline constexpr wchar_t verrouRepriseV1V2[]=L"Local\\Estrasse.RicocheyTestAttentes.RepriseVoyage.1";
#else
inline constexpr wchar_t verrouRepriseV1V2[]=L"Local\\Estrasse.RicocheyFERRO.RepriseVoyage.1";
#endif
class Poignee {
    HANDLE p=INVALID_HANDLE_VALUE;
public:
    explicit Poignee(HANDLE v=INVALID_HANDLE_VALUE):p(v){}
    ~Poignee(){if(p&&p!=INVALID_HANDLE_VALUE)CloseHandle(p);}
    Poignee(Poignee const&)=delete;
    Poignee& operator=(Poignee const&)=delete;
    HANDLE get() const{return p;}
    explicit operator bool() const{return p&&p!=INVALID_HANDLE_VALUE;}
};
enum class LectureVoyage {Absent,Lisible,Illisible,Inaccessible};
struct EtatRepriseLocale {
    LectureVoyage statut=LectureVoyage::Absent;
    std::optional<voyage::Reprise> point;
    bool protege()const{return statut==LectureVoyage::Illisible||statut==LectureVoyage::Inaccessible;}
};
inline std::filesystem::path destinationVoyage(){
    PWSTR dossier=nullptr;
    const auto hr=SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&dossier);
    if(FAILED(hr)||!dossier){CoTaskMemFree(dossier);return {};}
    std::filesystem::path p(dossier);CoTaskMemFree(dossier);
    return p/L"Estrasse"/L"Ricochey FERRO"/L"Voyage-Prisme.sauve";
}
class RepriseLocale {
    std::filesystem::path fichier;
    int bareme;
public:
    explicit RepriseLocale(std::filesystem::path p,int v=1):fichier(std::move(p)),bareme(v){}
    EtatRepriseLocale lire()const{
        using Etat=LectureVoyage;
        if(fichier.empty())return {Etat::Inaccessible,{}};
        Poignee f(CreateFileW(fichier.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
            nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
        if(!f){
            const auto code=GetLastError();
            return {(code==ERROR_FILE_NOT_FOUND||code==ERROR_PATH_NOT_FOUND)?Etat::Absent:Etat::Inaccessible,{}};
        }
        BY_HANDLE_FILE_INFORMATION info{};
        if(!GetFileInformationByHandle(f.get(),&info))return {Etat::Inaccessible,{}};
        if((info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY))||
            info.nFileSizeHigh||!info.nFileSizeLow||info.nFileSizeLow>120)return {Etat::Illisible,{}};
        std::array<char,121> bytes{};
        DWORD n=0;
        if(!ReadFile(f.get(),bytes.data(),DWORD(bytes.size()),&n,nullptr))return {Etat::Inaccessible,{}};
        if(n!=info.nFileSizeLow)return {Etat::Illisible,{}};
        const auto reprise=voyage::decoder({bytes.data(),n});
        return reprise&&reprise->bareme==bareme?EtatRepriseLocale{Etat::Lisible,reprise}:EtatRepriseLocale{Etat::Illisible,{}};
    }
    bool sauver(const voyage::Reprise& point,const std::optional<voyage::Reprise>& attendu)const{
        const auto octets=voyage::encoder(point);
        if(fichier.empty()||octets.empty()||point.bareme!=bareme)return false;
        // Tous les exemplaires Windows de la session utilisent le même verrou
        // pour relire puis remplacer. Une autre partie ouverte ne peut pas
        // écraser silencieusement le checkpoint qui vient d'être écrit.
        Poignee mutex(CreateMutexW(nullptr,FALSE,verrouRepriseV1V2));
        if(!mutex)return false;
        const DWORD verrou=WaitForSingleObject(mutex.get(),3000);
        if(verrou!=WAIT_OBJECT_0&&verrou!=WAIT_ABANDONED)return false;
        struct Deverrou{HANDLE h;~Deverrou(){ReleaseMutex(h);}} relache{mutex.get()};
        const auto precedent=lire();
        if(precedent.protege()||precedent.point!=attendu)return false;
        std::error_code erreur;
        std::filesystem::create_directories(fichier.parent_path(),erreur);
        if(erreur)return false;
        // Nouveau fichier dans le même dossier : jamais de copie inter-volume.
        auto provisoire=fichier.parent_path()/(L".Voyage-"+std::to_wstring(GetCurrentProcessId())+
            L"-"+std::to_wstring(GetTickCount64())+L".tmp");
        {
            Poignee f(CreateFileW(provisoire.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,
                FILE_ATTRIBUTE_NORMAL,nullptr));
            if(!f)return false;
            DWORD n=0;
            const bool ok=WriteFile(f.get(),octets.data(),DWORD(octets.size()),&n,nullptr)
                &&n==octets.size()&&FlushFileBuffers(f.get());
            if(!ok){
                // Delete sur NT doit arriver après la fermeture du handle.
                erreur=std::make_error_code(std::errc::io_error);
            }
        }
        if(erreur){DeleteFileW(provisoire.c_str());return false;}
        if(!MoveFileExW(provisoire.c_str(),fichier.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){
            DeleteFileW(provisoire.c_str());return false;
        }
        return true;
    }
};
class FileRepriseLocale {
    RepriseLocale depot;
    EtatRepriseLocale origine;
    std::optional<voyage::Reprise> attendu;
    std::optional<voyage::Reprise> prochain;
    std::mutex mutex;
    std::condition_variable reveil;
    bool fin=false;
    std::atomic_bool echec=false;
    std::thread travail;
    void executer(){
        for(;;){
            std::optional<voyage::Reprise> p;
            {
                std::unique_lock garde(mutex);
                reveil.wait(garde,[&]{return fin||prochain.has_value();});
                if(!prochain&&fin)return;
                std::swap(p,prochain);
            }
            if(depot.sauver(*p,attendu)){attendu=p;echec=false;}
            else echec=true;
        }
    }
public:
    explicit FileRepriseLocale(std::filesystem::path p,int bareme=1):depot(std::move(p),bareme),origine(depot.lire()),
        attendu(origine.point),echec(origine.protege()),travail([this]{executer();}){}
    ~FileRepriseLocale(){fermer();}
    const EtatRepriseLocale& initial()const{return origine;}
    bool avertissement()const{return echec.load();}
    bool proposer(const voyage::Reprise& p){
        if(!p.valide()||origine.protege())return false;
        {
            std::lock_guard garde(mutex);
            if(fin)return false;
            prochain=p; // si deux sas sont traversés avant l'écriture, garder le dernier valide
        }
        reveil.notify_one();
        return true;
    }
    void fermer(){
        {
            std::lock_guard garde(mutex);fin=true;
        }
        reveil.notify_one();
        if(travail.joinable())travail.join();
    }
};
inline std::filesystem::path destinationFerro2(const std::filesystem::path& classique){
    return classique.empty()?std::filesystem::path{}:classique.parent_path()/L"Voyage-Prisme-FERRO2.sauve";
}
class ReprisesVoyageLocales {
    FileRepriseLocale classique,ferro;
public:
    explicit ReprisesVoyageLocales(const std::filesystem::path& destination)
        :classique(destination,1),ferro(destinationFerro2(destination),2){}
    const EtatRepriseLocale& initial()const{
        return ferro.initial().statut==LectureVoyage::Absent?classique.initial():ferro.initial();
    }
    bool avertissement()const{
        return ferro.avertissement()||
           (ferro.initial().statut==LectureVoyage::Absent&&classique.avertissement());
    }
    bool proposer(const voyage::Reprise& point){
        return point.bareme==2?ferro.proposer(point):point.bareme==1&&classique.proposer(point);
    }
    void fermer(){classique.fermer();ferro.fermer();}
};

}
