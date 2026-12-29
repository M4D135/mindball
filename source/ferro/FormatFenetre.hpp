#pragma once
#include "../../ferro-rust/arcade/include/ferro_arcade.h"

// Noms historiques de l’hôte. Les calculs vivent dans ferro_arcade::fenetre.
namespace formatfenetre {
using Taille = FerroTaille;
using Origine = FerroOrigine;
using Format = FerroFormat;
inline auto constexpr centrer = ferro_centrer;
inline auto constexpr portrait = ferro_portrait;
inline auto constexpr figeMonde = ferro_fige_monde;
inline auto constexpr ajuster = ferro_ajuster;
inline auto constexpr proposer = ferro_proposer;
inline auto constexpr focaleAffichee = ferro_focale_affichee;
}
