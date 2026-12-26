// Le bouffon aux trois masques (Neon) : un bonneteau. Le vrai montre son œil, puis les trois se croisent ; il faut le frapper, lui.
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::masques {
enum { Masque = 1, Grelot, Bonnet }; // Masque : a ouvert, b lequel (0 rit, 1 pleure, 2 tire la langue), c éclat de rire
inline constexpr float kEcart = 226.f, kEchange = .55f, kMontre = 1.25f;
// p0 : quel masque est le vrai ; p1 : phase (0 il se montre, 1 échanges, 2 à toi) ; p2 : temps de phase ; p3, p4 : les places échangées ; p5 : échanges à faire
inline void manche(Rencontre& r) { r.p[1] = 0; r.p[2] = 0; r.p[5] = float(std::min(4, 2 + r.rang / 2)) - (r.hasard() < .4f ? 1.f : 0.f); }
inline void echange(Rencontre& r) { const int a = int(r.hasard() * 2.99f); r.p[3] = float(a); r.p[4] = float((a + (r.hasard() < .5f ? 1 : 2)) % 3); r.p[2] = 0; }
inline void vrai(Rencontre& r, int lequel) { // les vies suivent le vrai
    int v = 7 + std::min(r.rang / 3, 3), t = v; for (auto& c : r.cibles) if (c.vive() && c.genre == Masque && c.compte) { v = c.vies; t = c.toutes; }
    for (auto& c : r.cibles) if (c.vive() && c.genre == Masque) { const bool lui = c.reste == lequel; c.compte = lui; c.dure = !lui; c.vies = lui ? v : 99; c.toutes = lui ? t : 99; }
    r.p[0] = float(lequel);
}
inline void monter(Rencontre& r, const Monde&) {
    if (auto* b = r.creer(Bonnet, 0, -70, 800, 330, 150, 60)) { b->decor = true; b->marge = 34; b->finit = 1.9f; }
    for (int i = 0; i < 3; ++i) { auto* c = r.creer(Masque, kEcart * float(i - 1), 16, 640, 92, 116, 50, 99); c->ronde = true; c->reste = i; c->compteur = float(i); c->b = float(i); c->marge = 42; c->finit = 1.9f; c->points = 60; }
    vrai(r, int(r.hasard() * 2.99f)); manche(r);
}
inline void pas(Rencontre& r, const Monde&, const Boule&, const Vitre&, float dt) {
    const float t = r.depuis; r.p[2] += dt;
    if (r.p[1] == 0.f && r.p[2] > kMontre) { r.p[1] = 1; echange(r); }
    else if (r.p[1] == 1.f && r.p[2] >= kEchange) {
        for (auto& c : r.cibles) if (c.vive() && c.genre == Masque) { const float k = c.compteur; if (k == r.p[3]) c.compteur = r.p[4]; else if (k == r.p[4]) c.compteur = r.p[3]; }
        if (--r.p[5] > 0.f) echange(r); else { r.p[1] = 2; r.p[2] = 0; }
    } else if (r.p[1] == 2.f && r.p[2] > 6.f) manche(r);
    for (auto& c : r.cibles) {
        if (!c.vive() || c.genre != Masque) continue;
        float x = kEcart * (c.compteur - 1.f), z = 640.f, y = 16.f;
        if (r.p[1] == 1.f && (c.compteur == r.p[3] || c.compteur == r.p[4])) {
            const float k = detail::lisse(r.p[2] / kEchange) * 3.14159265f, autre = kEcart * ((c.compteur == r.p[3] ? r.p[4] : r.p[3]) - 1.f), s = c.compteur == r.p[3] ? -1.f : 1.f;
            x = .5f * (x + autre) + .5f * (x - autre) * std::cos(k); z += s * 105.f * std::sin(k); y += s * 34.f * std::sin(k);
        }
        c.x = x; c.z = z; c.y = y + 9.f * std::sin(1.7f * t + 2.1f * c.b); c.tour = 4.f * std::sin(1.1f * t + 1.7f * c.b) + 12.f * c.c * std::sin(16.f * t);
        const bool montre = c.compte && r.p[1] == 0.f && r.p[2] > .2f; c.a += ((montre ? 1.f : 0.f) - c.a) * std::min(1.f, 9.f * dt); c.c = std::max(0.f, c.c - 1.1f * dt);
    }
}
inline void coup(Rencontre& r, const Monde& m, Cible& c, Boule&, bool morte) {
    if (c.genre != Masque || morte) return;
    if (c.compte) { vrai(r, int(r.hasard() * 2.99f)); manche(r); return; }
    if (r.p[1] < 2.f) return; // pendant qu'ils se croisent, un faux ne compte pas
    c.c = 1; int n = 0; for (const auto& g : r.cibles) n += g.vive() && g.genre == Grelot;
    if (n < 2) r.lancer(Grelot, c.x, c.y + 40.f, c.z - 70.f, r.entre(-m.X + 110.f, m.X - 110.f), r.entre(-m.Y + 95.f, m.Y - 95.f), 1.7f, 36.f);
    manche(r);
}
inline const Fiche fiche{{"LE BOUFFON", "THE JESTER", "EL BUFÓN"}, false, 60.f, 3, 0, monter, pas, coup};
}
