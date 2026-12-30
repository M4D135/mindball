#pragma once
// Adaptateur des hôtes Mac et Windows. Moteur et partitions dans ferro_arcade::ambiance.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
namespace tripson {
struct Stereo { float g=0, d=0; };
struct Commandes;
struct Sortie;
struct Paire { Commandes* jeu; Sortie* sortie; };
extern "C" {
Paire ferro_son_creer();
void ferro_son_detruire(Paire);
void ferro_son_remettre(Commandes*, Sortie*);
void ferro_son_pas(Sortie*, int, int, int, const Stereo*, float*, Stereo*);
int ferro_son_racine(int);
float ferro_instrument_hz(float);
void ferro_son_etat(Commandes*, int, float, bool, float, bool, bool, int);
void ferro_son_coup(Commandes*, int, float, float, float, bool);
void ferro_son_rate(Commandes*, int, float);
void ferro_son_objet(Commandes*, int, int);
void ferro_son_anneau(Commandes*, int, float, float, int);
void ferro_son_allure(Commandes*, float);
void ferro_son_accord_final(Commandes*);
void ferro_son_chose(Commandes*, float, bool);
void ferro_son_confort(Commandes*, bool);
void ferro_son_ouverture(Commandes*, float);
void ferro_son_duree_fin(Commandes*, float);
void ferro_son_rencontre(Commandes*, int, float);
bool ferro_son_salle(Commandes*);
void ferro_son_fait(Commandes*, int, float, float);
void ferro_son_butin(Commandes*, int, float, int);
void ferro_son_chez_lui(Commandes*, int, bool, float);
void ferro_son_passage(Commandes*, float, bool);
void ferro_son_fond_touche(Commandes*, int, float, float);
bool ferro_son_occupe(Sortie*);
float ferro_son_fond(Sortie*);
void ferro_son_vider(Sortie*);
}
inline constexpr float kFe=48000.f, kTau=6.283185307179586f;
inline float hz(float demiTons){ return ferro_instrument_hz(demiTons); }
inline constexpr struct Racines { int operator[](int i) const { return ferro_son_racine(i); } } kRacine{};
class Moteur {
    const Paire p=ferro_son_creer();
public:
    Moteur()=default;
    Moteur(const Moteur&)=delete;
    Moteur& operator=(const Moteur&)=delete;
    ~Moteur(){ ferro_son_detruire(p); }
    void remettre(){ ferro_son_remettre(p.jeu,p.sortie); }
    Stereo pas(int mesure,int index,int total,Stereo base,float& mono){
        Stereo rendu;
        ferro_son_pas(p.sortie,mesure,index,total,&base,&mono,&rendu);
        return rendu;
    }
    void etat(int genre,float niveau,bool envol,float penombre,bool retour,bool fin,int variante=3){ ferro_son_etat(p.jeu,genre,niveau,envol,penombre,retour,fin,variante); }
    void coup(int genre,float niveau,float x,float y,bool change){ ferro_son_coup(p.jeu,genre,niveau,x,y,change); }
    void rate(int genre,float niveau){ ferro_son_rate(p.jeu,genre,niveau); }
    void objet(int genre,int variante=3){ ferro_son_objet(p.jeu,genre,variante); }
    void anneau(int genre,float niveau,float x,int rang){ ferro_son_anneau(p.jeu,genre,niveau,x,rang); }
    void allure(float part){ ferro_son_allure(p.jeu,part); }
    void accordFinal(){ ferro_son_accord_final(p.jeu); }
    void chose(float proche,bool revient){ ferro_son_chose(p.jeu,proche,revient); }
    void confort(bool oui){ ferro_son_confort(p.jeu,oui); }
    void ouverture(float secondes){ ferro_son_ouverture(p.jeu,secondes); }
    void dureeFin(float secondes){ ferro_son_duree_fin(p.jeu,secondes); }
    void rencontre(int quoi,float part){ ferro_son_rencontre(p.jeu,quoi,part); }
    bool salle() const{ return ferro_son_salle(p.jeu); }
    void fait(int sorte,float x,float y){ ferro_son_fait(p.jeu,sorte,x,y); }
    void butin(int quoi,float x,int rang){ ferro_son_butin(p.jeu,quoi,x,rang); }
    void chezLui(int scene,bool matin,float temps){ ferro_son_chez_lui(p.jeu,scene,matin,temps); }
    void passage(float pan,bool joueur){ ferro_son_passage(p.jeu,pan,joueur); }
    void fondTouche(int genre,float x,float y){ ferro_son_fond_touche(p.jeu,genre,x,y); }
    bool occupe() const{ return ferro_son_occupe(p.sortie); }
    float fond() const{ return ferro_son_fond(p.sortie); }
    void vider(){ ferro_son_vider(p.sortie); }
};
} // namespace tripson
