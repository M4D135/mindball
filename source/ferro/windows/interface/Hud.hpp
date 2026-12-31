#pragma once
#include "../../Menu.hpp"
#include <cstdint>
#include <memory>

namespace ui {
// Les coordonnées d'entrée et les dimensions sont en pixels de fenêtre.
// Le facteur d'affichage permet de conserver les tailles en points sur les
// écrans haute densité. Le tableau renvoyé appartient au Hud et reste valide
// jusqu'au prochain dessin. BGRA8 prémultiplié, haut en premier, sans marge.
class Hud {
public:
    explicit Hud(bool enPoints=false); // événements en points sur macOS
    ~Hud();
    const std::uint8_t* dessiner(int largeur, int hauteur, const Etat& etat,
                                const Partie& jeu, double echelle = 1.);
    // Identifie le contenu dessiné, même si le tampon a gardé son adresse.
    std::uint64_t revision() const;
    Clic clic(double x, double y) const;
    Clic presser(double x, double y);
    void relacher();
    bool tabuler(Ecran courant, int direction, Vol vol = Vol::Voyage);
    Clic confirmerFocus(Ecran courant) const;
    void effacerFocus();
private:
    struct Dessin;
    std::unique_ptr<Dessin> dessin;
    bool points;
};
}
