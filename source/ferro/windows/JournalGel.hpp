#pragma once
#include <windows.h>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <memory>
#include <thread>

// Le jeu ne fournit que des phases et des compteurs. Aucune chaîne libre,
// aucun message Win32, contenu d'entrée ou objet de la partie ne transite ici.
namespace win::gel {
using U=std::uint64_t;
enum class Phase:unsigned {init,pompe,message,entrees,simulation,rendu,resize,present,moteur,
                           disque,attente,repos,boucle,dialogue,capture,sortie};
enum class Etat:unsigned {menu,vol,pause,bilan,reduit,attente,erreur,service};
struct Mesures {
    using H=std::chrono::steady_clock;
    const H::time_point origine=H::now();
    U ms()const{return std::chrono::duration_cast<std::chrono::milliseconds>(H::now()-origine).count();}
    // Une lecture atomique associe phase et instant de début, même en cas d'arrêt du jeu.
    std::atomic<U> phase{0},modal{0},travail{0},pompes{0},pas{0},presentations{0},pic{0};
    std::atomic<Etat> etat{Etat::menu};
};
static_assert(std::atomic<U>::is_always_lock_free);
#if (defined(RICOCHEY_CANDIDAT_VOYAGE) || defined(RICOCHEY_VOYAGE_DIRECT)) && !defined(RICOCHEY_TEMOIN_SANS_JOURNAL)
// Installé avant l'application et retiré après destruction de sa file de sauvegarde.
inline Mesures* actif=nullptr;
#else
inline constexpr Mesures* actif=nullptr;
#endif
constexpr auto relache=std::memory_order_relaxed;
struct Zone {
    U precedent=0,debut=0;
    explicit Zone(Phase p){
        if(!actif)return;
        precedent=actif->phase.load(relache);
        debut=actif->ms();
        actif->phase.store((debut<<8)|unsigned(p),relache);
    }
    // La boucle rend la main au nettoyage des ressources, jamais au démarrage.
    Zone(Phase p,Phase suivant):Zone(p){precedent=unsigned(suivant);}
    Zone(const Zone&)=delete;
    ~Zone(){
        // Reprendre le parent à cet instant. Sa durée précédente peut déjà
        // comprendre plusieurs centaines de pompes, de pas ou de présentations.
        if(actif)actif->phase.store((actif->ms()<<8)|(precedent&255),relache);
    }
    void presentation(HRESULT resultat)const{
        if(!actif)return;
        const auto duree=actif->ms()-debut;
        if(resultat==S_OK)actif->presentations.fetch_add(1,relache);
        auto max=actif->pic.load(relache);
        while(duree>max&&!actif->pic.compare_exchange_weak(max,duree,relache)){}
    }
};
struct Redacteur {
    Redacteur(){if(actif)actif->travail.store(actif->ms()+1,relache);}
    ~Redacteur(){if(actif)actif->travail.store(0,relache);}
};

#if defined(RICOCHEY_CANDIDAT_VOYAGE) || defined(RICOCHEY_VOYAGE_DIRECT)
class Journal {
#ifndef RICOCHEY_TEMOIN_SANS_JOURNAL
    struct Donnees:Mesures {
        static constexpr DWORD largeur=256,places=1024;
        HANDLE fichier=INVALID_HANDLE_VALUE;
        HANDLE fin=CreateEventW(nullptr,TRUE,FALSE,nullptr);
        HANDLE termine=CreateEventW(nullptr,TRUE,FALSE,nullptr);
        U numero=0;
        ~Donnees(){
            if(fichier!=INVALID_HANDLE_VALUE)CloseHandle(fichier);
            if(fin)CloseHandle(fin);
            if(termine)CloseHandle(termine);
        }
        bool ligne(DWORD rang,const char* contenu){
            char ligne[largeur];
            const auto n=std::strlen(contenu);
            if(n>largeur-2)return false;
            std::memset(ligne,' ',largeur);
            std::memcpy(ligne,contenu,n);
            ligne[largeur-2]='\r';ligne[largeur-1]='\n';
            LARGE_INTEGER position{};
            position.QuadPart=rang*largeur;
            DWORD ecrit=0;
            return SetFilePointerEx(fichier,position,nullptr,FILE_BEGIN)&&
                   WriteFile(fichier,ligne,largeur,&ecrit,nullptr)&&ecrit==largeur;
        }
        bool noter(){
            constexpr const char* phases[]={"init","pompe","message","entrees","simulation","rendu",
                "resize","present","moteur","disque","attente","repos","boucle","dialogue","capture","sortie"};
            constexpr const char* etats[]={"menu","vol","pause","bilan","reduit","attente","erreur","service"};
            U p=phase.load(relache);
            const U m=modal.load(relache),d=travail.load(relache);
            if(m&&(p&255)==unsigned(Phase::message))p=m;
            const auto e=etat.load(relache);
            const U t=ms();
            const auto rang=DWORD(numero%places)+1;
            ++numero;
            char texte[largeur];
            // Le double numéro permet au lecteur d'ignorer un dernier enregistrement déchiré.
            const int n=std::snprintf(texte,sizeof(texte),"%llu,%llu,%s,%llu,%s,%s,%llu,%llu,%llu,%llu,%llu,%llu",
                numero,t,phases[p&255],t-(p>>8),etats[unsigned(e)],d?"travail":"libre",d?t-(d-1):0,
                pompes.load(relache),pas.load(relache),presentations.load(relache),pic.exchange(0,relache),numero);
            return n>0&&n<int(largeur)-2&&ligne(rang,texte);
        }
    };
    std::shared_ptr<Donnees> donnees;
    std::thread observateur;
#endif
public:
    bool ouvrir(const std::filesystem::path& dossier){
#ifdef RICOCHEY_TEMOIN_SANS_JOURNAL
        return false;
#else
        if(actif)return false;
        auto d=std::make_shared<Donnees>();
        if(!d->fin||!d->termine)return false;
        if(!dossier.empty())std::filesystem::create_directories(dossier);
        d->fichier=CreateFileW((dossier/L"Gel-C1.csv").c_str(),GENERIC_WRITE,FILE_SHARE_READ,
                               nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(d->fichier==INVALID_HANDLE_VALUE||!d->ligne(0,
            "seq,ms,phase,age_ms,etat,disque,age_disque_ms,pompes,pas,presentations,pic_present_ms,fin"))return false;
        observateur=std::thread([d]{
            while(d->noter()){
#ifdef RICOCHEY_VERIF_JOURNAL
                // Le banc seul force un tour entier sans attendre 51 secondes.
                if(d->numero<1100)continue;
#endif
                if(WaitForSingleObject(d->fin,50)!=WAIT_TIMEOUT){d->noter();break;}
            }
            CloseHandle(d->fichier);d->fichier=INVALID_HANDLE_VALUE;
            SetEvent(d->termine);
        });
        donnees=d;actif=d.get();
        return true;
#endif
    }
    ~Journal(){
#ifndef RICOCHEY_TEMOIN_SANS_JOURNAL
        if(!donnees)return;
        actif=nullptr;
        donnees->phase.store((donnees->ms()<<8)|unsigned(Phase::sortie),relache);
        SetEvent(donnees->fin);
        // Une écriture du diagnostic bloquée ne doit pas bloquer la fermeture.
        // Le rédacteur de la sauvegarde, lui, a déjà été rejoint par l'application.
        if(WaitForSingleObject(donnees->termine,250)==WAIT_OBJECT_0)observateur.join();
        else observateur.detach(); // le thread détient sa propre référence aux données
#endif
    }
};
#endif
}
