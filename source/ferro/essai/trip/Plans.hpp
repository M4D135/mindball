// Contrat de chargement commun à Metal et Direct3D. Toutes les distances sont
// en mètres dans le décor ; le raccord avec le couloir se fait dans l'image.
#pragma once
#include "ImageTrip.hpp"
#include "semis.h"
#include <array>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <vector>

namespace plans {
using Chemin = std::filesystem::path;
using Octets = std::vector<uint8_t>;
inline constexpr std::array<const char*, trip::kScenes> noms{
    "Fond", "Foret", "Plage", "Cercle", "Bains"
};
static_assert(sizeof(CadreFilm) == 80 && sizeof(PlanFilm) == 288);

struct Eclairage {
    bool jour;
    std::string lumiere(const std::string& lot) const {
        return lot + (jour ? "-matin.png" : "-eclaire.png");
    }
    std::string prefixe(int scene) const {
        return scene ? std::string(noms.at(scene)) + "-" : std::string{};
    }
    std::string details(int scene) const {
        return prefixe(scene) + (jour ? "Details-matin.png" : "Details.png");
    }
    std::string distance(int scene) const {
        return prefixe(scene) + (jour ? "Distance-matin.mm16" : "Distance.mm16");
    }
};

inline Octets lire(const Chemin& fichier, size_t taille, bool exacte = true) {
    std::ifstream flux(fichier, std::ios::binary | std::ios::ate);
    const auto n = flux.tellg();
    if (n <= 0 || size_t(n) > taille || (exacte && size_t(n) != taille))
        throw std::runtime_error("Plan absent ou taille incorrecte : " + fichier.filename().string());
    Octets octets(static_cast<size_t>(n));
    if (!flux.seekg(0).read(reinterpret_cast<char*>(octets.data()), n))
        throw std::runtime_error("Lecture incomplète : " + fichier.filename().string());
    return octets;
}

struct Lot {
    Octets sommets, classes;
    uint32_t nombre;
    Lot(const Chemin& dossier, const std::string& nom) {
        sommets = lire(dossier / (nom + ".sommets"), 32 * 2000000, false);
        nombre = trip_chambre_verifier(sommets.data(), sommets.size());
        if (!nombre) throw std::runtime_error("Maillage incorrect : " + nom);
        classes = lire(dossier / (nom + ".classes"), nombre / 3);
    }
};

inline PlanFilm cameras(const Chemin& dossier) {
    PlanFilm f{};
    const auto octets = lire(dossier / "Cameras.bin", 3 * sizeof(CadreFilm));
    // La troisième caméra du fichier sert au contrôle de la géométrie.
    std::memcpy(f.poses, octets.data(), sizeof f.poses);
    for (const auto& p : f.poses) {
        for (float x : p.projection) if (!std::isfinite(x) || std::abs(x) > 100.f)
            throw std::runtime_error("Projection invalide");
        for (float x : p.oeil) if (!std::isfinite(x) || std::abs(x) > 10.f)
            throw std::runtime_error("Caméra invalide");
        if (p.oeil[2] > -1.f || p.projection[11] < .5f)
            throw std::runtime_error("Orientation de caméra invalide");
    }
    return f;
}

inline PlanFilm cadre(PlanFilm f, const trip::Etat& e, const imagetrip::Tampon& t, float format) {
    const bool jour = imagetrip::matin(e);
    if (!trip_film_cadrer(&f, e.scene, jour, t.u.confort > .5f, jour ? e.fin : e.sortie,
                           t.u.horloge, std::clamp(format, .05f, 32.f), t.rencontre[2]))
        throw std::runtime_error("Paramètres du plan invalides");
    return f;
}
} // namespace plans
