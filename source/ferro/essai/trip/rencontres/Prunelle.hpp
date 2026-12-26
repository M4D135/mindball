// L'œil kaléidoscope (Buvard) : fermé, rien ne l'atteint. Six cristaux tournent devant lui et gardent le passage.
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::prunelle {
enum { Oeil = 1, Petale, Larme }; // Oeil : a paupières fermées, b il va pleurer, c et d regard ; Petale : c sa teinte
inline const Fiche fiche{{"L'ŒIL KALÉIDOSCOPE", "THE KALEIDOSCOPE EYE", "EL OJO CALEIDOSCOPIO"}, false, 60.f, 3, 0, detail::monterGardien<3>, detail::pasGardien<3>, nullptr};
}
