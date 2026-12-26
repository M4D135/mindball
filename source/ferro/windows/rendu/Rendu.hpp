#pragma once
#include <windows.h>
#include <filesystem>
#include <cstdint>
#include <memory>

class Partie;
namespace fx {struct Effets;}

namespace tripwin {
class Rendu {
    struct Interne;
    std::unique_ptr<Interne> moteur;
public:
    Rendu(HWND fenetre, const std::filesystem::path& ressources);
    ~Rendu();
    void afficher(const Partie& jeu, const fx::Effets& effets, int largeur, int hauteur,
                  bool confort, bool pause, double horloge, const std::uint8_t *hud, bool pleineDefinition);
    void capturer(const std::filesystem::path& chemin);
};
}
