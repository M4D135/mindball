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
void ambiance(bool enJeu, bool boost, int vies);
void interface(ERicocheyStinger signal);
void lancer();
void pas(const Partie& jeu, bool boost); // une fois juste après chaque pas à 120 Hz

// Pont entre le synthétiseur portable, les tests et AudioToolbox.
namespace detail {
constexpr int frequence = 48000;
void demarrer();
void arreter();
// Stéréo entrelacée. Un seul consommateur, sans verrou ni allocation.
void melanger(float* sortie, int trames);
}
}
