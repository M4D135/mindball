#pragma once

#include "RicocheySimulation.h"
#include "RicocheyLevelData.h"
#include "RicocheySynthMusic.h"

class Partie;

namespace son {
// Appels sur le fil du jeu. Une panne de la sortie laisse le jeu utilisable.
bool ouvrir();
void fermer();
void volumes(float effets, float musique); // 0..1, y compris pendant la lecture
void ambiance(bool enJeu, bool boost, int vies, int arcade=-1);
void interface(ERicocheyStinger signal);
enum class VarianteCapsule { Classique, Ganja };
// Ganja désigne une variante explicite du vrai bonus Slow, jamais tous
// les Slow. confort coupe la variation sans attendre le prochain temps.
void filtreBonus(float intensite, ERicocheyPowerUpKind capsule=ERicocheyPowerUpKind::Fog,
                 VarianteCapsule variante=VarianteCapsule::Classique,bool confort=false);
void voyage(bool actif,int cibles,int etape,bool arrivee,bool boost,bool inverse=false,int polarite=0);
void infini(int atelier);
void lancer();
#ifdef RICOCHEY_VIRAGES_LOCAL
void impactVirage(bool raquette,bool porte);
void couperVirage();
#endif
void pas(const Partie& jeu, bool boost, bool reactif=true); // après chaque pas à 120 Hz
struct PhaseMusicale {float phaseTemps=0,phaseMesure=0,basses=0;bool audible=false;};
// Phase du dernier tampon réellement achevé, pas de la mesure préparée.
PhaseMusicale phaseMusicale();

// Pont entre le synthétiseur portable, les tests et AudioToolbox.
namespace detail {
constexpr int frequence = 48000;
bool passageBoss(const FRicocheyStageData& stage,FVector2D monde,float temps);
void demarrer();
void arreter();
// Stéréo entrelacée. Un seul consommateur, sans verrou ni allocation.
uint64 melanger(float* sortie, int trames); // marqueur du dernier échantillon de ce tampon
void publierPhaseJouee(uint64 marqueur);
#if defined(RICOCHEY_QA) && RICOCHEY_QA
struct MesuresVoyage { unsigned ponts,cues,accents,gestes,morceaux; };
MesuresVoyage mesuresVoyage();
void transmissionRelaisQA(bool active);
// Sonde de préparation pour la capture PCM hors sortie. Aucun appel de
// ce type au fil temps réel et aucun changement de rythme de production.
bool musiquePreteQA(int trames);
bool voixPreteQA();
unsigned impactsDirectsQA();

#endif
}
}
