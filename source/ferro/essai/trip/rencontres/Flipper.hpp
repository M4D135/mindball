// Le flipper : on est dans la table. Les champignons renvoient la boule sur les bandes, qui la relancent vers le fond : plus elle rebondit, plus ça paie.
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::flipper {
enum { Pare = 1, Bande, Volet, Lune }; // Pare : b lequel ; Bande : b côté ; Volet : b lequel ; Lune : a contente. p[0] : multiplicateur, 1 à 5 ; p[2] : s de TILT qui restent, la table est morte
inline void volets(Rencontre& r) { for (int i = 0; i < 5; ++i) if (auto* c = r.creer(Volet, -216.f + 108.f * float(i), -178, 850, 45, 50, 12)) { c->compte = true; c->b = float(i); c->finit = .45f; c->marge = 10; } }
inline void monter(Rencontre& r, const Monde&) {
    r.p[0] = 1; volets(r);
    constexpr float px[3] = {-205, 205, 0}, py[3] = {-40, -40, 118};
    for (int i = 0; i < 3; ++i) if (auto* c = r.creer(Pare, px[i], py[i], 735, 74, 74, 46)) { c->ronde = c->dure = true; c->b = float(i); c->pousse = 330; c->marge = 14; }
    for (int i = 0; i < 2; ++i) if (auto* c = r.creer(Bande, i ? 356.f : -356.f, 66, 340, 88, 124, 50)) { c->dure = true; c->b = i ? 1.f : -1.f; c->pousse = 160; c->marge = 12; }
    if (auto* c = r.creer(Lune, 0, -50, 880, 66, 66, 24, 999)) { c->compte = c->ronde = true; c->marge = 16; }
}
inline void pas(Rencontre& r, const Monde&, const Boule&, const Vitre&, float dt) {
    const bool tilt = r.p[2] > 0; if (tilt) { r.p[2] -= dt; r.p[0] = 1; }
    for (auto& c : r.cibles) if (c.genre == Volet || c.genre == Lune) c.decor = tilt;
    const float k = tilt ? 0.f : r.p[0];
    for (auto& c : r.cibles) if (c.vive()) switch (c.genre) {
        case Pare: c.points = int(60 * k); break;
        case Bande: c.points = int(30 * k); break;
        case Volet: c.points = int(100 * k); break;
        case Lune: c.points = int(400 * k); c.x = 250.f * std::sin((.55f + .03f * float(std::min(r.rang, 8))) * r.depuis); c.y = -62.f + 26.f * std::sin(.9f * r.depuis); c.a = std::max(0.f, c.a - 1.4f * dt); break;
        default: break;
    }
    if (r.combien(Volet) == 0) { r.p[1] += dt; if (r.p[1] > .7f) { r.p[1] = 0; r.points += int(300 * k); r.p[0] = std::min(5.f, k + 1.f); for (auto& c : r.cibles) if (c.genre == Volet) c.genre = 0; volets(r); } }
}
inline void coup(Rencontre& r, const Monde&, Cible& c, Boule& b, bool) {
    if (c.genre == Lune) c.a = 1;
    if (c.genre == Pare && b.vz < 0) { // il l'écarte vers la bande de ce côté : elle la prendra au retour
        const float cote = b.x > c.x ? 1.f : -1.f; if (c.b < 1.5f && r.hasard() < .7f) b.vx = (cote * 335.f - b.x) / .24f;
    } else if (c.genre == Bande && b.vz > 0) { // relancée vers le fond : elle vise juste
        const Cible* but = nullptr; float mieux = 1e9f; for (const auto& k : r.cibles) if (k.vive() && (k.genre == Volet || k.genre == Lune)) { const float e = std::abs(k.x - b.x) + 160.f * r.hasard(); if (e < mieux) { mieux = e; but = &k; } }
        if (but) { const float u = std::max(.2f, (but->z - b.z) / b.vz); b.vx = (but->x - b.x) / u; b.vy = (but->y - b.y) / u; }
    }
}
inline const Fiche fiche{{"LE FLIPPER", "PINBALL", "EL PINBALL"}, true, 50.f, 4, 4000, monter, pas, coup};
}
