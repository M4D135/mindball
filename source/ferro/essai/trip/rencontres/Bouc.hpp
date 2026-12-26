// Le bouc (messe noire) : tant que trois de ses cinq cierges brûlent, rien ne l'atteint ; à mi-vie il en rallume trois.
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::bouc {
enum { Tete = 1, Corne, Cierge, Braise }; // Tete : a gueule, b colère, c et d regard ; Corne : b de quel côté ; Cierge : a flamme
inline void allumer(Rencontre& r, int i, float retard) {
    if (auto* c = r.creer(Cierge, 0, 0, 500, 21, 50, 21, 1)) { c->compte = true; c->reste = i; c->compteur = -retard; c->points = 20; c->marge = 26; c->finit = .6f; }
}
inline void placer(Rencontre& r, float t, float dt) { // les cornes suivent la tête, les cierges tournent en étoile
    auto* c = r.premiere(Tete); if (!c) return;
    const float an = c->tour * 3.14159265f / 180.f;
    for (auto& k : r.cibles) {
        if (!k.vive()) continue;
        if (k.genre == Corne) { const float dx = 108.f * k.b, dy = -138.f; k.x = c->x + dx * std::cos(an) - dy * std::sin(an); k.y = c->y + dx * std::sin(an) + dy * std::cos(an); k.z = c->z + 18.f; k.tour = c->tour; }
        if (k.genre == Cierge) { const float q = (-90.f + 72.f * float(k.reste)) * 3.14159265f / 180.f + .16f * t; k.compteur += dt; k.x = 300.f * std::cos(q); k.y = 16.f + 158.f * std::sin(q) + 6.f * std::sin(1.6f * t + float(k.reste)); k.z = 500.f + 30.f * std::sin(q); k.a = std::clamp(2.f * k.compteur, 0.f, 1.f); }
    }
}
inline void monter(Rencontre& r, const Monde&) {
    auto* c = r.creer(Tete, 0, 20, 660, 84, 122, 92, 9 + std::min(r.rang / 3, 3)); c->compte = c->ronde = c->dure = true; c->marge = 66; c->finit = 1.9f; c->points = 50;
    for (int k = 0; k < 2; ++k) if (auto* h = r.creer(Corne, 0, 0, 690, 76, 84, 34)) { h->dure = h->ronde = true; h->b = k ? 1.f : -1.f; h->marge = 26; h->finit = 1.9f; h->points = 0; }
    for (int i = 0; i < 5; ++i) allumer(r, i, 0.f);
    r.p[1] = 2.6f; placer(r, 0, .5f);
}
inline void pas(Rencontre& r, const Monde& m, const Boule& b, const Vitre& v, float dt) {
    auto* c = r.premiere(Tete); if (!c) return;
    const float t = r.depuis; const int n = r.combien(Cierge); c->dure = n >= 3;
    if (r.p[2] == 0.f && c->vies * 2 <= c->toutes) { r.p[2] = 1; bool la[5]{}; for (const auto& k : r.cibles) if (k.vive() && k.genre == Cierge) la[k.reste] = true; for (int i = 0, f = 0; i < 5 && f < 3; ++i) if (!la[i]) allumer(r, i, .25f * float(f++)); }
    c->x = 105.f * std::sin(.46f * t); c->y = 26.f + 20.f * std::sin(.8f * t); c->tour = 7.f * std::sin(.61f * t);
    c->c += (std::clamp((b.x - c->x) / 260.f, -1.f, 1.f) - c->c) * std::min(1.f, 5.f * dt); c->d += (std::clamp((b.y - c->y) / 200.f, -1.f, 1.f) - c->d) * std::min(1.f, 5.f * dt);
    c->b += ((c->dure ? .15f : 1.f) - c->b) * std::min(1.f, 2.f * dt);
    placer(r, t, dt);
    r.p[1] -= dt; c->a += ((r.p[1] < .9f ? 1.f : 0.f) - c->a) * std::min(1.f, 5.f * dt);
    if (r.p[1] <= 0.f) {
        r.lancer(Braise, c->x, c->y + 88.f, c->z - 130.f, std::clamp(v.x + r.entre(-180.f, 180.f), -m.X + 90.f, m.X - 90.f), std::clamp(v.y + r.entre(-90.f, 90.f), -m.Y + 80.f, m.Y - 80.f), 1.75f, 40.f);
        r.p[1] = std::max(2.4f, 4.2f - .2f * float(r.rang)) + r.entre(0.f, .8f);
    }
}
inline void coup(Rencontre& r, const Monde&, Cible& c, Boule&, bool morte) { if (c.genre == Tete && morte) for (auto& k : r.cibles) if (k.vive()) k.mort = 0; }
inline const Fiche fiche{{"LE BOUC", "THE GOAT", "EL MACHO CABRÍO"}, false, 60.f, 3, 0, monter, pas, coup};
}
