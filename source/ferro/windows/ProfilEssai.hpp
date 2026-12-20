#pragma once
#include "RepriseLocale.hpp"

// Une seule destination possible pour le kit. La session ne reçoit jamais de
// chemin de sauvegarde de l'utilisateur, de l'environnement TEMP ou du CWD.
namespace win {
class ProfilEssai {
    static std::filesystem::path preparer(){
        PWSTR local=nullptr;
        const auto hr=SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&local);
        std::unique_ptr<wchar_t,decltype(&CoTaskMemFree)> garde(local,&CoTaskMemFree);
        if(FAILED(hr)||!local||!std::filesystem::path(local).is_absolute())
            throw std::runtime_error("LocalAppData indisponible");
        const auto p=std::filesystem::path(local)/L"Ricochey-Essai-Attentes";
        if(!CreateDirectoryW(p.c_str(),nullptr)&&GetLastError()!=ERROR_ALREADY_EXISTS)
            throw std::runtime_error("Creation impossible");
        return p;
    }
public:
    const std::filesystem::path dossier=preparer();
private:
    // Refuser une jonction et conserver le handle sans FILE_SHARE_DELETE
    // jusqu'à la fermeture du journal et des deux files d'écriture.
    Poignee reserve{CreateFileW(dossier.c_str(),FILE_READ_ATTRIBUTES|FILE_ADD_FILE,
        FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr)};
public:
    ProfilEssai(){
        BY_HANDLE_FILE_INFORMATION info{};
        if(!reserve||!GetFileInformationByHandle(reserve.get(),&info)||
           !(info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)||(info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT))
            throw std::runtime_error("Dossier non local ou inaccessible");
        for(const auto nom:{L"Voyage-Prisme.sauve",L"Voyage-Prisme-FERRO2.sauve",L"Voyage-Prisme-Loot3.sauve"}){
            Poignee f(CreateFileW((dossier/nom).c_str(),FILE_READ_ATTRIBUTES,
                FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,
                FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_BACKUP_SEMANTICS,nullptr));
            if(!f&&GetLastError()==ERROR_FILE_NOT_FOUND)continue;
            if(!f||!GetFileInformationByHandle(f.get(),&info)||info.nNumberOfLinks!=1||
               (info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)))
                throw std::runtime_error("Fichier de test partage ou inaccessible");
        }
    }
};
}
