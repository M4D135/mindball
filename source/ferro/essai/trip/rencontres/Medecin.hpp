// Le médecin (datura) : un médecin de peste fait sa ronde. Sa lanterne pare la boule, ses corbeaux piquent, sa seringue vole.
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::medecin {
enum { Medecin = 1, Lanterne, Corbeau, Seringue }; // Medecin : a seringue levée, b masque fendu ; Corbeau : a battement d'ailes
inline const Fiche fiche{{"LE MÉDECIN", "THE DOCTOR", "EL MÉDICO"}, false, 60.f, 3, 0, detail::monterGardien<9>, detail::pasGardien<9>, nullptr};
}
