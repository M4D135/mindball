// Adaptateur des secteurs de Ferro vers semis/src/murs.rs.
// Les chaînes, le thème et les tableaux du moteur restent chez Ferro.
#pragma once
#include "../../Infini.hpp"
#include <cstddef>
#include <cstdint>
#include <vector>

namespace murstrip {
inline constexpr float kPercer = 292.f;     // cm devant la vitre : plus près, le solide touché éclate.
inline constexpr float kDevantMur = 215.f;  // cm entre le mur et les obstacles latéraux.

inline FRicocheyGateData mur(const char* id, float z, const char* forme, float x, float y, float large, float haut, float epais = 110.f) {
    FRicocheyGateData g;
    g.Id = id; g.Color = "69e2ff"; g.Z = z; g.Thickness = epais;
    FRicocheyHoleData t;
    t.Shape = forme; t.X = x; t.Y = y; t.Width = large; t.Height = haut;
    g.Holes.Add(t);
    return g;
}
inline FRicocheyObstacleData solide(const char* id, float z, const char* forme, float x, float y, float large, float haut, float profond, int vies = 1) {
    FRicocheyObstacleData o;
    o.Id = id; o.Color = "69e2ff"; o.Z = z; o.Shape = forme; o.X = x; o.Y = y;
    o.Width = large; o.Height = haut; o.Depth = profond; o.bBreakable = true; o.HitPoints = vies;
    return o;
}

namespace detail {
struct Mur { float z, epaisseur; std::uint32_t ouvertures; bool ascenseur; };
struct Trou {
    float x, y, largeur, hauteur, amplitude, periode;
    bool triangle, losange, coulisse, guillotine, vertical;
    const char *forme, *mode;
};
struct Cargo { float z, profondeur; bool debut, secondRang, retire, fixe; };
struct Ajout {
    const char *id, *forme, *mode;
    float z, centre[2], taille[3], amplitude, periode, vitesse, phase;
    bool porte;
};
struct Section {
    const Mur* murs; std::size_t nbMurs;
    Trou* trous; std::size_t nbTrous;
    Cargo* cargos; std::size_t nbCargos;
};
static_assert(sizeof(Mur) == 16 && sizeof(Trou) == 48 && sizeof(Cargo) == 12);
static_assert(sizeof(Ajout) == 72 && sizeof(Section) == 48);
using Ajouter = void (*)(void*, const Ajout*);
extern "C" float trip_murs(Section, std::uint32_t rang, float longueur, float devant, void*, Ajouter);
extern "C" void trip_flancs(float z, float cote, std::uint32_t sorte, void*, Ajouter);

// Un ajout peut réallouer les tableaux de Ferro. Les entrées de Rust sont
// des copies indépendantes et ne contiennent aucun pointeur dans ces tableaux.
inline void ajouter(void* destination, const Ajout* a) {
    auto& s = *static_cast<FRicocheyStageData*>(destination);
    const auto& [x, y] = a->centre;
    const auto& [l, h, p] = a->taille;
    if (a->porte) {
        auto g = mur(a->id, a->z, a->forme, x, y, l, h, p);
        if (a->mode) {
            auto& t = g.Holes[0];
            t.Mode = a->mode; t.Axis = "y"; t.Amplitude = a->amplitude; t.Period = a->periode;
        }
        s.Gates.Add(std::move(g));
    } else {
        auto o = solide(a->id, a->z, a->forme, x, y, l, h, p);
        if (a->mode) {
            o.Mode = a->mode; o.Amplitude = a->amplitude; o.Speed = a->vitesse; o.Phase = a->phase;
        }
        s.Obstacles.Add(std::move(o));
    }
}
} // namespace detail

inline void flanquer(FRicocheyStageData& s, float z, float cote, int sorte) {
    detail::trip_flancs(z, cote, std::uint32_t(sorte), &s, detail::ajouter);
}

inline void premiere(FRicocheyStageData& s) {
    s.Gates.Reset(); s.Obstacles.Reset();
    s.Span = detail::trip_murs({}, 0, s.Span, kDevantMur, &s, detail::ajouter);
}

inline void adoucir(FRicocheyStageData& s, int rang) {
    std::vector<detail::Mur> murs;
    std::vector<detail::Trou> trous;
    std::vector<detail::Cargo> cargos;
    murs.reserve(s.Gates.size()); trous.reserve(s.Gates.size()); cargos.reserve(s.Obstacles.size());
    for (const auto& g : s.Gates) {
        murs.push_back({g.Z, g.Thickness, std::uint32_t(g.Holes.Num()), g.Id == "derive-ascenseur"});
        for (const auto& h : g.Holes)
            trous.push_back({h.X, h.Y, h.Width, h.Height, h.Amplitude, h.Period,
                h.Shape == "triangle", h.Shape == "losange", h.Mode == "slider",
                h.Mode == "double_guillotine", false, nullptr, nullptr});
    }
    for (const auto& o : s.Obstacles)
        cargos.push_back({o.Z, o.Depth, o.Id.ends_with("-0"),
            o.Id.ends_with("-2") || o.Id.ends_with("-3"), false, false});

    detail::Section section{murs.data(), murs.size(), trous.data(), trous.size(), cargos.data(), cargos.size()};
    detail::trip_murs(section, std::uint32_t(rang), s.Span, kDevantMur, &s, detail::ajouter);

    // Seuls les objets présents à l'entrée ont des champs à reporter.
    std::size_t k = 0;
    for (std::size_t i = 0; i < murs.size(); ++i) {
        for (auto& h : s.Gates[i].Holes) {
            const auto& t = trous[k++];
            h.X = t.x; h.Y = t.y; h.Width = t.largeur; h.Height = t.hauteur;
            h.Amplitude = t.amplitude; h.Period = t.periode;
            if (t.forme) h.Shape = t.forme;
            if (t.mode) h.Mode = t.mode;
            if (t.vertical) h.Axis = "y";
        }
    }
    for (int i = int(cargos.size()) - 1; i >= 0; --i) {
        const auto& c = cargos[i];
        if (c.retire) { s.Obstacles.RemoveAt(i); continue; }
        auto& o = s.Obstacles[i];
        o.Z = c.z;
        if (c.fixe) { o.Mode = "fixed"; o.Amplitude = 0; o.HitPoints = 1; }
    }
}
} // namespace murstrip
