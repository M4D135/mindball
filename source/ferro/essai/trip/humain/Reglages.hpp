// Réglages de départ conseillés pour Ricochey Trip, sortis du banc « main
// humaine » (Banc.cpp) le 22 décembre 2026. Aucun humain n'a joué : ce sont
// des robots qui imitent une main. À corriger avec de vraies parties.
//
// Le levier qui compte est le temps d'aller-retour de la boule, bien plus que
// la taille de la vitre ou l'angle. Il est donné en temps de la musique (140
// à la minute) : la boule revient alors sur le temps.
//
// Pour que ces chiffres tiennent dans le jeu, il faut y faire ce que fait le banc :
//   - après chaque renvoi, chaque lancer et chaque rebond, remettre la vitesse
//     de profondeur à  vitesse × trip::facteurBoule()  : sinon la simulation la
//     remonte toute seule à 1 120 cm/s (renvoi de la vitre et rebond sur une
//     porte) et l'accélère jusqu'à 32 % près d'un obstacle ;
//   - après chaque renvoi, multiplier BallVelocity et BallSpin par  angle  ;
//   - taille de la vitre : PaddleBonusScale = vitre / 210 ;
//   - poser le premier mur plein à  mur(d)  cm de la place de départ, et ne
//     pas faire avancer le joueur tout seul ;
//   - à la manette : stick en position, jamais en vitesse au départ.
#pragma once

namespace humain {

inline constexpr float kTempsMusique = 60.f / 140.f; // s

struct Depart {
    float vitesse;     // cm/s : boule en profondeur, sans trip
    float vitre;       // cm : côté de la vitre
    float angle;       // part de la vitesse de côté d'origine que la vitre donne
    float allerRetour; // en temps de la musique, joueur arrêté
};

// Mac, souris ou pavé. Débutant : 99 % des boules en échange, premier envol vers 22 s.
inline constexpr Depart kDepartSouris{900.f, 250.f, .7f, 5.f};
// Téléphone ou tablette au pouce, et manette en position. Débutant : 99 %.
inline constexpr Depart kDepartPouce{800.f, 300.f, .5f, 6.f};

inline constexpr float secondes(const Depart& d) { return d.allerRetour * kTempsMusique; }
// Distance du mur qui renvoie la boule, en cm, depuis la vitre.
inline constexpr float mur(const Depart& d) { return secondes(d) * d.vitesse * .5f; }

} // namespace humain
