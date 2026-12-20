#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#undef UNICODE
#undef _UNICODE
#include <windows.h>
#include <windowsx.h>
#if defined(RICOCHEY_VOYAGE_VIRAGE) && !defined(RICOCHEY_VOYAGE_DIRECT)
#include <psapi.h>
#endif
#include <shellapi.h>
#include <shlobj.h>
#if defined(RICOCHEY_VIRAGES_LOCAL) || defined(RICOCHEY_VOYAGE_DIRECT)
// Charger les déclarations COM avant que Direct3D.hpp libère son::interface.
#include <dxgi1_2.h>
#endif
#include "Direct3D.hpp"
#include "HorlogePas.hpp"
#include "Accueil.hpp"
#include "Cockpit.hpp"
#include "VerreDialogues.hpp"
#include "Manette.hpp"
#include "Identite.h"
#include "Version.hpp"
#include "../Son.hpp"
#include "../Pulsation.hpp"
#ifdef RICOCHEY_CANDIDAT_VOYAGE
#include "../tests/EffacementCockpit.hpp"
#if defined(RICOCHEY_QA) && RICOCHEY_QA
#include "../tests/ParcoursVisions.hpp"
#include "../tests/BancRythme.hpp"
#include "../tests/BancDemo.hpp"
#include <map>
#endif
#endif
#if defined(RICOCHEY_QA) && RICOCHEY_QA
#include "../PartitionArcade.hpp"
#ifdef RICOCHEY_VOYAGE_VIRAGE
#include "../tests/ServiceCaisseVoyage.hpp"
#endif
#include "../tests/CoqueDecalage.hpp"
#include <bit>
#include <thread>
#endif
#include "../BossVoyage.hpp"
#include "../PoseSerre.hpp"
#include "RepriseLocale.hpp"
#include "DepotVoyageV3.hpp"
#ifdef RICOCHEY_VOYAGE_VIRAGE
#include "FileVoyageV3.hpp"
#ifndef RICOCHEY_VOYAGE_DIRECT
#include "../PiloteVoyage.hpp"
#endif
#endif
#include <random>
#include "RepriseLootQA.hpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <set>
#if defined(RICOCHEY_CANDIDAT_VOYAGE) || defined(RICOCHEY_VOYAGE_DIRECT)
#include "AdaptateurDXGI.hpp"
#elif defined(RICOCHEY_VIRAGES_LOCAL)
#define RICOCHEY_MENU_VIRAGES 1
#include "ViragesLocalWin.hpp"
#include <exception>
#endif

#ifdef RICOCHEY_KIT_ESSAI
#include "ProfilEssai.hpp"
#endif
namespace {
namespace gel=win::gel;
#ifdef RICOCHEY_KIT_ESSAI
constexpr wchar_t NomFenetre[]=L"RicocheyTestAttentes";
constexpr wchar_t TitrePont[]=L"Ricochey QA · Profil de test · 0.1.11 (56)";
#elif defined(RICOCHEY_CANDIDAT_VOYAGE)
constexpr wchar_t NomFenetre[]=L"RicocheyVoyageC1";
constexpr wchar_t TitrePont[]=L"Ricochey 0.1.11 (56) · Voyage C1 · Profil temporaire";
constexpr auto DelaiControle=std::chrono::milliseconds(1200);
#else
constexpr wchar_t NomFenetre[]=L"RicocheyFerro";
#ifdef RICOCHEY_VOYAGE_DIRECT
constexpr wchar_t TitrePont[]=L"Ricochey FERRO · 0.1.11 (56)";
#else
constexpr wchar_t TitrePont[]=L"Ricochey FERRO · Pont de départ";
#endif
#endif
constexpr int Voyage=102,Infini=103,Pause=104,Confort=105,Muet=106,Rejouer=107,Nouveau=108,Demo=109,Titre=110,Croisiere=111,LangueFR=201,LangueEN=202,LangueES=203;
std::wstring large(std::string_view texte){
    if(texte.empty())return {};
    const auto taille=static_cast<int>(texte.size());
    const auto compte=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,texte.data(),taille,nullptr,0);
    if(compte<=0)return L"Secteur";
    std::wstring l(compte,0);
    MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,texte.data(),taille,l.data(),compte);
    return l;
}
const std::filesystem::path executable(){
    std::wstring chemin(32768,0);
    const auto n=GetModuleFileNameW(nullptr,chemin.data(),static_cast<DWORD>(chemin.size()));
    if(!n||n>=chemin.size())throw std::runtime_error("Chemin de lancement indisponible");
    chemin.resize(n);
    return chemin;
}
const std::filesystem::path ressources(){
    return executable().parent_path()/L"Ressources";
}
bool lancerVoyage(Partie& jeu,const std::optional<voyage::Reprise>& reprise,bool neuf,double w=0.,double h=0.){
    Partie prochaine{ERicocheyBareme::Ferro};
    prochaine.fenetre(w,h);
    const bool ok=!neuf&&reprise&&!reprise->terminee()?prochaine.reprendreVoyage(*reprise):prochaine.demarrerVoyage();
    if(ok)jeu=std::move(prochaine);
    return ok;
}
struct Application {
#ifdef RICOCHEY_MENU_VIRAGES
    std::unique_ptr<virageslocal::Vue> virages;
    bool recetteMenu=false;
    std::shared_ptr<renduvirages::GPU> pretVirages;
    virageslocal::Sortie sortieVirages=virageslocal::Sortie::CaptureWARP;
    std::exception_ptr erreurVirages;
    void verifierVirages()const{if(erreurVirages)std::rethrow_exception(erreurVirages);}
    void preparerVirages(virageslocal::Sortie mode){
        sortieVirages=mode;
        virageslocal::preparer();
        if(virageslocal::cache())pretVirages=std::make_shared<renduvirages::GPU>(mode);
    }
    void ouvrirVirages(){
        if(actif||virages||erreurVirages)return;
        relacher();
        const auto debut=virageslocal::Horloge::now();
        // Une erreur de création DXGI ne doit pas traverser la procédure Win32.
        try{virages=std::make_unique<virageslocal::Vue>(recetteMenu,pretVirages,sortieVirages,fenetre,w,h);}
        catch(...){erreurVirages=std::current_exception();return;}
        if(virageslocal::mesures())std::printf("PROFIL ouverture %.6f\n",virageslocal::ms(debut));
        actif=true;
        SetWindowTextW(fenetre,surMateriel(sortieVirages)?
            L"Ricochey · Virages · D3D11 HARDWARE · T pour le pont":L"Ricochey · Virages · WARP logiciel · T pour le pont");
        InvalidateRect(fenetre,nullptr,FALSE);
    }
    void quitterVirages(){
        virages.reset();revenirTitre();
    }
#endif
    Partie jeu;
    scene::Scene cadre;
    Partie::VueSasMobile suiviSasMobile;
    FVector2D gabaritSasMobile{};
    win::Cockpit cockpit;
    fx::Effets effets;
    FRicocheyInputFrame entree{};
    win::ReprisesVoyageLocales sauvegardes;
    win::DepotVoyageV3 depotV3;
    const bool routeProduit;
    using R=routevoyage::Action;
    using E=routevoyage::EtatV3;
    win::DepotVoyageV3::Lecture lectureV3;
    bool echecV3=false;
#if defined(RICOCHEY_CANDIDAT_VOYAGE) || defined(RICOCHEY_VOYAGE_DIRECT)
    // Une seule intention de navigation. Une fermeture remplace cette
    // intention sans interrompre le rédacteur ni détruire la fenêtre.
    static constexpr int FermerApresDepot=-1;
    int suiteV3=0;
    win::AvisSauvegarde avisV3=win::AvisSauvegarde::Aucun;
#ifdef RICOCHEY_CANDIDAT_VOYAGE
    uint64 graineRecette=0;
    bool controleReprise=false; // fixé avant la création du rédacteur
#endif
#endif
    explicit Application(std::filesystem::path destination,bool produit=false)
      :sauvegardes(destination),depotV3(destination.parent_path()),routeProduit(produit),
       lectureV3(produit?depotV3.lire():win::DepotVoyageV3::Lecture{E::Absent,{}}){}
    auto routes()const{return routevoyage::orienter(point&&!point->terminee(),lectureV3.etat);}
    bool deuxRoutes()const{return routeProduit?routes().secondaire!=R::Aucune:bool(point&&!point->terminee());}
    bool reprendrePrincipal()const{return routeProduit?(routes().principale==R::ReprendreCapsules||routes().principale==R::ReprendreAncien):bool(point&&!point->terminee());}
    int sasPrincipal()const{
        if(routeProduit&&routes().principale==R::ReprendreCapsules)return lectureV3.point->reprise.section+1;
        return point?point->section+1:0;
    }
    const wchar_t* nomRoute(R r)const{
        switch(r){
        case R::ReprendreAncien:return win::traduire(langueAide,L"Ancien Voyage",L"Old Journey",L"Viaje anterior");
        case R::CreerCapsules:return win::traduire(langueAide,L"Nouveau Voyage",L"New Journey",L"Nuevo Viaje");
        case R::ReprendreCapsules:return win::traduire(langueAide,L"Reprendre Voyage",L"Resume Journey",L"Continuar viaje");
        case R::RecommencerCapsules:return win::traduire(langueAide,L"Recommencer",L"Restart Journey",L"Reiniciar viaje");
        default:return win::traduire(langueAide,L"Indisponible",L"Unavailable",L"No disponible");
        }
    }
    std::optional<voyage::Reprise> point=sauvegardes.initial().point;
    bool croisiere=false;
    bool profilVitesse=false;
#ifdef RICOCHEY_KIT_ESSAI
    // Comme le son et le confort, la croisière ne dure que cette session.
    bool sauverCroisiere(bool)const{return true;}
#else
    static constexpr wchar_t cleVitesse[]=L"Software\\Estrasse\\Ricochey FERRO";
    std::wstring profilCle=cleVitesse;
    void lireCroisiere(){
        profilVitesse=true;
        DWORD choix=0,taille=sizeof(choix);
        croisiere=RegGetValueW(HKEY_CURRENT_USER,profilCle.c_str(),L"CroisiereRapide",
            RRF_RT_REG_DWORD,nullptr,&choix,&taille)==ERROR_SUCCESS&&choix==1;
    }
    bool sauverCroisiere(bool choix){
        if(!profilVitesse)return true;
        HKEY h=nullptr;
        if(RegCreateKeyExW(HKEY_CURRENT_USER,profilCle.c_str(),0,nullptr,0,KEY_SET_VALUE,nullptr,&h,nullptr)!=ERROR_SUCCESS)return false;
        const DWORD v=choix?1:0;
        const auto resultat=RegSetValueExW(h,L"CroisiereRapide",0,REG_DWORD,reinterpret_cast<const BYTE*>(&v),sizeof(v));
        RegCloseKey(h);
        return resultat==ERROR_SUCCESS;
    }
#endif
    bool pause=false,confort=false,muet=false,actif=false,presentation=false;
#if defined(RICOCHEY_DEMO_REALISATION_WIN) && RICOCHEY_DEMO_REALISATION_WIN
    realisationdemo::Realisateur realisateurDemo;
#endif
    bool tailleCapture=false;
    int selection=Voyage;
    win::LangueAide langueAide=win::LangueAide::Francais;
    win::CibleAccueil focusTitre=win::CibleAccueil::Aucune;
    win::ImagePont pont;
    std::wstring versionPont;
    win::EvenementsPad clavierPad;
    win::XInput* sourceDialogues=nullptr;
    FVector2D axePad{},lissePad{};
    bool viseePad=false,avancePad=false,turboPad=false,servicePad=false;
    bool clic=false,droite=false,avance=false,avanceBis=false,boost=false,lancer=false,lancerClic=false;
    musique::Pulsation pulsationVoyage;
    float bassesVoyage=0.f;
    float tempo=0.f, dernierTemps=0.f, derniereMesure=0.f;
    int x=550,y=345;
    UINT w=1100,h=690;
    HWND fenetre=nullptr;
    std::unique_ptr<win::Moteur> rendu;
    win::Accueil accueil()const{return {int(w),int(h),reprendrePrincipal(),selection==Infini,sauvegardes.avertissement()||echecV3||lectureV3.etat==E::Invalide,focusTitre,int(langueAide),versionPont,routeProduit?std::optional<R>(routes().principale):std::nullopt,deuxRoutes(),routeProduit?nomRoute(routes().secondaire):nullptr,confort};}
    void repeindre(){if(fenetre&&!actif)InvalidateRect(fenetre,nullptr,FALSE);}
    win::verre::Boites boites(){return {langueAide,confort,pont.image(),{sourceDialogues,&clavierPad}};}
    void peindreAccueil(HDC dc)const{
        accueil().dessiner(dc,sasPrincipal(),pont.image());
#ifdef RICOCHEY_MENU_VIRAGES
        SetBkColor(dc,RGB(12,68,90));SetTextColor(dc,RGB(255,255,255));
#ifdef RICOCHEY_VOYAGE_VIRAGE
        const auto badge=L" VOYAGE LOCAL  ·  PROFIL DE TEST ";
#else
        const auto badge=L" V / Y   VIRAGES  ·  LOCAL ";
#endif
        TextOutW(dc,12,8,badge,lstrlenW(badge));
#endif
    }
    void relacher(){
        clic=droite=avance=avanceBis=boost=lancer=lancerClic=false;
        viseePad=avancePad=turboPad=servicePad=false;axePad=lissePad={};
        clavierPad.proteger();
    }
    void orienterPad(int direction){
        using C=win::CibleAccueil;
        const C ordre[]={C::Voyage,C::Infini,C::Nouveau,C::Demo,C::Aide,C::Options};
        int i=selection==Voyage?0:1;
        for(int j=0;j<6;++j)if(ordre[j]==focusTitre){i=j;break;}
        do{i=(i+6+direction)%6;}while(i==2&&!deuxRoutes());
        focusTitre=ordre[i];
        if(focusTitre==C::Voyage||focusTitre==C::Nouveau)selection=Voyage;
        if(focusTitre==C::Infini)selection=Infini;
        repeindre();
    }
    void routerPad(const XINPUT_GAMEPAD& p,DWORD source,bool active){
        auto g=clavierPad.actualiser(p,source,active);
#if defined(RICOCHEY_CANDIDAT_VOYAGE) || defined(RICOCHEY_VOYAGE_DIRECT)
        if(suiteV3){
            if(g.nouveauA)action(Rejouer);
            clavierPad.proteger();
            return;
        }
#endif
#ifdef RICOCHEY_MENU_VIRAGES
        if(virages){
            if(!g.disponible){virages->vol.relacher();return;}
            if(g.nouveauY){quitterVirages();return;}
            if(g.nouveauMenu){action(Pause);clavierPad.proteger();return;}
            if(virages->pause)return;
            if(virages->vol.perdu()&&g.nouveauA){action(Rejouer);clavierPad.proteger();return;}
            virages->vol.pad(g.axe.X,g.axe.Y,g.avance,g.turbo);
            return;
        }
        if(g.disponible&&!actif&&g.nouveauY){ouvrirVirages();return;}
#endif
        if(!g.disponible){
            viseePad=avancePad=turboPad=servicePad=false;axePad=lissePad={};return;
        }
        if(presentation){
            if(g.nouveauA||g.nouveauB||g.nouveauMenu||g.nouveauY||g.nouvelleAction||g.direction||g.nouvelleVisee)quitterDemo();
            return;
        }
        if(!actif){
            if(g.nouveauB){focusTitre=win::CibleAccueil::Aucune;repeindre();return;}
            if(g.direction)orienterPad(g.direction);
            if(g.nouveauA)confirmerTitre();
            return;
        }
#ifdef RICOCHEY_VOYAGE_VIRAGE
        if(jeu.perdu()||jeu.victoire()){
            if(g.nouveauA)action(Rejouer);
            else if(g.nouveauY)action(Titre);
            return;
        }
#endif
        if(pause){
            if(g.nouveauY)action(Titre);
            else if(g.nouveauA||g.nouveauB||g.nouveauMenu)action(Pause);
            return;
        }
        if(g.nouveauMenu){action(Pause);return;}
        if(jeu.victoire()||jeu.perdu()){
            if(g.nouveauA)action(Rejouer);
            return;
        }
        axePad=g.axe;
        if(g.visee)viseePad=true;
        avancePad=g.avance;turboPad=g.turbo;servicePad|=g.service;
    }
    void afficherPoint(){
        auto nom=point&&!point->terminee()?L"Reprendre Voyage · sas "+std::to_wstring(point->section+1)+L"/160":L"Commencer Voyage";
        if(routeProduit)nom=nomRoute(routes().principale);
        nom+=L"\t1";
        if(const auto jp=GetSubMenu(GetMenu(fenetre),0)){
            ModifyMenuW(jp,Voyage,MF_BYCOMMAND|MF_STRING,Voyage,nom.c_str());
            if(routeProduit){
                std::wstring autre=nomRoute(routes().secondaire);autre+=L"\tN";
                ModifyMenuW(jp,Nouveau,MF_BYCOMMAND|MF_STRING|(deuxRoutes()?MF_ENABLED:MF_GRAYED),Nouveau,autre.c_str());
                EnableMenuItem(jp,Voyage,MF_BYCOMMAND|(routes().principale==R::Aucune?MF_GRAYED:MF_ENABLED));
            }
            DrawMenuBar(fenetre);
        }
    }
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    // Seules les recettes internes initialisent ce dossier synthétique.
    std::filesystem::path profilCapsulesQA;
    bool dernierEnregistrementCapsulesQA=false;
#endif
#ifdef RICOCHEY_VOYAGE_VIRAGE
    using PointV3=voyage::loot::Point;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    // Le seul producteur de ces mesures est le rédacteur. Le jeu ne
    // consulte la liste qu'après le dernier vider().
    struct MesureV3 {PointV3 point; double depot,attente;};
    std::vector<MesureV3> mesuresV3;
    unsigned retardV3=0;
    bool directV3=false;
    double blocageV3=0.;
#endif
    // Détruite avant le dépôt et les mesures. Les fichiers V1 et V2
    // utilisent toujours leur propre chemin. Création et archivage d'un
    // nouveau Voyage restent synchrones, en dehors du vol.
    std::unique_ptr<win::FileVoyageV3> fileV3;
    bool ecrireV3(const PointV3& p,const std::optional<PointV3>& precedent){
#if defined(RICOCHEY_QA) && RICOCHEY_QA
        using H=std::chrono::steady_clock;
        const auto debut=H::now();
        if(retardV3)std::this_thread::sleep_for(std::chrono::milliseconds(retardV3));
        const auto disque=H::now();
        const bool ok=depotV3.sauver(p,precedent);
        const auto fin=H::now();
        mesuresV3.push_back({p,std::chrono::duration<double,std::milli>(fin-disque).count(),
                               std::chrono::duration<double,std::milli>(disque-debut).count()});
        return ok;
#else
        return depotV3.sauver(p,precedent);
#endif
    }
    void preparerFileV3(){
        if(fileV3||!jeu.pointVoyageLoot())return;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
        if(directV3)return;
#endif
        try{
            fileV3=std::make_unique<win::FileVoyageV3>(
                [this](const auto& p,const auto& precedent){
#if defined(RICOCHEY_CANDIDAT_VOYAGE) || defined(RICOCHEY_VOYAGE_DIRECT)
                    gel::Redacteur travail;
#endif
#ifdef RICOCHEY_CANDIDAT_VOYAGE
                    // Jamais de délai sur le thread du jeu, même si la création
                    // du rédacteur échoue et que le dépôt repasse en direct.
                    if(controleReprise)std::this_thread::sleep_for(DelaiControle);
#endif
                    return ecrireV3(p,precedent);
                });
        }catch(const std::system_error&){ /* Indisponible, le dépôt reste synchrone. */ }
    }
    bool attendreV3(){
        gel::Zone attente(gel::Phase::disque);
        if(fileV3&&!fileV3->vider())echecV3=true;
        if(echecV3)lectureV3=depotV3.lire();
        return !echecV3;
    }
#endif
#if defined(RICOCHEY_CANDIDAT_VOYAGE) || defined(RICOCHEY_VOYAGE_DIRECT)
    void situation()const{
        if(!gel::actif)return;
        using S=gel::Etat;
        gel::actif->etat.store(avisV3==win::AvisSauvegarde::Echec?S::erreur:
            suiteV3?S::attente:!w||!h?S::reduit:!actif?S::menu:pause?S::pause:
            jeu.victoire()||jeu.perdu()?S::bilan:jeu.etat().bServiceDiffere?S::service:S::vol,gel::relache);
    }
    bool differerV3(int ordre){
        if(suiteV3){
            if(avisV3==win::AvisSauvegarde::Echec){
                // Après l'erreur affichée, fermer explicitement conserve
                // l'ancien fichier. La touche R réessaie la même opération.
                if(ordre==FermerApresDepot)return false;
                if(ordre==Rejouer&&fileV3->retenter()){
                    avisV3=win::AvisSauvegarde::EnCours;
                    afficherTitreVol();
                }
            }else if(ordre==FermerApresDepot)suiteV3=FermerApresDepot;
            return true;
        }
        if((ordre!=Rejouer&&ordre!=Titre&&ordre!=Infini&&ordre!=FermerApresDepot)||
           !fileV3||(!fileV3->occupee()&&!fileV3->erreur()))return false;
        suiteV3=ordre;
        avisV3=win::AvisSauvegarde::EnCours;
        relacher();
        if(GetCapture()==fenetre)ReleaseCapture();
        son::filtreBonus(0.f);
        son::ambiance(false,false,0);
        son::voyage(false,0,0,false,false);
        afficherTitreVol();
        return true;
    }
    // Appelé par la boucle principale, y compris fenêtre réduite.
    // Le jeu suspend ses pas pendant toute l'attente. Aucun producteur
    // ne peut donc remplir la file entre ce contrôle et la navigation.
    void avancerAttenteV3(){
        situation();
        gel::Zone attente(gel::Phase::attente);
        if(!suiteV3||avisV3==win::AvisSauvegarde::Echec||fileV3->occupee())return;
        if(fileV3->erreur()){
            echecV3=true;
            avisV3=win::AvisSauvegarde::Echec;
            afficherTitreVol();
            return;
        }
        // Un nouveau vol doit adopter le format client réel. WM_SIZE
        // minimisé annonce (0,0). T et la fermeture restent possibles.
        if((suiteV3==Rejouer||suiteV3==Infini)&&(!w||!h))return;
        const int ordre=std::exchange(suiteV3,0);
        avisV3=win::AvisSauvegarde::Aucun;
        echecV3=false;
        if(ordre==FermerApresDepot){DestroyWindow(fenetre);return;}
        action(ordre);
        if(actif)afficherTitreVol();
    }
#endif
    void afficherTitreVol(){
        const auto& e=jeu.etat();
#if defined(RICOCHEY_CANDIDAT_VOYAGE) || defined(RICOCHEY_VOYAGE_DIRECT)
        if(suiteV3){
            const auto attente=std::wstring(win::texteSauvegarde(avisV3,langueAide))+L" · "+TitrePont;
            SetWindowTextW(fenetre,attente.c_str());
            return;
        }
        auto nom=std::wstring(TitrePont)+
#ifdef RICOCHEY_CANDIDAT_VOYAGE
          (controleReprise&&fileV3&&fileV3->occupee()?L" · ECRITURE EN COURS · ":L" · ")+
#else
          L" · "+
#endif
#else
        auto nom=std::wstring(L"Ricochey FERRO · ")+
#endif
          (pause?L"PAUSE · ":jeu.victoire()?L"VICTOIRE · ":jeu.perdu()?L"FIN · ":L"")+
          (presentation?L"Démonstration":jeu.arcade()?L"Voyage":e.Mode==ERicocheyRunMode::Infinite?L"Infini":L"Épisode 1")+L" · "+
          large(jeu.stage().Name)+L" · "+
          (jeu.arcade()?L"Chapitre "+std::to_wstring(jeu.chapitreVoyage(e.Stage)+1)+L"/7 · Section ":L"Section ")+
          std::to_wstring(e.Stage+1)+(jeu.arcade()?L"/160":L"")+
          std::wstring(jeu.bareme()==ERicocheyBareme::Ferro?L" · Score FERRO 2 ":L" · Score classique ")+
          std::to_wstring(e.Score)+L" · Vies "+std::to_wstring(e.Lives)+
          (!rendu?L"":rendu->warp()?L" · WARP":L" · Direct3D");
        if(bossvoyage::estBoss(jeu.stage()))
            nom+=L" · Sceaux "+std::to_wstring(jeu.noyauxDetruits())+L"/"+
                 std::to_wstring(bossvoyage::requis(jeu.stage()));
        if(e.bBallStuck&&actif)nom+=L" · Lance la bille pour avancer";
        else if(jeu.chocCoque()>.08f)nom+=L" · Impact coque : turbo coupé";
#ifdef RICOCHEY_VOYAGE_VIRAGE
        if(fileV3&&fileV3->erreur())echecV3=true;
#endif
        if(sauvegardes.avertissement()||echecV3)nom+=L" · Point de Voyage non sauvegardé";
        SetWindowTextW(fenetre,nom.c_str());
    }
    void enregistrer(){
        gel::Zone depot(gel::Phase::disque);
        if(!actif||presentation||!jeu.voyageLong())return;
        if(routeProduit&&jeu.pointVoyageLoot()){
            const auto& p=*jeu.pointVoyageLoot();
            if(p==lectureV3.point)return;
#ifdef RICOCHEY_VOYAGE_VIRAGE
            // lectureV3 suit la dernière demande en vol. Le dépôt compare
            // toujours son prédécesseur avec le fichier réellement présent.
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            const auto debut=std::chrono::steady_clock::now();
#endif
#if defined(RICOCHEY_CANDIDAT_VOYAGE) || defined(RICOCHEY_VOYAGE_DIRECT)
            if(echecV3&&!fileV3)return;
            const bool retenu=fileV3?fileV3->proposerEnVol(p,lectureV3.point):ecrireV3(p,lectureV3.point);
            echecV3=!retenu||(fileV3&&fileV3->erreur());
#else
            if(echecV3)return;
            const bool retenu=fileV3?fileV3->proposer(p,lectureV3.point):ecrireV3(p,lectureV3.point);
            echecV3=!retenu;
#endif
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            blocageV3=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-debut).count();
#endif
#else
            const bool retenu=depotV3.sauver(p,lectureV3.point);
            echecV3=!retenu;
#endif
            if(retenu)lectureV3={p.reprise.terminee()?E::Termine:E::Actif,p};
            afficherPoint();
#ifdef RICOCHEY_CANDIDAT_VOYAGE
            if(controleReprise)afficherTitreVol();
#endif
            return;
        }
#if defined(RICOCHEY_QA) && RICOCHEY_QA
        if(jeu.pointVoyageLootQA()){
            const auto& p=*jeu.pointVoyageLootQA();
            dernierEnregistrementCapsulesQA=p.reprise.section>0&&win::sauverLootQA(profilCapsulesQA,p);
            return; // aucune écriture transversale V1/V2
        }
#endif
        const auto candidate=jeu.sauvegardeVoyage();
        if(sauvegardes.proposer(candidate)){point=candidate;afficherPoint();}
    }
    void commencer(int quoi,bool neuf=false){
        suiviSasMobile={};
        const bool reprendre=quoi==Voyage&&!neuf&&point&&!point->terminee();
        if(quoi==Infini){jeu=Partie{ERicocheyBareme::Ferro};jeu.fenetre(w,h);}
        const bool ok=quoi==Voyage?lancerVoyage(jeu,point,neuf,w,h):
#ifdef RICOCHEY_CANDIDAT_VOYAGE
            (graineRecette&&tailleCapture&&!IsWindowVisible(fenetre))?jeu.demarrerInfiniQA(graineRecette):
#endif
            jeu.demarrer(ERicocheyRunMode::Infinite);
        if(!ok)return;
        jeu.croisiereRapide(croisiere);
        effets={};pause=false;actif=true;relacher();selection=quoi;focusTitre=win::CibleAccueil::Aucune;
        if(quoi==Voyage&&!reprendre)enregistrer();
        son::filtreBonus(0.f);
        son::lancer();
    }
    void activerVoyage(){
#ifdef RICOCHEY_VOYAGE_VIRAGE
        preparerFileV3();
#endif
        suiviSasMobile={};
        jeu.croisiereRapide(croisiere);
        effets={};pause=false;actif=true;relacher();selection=Voyage;
        focusTitre=win::CibleAccueil::Aucune;afficherPoint();
#ifdef RICOCHEY_CANDIDAT_VOYAGE
        if(controleReprise)afficherTitreVol();
#endif
        son::filtreBonus(0.f);son::lancer();
    }
    win::DepotVoyageV3::Lecture relireV3()const{
        gel::Zone lecture(gel::Phase::disque);
        return depotV3.lire();
    }
    bool choisirVoyage(R choix,bool confirme=false,
                       std::optional<voyage::loot::Point> confirmePoint={},uint64 graine=0){
#ifdef RICOCHEY_VOYAGE_VIRAGE
        attendreV3();
#endif
        lectureV3=relireV3();
        if(!routevoyage::autorise(routes(),choix))return false;
        if(choix==R::ReprendreAncien){
            if(!point||!lancerVoyage(jeu,point,false,w,h))return false;
        }else if(choix==R::ReprendreCapsules){
            Partie reprise;reprise.fenetre(w,h);
            if(!lectureV3.point||!reprise.reprendreVoyageLoot(*lectureV3.point))return false;
            jeu=std::move(reprise);
        }else{
            if(choix==R::RecommencerCapsules&&(!confirme||!confirmePoint||lectureV3.point!=confirmePoint))return false;
#ifdef RICOCHEY_CANDIDAT_VOYAGE
            if(!graine&&tailleCapture&&!IsWindowVisible(fenetre))graine=graineRecette;
#endif
            if(!graine){
                std::random_device hasard;
                graine=(uint64(hasard())<<32)|hasard();
                if(!graine)graine=1;
            }
            Partie neuf;neuf.fenetre(w,h);
            if(!neuf.demarrerVoyageLoot(true,false,graine))return false;
            const auto& p=*neuf.pointVoyageLoot();
            gel::Zone pointInitial(gel::Phase::disque);
            bool ok=choix==R::CreerCapsules?depotV3.sauver(p,{}):depotV3.renouveler(*confirmePoint,p,true);
            if(!ok){echecV3=true;return false;}
            lectureV3={E::Actif,p};jeu=std::move(neuf);
        }
        echecV3=false;activerVoyage();return true;
    }
    void actionVoyageProduit(R choix){
        if(choix==R::Aucune)return;
#ifdef RICOCHEY_VOYAGE_VIRAGE
        attendreV3();
#endif
        const auto lecture=relireV3();
        const auto route=routevoyage::orienter(point&&!point->terminee(),lecture.etat);
        if(!routevoyage::autorise(route,choix)){
            lectureV3=lecture;afficherPoint();repeindre();return;
        }
        const bool recommence=choix==R::RecommencerCapsules;
        if(recommence&&boites().message(fenetre,win::traduire(langueAide,
            L"Archiver le Voyage terminé et repartir du premier sas ?",
            L"Archive the completed Journey and start from the first airlock?",
            L"¿Archivar el viaje terminado y empezar desde la primera esclusa?"),
            nomRoute(choix),MB_ICONQUESTION|MB_YESNO|MB_DEFBUTTON2)!=IDYES)return;
        if(!choisirVoyage(choix,recommence,lecture.point)){
            afficherPoint();repeindre();
        }
    }
    void commencerDemo(){
        if(actif)return;
        // Comme Infini : dimensions physiques et réglage de croisière réel.
        jeu=Partie{ERicocheyBareme::Ferro};
        jeu.fenetre(w,h);
        if(!jeu.demarrerPresentation(1,croisiere))return;
#if defined(RICOCHEY_DEMO_REALISATION_WIN) && RICOCHEY_DEMO_REALISATION_WIN
        realisateurDemo.nouveau();
#endif
        effets={};pause=false;actif=presentation=true;relacher();
        focusTitre=win::CibleAccueil::Aucune;son::lancer();
    }
    void revenirTitre(){
        if(!actif)return;
        presentation=actif=pause=false;
        if(GetCapture()==fenetre)ReleaseCapture();
#ifdef RICOCHEY_VOYAGE_VIRAGE
        attendreV3();
#endif
        if(routeProduit){lectureV3=relireV3();afficherPoint();}
        focusTitre=win::CibleAccueil::Aucune;relacher();effets={};
        son::filtreBonus(0.f);
        son::ambiance(false,false,0);
        son::voyage(false,0,0,false,false);
        {gel::Zone moteur(gel::Phase::moteur);rendu.reset();} // La surface de titre GDI reprend la même fenêtre seulement après DXGI.
        cockpit.invalider();

        SetWindowTextW(fenetre,TitrePont);
        repeindre();
    }
    void quitterDemo(){if(presentation)revenirTitre();}
    void tabulerTitre(int sens){
        using C=win::CibleAccueil;
        const C boucle[]={selection==Voyage?C::Voyage:C::Infini,C::Nouveau,C::Aide,C::Options,C::Demo};
        int i=0;
        if(focusTitre!=C::Aucune){
            for(int j=0;j<5;++j)if(boucle[j]==focusTitre){i=j;break;}
        }
        do{i=(i+5+sens)%5;}while(i==1&&!deuxRoutes());
        focusTitre=boucle[i];repeindre();
    }
    void agirAccueil(win::CibleAccueil cible,int mx,int my){
        switch(cible){
            case win::CibleAccueil::Voyage:action(Voyage);break;
            case win::CibleAccueil::Infini:action(Infini);break;
            case win::CibleAccueil::Nouveau:action(Nouveau);break;
            case win::CibleAccueil::Demo:action(Demo);break;
            case win::CibleAccueil::Aide:boites().aide().ouvrir(fenetre);break;
            case win::CibleAccueil::Options:{
                const int choix=boites().options(muet,croisiere).ouvrir(fenetre);
                const int ligne=choix-win::verre::Panneau::Reglage;
                constexpr int commandes[]={Confort,Muet,Croisiere,LangueFR,LangueEN,LangueES};
                if(ligne>=0&&ligne<int(std::size(commandes))){action(commandes[ligne]);repeindre();}
                break;
            }
            default:break;
        }
    }
    void confirmerTitre(){
        using C=win::CibleAccueil;
        const auto choix=focusTitre==C::Aucune?(selection==Voyage?C::Voyage:C::Infini):focusTitre;
        const auto l=accueil();const auto opts=l.options();
        agirAccueil(choix,int((opts.x+opts.w*.5f)*l.sx()),int((opts.y+opts.h)*l.sy()));
    }
    void action(int n){
#if defined(RICOCHEY_CANDIDAT_VOYAGE) || defined(RICOCHEY_VOYAGE_DIRECT)
        if(differerV3(n))return;
#endif
#ifdef RICOCHEY_MENU_VIRAGES
        if(n==117){ouvrirVirages();return;}
        if(virages&&n!=Muet&&n!=Confort){
            if(n==Titre)quitterVirages();
            else if(n==Pause||n==Rejouer)virages->touche(n==Pause?VK_ESCAPE:'R',true,true);
            return;
        }
#endif
        if(n>=LangueFR&&n<=LangueES){
            langueAide=win::LangueAide(n-LangueFR);
            const auto options=GetSubMenu(GetMenu(fenetre),1);
            if(const auto langue=GetSubMenu(options,3))CheckMenuRadioItem(langue,LangueFR,LangueES,n,MF_BYCOMMAND);
            repeindre();return;
        }
        if(n==Croisiere){
            const bool prochain=!croisiere;
            if(!sauverCroisiere(prochain)){
                boites().message(fenetre,win::traduire(langueAide,
                    L"Le choix de croisière n’a pas pu être enregistré.",L"The cruise setting could not be saved.",
                    L"No se pudo guardar la opción de crucero."),L"Ricochey FERRO",MB_OK|MB_ICONWARNING);
                return;
            }
            croisiere=prochain;
            // La prochaine partie lit le choix ; aucun changement en plein vol.
            CheckMenuItem(GetMenu(fenetre),Croisiere,MF_BYCOMMAND|(croisiere?MF_CHECKED:MF_UNCHECKED));
            return;
        }
        if(presentation){quitterDemo();return;}
        if(n==Titre){revenirTitre();return;}
        if(n==Demo){commencerDemo();return;}
        if(routeProduit&&(n==Voyage||n==Nouveau)){
            if(!actif)actionVoyageProduit(n==Voyage?routes().principale:routes().secondaire);
            return;
        }
        if(n==Voyage||n==Infini)commencer(n);
        if(n==Nouveau){
            if(point&&!point->terminee()&&boites().message(fenetre,
                point->bareme==1?win::traduire(langueAide,
                    L"Le Voyage classique sera conservé. Commencer un nouveau Voyage FERRO 2 ?",
                    L"The classic Journey will be kept. Start a new FERRO 2 Journey?",
                    L"Se conservará el Viaje clásico. ¿Empezar un nuevo Viaje FERRO 2?"):
                win::traduire(langueAide,
                    L"Le point de reprise FERRO 2 sera remplacé. Recommencer à partir du premier sas ?",
                    L"This will replace your FERRO 2 checkpoint. Start from the first airlock?",
                    L"Se sustituirá tu punto de control FERRO 2. ¿Empezar desde la primera esclusa?"),
                win::traduire(langueAide,L"Nouveau Voyage",L"New Journey",L"Nuevo Viaje"),MB_ICONQUESTION|MB_YESNO|MB_DEFBUTTON2)!=IDYES)return;
            commencer(Voyage,true);
        }
        if(n==Rejouer&&actif){
            if(jeu.voyageLong()&&routeProduit){
                actionVoyageProduit(jeu.pointVoyageLoot()?(jeu.victoire()?R::RecommencerCapsules:R::ReprendreCapsules):R::ReprendreAncien);
            }else if(jeu.voyageLong())commencer(Voyage);
            else if(jeu.etat().Mode==ERicocheyRunMode::Infinite){
                commencer(Infini); // Nouveau vol : seul endroit où le format redevient physique.
            }else {jeu.rejouer();effets={};pause=false;relacher();}
        }
#ifdef RICOCHEY_VOYAGE_VIRAGE
        if(n==Pause&&actif&&(jeu.perdu()||jeu.victoire()))return;
#endif
        if(n==Pause&&actif){pause=!pause;relacher();if(pause)son::filtreBonus(0.f);}
        if(n==Confort){confort=!confort;if(confort)son::filtreBonus(0.f);CheckMenuItem(GetMenu(fenetre),Confort,MF_BYCOMMAND|(confort?MF_CHECKED:MF_UNCHECKED));repeindre();}
        if(n==Muet){muet=!muet;son::volumes(muet?0.f:.7f,muet?0.f:.55f);CheckMenuItem(GetMenu(fenetre),Muet,MF_BYCOMMAND|(muet?MF_CHECKED:MF_UNCHECKED));}
    }
    void musiqueJeu(){
        if(pause)return;
        const bool enVol=actif&&!jeu.perdu()&&!jeu.victoire();
        const int atelier=enVol?jeu.stage().Theme.AtelierMusical:-1;
        if(atelier>=0)son::infini(atelier);
        else son::voyage(jeu.arcade()&&(enVol||jeu.victoire()),jeu.ciblesArcade(),
            jeu.chapitreVoyage(jeu.etat().Stage),jeu.victoire(),jeu.boost()>.38f,
            jeu.etat().PierceTime>0,jeu.polariteVoyage());
    }
    bool pas(){
#if defined(RICOCHEY_CANDIDAT_VOYAGE) || defined(RICOCHEY_VOYAGE_DIRECT)
        if(suiteV3)return false;
#endif
#ifdef RICOCHEY_MENU_VIRAGES
        if(virages){virages->pas();return true;}
#endif
        if(!actif||pause||jeu.victoire()||jeu.perdu())return false;
        gel::Zone simulation(gel::Phase::simulation);
        if(presentation){
            if(jeu.obstructionDemo()){quitterDemo();return false;}
            entree=jeu.pilotePresentation();
        }else{
            using Pad=FRicocheyGamepadControls;
            if(viseePad){
                lissePad=Pad::SmoothStick(lissePad,Pad::ShapeStick(axePad),1.f/120.f);
                entree.bPaddleAbsolute=false;
                entree.PaddleX=float(lissePad.X)*Pad::MovementGain;
                entree.PaddleY=float(lissePad.Y)*Pad::MovementGain;
            }else Partie::souris(entree,x,y,w,h);
            entree.bAdvance=clic||avance||avanceBis||avancePad;
            entree.bBoost=droite||boost||turboPad;
            entree.bLaunch=lancer||lancerClic||servicePad;lancer=lancerClic=servicePad=false;
        }
        const int cibles=jeu.ciblesArcade(), salle=jeu.etat().Stage;
        jeu.pas(entree);
        if(gel::actif)gel::actif->pas.fetch_add(1,gel::relache);
        if(jeu.voyageLong()&&(jeu.etat().Stage!=salle||jeu.victoire()))enregistrer();
        if(jeu.arcade()){
            if(jeu.ciblesArcade()!=cibles)effets.accentArcade(ERicocheyPowerUpKind::X2);
            else if(jeu.chapitreVoyage(jeu.etat().Stage)!=jeu.chapitreVoyage(salle))effets.accentArcade(ERicocheyPowerUpKind::Shield);
        }
        const auto n=scene::Scene::paletteNeon(jeu.stage().Theme,false);
        effets.pas(jeu,{n.x,n.y,n.z,n.w},confort);
#if defined(RICOCHEY_DEMO_REALISATION_WIN) && RICOCHEY_DEMO_REALISATION_WIN
        if(presentation)realisateurDemo.pas(jeu,true,confort,double(w),double(h),
                                            effets.doseCapsule(confort)>.001f);
#endif
        const bool turbo=entree.bBoost&&jeu.boost()>.02f&&jeu.chocCoque()<=.08f&&!jeu.etat().bBallStuck;
        son::ambiance(true,turbo,jeu.etat().Lives,jeu.arcade()?jeu.ciblesArcade():-1);
        son::pas(jeu,turbo);
        son::filtreBonus(jeu.victoire()||jeu.perdu()?0.f:effets.deformationSon(confort),effets.capsuleSon,
                         son::VarianteCapsule::Classique,confort);
        musiqueJeu();
        if(presentation&&(jeu.victoire()||jeu.perdu()||jeu.etat().Tick>=120*Partie::secondesPresentation))quitterDemo();
        return true;
    }
    void dessiner(float a,bool avecCockpit=true,bool presenter=true,bool ferrures=true,bool eclairageCockpit=true,bool teinteCapsule=true,bool dessinerOeil=true,bool refracter=true,bool transeForte=true,bool vertDub=true,bool gravure=true){
#if defined(RICOCHEY_CANDIDAT_VOYAGE) || defined(RICOCHEY_VOYAGE_DIRECT)
        situation();
#endif
        gel::Zone dessin(gel::Phase::rendu);
        rendu->dimensionner(w,h);
        // Le client DXGI/HUD change de taille ; l'enveloppe physique est
        // celle du départ, y compris si l'image est en Pause ou au Bilan.
        const bool jeuNormal=actif&&!presentation;
        if(!jeuNormal||gabaritSasMobile!=jeu.monde())suiviSasMobile={};
        gabaritSasMobile=jeu.monde();
        cadre.construire(jeu,float(w),float(h),false,confort,&effets,true,true,true,true,
                         jeuNormal?&suiviSasMobile:nullptr,false,jeuNormal);
        const auto audio=son::phaseMusicale();
        const bool vibre=audio.audible&&actif&&!muet&&!pause&&!confort&&!jeu.victoire()&&!jeu.perdu();
        if(vibre){dernierTemps=audio.phaseTemps;derniereMesure=audio.phaseMesure;}
        tempo=confort?0.f:std::lerp(tempo,vibre?1.f:0.f,std::clamp(a*8.f,0.f,1.f));
        const bool voyage=jeu.voyageLong();
        bassesVoyage=!voyage||confort?0.f:std::lerp(bassesVoyage,vibre?audio.basses:0.f,std::clamp(a*22.f,0.f,1.f));
        cadre.reflet.rythme={dernierTemps,derniereMesure,tempo,bassesVoyage};
        cadre.reflet.pulsation=pulsationVoyage.suivre(audio,a,vibre&&voyage);
        const auto lampe=effets.lumiere(confort);
        rendu->lumiere(
            {lampe.position.x,lampe.position.y,lampe.position.z,lampe.position.w},
            {lampe.teinte.x,lampe.teinte.y,lampe.teinte.z,lampe.teinte.w});
        if(avecCockpit){
            const auto& e=jeu.etat();
            // En présentation les boutons physiques sont relâchés. La poussée
            // vient du même ordre du pilote que la simulation et le son.
            const bool demandeTurbo=presentation?entree.bBoost:(droite||boost||turboPad);
            const bool turbo=demandeTurbo&&jeu.boost()>.02f&&jeu.chocCoque()<=.08f&&!e.bBallStuck;
            auto etat=win::cockpitEtat(jeu,large(jeu.stage().Name),h>w,confort,turbo,pause,presentation,langueAide);
#if defined(RICOCHEY_CANDIDAT_VOYAGE) || defined(RICOCHEY_VOYAGE_DIRECT)
            etat.sauvegarde=avisV3;
#endif
            etat.largeurVue=w;etat.hauteurVue=h;
            if(cockpit.tracer(etat))
                rendu->chargerCockpit(cockpit.largeur(),cockpit.hauteur(),cockpit.octets());
        }
        auto volume=win::volumeCapsule(cadre,effets,confort,teinteCapsule,transeForte,vertDub);
        if(effets.capsuleActive()&&effets.capsuleSon==ERicocheyPowerUpKind::RealiteBleue&&teinteCapsule&&gravure){
            const auto tempo=son::phaseMusicale();
            volume.glyphes={volume.dose.x,volume.dose.y,tempo.phaseTemps,tempo.audible?tempo.basses:0.f};
        }
        if(effets.capsuleActive()){cadre.reflet.arcade.x=0.f;cadre.reflet.optique={};}
        const auto motif=dessinerOeil?oeilsas::construire(cadre,effets,confort):oeilsas::Motif{};
        const auto optique=refracter?win::refraction(cadre,jeu,effets,confort,transeForte):win::Refraction{};
#if defined(RICOCHEY_DEMO_REALISATION_WIN) && RICOCHEY_DEMO_REALISATION_WIN
        if(presentation&&!confort&&realisationdemo::format(w,h)&&effets.doseCapsule(false)<=.001f){
            // Charger avant la première coupe (sans effet sur la simulation).
            rendu->preparerExterieurDemo();
            if(rendu->rendreExterieurDemo(cadre,realisateurDemo.plan,realisationdemo::positionNavette(jeu),avecCockpit,presenter))return;
        }
#endif
        rendu->rendre(cadre,true,true,avecCockpit,presenter,ferrures,eclairageCockpit,volume,motif,optique);
    }
};
LRESULT CALLBACK traiter(HWND f,UINT message,WPARAM wp,LPARAM lp) {
    auto* a=reinterpret_cast<Application*>(GetWindowLongPtrW(f,GWLP_USERDATA));
    if(message==WM_NCCREATE){
        const auto* parameters=reinterpret_cast<CREATESTRUCTW*>(lp);
        a=static_cast<Application*>(parameters->lpCreateParams);
        SetWindowLongPtrW(f,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(a));
        a->fenetre=f;
    }
    if(!a)return DefWindowProcW(f,message,wp,lp);
#if defined(RICOCHEY_CANDIDAT_VOYAGE) || defined(RICOCHEY_VOYAGE_DIRECT)
    gel::Zone traitement(gel::Phase::message);
    if(message==WM_CLOSE&&a->differerV3(Application::FermerApresDepot))return 0;
    if(a->suiteV3){
        if(message==WM_KEYDOWN&&wp=='R'&&!(lp&(1LL<<30)))a->action(Rejouer);
        if(message==WM_KEYDOWN||message==WM_KEYUP||(message>=WM_MOUSEFIRST&&message<=WM_MOUSELAST))return 0;
    }
#endif
#ifdef RICOCHEY_MENU_VIRAGES
    if(message==WM_KEYDOWN&&wp=='V'&&!a->actif&&!(lp&(1LL<<30))){a->ouvrirVirages();return 0;}
    if(a->virages){
        auto& vue=*a->virages;
        switch(message){
            case WM_KILLFOCUS:a->relacher();vue.vol.silence();vue.relacher();vue.pause=true;return 0;
            case WM_KEYDOWN:case WM_KEYUP:{
                const bool bas=message==WM_KEYDOWN,front=bas&&!(lp&(1LL<<30));
                if(wp=='T'&&front){a->quitterVirages();return 0;}
                vue.touche(wp,bas,front);return 0;
            }
            case WM_MOUSEMOVE:vue.viser(GET_X_LPARAM(lp),GET_Y_LPARAM(lp),a->w,a->h);return 0;
            case WM_LBUTTONDOWN:case WM_RBUTTONDOWN:case WM_LBUTTONUP:case WM_RBUTTONUP:return 0;
            case WM_PRINTCLIENT:vue.peindre(reinterpret_cast<HDC>(wp),a->w,a->h);return 0;
            case WM_PAINT:{
                PAINTSTRUCT ps{};auto dc=BeginPaint(f,&ps);
                if(dc)vue.peindre(dc,a->w,a->h);
                EndPaint(f,&ps);return 0;
            }
        }
    }
#endif
    switch(message){
#if defined(RICOCHEY_CANDIDAT_VOYAGE) || defined(RICOCHEY_VOYAGE_DIRECT)
        case WM_ENTERSIZEMOVE:case WM_ENTERMENULOOP:
            if(gel::actif)gel::actif->modal.store((gel::actif->ms()<<8)|unsigned(gel::Phase::dialogue),gel::relache);
            break;
        case WM_EXITSIZEMOVE:case WM_EXITMENULOOP:
            if(gel::actif)gel::actif->modal.store(0,gel::relache);
            break;
#endif
        case WM_GETMINMAXINFO:
            if(a->tailleCapture){
                const auto r=DefWindowProcW(f,message,wp,lp);
                auto* info=reinterpret_cast<MINMAXINFO*>(lp);
                info->ptMaxTrackSize={4096,4096};return r;
            }
            break;
        case WM_ERASEBKGND:return 1;
        case WM_DESTROY: PostQuitMessage(0);return 0;
        case WM_PRINTCLIENT: if(!a->actif)a->peindreAccueil(reinterpret_cast<HDC>(wp));return 0;
        case WM_PAINT:{
            PAINTSTRUCT ps{};const auto dc=BeginPaint(f,&ps);
            if(!a->actif&&dc){
                const auto mem=CreateCompatibleDC(dc);
                const auto bmp=CreateCompatibleBitmap(dc,a->w,a->h);
                if(mem&&bmp){
                    const auto old=SelectObject(mem,bmp);
                    a->peindreAccueil(mem);BitBlt(dc,0,0,a->w,a->h,mem,0,0,SRCCOPY);
                    SelectObject(mem,old);
                }else a->peindreAccueil(dc);
                if(bmp)DeleteObject(bmp);
                if(mem)DeleteDC(mem);
            }
            EndPaint(f,&ps);return 0;
        }
        case WM_SIZE:
            a->w=LOWORD(lp);a->h=HIWORD(lp);
#ifdef RICOCHEY_MENU_VIRAGES
            if(a->virages&&a->virages->direct)a->virages->direct->taille(a->w,a->h);
#endif
            // Taille client seulement : rendu et visée normalisée utilisent
            // w/h, la simulation ne change de gabarit qu'au nouveau départ.
            a->repeindre();return 0;
        case WM_COMMAND: a->action(LOWORD(wp));return 0;
        case WM_KILLFOCUS: a->relacher();return 0;
        case WM_CAPTURECHANGED:
            // La perte de capture ne concerne que le pointeur. Un relâchement
            // volontaire après un clic bref doit laisser son service au prochain pas.
            if(a->clic||a->droite)a->lancerClic=false;
            a->clic=a->droite=false;
            return 0;
        case WM_MOUSEMOVE:{
            const int x=GET_X_LPARAM(lp),y=GET_Y_LPARAM(lp);
            if(std::abs(x-a->x)>4||std::abs(y-a->y)>4){a->viseePad=false;a->lissePad={};}
#if defined(RICOCHEY_CANDIDAT_VOYAGE) || defined(RICOCHEY_VOYAGE_DIRECT)
            // Garder le point de départ du geste, même si chaque message ne parcourt que 1 ou 2 px.
            else if(a->viseePad)return 0;
#endif
            a->x=x;a->y=y;return 0;
        }
        case WM_LBUTTONDOWN: if(a->presentation){a->quitterDemo();return 0;} if(!a->actif){const int x=GET_X_LPARAM(lp),y=GET_Y_LPARAM(lp);
            a->agirAccueil(a->accueil().cible(x,y),x,y);return 0;}
#if defined(RICOCHEY_CANDIDAT_VOYAGE) || defined(RICOCHEY_VOYAGE_DIRECT)
            if(a->viseePad&&!FRicocheyGamepadControls::HasDirectionalIntent(a->axePad)){
                a->viseePad=false;a->lissePad={};a->x=GET_X_LPARAM(lp);a->y=GET_Y_LPARAM(lp);
            }
#endif
            SetCapture(f);a->clic=true;a->lancerClic=true;return 0;
        case WM_RBUTTONDOWN: if(a->presentation){a->quitterDemo();return 0;} if(!a->actif)return 0; SetCapture(f);a->droite=true;return 0;
        case WM_LBUTTONUP: a->clic=false;if(!a->droite&&GetCapture()==f)ReleaseCapture();return 0;
        case WM_RBUTTONUP: a->droite=false;if(!a->clic&&GetCapture()==f)ReleaseCapture();return 0;
        case WM_KEYDOWN: case WM_KEYUP:{
            const bool actif=message==WM_KEYDOWN;
            if(a->presentation){if(actif&&(lp&(1LL<<30))==0)a->quitterDemo();return 0;}
            if(wp=='Q'||wp==VK_SPACE){
                (wp=='Q'?a->avance:a->avanceBis)=actif;
                if(actif&&(lp&(1LL<<30))==0)a->lancer=true;
            }
            else if(wp=='S')a->boost=actif;
            else if(actif&&(lp&(1LL<<30))==0){
                switch(wp){
                    case '1':a->action(Voyage);break;
                    case '2':a->action(Infini);break;
                    case 'N':a->action(Nouveau);break;
                    case 'D':a->action(Demo);break;
                    case 'T':a->action(Titre);break;
                    case VK_LEFT:case VK_UP:if(!a->actif){a->selection=Voyage;a->focusTitre=win::CibleAccueil::Aucune;a->repeindre();}break;
                    case VK_RIGHT:case VK_DOWN:if(!a->actif){a->selection=Infini;a->focusTitre=win::CibleAccueil::Aucune;a->repeindre();}break;
                    case VK_RETURN:if(!a->actif)a->confirmerTitre();break;
                    case VK_TAB:if(!a->actif)a->tabulerTitre(GetKeyState(VK_SHIFT)<0?-1:1);break;
                    case 'R':a->action(Rejouer);break;
                    case 'C':a->action(Confort);break;
                    case 'M':a->action(Muet);break;
                    case VK_ESCAPE:a->action(Pause);break;
                }
            }
            return 0;
        }
    }
    return DefWindowProcW(f,message,wp,lp);
}
int essaiReprise(const std::filesystem::path& log){
    const auto provisoire=std::filesystem::temp_directory_path()/
        (L"Ricochey-reprise-test-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64()));
    if(!CreateDirectoryW(provisoire.c_str(),nullptr))throw std::runtime_error("Dossier d'essai non isolé");
    const auto fichier=provisoire/L"Voyage-Prisme.sauve";
    struct Nettoyer{
        const std::filesystem::path& dossier;
        ~Nettoyer(){std::error_code e;std::filesystem::remove_all(dossier,e);}
    } nettoyage{provisoire};
    std::ofstream out(log);
    if(!out)throw std::runtime_error("Journal de reprise inaccessible");
    const auto exige=[&](bool ok,const char* preuve){
        out<<(ok?"OK ":"ECHEC ")<<preuve<<'\n';out.flush();
        if(!ok)throw std::runtime_error(preuve);
    };
    const voyage::Reprise memorisee{105,1,43210,3,8712,true};
    const std::string fixture="RICOCHEY-PRISME/1\n105,1,43210,3,8712,1\n";
    win::RepriseLocale depot(fichier);
    exige(depot.lire().statut==win::LectureVoyage::Absent,"Aucun fichier avant un premier Voyage");
    {
        win::FileRepriseLocale file(fichier);
        exige(file.proposer(memorisee),"Checkpoint enfile par le meme service que la fenetre");
        file.fermer();
        exige(!file.avertissement(),"File asynchrone drainee a la fermeture");
    }
    const auto octets=[&]{
        std::ifstream f(fichier,std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(f),std::istreambuf_iterator<char>());
    };
    exige(octets()==fixture,"Octets identiques au format Mac RICOCHEY-PRISME/1");
    Partie jeu;
    const auto relue=depot.lire();
    exige(relue.point==memorisee&&lancerVoyage(jeu,relue.point,false)&&jeu.sauvegardeVoyage()==memorisee,
          "Sas 106, 43210 points, 3 vies, cap Ambre, bouclier et temps relus dans Partie");
    exige(jeu.etat().Travel==0.f&&!jeu.victoire(),"Reprise au debut du sas, sans etat de collision improvise");
    exige(jeu.demarrer(ERicocheyRunMode::Infinite)&&octets()==fixture,"Infini ne modifie pas le checkpoint Voyage");
    exige(lancerVoyage(jeu,relue.point,true)&&jeu.etat().Stage==0&&jeu.etat().Score==0&&octets()==fixture,
          "Un nouveau Voyage opt-in separe le depart et l'ecriture");
    auto suivant=memorisee;
    suivant.section=106;suivant.score=43500;
    exige(depot.sauver(suivant,memorisee)&&depot.lire().point==suivant,"Remplacement atomique du sas");
    exige(!depot.sauver(memorisee,memorisee)&&depot.lire().point==suivant,"Ecriture concurrente obsolete refusee");
    auto fin=suivant;fin.section=voyage::sections;
    exige(depot.sauver(fin,suivant)&&lancerVoyage(jeu,depot.lire().point,false)&&jeu.etat().Stage==0,
          "Voyage termine relu, pas de reprise hors parcours");
    const auto fichierFerro=win::destinationFerro2(fichier);
    win::RepriseLocale depotFerro(fichierFerro,2);
    auto ferro=memorisee;ferro.bareme=2;ferro.score=812;
    auto octetsFin=octets();
    {
        win::ReprisesVoyageLocales files(fichier);
        exige(files.initial().point==fin,"L'ancien profil est encore trouvé quand FERRO 2 est absent");
        exige(lancerVoyage(jeu,files.initial().point,true)&&jeu.bareme()==ERicocheyBareme::Ferro&&
             files.proposer(ferro),"Le nouveau Voyage opte pour FERRO 2 et écrit dans sa propre file");
        files.fermer();
    }
    exige(depotFerro.lire().point==ferro&&octets()==octetsFin&&
           !depot.sauver(ferro,fin)&&!depotFerro.sauver(fin,ferro),
           "Coexistence des deux formats, aucune écriture transversale");
    {
        win::ReprisesVoyageLocales files(fichier);
        exige(files.initial().point==ferro&&lancerVoyage(jeu,files.initial().point,false)&&jeu.sauvegardeVoyage()==ferro,
            "FERRO 2 préféré et reprise avec 812 points sur sa propre échelle");
    }
    std::string mauvaisFerro=fixture; // fichier v2 contenant un en-tête v1
    {std::ofstream f(fichierFerro,std::ios::binary|std::ios::trunc);f<<mauvaisFerro;}
    {
        win::ReprisesVoyageLocales files(fichier);
        auto ok=!files.initial().point&&files.avertissement()&&!files.proposer(ferro);
        files.fermer();
        std::ifstream f(fichierFerro,std::ios::binary);
        const std::string toujoursInvalide(std::istreambuf_iterator<char>(f),{});
        exige(ok&&octets()==octetsFin&&toujoursInvalide==mauvaisFerro,
             "FERRO 2 incohérent signalé, les deux fichiers conservés octet pour octet");
    }
    const std::string corrompu="RICOCHEY-PRISME/1\n105,1,43210,0,8712,1\n";
    {std::ofstream f(fichier,std::ios::binary|std::ios::trunc);f<<corrompu;}
    exige(depot.lire().statut==win::LectureVoyage::Illisible&&!depot.sauver(suivant,std::nullopt)&&octets()==corrompu,
          "Checkpoint illisible preserve octet pour octet");
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    // Repart d'un profil neuf. Les fichiers V1/V2 servent de témoins
    // bornés en lecture seule ; le trajet QA seul produit l'ordre de vol.
    const auto profil=provisoire/L"capsules";
    exige(CreateDirectoryW(profil.c_str(),nullptr)!=0,"Profil capsules synthétique distinct");
    const auto lire=[](const std::filesystem::path& nom){
        std::ifstream f(nom,std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(f),{});
    };
    auto v1=voyage::encoder(memorisee),v2=voyage::encoder(ferro);
    for(const auto& [nom,donnees]:{std::pair{fichier.filename(),v1},std::pair{fichierFerro.filename(),v2}}){
        std::ofstream f(profil/nom,std::ios::binary);f<<donnees;
        exige(bool(f),"Témoins classiques synthétiques écrits par la fixture");
    }
    Partie capsules;
    constexpr uint64 graine=0x5ba9df300001ULL;
    exige(capsules.demarrerVoyageLootQA(true,false,graine),"Démarrage explicite capsules QA");
    capsules.fenetre(1100,690);
    const auto dest=profil/L"Voyage-Prisme-Loot3.sauve";
    exige(!std::filesystem::exists(dest),"Aucun V3 avant le passage");
    for(int i=0;i<20000&&!capsules.perdu()&&capsules.etat().Stage==0;++i){
        auto in=capsules.pilote();in.bAdvance=!capsules.etat().bBallStuck;in.bBoost=false;
        in.bLaunch=capsules.etat().bBallStuck;capsules.pas(in);
    }
    const auto& vrai=capsules.pointVoyageLootQA();
    exige(vrai&&vrai->reprise.section==1&&vrai->reprise.tick>0&&vrai->graine==graine&&
          vrai->reprise==capsules.sauvegardeVoyage(),"Le vrai passage déclenche le point V3");
    Application instance(std::filesystem::path{});
    instance.actif=true;instance.profilCapsulesQA=profil;
    instance.jeu=capsules;
    instance.enregistrer();
    exige(instance.dernierEnregistrementCapsulesQA,"Enregistrement atomique Win32 dans le seul fichier V3");
    const auto charge=voyage::loot::decoder(lire(dest));
    Partie capsuleRelue;
    exige(charge==vrai&&capsuleRelue.reprendreVoyageLootQA(*charge)&&capsuleRelue.etat().Stage==1&&capsuleRelue.etat().Travel==0,
          "Relance du noyau à l'ouverture du sas et graine V3 conservée");
    exige(lire(profil/fichier.filename())==v1&&lire(profil/fichierFerro.filename())==v2,
          "V1 et V2 inchangés octet pour octet après passage/enregistrement/relecture");
    {
        using R=routevoyage::Action;using E=routevoyage::EtatV3;
        const auto produit=provisoire/L"produit";
        exige(CreateDirectoryW(produit.c_str(),nullptr)!=0,"Profil produit synthétique distinct");
        const auto classique=produit/fichier.filename(),ferro2=produit/fichierFerro.filename();
        const auto actuel=produit/dest.filename();
        const auto ecrit=[&](const auto& chemin,const std::string& texte){
            std::ofstream f(chemin,std::ios::binary|std::ios::trunc);f<<texte;
            exige(bool(f),"Fixture du profil produit");
        };
        {
            Application app(classique,true);
            exige(app.routes().principale==R::CreerCapsules&&app.routes().secondaire==R::Aucune,
                "Aucun historique : partir directement, sans dialogue");
        }
        ecrit(classique,v1);ecrit(ferro2,v2);
        win::DepotVoyageV3 disque(produit);
        {
            // Le dépositaire Win32 ne peut pas convertir une V3
            // historique en plan2 par une sauvegarde ordinaire.
            using namespace voyage::loot;
            Point ancien{{.bareme=2},graine,planBille};
            Point neuve{{.bareme=2},graine,planBilleEtRaquette};
            exige(!disque.sauver(ancien,{}),"Une création doit porter le nouveau plan");
            ecrit(actuel,encoder(ancien));
            {
                Application app(classique,true);
                exige(app.choisirVoyage(R::ReprendreCapsules)&&app.jeu.pointVoyageLoot()==ancien&&
                    app.jeu.etat().Stage==0,"Une V3 vierge plan1 reprend son plan et sa première bille");
            }
            auto franchi=ancien;franchi.reprise.section=1;franchi.reprise.tick=240;
            auto requalifie=franchi;requalifie.plan=planBilleEtRaquette;
            exige(!disque.sauver(requalifie,ancien)&&lire(actuel)==encoder(ancien)&&
                disque.sauver(franchi,ancien)&&disque.lire().point==franchi,
                "Un sas réécrit du plan1 identique ; conversion de règle interdite");
            auto finAncienne=franchi;finAncienne.reprise.section=160;finAncienne.reprise.tick=241;
            exige(disque.sauver(finAncienne,franchi),"Fin de la V3 historique");
            auto ancienNeuf=ancien;ancienNeuf.graine+=1;neuve.graine+=1;
            exige(!disque.renouveler(finAncienne,ancienNeuf,true)&&disque.lire().point==finAncienne&&
                disque.renouveler(finAncienne,neuve,true)&&disque.lire().point==neuve&&
                lire(disque.archive(graine))==encoder(finAncienne),
                "Archivage exact du plan1 terminé et nouvelle partie plan2 distincte");
            // Restaurer la fixture vide pour les témoins préexistants.
            exige(DeleteFileW(actuel.c_str())!=0&&DeleteFileW(disque.archive(graine).c_str())!=0,
                "Dossier synthétique remis à son état initial");
        }
        std::optional<voyage::loot::Point> produitReel;
        {
            Application app(classique,true);app.w=1100;app.h=690;
            exige(app.routes().principale==R::ReprendreAncien&&app.routes().secondaire==R::CreerCapsules,
                "V2 prioritaire tant que V3 absente, Nouveau n'écrase rien");
            exige(app.choisirVoyage(R::ReprendreAncien)&&app.jeu.etat().Stage==ferro.section&&
                app.jeu.sauvegardeVoyage()==ferro&&!app.jeu.pointVoyageLoot(),"V2 utilise le vrai moteur historique");
            exige(app.choisirVoyage(R::CreerCapsules,false,{},graine)&&
                disque.lire().point==app.jeu.pointVoyageLoot()&&
                app.jeu.pointVoyageLoot()->plan==voyage::loot::planBilleEtRaquette,"V3 neuve persistée par la route produit (plan2)");
            for(int i=0;i<20000&&!app.jeu.perdu()&&app.jeu.etat().Stage==0;++i){
                auto in=app.jeu.pilote();in.bAdvance=!app.jeu.etat().bBallStuck;in.bBoost=false;
                in.bLaunch=app.jeu.etat().bBallStuck;app.jeu.pas(in);
            }
            app.enregistrer();
#ifdef RICOCHEY_VOYAGE_VIRAGE
            exige(app.attendreV3(),"Fin de depot V3 en erreur");
#endif
            produitReel=app.jeu.pointVoyageLoot();
            exige(produitReel&&produitReel->reprise.section==1&&disque.lire().point==produitReel&&app.jeu.etat().Stage==1,"Vrai premier passage durable du V3 produit");
        }
        {
            Application app(classique,true);
            exige(app.routes().principale==R::ReprendreCapsules&&app.routes().secondaire==R::ReprendreAncien&&
                app.choisirVoyage(R::ReprendreCapsules)&&app.jeu.pointVoyageLoot()==produitReel&&
                app.jeu.etat().Travel==0,"Une autre instance reprend exactement V3, V2 reste accessible");
        }
        auto termine=*produitReel;termine.reprise.section=160;termine.reprise.tick+=100;
        exige(disque.sauver(termine,produitReel),"Checkpoint terminé synthétique, écrit par le vrai dépôt");
        const auto octetsTermines=lire(actuel);
        {
            Application app(classique,true);
            exige(app.routes().secondaire==R::RecommencerCapsules&&
                !app.choisirVoyage(R::RecommencerCapsules,false,termine,graine+1)&&!app.choisirVoyage(R::RecommencerCapsules,true,produitReel,graine+1)&&lire(actuel)==octetsTermines,
                "Terminé : refus sans confirmation");
            exige(app.choisirVoyage(R::RecommencerCapsules,true,termine,graine+1)&&
                app.jeu.etat().Stage==0&&lire(disque.archive(graine))==octetsTermines,
                "Confirmation liée au point terminé : archive exacte puis vrai premier sas");
        }
        ecrit(actuel,"corrompu");
        {
            Application app(classique,true);
            exige(app.routes().capsules==E::Invalide&&app.routes().secondaire==R::Aucune&&
                !app.choisirVoyage(R::CreerCapsules,false,{},graine+2)&&
                app.choisirVoyage(R::ReprendreAncien)&&lire(actuel)=="corrompu",
                "V3 corrompu : seul V2 accessible, fichiers protégés");
        }
        exige(lire(classique)==v1&&lire(ferro2)==v2,"La route produit V3 ne réécrit ni V1 ni V2");
        son::detail::arreter();
    }
#endif
    return 0;
}
#ifdef RICOCHEY_CANDIDAT_VOYAGE
#include "OndesVoyage.hpp"
#if defined(RICOCHEY_QA) && RICOCHEY_QA
#include "VisionsVoyage.hpp"
#include "RythmeVoyage.hpp"
#include "DemoContinue.hpp"
#endif
#endif
bool verifierImpactReel(std::ostream& out){
    Partie jeu;
    if(!jeu.demarrer(ERicocheyRunMode::Episode1))return false;
    jeu.fenetre(1100,690);
    fx::Effets effets,bonus;
    using B=ERicocheyPowerUpKind;
    using E=ERicocheySimEvent;
    bonus.bonus(B::Multi);
    scene::Scene image;image.construire(jeu,1100,690,false,false,&bonus);
    const bool bonusSilencieux=image.reflet.onde.w==0.f&&image.reflet.ondeBis.w==0.f;
    unsigned observables=0,corrects=0;
    for(unsigned i=0;i<960&&!jeu.perdu();++i){
        jeu.pas(jeu.pilote());
        effets.pas(jeu,{.05f,.6f,1.f,1.f},false);
        for(const auto& e:jeu.evenements()){
            if(e.Type!=E::WallBounce||!e.Aux)continue;
            ++observables;
            const auto contact=fx::Effets::impactParoi(e,jeu.etat().Travel,jeu.monde());
            for(int j:{0,1}){
                const auto onde=effets.onde(false,j);
                if(onde.w>0.f&&std::abs(onde.x-contact.x)<.01f&&std::abs(onde.y-contact.y)<.01f&&
                   std::abs(onde.z-contact.z)<.01f){++corrects;break;}
            }
        }
    }
    out<<"Onde physique : "<<corrects<<"/"<<observables<<" rebonds ancrés à la bille ; bonus seul sans onde "
       <<(bonusSilencieux?"OK":"ECHEC")<<".\n";
    return corrects>0&&bonusSilencieux;
}
int essai(bool warp,const std::filesystem::path& log){
    win::Moteur gpu(nullptr,warp,ressources());
    Partie jeu;
    if(!jeu.demarrer(ERicocheyRunMode::Episode1))throw std::runtime_error("Épisode 1 absent");
    constexpr unsigned w=640,h=400;
    jeu.fenetre(w,h);gpu.dimensionner(w,h);
    scene::Scene image;unsigned pixels=0,contacts=0;
    for(unsigned i=0;i<240;++i){
        jeu.pas(jeu.pilote());contacts+=unsigned(jeu.evenements().Num());
        if(i%12==0){image.construire(jeu,w,h,false,false);gpu.rendre(image);}
    }
    pixels=gpu.couleurs();
    const auto episode=pixels>500&&image.objets.size()>20&&jeu.etat().Tick==240&&jeu.etat().Travel>1&&contacts>0;
    std::ofstream out(log);
    if(!out)throw std::runtime_error("Impossible d’écrire le journal d’essai");
#if defined(RICOCHEY_VIRAGES_LOCAL) || defined(RICOCHEY_VOYAGE_DIRECT)
    const auto id=renduvirages::identifierDXGI(gpu.peripheriqueQA(),!gpu.warp());
    const bool admissible=!gpu.warp()&&!id.refus;
    out<<"CLASSIQUE demande="<<(warp?"WARP":"HARDWARE")
       <<" pilote=D3D_DRIVER_TYPE_"<<(gpu.warp()?"WARP":"HARDWARE")
       <<" repli="<<(!warp&&gpu.warp()?"oui":"non")
       <<" admissible_materiel="<<int(admissible)<<'\n'<<id.ligne<<'\n';
    out<<"Direct3D11 "<<(gpu.warp()?"WARP":admissible?"HARDWARE":"HARDWARE non qualifiable")<<" ; 240 pas ; "
#else
    out<<"Direct3D11 "<<(gpu.warp()?"WARP":"materiel")<<" ; 240 pas ; "
#endif
       <<pixels<<" pixels eclaires ; "<<image.objets.size()<<" objets ; "
       <<contacts<<" evenements ; episode "<<(episode?"OK":"ECHEC")<<'\n';
    const bool voyage=jeu.demarrerVoyage()&&jeu.arcade()&&jeu.nbStages()==160&&jeu.suivant()&&jeu.longueurVoyage()>1799992;
    image.construire(jeu,w,h,false,false);gpu.rendre(image);
    const auto pixelsVoyage=gpu.couleurs();
    const bool infini=jeu.demarrer(ERicocheyRunMode::Infinite)&&!jeu.arcade()&&jeu.suivant();
    for(unsigned i=0;i<22000&&jeu.etat().Stage==0&&!jeu.perdu();++i)jeu.pas(jeu.pilote());
    image.construire(jeu,w,h,false,false);gpu.rendre(image);
    const auto pixelsInfini=gpu.couleurs();
    const int secteurInfini=jeu.etat().Stage;
    const bool infiniContinue=!jeu.victoire()&&!jeu.perdu();
    bool serre=true;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    serre=poseserre::ouvrir(jeu);
    gpu.dimensionner(poseserre::Largeur,poseserre::Hauteur);
    image.construire(jeu,poseserre::Largeur,poseserre::Hauteur,false,false,
                     nullptr,true,true,true,true,nullptr,true);
    poseserre::rapport(jeu,image);
    gpu.lumiere({},{});
    const auto plantes=std::count_if(image.objets.begin(),image.objets.end(),
        [](const auto& o){return o.forme==scene::ArbreSerre||o.forme==scene::FougereSerre;});
    gpu.rendre(image);
    const auto pixelsSerre=gpu.couleurs(log.parent_path()/L"Pose-Serre-D3D.bmp");
    gpu.rendre(image,true,false);
    gpu.couleurs(log.parent_path()/L"Pose-Serre-sans-miroir-D3D.bmp");
    image.objets.erase(std::remove_if(image.objets.begin(),image.objets.end(),
        [](const auto& o){return o.forme==scene::ArbreSerre||o.forme==scene::FougereSerre;}),image.objets.end());
    gpu.rendre(image);
    gpu.couleurs(log.parent_path()/L"Pose-Serre-sans-plantes-D3D.bmp");
    out<<"Serre : "<<plantes<<" plantes triangulees, "<<pixelsSerre<<" pixels eclaires.\n";
    serre=serre&&plantes>10&&pixelsSerre>500;
    {
        // Réservé au binaire QA : témoin du corridor, pas le futur montage
        // de l'Infini et pas une silhouette extérieure de vaisseau validée.
        const auto dossier=log.parent_path();
        const auto lire=[](const auto& p){
            std::ifstream f(p,std::ios::binary);
            return std::string(std::istreambuf_iterator<char>(f),{});
        };
        const auto pose=image.vue.oeil;
        const windemo::Point demi{image.vue.monde.x,image.vue.monde.y,0.f};
        const auto position=windemo::Point{pose.x,pose.y,pose.z};
        const auto visee=windemo::Point{pose.x-64.f,pose.y+35.f,pose.z+780.f};
        const auto plan=windemo::fixe(position,visee,demi,true,true,false);
        const auto temoin=dossier/L"Camera-Demo-QA-Originale.bmp", fixe=dossier/L"Camera-Demo-QA-Fixe.bmp";
        const auto suite=dossier/L"Camera-Demo-QA-Suivi.bmp", repli=dossier/L"Camera-Demo-QA-Repli.bmp";
        gpu.rendre(image,true,true,false,false);
        const auto original=gpu.couleurs(temoin);
        const bool oriente=gpu.rendreCameraDemoQA(image,plan)&&gpu.couleurs(fixe)>500;
        const bool poursuite=gpu.rendreCameraDemoQA(image,windemo::poursuite(visee,demi,true,true,false))&&gpu.couleurs(suite)>500;
        const bool refusable=!gpu.rendreCameraDemoQA(image,windemo::fixe(position,visee,demi,true,false,false));
        gpu.rendre(image,true,true,false,false);
        const auto restaurable=gpu.couleurs(repli);
        const auto a=lire(temoin),b=lire(fixe),c=lire(suite),d=lire(repli);
        const bool distinctions=oriente&&poursuite&&a.size()==b.size()&&a.size()==c.size()&&a!=b&&b!=c;
        const bool exact=refusable&&original>500&&restaurable>500&&a==d;
        serre=serre&&distinctions&&exact;
        out<<"Camera Démo QA (seule) : deux axes distincts "<<distinctions
           <<" ; repli original avec miroir octet identique "<<exact<<".\n";
    }
#if defined(RICOCHEY_DEMO_REALISATION_WIN) && RICOCHEY_DEMO_REALISATION_WIN
    {
        Partie vol;
        constexpr unsigned large=1100,haut=690;
        vol.fenetre(large,haut);
        bool valide=vol.demarrerPresentation(1,false)&&gpu.preparerExterieurDemo();
        realisationdemo::Realisateur plans;fx::Effets action;
        std::array<bool,4> obtenus{};
        unsigned images=0;
        while(valide&&images<3&&vol.etat().Tick<120*Partie::secondesPresentation&&!vol.perdu()){
            if(vol.obstructionDemo()){valide=false;break;}
            vol.pas(vol.pilotePresentation());
            action.avancer(1.f/120.f,false);action.pas(vol,{.18f,.44f,1.f,1.f},false);
            plans.pas(vol,true,false,large,haut,action.doseCapsule(false)>.001f);
            const auto indice=size_t(plans.plan.genre);
            if(!plans.plan||obtenus[indice])continue;
            const auto trajet=vol.trajectoireQA();
            scene::Scene vue;
            vue.construire(vol,large,haut,false,false);
            const auto type=std::wstring(L"Navette-R01-QA-")+std::to_wstring(indice);
            const auto ancre=realisationdemo::positionNavette(vol);
            const auto marge=float(vol.etat().Travel)-ancre-gpu.nezVaisseauDemo();
            valide=marge>30.f&&gpu.rendreExterieurDemo(vue,plans.plan,ancre,false,false)&&
                gpu.couleurs(log.parent_path()/(type+L"-Actif.bmp"))>500&&
                gpu.rendreExterieurDemo(vue,plans.plan,ancre,false,false,true)&&
                gpu.couleurs(log.parent_path()/(type+L"-Temoin.bmp"))>500;
            // QA seule : un témoin confort du même tick doit refuser le plan.
            vue.construire(vol,large,haut,false,true);
            valide=valide&&!gpu.rendreExterieurDemo(vue,plans.plan,ancre,false,false)&&trajet==vol.trajectoireQA();
            obtenus[indice]=valide;images+=unsigned(valide);
            out<<"NAVETTE WIN32 QA : plan "<<indice<<" tick "<<vol.etat().Tick
               <<" ; "<<gpu.trianglesVaisseauDemo()<<" triangles ; marge nez/vitre "<<marge<<" cm ; Confort/trace "<<valide<<".\n";
        }
        serre=serre&&valide&&images==3;
    }
#endif
    // Isoler la vraie déformation de la matière : signal d'onde identique
    // dans les deux images et seul le maillage relief est désactivé.
    const bool couloir=jeu.demarrer(ERicocheyRunMode::Episode1);
    jeu.fenetre(poseserre::Largeur,poseserre::Hauteur);jeu.poseQA(900,1250,1000,139);
    image.construire(jeu,poseserre::Largeur,poseserre::Hauteur,false,false);
    image.reflet.onde={0.f,0.f,1400.f,.54f};
    gpu.rendre(image,true);
    const auto pixelsRelief=gpu.couleurs(log.parent_path()/L"Pose-Relief-D3D.bmp");
    gpu.rendre(image,false);
    gpu.couleurs(log.parent_path()/L"Pose-Relief-plat-D3D.bmp");
    out<<"Relief : "<<pixelsRelief<<" pixels eclaires ; comparaison geometrique.\n";
    serre=serre&&couloir&&pixelsRelief>500;
    const auto dimensions=image.vue.monde;
    const auto masqueFaces=[&](scene::V onde){
        unsigned masque=0;
        for(const auto& o:image.objets)if(o.forme==scene::Bloc&&int(o.pose.centre.w)<=scene::Sol){
            const int f=reliefparoi::face(o.pose.centre,o.pose.taille,dimensions,onde);
            if(f)masque|=1u<<(f+2);
        }
        return masque;
    };
    const scene::V depart{dimensions.x,0.f,1400.f,.035f};
    auto horizontal=depart;horizontal.w=(dimensions.y+90.f)/reliefparoi::vitesse;
    auto partout=depart;partout.w=(2.f*dimensions.x+95.f)/reliefparoi::vitesse;
    const auto proche=masqueFaces(depart),milieu=masqueFaces(horizontal),toutes=masqueFaces(partout);
    const bool ordre=proche==8u&&milieu==25u&&toutes==27u&&partout.w<1.f;
    out<<"Onde causale : masques proche/milieu/toutes "<<proche<<"/"<<milieu<<"/"<<toutes
       <<" ; +X puis sol/plafond puis -X "<<(ordre?"OK":"ECHEC")<<".\n";
    for(const auto& [signal,nom]:std::array<std::pair<scene::V,const wchar_t*>,4>{{
        {{},L"Pose-Onde-Zero.bmp"},{depart,L"Pose-Onde-Depart.bmp"},
        {partout,L"Pose-Onde-Partout.bmp"},{{depart.x,0,40000,depart.w},L"Pose-Onde-Hors-Portee.bmp"}}}){
        image.reflet.onde=signal;
        gpu.rendre(image);
        gpu.couleurs(log.parent_path()/nom);
    }
    serre=serre&&ordre;
    if(jeu.demarrer(ERicocheyRunMode::Episode1)&&!jeu.stage().Gates.IsEmpty()){
        const auto& g=jeu.stage().Gates[0];
        jeu.fenetre(1100,690);jeu.poseQA(g.Z-265.f,g.Z-40.f,0,139);
        gpu.dimensionner(1100,690);
        image.construire(jeu,1100,690,false,false,nullptr,false,true,false,false);
        const auto montage=std::find_if(image.objets.begin(),image.objets.end(),[&](const auto& o){
            return o.porte>=0&&std::abs(o.pose.centre.z-g.Z)<.1f;
        });
        if(montage!=image.objets.end()){
            const auto& p=image.portes[montage->porte];
            if(!p.trous.IsEmpty()){
                const auto& h=p.trous[0];
                const auto rayon=FRicocheyLevelPack::OpeningCornerRadius(h);
                const auto maillage=portes::maillage(p.largeur,p.hauteur,p.epaisseur,p.trous);
                const auto n=std::count_if(maillage.begin(),maillage.end(),[](auto& v){return v.t[3]!=0.f;});
                gpu.lumiere({},{});
                // Portes.cpp a déjà converti le signe de Y du maillage Unreal.
                // L'œil de la recette doit passer dans le même contour que la bille.
                image.vue.oeil={h.X,h.Y,g.Z-540.f,0.f};
                gpu.rendre(image);
                const auto avant=gpu.couleurs(log.parent_path()/L"Pose-Porte-Arrondie-Avant.bmp");
                const auto angle=FVector2D(h.Width*.5f-38.f,h.Height*.5f-48.f).GetRotated(h.Rotation);
                image.vue.oeil={h.X+float(angle.X),h.Y+float(angle.Y),g.Z+p.epaisseur*.33f,0.f};
                const bool oeilFranchissable=FRicocheyLevelPack::OpeningAdmits(h,{image.vue.oeil.x,image.vue.oeil.y},12.f);
                gpu.rendre(image);
                const auto passage=gpu.couleurs(log.parent_path()/L"Pose-Porte-Arrondie-Traversee.bmp");
                const auto mur=p.largeur-std::abs(h.X)-h.Width*.5f;
                const auto plafond=p.hauteur-std::abs(h.Y)-h.Height*.5f;
                const bool detache=p.epaisseur==60.f&&mur>=50.f&&plafond>=50.f;
                out<<"Porte arrondie réelle : rayon "<<rayon<<" cm, épaisseur "<<p.epaisseur
                   <<" cm, "<<n<<" sommets de tranche, marges mur/plafond "<<mur<<"/"<<plafond
                   <<" cm ; vues avant/traversée "<<avant<<"/"<<passage
                   <<" pixels éclairés ; oeil dans l'ouverture "<<oeilFranchissable<<".\n";
                serre=serre&&rayon>0&&n>=48&&avant>500&&passage>500&&oeilFranchissable&&detache;
            }else serre=false;
        }else serre=false;
    }else serre=false;
    // Rejouer la porte du niveau 5 signalée depuis le Mac, dans deux formats.
    for(const bool portrait:{false,true}){
        if(!jeu.demarrer(ERicocheyRunMode::Episode1,4)||jeu.stage().Gates.IsEmpty()){serre=false;continue;}
        const auto& g=jeu.stage().Gates[0];
        const int largeur=portrait?440:1100, hauteur=portrait?956:690;
        jeu.fenetre(largeur,hauteur);gpu.dimensionner(largeur,hauteur);
        jeu.poseQA(g.Z-700.f,g.Z-40.f,0,90.f);
        image.construire(jeu,largeur,hauteur,false,false,nullptr,false,true,false,false);
        const auto montage=std::find_if(image.objets.begin(),image.objets.end(),[&](const auto& o){
            return o.porte>=0&&std::abs(o.pose.centre.z-g.Z)<.1f;
        });
        if(montage==image.objets.end()||image.portes[montage->porte].trous.IsEmpty()){serre=false;continue;}
        const auto& p=image.portes[montage->porte];
        const auto& h=p.trous[0];
        const auto angle=FMath::DegreesToRadians(h.Rotation);
        const float cc=std::abs(std::cos(angle)),ss=std::abs(std::sin(angle));
        const auto mur=p.largeur-std::abs(h.X)-.5f*(h.Width*cc+h.Height*ss);
        const auto plafond=p.hauteur-std::abs(h.Y)-.5f*(h.Height*cc+h.Width*ss);
        const bool entier=g.Id=="l05_g00"&&h.bContourEntier&&mur>=37.9f&&plafond>=37.9f
            &&p.epaisseur<=86.f&&FRicocheyLevelPack::OpeningAdmits(h,{h.X,h.Y},64.f);
        image.vue.oeil={0,0,g.Z-900.f,0};
        gpu.lumiere({},{});
        gpu.rendre(image);
        const auto pixels=gpu.couleurs(log.parent_path()/(portrait?L"Pose-Porte-Entiere-Portrait.bmp":L"Pose-Porte-Entiere-Paysage.bmp"));
        serre=serre&&entier&&pixels>500;
        out<<"Porte fixe secteur 5 "<<(portrait?"portrait":"paysage")<<" : rive "<<mur<<"/"<<plafond
           <<" cm, chant "<<p.epaisseur<<" cm, contour et passage "<<(entier?"OK":"ECHEC")<<".\n";
    }
    using PhaseCloison=consignevoyage::Phase;
    win::Cockpit cockpitCloison;
    for(const bool alternateur:{false,true}){
        const bool depart=alternateur?jeu.reprendreVoyage({cloisonbriques::sectionPrisme,0,0,5,0,false}):jeu.demarrerVoyage(4);
        if(!depart||!cloisonbriques::presente(jeu.stage())){serre=false;continue;}
        const float profondeur=alternateur?cloisonbriques::zPrisme:cloisonbriques::z;
        const int largeur=alternateur?440:1100,hauteur=alternateur?956:690;
        const int cellules=alternateur?cloisonbriques::casesPrisme:int(cloisonbriques::cases);
        jeu.fenetre(largeur,hauteur);gpu.dimensionner(largeur,hauteur);
        FRicocheyInputFrame servir{};servir.bLaunch=true;jeu.pas(servir);
        jeu.poseQA(profondeur-1030.f,810.f,0,90.f);
        image.construire(jeu,largeur,hauteur,false,false);
        const auto n=std::count_if(image.objets.begin(),image.objets.end(),[](const auto& o){
            return o.secteur==0&&int(o.pose.centre.w)==scene::Obstacle&&o.pose.ouvertures[1].rotation.w>.5f&&o.pose.teinte.w==1.f;
        });
        const bool cache=std::none_of(image.objets.begin(),image.objets.end(),[](const auto& o){
            return o.secteur==0&&int(o.pose.centre.w)==scene::Bonus;
        });
        bool langues=n==cellules&&cache;
        const std::array<win::LangueAide,3> codes{win::LangueAide::Francais,win::LangueAide::Anglais,win::LangueAide::Espagnol};
        const std::array<const wchar_t*,3> dephaseur{L"CASSE LES BRIQUES",L"BREAK THE BRICKS",L"ROMPE LOS LADRILLOS"};
        const std::array<const wchar_t*,3> hautBas{L"PASSE EN HAUT · BONUS SOUS LES BRIQUES",L"GO HIGH · BONUSES BELOW",L"PASA ARRIBA · BONOS ABAJO"};
        for(unsigned i=0;i<codes.size();++i){
            const auto e=win::cockpitEtat(jeu,L"Cloison",alternateur,false,false,false,false,codes[i]);
            cockpitCloison.tracer(e);
            langues=langues&&e.phase==PhaseCloison::MurBriques&&e.alternateur==alternateur&&cockpitCloison.aideComplete()
                &&cockpitCloison.aideAffichee()==(alternateur?hautBas[i]:dephaseur[i]);
        }
        // Capture finale en français sur le même moteur et affichage réel.
        cockpitCloison.tracer(win::cockpitEtat(jeu,L"Cloison",alternateur,false,false,false));
        gpu.chargerCockpit(cockpitCloison.largeur(),cockpitCloison.hauteur(),cockpitCloison.octets());
        gpu.lumiere({},{});
        gpu.rendre(image,true,true,true);
        const auto nPixels=gpu.couleurs(log.parent_path()/(alternateur?L"Pose-Cloison-Alternateur.bmp":L"Pose-Cloison-Dephaseur.bmp"));
        serre=serre&&langues&&nPixels>500;
        out<<"Cloison "<<(alternateur?"Alternateur":"Déphaseur")<<" : "<<n<<" briques opaques, capsule masquée "
           <<cache<<", HUD FR/EN/ES complet "<<langues<<".\n";
    }
    const bool brecheOK=std::wstring(win::aideVoyage(PhaseCloison::Breche,win::LangueAide::Francais,false,false))==L"PASSE PAR LA BRÈCHE";
    serre=serre&&brecheOK;
    // Le même contour mobile, au même instant, sert au rendu et à la simulation.
    for(const int secteur:{3,7}){
        if(!jeu.demarrerInfiniQA(2,secteur,1)||jeu.stage().Gates.IsEmpty()){serre=false;continue;}
        const auto g=jeu.stage().Gates[0];
        jeu.fenetre(1100,690);gpu.dimensionner(1100,690);
        const auto& source=g.Holes[0];
        float min=1e6f,max=-1e6f,tmin=0,tmax=0;
        for(int p=0;p<=120;++p){
            const auto t=source.Period*float(p)/120.f;
            const auto h=FRicocheyLevelPack::EffectiveOpening(source,t,jeu.monde());
            const float valeur=secteur==3?h.Y:h.Height;
            if(valeur<min){min=valeur;tmin=t;}
            if(valeur>max){max=valeur;tmax=t;}
        }
        bool phasesOK=max-min>(secteur==3?102.f:178.f);
        for(const auto& [t,haute]:std::array<std::pair<float,bool>,2>{{{tmin,false},{tmax,true}}}){
            // Le délai de section de poseQA n'avance pas l'horloge physique.
            // Faire les vrais pas à 120 Hz, sans avancer ni lancer la bille.
            if(!jeu.demarrerInfiniQA(2,secteur,1)){phasesOK=false;continue;}
            for(int i=0;i<int(std::lround(t*120.f));++i)jeu.pas({});
            phasesOK=phasesOK&&std::abs(jeu.temps()-t)<.005f;
            jeu.poseQA(g.Z-680.f,g.Z-40.f,0,90.f);
            image.construire(jeu,1100,690,false,false,nullptr,false,true,false,false);
            const auto montage=std::find_if(image.objets.begin(),image.objets.end(),[&](const auto& o){
                return o.porte>=0&&std::abs(o.pose.centre.z-g.Z)<.1f;
            });
            if(montage==image.objets.end()||image.portes[montage->porte].trous.IsEmpty()){phasesOK=false;continue;}
            const auto& h=image.portes[montage->porte].trous[0];
            const auto attendu=FRicocheyLevelPack::EffectiveOpening(source,jeu.temps(),jeu.monde());
            const float valeur=secteur==3?h.Y:h.Height;
            phasesOK=phasesOK&&std::abs(h.Y-attendu.Y)<.001f&&std::abs(h.Height-attendu.Height)<.001f
                &&std::abs(valeur-(haute?max:min))<.1f;
            image.vue.oeil={0,0,g.Z-680.f,0};
            gpu.lumiere({},{});
            gpu.rendre(image);
            const auto nom=std::wstring(L"Pose-Mobile-")+(secteur==3?L"Ascenseur":L"Guillotine")+(haute?L"-Max.bmp":L"-Min.bmp");
            phasesOK=phasesOK&&gpu.couleurs(log.parent_path()/nom)>500;
        }
        out<<"Porte mobile "<<g.Id<<" : amplitude "<<max-min<<" cm, contours WARP aux deux extrêmes "<<(phasesOK?"OK":"ECHEC")<<".\n";
        serre=serre&&phasesOK;
    }
#endif
    const bool ok=episode&&voyage&&pixelsVoyage>500&&infini&&secteurInfini==1&&infiniContinue&&pixelsInfini>500&&serre&&verifierImpactReel(out);
    out<<"Voyage : "<<pixelsVoyage<<" pixels eclaires ; Infini : "<<pixelsInfini
       <<" pixels eclaires, secteur "<<secteurInfini+1<<"; resultat "<<(ok?"OK":"ECHEC")<<'\n';
    return ok?0:4;
}
HWND creerFenetre(HINSTANCE programme,Application& a){
    a.pont.ouvrir(ressources()/L"Pont-R01.jpg");
    a.versionPont=win::versionExecutable(executable());
    WNDCLASSEXW classe{};
    classe.cbSize=sizeof(classe);classe.style=CS_HREDRAW|CS_VREDRAW;classe.hInstance=programme;
    classe.lpszClassName=NomFenetre;classe.lpfnWndProc=traiter;classe.hCursor=LoadCursorW(nullptr,MAKEINTRESOURCEW(32512));
    const auto icone=MAKEINTRESOURCEW(RICOCHEY_ICONE);
    classe.hIcon=static_cast<HICON>(LoadImageW(programme,icone,IMAGE_ICON,
        GetSystemMetrics(SM_CXICON),GetSystemMetrics(SM_CYICON),LR_SHARED));
    classe.hIconSm=static_cast<HICON>(LoadImageW(programme,icone,IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),LR_SHARED));
    if(!RegisterClassExW(&classe))throw std::runtime_error("Classe de fenêtre indisponible");
    const auto menu=CreateMenu(), partie=CreatePopupMenu(), reglages=CreatePopupMenu();
#ifdef RICOCHEY_MENU_VIRAGES
    AppendMenuW(partie,MF_STRING,117,L"Virages · parcours local\tV");
#endif
    AppendMenuW(partie,MF_STRING,Voyage,L"Commencer Voyage\t1");
    AppendMenuW(partie,MF_STRING,Nouveau,L"Nouveau Voyage…\tN");
    AppendMenuW(partie,MF_STRING,Demo,L"Démonstration · trois minutes\tD");
    AppendMenuW(partie,MF_STRING,Infini,L"Infini · nouveau parcours\t2");AppendMenuW(partie,MF_STRING,Pause,L"Pause\tÉchap");
    AppendMenuW(partie,MF_STRING,Rejouer,L"Rejouer\tR");
    AppendMenuW(partie,MF_STRING,Titre,L"Retour au pont\tT");
    AppendMenuW(menu,MF_POPUP,reinterpret_cast<UINT_PTR>(partie),L"Jouer");
    AppendMenuW(reglages,MF_STRING,Confort,L"Mode confort\tC");AppendMenuW(reglages,MF_STRING,Muet,L"Couper le son\tM");
    AppendMenuW(reglages,MF_SEPARATOR,0,nullptr);
    const auto langue=CreatePopupMenu();
    AppendMenuW(langue,MF_STRING,LangueFR,L"Français");
    AppendMenuW(langue,MF_STRING,LangueEN,L"English");
    AppendMenuW(langue,MF_STRING,LangueES,L"Español");
    CheckMenuRadioItem(langue,LangueFR,LangueES,LangueFR,MF_BYCOMMAND);
    AppendMenuW(reglages,MF_POPUP,reinterpret_cast<UINT_PTR>(langue),L"Langue · Accueil et aide en vol");
    AppendMenuW(reglages,MF_STRING|(a.croisiere?MF_CHECKED:MF_UNCHECKED),Croisiere,L"Croisière rapide · 525 cm/s (+5 %)");
    AppendMenuW(menu,MF_POPUP,reinterpret_cast<UINT_PTR>(reglages),L"Options");
    SetProcessDPIAware();
    RECT r{0,0,1100,690};AdjustWindowRect(&r,WS_OVERLAPPEDWINDOW,TRUE);
    DWORD style=WS_OVERLAPPEDWINDOW;
#ifdef RICOCHEY_MENU_VIRAGES
    if(presentation(a.sortieVirages))style|=WS_CLIPCHILDREN;
#endif
    auto f=CreateWindowExW(0,NomFenetre,TitrePont,style,CW_USEDEFAULT,CW_USEDEFAULT,
                           r.right-r.left,r.bottom-r.top,nullptr,menu,programme,&a);
    if(!f)throw std::runtime_error("Fenêtre Win32 indisponible");
    return f;
}
#if defined(RICOCHEY_QA) && RICOCHEY_QA
thread_local int reponseNouveauQA=0;
LRESULT CALLBACK repondreNouveauQA(int code,WPARAM wp,LPARAM lp){
    if(code==HCBT_ACTIVATE&&reponseNouveauQA){
        wchar_t classe[32]{};
        const auto dialogue=reinterpret_cast<HWND>(wp);
        GetClassNameW(dialogue,classe,32);
        if(std::wstring_view(classe)==L"#32770"){
            PostMessageW(dialogue,WM_COMMAND,reponseNouveauQA,0);
            reponseNouveauQA=0;
        }
    }
    return CallNextHookEx(nullptr,code,wp,lp);
}
#endif
int essaiAccueil(HINSTANCE programme,const std::filesystem::path& log){
    std::ofstream out(log);
    if(!out)throw std::runtime_error("Journal d'accueil inaccessible");
    const auto exige=[&](bool ok,const char* preuve){
        out<<(ok?"OK ":"ECHEC ")<<preuve<<'\n';out.flush();
        if(!ok)throw std::runtime_error(preuve);
    };
    const auto provisoire=std::filesystem::temp_directory_path()/
        (L"Ricochey-pont-test-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64()));
    if(!CreateDirectoryW(provisoire.c_str(),nullptr))throw std::runtime_error("Dossier d'essai non isolé");
    struct Nettoyer{
        const std::filesystem::path& dossier;
        ~Nettoyer(){std::error_code e;std::filesystem::remove_all(dossier,e);}
    } nettoyage{provisoire};
    Application a(provisoire/L"Voyage-Prisme.sauve");
    // Le bureau WARP hébergé peut être plus petit que la surface à comparer.
    // La vraie fenêtre Win32 est masquée, mais garde ses dimensions clientes.
    a.tailleCapture=true;
    const auto f=creerFenetre(programme,a);
    exige(!a.actif&&!a.point,"La fenetre normale attend le choix, sans partie lancee");
#if defined(RICOCHEY_CANDIDAT_VOYAGE) || defined(RICOCHEY_VOYAGE_DIRECT)
    exige(GetMenuState(GetSubMenu(GetMenu(f),0),117,MF_BYCOMMAND)==UINT(-1),"Seul le Voyage de campagne est au menu");
    SendMessageW(f,WM_KEYDOWN,'V',0);
    exige(!a.actif,"Le raccourci de laboratoire est absent du candidat");
#endif
#ifdef RICOCHEY_VOYAGE_DIRECT
    wchar_t titre[160]{};
    exige(GetWindowTextW(f,titre,160)>0&&std::wstring_view(titre)==TitrePont&&
          a.versionPont==L"0.1.11"&&!a.profilVitesse,
          "Titre de production 0.1.11 (56) et profil de recette isole");
#endif
    const auto redimensionner=[&](int w,int h){
        RECT dims{0,0,w,h};AdjustWindowRect(&dims,WS_OVERLAPPEDWINDOW,TRUE);
        SetWindowPos(f,nullptr,0,0,dims.right-dims.left,dims.bottom-dims.top,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
        RECT calcule{};GetClientRect(f,&calcule);
        out<<"Zone cliente "<<calcule.right<<"x"<<calcule.bottom<<" (attendu "<<w<<"x"<<h<<").\n";
        exige(calcule.right==w&&calcule.bottom==h&&int(a.w)==w&&int(a.h)==h,
              "Fenetre aux dimensions clientes exactes de comparaison Mac");
    };
    exige(a.pont.image()&&a.pont.image()->GetWidth()==1100&&a.pont.image()->GetHeight()==690,
          "Photo originale du pont chargée depuis les Ressources du jeu");
    exige(!a.versionPont.empty()&&a.accueil().version==win::versionExecutable(executable()),
           "Le vrai PE Windows fournit la version affichée");
    out<<"Version produit PE : "<<std::string(a.versionPont.begin(),a.versionPont.end())<<".\n";
    redimensionner(1280,720);
    const auto capture=[&](const std::filesystem::path& chemin){
        BITMAPINFO info{};
        auto& i=info.bmiHeader;
        i.biSize=sizeof(i);i.biWidth=a.w;i.biHeight=-static_cast<LONG>(a.h);
        i.biPlanes=1;i.biBitCount=32;i.biCompression=BI_RGB;
        void* pixels=nullptr;
        const auto dc=CreateCompatibleDC(nullptr);
        const auto bm=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixels,nullptr,0);
        if(!dc||!bm||!pixels){
            if(bm)DeleteObject(bm);
            if(dc)DeleteDC(dc);
            throw std::runtime_error("Tampon de capture accueil");
        }
        const auto old=SelectObject(dc,bm);
        SendMessageW(f,WM_PRINTCLIENT,reinterpret_cast<WPARAM>(dc),PRF_CLIENT);
        GdiFlush();
        const auto layout=a.accueil();
        const auto r=layout.carte(a.selection==Infini);
        const auto px=int(std::lround((r.x+1)*layout.sx()));
        const auto py=int(std::lround((r.y+r.h/2)*layout.sy()));
        const auto col=GetPixel(dc,px,py);
        const auto p=layout.photo();
        std::vector<COLORREF> echantillons;
        for(int yi=5;yi<9;++yi)for(int xi=5;xi<8;++xi){
            const auto c=GetPixel(dc,int((p.x+p.w*xi/10.f)*layout.sx()),int((p.y+p.h*yi/10.f)*layout.sy()));
            if(c!=CLR_INVALID&&std::find(echantillons.begin(),echantillons.end(),c)==echantillons.end())echantillons.push_back(c);
        }
        const auto c12=layout.recadrage(1100,690);
        const bool recadre=c12.w>=p.w*layout.sx()-.01f&&c12.h>=p.h*layout.sy()-.01f
            &&std::abs(c12.w/c12.h-1100.f/690.f)<.001f&&std::abs(c12.y-(p.y*layout.sy()+p.h*layout.sy()*.5f-c12.h*.49f))<.001f;
        const bool accent=a.selection==Infini?col==RGB(83,232,218):col==RGB(255,168,97);
        BITMAPFILEHEADER enTete{};
        const DWORD taille=a.w*a.h*4;
        enTete.bfType=0x4d42;enTete.bfOffBits=sizeof(enTete)+sizeof(i);enTete.bfSize=enTete.bfOffBits+taille;
        std::ofstream b(chemin,std::ios::binary);
        b.write(reinterpret_cast<const char*>(&enTete),sizeof(enTete));
        b.write(reinterpret_cast<const char*>(&i),sizeof(i));
        b.write(static_cast<const char*>(pixels),taille);
        SelectObject(dc,old);DeleteObject(bm);DeleteDC(dc);
        exige(bool(b)&&accent,"La carte active est peinte par la vraie fenetre, avec le bon accent");
        exige(echantillons.size()>=8&&recadre,"La photo est réellement peinte et recadrée aux mêmes proportions que le Mac");
    };
    capture(log.parent_path()/L"Accueil-Windows-Voyage.bmp");
    {
        const auto controle=a.boites();
        const auto confirmation=controle.avis(L"Archiver le Voyage terminé et repartir du premier sas ?",L"Recommencer",true);
        exige(confirmation.defaut==IDNO&&confirmation.trouver(IDYES)&&confirmation.trouver(IDNO)&&
            confirmation.capturer(log.parent_path()/L"Verre-Confirmation.bmp")&&
            controle.aide().capturer(log.parent_path()/L"Verre-Aide.bmp")&&
            controle.options(false,true).capturer(log.parent_path()/L"Verre-Options.bmp")&&
            win::verre::Boites{win::LangueAide::Espagnol,true,a.pont.image()}.options(true,false).capturer(
                log.parent_path()/L"Verre-Options-Confort.bmp")&&!a.actif,
            "Panneaux en verre hors ecran et refus par defaut sans lancer de vol");
    }
    SendMessageW(f,WM_KEYDOWN,VK_RIGHT,0);
    exige(a.selection==Infini&&!a.actif,"Fleche droite selectionne Infini sans lancer");
    capture(log.parent_path()/L"Accueil-Windows-Infini.bmp");
    a.point=voyage::Reprise{105,1,43210,3,8712,true};
    SendMessageW(f,WM_KEYDOWN,VK_TAB,0);
    exige(a.focusTitre==win::CibleAccueil::Nouveau&&!a.actif,"Tab sélectionne Nouveau sans lancer une partie");
    SendMessageW(f,WM_KEYDOWN,VK_TAB,0);
    SendMessageW(f,WM_KEYDOWN,VK_TAB,0);
    SendMessageW(f,WM_KEYDOWN,VK_TAB,0);
    exige(a.focusTitre==win::CibleAccueil::Demo&&!a.actif,"Tab atteint la Démo sans confondre les deux vols");
    SendMessageW(f,WM_KEYDOWN,VK_RETURN,0);
    exige(a.presentation&&a.actif,"Entrée sur Démo démarre la démonstration");
    SendMessageW(f,WM_KEYDOWN,VK_ESCAPE,0);
    SendMessageW(f,WM_KEYDOWN,VK_RIGHT,0);
    SendMessageW(f,WM_KEYDOWN,VK_RETURN,0);
    exige(a.actif&&a.jeu.etat().Mode==ERicocheyRunMode::Infinite&&a.jeu.etat().Tick==0&&a.point->section==105,
          "Entree lance le vrai Infini sans modifier la reprise");
    a.actif=false;
    const auto layout=a.accueil();
    const auto v=layout.carte(false),n=layout.nouveau();
    const auto x=[&](int p){return int(std::lround(p*layout.sx()));};
    const auto y=[&](int p){return int(std::lround(p*layout.sy()));};
    exige(layout.cible(x(n.x+n.w/2),y(n.y+n.h/2))==win::CibleAccueil::Nouveau
          &&layout.cible(0,0)==win::CibleAccueil::Aucune,"Zones Nouveau et marge distinctes");
    SendMessageW(f,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(x(v.x+40),y(v.y+65)));
    exige(a.actif&&a.jeu.etat().Stage==105&&a.jeu.etat().Score==43210&&!a.clic&&!a.lancer,
          "Clic sur Voyage reprend au sas 106, sans mouvement ni tir parasite");
    a.actif=false;a.selection=Voyage;
    redimensionner(440,956);
    exige(a.accueil().vertical(),"Une fenetre etroite empile les deux cartes");
    capture(log.parent_path()/L"Accueil-Windows-Portrait-Reprise.bmp");
    a.point.reset();
    capture(log.parent_path()/L"Accueil-Windows-Portrait.bmp");
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    redimensionner(409,606);
    SendMessageW(f,WM_COMMAND,LangueEN,0);
    exige(a.accueil().langue==1,"Le sélecteur menu commande l'accueil anglais");
    capture(log.parent_path()/L"Accueil-Windows-Compact-EN.bmp");
    SendMessageW(f,WM_COMMAND,LangueES,0);
    exige(a.accueil().langue==2,"Le sélecteur menu commande l'accueil espagnol");
    capture(log.parent_path()/L"Accueil-Windows-Compact-ES.bmp");
    SendMessageW(f,WM_COMMAND,LangueFR,0);
    a.point=voyage::Reprise{105,1,43210,3,8712,true};
    const auto compact=a.accueil();
    const auto bouton=compact.nouveau();
    const auto clicNouveau=MAKELPARAM(int((bouton.x+bouton.w*.5f)*compact.sx()),int((bouton.y+bouton.h*.5f)*compact.sy()));
    const auto crochet=SetWindowsHookExW(WH_CBT,repondreNouveauQA,nullptr,GetCurrentThreadId());
    exige(crochet!=nullptr,"Observation du vrai dialogue de confirmation de Nouveau");
    reponseNouveauQA=IDNO;SendMessageW(f,WM_LBUTTONDOWN,MK_LBUTTON,clicNouveau);
    exige(!reponseNouveauQA&&!a.actif&&a.point->section==105,"Annuler Nouveau conserve la reprise sans lancer");
    reponseNouveauQA=IDYES;SendMessageW(f,WM_LBUTTONDOWN,MK_LBUTTON,clicNouveau);
    UnhookWindowsHookEx(crochet);
    exige(!reponseNouveauQA&&a.actif&&a.jeu.etat().Stage==0&&a.jeu.bareme()==ERicocheyBareme::Ferro,
          "Confirmer Nouveau lance seulement ensuite le premier sas FERRO 2");
    // Clé par processus et date de démarrage, jamais le profil du joueur.
    const std::wstring sousCle=std::wstring(Application::cleVitesse)+L"-QA-"+
        std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64());
    struct RetirerCleQA { const std::wstring& cle; ~RetirerCleQA(){RegDeleteKeyW(HKEY_CURRENT_USER,cle.c_str());} } retirer{sousCle};
    a.profilCle=sousCle;
    a.lireCroisiere();
    exige(!a.croisiere,"Profil neuf : croisière standard");
    SendMessageW(f,WM_COMMAND,Croisiere,0);
    Application relue(std::filesystem::path{});
    relue.profilCle=sousCle;relue.lireCroisiere();
    exige(relue.croisiere,"Une nouvelle application relit le profil rapide choisi par le vrai menu");
    SendMessageW(f,WM_COMMAND,Croisiere,0);
    relue.lireCroisiere();
    exige(!relue.croisiere,"Revenir aux 500 reste persistant après relecture");
#endif
    DestroyWindow(f);
    return 0;
}
int essaiCockpit(HINSTANCE programme,bool warp,const std::filesystem::path& log){
    std::ofstream out(log);
    if(!out)throw std::runtime_error("Journal cockpit inaccessible");
    const auto exige=[&](bool ok,const char* preuve){
        out<<(ok?"OK ":"ECHEC ")<<preuve<<'\n';out.flush();
        if(!ok)throw std::runtime_error(preuve);
    };
    Application a(std::filesystem::path{});
    a.tailleCapture=true;
    const auto f=creerFenetre(programme,a);
    a.point=voyage::Reprise{105,1,43210,3,8712,true};
    SendMessageW(f,WM_KEYDOWN,VK_RETURN,0);
    exige(a.actif&&a.jeu.etat().Stage==105,"Entree au pont : vrai Voyage repris au sas 106");
    SetWindowPos(f,nullptr,0,0,800,540,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
    a.rendu=std::make_unique<win::Moteur>(f,warp,ressources());
#ifdef RICOCHEY_FILE_COURTE
    if(warp){
        const auto valeur=a.rendu->latenceWARP();
        out<<"WARP MaximumFrameLatency effectif="<<valeur<<std::endl;
        exige(valeur==1,"File DXGI WARP limitee a une image");
    }else{
        Microsoft::WRL::ComPtr<IDXGIDevice1> dxgi;
        win::verifier(a.rendu->peripheriqueQA()->QueryInterface(IID_PPV_ARGS(&dxgi)),"Lecture DXGI");
        UINT valeur=0;
        win::verifier(dxgi->GetMaximumFrameLatency(&valeur),"Lecture de la limite par defaut");
        const auto id=renduvirages::identifierDXGI(a.rendu->peripheriqueQA(),false);
        out<<"NORMAL "<<id.ligne<<" MaximumFrameLatency effectif="<<valeur<<std::endl;
    }
#endif
    const auto photo=[&](const wchar_t* nom,bool avec){
        a.dessiner(0,avec,false);return a.rendu->couleurs(log.parent_path()/nom);
    };
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    const auto ferruresLumiere=[&](const std::wstring& forme,bool confort){
        if(a.confort!=confort)SendMessageW(f,WM_KEYDOWN,'C',0);
        const auto nom=std::wstring(L"Ferrures-Lumiere-")+forme+(confort?L"-Confort":L"-Normal");
        exige(photo((nom+L"-Actif.bmp").c_str(),true)>100,"Reflets des rails dans la vraie fenêtre");
        a.dessiner(0,true,false,true,false);
        exige(a.rendu->couleurs(log.parent_path()/(nom+L"-Temoin.bmp"))>100,"Même géométrie, illumination historique en témoin");
    };
#endif
    const auto avant=a.jeu.sauvegardeVoyage();
    const auto info=win::cockpitEtat(a.jeu,large(a.jeu.stage().Name),false,false,false,false);
    exige(info.voyage&&info.section==106&&info.cap==1&&info.armure&&info.vies==3&&info.score==43210,
          "Télémétrie du HUD lue depuis la simulation");
    exige(photo(L"Cockpit-Windows-Voyage.bmp",true)>100&&photo(L"Cockpit-Windows-sans-HUD.bmp",false)>100,
          "Même pose de la vraie fenêtre D3D avec et sans HUD");
    SendMessageW(f,WM_KEYDOWN,'C',0);
    exige(a.confort,"Touche C active réellement le mode Confort");
    RECT portrait{0,0,409,606};AdjustWindowRect(&portrait,WS_OVERLAPPEDWINDOW,TRUE);
    SetWindowPos(f,nullptr,0,0,portrait.right-portrait.left,portrait.bottom-portrait.top,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
    exige(a.h>a.w&&photo(L"Cockpit-Windows-Confort.bmp",true)>100&&
                     photo(L"Cockpit-Windows-Confort-sans-HUD.bmp",false)>100,
          "Vraie petite fenêtre portrait avec Confort et HUD");
    exige(a.w==409&&a.h==606&&a.cockpit.compteurComplet(),
          "409x606 : les glyphes complets de 106 / 160 entrent dans la colonne, sans ellipse");
    exige(photo(L"Ferrures-Portrait-Avec.bmp",true)>100,"Ferrures 3D visibles dans le client portrait");
    a.dessiner(0,true,false,false);
    a.rendu->couleurs(log.parent_path()/L"Ferrures-Portrait-Sans.bmp");
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    ferruresLumiere(L"Portrait",false);
    ferruresLumiere(L"Portrait",true);
#endif
    SendMessageW(f,WM_KEYDOWN,'C',0);
    RECT large{0,0,1100,690};AdjustWindowRect(&large,WS_OVERLAPPEDWINDOW,TRUE);
    SetWindowPos(f,nullptr,0,0,large.right-large.left,large.bottom-large.top,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
    exige(a.w==1100&&a.h==690&&photo(L"Ferrures-Paysage-Avec.bmp",true)>100,"Ferrures 3D dans le même client paysage");
    a.dessiner(0,true,false,false);
    a.rendu->couleurs(log.parent_path()/L"Ferrures-Paysage-Sans.bmp");
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    ferruresLumiere(L"Paysage",true);
    ferruresLumiere(L"Paysage",false);
    // Le même pont et le même moteur de rendu qu'en jeu. On ne change
    // que le stimulus visuel, jamais les commandes ni l'état de la bille.
    const auto etatTemoin=a.jeu.sauvegardeVoyage();
    const auto retour=[&](const std::wstring& format,bool confort){
        if(a.confort!=confort)SendMessageW(f,WM_KEYDOWN,'C',0);
        const auto nom=std::wstring(L"Retour-Lumiere-")+format+(confort?L"-Confort":L"-Normal");
        a.effets={};a.jeu.boostVisuelQA(0);
        photo((nom+L"-Repos.bmp").c_str(),true);
        const auto base=a.cadre.vue;
        a.jeu.boostVisuelQA(1);
        photo((nom+L"-Poussee.bmp").c_str(),true);
        const auto pousse=a.cadre.vue;
        exige(confort?(base.projection.z==pousse.projection.z&&base.oeil.z==pousse.oeil.z):
                       (base.projection.z>pousse.projection.z+30&&base.oeil.z<pousse.oeil.z-30),
              "Focale et oeil fixes en Confort, recul de poussée réel en Normal");
        for(int i=1;i<=5;++i){
            a.effets.avancer(1.f/30.f,confort);
            const float x=float(a.jeu.monde().X)-25.f;
            const float z=float(a.jeu.etat().Travel)+980.f;
            a.effets.contact({x,0,z,0},{.4f,.82f,1,1},2,1,i,confort);
            if(i==1)a.effets.bonus(ERicocheyPowerUpKind::Multi);
            a.effets.danger=a.effets.victoire=1.f;
            if(i>=2)photo((nom+L"-Phase-"+std::to_wstring(i)+L".bmp").c_str(),true);
        }
        a.effets={};a.jeu.boostVisuelQA(0);
        exige(a.jeu.sauvegardeVoyage()==etatTemoin,"Aucun changement de la simulation par le stimulus optique");
    };
    retour(L"Paysage",false);retour(L"Paysage",true);
    SetWindowPos(f,nullptr,0,0,portrait.right-portrait.left,portrait.bottom-portrait.top,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
    retour(L"Portrait",false);retour(L"Portrait",true);
    SendMessageW(f,WM_KEYDOWN,'C',0); // rebascule sur Normal avant la suite existante
#endif
    SendMessageW(f,WM_KEYDOWN,'C',0);
    SetWindowPos(f,nullptr,0,0,portrait.right-portrait.left,portrait.bottom-portrait.top,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    using B=ERicocheyPowerUpKind;
    float minCapsule=100.f,maxCapsule=0.f;
    for(unsigned k=0;k<16;++k){
        const auto d=fx::Effets::dureeCapsule(B(k));minCapsule=std::min(d,minCapsule);maxCapsule=std::max(d,maxCapsule);
    }
    exige(minCapsule==9.f&&maxCapsule==13.5f,"16 visions de 9 à 13,5 s, durée indépendante du pouvoir");
    SendMessageW(f,WM_KEYDOWN,'C',0);
    photo(L"Capsule-Windows-Repos.bmp",true);
    a.effets.bonus(B::Fog);a.effets.avancer(6.f,false);
    a.effets.accentArcade(B::Shield);
    exige(a.effets.capsuleActive()&&a.effets.capsuleSon==B::Fog&&a.effets.doseCapsule(false)>.7f&&
          photo(L"Capsule-Windows-Apres-6s.bmp",true)>100,
          "À six secondes, Fog est visible et un accent du Voyage ne l’écrase pas");
    SendMessageW(f,WM_KEYDOWN,'C',0);
    photo(L"Capsule-Windows-Confort.bmp",true);
    a.effets.avancer(4.f,true);
    exige(a.effets.capsuleActive()&&a.effets.doseCapsule(false)>.7f&&a.effets.deformationSon(false)==0.f,
          "À dix secondes la nouvelle queue visuelle reste active, sans queue audio");
    a.effets.avancer(fx::Effets::dureeCapsule(B::Fog)-10.f+1.f/120.f,true);
    exige(!a.effets.capsuleActive()&&a.effets.doseCapsule(false)==0.f&&a.effets.deformationSon(false)==0.f,
          "À la première image après la fin visuelle, la vision est éteinte et le son sec");
    photo(L"Capsule-Windows-Confort-Repos.bmp",true);
    SendMessageW(f,WM_KEYDOWN,'C',0);
    photo(L"Capsule-Windows-Fin.bmp",true);
    SendMessageW(f,WM_KEYDOWN,'C',0);
#endif
    using Phase=consignevoyage::Phase;
    exige(info.phase==Phase::Duel&&!info.passageBoss,"Le boss fermé conseille de viser les modules");
    const wchar_t* langues[]={L"RENVOIE LA BILLE SUR LES MODULES",L"RETURN THE BALL AT THE MODULES",L"DEVUELVE LA BOLA A LOS MÓDULOS"};
    const wchar_t* fichiers[]={L"Cockpit-Aide-FR.bmp",L"Cockpit-Aide-EN.bmp",L"Cockpit-Aide-ES.bmp"};
    for(int k=0;k<3;++k){
        SendMessageW(f,WM_COMMAND,LangueFR+k,0);
        const auto menu=GetSubMenu(GetSubMenu(GetMenu(f),1),3);
        exige(menu&&(GetMenuState(menu,LangueFR+k,MF_BYCOMMAND)&MF_CHECKED)!=0&&
              photo(fichiers[k],true)>100&&a.cockpit.aideComplete()&&a.cockpit.aideAffichee()==langues[k],
              "Menu réel change la langue; aide du boss rendue en entier");
    }
    const auto phases=[&](consignevoyage::Etat e,Phase p){return consignevoyage::lire(e)==p;};
    exige(phases({false,true,false,false,false,0,0,0},Phase::Viser)&&
          phases({false,true,false,false,false,0,1,0},Phase::Renvoyer)&&
          phases({false,true,false,false,false,6,1,0},Phase::SasInitial)&&
          phases({false,true,true,false,false,6,1,0},Phase::Avancer)&&
          phases({true,false,false,true,false,4,1,4},Phase::Relancer)&&
          phases({false,false,false,true,false,4,1,4},Phase::SasBossOuvre)&&
          phases({false,false,false,true,true,4,1,4},Phase::Avancer),
          "Règles partagées : retour, service, sas réellement franchissable");
    SendMessageW(f,WM_COMMAND,LangueFR,0);
    SendMessageW(f,WM_KEYDOWN,VK_ESCAPE,0);
    exige(a.pause&&photo(L"Cockpit-Windows-Pause.bmp",true)>100,"Échap met en pause et peint le bandeau");
#ifdef RICOCHEY_VOYAGE_VIRAGE
    // Isoler le rendu des deux bilans sans simuler 160 sections ni modifier la partie.
    for(const bool victoire:{false,true}){
        auto modele=info;
        modele.portrait=a.h>a.w;modele.largeurVue=a.w;modele.hauteurVue=a.h;
        modele.termine=victoire;modele.vies=victoire?1:0;modele.armure=false;
        modele.nbSceaux=0;modele.section=victoire?160:106;
        for(auto langue:{win::LangueAide::Anglais,win::LangueAide::Espagnol,win::LangueAide::Francais}){
            modele.langue=langue;
            exige(a.cockpit.tracer(modele)&&a.cockpit.aideComplete(),"Bilan simulé lisible et sans ellipse");
        }
        a.rendu->chargerCockpit(a.cockpit.largeur(),a.cockpit.hauteur(),a.cockpit.octets());
        a.rendu->rendre(a.cadre,true,true,true,false);
        exige(a.rendu->couleurs(log.parent_path()/(victoire?L"Verre-Victoire.bmp":L"Verre-Fin.bmp"))>100,
              "Bilan simulé affiché sur la scène 3D");
    }
    a.cockpit.invalider();
#endif
    exige(a.jeu.sauvegardeVoyage()==avant,"Le rendu et le redimensionnement sont sans effet sur la progression");
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    // Repartir du vrai Pont et ouvrir le Voyage comme le joueur.
    a.revenirTitre();a.point.reset();a.selection=Voyage;
    if(a.confort)SendMessageW(f,WM_KEYDOWN,'C',0);
    SetWindowPos(f,nullptr,0,0,large.right-large.left,large.bottom-large.top,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
    SendMessageW(f,WM_KEYDOWN,VK_RETURN,0);
    exige(a.actif&&a.jeu.voyageLong(),"Entrée réelle depuis le pupitre avant banc de l'onde");
    a.rendu=std::make_unique<win::Moteur>(f,warp,ressources());
    fx::Effets trace;
    std::optional<fx::Effets::Front> frontReel;
    for(int tick=0;tick<2400&&!a.jeu.perdu()&&!frontReel;++tick){
        auto in=a.jeu.pilote();in.bBoost=false;
        if(a.jeu.etat().bBallStuck){in.bLaunch=true;in.bAdvance=false;}
        a.jeu.pas(in);trace.pas(a.jeu,{.4f,.82f,1,1},false);
        for(const auto& e:a.jeu.evenements()){
            if(e.Type!=ERicocheySimEvent::WallBounce||!e.Aux)continue;
            const auto q=fx::Effets::impactParoi(e,a.jeu.etat().Travel,a.jeu.monde());
            const auto profondeur=q.z-a.jeu.vueSecurisee().z;
            if(profondeur<250||profondeur>2400)continue;
            for(const auto& front:trace.fronts){
                if(front.age==0.f&&std::abs(front.origine.x-q.x)<.01f&&std::abs(front.origine.y-q.y)<.01f&&
                   std::abs(front.origine.z-q.z)<.01f){frontReel=front;break;}
            }
        }
    }
    exige(frontReel.has_value(),"Vrai WallBounce de bille ancré au point de contact");
    const auto q=frontReel->origine;
    out<<"Onde Win32 depuis le Voyage : tick "<<a.jeu.etat().Tick<<" origine ("<<q.x<<","<<q.y<<","<<q.z<<").\n";
    const auto immobile=a.jeu.sauvegardeVoyage();
    const auto photoOnde=[&](const wchar_t* nom){exige(photo(nom,true)>100,"Capture WARP du vrai contact");};
    a.effets={};
    photoOnde(L"Onde-Reelle-Temoin.bmp");
    a.effets.fronts[0]=*frontReel;
    a.effets.avancer(.085f*1.18f,false);
    photoOnde(L"Onde-Reelle-Proche.bmp");
    a.effets.avancer((.46f-.085f)*1.18f,false);
    photoOnde(L"Onde-Reelle-Large.bmp");
    a.effets.avancer(1.18f,false);
    photoOnde(L"Onde-Reelle-Fin.bmp");
    SendMessageW(f,WM_KEYDOWN,'C',0);
    a.effets={};
    photoOnde(L"Onde-Reelle-Confort-Temoin.bmp");
    a.effets.fronts[0]=*frontReel;
    a.effets.avancer(.46f*1.18f,false);
    photoOnde(L"Onde-Reelle-Confort-Active.bmp");
    exige(a.jeu.sauvegardeVoyage()==immobile,"L'onde conserve raquette, progression et état de simulation");
    a.revenirTitre();a.point.reset();a.selection=Voyage;
    SendMessageW(f,WM_KEYDOWN,VK_RETURN,0);
    exige(a.actif&&a.jeu.voyageLong(),"Le banc caméra utilise le vrai chemin Win32 du pont");
    a.effets={};
    a.rendu=std::make_unique<win::Moteur>(f,warp,ressources());
    // On injecte uniquement un secteur-test caisse/sas dans ce client
    // QA ; la trajectoire est pilotée à 120 Hz, pas imposée par une pose.
    unsigned photos=0;
    const auto coques=coquetest::verifier(a.jeu,[&](FVector2D dim,bool calme,Partie::PointVue oeil,int image){
        if(int(a.w)!=int(dim.X)||int(a.h)!=int(dim.Y)){
            RECT cadre{0,0,int(dim.X),int(dim.Y)};AdjustWindowRect(&cadre,WS_OVERLAPPEDWINDOW,TRUE);
            SetWindowPos(f,nullptr,0,0,cadre.right-cadre.left,cadre.bottom-cadre.top,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
        }
        if(a.confort!=calme)SendMessageW(f,WM_KEYDOWN,'C',0);
        const auto nom=std::wstring(L"Coque-Windows-")+(dim.X>dim.Y?L"Paysage":L"Compact")+
                       (calme?L"-Confort-":L"-Normal-")+std::to_wstring(image)+L".bmp";
        if(photo(nom.c_str(),false)<=500)return false;
        const auto v=a.cadre.vue.oeil;
        ++photos;
        return std::abs(v.x-oeil.x)<.001f&&std::abs(v.y-oeil.y)<.001f&&std::abs(v.z-oeil.z)<.001f;
    });
    exige(coques&&photos==12,"0 pénétration entre les positions de caméra et matrice réelle WARP identique aux positions sûres");
    out<<"Caisse/sas : "<<photos<<" images WARP, œil de rendu comparé à la simulation caméra, paysage et compact.\n";
    for(const bool compact:{false,true}){
        const int W=compact?440:1100,H=compact?680:690;
        RECT client{0,0,W,H};AdjustWindowRect(&client,WS_OVERLAPPEDWINDOW,TRUE);
        SetWindowPos(f,nullptr,0,0,client.right-client.left,client.bottom-client.top,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
        for(const bool lent:{false,true}){
            a.revenirTitre();a.point.reset();a.selection=Voyage;
            if(a.confort)SendMessageW(f,WM_KEYDOWN,'C',0);
            SendMessageW(f,WM_KEYDOWN,VK_RETURN,0);
            exige(a.actif&&a.jeu.voyageLong(),"Le vrai Voyage client précède la capsule de la recette");
            a.rendu=std::make_unique<win::Moteur>(f,warp,ressources());
            auto secteur=a.jeu.stage();
            secteur.PowerUps.Reset();
            FRicocheyPowerUpData objet;objet.Id="vision-volume-qa";objet.Kind=lent?"slow":"bigger";objet.Z=230.f;
            secteur.PowerUps.Add(objet);a.jeu.sectionCoqueQA(secteur);
            a.jeu.poseQA(231.f,785.f,0,90.f);
            a.jeu.pas({});
            const auto type=lent?ERicocheyPowerUpKind::Slow:ERicocheyPowerUpKind::Bigger;
            bool collecte=false;
            for(const auto& e:a.jeu.evenements())if(e.Type==ERicocheySimEvent::PowerUp&&e.Aux==int(type))collecte=true;
            a.effets={};a.effets.pas(a.jeu,{.4f,.82f,1,1},false);
            exige(collecte&&a.effets.capsuleActive(),"PowerUp natif obtenu au contact dans ce Voyage");
            const auto etatCapsule=a.jeu.sauvegardeVoyage();
            const auto nom=std::wstring(L"Transe-")+(compact?L"Compact-":L"Paysage-")+(lent?L"Slow-":L"Bigger-");
            const auto captureVolume=[&](const wchar_t* phase,bool teinte=true){
                a.dessiner(0,false,false,true,true,teinte,true,false);
                exige(a.rendu->couleurs(log.parent_path()/(nom+phase+L".bmp"))>500,"Capture WARP même état, même raquette");
            };
            const auto collecteReelle=a.effets;
            // Comparer le volume, pas le flash direct de la collecte qui
            // teinte temporairement la raquette. Garder identité, profil
            // et état du jeu exacts, seuls les FX isolés varient.
            auto initial=fx::Effets{};
            initial.commencerVision(collecteReelle.capsuleSon,collecteReelle.visionRamassee);
            a.effets={};
            captureVolume(L"Temoin");
            const auto camera=a.cadre.vue;
            a.effets=initial;
            a.effets.avancer(1.6f,false);
            captureVolume(L"Volume",false);
            captureVolume(L"Teinte");
            const auto vive=a.cadre.vue;
            exige(std::abs(vive.oeil.x-camera.oeil.x)+std::abs(vive.oeil.y-camera.oeil.y)+
                   std::abs(vive.oeil.z-camera.oeil.z)<.001f&&vive.projection.z==camera.projection.z,
                   "Le volume ne modifie pas l'oeil ni la focale");
            a.effets.avancer(15.f,false);captureVolume(L"Fin");
            SendMessageW(f,WM_KEYDOWN,'C',0);
            a.effets={};captureVolume(L"Confort-Temoin");
            a.effets=initial;a.effets.avancer(1.6f,true);captureVolume(L"Confort-Actif");
            exige(a.jeu.sauvegardeVoyage()==etatCapsule,"Capture optique sans changement de jeu");
        }
    }
    for(const bool compact:{false,true}){
        a.revenirTitre();a.selection=Voyage;
        if(a.confort)SendMessageW(f,WM_KEYDOWN,'C',0);
        const int W=compact?440:1100,H=compact?680:690;
        RECT client{0,0,W,H};AdjustWindowRect(&client,WS_OVERLAPPEDWINDOW,TRUE);
        SetWindowPos(f,nullptr,0,0,client.right-client.left,client.bottom-client.top,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
        a.point=voyage::Reprise{11,0,0,5,0,false};
        SendMessageW(f,WM_KEYDOWN,VK_RETURN,0);
        exige(a.actif&&a.jeu.etat().Stage==11&&a.jeu.voyageLong(),"Le vrai Pont reprend au niveau 12 pour le Conte");
        a.rendu=std::make_unique<win::Moteur>(f,warp,ressources());
        const auto& objets=a.jeu.stage().PowerUps;
        const auto choix=std::find_if(objets.begin(),objets.end(),[](const auto& b){return b.Kind=="glue";});
        exige(choix!=objets.end(),"Conte : le vrai Glue authored appartient à ce niveau");
        const auto demi=a.jeu.monde();
        const auto r=a.jeu.demiRaquette();
        FRicocheyInputFrame in{};in.bPaddleAbsolute=true;
        in.PaddleX=std::clamp(choix->X/std::max(40.f,float(demi.X)-r),-1.f,1.f);
        in.PaddleY=std::clamp(-choix->Y/std::max(40.f,float(demi.Y)-r),-1.f,1.f);
        a.jeu.poseQA(choix->Z+2.f,500.f,0,90.f);
        a.jeu.pas(in);a.effets={};a.effets.pas(a.jeu,{.4f,.82f,1,1},false);
        exige(a.effets.capsuleActive()&&a.effets.capsuleSon==ERicocheyPowerUpKind::Glue,"Collecte Glue réelle sans ajouter d'objet au niveau");
        const auto memoire=a.jeu.trajectoireQA();
        fx::Effets reserve;
        reserve.commencerVision(a.effets.capsuleSon,a.effets.visionRamassee);
        a.effets={};
        const auto nom=std::wstring(L"Conte-")+(compact?L"Compact-":L"Paysage-");
        const auto captureConte=[&](const wchar_t* phase,bool actif){
            a.dessiner(0,false,false,true,true,true,true,false,false);
            const auto n=a.rendu->archesDessinees();
            exige((n>0)==actif&&a.rendu->couleurs(log.parent_path()/(nom+phase+L".bmp"))>500,
                  "Arches réellement dessinées seulement en phase active du Conte");
            if(actif)out<<"Conte WARP "<<W<<"x"<<H<<": "<<n<<" arches au sas, collecte authored.\n";
        };
        captureConte(L"Temoin",false);
        a.effets=reserve;
        a.effets.avancer(1.6f,false);captureConte(L"Actif",true);
        const auto observerForte=[&](const wchar_t* phase,bool forte,bool refracter){
            a.dessiner(0,false,false,true,true,true,true,refracter,forte);
            const auto image=std::wstring(L"TranseForte-Conte-")+(compact?L"Compact-":L"Paysage-")+phase+L".bmp";
            exige(a.rendu->couleurs(log.parent_path()/image)>500,
                  "La transe forte et son témoin partagent la même vue Direct3D");
        };
        const auto vue=a.cadre.vue;
        observerForte(L"Peau-Temoin",false,false);observerForte(L"Peau-Forte",true,false);
        observerForte(L"Refraction-Temoin",false,true);observerForte(L"Refraction-Forte",true,true);
        const auto fort=a.cadre.vue;
        exige(vue.oeil.x==fort.oeil.x&&vue.oeil.y==fort.oeil.y&&vue.oeil.z==fort.oeil.z&&vue.projection.z==fort.projection.z,
              "Renforcer les parois ne déplace ni la caméra ni le champ");

        a.effets.avancer(15.f,false);captureConte(L"Fin",false);
        SendMessageW(f,WM_KEYDOWN,'C',0);
        a.effets={};captureConte(L"Confort-Temoin",false);
        a.effets=reserve;
        a.effets.avancer(1.6f,true);captureConte(L"Confort-Actif",false);
        observerForte(L"Confort-Temoin",false,true);observerForte(L"Confort-Forte",true,true);
        exige(a.jeu.trajectoireQA()==memoire,"Le Conte ne change pas la physique ni la trajectoire");
    }
    for(const bool compact:{false,true}){
        a.revenirTitre();a.selection=Voyage;
        if(a.confort)SendMessageW(f,WM_KEYDOWN,'C',0);
        const int W=compact?440:1100,H=compact?680:690;
        RECT client{0,0,W,H};AdjustWindowRect(&client,WS_OVERLAPPEDWINDOW,TRUE);
        SetWindowPos(f,nullptr,0,0,client.right-client.left,client.bottom-client.top,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
        a.point=voyage::Reprise{12,0,0,5,0,false};
        SendMessageW(f,WM_KEYDOWN,VK_RETURN,0);
        exige(a.actif&&a.jeu.etat().Stage==12&&a.jeu.voyageLong(),"Le Pont reprend le vrai secteur Fog du Voyage");
        a.rendu=std::make_unique<win::Moteur>(f,warp,ressources());
        const auto& objets=a.jeu.stage().PowerUps;
        const auto fog=std::find_if(objets.begin(),objets.end(),[](const auto& b){return b.Id=="l12_p00"&&b.Kind=="fog";});
        exige(fog!=objets.end(),"Le Fog signé du Voyage appartient à ce secteur");
        const auto demi=a.jeu.monde();
        const auto r=a.jeu.demiRaquette();
        FRicocheyInputFrame in{};in.bPaddleAbsolute=true;
        in.PaddleX=std::clamp(fog->X/std::max(40.f,float(demi.X)-r),-1.f,1.f);
        in.PaddleY=std::clamp(-fog->Y/std::max(40.f,float(demi.Y)-r),-1.f,1.f);
        a.jeu.poseQA(fog->Z+2.f,500.f,0,90.f);
        a.jeu.pas(in);a.effets={};a.effets.pas(a.jeu,{.4f,.82f,1,1},false);
        exige(a.effets.capsuleActive()&&a.effets.capsuleSon==ERicocheyPowerUpKind::Fog,"Collecte Fog réelle sans ajouter d'objet au niveau");
        const auto memoire=a.jeu.trajectoireQA();
        fx::Effets reserve;
        reserve.commencerVision(a.effets.capsuleSon,a.effets.visionRamassee);
        a.effets={};
        const auto nom=std::wstring(L"Prisme-")+(compact?L"Compact-":L"Paysage-");
        const auto capturePrisme=[&](const wchar_t* phase,bool actif){
            a.dessiner(0,false,false,true,true,true,true,false,false);
            const auto n=a.rendu->veinesDessinees();
            exige((n>0)==actif&&n<=prismefractal::limite&&
                  a.rendu->couleurs(log.parent_path()/(nom+phase+L".bmp"))>500,
                  "Veines bornées et réellement dessinées seulement pendant Fog");
            if(actif)out<<"Prisme WARP "<<W<<"x"<<H<<": "<<n<<" veines (600 triangles chacune), Fog authored.\n";
        };
        capturePrisme(L"Temoin",false);
        a.effets=reserve;
        a.effets.avancer(1.6f,false);capturePrisme(L"Actif",true);
        const auto observerForte=[&](const wchar_t* phase,bool forte,bool refracter){
            a.dessiner(0,false,false,true,true,true,true,refracter,forte);
            const auto image=std::wstring(L"TranseForte-Brume-")+(compact?L"Compact-":L"Paysage-")+phase+L".bmp";
            exige(a.rendu->couleurs(log.parent_path()/image)>500,
                  "La transe forte et son témoin partagent la même vue Direct3D");
        };
        const auto vue=a.cadre.vue;
        observerForte(L"Peau-Temoin",false,false);observerForte(L"Peau-Forte",true,false);
        observerForte(L"Refraction-Temoin",false,true);observerForte(L"Refraction-Forte",true,true);
        const auto fort=a.cadre.vue;
        exige(vue.oeil.x==fort.oeil.x&&vue.oeil.y==fort.oeil.y&&vue.oeil.z==fort.oeil.z&&vue.projection.z==fort.projection.z,
              "Renforcer les parois ne déplace ni la caméra ni le champ");

        a.effets.avancer(15.f,false);capturePrisme(L"Fin",false);
        SendMessageW(f,WM_KEYDOWN,'C',0);
        a.effets={};capturePrisme(L"Confort-Temoin",false);
        a.effets=reserve;
        a.effets.avancer(1.6f,true);capturePrisme(L"Confort-Actif",false);
        observerForte(L"Confort-Temoin",false,true);observerForte(L"Confort-Forte",true,true);
        exige(a.jeu.trajectoireQA()==memoire,"Le Prisme ne change pas la physique ni la trajectoire");
    }
    for(const bool compact:{false,true})for(const int sens:{-1,1}){
        using B=ERicocheyPowerUpKind;
        const auto type=sens<0?B::RealiteRouge:B::RealiteBleue;
        a.revenirTitre();a.selection=Voyage;
        if(a.confort)SendMessageW(f,WM_KEYDOWN,'C',0);
        const int W=compact?440:1100,H=compact?680:690;
        RECT client{0,0,W,H};AdjustWindowRect(&client,WS_OVERLAPPEDWINDOW,TRUE);
        SetWindowPos(f,nullptr,0,0,client.right-client.left,client.bottom-client.top,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
        a.point=voyage::Reprise{74,0,0,5,0,false};
        SendMessageW(f,WM_KEYDOWN,VK_RETURN,0);
        exige(a.actif&&a.jeu.etat().Stage==74&&a.jeu.voyageLong(),"Le vrai Pont reprend au choix de la section 75");
        a.rendu=std::make_unique<win::Moteur>(f,warp,ressources());
        const auto& objets=a.jeu.stage().PowerUps;
        exige(objets.Num()==4&&objets[2].Kind=="realite-rouge"&&objets[3].Kind=="realite-bleue",
              "Deux choix authorés, disponibles côte à côte avant la collecte");
        const auto z=objets[2].Z;
        a.jeu.poseQA(z+1.f,60,1000,25);
        a.effets={};
        int prises=0;
        for(int i=0;i<120;++i){
            FRicocheyInputFrame in{};in.bPaddleAbsolute=true;
            const auto demi=a.jeu.monde();
            in.PaddleX=(i<60?1.f:-1.f)*sens*208.f/demi.X;
            in.PaddleY=34.f/demi.Y;
            a.jeu.pas(in);
            for(const auto& e:a.jeu.evenements())if(e.Type==ERicocheySimEvent::PowerUp)++prises;
            a.effets.pas(a.jeu,{.4f,.82f,1,1},false);
        }
        exige(prises==1&&a.jeu.pris(2)&&a.jeu.pris(3)&&a.effets.capsuleActive()&&a.effets.capsuleSon==type,
              "Le côté choisi disparaît avec son alternative jamais prise");
        const auto memoire=a.jeu.trajectoireQA();
        fx::Effets reserve;reserve.commencerVision(a.effets.capsuleSon,a.effets.visionRamassee);
        const auto nom=std::wstring(L"Choix-")+(compact?L"Compact-":L"Paysage-")+(sens<0?L"Rouge-":L"Bleu-");
        const auto captureChoix=[&](const wchar_t* phase,bool teinte=true){
            a.dessiner(0,false,false,true,true,teinte,false,false);
            exige(a.rendu->archesDessinees()==0&&
                  a.rendu->couleurs(log.parent_path()/(nom+phase+L".bmp"))>500,
                  "Ni arche Glue, ni capture vide dans ce choix");
        };
        a.effets={};captureChoix(L"Temoin");
        a.effets=reserve;a.effets.avancer(1.6f,false);
        captureChoix(L"Volume",false);captureChoix(L"Vision");
        if(type==B::RealiteBleue){
            for(bool gravure:{false,true}){
                a.dessiner(0,false,false,true,true,true,false,false,true,true,gravure);
                const auto image=nom+(gravure?L"Gravure-Active.bmp":L"Gravure-Temoin.bmp");
                exige(a.rendu->couleurs(log.parent_path()/image)>500,"Gravure et témoin au même vrai choix bleu");
            }
        }
        const auto comparerOeil=[&](bool actif){
            a.dessiner(0,false,false,true,true,true,actif,false);
            const auto traits=a.rendu->traitsOeilDessines();
            exige(traits==(actif&&type==B::RealiteBleue?oeilsas::Maximum:0u),
                  "Œil de 20 traits uniquement dans un vrai sas du choix bleu");
            const auto image=std::wstring(L"Oeil-Sas-")+(compact?L"Compact-":L"Paysage-")+
                             (actif?L"Actif.bmp":L"Temoin.bmp");
            if(type==B::RealiteBleue)
                exige(a.rendu->couleurs(log.parent_path()/image)>500,"Œil et témoin pris au même pas");
        };
        comparerOeil(false);comparerOeil(true);
        a.effets.avancer(15.f,false);captureChoix(L"Fin");
        SendMessageW(f,WM_KEYDOWN,'C',0);
        a.effets={};captureChoix(L"Confort-Temoin");
        a.effets=reserve;a.effets.avancer(1.6f,true);captureChoix(L"Confort-Actif");
        a.dessiner(0,false,false);
        exige(a.rendu->traitsOeilDessines()==0,"Le choix bleu ne laisse pas de symbole en Confort");
        exige(a.jeu.trajectoireQA()==memoire,"Les deux visions de réalité laissent la trajectoire intacte");
        if(type==B::RealiteBleue){
            SendMessageW(f,WM_KEYDOWN,'C',0);
            a.effets=reserve;a.effets.avancer(1.6f,false);
            const auto panneau=a.jeu.stage().Gates[0].Z;
            win::Refraction zones;
            // Une vraie ouverture mise près du bord de la réserve optique,
            // sans injecter de porte ou de forme dans le niveau publié.
            for(float avant:{475.f,360.f,265.f,185.f}){
                const float distance=panneau-avant;
                a.jeu.poseQA(distance,distance+150.f,0,25.f);
                // Le masque doit partager la perspective effectivement envoyée
                // au GPU (la focale portrait et le suivi de l'œil compris).
                a.dessiner(0,false,false,true,true,true,false,false);
                zones=win::refraction(a.cadre,a.jeu,a.effets,false);
                if(zones.sas[0].z>0.f&&zones.profil.w>0.f&&zones.cadres[0].z>0.f)break;
            }
            exige(zones.sas[0].z>0.f&&zones.profil.w>0.f&&zones.cadres[0].z>0.f,
                  "Masques réels du sas, de la bille et du cadre simultanément présents");
            const auto nom=std::wstring(L"Refraction-")+(compact?L"Compact-":L"Paysage-");
            const auto capture=[&](const wchar_t* phase,bool active){
                a.dessiner(0,false,false,true,true,true,false,active);
                exige(a.rendu->couleurs(log.parent_path()/(nom+phase+L".bmp"))>500,
                      "Pixels Direct3D de réfraction au même pas figé");
            };
            const auto stable=a.jeu.trajectoireQA();
            capture(L"Volume-seul",false);
            const auto camRefraction=a.cadre.vue;
            capture(L"Actif",true);
            exige(std::memcmp(&camRefraction,&a.cadre.vue,sizeof camRefraction)==0,
                  "Masques Réfraction : projection GPU identique entre volume et actif");
            zones=win::refraction(a.cadre,a.jeu,a.effets,false);
            exige(zones.sas[0].z>0.f&&zones.profil.w>0.f&&zones.cadres[0].z>0.f,
                  "Le vrai rendu conserve le sas, la bille et le cadre");
            out<<"Référence GPU Réfraction : focale de base "<<a.jeu.focale(false)
               <<" ; focale réellement dessinée "<<camRefraction.projection.z<<".\n";
            std::ofstream regions(log.parent_path()/(nom+L"Masques.txt"));
            exige(regions.good(),"Masques projetés du vrai rendu écrits");
            const auto noter=[&](const char* genre,const scene::V& p){
                if(p.z>0.f)regions<<genre<<' '<<p.x<<' '<<p.y<<' '<<p.z<<' '<<p.w<<'\n';
            };
            for(const auto& p:zones.billes)noter("bille",p);
            for(const auto& p:zones.cadres)noter("cadre",p);
            for(const auto& p:zones.sas)noter("sas",p);
            SendMessageW(f,WM_KEYDOWN,'C',0);
            capture(L"Confort-Temoin",false);capture(L"Confort-Actif",true);
            exige(a.jeu.trajectoireQA()==stable,"Le passage couleur ne touche ni caméra ni physique");
        }
    }
    for(const bool compact:{false,true}){
        a.revenirTitre();a.point.reset();a.selection=Voyage;
        if(a.confort)SendMessageW(f,WM_KEYDOWN,'C',0);
        const int W=compact?440:1100,H=compact?680:690;
        RECT client{0,0,W,H};AdjustWindowRect(&client,WS_OVERLAPPEDWINDOW,TRUE);
        SetWindowPos(f,nullptr,0,0,client.right-client.left,client.bottom-client.top,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
        SendMessageW(f,WM_KEYDOWN,VK_RETURN,0);
        exige(a.actif&&a.jeu.voyageLong(),"Le banc commun des objets utilise le vrai Pont Win32");
        a.rendu=std::make_unique<win::Moteur>(f,warp,ressources());a.effets={};
        auto exercice=a.jeu.stage();
        exercice.Gates.Reset();exercice.Obstacles.Reset();exercice.Magnets.Reset();exercice.PowerUps.Reset();
        const char* genres[]={"life","bigger","glue","fog","shield"};
        for(int k=0;k<5;++k){
            FRicocheyPowerUpData objet;
            objet.Id=FString::Printf("loot-qa-%d",k);objet.Kind=genres[k];
            objet.X=(k%3-1)*155.f;objet.Y=k<3?-104.f:71.f;objet.Z=835.f;
            exercice.PowerUps.Add(objet);
        }
        FRicocheyPowerUpData prise;
        prise.Id="loot-qa-limite";prise.Kind="bigger";prise.Z=3.f;exercice.PowerUps.Add(prise);
        a.jeu.sectionCoqueQA(exercice);a.jeu.fenetre(float(W),float(H));a.jeu.poseQA(8,42,2500,25);
        FRicocheyInputFrame in{};in.bPaddleAbsolute=true;
        a.jeu.pas(in);exige(a.jeu.pris(5),"Collecte réelle, à sa règle habituelle");
        for(int k=0;k<5;++k)exige(!a.jeu.pris(k),"Bonus témoin collecté trop tôt");
        a.jeu.poseQA(290,780,1000,25);
        const auto trajectoire=a.jeu.trajectoireQA();
        for(const bool temoin:{true,false}){
            loot::temoin=temoin;
            a.dessiner(0,false,false);
            std::array<int,loot::Nombre> compte{};
            int objets=0;
            // Le décor de la salle suivante est déjà soumis au rendu.
            // Le seul catalogue d'essai est le sas courant, pas son aperçu.
            for(const auto& o:a.cadre.objets)if(o.secteur==0&&int(o.pose.centre.w)==scene::Bonus){
                const int i=int(o.pose.matiere.z)-1;
                if(i>=0&&i<loot::Nombre)++compte[i];
                ++objets;
            }
            exige(objets==5,"Cinq objets du sas courant rendus dans la vraie scène WARP");
            if(!temoin)for(int n:compte)exige(n==1,"Chaque silhouette partagée a été dessinée");
            const auto nom=std::wstring(L"Objets-")+(compact?L"Compact-":L"Paysage-")+(temoin?L"Temoin.bmp":L"Cinq.bmp");
            exige(a.rendu->couleurs(log.parent_path()/nom)>500,"Cinq objets, rendu Direct3D non vide");
        }
        loot::temoin=false;
        std::array<scene::V,16> tailles43{};
        std::array<scene::V,16> centres43{};
        std::array<scene::Forme,16> formes43{};
        for(const bool ancien:{true,false}){
            loot::temoinV43=ancien;
            a.dessiner(0,false,false);
            unsigned mesurees=0;
            for(const auto& o:a.cadre.objets)if(o.secteur==0&&int(o.pose.centre.w)==scene::Bonus){
                const auto type=unsigned(o.pose.matiere.y);
                exige(type<tailles43.size(),"Type de loot du banc visuel connu");
                auto& d=tailles43[type];
                const auto& c=o.pose.centre;
                if(ancien){d=o.pose.taille;centres43[type]=c;formes43[type]=o.forme;}
                else exige(d.x>0.f&&d.y>0.f&&d.z>0.f&&formes43[type]==o.forme&&
                           centres43[type].x==c.x&&centres43[type].y==c.y&&centres43[type].z==c.z&&
                           std::abs(o.pose.taille.x/d.x-.59f/.82f)<.00001f&&
                           std::abs(o.pose.taille.y/d.y-.59f/.82f)<.00001f&&
                           std::abs(o.pose.taille.z/d.z-.59f/.82f)<.00001f,
                           "Taille seule réduite, type et centre immobiles dans les trois axes");
                ++mesurees;
            }
            exige(mesurees==5,"Cinq tailles mesurées dans le même sas");
            const auto nom=std::wstring(L"Objets-Taille-")+(compact?L"Compact-":L"Paysage-")+
                           (ancien?L"V43.bmp":L"V59.bmp");
            exige(a.rendu->couleurs(log.parent_path()/nom)>500,"Taille précédente et réduite visibles dans la même pose");
        }
        loot::temoinV43=false;
        exige(a.jeu.trajectoireQA()==trajectoire,"Maillage des bonus sans effet sur la simulation");
    }
    for(const bool compact:{false,true}){
        a.revenirTitre();a.selection=Voyage;
        if(a.confort)SendMessageW(f,WM_KEYDOWN,'C',0);
        const int W=compact?440:1100,H=compact?680:690;
        RECT client{0,0,W,H};AdjustWindowRect(&client,WS_OVERLAPPEDWINDOW,TRUE);
        SetWindowPos(f,nullptr,0,0,client.right-client.left,client.bottom-client.top,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
        Partie repere;
        exige(repere.demarrerVoyage(1),"La vraie Chambre de résonance est disponible");
        a.point=repere.sauvegardeVoyage();
        SendMessageW(f,WM_KEYDOWN,VK_RETURN,0);
        exige(a.actif&&a.jeu.voyageLong(),"Le Pont reprend la vraie Chambre de résonance");
        a.rendu=std::make_unique<win::Moteur>(f,warp,ressources());
        const auto& objets=a.jeu.stage().PowerUps;
        const auto dub=std::find_if(objets.begin(),objets.end(),[](const auto& b){return b.Id=="capsule-ganja"&&b.Kind=="ganja";});
        exige(dub!=objets.end(),"Vraie capsule de la Chambre, pas d'injection");
        const auto position=dub->Z+1.f;
        a.jeu.poseQA(position,42,1000,25);
        a.effets={};
        for(int i=0;i<120&&!a.effets.capsuleActive();++i){
            FRicocheyInputFrame in{};in.bPaddleAbsolute=true;
            const auto demi=a.jeu.monde();
            if(i>0){in.PaddleX=dub->X/demi.X;in.PaddleY=-dub->Y/demi.Y;}
            a.jeu.pas(in);a.effets.pas(a.jeu,{.4f,.82f,1,1},false);
        }
        exige(a.effets.capsuleActive()&&a.effets.capsuleSon==ERicocheyPowerUpKind::Ganja,
              "Le vrai PowerUp Ganja précède le relief Dub");
        fx::Effets reserve;reserve.commencerVision(a.effets.capsuleSon,a.effets.visionRamassee);
        const auto fmt=std::wstring(compact?L"Compact-":L"Paysage-");
        const auto capture=[&](const std::wstring& prefixe,const wchar_t* phase,bool refraction,bool vert){
            a.dessiner(0,false,false,true,true,true,true,refraction,true,vert);
            exige(a.rendu->veinesDessinees()==0&&a.rendu->archesDessinees()==0,
                  "Dub ne réutilise ni la géométrie Fog ni le Conte");
            exige(a.rendu->couleurs(log.parent_path()/(prefixe+fmt+phase+L".bmp"))>500,
                  "Capture Dub native non vide");
        };
        a.effets={};capture(L"DubVisuel-",L"Repos",false,true);
        const auto trajectoire=a.jeu.trajectoireQA();
        a.effets=reserve;a.effets.avancer(1.6f,false);
        capture(L"DubVisuel-",L"Temoin",false,false);capture(L"DubVisuel-",L"Vert",false,true);
        a.effets=reserve;a.effets.avancer(4.2f,false);
        capture(L"DubVisuel-",L"Phase",false,true);
        a.effets.avancer(15.f,false);capture(L"DubVisuel-",L"Fin",false,true);
        exige(a.jeu.trajectoireQA()==trajectoire,"Les nappes ne déplacent pas bille ni portes");
        // Prouver la lecture des vrais masques, près d'un sas de cette
        // même Chambre, sans ajouter ni changer une ouverture du niveau.
        a.effets=reserve;a.effets.avancer(1.6f,false);
        win::Refraction zones;
        for(const auto& porte:a.jeu.stage().Gates){
            for(float avant:{475.f,360.f,265.f,185.f,125.f}){
                const float distance=porte.Z-avant;
                if(distance<=0.f)continue;
                a.jeu.poseQA(distance,distance+150.f,0,25.f);
                // Le masque doit partager la perspective effectivement envoyée
                // au GPU (la focale portrait et le suivi de l'œil compris).
                a.dessiner(0,false,false,true,true,true,false,false);
                zones=win::refraction(a.cadre,a.jeu,a.effets,false,true);
                if(zones.sas[0].z>0.f&&zones.profil.w>0.f&&zones.cadres[0].z>0.f)break;
            }
            if(zones.sas[0].z>0.f&&zones.profil.w>0.f&&zones.cadres[0].z>0.f)break;
        }
        exige(zones.sas[0].z>0.f&&zones.profil.w>0.f&&zones.cadres[0].z>0.f,
              "Le vrai sas de la Chambre permet le contrôle des masques Dub");
        const auto stable=a.jeu.trajectoireQA();
        capture(L"DubRefraction-",L"Volume-seul",false,true);
        const auto camDub=a.cadre.vue;
        capture(L"DubRefraction-",L"Actif",true,true);
        exige(std::memcmp(&camDub,&a.cadre.vue,sizeof camDub)==0,
              "Dub : projection GPU identique entre volume et actif");
        zones=win::refraction(a.cadre,a.jeu,a.effets,false,true);
        exige(zones.sas[0].z>0.f&&zones.profil.w>0.f&&zones.cadres[0].z>0.f,
              "Dub : masques du vrai rendu, sas, bille et cadre conservés");
        out<<"Référence GPU Dub : focale de base "<<a.jeu.focale(false)
           <<" ; focale réellement dessinée "<<camDub.projection.z<<".\n";
        std::ofstream regions(log.parent_path()/(L"DubRefraction-"+fmt+L"Masques.txt"));
        exige(regions.good(),"Masques Dub projetés du vrai rendu écrits");
        const auto noter=[&](const char* genre,const scene::V& p){
            if(p.z>0.f)regions<<genre<<' '<<p.x<<' '<<p.y<<' '<<p.z<<' '<<p.w<<'\n';
        };
        for(const auto& p:zones.billes)noter("bille",p);
        for(const auto& p:zones.cadres)noter("cadre",p);
        for(const auto& p:zones.sas)noter("sas",p);
        SendMessageW(f,WM_KEYDOWN,'C',0);
        capture(L"DubVisuel-",L"Confort-Temoin",false,false);
        capture(L"DubVisuel-",L"Confort-Vert",false,true);
        capture(L"DubRefraction-",L"Confort-Temoin",false,true);
        capture(L"DubRefraction-",L"Confort-Actif",true,true);
        exige(a.jeu.trajectoireQA()==stable,"Le composeur Dub ne change ni pose ni collisions");
        // Prolonger la vraie collecte sur un obstacle authored, à pose
        // figée. L'essai travaille sur une copie de la scène, pas du jeu.
        if(a.confort)SendMessageW(f,WM_KEYDOWN,'C',0);
        exige(a.jeu.reprendreVoyage(voyage::Reprise{36,0,0,5,0,false}),"Vrai secteur d'obstacles Voyage");
        a.jeu.fenetre(W,H);
        const auto& solides=a.jeu.stage().Obstacles;
        exige(solides.Num()>0,"Obstacle authored, non injecté");
        const auto candidat=std::find_if(solides.begin(),solides.end(),[](const auto& o){
            return o.Id=="l35_o00";
        });
        exige(candidat!=solides.end(),"Obstacle l35_o00 du secteur 37");
        float dernierSas=0.f;
        for(const auto& g:a.jeu.stage().Gates){
            const float arriere=g.Z+std::clamp(g.Thickness,40.f,700.f);
            if(arriere<candidat->Z)dernierSas=std::max(dernierSas,arriere);
        }
        // L'ancienne pose mettait l'œil devant la dalle qui occultait
        // totalement la caisse, même si celle-ci figurait dans les draws.
        const float oeilApres=dernierSas+(compact?55.f:105.f);
        exige(dernierSas>0.f&&candidat->Z-oeilApres>250.f,
              "Œil entre le dernier sas et l'obstacle, dans la zone de relief");
        a.jeu.poseQA(oeilApres+a.jeu.focale(false),110.f,0.f,25.f);
        a.effets=reserve;a.effets.avancer(1.6f,false);
        const auto montrer=[&](bool calme,bool solide,bool omettre,const wchar_t* phase){
            scene::Scene plan;
            plan.construire(a.jeu,float(W),float(H),false,calme,&a.effets,true,true,true,true);
            const auto centre=FRicocheyLevelPack::EffectiveObstacleCenter(*candidat,a.jeu.temps(),a.jeu.monde());
            const float milieu=candidat->Z+candidat->Depth*.5f;
            const auto correspond=[&](const auto& dessin){
                const auto& c=dessin.pose.centre;
                return dessin.secteur==0&&int(c.w)==scene::Obstacle&&std::abs(c.z-milieu)<.01f
                    &&std::abs(c.x-centre.X)<.01f&&std::abs(c.y-centre.Y)<.01f;
            };
            const auto o=std::find_if(plan.objets.begin(),plan.objets.end(),correspond);
            exige(o!=plan.objets.end()&&std::count_if(plan.objets.begin(),plan.objets.end(),correspond)==1
                  &&plan.vue.oeil.z>dernierSas&&plan.vue.oeil.z<candidat->Z-200.f,
                  "Visée derrière la dalle et identifiant de dessin de la vraie caisse");
            if(omettre)plan.objets.erase(o);
            auto volume=win::volumeCapsule(plan,a.effets,calme);
            volume.reglages.y=solide?0.f:1.f;
            // Miroir et réfraction HDR désactivés dans toutes les vues :
            // le delta sur l'obstacle vient de sa matière, pas d'un filtre.
            a.rendu->rendre(plan,true,false,false,false,true,true,volume);
            exige(a.rendu->couleurs(log.parent_path()/(L"ObstacleDub-"+fmt+phase+L".bmp"))>500,
                  "Capture du même obstacle et de la même pose");
        };
        const auto trajet=a.jeu.trajectoireQA();
        montrer(false,false,false,L"Temoin");
        montrer(false,false,true,L"Omis");
        montrer(false,true,false,L"Actif");
        montrer(true,false,false,L"Confort-Temoin");
        montrer(true,true,false,L"Confort-Actif");
        exige(a.jeu.trajectoireQA()==trajet,"A/B matière ne modifie pas le jeu");
    }
    {
        // Même partie, même œil, même Direct3D : l'Application de vol et la
        // maquette explicite diffèrent uniquement par l'option de vitrine.
        exige(poseserre::ouvrir(a.jeu)&&a.jeu.etat().Stage==79,"Observatoire S80 réel, niveau du jeu");
        a.effets={};a.confort=false;a.actif=true;a.presentation=false;
        a.dessiner(0,false,false);
        const auto litJoueur=a.rendu->couleurs(log.parent_path()/L"Observatoire-S80-Joueur.bmp");
        const auto verreExterieur=[](const scene::Scene& plan){
            return std::count_if(plan.objets.begin(),plan.objets.end(),[&](const auto& d){
                return d.pose.centre.w==float(scene::Verre)&&std::abs(d.pose.centre.x)>=plan.vue.monde.x;});
        };
        const auto plantes=[](const scene::Scene& plan){
            return std::count_if(plan.objets.begin(),plan.objets.end(),[](const auto& d){
                return d.forme==scene::ArbreSerre||d.forme==scene::FougereSerre;});
        };
        exige(litJoueur>500&&verreExterieur(a.cadre)==0&&plantes(a.cadre)==0,
              "Application joueur : zéro vitrine et zéro plante de maquette à S80");
        scene::Scene maquette;
        maquette.construire(a.jeu,float(a.w),float(a.h),false,false,&a.effets,
                            true,true,true,true,nullptr,true,true);
        const auto& vue=a.cadre.vue;
        exige(maquette.vue.oeil.x==vue.oeil.x&&maquette.vue.oeil.y==vue.oeil.y&&maquette.vue.oeil.z==vue.oeil.z&&
              maquette.vue.projection.z==vue.projection.z&&maquette.portes.size()==a.cadre.portes.size()&&
              plantes(maquette)>10&&verreExterieur(maquette)>0,
              "Pose QA explicite : même caméra et mêmes portes, vitrine et maquette visibles");
        a.rendu->rendre(maquette,true,true,false,false);
        const auto litQA=a.rendu->couleurs(log.parent_path()/L"Observatoire-S80-Maquette-QA.bmp");
        exige(litQA>500,"Capture Direct3D de la maquette QA");
        out<<"S80 joueur/QA : verre "<<verreExterieur(a.cadre)<<"/"<<verreExterieur(maquette)
           <<" ; plantes "<<plantes(a.cadre)<<"/"<<plantes(maquette)<<" ; "<<a.w<<"x"<<a.h<<".\n";
    }
    // Vrai routage Win32 : aucune commande n'est injectée tant que
    // le joueur ne touche ni souris ni clavier.
    a.revenirTitre();
    exige(a.jeu.demarrerVoyageLootQA(true,false,0x5ba9df300001ULL),"Départ capsules QA isolé dans la vraie fenêtre");
    a.actif=true;a.presentation=false;a.pause=false;
    a.rendu=std::make_unique<win::Moteur>(f,warp,ressources());
    a.relacher();
    for(int i=0;i<60;++i)a.pas();
    exige(a.jeu.etat().Travel==0.f,"Capsules QA : aucun autopilote sans entrée Win32");
    SendMessageW(f,WM_MOUSEMOVE,0,MAKELPARAM(a.w/2,a.h/2));
    SendMessageW(f,WM_KEYDOWN,'Q',0);
    for(int i=0;i<60;++i)a.pas();
    SendMessageW(f,WM_KEYUP,'Q',0);
    exige(a.jeu.etat().Travel>0.f&&photo(L"Capsules-QA-Pilotage.bmp",true)>100,
          "Capsules QA : la vraie commande Q déplace le vaisseau et le cockpit est rendu");
#endif
#ifdef RICOCHEY_CANDIDAT_VOYAGE
    // Un passage naturel, sans dépendance au profil, avec les deux rendus
    // du client et les deux états de transparence à chaque lecture.
    a.pause=false;
    for(bool vertical:{false,true}){
        const int w=vertical?440:1280,h=vertical?680:720;
        SendMessageW(f,WM_SIZE,SIZE_RESTORED,MAKELPARAM(w,h));
        a.effets={};a.confort=vertical;a.langueAide=win::LangueAide::Francais;
        win::Cockpit temoin;
        exige(effacementcockpit::parcourir(a.jeu,w,h,[&](const effacementcockpit::Lecture& lecture){
            for(int langue=0;langue<3;++langue)for(bool confort:{false,true}){
                auto e=win::cockpitEtat(a.jeu,L"",vertical,confort,false,false,false,win::LangueAide(langue));
                e.largeurVue=w;e.hauteurVue=h;
                temoin.tracer(e);
                if(!temoin.compteurComplet()||win::statutEffacement(e)!=::large(lecture.texte[langue]))return false;
                e.pause=true;
                if(!win::statutEffacement(e).empty())return false;
            }
            if(lecture.reste<0)return true;
            const auto nom=std::wstring(L"Cockpit-Effacement-")+(vertical?L"Portrait-Confort-":L"Paysage-Normal-")+
                std::to_wstring(lecture.reste)+L".bmp";
            return photo(nom.c_str(),true)>100&&a.cockpit.compteurComplet();
        }),"Effacement : approche, 4 puis 1 cible, ouverture et reprise, trois langues sans ellipse, Normal et Confort");
    }
#endif
    DestroyWindow(f);
    return 0;
}
int essaiDemo(HINSTANCE programme,bool warp,const std::filesystem::path& log,bool tempsReel){
    const auto provisoire=std::filesystem::temp_directory_path()/
        (L"Ricochey-demo-test-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64()));
    if(!CreateDirectoryW(provisoire.c_str(),nullptr))throw std::runtime_error("Dossier d'essai non isolé");
    struct Nettoyer{
        const std::filesystem::path& dossier;
        ~Nettoyer(){std::error_code e;std::filesystem::remove_all(dossier,e);}
    } nettoyage{provisoire};
    const auto fichier=provisoire/L"Voyage-Prisme.sauve";
    const std::string fixture="RICOCHEY-PRISME/1\n105,1,43210,3,8712,1\n";
    {std::ofstream f(fichier,std::ios::binary);f<<fixture;if(!f)throw std::runtime_error("Donnée démo inaccessible");}
    std::ofstream out(log);
    if(!out)throw std::runtime_error("Journal démo inaccessible");
    const auto exige=[&](bool ok,const char* preuve){
        out<<(ok?"OK ":"ECHEC ")<<preuve<<'\n';out.flush();
        if(!ok)throw std::runtime_error(preuve);
    };
    Application a(fichier);
    // Simuler les deux formats de capture même sur l'écran virtuel plus
    // étroit du banc. Le jeu normal conserve ses limites Win32.
    a.tailleCapture=true;
    const auto f=creerFenetre(programme,a);
    RECT client{0,0,800,600};AdjustWindowRect(&client,WS_OVERLAPPEDWINDOW,TRUE);
    SetWindowPos(f,nullptr,0,0,client.right-client.left,client.bottom-client.top,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
    exige(a.w==800&&a.h==600&&!a.actif&&!a.presentation&&a.point&&a.point->section==105,
          "Fenetre normale 800x600, pas de depart automatique, reprise chargee");
    const auto maintenant=std::filesystem::last_write_time(fichier);
    const auto layout=a.accueil();
    const auto bouton=layout.demo();
    SendMessageW(f,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(
         int(std::lround((bouton.x+bouton.w/2)*layout.sx())),
         int(std::lround((bouton.y+bouton.h/2)*layout.sy()))));
    exige(a.actif&&a.presentation&&!a.jeu.voyageLong(),"Le bouton réel ouvre le vrai parcours de démonstration");
    a.rendu=std::make_unique<win::Moteur>(f,warp,ressources());
    for(unsigned i=0;i<240&&a.presentation;++i)a.pas();
    exige(a.presentation&&a.jeu.etat().Tick==240,"Le pilote respecte la simulation à vitesse normale");
    SendMessageW(f,WM_MOUSEMOVE,0,MAKELPARAM(100,50));
    exige(a.presentation,"Un simple mouvement de souris ne coupe pas la démonstration commandée");
    a.dessiner(0,true,false);
    exige(a.rendu->couleurs(log.parent_path()/L"Demo-Windows.bmp")>500,"La vraie fenêtre rend la démonstration sous D3D");
    SendMessageW(f,WM_KEYDOWN,VK_ESCAPE,0);
    exige(!a.actif&&!a.presentation&&!a.rendu,"Échap rend le pont et libère la surface DXGI");
    const auto taille=[&](int w,int h){
        RECT dimension{0,0,w,h};AdjustWindowRect(&dimension,WS_OVERLAPPEDWINDOW,TRUE);
        const BOOL place=SetWindowPos(f,nullptr,0,0,dimension.right-dimension.left,dimension.bottom-dimension.top,
                                      SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
        RECT client{};const BOOL etendue=GetClientRect(f,&client);
        out<<"Win32 "<<w<<"x"<<h<<" demandé ; "<<client.right<<"x"<<client.bottom
           <<" obtenu ; "<<a.w<<"x"<<a.h<<" reçu.\n";
        exige(place&&etendue&&client.right==w&&client.bottom==h&&int(a.w)==w&&int(a.h)==h,
              "Démarche Win32 : format client exact");
    };
    taille(440,680);
    // Exercer le vrai réglage menu. Cette Application de test n'active
    // pas la persistance du registre (le profil joueur n'est jamais lu).
    SendMessageW(f,WM_COMMAND,Croisiere,0);
    exige(a.croisiere&&!a.profilVitesse,"Le réglage rapide du menu est actif dans le profil isolé");
    SendMessageW(f,WM_KEYDOWN,'C',0);
    SendMessageW(f,WM_KEYDOWN,'D',0);
    exige(a.presentation&&a.jeu.etat().Tick==0&&a.confort&&a.jeu.monde()==FVector2D(360,480),
          "D démarre en portrait, en Confort, sans changer de graine ni lancer Voyage");
    a.rendu=std::make_unique<win::Moteur>(f,warp,ressources());
    const auto capture=[&](const wchar_t* nom){
        a.dessiner(0,true,false);
        exige(a.rendu->couleurs(log.parent_path()/nom)>500,"Image réelle D3D à ce point de la démo");
    };
    using Temps=std::chrono::steady_clock;
    const auto debut=Temps::now();
    auto ancien=debut;
    win::HorlogePas cadence;
    unsigned bonus=0,contacts=0,raccords=0,poussees=0;
    std::set<int> types;
    double vitesseMax=0;
    bool portrait=false,paysage=false;
    Partie sansResize; sansResize.fenetre(440,680);
    exige(sansResize.demarrerPresentation(1,true),"Témoin Démo vraie sans redimensionnement, mêmes commandes");
    bool memeSimulation=true;
    const auto limite=debut+std::chrono::seconds(196);
    while(a.presentation&&Temps::now()<limite){
        MSG message;
        while(PeekMessageW(&message,nullptr,0,0,PM_REMOVE)){
            if(message.message==WM_QUIT)throw std::runtime_error("La fenêtre de démo a fermé avant la fin");
            TranslateMessage(&message);DispatchMessageW(&message);
        }
        const auto maintenant=Temps::now();
        cadence.ajouter(tempsReel?std::chrono::duration<double>(maintenant-ancien).count():win::HorlogePas::pas);
        ancien=maintenant;
        while(a.presentation&&cadence.prelever()){
            const auto secteur=a.jeu.etat().Stage;
            a.pas();sansResize.pas(a.entree);raccords+=a.jeu.etat().Stage!=secteur;
            const auto& A=a.jeu.etat();const auto& B=sansResize.etat();
            memeSimulation&=A.Tick==B.Tick&&A.Travel==B.Travel&&A.Stage==B.Stage&&A.Speed==B.Speed&&
                A.Paddle==B.Paddle&&A.Ball==B.Ball&&A.BallDepth==B.BallDepth&&A.BallVelocity==B.BallVelocity&&
                A.BallDepthVelocity==B.BallDepthVelocity&&A.Score==B.Score&&A.Lives==B.Lives&&A.bBallStuck==B.bBallStuck&&
                a.jeu.monde()==sansResize.monde()&&a.jeu.evenements().Num()==sansResize.evenements().Num();
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            memeSimulation&=a.jeu.trajectoireQA()==sansResize.trajectoireQA();
#endif

            poussees+=a.entree.bBoost;
            vitesseMax=std::max(vitesseMax,double(a.jeu.etat().Speed));
            for(const auto& e:a.jeu.evenements()){
                if(e.Type==ERicocheySimEvent::PowerUp){++bonus;types.insert(e.Aux);}
                contacts+=e.Type==ERicocheySimEvent::GateHit||e.Type==ERicocheySimEvent::ObstacleHit;
            }
            const auto tick=a.jeu.etat().Tick;
            if(tick==240){
                capture(L"Demo-Windows-D-Portrait.bmp");portrait=true;
                SendMessageW(f,WM_KEYDOWN,'D',1LL<<30); // répétition d’un D déjà tenu.
                SendMessageW(f,WM_KEYUP,'D',1LL<<30);
                SendMessageW(f,WM_MOUSEMOVE,0,MAKELPARAM(100,50));
                exige(a.presentation,"Ni la répétition de D ni le mouvement souris ne coupent la démo");
            }
            if(tick==10800){
                taille(1100,690);
                exige(a.presentation&&a.jeu.etat().Tick==tick&&a.jeu.monde()==FVector2D(360,480),
                      "Le retour large change seulement le client, le monde de départ reste 360x480");
                capture(L"Demo-Windows-D-Large.bmp");paysage=true;
            }
        }
        if(tempsReel)Sleep(1);
    }
    const auto duree=std::chrono::duration<double>(Temps::now()-debut).count();
    out<<"Démo fenêtre : "<<a.jeu.etat().Tick<<" pas ; "<<raccords<<" raccords ; "<<bonus<<" bonus ; "<<contacts<<" contacts ; "
       <<duree<<" s monotones ("<<(tempsReel?"temps réel":"horloge accélérée")<<").\n";
    out<<"Poussée "<<poussees<<" pas ; vitesse maximale "<<vitesseMax
       <<" cm/s ; types collectés :";
    for(int type:types)out<<" "<<type;
    out<<'\n';
    exige(!a.presentation&&!a.actif&&!a.jeu.perdu()&&!a.jeu.victoire()&&portrait&&paysage&&a.confort&&
          a.jeu.etat().Tick==120*Partie::secondesPresentation&&raccords>=6&&contacts&&
          poussees>30&&vitesseMax>700.,
          "Retour au titre après trois minutes de la vraie Dérive, même après redimensionnement");
    if(tempsReel)exige(duree>=179.97&&duree<=195.,"180 s mesurées à l’horloge monotone du client Windows");
    exige(memeSimulation,"21600 pas et événements identiques au témoin Démo non redimensionné");
    // Examiner l'autre branche: un vrai joueur conserve le monde paysage en
    // pause et en vol, mais reprend le nouveau format au départ suivant.
#ifdef RICOCHEY_CANDIDAT_VOYAGE
    // En Infini, les captures de pause et de reprise doivent comparer le même décor.
    exige(!IsWindowVisible(f)&&a.tailleCapture,"Capture Infini masquee");
    a.graineRecette=0x5ba9df300001ULL;
    out<<"Infini capture graine="<<a.graineRecette<<std::endl;
#endif
    taille(1100,690);
    SendMessageW(f,WM_KEYDOWN,'2',0);
    exige(a.actif&&!a.presentation&&a.jeu.monde()==FVector2D(414,260),"Vrai départ Infini paysage");
    a.rendu=std::make_unique<win::Moteur>(f,warp,ressources());
    SendMessageW(f,WM_KEYDOWN,VK_ESCAPE,0);
    const auto etatPause=a.jeu.etat();
    taille(440,680);
    capture(L"Resize-Windows-Portrait-Pause.bmp");
    exige(a.pause&&!a.pas()&&a.jeu.monde()==FVector2D(414,260)&&
          a.jeu.etat().Tick==etatPause.Tick&&a.jeu.etat().Travel==etatPause.Travel&&a.jeu.etat().Ball==etatPause.Ball,
          "WM_SIZE et rendu pendant Pause préservent monde, tick et positions");
    exige(a.cadre.vue.projection.z<a.jeu.focale(a.confort),"Vrai rendu portrait : focale élargie, œil physique conservé");
    SendMessageW(f,WM_KEYDOWN,VK_ESCAPE,0);
    for(const int x:{11,429})for(const int y:{17,663}){
        SendMessageW(f,WM_MOUSEMOVE,0,MAKELPARAM(x,y));
        for(int i=0;i<50;++i)a.pas();
        const auto p=a.jeu.etat().Paddle;
        exige(a.jeu.monde()==FVector2D(414,260)&&std::abs(p.X)>.85&&std::abs(p.Y)>.85&&
              (p.X>0.)==(x>220)&&(p.Y>0.)==(y<340),
              "Même visée normalisée aux quatre coins du nouveau client");
    }
    capture(L"Resize-Windows-Portrait-Vol.bmp");
    SendMessageW(f,WM_KEYDOWN,'T',0);
    SendMessageW(f,WM_KEYDOWN,'2',0);
    exige(a.actif&&!a.presentation&&a.jeu.etat().Tick==0&&a.jeu.monde()==FVector2D(360,480),
          "Un nouveau vol lancé en portrait adopte enfin 360x480");

    a.sauvegardes.fermer();
    std::ifstream sauvegarde(fichier,std::ios::binary);
    exige(a.point&&a.point->section==105&&std::filesystem::last_write_time(fichier)==maintenant&&
          std::string(std::istreambuf_iterator<char>(sauvegarde),std::istreambuf_iterator<char>())==fixture,
          "La sauvegarde Voyage ne change ni d'octets ni d'heure d'écriture");
    DestroyWindow(f);
    return 0;
}
int essaiManette(HINSTANCE programme,bool warp,const std::filesystem::path& log){
    const auto provisoire=std::filesystem::temp_directory_path()/
        (L"Ricochey-pad-test-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64()));
    if(!CreateDirectoryW(provisoire.c_str(),nullptr))throw std::runtime_error("Dossier d'essai non isolé");
    struct Nettoyer{
        const std::filesystem::path& dossier;
        ~Nettoyer(){std::error_code e;std::filesystem::remove_all(dossier,e);}
    } nettoyage{provisoire};
    const auto fichier=provisoire/L"Voyage-Prisme.sauve";
    const std::string fixture="RICOCHEY-PRISME/1\n105,1,43210,3,8712,1\n";
    {std::ofstream f(fichier,std::ios::binary);f<<fixture;if(!f)throw std::runtime_error("Donnée manette inaccessible");}
    std::ofstream out(log);
    if(!out)throw std::runtime_error("Journal manette inaccessible");
    const auto exige=[&](bool ok,const char* preuve){
        out<<(ok?"OK ":"ECHEC ")<<preuve<<'\n';out.flush();
        if(!ok)throw std::runtime_error(preuve);
    };
    win::XInput systeme;
    exige(systeme.supportee(),"XInput charge depuis les DLL du système, pas de pilote supposé");
    Application a(fichier);
    const auto f=creerFenetre(programme,a);
    const auto envoyer=[&](WORD boutons=0,SHORT x=0,SHORT y=0,BYTE droite=0,BYTE gauche=0,bool focus=true,DWORD source=0){
        XINPUT_GAMEPAD p{};p.wButtons=boutons;p.sThumbLX=x;p.sThumbLY=y;
        p.bRightTrigger=droite;p.bLeftTrigger=gauche;
        a.routerPad(p,source,focus);
    };
    // Seulement sur le bureau du runner qui a demandé les boîtes Win32.
    if(GetEnvironmentVariableW(L"RICOCHEY_QA_DIALOGUES",nullptr,0)>0){
        constexpr WORD A=XINPUT_GAMEPAD_A,B=XINPUT_GAMEPAD_B,D=XINPUT_GAMEPAD_DPAD_DOWN;
        const auto essai=[&](win::verre::Panneau p,std::initializer_list<WORD> pas,int choix){
            p.sequenceTest=std::span<const WORD>(pas.begin(),pas.size());
            return p.ouvrir(f)==choix&&p.indexTest==pas.size()&&!a.actif;
        };
        const auto popup=a.boites();
        exige(essai(popup.aide(),{A,A,0,B},IDCANCEL),"Aide modale, A maintenu ignoré, B ferme");
        exige(essai(popup.options(false,false),{0,D,D,0,A},win::verre::Panneau::Reglage+1),
              "Options modales, une seule ligne par appui puis validation");
        exige(essai(popup.avis(L"Test",L"Confirmation",true),{A,A,0,A},IDNO),
              "Confirmation modale refusée par défaut, A maintenu ignoré");
        exige(essai(popup.avis(L"Test",L"Confirmation",true),{0,D,0,A},IDYES),
              "Oui exige un déplacement et une validation explicite");
        envoyer(XINPUT_GAMEPAD_A);
        exige(!a.actif,"Sortie de dialogue sans relancer Voyage au maintien de A");
    }
    envoyer(XINPUT_GAMEPAD_A|XINPUT_GAMEPAD_START,0,0,255);
    envoyer(XINPUT_GAMEPAD_A|XINPUT_GAMEPAD_START,0,0,255);
    exige(!a.actif,"Une manette branchée avec A, Menu et RT maintenus ne lance rien");
    envoyer();
    envoyer(XINPUT_GAMEPAD_DPAD_RIGHT);envoyer(XINPUT_GAMEPAD_DPAD_RIGHT);
    exige(a.focusTitre==win::CibleAccueil::Infini&&a.selection==Infini&&!a.actif,
          "Croix droit : focus sur Infini, pas de réengagement tant que maintenue");
    envoyer();envoyer(XINPUT_GAMEPAD_A);
    exige(a.actif&&!a.presentation&&a.jeu.etat().Mode==ERicocheyRunMode::Infinite,"A confirme le vrai mode Infini");
    envoyer(XINPUT_GAMEPAD_A);
    a.pas();
    exige(!a.entree.bAdvance&&!a.entree.bLaunch,"A maintenu à la transition ne tire ni ne propulse");
    envoyer();envoyer(0,2000,1500);a.pas();
    exige(a.entree.bPaddleAbsolute&&!a.viseePad,"Une dérive faible ne vole pas la visée souris");
    const auto avant=a.jeu.etat().Paddle;
    envoyer(0,22528,16500);
    for(int i=0;i<16;++i)a.pas();
    exige(a.viseePad&&!a.entree.bPaddleAbsolute&&a.entree.PaddleX>a.entree.PaddleY&&a.entree.PaddleY>0.f&&
          a.jeu.etat().Paddle.X>avant.X&&a.jeu.etat().Paddle.Y>avant.Y,"Stick lissé et relatif, la raquette se déplace réellement");
    envoyer(0,0,0,255,255);a.pas();
    exige(a.entree.bAdvance&&a.entree.bBoost&&a.entree.bLaunch,"RT lance et propulse, LT commande le turbo");
    a.pas();exige(!a.entree.bLaunch,"Le service est une impulsion, pas une répétition");
    envoyer(XINPUT_GAMEPAD_START,0,0,255,255);
    envoyer(XINPUT_GAMEPAD_START,0,0,255,255);
    exige(a.pause,"Menu met en pause sans rebasculer par maintien");
    const auto tick=a.jeu.etat().Tick;
    exige(!a.pas()&&a.jeu.etat().Tick==tick,"Pause fige la simulation");
    a.rendu=std::make_unique<win::Moteur>(f,warp,ressources());a.dessiner(0,true,false);
    exige(a.rendu->couleurs(log.parent_path()/L"Manette-Windows-Pause.bmp")>500,"La vraie fenêtre rend la pause");
    envoyer();envoyer(XINPUT_GAMEPAD_B);envoyer(XINPUT_GAMEPAD_B);a.pas();
    exige(!a.pause&&!a.entree.bBoost,"B reprend sans transmettre un turbo maintenu");
    envoyer(0,28000,0,255,255,false);envoyer(0,28000,0,255,255,true);envoyer(0,28000,0,255,255,true);
    a.pas();
    exige(!a.viseePad&&!a.entree.bAdvance&&!a.entree.bBoost&&!a.entree.bLaunch,
          "Le retour focus avec stick incliné et gâchettes tenues ne transmet aucun ancien geste");
    envoyer();envoyer(XINPUT_GAMEPAD_START);envoyer();envoyer(XINPUT_GAMEPAD_Y);
    exige(!a.actif&&!a.presentation&&!a.rendu,"Y depuis la pause rend le pont sans recréer de partie");
    envoyer();envoyer(XINPUT_GAMEPAD_DPAD_RIGHT);envoyer(); // Infini → Nouveau
    envoyer(XINPUT_GAMEPAD_DPAD_RIGHT);envoyer();           // Nouveau → Démo
    exige(a.focusTitre==win::CibleAccueil::Demo,"La croix atteint la Démo, distincte du Nouveau Voyage");
    envoyer(XINPUT_GAMEPAD_A);envoyer(XINPUT_GAMEPAD_A);a.pas();
    exige(a.presentation&&a.jeu.etat().Tick==1,"Le A ayant choisi la démo ne l'interrompt pas");
    envoyer();envoyer(XINPUT_GAMEPAD_B);envoyer(XINPUT_GAMEPAD_B);
    exige(!a.presentation&&!a.actif,"B quitte la démo et reste au pont");
    envoyer(0,0,0,0,0,true,XUSER_MAX_COUNT);
    envoyer(XINPUT_GAMEPAD_A,0,0,0,0,true,1);
    envoyer(XINPUT_GAMEPAD_A,0,0,0,0,true,1);
    exige(!a.actif,"Un autre contrôleur peut se rebrancher sans valider A maintenu");
    SendMessageW(f,WM_KEYDOWN,'2',0);
    exige(a.actif&&!a.presentation,"Le parcours pointeur utilise le même Infini Win32");
    SendMessageW(f,WM_KEYDOWN,VK_SPACE,0);
    SendMessageW(f,WM_KEYDOWN,'S',0);
    SendMessageW(f,WM_RBUTTONDOWN,MK_RBUTTON,MAKELPARAM(120,140));
    SendMessageW(f,WM_RBUTTONUP,0,MAKELPARAM(120,140));
    SendMessageW(f,WM_CAPTURECHANGED,0,0);
    a.pas();
    exige(a.entree.bAdvance&&a.entree.bBoost&&a.entree.bLaunch,
          "La libération de la capture souris conserve Espace/S tenus et leur impulsion");
    SendMessageW(f,WM_KEYUP,VK_SPACE,0);
    SendMessageW(f,WM_KEYUP,'S',0);
    SendMessageW(f,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(120,140));
    SendMessageW(f,WM_LBUTTONUP,0,MAKELPARAM(120,140));
    SendMessageW(f,WM_CAPTURECHANGED,0,0);
    a.pas();
    exige(!a.entree.bAdvance&&!a.entree.bBoost&&a.entree.bLaunch,
          "Un clic bref fini entre deux pas sert la bille une seule fois");
    a.pas();exige(!a.entree.bLaunch,"Le clic bref ne se répète pas");
    SendMessageW(f,WM_KEYDOWN,VK_SPACE,0);
    SendMessageW(f,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(120,140));
    SendMessageW(f,WM_KILLFOCUS,0,0);
    a.pas();
    exige(!a.entree.bLaunch&&!a.entree.bAdvance&&!a.entree.bBoost,"La vraie perte de focus efface toutes les sources");
    if(GetCapture()==f)ReleaseCapture();
#if defined(RICOCHEY_CANDIDAT_VOYAGE) || defined(RICOCHEY_VOYAGE_DIRECT)
    {
        // C1 : la visée seule peut rester figée tandis que les pas continuent.
        const bool temoinVisee=false;
        SendMessageW(f,WM_KEYDOWN,'2',0);
        const int centre=int(a.w/2),ligne=int(a.h/2);
        const auto souris=[&](int px,int py){SendMessageW(f,WM_MOUSEMOVE,0,MAKELPARAM(px,py));};
        const auto suit=[&](int px,int py){
            FRicocheyInputFrame cible{};
            Partie::souris(cible,px,py,a.w,a.h);
            return !a.viseePad&&a.entree.bPaddleAbsolute&&
                   std::abs(a.jeu.etat().Paddle.X-cible.PaddleX)<1e-5&&
                   std::abs(a.jeu.etat().Paddle.Y-cible.PaddleY)<1e-5;
        };
        const auto stickPuisRepos=[&]{
            envoyer(0,22528,16500);a.pas();
            envoyer();
            for(int i=0;i<32;++i)a.pas(); // laisser retomber le lissage
            exige(a.viseePad&&!a.entree.bPaddleAbsolute&&a.entree.PaddleX==0&&a.entree.PaddleY==0,
                  "Stick revenu au neutre sans déconnexion");
        };
        envoyer();souris(centre,ligne);a.pas();
        exige(a.jeu.etat().Mode==ERicocheyRunMode::Infinite&&centre>210&&suit(centre,ligne),
              "Infini, raquette au centre avant la prise de visée par le stick");
        stickPuisRepos();
        const auto repos=a.jeu.etat().Paddle;
        for(int dx : {2,-2,2,0}){souris(centre+dx,ligne-dx);envoyer();a.pas();}
        exige(a.viseePad&&!a.entree.bPaddleAbsolute&&a.jeu.etat().Paddle==repos,
              "Le bruit de la souris ne reprend pas la visée");
        const auto depart=a.jeu.etat().Tick;
        int suivis=0,figes=0;
        for(int i=1;i<=100;++i){
            const int px=centre+2*i;
            souris(px,ligne);envoyer();a.pas();
            if(suit(px,ligne))++suivis;
            if(a.viseePad&&!a.entree.bPaddleAbsolute&&a.jeu.etat().Paddle==repos)++figes;
        }
#ifdef RICOCHEY_VOYAGE_DIRECT
        out<<"VISEE FERRO temoin=";
#else
        out<<"VISEE C1 temoin=";
#endif
        out<<temoinVisee<<" dx=200 ticks="<<a.jeu.etat().Tick-depart
           <<" suivis="<<suivis<<" figes="<<figes<<" x0="<<repos.X<<" x1="<<a.jeu.etat().Paddle.X<<'\n';
        exige(a.jeu.etat().Tick==depart+100&&!a.entree.bLaunch&&!a.entree.bAdvance,
              "100 mouvements de 2 px, 100 pas sans service ni avance");
        exige(temoinVisee?(figes==100&&suivis==0):(figes==2&&suivis==98),
              temoinVisee?"TEMOIN : visée figée sur 200 px":"La raquette suit dès le troisième mouvement (+6 px)");
        stickPuisRepos();
        souris(centre+205,ligne);envoyer();a.pas();
        exige(suit(centre+205,ligne),"Un mouvement de 5 px rend la visée en un pas");
        stickPuisRepos();
        const auto clicVisee=MAKELPARAM(centre+207,ligne-2);
        SendMessageW(f,WM_LBUTTONDOWN,MK_LBUTTON,clicVisee);
        SendMessageW(f,WM_LBUTTONUP,0,clicVisee);
        envoyer();a.pas();
        exige(a.entree.bLaunch&&!a.entree.bAdvance&&
              (temoinVisee?(a.viseePad&&!a.entree.bPaddleAbsolute):suit(centre+207,ligne-2)),
              temoinVisee?"TEMOIN : le clic sert sans rendre la visée":"Le clic sert et vise à ses coordonnées");
        a.pas();exige(!a.entree.bLaunch,"Le clic après le stick ne répète pas le service");
    }
#endif
    a.revenirTitre();
    a.sauvegardes.fermer();
    std::ifstream sauvegarde(fichier,std::ios::binary);
    exige(a.point&&a.point->section==105&&std::string(std::istreambuf_iterator<char>(sauvegarde),{})==fixture,
          "Infini, pause et démo à la manette préservent les octets du Voyage");
    DestroyWindow(f);
    return 0;
}
#if defined(RICOCHEY_QA) && RICOCHEY_QA
int essaiMusique(HINSTANCE programme,const std::filesystem::path& log){
    std::ofstream out(log);
    if(!out)throw std::runtime_error("Journal partitions inaccessible");
    const auto exige=[&](bool ok,const char* preuve){
        out<<(ok?"OK ":"ECHEC ")<<preuve<<'\n';out.flush();
        if(!ok)throw std::runtime_error(preuve);
    };
    Application a(std::filesystem::path{});
    const auto f=creerFenetre(programme,a);
    SendMessageW(f,WM_KEYDOWN,'2',0);
    exige(a.actif&&a.jeu.etat().Mode==ERicocheyRunMode::Infinite&&a.jeu.demarrerInfiniQA(2),
          "Infini démarre par le vrai routeur de fenêtre, graine stable de comparaison");
    son::detail::demarrer();
    struct Fin {~Fin(){son::detail::arreter();}} fin;
    son::volumes(0.f,.6f);
    std::array<float,1024> pcm{};
    unsigned attends=0;uint64 dernier=0;
    for(int salle=0;salle<3;++salle){
        if(salle>0){
            for(int pas=0;pas<26000&&a.jeu.etat().Stage<salle&&!a.jeu.perdu();++pas)
                a.jeu.pas(a.jeu.pilotePresentation());
        }
        exige(!a.jeu.perdu()&&a.jeu.etat().Stage==salle,"Le moteur franchit un vrai raccord avec sa bille");
        const auto atelier=a.jeu.stage().Theme.AtelierMusical;
        const auto cue=musique::intentionInfini(atelier);
        const auto morceau=musique::morceau(cue);
        attends|=1u<<unsigned(cue);
        a.musiqueJeu();
        const auto limite=std::chrono::steady_clock::now()+std::chrono::seconds(10);
        unsigned blocsAudibles=0;bool bienDose=true;
        const auto m0=son::detail::mesuresVoyage();
        for(unsigned n=0;n<2200&&std::chrono::steady_clock::now()<limite;++n){
            const auto marqueur=son::detail::melanger(pcm.data(),int(pcm.size()/2));
            if(!marqueur){std::this_thread::sleep_for(std::chrono::milliseconds(2));continue;}
            if(marqueur!=dernier&&std::any_of(pcm.begin(),pcm.end(),[](float v){return std::abs(v)>.001f;}))++blocsAudibles;
            for(float v:pcm)bienDose&=std::isfinite(v)&&std::abs(v)<=1.f;
            dernier=marqueur;
            const auto m=son::detail::mesuresVoyage();
            if(blocsAudibles>=8&&m.ponts>m0.ponts&&(m.cues&attends)==attends
                &&(m.morceaux&musique::bitMorceau(morceau)))break;
        }
        const auto m=son::detail::mesuresVoyage();
        out<<"Atelier "<<atelier<<" ; morceau "<<unsigned(morceau)<<" ; ponts "<<m.ponts
           <<" ; "<<blocsAudibles<<" blocs PCM vérifiés.\n";
        exige(bienDose&&blocsAudibles>=8&&m.ponts>m0.ponts&&(m.cues&attends)==attends&&
              (m.morceaux&musique::bitMorceau(morceau)),"Mixage réel sans réinitialiser le transport ni dépasser le niveau");
    }
    const auto preuves=son::detail::mesuresVoyage();
    exige(std::popcount(preuves.cues&musique::masqueInfini())==3&&
          std::popcount(preuves.morceaux&~1u)==3&&preuves.ponts>=3,
          "Trois ateliers et trois partitions traversent le même transport");
    exige(!son::phaseMusicale().audible,"Le PCM n’est pas déclaré joué par un périphérique absent du test");
    // Second parcours du même test : c'est Application::pas, pas un
    // appel direct au mixeur / un événement fabriqué. La souris de test
    // vise la vraie porte du sixième secteur de la graine 27.
    son::detail::arreter();
    exige(a.jeu.demarrerInfiniQA(27,5)&&a.jeu.stage().Theme.AtelierMusical==3,
          "Salle relais dans le vrai secteur de la graine 27");
    a.w=1100;a.h=690;
    a.jeu.fenetre(a.w,a.h);
    son::detail::demarrer();
    constexpr int bloc=son::detail::frequence/120;
    constexpr unsigned transmission=1u<<unsigned(musique::Cue::RelaisTransmission);
    std::array<float,bloc*2> tampon{};
    int passage=-1,pont=-1;
    unsigned avant=0;
    for(int tick=0;tick<17*120;++tick){
        const auto visee=a.jeu.pilote();
        a.avance=tick>=240&&passage<0;
        a.lancer=a.avance&&a.jeu.etat().bBallStuck;
        a.x=a.avance?int(std::lround((1.+visee.PaddleX)*a.w*.5)):int(a.w/2);
        a.y=a.avance?int(std::lround((1.-visee.PaddleY)*a.h*.5)):int(a.h/2);
        if(!a.pas()||a.jeu.etat().Stage!=5)throw std::runtime_error("Pas Win32 de la Salle relais modifié");
        for(const auto& evt:a.jeu.evenements())
            if(passage<0&&evt.Type==ERicocheySimEvent::GatePass)passage=tick;
        int tentatives=0;
        while(!son::detail::musiquePreteQA(bloc)&&tentatives++<3000)
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        const auto phase=son::detail::melanger(tampon.data(),bloc);
        if(!phase||tentatives>=3000)throw std::runtime_error("Transport Win32 arrêté dans la Salle relais");
        const auto m=son::detail::mesuresVoyage();
        if((m.cues&transmission)&&!(avant&transmission))pont=tick;
        avant=m.cues;
    }
    const auto m=son::detail::mesuresVoyage();
    out<<"Win32 Salle relais : franchissement "<<passage<<" ; transmission "<<pont
       <<" ; ponts "<<m.ponts<<'\n';
    exige(passage>=240&&pont>=passage&&pont-passage<260&&m.ponts==3,
          "Le vrai franchissement Win32 déclenche la phrase et son retour sans sauter le tempo");
    DestroyWindow(f);
    return 0;
}
#endif
#ifdef RICOCHEY_MENU_VIRAGES
int cycleVirages(HINSTANCE programme,const std::filesystem::path& log,virageslocal::Sortie mode,bool captures){
    const bool direct=presentation(mode),texture=textureQA(mode);
    using raccordqa::exiger;
    Application a(log.parent_path()/L"ProfilAbsent"/L"Voyage-Prisme.sauve");
    a.recetteMenu=true;a.preparerVirages(mode);
    const auto f=creerFenetre(programme,a);
    SendMessageW(f,WM_SIZE,SIZE_RESTORED,MAKELPARAM(640,414));
    exiger(!IsWindowVisible(f)&&!a.actif&&!a.point&&!a.profilVitesse,"Pont masque et isole");
    const auto dc=CreateCompatibleDC(nullptr);
    BITMAPINFO info{};auto& b=info.bmiHeader;
    b.biSize=sizeof(b);b.biWidth=640;b.biHeight=-414;b.biPlanes=1;b.biBitCount=32;
    void* bits=nullptr;
    const auto bmp=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
    exiger(dc&&bmp&&bits,"Tampon de capture");
    const auto old=SelectObject(dc,bmp);
    auto photo=[&](std::string nom){
        std::memset(bits,0,640*414*4);
        SendMessageW(f,WM_PRINTCLIENT,reinterpret_cast<WPARAM>(dc),PRF_CLIENT);
        GdiFlush();
        const auto* data=static_cast<const unsigned char*>(bits);
        std::ofstream out(log.parent_path()/(nom+".ppm"),std::ios::binary);
        out<<"P6\n640 414\n255\n";
        unsigned allumes=0;
        for(unsigned i=0;i<640*414*4;i+=4){
            allumes+=data[i]+data[i+1]+data[i+2]>40;
            out.put(char(data[i+2]));out.put(char(data[i+1]));out.put(char(data[i]));
        }
        exiger(bool(out)&&allumes>10000,"Capture vide");
    };
    photo("Pont");
    exiger(GetMenuState(GetSubMenu(GetMenu(f),0),117,MF_BYCOMMAND)!=UINT(-1),"Entree Jouer absente");
    const bool padSon=std::getenv("RICOCHEY_QA_PAD_SON")!=nullptr;
    auto pad=[&](WORD bouton=0,int x=320,int y=207){
        XINPUT_GAMEPAD p{};p.wButtons=bouton;
        auto axe=[](double v){return SHORT(v?std::round((v*.95+std::copysign(.05,v))*(v<0?32768:32767)):0);};
        p.sThumbLX=axe((x-320)/320.);p.sThumbLY=axe((207-y)/207.);
        a.routerPad(p,0,true);
    };
    const bool muetQA=padSon&&std::getenv("RICOCHEY_QA_PAD_MUET");
    if(padSon){
        son::volumes(.7f,0);
        if(muetQA){a.action(Confort);a.action(Muet);}
        pad();pad(XINPUT_GAMEPAD_Y);pad();
    }
    else SendMessageW(f,WM_COMMAND,117,0);
    a.verifierVirages();
    exiger(a.actif&&a.virages,"Virages non ouvert");
    auto touche=[&](WPARAM k,bool down){SendMessageW(f,down?WM_KEYDOWN:WM_KEYUP,k,0);};
    auto& v=*a.virages;
    const HWND enfant=direct?v.direct->surface.enfant:nullptr;
    if(direct){
        exiger(enfant&&!IsWindowVisible(enfant)&&GetParent(enfant)==f,"Surface enfant cachee");
        SendMessageW(f,WM_SIZE,SIZE_RESTORED,MAKELPARAM(800,600));
        RECT zone{};
        exiger(GetClientRect(enfant,&zone)&&zone.right==800&&zone.bottom==528,"Taille du vol");
        SendMessageW(f,WM_MOUSEMOVE,0,MAKELPARAM(400,300));
        exiger(v.x==320&&v.y==207,"Visee centre");
        SendMessageW(f,WM_SIZE,SIZE_RESTORED,MAKELPARAM(640,486));
    }
    touche(VK_ESCAPE,true);a.pas();
    exiger(v.pause&&v.vol.course.defi().etat().tick==0,"Pause");
    touche(VK_ESCAPE,true);
    const bool mesurer=GetEnvironmentVariableW(L"RICOCHEY_QA_CADENCE",nullptr,0)>0;
    exiger(!mesurer||(!direct&&!texture&&!captures),"Cadence reservee au banc WARP hors ecran");
    const bool continu=mesurer||((direct||texture)&&!captures);
    using Chrono=std::chrono::steady_clock;
    unsigned images=0,pasImage=0;
    Chrono::time_point debut;
    unsigned photos=0;
    for(unsigned i=0;i<2018;++i){
        if(mesurer&&!pasImage)debut=Chrono::now();
        if(padSon&&i==1){
            pad(XINPUT_GAMEPAD_START);a.pas();
            exiger(v.pause&&v.vol.course.defi().etat().tick==1,"Pause manette");
            pad();pad(XINPUT_GAMEPAD_START);pad();exiger(!v.pause,"Reprise manette");
        }
        if(v.vol.perdu()){
            if(padSon){pad();pad(XINPUT_GAMEPAD_A);pad();}
            else touche('R',true);
        }
        const auto o=v.vol.suivant();
        if(padSon)pad((o.avance?XINPUT_GAMEPAD_A:0)|(o.action?XINPUT_GAMEPAD_X:0),o.x,o.y);
        else {
            SendMessageW(f,WM_MOUSEMOVE,0,MAKELPARAM(o.x,o.y+(direct?36:0)));
            if(o.avance!=v.avance)touche(VK_SPACE,o.avance);
            if(o.action!=v.action)touche(VK_RETURN,o.action);
        }
        a.pas();
        if(continu){
            if(++pasImage==2||v.vol.arret()){
                if(direct||texture){v.rendre();++images;pasImage=0;continue;}
                const auto departRendu=Chrono::now();
                v.rendre();
                const double renduMs=virageslocal::ms(departRendu);
                SendMessageW(f,WM_PRINTCLIENT,reinterpret_cast<WPARAM>(dc),PRF_CLIENT);
                GdiFlush();
                const auto ms=std::chrono::duration<double,std::milli>(Chrono::now()-debut).count();
                std::printf("CADENCE WARP %u %u %.6f\n",++images,pasImage,ms);
                if(images==1||images==262)std::printf("PROFIL rendu %u %.6f\n",images,renduMs);
                pasImage=0;
            }
        }else if(v.vol.temoin->photo()){
            const auto nom="Vol-"+std::to_string(v.vol.course.defi().etat().tick);
            std::vector<unsigned char> rgb;
            v.rendre(captures?&rgb:nullptr);
            if(captures){
                exiger(rgb.size()==640*414*3,"Capture RGB");
                std::ofstream brut(log.parent_path()/(nom+".rgb"),std::ios::binary);
                brut.write(reinterpret_cast<const char*>(rgb.data()),rgb.size());brut.close();
                exiger(bool(brut),"Ecriture RGB");
            }
            if(!direct&&!texture)photo(nom);
            ++photos;
        }
    }
    exiger(v.vol.arrivee()&&(continu?images==1010:photos==8),"Arrivee manquante");
    if(texture){
        exiger(!v.direct&&v.gpu->target&&v.gpu->view&&v.bgr.empty(),"Cible de texture");
        exiger(v.gpu->lectures==(captures?8u:0u)&&(captures||!v.gpu->staging),"Lectures de texture");
        v.gpu->terminerTexture();
        std::printf("HORS_ECRAN images=%u lectures=%u presents=0 fin_gpu=1\n",images+photos,v.gpu->lectures);
    }
    if(direct){
        exiger(v.direct->presents==(captures?8u:1010u)&&v.gpu->lectures==(captures?8u:0u),"Present ou lecture CPU");
        exiger(captures||(!v.gpu->staging&&!v.gpu->target&&v.bgr.empty()),"Tampon CPU inattendu");
    }
    if(padSon){
        exiger(v.vol.sons==27,"Nombre de sons");
        pad(XINPUT_GAMEPAD_Y);
        exiger(!virageslocal::Session::crete(),"Effet au menu");
        exiger(a.confort==muetQA&&a.muet==muetQA,"Options modifiees");
        std::puts(muetQA?"PASS pad Confort et muet, 27 evenements silencieux":
                         "PASS pad Y, stick, A, X, Menu, reprise, 27 PCM, silence");
    }else touche('T',true);
    exiger(!a.actif&&!a.virages&&!IsWindowVisible(f)&&!a.profilVitesse&&!a.point,"Retour au titre");
    exiger(!enfant||!IsWindow(enfant),"Surface orpheline");
    SendMessageW(f,WM_SIZE,SIZE_RESTORED,MAKELPARAM(640,414));
    photo("Retour");
    touche('V',true);a.verifierVirages();exiger(a.actif&&a.virages,"Raccourci V");
    if(direct)a.virages->rendre(nullptr,true); // Réouverture avec le même intervalle que le jeu.
    touche('T',true);
    exiger(!std::filesystem::exists(log.parent_path()/L"ProfilAbsent"),"Ecriture de profil");
    SelectObject(dc,old);DeleteObject(bmp);DeleteDC(dc);DestroyWindow(f);
    std::puts("PASS menu, pause, perte, R, arrivee, T, titre, V, profil absent");
    std::fflush(stdout);return 0;
}
#endif
#ifdef RICOCHEY_CANDIDAT_VOYAGE
// Même chemin WM_KEYDOWN et même file que le candidat interactif.
// Chaque exécution crée son propre profil, distinct de celui de C1.
int essaiRepriseEnCours(HINSTANCE programme,const std::filesystem::path& log,bool afficher,bool warp){
    using Horloge=std::chrono::steady_clock;
    std::ofstream out(log);
    if(!out)throw std::runtime_error("Journal de reprise inaccessible");
    const auto verifier=[](bool ok,const char* erreur){if(!ok)throw std::runtime_error(erreur);};
    const auto racine=std::filesystem::temp_directory_path()/
        (L"Ricochey-reprise-C1-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64()));
    verifier(CreateDirectoryW(racine.c_str(),nullptr)!=0,"Profil de controle non isole");
    struct Nettoyer {
        std::filesystem::path chemin;
        ~Nettoyer(){std::error_code ec;std::filesystem::remove_all(chemin,ec);}
    } nettoyage{racine};
    Application a(racine/L"Voyage-Prisme.sauve",true);
    a.tailleCapture=a.controleReprise=true;
    a.graineRecette=0x5ba9df300001ULL;
    const auto f=creerFenetre(programme,a);
    struct Fermer {HWND f;~Fermer(){if(IsWindow(f))DestroyWindow(f);}} fermer{f};
    LASTINPUTINFO repos{sizeof(LASTINPUTINFO)};
    if(afficher){
        verifier(GetLastInputInfo(&repos)&&(warp||GetTickCount()-repos.dwTime>5000),"PC actif");
        SetWindowLongPtrW(f,GWL_EXSTYLE,GetWindowLongPtrW(f,GWL_EXSTYLE)|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW);
    }
    const auto libre=[&]{
        if(!afficher)return;
        LASTINPUTINFO entree{sizeof(LASTINPUTINFO)};
        verifier(GetLastInputInfo(&entree)&&entree.dwTime==repos.dwTime&&GetForegroundWindow()!=f,
                 "Interruption utilisateur");
    };
    const auto taille=[&](int largeur,int hauteur){
        if(!afficher)return;
        libre();
        RECT r{0,0,largeur,hauteur};
        verifier(AdjustWindowRectEx(&r,WS_OVERLAPPEDWINDOW,TRUE,DWORD(GetWindowLongPtrW(f,GWL_EXSTYLE)))&&
                 SetWindowPos(f,nullptr,18,18,r.right-r.left,r.bottom-r.top,SWP_NOZORDER|SWP_NOACTIVATE|SWP_FRAMECHANGED),
                 "Redimensionnement impossible");
    };
    const auto titre=[&](bool occupe){
        wchar_t texte[512]{};
        verifier((afficher||!IsWindowVisible(f))&&GetWindowTextW(f,texte,512)>0,"Titre masque inaccessible");
        const std::wstring_view nom(texte);
        verifier(nom.find(L"0.1.11 (56)")!=nom.npos&&nom.find(L"Voyage C1")!=nom.npos&&
                 (nom.find(L"ECRITURE EN COURS")!=nom.npos)==occupe,"Titre C1 incorrect");
    };
    const auto touche=[&](WPARAM code){
        SendMessageW(f,WM_KEYDOWN,code,0);
        SendMessageW(f,WM_KEYUP,code,0);
    };
    verifier(!a.profilVitesse&&!a.actif&&a.lectureV3.etat==Application::E::Absent,"Depart non isole");
    titre(false);
    SendMessageW(f,WM_SIZE,SIZE_RESTORED,MAKELPARAM(1280,828));
    touche('1');
    gel::Zone parcours(gel::Phase::boucle,gel::Phase::sortie);
    verifier(a.actif&&a.fileV3&&a.jeu.pointVoyageLoot()&&a.jeu.pointVoyageLoot()->graine==a.graineRecette,
             "Depart de campagne V3 absent");
    if(afficher){
        taille(640,414);libre();
        ShowWindow(f,SW_SHOWNOACTIVATE);UpdateWindow(f);libre();
        verifier(IsWindowVisible(f),"Fenetre masquee");
        out<<"FENETRE visible sans activation, profil temporaire, commandes locales"<<std::endl;
    }
    using Avis=win::AvisSauvegarde;
    const auto fichier=racine/L"Voyage-Prisme-Loot3.sauve";
    const auto octets=[&]{
        std::ifstream flux(fichier,std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(flux),{});
    };
    const auto ms=[](auto t){return std::chrono::duration<double,std::milli>(Horloge::now()-t).count();};
    const auto photo=[&](const wchar_t* nom,const wchar_t* texte){
        gel::Zone capture(gel::Phase::capture);
        a.dessiner(0.f,true,false);
        verifier(a.cockpit.aideAffichee()==texte&&a.cockpit.aideComplete(),"Avis absent ou tronque");
        verifier(a.rendu->couleurs(log.parent_path()/nom)>500,"Capture WARP vide");
    };
    const auto pomper=[&]{
        libre();
        a.situation();
        gel::Zone pompe(gel::Phase::pompe);
        MSG m{};
        while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){
            verifier(m.message!=WM_QUIT,"Fermeture anticipee");
            TranslateMessage(&m);DispatchMessageW(&m);
        }
        if(gel::actif)gel::actif->pompes.fetch_add(1,gel::relache);
    };
    win::Moteur::MesureAffichage mesure;
    double picImage=0.;
    double sommeImages=0.;unsigned nombreImages=0;
    const auto image=[&]{
        if(!afficher)return;
        libre();
        const auto t=Horloge::now();
        a.dessiner(0.f,true,true);
        picImage=std::max(picImage,ms(t));
        sommeImages+=ms(t);++nombreImages;
        libre();
    };
    for(char cas:{'R','T','E','F'}){
        const bool erreur=cas=='E',fermeture=cas=='F';
        const char ordre=cas=='T'?'T':'R';
        const int suite=fermeture?Application::FermerApresDepot:ordre=='T'?Titre:Rejouer;
        {
            gel::Zone moteur(gel::Phase::moteur);
            if(!a.rendu)a.rendu=std::make_unique<win::Moteur>(f,!afficher||warp,ressources());
        }
        const auto gpu=renduvirages::identifierDXGI(a.rendu->peripheriqueQA(),afficher&&!warp);
        verifier(!gpu.refus&&a.rendu->warp()==(!afficher||warp),"Adaptateur non admissible");
        out<<"CAS_ADAPTATEUR "<<cas<<' '<<gpu.ligne<<std::endl;
        if(afficher){
            a.rendu->mesureAffichage=&mesure;
            taille(640,414);
            SendMessageW(f,WM_SIZE,SIZE_RESTORED,MAKELPARAM(640,414));
            image();
            // La simulation garde le format du parcours témoin.
            SendMessageW(f,WM_SIZE,SIZE_RESTORED,MAKELPARAM(1280,828));
        }
        const auto avant=octets();
        std::optional<win::Poignee> verrou;
        if(erreur){
            // Garder le vrai V3 lisible tout en refusant MoveFileEx.
            verrou.emplace(CreateFileW(fichier.c_str(),GENERIC_READ,FILE_SHARE_READ,
                nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr));
            verifier(bool(*verrou),"Verrou de controle absent");
        }
        const auto precedent=a.depotV3.lire().point;
        verifier(precedent&&precedent==a.jeu.pointVoyageLoot(),"Point initial different du disque");
        const int section=precedent->reprise.section;
        Horloge::time_point debut;
        double pasMs=0.;
        int pasMesures=0;
        for(int i=0;i<120*90&&a.jeu.etat().Stage==section;++i){
            if(afficher&&i%60==0){
                pomper();
                // Parcours accéléré, une présentation tous les 60 pas hors attente.
                SendMessageW(f,WM_SIZE,SIZE_RESTORED,MAKELPARAM(640,414));
                image();
                SendMessageW(f,WM_SIZE,SIZE_RESTORED,MAKELPARAM(1280,828));
            }
            const auto cmd=a.jeu.pilote();
            const auto x=std::lround((1.+cmd.PaddleX)*a.w*.5),y=std::lround((1.-cmd.PaddleY)*a.h*.5);
            SendMessageW(f,WM_MOUSEMOVE,0,MAKELPARAM(x,y));
            if(a.jeu.etat().bBallStuck)SendMessageW(f,WM_KEYUP,VK_SPACE,0);
            if(!a.avanceBis)SendMessageW(f,WM_KEYDOWN,VK_SPACE,0);
            debut=Horloge::now();
            verifier(a.pas(),"Progression interrompue avant le sas");
            pasMs+=ms(debut);++pasMesures;
        }
        out<<"CALCUL_C1 "<<cas<<" pas="<<pasMesures<<" total_ms="<<pasMs<<std::endl;
        const auto suivant=a.jeu.pointVoyageLoot();
        verifier(suivant&&suivant->reprise.section==section+1&&a.lectureV3.point==suivant,"Sas non franchi");
        const auto tick=a.jeu.etat().Tick;
        verifier(a.pas()&&a.jeu.etat().Tick==tick+1,"Pas suivant bloque");
        titre(true);
        verifier(a.depotV3.lire().point==precedent&&a.fileV3->occupee(),"Ecriture deja terminee avant commande");
        if(afficher){
            out<<"VOL "<<cas<<" sas="<<section+2<<" tick="<<tick<<" ok="<<mesure.ok<<" autres="<<mesure.autres
               <<" present_max_ms="<<mesure.maxMs<<" image_max_ms="<<picImage<<std::endl;
            picImage=0.;mesure={};
        }
        const auto commande=Horloge::now();
        touche(ordre);
        if(fermeture)SendMessageW(f,WM_CLOSE,0,0);
        const auto retour=ms(commande);
        verifier(retour<250&&a.suiteV3==suite&&a.fileV3->occupee(),"Commande bloquante");
        const auto etat=a.jeu.sauvegardeVoyage();
        const auto figer=[&]{
            verifier(IsWindow(f)&&a.actif&&a.suiteV3==suite&&!a.pas()&&a.jeu.etat().Tick==tick+1&&
                a.jeu.sauvegardeVoyage()==etat&&!a.lancer&&!a.avanceBis&&!a.clic,"Navigation prematuree");
        };
        // Les raccourcis concurrents ne changent ni le choix ni les commandes du prochain vol.
        touche(ordre);touche(ordre=='R'?'T':'R');touche('2');touche(VK_ESCAPE);
        SendMessageW(f,WM_KEYDOWN,VK_SPACE,0);
        SendMessageW(f,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(100,100));
        SendMessageW(f,WM_COMMAND,Infini,0);
        XINPUT_GAMEPAD pad{};a.routerPad(pad,0,true);
        pad.wButtons=XINPUT_GAMEPAD_A|XINPUT_GAMEPAD_Y;a.routerPad(pad,0,true);
        if(fermeture)SendMessageW(f,WM_CLOSE,0,0);
        const auto dimensions=ordre=='T'?MAKELPARAM(440,680):MAKELPARAM(640,414);
        const auto avantMessage=Horloge::now();
        verifier(PostMessageW(f,WM_SIZE,SIZE_RESTORED,dimensions)!=0,"Envoi WM_SIZE");
        pomper();a.avancerAttenteV3();figer();
        const auto tailleMs=ms(commande);
        const auto pompeMs=ms(avantMessage);
        wchar_t titreAttente[512]{};
        GetWindowTextW(f,titreAttente,512);
        verifier(tailleMs<300&&a.w==LOWORD(dimensions)&&a.h==HIWORD(dimensions)&&
                 a.avisV3==Avis::EnCours&&std::wstring_view(titreAttente).starts_with(L"Sauvegarde en cours…")&&
                 a.fileV3->occupee()&&octets()==avant,"Fenetre en attente non reactive");
        if(afficher){
            const auto avantTaille=Horloge::now();
            taille(LOWORD(dimensions),HIWORD(dimensions));
            out<<"FORMAT_C1 "<<cas<<" pompe_ms="<<pompeMs<<" fenetre_ms="<<ms(avantTaille)<<std::endl;
            image();
        }
        if(cas=='R'||cas=='T'){
            photo(cas=='R'?L"Attente-R.bmp":L"Attente-T.bmp",L"Sauvegarde en cours…");
        }
        if(afficher)SendMessageW(f,WM_SIZE,SIZE_RESTORED,dimensions);
        else if(fermeture||cas=='R')SendMessageW(f,WM_SIZE,SIZE_MINIMIZED,0);
        else SendMessageW(f,WM_SIZE,SIZE_RESTORED,MAKELPARAM(1280,828));
        const auto attendre=[&]{
            const auto limite=Horloge::now()+std::chrono::seconds(10);
            int tours=0;
            while(a.suiteV3&&a.avisV3!=Avis::Echec){
                verifier(Horloge::now()<limite,"Attente interminable");
                pomper();figer();
                if(cas=='R'&&!a.w&&!a.fileV3->occupee()){
                    a.avancerAttenteV3();figer();
                    SendMessageW(f,WM_SIZE,SIZE_RESTORED,MAKELPARAM(440,680));
                }
                if(afficher&&a.suiteV3!=Application::FermerApresDepot&&!a.fileV3->occupee())
                    SendMessageW(f,WM_SIZE,SIZE_RESTORED,MAKELPARAM(1280,828));
                a.avancerAttenteV3();
                if(a.suiteV3&&a.avisV3!=Avis::Echec){
                    image();
                    gel::Zone pauseDisque(gel::Phase::attente);
                    ++tours;MsgWaitForMultipleObjectsEx(0,nullptr,16,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
                }
            }
            return tours;
        };
        const auto tours=attendre();
        verifier(Horloge::now()-debut>=DelaiControle,"Resultat anticipe");
        out<<"CAS "<<cas<<" commande_ms="<<retour<<" WM_SIZE_ms="<<tailleMs
           <<" tours="<<tours<<" resultat_ms="<<ms(debut)<<std::endl;
        if(afficher){
            out<<"ATTENTE "<<cas<<" ok="<<mesure.ok<<" autres="<<mesure.autres
               <<" present_max_ms="<<mesure.maxMs<<" image_max_ms="<<picImage<<std::endl;
            verifier(mesure.ok&&mesure.autres==0,"Presentation DXGI incomplete");
            picImage=0.;mesure={};
        }
        if(erreur){
            figer();
            verifier(a.avisV3==Avis::Echec&&a.echecV3&&a.fileV3->erreur()&&
                     a.depotV3.lire().point==precedent&&octets()==avant,"Point precedent perdu");
            SendMessageW(f,WM_KEYDOWN,'R',1LL<<30);touche('T');
            verifier(a.avisV3==Avis::Echec&&!a.fileV3->occupee(),"Nouvelle tentative involontaire");
            photo(L"Attente-Erreur.bmp",L"Sauvegarde impossible");
            image();
            verrou.reset();
            const auto nouvelEssai=Horloge::now();
            touche('R');touche('R');touche('T');figer();
            verifier(a.fileV3->occupee()&&a.avisV3==Avis::EnCours,"Nouvel essai absent");
            attendre();
            verifier(Horloge::now()-nouvelEssai>=DelaiControle,"Nouvel essai premature");
            if(afficher){
                out<<"REESSAI E ok="<<mesure.ok<<" autres="<<mesure.autres
                   <<" present_max_ms="<<mesure.maxMs<<" image_max_ms="<<picImage<<std::endl;
                verifier(mesure.ok&&mesure.autres==0,"Presentation DXGI incomplete au nouvel essai");
                picImage=0.;mesure={};
            }
            out<<"OK refus de remplacement, ancien point intact, nouvel essai ms="<<ms(nouvelEssai)<<std::endl;
        }
        verifier(!a.suiteV3&&a.avisV3==Avis::Aucun&&!a.fileV3->occupee()&&!a.echecV3&&
                 a.depotV3.lire().point==suivant&&a.lectureV3.point==suivant&&
                 octets()==voyage::loot::encoder(*suivant),"Point durable absent apres commande");
        // Exclusivement les points du profil artificiel de cette recette.
        if(afficher&&GetEnvironmentVariableW(L"RICOCHEY_QA_TEMOINS_C1",nullptr,0)>0)
            std::filesystem::copy_file(fichier,log.parent_path()/(std::string("temoin-")+cas+".sauve"));
        if(fermeture){
            MSG fin{};
            verifier(!IsWindow(f)&&PeekMessageW(&fin,nullptr,WM_QUIT,WM_QUIT,PM_REMOVE)&&
                     win::DepotVoyageV3(racine).lire().point==suivant,"Fermeture incorrecte");
            out<<(afficher?"OK WM_CLOSE prioritaire, dernier sas relu apres fermeture":
                          "OK WM_CLOSE prioritaire, fenetre reduite, dernier sas relu apres fermeture")<<std::endl;
            break;
        }
        titre(false);
        if(ordre=='T'){
            verifier(!a.actif&&a.sasPrincipal()==section+2,"Mauvais point au retour au titre");
            touche('1');
        }
        verifier(a.actif&&!a.pause&&a.jeu.pointVoyageLoot()==suivant&&a.jeu.etat().Travel==0.&&
                 a.jeu.sauvegardeVoyage()==suivant->reprise,"Reprise au mauvais point");
        if(cas=='R'&&!afficher){
            verifier(a.jeu.monde()==FVector2D{360,480},"Reprise minimisee sans dimensions portrait");
            SendMessageW(f,WM_SIZE,SIZE_RESTORED,MAKELPARAM(1280,828));
            // R hors écriture conserve le chemin immédiat et le format courant.
            touche('R');
            verifier(!a.suiteV3&&a.jeu.monde().X>a.jeu.monde().Y&&a.jeu.sauvegardeVoyage()==suivant->reprise,
                     "Reprise ordinaire alteree");
            out<<"OK reprise apres restauration en portrait puis R immediat en paysage"<<std::endl;
        }
        out<<"OK "<<ordre<<" sas="<<section+2<<" tick="<<suivant->reprise.tick
           <<" delai_worker_ms="<<DelaiControle.count()<<" repetitions ignorees"<<std::endl;
    }
    verifier(!IsWindow(f)&&!a.profilVitesse,"Recette non isolee");
    if(afficher)out<<"DESSINS_C1 nombre="<<nombreImages<<" total_ms="<<sommeImages<<std::endl;
    return 0;
}
#endif
#if defined(RICOCHEY_VOYAGE_VIRAGE) && !defined(RICOCHEY_VOYAGE_DIRECT)
#include "EnduranceVoyage.hpp"
#endif
int application(HINSTANCE programme,int montrer,bool warp
#ifdef RICOCHEY_KIT_ESSAI
                ,const win::ProfilEssai& profil
#endif
#ifdef RICOCHEY_CANDIDAT_VOYAGE
                ,bool controleReprise
#endif
#ifdef RICOCHEY_MENU_VIRAGES
                ,virageslocal::Sortie mode
#endif
){
#ifdef RICOCHEY_KIT_ESSAI
    Application a(profil.dossier/L"Voyage-Prisme.sauve",true);
#elif defined(RICOCHEY_CANDIDAT_VOYAGE)
    Application a(std::filesystem::temp_directory_path()/L"Ricochey-Voyage-C1"/L"Voyage-Prisme.sauve",true);
    a.controleReprise=controleReprise;
#elif defined(RICOCHEY_MENU_VIRAGES)
    // Profil de travail distinct pour les modes classiques, jamais celui du joueur.
#ifdef RICOCHEY_VOYAGE_VIRAGE
    Application a(std::filesystem::temp_directory_path()/L"Ricochey-Voyage-Local"/L"Voyage-Prisme.sauve",true);
#else
    Application a(std::filesystem::temp_directory_path()/L"Ricochey-Virages-Local"/L"Voyage-Prisme.sauve",true);
#endif
    a.preparerVirages(mode);
#else
    Application a(win::destinationVoyage(),true);
    a.lireCroisiere();
#endif
    win::XInput manette;
    a.sourceDialogues=&manette;
    const auto f=creerFenetre(programme,a);
    a.afficherPoint();
    // L'écran d'attente ne joue pas, n'exécute pas la démo et ne sauvegarde rien.
    if(!a.jeu.demarrerVoyage())throw std::runtime_error("Le Voyage est indisponible");
    son::ouvrir();son::volumes(.7f,.55f);
    struct SortieAudio{~SortieAudio(){son::fermer();}} sortie;
    ShowWindow(f,montrer);UpdateWindow(f);
    using Horloge=std::chrono::steady_clock;
    auto ancien=Horloge::now(), titre=ancien;
    win::HorlogePas cadence;
    gel::Zone session(gel::Phase::boucle,gel::Phase::sortie);
    for(;;){
        gel::Zone boucle(gel::Phase::boucle);
#if defined(RICOCHEY_CANDIDAT_VOYAGE) || defined(RICOCHEY_VOYAGE_DIRECT)
        a.situation();
#endif
        {
            gel::Zone pompe(gel::Phase::pompe);
            MSG message;
            while(PeekMessageW(&message,nullptr,0,0,PM_REMOVE)){
                if(message.message==WM_QUIT)return 0;
                TranslateMessage(&message);DispatchMessageW(&message);
            }
            if(gel::actif)gel::actif->pompes.fetch_add(1,gel::relache);
        }
        auto maintenant=Horloge::now();
#ifdef RICOCHEY_MENU_VIRAGES
        a.verifierVirages();
        if(a.virages){
            DWORD provenance=0;
            const auto entreePad=manette.echantillon(provenance);
            a.routerPad(entreePad,provenance,GetForegroundWindow()==f&&!IsIconic(f));
            if(!a.virages)continue;
            cadence.ajouter(std::chrono::duration<double>(maintenant-ancien).count());ancien=maintenant;
            while(cadence.prelever())a.pas();
            if(a.w&&a.h&&!IsIconic(f)){
                a.virages->rendre();InvalidateRect(f,nullptr,FALSE);UpdateWindow(f);
                if(a.virages->direct&&!a.virages->direct->occulte)continue;
            }
            MsgWaitForMultipleObjectsEx(0,nullptr,8,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
            continue;
        }
#endif
        {
            gel::Zone lecture(gel::Phase::entrees);
            DWORD source=0;
            const auto pad=manette.echantillon(source);
            a.routerPad(pad,source,GetForegroundWindow()==f&&!IsIconic(f));
        }
#ifdef RICOCHEY_MENU_VIRAGES
        a.verifierVirages();
        if(a.virages)continue; // Y vient d'ouvrir Virages, éviter le moteur classique.
#endif
#if defined(RICOCHEY_CANDIDAT_VOYAGE) || defined(RICOCHEY_VOYAGE_DIRECT)
        if(a.suiteV3){
            a.avancerAttenteV3();
            if(a.suiteV3){
                if(a.w&&a.h&&!IsIconic(f)&&a.rendu)a.dessiner(0.f);
                gel::Zone pauseDisque(gel::Phase::attente);
                MsgWaitForMultipleObjectsEx(0,nullptr,16,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
            }
            // Ne jamais rattraper en simulation le temps passé sur le disque.
            cadence.reinitialiser();ancien=Horloge::now();
            continue;
        }
#endif
        if(!a.w||!a.h||!a.actif){
            cadence.reinitialiser();ancien=maintenant;
            gel::Zone repos(gel::Phase::repos);
            if(manette.supportee())
                MsgWaitForMultipleObjectsEx(0,nullptr,manette.branchee()?16:125,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
            else WaitMessage();
            continue;
        }
#if defined(RICOCHEY_CANDIDAT_VOYAGE) || defined(RICOCHEY_VOYAGE_DIRECT)
        a.situation(); // tenir compte du menu traité pendant cette pompe
#endif
        if(!a.rendu){
            gel::Zone moteur(gel::Phase::moteur);
            a.rendu=std::make_unique<win::Moteur>(f,warp,ressources());
        }
        const auto elapsed=std::chrono::duration<double>(maintenant-ancien).count();
        cadence.ajouter(elapsed);
        ancien=maintenant;
        while(a.actif&&cadence.prelever())a.pas();
        if(!a.actif)continue;
        if(maintenant-titre>=std::chrono::milliseconds(200)){
            titre=maintenant;
            a.afficherTitreVol();
        }
        a.dessiner(float(elapsed));
    }
}
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR,int montrer){
#ifdef RICOCHEY_KIT_ESSAI
    // Pas d'accès aux options de laboratoire qui acceptent un chemin arbitraire.
    bool warp=false,diagnostic=false;
    int n=0;
    auto arguments=CommandLineToArgvW(GetCommandLineW(),&n);
    if(!arguments)return 2;
    for(int i=1;i<n;++i){
        const auto arg=std::wstring_view(arguments[i]);
        if(arg==L"--warp")warp=true;
        else if(arg==L"--diagnostic-gel")diagnostic=true;
        else {LocalFree(arguments);return 2;}
    }
    LocalFree(arguments);
    try{
        win::ProfilEssai profil;
        gel::Journal journal;
        if(diagnostic&&!journal.ouvrir(profil.dossier)){
            if(!warp)MessageBoxW(nullptr,L"Journal de test indisponible. Conservez ou renommez Gel-C1.csv dans le dossier de test.",TitrePont,MB_ICONWARNING);
            return 4;
        }
        try{return application(instance,montrer,warp,profil);}
        catch(const std::exception& e){
            if(!warp)MessageBoxA(nullptr,e.what(),"Ricochey QA",MB_ICONERROR);
            return 5;
        }
    }catch(const std::exception&){
        if(!warp)MessageBoxW(nullptr,L"Dossier de test indisponible ou redirigé. Le jeu reste fermé afin de préserver vos sauvegardes.",TitrePont,MB_ICONERROR);
        return 3;
    }
#else
    bool cycle=false;
#if defined(RICOCHEY_VOYAGE_VIRAGE) && !defined(RICOCHEY_VOYAGE_DIRECT)
    bool endurance=false;
#endif
#ifdef RICOCHEY_CANDIDAT_VOYAGE
    bool controleReprise=false,essaiEnCours=false,affichageReprise=false,ondes=false,visions=false,rythme=false,demoContinue=false;
#elif defined(RICOCHEY_VOYAGE_DIRECT)
    constexpr bool essaiEnCours=false;
#endif
#if defined(RICOCHEY_CANDIDAT_VOYAGE) || defined(RICOCHEY_VOYAGE_DIRECT)
    bool diagnostic=false;
#endif
#ifdef RICOCHEY_MENU_VIRAGES
    bool gpu=false,warpDirect=false,captures=false,texture=false;
    FILE* journalVirages=nullptr;
#endif
    bool test=false,warp=false,repriseTest=false,accueilTest=false,cockpitTest=false,demoTest=false,demoTempsReel=false,manetteTest=false,musiqueTest=false;
    std::filesystem::path log=L"Ricochey-Essai.txt";
    int n=0;
    auto arguments=CommandLineToArgvW(GetCommandLineW(),&n);
    for(int i=1;i<n;++i){
        const auto ac=std::wstring_view(arguments[i]);
#ifdef RICOCHEY_MENU_VIRAGES
        if(ac==L"--essai-virages"){cycle=true;continue;}
        if(ac==L"--virages-gpu"){gpu=true;continue;}
        if(ac==L"--virages-warp-direct"){warpDirect=true;continue;}
        if(ac==L"--virages-texture"){texture=true;continue;}
        if(ac==L"--capture-virages"){captures=true;continue;}
#endif
#if defined(RICOCHEY_VOYAGE_VIRAGE) && !defined(RICOCHEY_VOYAGE_DIRECT)
        if(ac==L"--essai-endurance"){endurance=true;continue;}
#endif
#if defined(RICOCHEY_CANDIDAT_VOYAGE) || defined(RICOCHEY_VOYAGE_DIRECT)
        if(ac==L"--diagnostic-gel"){diagnostic=true;continue;}
#endif
#ifdef RICOCHEY_CANDIDAT_VOYAGE
        if(ac==L"--essai-ondes"){ondes=true;continue;}
        if(ac==L"--essai-visions"){visions=true;continue;}
        if(ac==L"--essai-rythme"){rythme=true;continue;}
        if(ac==L"--essai-demo-continue"){demoContinue=true;continue;}
        if(ac==L"--controle-reprise"){controleReprise=true;continue;}
        if(ac==L"--essai-attente-affichee"){affichageReprise=essaiEnCours=true;continue;}
        if(ac==L"--essai-reprise-en-cours"){essaiEnCours=true;continue;}
#endif
        if(ac==L"--essai")test=true;
        else if(ac==L"--essai-reprise")repriseTest=true;
        else if(ac==L"--essai-accueil")accueilTest=true;
        else if(ac==L"--essai-cockpit")cockpitTest=true;
        else if(ac==L"--essai-demo")demoTest=true;
        else if(ac==L"--essai-demo-temps-reel")demoTest=demoTempsReel=true;
        else if(ac==L"--essai-manette")manetteTest=true;
        else if(ac==L"--essai-musique-infini")musiqueTest=true;
        else if(ac==L"--warp")warp=true;
        else if(ac==L"--journal"&&i+1<n)log=arguments[++i];
#ifdef RICOCHEY_VOYAGE_DIRECT
        // Une ancienne commande du laboratoire ne doit jamais ouvrir le profil public.
        else {LocalFree(arguments);return 2;}
#endif
    }
    LocalFree(arguments);
#ifdef RICOCHEY_CANDIDAT_VOYAGE
    if(ondes||visions||rythme||demoContinue){
        if(!warp||int(ondes)+int(visions)+int(rythme)+int(demoContinue)!=1||diagnostic||controleReprise||essaiEnCours||
           endurance||test||repriseTest||
           accueilTest||cockpitTest||demoTest||manetteTest||musiqueTest)return 2;
        try{
            if(ondes)return essaiOndes(log);
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            if(demoContinue)return essaiDemoContinue(log);
            return rythme?essaiRythme(log):essaiVisions(log);
#else
            return 2;
#endif
        }
        catch(const std::exception& e){std::ofstream(log,std::ios::app)<<"ECHEC "<<e.what()<<'\n';return 2;}
    }
    if((controleReprise||essaiEnCours)&&(endurance||test||repriseTest||accueilTest||cockpitTest||demoTest||manetteTest||musiqueTest))return 2;
    if(essaiEnCours&&!controleReprise)return 2;
#elif defined(RICOCHEY_VOYAGE_DIRECT)
    if(diagnostic&&(test||repriseTest||accueilTest||cockpitTest||demoTest||manetteTest||musiqueTest))return 2;
#endif
#if defined(RICOCHEY_CANDIDAT_VOYAGE) || defined(RICOCHEY_VOYAGE_DIRECT)
    gel::Journal journal;
    if(diagnostic){
        try{
            if(essaiEnCours&&log.filename()==L"Gel-C1.csv")return 2;
            const auto dossier=essaiEnCours?log.parent_path():std::filesystem::temp_directory_path()/L"Ricochey-Voyage-C1";
            if(!journal.ouvrir(dossier)){
                if(!essaiEnCours)MessageBoxW(nullptr,L"Journal indisponible. Conservez ou renommez le fichier Gel-C1.csv dans %TEMP%\\Ricochey-Voyage-C1 avant de relancer le diagnostic.",TitrePont,MB_OK|MB_ICONWARNING);
                return 3;
            }
        }catch(const std::exception&){return 3;}
    }
#endif
#ifdef RICOCHEY_CANDIDAT_VOYAGE
    if(essaiEnCours){
        try{return essaiRepriseEnCours(instance,log,affichageReprise,warp);}
        catch(const std::exception& e){std::ofstream(log,std::ios::app)<<"ECHEC "<<e.what()<<'\n';return 2;}
    }
#endif
#if defined(RICOCHEY_VOYAGE_VIRAGE) && !defined(RICOCHEY_VOYAGE_DIRECT)
    if(endurance){
        if(cycle||test||repriseTest||accueilTest||cockpitTest||demoTest||manetteTest||musiqueTest)return 2;
#ifdef RICOCHEY_MENU_VIRAGES
        if(gpu||warpDirect||captures||texture)return 2;
#endif
        try{return essaiEndurance(instance,log,warp);}
        catch(const std::exception& e){std::ofstream(log,std::ios::app)<<"ECHEC "<<e.what()<<'\n';return 2;}
    }
#endif
    try {
#ifdef RICOCHEY_MENU_VIRAGES
        using virageslocal::Sortie;
        const bool classique=test||repriseTest||accueilTest||cockpitTest||demoTest||manetteTest||musiqueTest;
        // La copie GDI de chaque image est réservée au témoin historique caché.
        const auto mode=texture?(gpu?Sortie::TextureMateriel:Sortie::TextureWARP):
            gpu?Sortie::Materiel:cycle&&!warpDirect?Sortie::CaptureWARP:Sortie::DirectWARP;
        if(cycle||!classique){
            if(!cycle&&log==L"Ricochey-Essai.txt"){
                log=std::filesystem::temp_directory_path()/(L"Ricochey-DXGI-"+std::to_wstring(GetCurrentProcessId())+
                    L"-"+std::to_wstring(GetTickCount64())+L".log");
            }
            const auto acces=mode==Sortie::CaptureWARP?L"w":L"wx";
            if(_wfreopen_s(&journalVirages,log.c_str(),acces,stdout)!=0)
                throw std::runtime_error("Journal DXGI inaccessible ou deja existant");
        }
        if((texture&&(!cycle||warpDirect))||(gpu&&(warpDirect||warp))||(captures&&!cycle)||((gpu||warpDirect||cycle)&&classique))
            throw std::runtime_error("Options Virages incompatibles");
        if(cycle)return cycleVirages(instance,log,mode,captures);
#endif
#if defined(RICOCHEY_QA) && RICOCHEY_QA
        if(musiqueTest)return essaiMusique(instance,log);
#else
        if(musiqueTest)return 2;
#endif
        return manetteTest?essaiManette(instance,warp,log):demoTest?essaiDemo(instance,warp,log,demoTempsReel):cockpitTest?essaiCockpit(instance,warp,log):accueilTest?essaiAccueil(instance,log):repriseTest?essaiReprise(log):test?essai(warp,log):application(instance,montrer,warp
#ifdef RICOCHEY_CANDIDAT_VOYAGE
            ,controleReprise
#endif
#ifdef RICOCHEY_MENU_VIRAGES
            ,mode
#endif
        );}
    catch(const std::exception& e){
#ifdef RICOCHEY_MENU_VIRAGES
        if(journalVirages){
            std::fprintf(journalVirages,"ECHEC %s\n",e.what());
            std::fflush(journalVirages);
        }
        if(cycle)return 2;
#endif
        if(cycle||test||repriseTest||accueilTest||cockpitTest||demoTest||manetteTest||musiqueTest){
            std::ofstream out(log,std::ios::app);out<<e.what()<<'\n';
        }else MessageBoxA(nullptr,e.what(),"Ricochey FERRO",MB_ICONERROR|MB_OK);
        return 2;
    }
#endif
}
