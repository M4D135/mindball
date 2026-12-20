#pragma once
#include "RepriseLocale.hpp"
#include "../RepriseLootVol.hpp"
#include "../RouteVoyage.hpp"

namespace win {
#ifdef RICOCHEY_KIT_ESSAI
inline constexpr wchar_t verrouRepriseV3[]=L"Local\\Estrasse.RicocheyTestAttentes.VoyageV3.1";
#else
inline constexpr wchar_t verrouRepriseV3[]=L"Local\\Estrasse.RicocheyFERRO.VoyageV3.1";
#endif
class DepotVoyageV3 {
    using Point=voyage::loot::Point;
    std::filesystem::path dossier;
    auto fichier() const { return dossier/L"Voyage-Prisme-Loot3.sauve"; }
    struct Verrou{
        Poignee h{CreateMutexW(nullptr,FALSE,verrouRepriseV3)};
        bool pris=false;
        Verrou(){if(h){auto s=WaitForSingleObject(h.get(),3000);pris=s==WAIT_OBJECT_0||s==WAIT_ABANDONED;}}
        ~Verrou(){if(pris)ReleaseMutex(h.get());}
    };
    static bool regulier(HANDLE h,BY_HANDLE_FILE_INFORMATION& i){
        return GetFileInformationByHandle(h,&i)&&
               !(i.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY));
    }
    static bool meme(const std::filesystem::path& a,const std::filesystem::path& b){
        BY_HANDLE_FILE_INFORMATION x{},y{};
        Poignee f(CreateFileW(a.c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
                              nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
        Poignee g(CreateFileW(b.c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
                              nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
        return f&&g&&regulier(f.get(),x)&&regulier(g.get(),y)&&
            x.dwVolumeSerialNumber==y.dwVolumeSerialNumber&&x.nFileIndexHigh==y.nFileIndexHigh&&x.nFileIndexLow==y.nFileIndexLow;
    }
    bool remplacer(const std::string& octets) const {
        std::error_code e;std::filesystem::create_directories(dossier,e);if(e)return false;
        const auto tmp=dossier/(L".Voyage3-"+std::to_wstring(GetCurrentProcessId())+
                                L"-"+std::to_wstring(GetTickCount64())+L".tmp");
        bool ok=false;
        {
            Poignee h(CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr));
            if(!h)return false;
            DWORD n=0;
            ok=WriteFile(h.get(),octets.data(),DWORD(octets.size()),&n,nullptr)&&n==octets.size()&&FlushFileBuffers(h.get());
        }
        if(ok&&MoveFileExW(tmp.c_str(),fichier().c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return true;
        DeleteFileW(tmp.c_str());return false;
    }
public:
    using Etat=routevoyage::EtatV3;
    struct Lecture {Etat etat;std::optional<Point> point;};
    explicit DepotVoyageV3(std::filesystem::path profil):dossier(std::move(profil)){}
    Lecture lire() const{
        if(dossier.empty())return {Etat::Invalide,{}};
        Poignee h(CreateFileW(fichier().c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,
                              nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
        if(!h){const auto e=GetLastError();return {e==ERROR_FILE_NOT_FOUND||e==ERROR_PATH_NOT_FOUND?
                                                   Etat::Absent:Etat::Invalide,{}};}
        BY_HANDLE_FILE_INFORMATION i{};
        if(!regulier(h.get(),i)||i.nFileSizeHigh||!i.nFileSizeLow||i.nFileSizeLow>180)return {Etat::Invalide,{}};
        std::array<char,181> bytes{};DWORD n=0;
        if(!ReadFile(h.get(),bytes.data(),DWORD(bytes.size()),&n,nullptr)||n!=i.nFileSizeLow)return {Etat::Invalide,{}};
        const auto p=voyage::loot::decoder({bytes.data(),n});
        if(!p)return {Etat::Invalide,{}};
        return {p->reprise.terminee()?Etat::Termine:Etat::Actif,p};
    }
    bool sauver(const Point& point,const std::optional<Point>& attendu)const{
        const auto b=voyage::loot::encoder(point);if(b.empty()||dossier.empty())return false;
        Verrou garde;if(!garde.pris)return false;
        const auto actuel=lire();
        if(actuel.etat==Etat::Invalide||actuel.etat==Etat::Termine||actuel.point!=attendu)return false;
        if(attendu&&(attendu->graine!=point.graine||attendu->plan!=point.plan||point.reprise.section<=attendu->reprise.section||
                     point.reprise.tick<=attendu->reprise.tick))return false;
        if(!attendu&&(point.plan!=voyage::loot::revision||point.reprise!=voyage::Reprise{.bareme=2}))return false;
        return remplacer(b);
    }
    auto archive(std::uint64_t graine)const{
        constexpr wchar_t hex[]=L"0123456789abcdef";
        std::wstring code(16,L'0');
        for(int i=15;i>=0;--i){code[i]=hex[graine&15];graine>>=4;}
        return dossier/(L"Voyage-Prisme-Loot3-Archive-"+code+L".sauve");
    }
    bool renouveler(const Point& attendu,const Point& neuf,bool confirme)const{
        if(!confirme||dossier.empty()||!attendu.reprise.terminee()||attendu.graine==neuf.graine||
           neuf.plan!=voyage::loot::revision||neuf.reprise!=voyage::Reprise{.bareme=2})return false;
        const auto b=voyage::loot::encoder(neuf);if(b.empty())return false;
        Verrou garde;if(!garde.pris)return false;
        const auto actuel=lire();if(actuel.etat!=Etat::Termine||actuel.point!=attendu)return false;
        const auto a=archive(attendu.graine);
        // Same-volume hard link, never replace an existing archive.
        if(!CreateHardLinkW(a.c_str(),fichier().c_str(),nullptr)){
            const auto code=GetLastError();
            if((code!=ERROR_ALREADY_EXISTS&&code!=ERROR_FILE_EXISTS)||!meme(fichier(),a))return false;
        }
        return remplacer(b);
    }
};
}
