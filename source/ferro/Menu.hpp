#pragma once
#ifdef __APPLE__
#include <CoreGraphics/CoreGraphics.h>
#endif
#include "ConsigneVoyage.hpp"
#include "RouteVoyage.hpp"
#include <algorithm>
#include <array>
#include <vector>
class Partie;

namespace ui {
enum class Ecran { Titre, Carte, Options, Aide, Jeu, Pause, Fin, Victoire };
enum class Vol { Voyage, Infini };
enum class Action {
    Aucune, Mode, Jouer, Arcade, Carte, CarteJouer, Options, Aide, Retour, Orientation,
    Pause, Reprendre, Rejouer, Menu, Difficulte, Effets, Musique, SonActif, MusiqueActive, Sensibilite, Confort,
    Palette, PleinEcran, GrandHUD, Langue, MiseAJour, Infini, NouveauVoyage, Demonstration, CroisiereRapide, VoyageV3
#ifdef RICOCHEY_TRIP
    , Onglet, Definition, AutoDemo, Quitter, Avertissement // valeur : avertissement::Choix
#endif
};
struct Clic {
    Action action = Action::Aucune;
    int valeur = 0; // Mode 0..3, CarteJouer 0..49, Effets et Musique 0..100, Difficulte 0..2
};
struct Etat {
    int baremeScore=1; // Indication de l’échelle affichée, pas de conversion des records.
    Ecran ecran = Ecran::Titre;
    int mode = 0; // catalogue/profil interne, pas la sélection du titre
    Vol vol = Vol::Voyage;
    std::array<int,5> records{};
    std::array<int,3> termines{}; // nombre de stages terminés par épisode
    int difficulte = 1, effets = 100, musique = 100, langue = 0, sensibilite = 100;
    bool sonActif=true,musiqueActive=true;
    bool confort = false, palette = false, pleinEcran = false, grandHUD = false;
    bool nouveauRecord = false, infini = true, avance = false, boost = false;
    bool demo = false, croisiereRapide = false, planExterieurDemo = false;
    bool reduireTransparence = false, aideEnPause = false;
#ifdef RICOCHEY_TRIP
    int avertissement = 0, langueAvertissement = 0; // l'écran d'avertissement : avertissement::Place ; sa langue, celle de macOS
    bool demoTrip=false, autoDemo=true;
    int onglet=0;
    void marquerOptions(std::vector<double>& m) const{
        m.insert(m.end(),{double(demoTrip),double(grandHUD),double(palette)});
        if(ecran==Ecran::Options)m.insert(m.end(),{double(onglet),double(autoDemo),double(pleinEcran),
            double(sonActif),double(musiqueActive),double(effets),double(musique),double(sensibilite),
            double(difficulte),double(croisiereRapide)});
    }
    double attenteTitre=0,tempsTitre=0;
    // Le même délai sur les deux plateformes, y compris au retour des options.
    bool avancerTitre(double dt){
        if(ecran!=Ecran::Titre||avertissement||!autoDemo)attenteTitre=0;
        if(ecran!=Ecran::Titre||avertissement)return false;
        const double pas=std::clamp(dt,0.,.1);
        tempsTitre+=pas;
        return autoDemo&&(attenteTitre+=pas)>=5.-1e-9;
    }
    bool pleineDefinition = false; // essai : N, l'image du jeu à la définition de l'écran (plus lourde)
#endif
    int repriseVoyage=-1;
    bool voyageNonSauve=false;
    bool routeVoyageV3=false;
    routevoyage::EtatV3 natureVoyageV3=routevoyage::EtatV3::Absent;
    int sasVoyageV3=-1;
    routevoyage::Porte porteVoyage() const{return routevoyage::orienter(repriseVoyage>=0,natureVoyageV3);}

#if defined(RICOCHEY_QA) && RICOCHEY_QA
    // Le port d'essai ne participe ni au choix par défaut, ni au slot publié.
    bool proposerVoyageV3=false;
    int repriseVoyageV3=-1;
#endif
    bool disponible() const;
    void orienterVol(int direction) {
        if(direction<0)vol=Vol::Voyage;
        if(direction>0&&infini)vol=Vol::Infini;
    }
    Clic confirmerVol() const {
        if(vol==Vol::Infini&&infini)return {Action::Infini};
        if(!routeVoyageV3)return {Action::Arcade};
        const auto choix=porteVoyage().principale;
        return {choix==routevoyage::Action::Aucune?Action::Aucune:Action::Arcade,int(choix)};
    }
    // À gauche/en haut : Voyage. À droite/en bas : Infini.
    static int directionVol(double x,double y) {
        if((x>=0?x:-x)>=(y>=0?y:-y))return x>.55?1:x<-.55?-1:0;
        return y<-.55?1:y>.55?-1:0;
    }
};
#ifdef __APPLE__
class Menu {
public:
    // Coordonnées logiques, en points, (0,0) en haut à gauche.
    void dessiner(CGContextRef ctx, double largeur, double hauteur, const Etat& etat, const Partie& jeu);
    void tempsEffets(float dt);
    void pas(const Partie& jeu); // après chaque pas, même si la vue affiche à 60 Hz
    Clic clic(double x, double y) const;
    Clic presser(double x,double y);
    void relacher(){appui=CGRectZero;}
    bool tabuler(Ecran courant,int direction,Vol vol);
    Clic confirmerFocus(Ecran courant) const;
    void effacerFocus(){focusIndex=-1;}
#ifdef RICOCHEY_TRIP
    // Ce que la souris et le clavier changent au dessin (voir l'affichage de l'essai dans Mac.mm).
    std::array<double,6> marque() const{
        return {double(focusIndex),double(ecranZones),appui.origin.x,appui.origin.y,appui.size.width,appui.size.height};
    }
#endif
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    // Stimulus visuel isolé : ne touche ni au score ni à la simulation.
    static void bandeauQA(CGContextRef ctx,double x,double y,double largeur,const char* libelle,const Etat& etat);
    void signalMaxQA(){impact=danger=victoire=1.f;}
#endif
private:
    Clic chercher(double x,double y,CGRect* cible) const;
    bool clavier(const Clic&) const;
    void dessinerFocus(CGContextRef) const;
    struct Zone { CGRect rect; Clic clic; };
    std::vector<Zone> zones;
    Ecran ecranZones=Ecran::Titre;
    int focusIndex=-1;
    CGRect appui=CGRectZero;
    consignevoyage::Rappel rappel;
    int dernierStage = -1, dernierScore = 0, dernierCombo = 0;
    float impact = 0, danger = 0, victoire = 0;
    double horloge = 0, debutStage = -2, debutScore = -1, debutCombo = -1, debutParfait = -1, score = 0;
};
#endif
}
