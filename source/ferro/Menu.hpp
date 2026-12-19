#pragma once
#include <CoreGraphics/CoreGraphics.h>
#include <array>
#include <vector>
class Partie;

namespace ui {
enum class Ecran { Titre, Carte, Options, Aide, Jeu, Pause, Fin, Victoire };
enum class Vol { Voyage, Infini };
enum class Action {
    Aucune, Mode, Jouer, Arcade, Carte, CarteJouer, Options, Aide, Retour, Orientation,
    Pause, Reprendre, Rejouer, Menu, Difficulte, Effets, Musique, SonActif, MusiqueActive, Sensibilite, Confort,
    Palette, PleinEcran, GrandHUD, Langue, MiseAJour, Infini, NouveauVoyage
};
struct Clic {
    Action action = Action::Aucune;
    int valeur = 0; // Mode 0..3, CarteJouer 0..49, Effets et Musique 0..100, Difficulte 0..2
};
struct Etat {
    Ecran ecran = Ecran::Titre;
    int mode = 0; // catalogue/profil interne, pas la sélection du titre
    Vol vol = Vol::Voyage;
    std::array<int,5> records{};
    std::array<int,3> termines{}; // nombre de stages terminés par épisode
    int difficulte = 1, effets = 100, musique = 100, langue = 0, sensibilite = 100;
    bool sonActif=true,musiqueActive=true;
    bool confort = false, palette = false, pleinEcran = false, grandHUD = false;
    bool nouveauRecord = false, infini = true, avance = false, boost = false;
    bool demo = false;
    int repriseVoyage=-1;
    bool voyageNonSauve=false;
    bool disponible() const;
    void orienterVol(int direction) {
        if(direction<0)vol=Vol::Voyage;
        if(direction>0&&infini)vol=Vol::Infini;
    }
    Clic confirmerVol() const {
        return {vol==Vol::Infini&&infini?Action::Infini:Action::Arcade};
    }
    // À gauche/en haut : Voyage. À droite/en bas : Infini.
    static int directionVol(double x,double y) {
        if((x>=0?x:-x)>=(y>=0?y:-y))return x>.55?1:x<-.55?-1:0;
        return y<-.55?1:y>.55?-1:0;
    }
};
class Menu {
public:
    // Coordonnées logiques, en points, (0,0) en haut à gauche.
    void dessiner(CGContextRef ctx, double largeur, double hauteur, const Etat& etat, const Partie& jeu);
    void tempsEffets(float dt);
    void pas(const Partie& jeu); // après chaque pas, même si la vue affiche à 60 Hz
    Clic clic(double x, double y) const;
private:
    struct Zone { CGRect rect; Clic clic; };
    std::vector<Zone> zones;
    int dernierStage = -1, dernierScore = 0, dernierCombo = 0;
    float impact = 0, danger = 0, victoire = 0;
    double horloge = 0, debutStage = -2, debutScore = -1, debutCombo = -1, debutParfait = -1, score = 0;
};
}
