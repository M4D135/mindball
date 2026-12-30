#pragma once
#include <windows.h>
#include <filesystem>
#include <cstdint>
#include <memory>

class Partie;
namespace fx {struct Effets;}
namespace vitrailvortex {struct Collecte;}
namespace ui {struct Etat;}

namespace tripwin {
class Rendu {
    struct Interne;
    std::unique_ptr<Interne> moteur;
public:
    Rendu(HWND fenetre, const std::filesystem::path& ressources);
    ~Rendu();
    void afficher(const Partie& jeu, const fx::Effets& effets, const vitrailvortex::Collecte& collecte,
                  int largeur, int hauteur,
                  const ui::Etat& vue, double horloge, const std::uint8_t *hud,
                  std::uint64_t revisionHud, bool temoinPlat);
    void capturer(const std::filesystem::path& chemin);
};
}
