// La toute première balle : un palet blanc sur du noir. À chaque but, la salle passe à l'époque suivante, jusqu'à la nôtre.
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::pingpong {
enum { Palet = 1, But }; // Palet : a son époque (0 à 5), b et c où il regarde ; But : a son époque
inline const Fiche fiche{{"LA PREMIÈRE BALLE", "THE FIRST BALL", "LA PRIMERA BOLA"}, true, 60.f, 5, 600, detail::monterSalle<17>, detail::pasSalle<17>, detail::coupSalle<17>};
}
