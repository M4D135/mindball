// La couche portable de la fenêtre. Un seul objet Partie, qu'on joue à la main
// ou qu'on le conduise par le pilote pour vérifier la parité avec Metal.
#pragma once
#include "../Scene.hpp"
#include "../Son.hpp"
#include "../essai/trip/Avertissement.hpp"
#include "../essai/trip/RelaisSon.hpp"
#include "../essai/trip/Fleches.hpp"
#include "interface/Hud.hpp"
#include "RicocheyGamepadControls.h"
#include "RicocheyUserSettings.h"
#include <fstream>
#include <utility>

namespace tripwin {
struct Options {
    int version=0;
    bool confort=false;
    ui::Etat profil;
    bool complet=false;
    void appliquer(ui::Etat& vue)const{
        if(!complet)return;
        const bool plein=vue.pleinEcran;
        vue=profil;vue.pleinEcran=plein;
    }
    void lire(const std::filesystem::path& fichier) {
        std::ifstream entree(fichier);
        int v,c;
        if(entree>>v>>c && v>=1 && v<=avertissement::kVersion && (c==0||c==1)) {
            version=v; confort=c!=0;
            ui::Etat p;
            if(entree>>p.langue>>p.difficulte>>p.sensibilite>>p.croisiereRapide
                    >>p.autoDemo>>p.pleineDefinition>>p.palette>>p.grandHUD
                    >>p.sonActif>>p.musiqueActive>>p.effets>>p.musique>>p.pleinEcran){
                if(p.langue<0||p.langue>2||p.difficulte<0||p.difficulte>2||
                    p.sensibilite<50||p.sensibilite>200||p.effets<0||p.effets>100||
                    p.musique<0||p.musique>100)return;
                profil=p;complet=true;
            }
        }
    }
    void sauver(const std::filesystem::path& fichier) const {
        if(fichier.empty()||!version)return;
        std::error_code e;
        std::filesystem::create_directories(fichier.parent_path(),e);
        auto tmp=fichier; tmp+=".tmp";
        std::ofstream f(tmp);
        if(!f)return;
        f<<version<<' '<<int(confort)<<'\n';
        const auto& p=profil;
        if(complet)f<<p.langue<<' '<<p.difficulte<<' '<<p.sensibilite<<' '<<p.croisiereRapide
            <<' '<<p.autoDemo<<' '<<p.pleineDefinition<<' '<<p.palette<<' '<<p.grandHUD
            <<' '<<p.sonActif<<' '<<p.musiqueActive<<' '<<p.effets<<' '<<p.musique<<' '<<p.pleinEcran<<'\n';
        f.close();
        if(f)std::filesystem::rename(tmp,fichier,e);
        if(!f||e)std::filesystem::remove(tmp,e);
    }
};
struct Main {
    using F=jeutrip::Fleches;
    F appuis;
    double x=.5,y=.5;
    FVector2D axe{},lisse{};
    bool pad=false,gauche=false,droite=false,haut=false,bas=false;
    bool viseeRelative=false;
    bool espace=false,q=false,s=false,clic=false,clicDroit=false,manette=false,turbo=false,lance=false;
    // Après le clavier, un nouveau geste du stick repart du neutre.
    // Ne pas effacer l'impulsion de service ni les boutons encore tenus.
    void fleche(F::Sens sens){pad=false;lisse={};appuis.noter(sens);}
    void stick(){pad=true;appuis.annuler();}
    void position(double px,double py){x=px;y=py;pad=viseeRelative=false;lisse={};appuis.annuler();}
    // Un bouton déjà tenu au retour de pause ne doit pas se réarmer.
    void boutonsRestants(bool principal,bool secondaire) {
        clic=clic&&principal;
        clicDroit=clicDroit&&secondaire;
    }
    // Un relâchement entre deux pas n’annule pas une impulsion de service.
    void boutonsPad(bool avance,bool pousse,bool service){
        manette=avance;turbo=pousse;lance|=service;
    }
    void relacher(){*this={};viseeRelative=true;}
    FRicocheyInputFrame entree() {
        FRicocheyInputFrame in{};
        const auto sensibilite=FRicocheyUserSettings::Sensitivity;
        // Sans nouvelle visée, garder la vitre là où la main l'a laissée.
        // Une ancienne position de souris n'est plus une cible.
        const auto direction=appuis.lire(F::masque(gauche,droite,haut,bas));
        if(pad||direction)viseeRelative=true;
        if(pad) {
            using P=FRicocheyGamepadControls;
            lisse=P::SmoothStick(lisse,P::ShapeStick(axe),1.f/120);
            in.PaddleX=lisse.X*P::MovementGain*sensibilite;in.PaddleY=lisse.Y*P::MovementGain*sensibilite;
        } else if(direction) {
            in.PaddleX=F::x(direction)*sensibilite;in.PaddleY=F::y(direction)*sensibilite;
        } else if(!viseeRelative)Partie::souris(in,x,y,1.,1.);
        in.bAdvance=espace||q||clic||manette;
        in.bBoost=s||clicDroit||turbo;
        in.bLaunch=std::exchange(lance,false);
        return in;
    }
};
struct Boucle {
    using E=ui::Ecran;
    using A=ui::Action;
    Partie jeu{ERicocheyBareme::Ferro};
    fx::Effets effets;
    ui::Etat vue;
    Main main;
    Options options;
    std::filesystem::path fichier;
    double reste=0,horloge=0,fin=0;
    int largeur=1100,hauteur=690;
    bool joueur=false,departSon=false;
    void taille(int w,int h) {
        largeur=w;hauteur=h;
        // Comme sur Mac, une rotation ou un redimensionnement pendant le vol
        // change l'image sans déplacer les parois autour de la boule.
        const auto& e=trip::courant();
        if(jeu.enTrip()&&jeu.etat().bBallStuck&&jeu.etat().Volleys==0&&
           e.phase==trip::Phase::Sobre&&e.rates==0&&e.voyages==0)jeu.fenetre(w,h);
    }
    void appliquer() {
        FRicocheyUserSettings::Sensitivity=vue.sensibilite/100.f;
        FRicocheyUserSettings::LanguageIndex=vue.langue;
        son::volumes(vue.sonActif?vue.effets/100.f:0.f,vue.musiqueActive?vue.musique/100.f:0.f);
    }
    void enregistrer(){
        appliquer();
        options.confort=vue.confort;options.profil=vue;options.complet=true;
        options.sauver(fichier);
    }
    void accueil(){
        vue.ecran=E::Titre;vue.avertissement=0;vue.aideEnPause=false;
        vue.demoTrip=false;vue.attenteTitre=0;main.relacher();
        departSon=false;reste=0;son::tripOuverture(0.f);
        jeutrip::presenter(false);jeutrip::auHasard()=false;
        if(!jeu.enTrip()&&!jeu.demarrerTrip())throw std::runtime_error("Impossible de préparer le titre.");
    }
    void nouvelle(bool encore) {
        if(!vue.demoTrip)jeutrip::presenter(false,vue.difficulte,vue.croisiereRapide);
        jeutrip::auHasard()=joueur&&!vue.demoTrip;
        if(vue.demoTrip){
            jeu=Partie{ERicocheyBareme::Ferro};
            if(!jeu.demarrerTripParcoursDemo())throw std::runtime_error("Impossible de démarrer la démo.");
        }else if(encore)jeu.rejouer();
        else {
            jeu=Partie{ERicocheyBareme::Ferro};
            if(!jeu.demarrerTrip())throw std::runtime_error("Impossible de démarrer la partie.");
        }
        jeu.fenetre(largeur,hauteur);
        main.relacher();effets={};reste=horloge=fin=0;
        vue.mode=int(ERicocheyRunMode::Infinite);
        vue.ecran=E::Jeu;vue.avertissement=avertissement::Absent;
        vue.avance=vue.boost=vue.nouveauRecord=false;
        departSon=joueur;
    }
    // Avant validation explicite, l'écran est entièrement couvert, sans son ni simulation.
    void ouvrir(bool interactif,const char* langue,bool reduire) {
        joueur=interactif;
        if(joueur)options.lire(fichier);
        vue.langue=vue.langueAvertissement=FRicocheyUserSettings::LanguageIndex=avertissement::langue(langue);
        options.appliquer(vue);
        appliquer();
        vue.confort=options.confort||(!options.version&&reduire);
        if(joueur&&options.version<avertissement::kVersion) {
            jeutrip::auHasard()=false;
            if(!jeu.demarrerTrip())throw std::runtime_error("Impossible de préparer la partie.");
            jeu.fenetre(largeur,hauteur);
            vue.avertissement=avertissement::AvantDeJouer;vue.ecran=E::Pause;
        } else if(joueur)accueil();else nouvelle(false);
    }
    void pauser() {
        if(vue.demoTrip){accueil();return;}
        const auto& e=trip::courant();
        if(vue.ecran!=E::Jeu||e.phase==trip::Phase::Fin)return;
        if(e.sortie<1){departSon=false;son::tripOuverture(0);}
        vue.ecran=E::Pause;main.relacher();
    }
    void reprendre() {
        if(vue.ecran!=E::Pause||vue.avertissement)return;
        auto& e=trip::courant();
        if(e.sortie<1) {
            e.passee=false;trip::poser(e,e.courte);departSon=joueur;reste=0;
        }
        main.relacher();vue.ecran=E::Jeu;
    }
    bool passerOuverture() {
        if(vue.ecran!=E::Jeu)return false;
        if(jeu.passerSortieTrip()){departSon=false;son::tripOuverture(0);return true;}
        return trip::courant().phase==trip::Phase::Fin;
    }
    void agir(ui::Clic clic) {
        namespace av=avertissement;
        const int valeur=clic.valeur;
        if(vue.avertissement==av::AvantDeJouer) {
            if(clic.action!=A::Avertissement||(valeur!=av::Jouer&&valeur!=av::JouerConfort))return;
            vue.confort=valeur==av::JouerConfort;
            options.version=av::kVersion;enregistrer();accueil();return;
        }
        if(vue.avertissement) {
            if(clic.action==A::Avertissement&&valeur==av::Fermer)vue.avertissement=av::Absent;
            return;
        }
        vue.attenteTitre=0;
        if(vue.demoTrip||clic.action==A::Menu){accueil();return;}
        if(vue.ecran==E::Options){
            switch(clic.action){
                case A::Onglet:vue.onglet=valeur;return;
                case A::Retour:vue.ecran=vue.aideEnPause?E::Pause:E::Titre;vue.aideEnPause=false;return;
                case A::Effets:vue.effets=valeur;break;
                case A::Musique:vue.musique=valeur;break;
                case A::SonActif:vue.sonActif=valeur;break;
                case A::MusiqueActive:vue.musiqueActive=valeur;break;
                case A::Langue:vue.langue=valeur;break;
                case A::Difficulte:vue.difficulte=valeur;break;
                case A::Sensibilite:vue.sensibilite=valeur;break;
                case A::CroisiereRapide:vue.croisiereRapide=valeur;break;
                case A::GrandHUD:vue.grandHUD=!vue.grandHUD;break;
                case A::Palette:vue.palette=!vue.palette;break;
                case A::Confort:vue.confort=!vue.confort;break;
                case A::Definition:vue.pleineDefinition=valeur;break;
                case A::AutoDemo:vue.autoDemo=valeur;break;
                case A::PleinEcran:break;
                default:return;
            }
            if(vue.aideEnPause)jeutrip::presenter(false,vue.difficulte,vue.croisiereRapide);
            enregistrer();return;
        }
        switch(clic.action) {
            case A::Jouer:case A::Demonstration:
                if(vue.ecran==E::Titre){vue.demoTrip=clic.action==A::Demonstration;nouvelle(false);}
                break;
            case A::Options:vue.aideEnPause=vue.ecran==E::Pause;vue.ecran=E::Options;vue.onglet=0;break;
            case A::Pause:pauser();break;
            case A::Reprendre:reprendre();break;
            case A::Rejouer:if(vue.ecran!=E::Fin||fin>.45)nouvelle(true);break;
            case A::Confort:
                vue.confort=!vue.confort;enregistrer();break;
            case A::Avertissement:
                if(valeur==av::OuvrirCarnet)vue.avertissement=av::Carnet;
                if(valeur==av::Ouvrir)vue.avertissement=av::Relu;
                break;
            default:break;
        }
    }
    void appeler(int i) {
        if(vue.ecran!=E::Jeu)return;
        auto genre=i==1?trip::Genre::Prisme:i==2?trip::Genre::Dub:trip::Genre::Enfer;
        jeu.appelerObjetTrip(genre);
    }
    void avancer(double dt,int scenario=-1) {
        dt=std::clamp(dt,0.,.1);
        if(vue.ecran==E::Titre)vue.tempsTitre+=dt;
        if(vue.ecran==E::Titre&&(vue.attenteTitre+=dt)>=40.&&vue.autoDemo)agir({A::Demonstration});
        if(vue.demoTrip)scenario=jeutrip::RobotPrisme;
        if(vue.ecran==E::Jeu) {
            reste+=dt;
            while(reste>=1./120.&&vue.ecran==E::Jeu) {
                reste-=1./120.;
                if(departSon) {
                    departSon=false;son::lancer();
                    son::tripOuverture(trip::dureeSon(trip::courant()));
                    son::tripDureeFin(trip::kChoc*trip::kFin);
                }
                jeutrip::enConfort()=vue.confort;
                auto in=scenario<0?main.entree():jeu.piloteTrip(scenario);
                if(scenario>=0)jeutrip::secouer(in,jeu.temps());
                vue.avance=in.bAdvance;vue.boost=false;
                jeu.pas(in);horloge+=1./120.;
                jeutrip::sonner(jeu.jeuTrip());son::pas(jeu,false);
                const auto c=scene::Scene::paletteNeon(jeu.stage().Theme,vue.palette);
                effets.pas(jeu,{c.x,c.y,c.z,c.w},vue.confort);
                if(vue.demoTrip&&jeu.perdu()){accueil();break;}
                if(jeu.perdu()){vue.ecran=E::Fin;fin=0;main.relacher();}
            }
        }
        if(vue.ecran==E::Fin) {
            fin+=dt;effets.avancer(float(dt),vue.confort);
            if(joueur)trip::vivreMatin(trip::courant(),float(dt));
        }
        if(vue.avertissement==avertissement::AvantDeJouer)return;
        const bool actif=vue.ecran==E::Jeu;
        son::ambiance(actif,false,jeu.etat().Lives);
        son::filtreBonus(actif?effets.deformationSon(vue.confort):0.f,effets.capsuleSon,son::VarianteCapsule::Classique,vue.confort);
        if(vue.ecran!=E::Pause) {
            const int atelier=actif?jeu.stage().Theme.AtelierMusical:-1;
            if(atelier>=0)son::infini(atelier);
            else son::voyage(false,jeu.ciblesArcade(),jeu.chapitreVoyage(jeu.etat().Stage),false,jeu.boost()>.38f);
        }
    }
};
} // namespace tripwin
