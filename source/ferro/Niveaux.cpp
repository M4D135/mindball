// Tables hors ligne. Le lecteur d'origine s'exécute sur une vue en lecture
// seule des valeurs JSON, contrôlées et converties par niveaux.py au build.
#include "RicocheyLevelData.h"
#include <bit>
#include <optional>
#include <span>
#include <string_view>

namespace {
struct Champ {
    uint16 cle;
    uint16 type; // 0 nombre, 1 chaîne, 2 booléen, 3+n collection de n champs
    uint32 valeur;
};
#include "Packs.inc"

struct Objet {
    std::span<const Champ> contenu;
    bool IsValid() const { return contenu.data() != nullptr; }
    const Champ* trouver(std::string_view nom) const {
        for (const auto& champ : contenu)
            if (nom == textes[champ.cle]) return &champ;
        return nullptr;
    }
};

Objet JsonObject(const Champ& champ) {
    if (champ.type < 3) return {};
    return {std::span(champs).subspan(champ.valeur, champ.type - 3)};
}
Objet ObjectField(Objet objet, const char* nom) {
    const auto* champ = objet.trouver(nom);
    return champ ? JsonObject(*champ) : Objet{};
}
std::optional<std::span<const Champ>> ArrayField(Objet objet, const char* nom) {
    auto liste = ObjectField(objet, nom);
    if (!liste.IsValid()) return std::nullopt;
    return liste.contenu;
}
float Number(Objet objet, const char* nom, float defaut) {
    const auto* champ = objet.trouver(nom);
    return champ && champ->type == 0 ? std::bit_cast<float>(champ->valeur) : defaut;
}
int32 Integer(Objet objet, const char* nom, int32 defaut) {
    return FMath::RoundToInt(Number(objet, nom, static_cast<float>(defaut)));
}
FString String(Objet objet, const char* nom, const FString& defaut = {}) {
    const auto* champ = objet.trouver(nom);
    return champ && champ->type == 1 ? FString(textes[champ->valeur]) : defaut;
}
bool Boolean(Objet objet, const char* nom, bool defaut) {
    const auto* champ = objet.trouver(nom);
    return champ && champ->type == 2 ? champ->valeur != 0 : defaut;
}
} // namespace

// Les méthodes de gameplay, la progression et le réglage des passages sont
// prélevés dans RicocheyLevelData.cpp, sans recopier leurs calculs.
#include "Regles.inc"

bool FRicocheyLevelPack::IsEpisodeAvailable(int32 numero) {
    return numero >= 1 && numero <= static_cast<int32>(std::size(episodes));
}
bool FRicocheyLevelPack::LoadBundledEpisodeOne() { return LoadBundledEpisode(1); }
bool FRicocheyLevelPack::LoadDraftOrBundled() { return LoadBundledEpisodeOne(); }
