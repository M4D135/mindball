// Ce que le jeu demande au son pendant un trip. Les définitions sont dans
// Son.cpp ; la musique elle-même dans essai/trip/son/ (Moteur.hpp).
//
// Dub (genre 2) : la musique passe en dub reggae sur la barre de mesure, même
// horloge, à demi-temps. Prisme (genre 1) : des arpèges de verre s'ajoutent à la
// musique du jeu. Enfer (genre 3) : la musique s'effondre, ralentie et fausse.
// Sobre : le voyage astral, un chant très doux sous la musique du jeu.
// Le son lit aussi trip::courant() pour l'atterrissage, la Chose et la fin.
//
// Rien de nouveau n'est à appeler pour que tout s'entende : son::lancer() joue
// l'ouverture (4 s, puis 2,8 s), son::pas() joue les ouvertures franchies, le fond
// touché et l'approche de la Chose, la phase Fin joue la fin. Les fonctions
// facultatives, en bas, servent à coller exactement à l'image.
#pragma once
#ifdef RICOCHEY_TRIP
#define RICOCHEY_SON_TRIP 1
#endif
namespace son {
#ifndef RICOCHEY_SON_TRIP
// Hors de l'application des trips : muet.
inline void tripEtat(int /*genre*/, float /*niveau*/, bool /*envol*/, float /*penombre*/) {}
inline void tripCoup(int /*genre*/, float /*niveau*/, float /*x*/, float /*y*/, bool /*change*/) {}
inline void tripRate(int /*genre*/, float /*niveau*/) {}
inline void tripObjet(int /*genre*/) {}
inline void tripAnneau(int /*genre*/, float /*niveau*/, float /*x*/, int /*rang*/) {}
inline void tripAllure(float /*part*/) {}
inline void tripOuverture(float /*secondes*/) {}
inline void tripDureeFin(float /*secondes*/) {}
inline void tripPassage(float /*pan*/, bool /*joueur*/) {}
inline void tripFond(int /*genre*/, float /*x*/, float /*y*/) {}
inline void tripChose(float /*proche*/, bool /*revient*/) {}
inline void tripConfort(bool /*oui*/) {}
inline void tripRencontre(int /*quoi*/, float /*part*/) {}
inline void tripFait(int /*sorte*/, float /*x*/, float /*y*/) {}
inline void tripButin(int /*quoi*/, float /*x*/, int /*rang*/) {}
inline void tripChezLui(int /*scene*/, bool /*matin*/, float /*temps*/) {}
#else
// genre : 0 aucun, 1 Prisme, 2 Dub, 3 Enfer (trip::Genre). niveau : 0 à 5. Appelée à chaque pas de jeu.
void tripEtat(int genre, float niveau, bool envol, float penombre);
// Vrai renvoi sur la vitre ; x, y de -1 à 1 sur la vitre ; change : le monde a changé.
// Joue tout de suite une note juste ; dans le Dub elle revient trois fois sur les contretemps.
void tripCoup(int genre, float niveau, float x, float y, bool change);
// Coup sourd et doux ; en Enfer, le noir : une inspiration, puis le coup à 0,62 s. Le son de défaite du jeu ne part plus : inutile de le couper.
void tripRate(int genre, float niveau);
// Objet pris : réponse immédiate, la musique change à la barre de mesure suivante.
void tripObjet(int genre);
// Anneau franchi ; x de -1 à 1 ; rang de 1 à 4 dans la guirlande.
void tripAnneau(int genre, float niveau, float x, int rang);
// Vitesse du joueur : 0 allure normale, 1 pleine lancée. Appelée à chaque pas.
void tripAllure(float part);

// Ce qui attend au sommet, à chaque pas : 0 rien, 1 un gardien (des tambours poussent la musique), 2 à 9 une salle
// d'arcade (la borne joue son morceau à elle). part : où il en est, de 0 à 1.
void tripRencontre(int quoi, float part);
// Un fait de la rencontre : rencontre::Dit::Sorte ; x, y de -1 à 1.
void tripFait(int sorte, float x, float y);
// Ramassé : 0 à 15 une trouvaille (bonus::Loot), 20 un éclat, 21 deux charmes se présentent, 22 un charme gardé, 23 un souffle,
// 24 le jeton passe, 25 il est pris, 26 un renvoi en plein cœur (rang : combien de suite), 27 le cinquième de suite, 28 un clin d'œil trouvé.
void tripButin(int quoi, float x, int rang);
// Chez lui, à chaque pas : le lieu (0 à 4) avant de partir et au petit jour, -1 le reste du temps ; temps : l'horloge de l'image.
void tripChezLui(int scene, bool matin, float temps);

// --- Facultatif : pour coller à l'image. ---
// L'ouverture (sortie du corps) dure « secondes » ; l'air s'ouvre à 53 % (le couloir
// apparaît, astral/sortie/sortie.metal). 0 : le joueur l'a passée, l'air s'ouvre tout
// de suite. À appeler juste après son::lancer() si la durée n'est pas 4 s puis 2 s.
void tripOuverture(float secondes);
// Temps entre la fin de partie et le choc sourd. 1,72 s par défaut : 86 % d'une fin de 2 s.
void tripDureeFin(float secondes);
// Une ouverture est franchie, par le joueur ou par la boule. son::pas() le fait déjà.
void tripPassage(float pan, bool joueur);
// La boule touche la membrane de lumière du fond. son::pas() le fait déjà.
void tripFond(int genre, float x, float y);
// La Chose : 0 au fond, 1 contre la vitre ; revient : la boule n'éclaire plus le fond.
// son::pas() le dit déjà d'après trip::chose() ; à redire après lui si le jeu a sa vraie place.
void tripChose(float proche, bool revient);
// Confort : ni cris, ni chuchotements, ni recul brutal. son::filtreBonus() le dit déjà.
void tripConfort(bool oui);
namespace detail {
// Pour mixer sans haut-parleur (essais) : la musique de « trames » est-elle prête ?
bool tripMusiquePrete(int trames);
}
#endif
}
