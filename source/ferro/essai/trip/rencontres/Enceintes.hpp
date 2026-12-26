// Le mur du son (herbe) : neuf enceintes de fête de rue, et un lion dont la gueule est le haut-parleur.
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::enceintes {
enum { Caisse = 1, Lion, Onde, Cadre, Guirlande }; // Caisse : a charge, b abîmée, c couleur + 4 × modèle, d battement ; Lion : a éveil, b charge, d battement
inline void monter(Rencontre& r, const Monde&) {
    for (int i = 0; i < 9; ++i) {
        const float x = 182.f * float(i % 3 - 1), y = 138.f * float(i / 3 - 1) + 22.f; const bool lion = i == 4;
        auto* c = lion ? r.creer(Lion, x, y, 650, 98, 88, 80, 5 + std::min(r.rang / 3, 3)) : r.creer(Caisse, x, y, 690, 87, 65, 62, 2);
        c->compte = true; c->reste = i; c->points = 30; c->finit = lion ? 1.9f : 1.1f; c->marge = lion ? 46.f : 16.f; c->ronde = c->dure = lion;
        if (!lion) c->c = float((i + i / 3) % 3) + 4.f * float(i / 3 == 0 ? 2 : i / 3 == 1 ? 1 : 0);
    }
    if (auto* g = r.creer(Guirlande, 0, -204, 660, 278, 26, 12)) { g->decor = true; g->reste = -1; }
    r.p[1] = -1; r.p[2] = 1.4f;
}
inline void pas(Rencontre& r, const Monde& m, const Boule&, const Vitre& v, float dt) {
    const float T = 60.f / 70.f, t = r.depuis, bat = std::exp(-5.f * std::fmod(t, T)), dx = 54.f * std::sin(.52f * t);
    const int n = r.combien(Caisse); Cible* charge = nullptr;
    for (auto& c : r.cibles) {
        if (!c.vive() || c.genre == Onde) continue;
        c.x = (c.reste < 0 ? 0.f : 182.f * float(c.reste % 3 - 1)) + dx; c.d = bat;
        if (c.genre == Lion) { c.dure = n > 3; c.a += ((n > 3 ? 0.f : 1.f) - c.a) * std::min(1.f, 3.f * dt); if (n <= 3) c.z += (600.f - c.z) * std::min(1.f, dt); }
        float& monte = c.genre == Lion ? c.b : c.a;
        if (c.genre <= Lion) { if (int(r.p[1]) == c.reste) charge = &c; else monte = std::max(0.f, monte - 4.f * dt); }
    }
    r.p[2] -= dt;
    if (r.p[1] < 0.f && r.p[2] <= 0.f) { // une enceinte prend son souffle
        for (int k = 0, d = int(r.hasard() * 8.99f); k < 9 && r.p[1] < 0.f; ++k) for (auto& c : r.cibles)
            if (c.vive() && c.reste == (d + k * 2) % 9 && (c.genre == Caisse || (c.genre == Lion && !c.dure))) { r.p[1] = float(c.reste); break; }
    } else if (r.p[1] >= 0.f && !charge) { r.p[1] = -1; r.p[2] = .6f; }
    else if (charge) {
        float& monte = charge->genre == Lion ? charge->b : charge->a; monte += dt / (2.f * T);
        if (monte >= 1.f) {
            const auto tirer = [&](const Cible& c, float en) { r.lancer(Onde, c.x, c.y, c.z - 80.f, std::clamp(v.x + r.entre(-170.f, 170.f), -m.X + 90.f, m.X - 90.f), std::clamp(v.y + r.entre(-90.f, 90.f), -m.Y + 80.f, m.Y - 80.f), en, 46.f); };
            tirer(*charge, 1.7f); if (r.rang >= 5) for (auto& c : r.cibles) if (c.vive() && c.genre == Caisse && c.reste == 8 - charge->reste) { tirer(c, 2.1f); break; }
            r.p[1] = -1; r.p[2] = std::max(.9f, 2.5f - .18f * float(r.rang));
        }
    }
}
inline void coup(Rencontre& r, const Monde&, Cible& c, Boule&, bool morte) {
    if (c.genre != Caisse) return;
    c.b = 1; c.tour = r.entre(-5.f, 5.f);
    if (morte) if (auto* k = r.creer(Cadre, c.x, c.y, c.z, c.lx, c.ly, c.lz)) { k->decor = true; k->reste = c.reste; k->tour = c.tour; }
}
inline const Fiche fiche{{"LE MUR DU SON", "THE WALL OF SOUND", "EL MURO DE SONIDO"}, false, 60.f, 3, 0, monter, pas, coup};
}
