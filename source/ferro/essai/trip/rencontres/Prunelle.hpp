// L'œil kaléidoscope (Buvard) : fermé, rien ne l'atteint. Six cristaux tournent devant lui et gardent le passage.
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::prunelle {
enum { Oeil = 1, Petale, Larme }; // Oeil : a paupières fermées, b il va pleurer, c et d regard ; Petale : c sa teinte
inline void petale(Rencontre& r, int i) { if (auto* p = r.creer(Petale, 0, 0, 548, 40, 50, 18)) { p->reste = i; p->c = float(i) / 6.f; p->marge = 30; p->points = 10; p->finit = .6f; } }
inline void placer(Rencontre& r, float t) {
    auto* c = r.premiere(Oeil); if (!c) return;
    c->x = 150.f * std::sin(.5f * t); c->y = 16.f * std::sin(.9f * t);
    for (auto& p : r.cibles) if (p.vive() && p.genre == Petale) { const float a = .42f * t + 1.0472f * float(p.reste), k = std::min(1.f, p.age / .6f + (t <= 0.f ? 1.f : 0.f)); p.x = c->x + 212.f * k * std::cos(a); p.y = c->y * .5f + 178.f * k * std::sin(a); p.tour = a * 57.29578f + 90.f; }
}
inline void monter(Rencontre& r, const Monde&) {
    auto* c = r.creer(Oeil, 0, 0, 700, 134, 134, 134, 9 + std::min(r.rang / 3, 3)); c->compte = c->ronde = true; c->marge = 88; c->finit = 1.9f; c->points = 50;
    for (int i = 0; i < 6; ++i) petale(r, i);
    r.p[1] = 3.f; r.p[3] = 4.5f; placer(r, 0);
}
inline void pas(Rencontre& r, const Monde& m, const Boule& b, const Vitre& v, float dt) {
    auto* c = r.premiere(Oeil); if (!c) return;
    placer(r, r.depuis); r.p[3] -= dt; // il cligne : 0,6 s pour fermer, une seconde fermé
    if (r.p[3] < -1.6f) r.p[3] = r.entre(5.f, 7.f) - .2f * float(std::min(r.rang, 8));
    c->a = std::clamp(c->a + (r.p[3] < 0.f ? dt : -dt) / .6f, 0.f, 1.f); c->dure = c->a > .6f;
    if (r.p[2] == 0.f && c->vies * 2 <= c->toutes) { r.p[2] = 1; bool la[6]{}; for (const auto& p : r.cibles) if (p.vive() && p.genre == Petale) la[p.reste] = true; for (int i = 0, n = 0; i < 6 && n < 3; ++i) if (!la[i]) { petale(r, i); ++n; } }
    c->c += (std::clamp((b.x - c->x) / 300.f, -1.f, 1.f) - c->c) * std::min(1.f, 5.f * dt); c->d += (std::clamp((b.y - c->y) / 200.f, -1.f, 1.f) - c->d) * std::min(1.f, 5.f * dt);
    if (c->a < .2f || r.p[1] < .8f) r.p[1] -= dt;
    c->b += ((r.p[1] < .8f ? 1.f : 0.f) - c->b) * std::min(1.f, 5.f * dt);
    if (r.p[1] <= 0.f) {
        r.lancer(Larme, c->x, c->y + 70.f, c->z - 150.f, std::clamp(v.x + r.entre(-180.f, 180.f), -m.X + 90.f, m.X - 90.f), std::clamp(v.y + r.entre(-90.f, 90.f), -m.Y + 80.f, m.Y - 80.f), 1.8f, 34.f);
        r.p[1] = std::max(2.4f, 4.f - .18f * float(r.rang)) + r.entre(0.f, .7f);
    }
}
inline const Fiche fiche{{"L'ŒIL KALÉIDOSCOPE", "THE KALEIDOSCOPE EYE", "EL OJO CALEIDOSCOPIO"}, false, 60.f, 3, 0, monter, pas, nullptr};
}
