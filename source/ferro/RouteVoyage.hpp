#pragma once

// Les actions visibles et celles du dispatcher dérivent de la même décision.
// « Ancien » désigne la reprise V1/V2 déjà sélectionnée par son propre codec.
namespace routevoyage {
enum class EtatV3 { Absent, Actif, Termine, Invalide };
enum class Action { Aucune, ReprendreAncien, CreerCapsules, ReprendreCapsules, RecommencerCapsules };
struct Porte {
    Action principale=Action::Aucune, secondaire=Action::Aucune;
    EtatV3 capsules=EtatV3::Absent;
};
constexpr Porte orienter(bool ancien,EtatV3 capsules){
    using E=EtatV3;using A=Action;
    switch(capsules){
    case E::Actif:return {A::ReprendreCapsules,ancien?A::ReprendreAncien:A::Aucune,capsules};
    case E::Absent:return {ancien?A::ReprendreAncien:A::CreerCapsules,
                          ancien?A::CreerCapsules:A::Aucune,capsules};
    case E::Termine:return {ancien?A::ReprendreAncien:A::RecommencerCapsules,
                            ancien?A::RecommencerCapsules:A::Aucune,capsules};
    case E::Invalide:return {ancien?A::ReprendreAncien:A::Aucune,A::Aucune,capsules};
    }
    return {};
}
constexpr bool autorise(Porte choix,Action a){
    return a!=Action::Aucune&&(a==choix.principale||a==choix.secondaire);
}
}
