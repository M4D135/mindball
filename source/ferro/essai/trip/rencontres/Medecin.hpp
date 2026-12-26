// Le médecin (datura) : un médecin de peste fait sa ronde. Sa lanterne pare la boule, ses corbeaux piquent, sa seringue vole.
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::medecin {
enum { Medecin = 1, Lanterne, Corbeau, Seringue }; // Medecin : a seringue levée, b masque fendu ; Corbeau : a battement d'ailes
inline void placer(Rencontre& r, float t, float vite) {
    auto* c = r.premiere(Medecin); if (!c) return;
    c->x = 225.f * std::sin(.44f * vite * t); c->tour = -4.f * std::cos(.44f * vite * t);
    for (auto& k : r.cibles) {
        if (!k.vive() || k.danger || k.renvoyee) continue;
        if (k.genre == Lanterne) { const float s = 1.2f * vite * t; k.x = std::clamp(c->x + 165.f * std::sin(s), -410.f, 410.f); k.y = 66.f - 30.f * std::abs(std::sin(s)); k.z = 540; k.tour = -16.f * std::cos(s); }
        if (k.genre == Corbeau) { const float s = .85f * vite * t + 2.094f * float(k.reste); k.x = std::clamp(c->x + 250.f * std::cos(s), -400.f, 400.f); k.y = -96.f + 58.f * std::sin(1.6f * s); k.z = 640.f + 130.f * std::sin(s); k.a = std::sin(9.f * t + 2.f * float(k.reste)); k.tour = 12.f * std::sin(s); }
    }
}
inline void monter(Rencontre& r, const Monde&) {
    auto* c = r.creer(Medecin, 0, 34, 690, 92, 206, 70, 10 + std::min(r.rang / 3, 3)); c->compte = true; c->marge = 88; c->finit = 1.9f; c->points = 50;
    if (auto* l = r.creer(Lanterne, 150, 40, 540, 38, 50, 32)) { l->dure = true; l->marge = 62; l->points = 0; l->finit = 1.9f; }
    for (int i = 0; i < 3; ++i) if (auto* k = r.creer(Corbeau, 0, -90, 640, 52, 30, 36)) { k->ronde = true; k->reste = i; k->points = 20; k->marge = 40; k->finit = .8f; }
    r.p[1] = 2.8f; r.p[2] = 6.f; placer(r, 0, 1);
}
inline void pas(Rencontre& r, const Monde& m, const Boule&, const Vitre& v, float dt) {
    auto* c = r.premiere(Medecin); if (!c) return;
    placer(r, r.depuis, 1.f + .05f * float(std::min(r.rang, 8)));
    c->b += ((c->vies * 2 <= c->toutes ? 1.f : 0.f) - c->b) * std::min(1.f, 2.f * dt);
    int vole = 0; for (auto& k : r.cibles) if (k.vive() && (k.danger || k.renvoyee)) { ++vole; if (k.genre == Corbeau) k.a = std::sin(16.f * k.age); }
    const float vx = std::clamp(v.x + r.entre(-180.f, 180.f), -m.X + 90.f, m.X - 90.f), vy = std::clamp(v.y + r.entre(-90.f, 90.f), -m.Y + 80.f, m.Y - 80.f);
    r.p[2] -= dt; if (r.p[2] <= 0.f && vole < 2) { // un corbeau pique vers la vitre
        r.p[2] = std::max(3.5f, 6.5f - .3f * float(r.rang));
        for (auto& k : r.cibles) if (k.vive() && k.genre == Corbeau && !k.danger && !k.renvoyee) { k.danger = true; k.solide = false; k.age = 0; k.points = 0; k.vx = (vx - k.x) / 1.8f; k.vy = (vy - k.y) / 1.8f; k.vz = -k.z / 1.8f; r.dire(Dit::Lance, k); break; }
    }
    r.p[1] -= dt; c->a += ((r.p[1] < .95f ? 1.f : 0.f) - c->a) * std::min(1.f, 5.f * dt);
    if (r.p[1] <= 0.f) { if (vole < 2) r.lancer(Seringue, c->x + 124.f, c->y - 120.f, c->z - 110.f, vx, vy, 1.6f, 34.f); r.p[1] = std::max(2.4f, 4.2f - .2f * float(r.rang)) + r.entre(0.f, .7f); }
}
inline const Fiche fiche{{"LE MÉDECIN", "THE DOCTOR", "EL MÉDICO"}, false, 60.f, 3, 0, monter, pas, nullptr};
}
