#include "Son.hpp"
#include "BossVoyage.hpp"
#include "Partie.hpp"
#include "RicocheyOriginalArtSpec.h"
#ifdef RICOCHEY_ESSAI
#include "essai/Semis.hpp"
#endif
#ifdef RICOCHEY_TRIP
#include "essai/trip/Trip.hpp"
#include "essai/trip/SonTrip.hpp"
#include "essai/trip/son/Moteur.hpp"
#endif
#include "heritage/moteur/Private/RicocheyUserSettings.cpp"
#include "heritage/moteur/Private/RicocheySurfaceCatalog.cpp"

// Pont de l'hôte. Le producteur, le mixeur et l'écoute du jeu sont dans ferro_arcade::son.
namespace son {
namespace {
struct Jeu;
struct Lecteur;
struct Mixeur;
using tripson::Commandes;
struct Console { Jeu* jeu; Lecteur* lecteur; Commandes* commandes; const Mixeur* mix; };
struct Contact {
    const char* matiere; int secteur; float longueur,ouverture; bool electrique,porte,casse;
};
struct Instant {
    int64 tick; double travel,longueur,x,y;
    const char* mur; const double* portes; size_t nportes;
    const Contact* contacts; size_t ncontacts;
    const FRicocheySimEventRecord* evenements; size_t nevenements;
    const SemisEvenement* cristaux; size_t ncristaux;
    int stage,vies,atelier,cibles,noyaux,genre;
    float vitesse,profondeur,niveau,chose;
    bool perdu,victoire,arcade,sortie,voyage,demo,boss,passage;
    bool boost,reactif,actif,collee,revient,matin;
};
static_assert(sizeof(Instant)==168 && sizeof(SemisEvenement)==28);
static_assert(sizeof(FRicocheySimEventRecord)==48 && offsetof(FRicocheySimEventRecord,bClutch)==40);
extern "C" {
Console ferro_mix_creer();
void ferro_mix_detruire(Console);
void ferro_mix_demarrer(Jeu*,Lecteur*,Commandes*);
void ferro_mix_arreter(const Mixeur*);
void ferro_mix_publier(const Mixeur*,uint64);
uint64 ferro_mix_lire(const Mixeur*,Lecteur*,float*,int);
bool ferro_mix_pret(const Mixeur*,Lecteur*,int);
void ferro_mix_phase(Jeu*,PhaseMusicale&);
void ferro_mix_virage(Jeu*,bool,bool);
void ferro_mix_couper(Jeu*);
void ferro_mix_volumes(Jeu*,float,float);
void ferro_mix_ambiance(Jeu*,bool,bool,int,int);
void ferro_mix_voyage(Jeu*,bool,int,int,bool,bool,bool,int);
void ferro_mix_infini(Jeu*,int);
void ferro_mix_filtre(Jeu*,Commandes*,float,uint8,bool,bool);
void ferro_mix_interface(Jeu*,uint8);
void ferro_mix_lancer(Jeu*,Commandes*);
void ferro_mix_pas(Jeu*,Commandes*,const Instant&);
#if defined(RICOCHEY_QA) && RICOCHEY_QA
void ferro_mix_relais(Jeu*,bool);
bool ferro_mix_transition(Jeu*,detail::TransitionVoyage&);
unsigned ferro_mix_pertes(const Mixeur*);
void ferro_mix_couches(const Mixeur*,bool);
detail::MesuresVoyage ferro_mix_mesures(const Mixeur*);
bool ferro_mix_voix(const Mixeur*);
unsigned ferro_mix_impacts(Jeu*);
unsigned ferro_mix_passages(Jeu*);
#endif
}
const Console console=ferro_mix_creer();
struct Fermeture { ~Fermeture(){fermer();ferro_mix_detruire(console);} } fermeture;
}
void volumes(float e,float m){ferro_mix_volumes(console.jeu,e,m);}
PhaseMusicale phaseMusicale(){PhaseMusicale p;ferro_mix_phase(console.jeu,p);return p;}
#ifdef RICOCHEY_VIRAGES_LOCAL
void impactVirage(bool r,bool p){ferro_mix_virage(console.jeu,r,p);}
void couperVirage(){ferro_mix_couper(console.jeu);}
#endif
void ambiance(bool a,bool b,int v,int c){ferro_mix_ambiance(console.jeu,a,b,v,c);}
void voyage(bool a,int c,int e,bool r,bool b,bool i,int p){ferro_mix_voyage(console.jeu,a,c,e,r,b,i,p);}
void infini(int a){ferro_mix_infini(console.jeu,a);}
void filtreBonus(float i,ERicocheyPowerUpKind b,VarianteCapsule v,bool c){
    ferro_mix_filtre(console.jeu,console.commandes,i,uint8(b),v==VarianteCapsule::Ganja,c);
}
void interface(ERicocheyStinger s){ferro_mix_interface(console.jeu,uint8(s));}
void lancer(){ferro_mix_lancer(console.jeu,console.commandes);}
void pas(const Partie& jeu,bool boost,bool reactif){
    const auto& e=jeu.etat();
    const auto& s=jeu.stage();
    const auto& t=trip::courant();
    const auto monde=jeu.monde();
    const auto& ev=jeu.evenements();
    const auto* m=jeu.essai();
    std::vector<Contact> contacts;
    for(const auto& c:jeu.contactsVisuels()){
        const auto& g=c.origine;
        contacts.push_back({g.matiere.c_str(),g.secteur,g.longueur,g.ouverture,g.electrique,
            c.genre==ContactVisuel::Porte,c.genre==ContactVisuel::Casse});
    }
    std::vector<double> portes;
    portes.reserve(s.Gates.size());
    for(const auto& g:s.Gates)portes.push_back(g.Z);
    const Instant i{
        e.Tick,e.Travel,s.Span,monde.X,monde.Y,s.Theme.Wall.c_str(),portes.data(),portes.size(),
        contacts.data(),contacts.size(),ev.data(),ev.size(),m?m->evenements().data():nullptr,m?m->evenements().size():0,
        e.Stage,e.Lives,s.Theme.AtelierMusical,jeu.ciblesArcade(),jeu.noyauxDetruits(),int(t.genre),
        e.Speed,e.BallDepth,t.niveau,trip::chose(t),jeu.perdu(),jeu.victoire(),jeu.arcade(),jeu.sortieArcade(),
        jeu.voyageLong(),jeu.presentation90(),bossvoyage::estBoss(s),detail::passageBoss(s,monde,jeu.temps()),
        boost,reactif,jeu.enTrip(),e.bBallStuck,e.BallDepthVelocity<e.Speed,t.matin
    };
    ferro_mix_pas(console.jeu,console.commandes,i);
}
void tripEtat(int genre,float niveau,bool envol,float penombre){
    const auto& e=trip::courant();
    const bool suivi=genre!=0&&int(e.genre)==genre;
    tripson::ferro_son_etat(console.commandes,genre,niveau,envol,penombre,suivi&&e.phase==trip::Phase::Retour,e.phase==trip::Phase::Fin&&!e.matin,e.variante);
}
void tripCoup(int genre,float niveau,float x,float y,bool change){tripson::ferro_son_coup(console.commandes,genre,niveau,x,y,change);}
void tripRate(int genre,float niveau){tripson::ferro_son_rate(console.commandes,genre,niveau);}
void tripObjet(int genre){tripson::ferro_son_objet(console.commandes,genre,trip::courant().variante);}
void tripAnneau(int genre,float niveau,float x,int rang){tripson::ferro_son_anneau(console.commandes,genre,niveau,x,rang);}
void tripAllure(float part){tripson::ferro_son_allure(console.commandes,part);}
void tripOuverture(float secondes){tripson::ferro_son_ouverture(console.commandes,secondes);}
void tripDureeFin(float secondes){tripson::ferro_son_duree_fin(console.commandes,secondes);}
void tripPassage(float pan,bool joueur){tripson::ferro_son_passage(console.commandes,pan,joueur);}
void tripFond(int genre,float x,float y){tripson::ferro_son_fond_touche(console.commandes,genre,x,y);}
void tripChose(float proche,bool revient){tripson::ferro_son_chose(console.commandes,proche,revient);}
void tripConfort(bool oui){tripson::ferro_son_confort(console.commandes,oui);}
void tripRencontre(int quoi,float part){tripson::ferro_son_rencontre(console.commandes,quoi,part);}
void tripFait(int sorte,float x,float y){tripson::ferro_son_fait(console.commandes,sorte,x,y);}
void tripButin(int quoi,float x,int rang){tripson::ferro_son_butin(console.commandes,quoi,x,rang);}
void tripChezLui(int scene,bool matin,float temps){tripson::ferro_son_chez_lui(console.commandes,scene,matin,temps);}

namespace detail {
bool passageBoss(const FRicocheyStageData& stage,FVector2D monde,float temps){
    if(!bossvoyage::estBoss(stage))return false;
    for(const auto& trou:stage.Gates[0].Holes){
        const auto h=FRicocheyLevelPack::EffectiveOpening(trou,temps,monde);
        if(FRicocheyLevelPack::OpeningAdmits(h,FVector2D::ZeroVector,
            FRicocheyOriginalArtSpec::BallGameplayRadius))return true;
    }
    return false;
}
void demarrer(){ferro_mix_demarrer(console.jeu,console.lecteur,console.commandes);}
void arreter(){ferro_mix_arreter(console.mix);}
uint64 melanger(float* p,int n){return ferro_mix_lire(console.mix,console.lecteur,p,n);}
void publierPhaseJouee(uint64 q){ferro_mix_publier(console.mix,q);}
bool tripMusiquePrete(int n){return ferro_mix_pret(console.mix,console.lecteur,n);}
#if defined(RICOCHEY_QA) && RICOCHEY_QA
void transmissionRelaisQA(bool a){ferro_mix_relais(console.jeu,a);}
bool lireTransitionVoyageQA(TransitionVoyage& t){return ferro_mix_transition(console.jeu,t);}
unsigned pertesTransitionsVoyageQA(){return ferro_mix_pertes(console.mix);}
void couchesVoyageQA(bool a){ferro_mix_couches(console.mix,a);}
bool musiquePreteQA(int n){return tripMusiquePrete(n);}
unsigned impactsDirectsQA(){return ferro_mix_impacts(console.jeu);}
unsigned passagesSpatiauxQA(){return ferro_mix_passages(console.jeu);}
bool voixPreteQA(){return ferro_mix_voix(console.mix);}
MesuresVoyage mesuresVoyage(){return ferro_mix_mesures(console.mix);}
#endif
}
}
namespace son {
struct Mixage {
    void (*demarrer)();
    void (*arreter)();
    uint64 (*melanger)(float*, int);
    void (*publier)(uint64);
};
extern "C" bool trip_sortie_audio(const Mixage&, bool);
static constexpr Mixage rappels {
    detail::demarrer, detail::arreter, detail::melanger, detail::publierPhaseJouee
};
bool ouvrir() { return trip_sortie_audio(rappels, true); }
void fermer() { trip_sortie_audio(rappels, false); }
}
