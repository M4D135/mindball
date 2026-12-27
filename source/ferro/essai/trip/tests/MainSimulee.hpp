// Une main simulée qui joue une rencontre, sans moteur ni image : l'essai de la règle et l'atelier s'en servent.
#pragma once
#include "../rencontres/Toutes.hpp"
namespace rencontre {
struct Resultat { bool gagne = false, fini = false; float duree = 0; int blessures = 0, coups = 0, renvois = 0, rates = 0, dangers = 0, parades = 0; double somme = 0; };
// adresse : 1 vise et ne rate jamais ; 0,6 : une main ordinaire ; 0 : personne.
template <class Regard> Resultat jouer(int q, int rang, float adresse, std::uint32_t graine, Regard&& regard) {
    const Monde m; const Fiche& f = *fiche(q); Rencontre r; Resultat b; commencer(r, q, f, rang, graine, m);
    std::uint32_t h = graine * 7919u + 17u; const auto de = [&] { h ^= h << 13; h ^= h >> 17; h ^= h << 5; return float(h & 0xffffu) / 65535.f; };
    Boule balle{0, 0, 40, 60, 30, 1150, true, false}; Vitre v; float erreurX = 0, erreurY = 0, sert = 0; const float dt = 1.f / 120.f;
    const float X = m.X - m.rayon, Y = m.Y - m.rayon;
    for (int i = 0; i < 120 * 200 && r.phase != Rencontre::Fini; ++i) {
        // La main : la boule si elle arrive, sinon ce qui vient vers elle.
        float bx = v.x, by = v.y; const Cible* vient = nullptr;
        for (const auto& c : r.cibles) if (c.vive() && (c.danger || c.cadeau) && c.z > -40.f && (!vient || c.z / -c.vz < vient->z / -vient->vz)) vient = &c;
        const float arrive = balle.la && balle.vz < 0 ? balle.z / -balle.vz : 9.f;
        if (vient && vient->z / std::max(1.f, -vient->vz) < arrive) { bx = vient->x + vient->vx * std::max(0.f, vient->z / std::max(1.f, -vient->vz)); by = vient->y + vient->vy * std::max(0.f, vient->z / std::max(1.f, -vient->vz)); }
        else if (arrive < 9.f) { bx = balle.x + balle.vx * arrive; by = balle.y + balle.vy * arrive; bx = std::abs(bx) > X ? std::copysign(2 * X - std::abs(bx), bx) : bx; by = std::abs(by) > Y ? std::copysign(2 * Y - std::abs(by), by) : by; }
        // Il décale sa vitre pour envoyer la boule vers la cible la plus proche de l'axe.
        const Cible* but = nullptr; float mieux = 1e9f;
        for (const auto& c : r.cibles) if (c.vive() && c.compte && !c.dure) { const float e = std::hypot(c.x - bx, c.y - by); if (e < mieux) { mieux = e; but = &c; } }
        if(r.duel && arrive<9.f && adresse>0){
            // Jouer le côté découvert, sans connaître la prochaine position de la garde.
            const auto& g=r.cibles.back();
            bx-=std::copysign(44.f,g.x<0.f?1.f:-1.f)*adresse;
            by-=std::copysign(30.f,g.y<0.f?1.f:-1.f)*adresse;
        } else if (but && arrive < 9.f && adresse > 0) { bx -= std::clamp((but->x - bx) * .19f, -55.f, 55.f); by -= std::clamp((but->y - by) * .24f, -55.f, 55.f); }
        const float pas = (adresse > .9f ? 2400.f : 1100.f) * dt;
        if (adresse > 0) { v.x += std::clamp(bx + erreurX - v.x, -pas, pas); v.y += std::clamp(by + erreurY - v.y, -pas, pas); }
        v.x = std::clamp(v.x, -m.X + v.demi, m.X - v.demi); v.y = std::clamp(v.y, -m.Y + v.demi, m.Y - v.demi);
        // La rencontre elle-même assure le rebond de fond pendant le jeu.
        if (r.phase==Rencontre::Arrive || (r.phase==Rencontre::Joue && r.depuis<=.35f)) {
            balle.z=40.f;balle.x=v.x;balle.y=v.y;
        } else if (r.phase!=Rencontre::Joue) {
            balle.la=false;
        } else if (balle.la) {
            balle.x += balle.vx * dt; balle.y += balle.vy * dt; balle.z += balle.vz * dt;
            if (std::abs(balle.x) > X) { balle.x = std::copysign(X, balle.x); balle.vx = -balle.vx; }
            if (std::abs(balle.y) > Y) { balle.y = std::copysign(Y, balle.y); balle.vy = -balle.vy; }
            if (balle.z < 0.f) {
                const float ex = balle.x - v.x, ey = balle.y - v.y;
                if (std::abs(ex) < v.demi + .5f * m.rayon && std::abs(ey) < v.demi + .5f * m.rayon) {
                    balle.z = 0; balle.vz = 1150.f; balle.vx = std::clamp(.55f * balle.vx + ex * 3.6f, -300.f, 300.f); balle.vy = std::clamp(.55f * balle.vy + ey * 3.f, -190.f, 190.f); ++b.renvois;
                    erreurX = (1.f - adresse) * (de() - .5f) * 330.f; erreurY = (1.f - adresse) * (de() - .5f) * 330.f;
                } else { ++b.rates; ++r.blessures; balle.la = false; sert = .9f; }
            }
        } else if ((sert -= dt) <= 0.f) balle = {v.x, v.y, 40, 40, 20, 1150, true, false};
        avancer(r, m, v, &balle, 1, dt);
        for (const auto& d : r.dits) { b.coups += d.sorte == Dit::Touche || d.sorte == Dit::Casse; b.dangers += d.sorte == Dit::Lance; b.parades += r.duel && d.sorte==Dit::Dur; b.gagne |= d.sorte == Dit::Gagne; b.fini |= d.sorte == Dit::Fini;
            (void)0; }
        regard(r, balle, v);
        b.somme = b.somme * .999 + double(balle.x + balle.y + balle.z);
    }
    b.duree = r.temps; b.blessures = r.blessures; return b;
}
}
