#pragma once
#include "../RepriseLootVol.hpp"
#include <condition_variable>
#include <functional>
#include <mutex>
#include <optional>
#include <thread>
#include <utility>
#include <vector>

namespace win {
class FileVoyageV3 {
public:
    using Point=voyage::loot::Point;
    using Sauver=std::function<bool(const Point&,const std::optional<Point>&)>;

    explicit FileVoyageV3(Sauver ecrire)
        :sauver(std::move(ecrire)),file(voyage::sections),travail([this]{executer();}){}
    ~FileVoyageV3(){
        {
            std::lock_guard garde(mutex);
            fin=true;
        }
        reveil.notify_one();
        travail.join();
    }

    // Le point initial est déjà sur disque. Un emplacement par passage
    // suffit, sans allocation en vol ni remplacement d'un sas en attente.
    bool proposer(const Point& point,std::optional<Point> attendu){
        {
            std::lock_guard garde(mutex);
            if(fin||echec||nombre==file.size())return false;
            file[(tete+nombre)%file.size()]={point,attendu};
            ++nombre;
        }
        reveil.notify_one();
        return true;
    }
#if defined(RICOCHEY_CANDIDAT_VOYAGE) || defined(RICOCHEY_VOYAGE_DIRECT)
    // Une panne peut précéder de plusieurs sas la demande de retour.
    // Garder aussi ces passages, sans relancer le disque à l'insu du joueur.
    bool proposerEnVol(const Point& p,const std::optional<Point>& attendu){
        if(proposer(p,attendu))return true;
        std::lock_guard garde(mutex);
        if(fin||!echec||!suspendus||suspendus>=file.size()||
           file[(tete+suspendus-1)%file.size()].point!=attendu)return false;
        file[(tete+suspendus)%file.size()]={p,attendu};
        ++suspendus;
        return true;
    }
    // Le client peut relancer, sur commande, toute la chaîne
    // interrompue. Les couples (point, prédécesseur) restent inchangés.
    bool retenter(){
        {
            std::lock_guard garde(mutex);
            if(fin||!echec||nombre||!suspendus)return false;
            nombre=std::exchange(suspendus,0);
            echec=false;
        }
        reveil.notify_one();
        return true;
    }
    bool occupee()const{
        std::lock_guard garde(mutex);
        return nombre!=0;
    }
#endif
    bool erreur()const{
        std::lock_guard garde(mutex);
        return echec;
    }
    // Après un échec, relire le dernier point durable avant de reproposer.
    bool vider(){
        std::unique_lock garde(mutex);
        vide.wait(garde,[this]{return nombre==0;});
#if defined(RICOCHEY_CANDIDAT_VOYAGE) || defined(RICOCHEY_VOYAGE_DIRECT)
        suspendus=0; // vider() acquitte définitivement l'erreur
#endif
        return !std::exchange(echec,false);
    }

private:
    struct Ecriture {Point point;std::optional<Point> attendu;};
    Sauver sauver;
    std::vector<Ecriture> file;
    std::size_t tete=0,nombre=0;
#if defined(RICOCHEY_CANDIDAT_VOYAGE) || defined(RICOCHEY_VOYAGE_DIRECT)
    std::size_t suspendus=0;
#endif
    mutable std::mutex mutex;
    std::condition_variable reveil,vide;
    bool fin=false,echec=false;
    std::thread travail;

    void executer(){
        std::unique_lock garde(mutex);
        for(;;){
            reveil.wait(garde,[this]{return fin||nombre!=0;});
            if(nombre==0)return;
            // La tête reste comptée jusqu'au retour du dépôt. Aucun verrou
            // de la file n'est détenu lors de l'écriture ou de la vidange disque.
            const auto demande=file[tete];
            garde.unlock();
            bool ok=false;
            try{ok=sauver(demande.point,demande.attendu);}
            catch(...){ok=false;}
            garde.lock();
            if(ok){
                tete=(tete+1)%file.size();
                --nombre;
            }else{
                // Tous les points suivants dépendent de cette écriture.
#if defined(RICOCHEY_CANDIDAT_VOYAGE) || defined(RICOCHEY_VOYAGE_DIRECT)
                suspendus=nombre;
#endif
                echec=true;
                nombre=0;
            }
            if(nombre==0)vide.notify_all();
        }
    }
};
}
