// Les gardiens et ce qui flotte vers la vitre, dans la vraie image : appelé par Mac.mm dans la passe du monde, après les objets des trips.
#pragma once
#include "../../Scene.hpp"
#include "JeuTrip.hpp"
#include "PerceptionCommune.hpp"
#include "RencontresImage.hpp"
#include "tests/MainSimulee.hpp"
#include <cstring>

namespace jeutrip {
// La lumière de chaque lieu sur ce qu'on y rencontre : teinte et force de la clé, teinte et force du ciel.
struct Lumiere { float cle[4], ciel[4]; };
inline Lumiere lumiereDe(const trip::Etat& e) {
    using G = trip::Genre;
    if (e.genre == G::Dub) return e.variante == 2 ? Lumiere{{1.f, .72f, .42f, .85f}, {.30f, .34f, .62f, .55f}} : Lumiere{{1.f, .80f, .52f, 1.f}, {.46f, .52f, .58f, .66f}};
    if (e.genre == G::Enfer) return e.variante == 1 ? Lumiere{{1.f, .62f, .34f, 1.05f}, {.30f, .16f, .20f, .60f}} : Lumiere{{1.f, .78f, .58f, 1.05f}, {.34f, .20f, .20f, .60f}};
    if (e.variante == 1) return {{.72f, .95f, 1.f, .62f}, {.16f, .50f, .66f, .46f}};
    if (e.variante == 2) return {{.86f, 1.f, .74f, .72f}, {.22f, .44f, .46f, .50f}};
    if (e.variante == 3) return {{1.f, .82f, .56f, .48f}, {.50f, .26f, .62f, .32f}};
    return {{1.f, .94f, .88f, .60f}, {.56f, .50f, .84f, .40f}};
}
// Où sont le gardien et les trouvailles, pour les passes qui peignent les murs d'après la profondeur (Enfer.metal).
template <class Tampon> void signaler(Tampon& u, const Partie& jeu) {
    u.rencontre[2] = float(nuit::nombreCarnet(livre())) / float(nuit::kCarnet);
    imagetrip::trouvailles() = {}; if (!jeu.enTrip()) return;
    const auto& a = jeu.jeuTrip().aventure; { const auto k = [&](bonus::Loot l) { return std::min(1.f, a.bonus.loots[size_t(l)] / .6f); }; imagetrip::trouvailles() = {k(bonus::Disco), k(bonus::ArcEnCiel), k(bonus::Fumee)}; } const float plan = float(jeu.etat().Travel) + FRicocheyOriginalArtSpec::PaddleDepth; int n = 0;
    for (const auto* r : {&a.boss, &a.butin}) {
        const float v = rencontre::venue(*r); if (!r->active() || v <= .001f) continue;
        for (const auto& c : r->cibles) if (c.genre && !c.cachee && c.genre != rencontre::kCadeau && n < 16) {
            const float k = c.tour * .01745329f, co = std::abs(std::cos(k)), si = std::abs(std::sin(k)), X = c.lx + c.marge + 4.f, Y = c.ly + c.marge + 4.f;
            const float boite[2][4] = {{c.x, c.y, plan + c.z + (c.danger || c.renvoyee ? 0.f : (1.f - v) * 2600.f), 0}, {co * X + si * Y, si * X + co * Y, c.lz + c.marge + 6.f, 0}};
            std::memcpy(u.objets[n++], boite, sizeof boite);
        }
    }
    u.rencontre[0] = float(n); u.rencontre[1] = !a.boss.active() ? 0.f : a.boss.fiche->salle && !a.boss.duel ? 2.f : 1.f;
}
// Une salle bien montée couvre tout le couloir : son lieu n'est plus dessiné, ni son air.
inline bool dansSalle(const Partie& jeu) {
    if (!jeu.enTrip()) return false;
    const auto& r = jeu.jeuTrip().aventure.boss;
#if defined(__APPLE__) && defined(__OBJC__)
    if (!rencontre::dessins().pret(r.quoi)) return false;
#endif
    using R=rencontre::Rencontre;
    return r.active() && r.fiche->salle && !r.duel
        && (r.phase==R::Joue || (r.phase==R::Gagne&&r.depuis<1.1f) || (r.phase==R::Perdu&&r.depuis<.02f));
}
template <class Scene> void viderCouloir(Scene& sc, const Partie& jeu) {
    if (!dansSalle(jeu)) return;
    std::erase_if(sc.objets, [](const auto& o) { using namespace scene; const int m = int(o.pose.centre.w);
        return m == Paroi || m == Sol || m == Porte || m == Obstacle || m == Fer || m == Ligne || m == FondTrip || m == RideauTrip || m == ObjetTrip; });
}
// Repère de la caméra, lumière et position de la vitre identiques sur les deux cartes.
template <class Scene, class Dessiner>
void projeterRencontres(const Partie& jeu, const Scene& sc, bool confort, float hauteurPixels, Dessiner dessiner) {
    if (!jeu.enTrip()) return;
    const auto& a = jeu.jeuTrip().aventure; const auto& e = trip::courant();
    bool rien = !a.boss.active(); for (const auto& c : a.butin.cibles) rien = rien && !c.genre;
    if (rien) return;
    const auto& v = sc.vue; const float f = v.projection.z / v.monde.y, aspect = v.projection.x / v.projection.y, plan = float(jeu.etat().Travel) + FRicocheyOriginalArtSpec::PaddleDepth;
    const auto m = jeu.monde(); const auto l = a.boss.active() && a.boss.fiche->salle && !a.boss.duel ? Lumiere{{1.f, .94f, .84f, .92f}, {.46f, .52f, .70f, .56f}} : lumiereDe(e); const auto& b = jeu.etat(); const float demi = jeu.demiRaquette(), r = FRicocheyOriginalArtSpec::BallGameplayRadius;
    // La fenêtre donne le rapport des côtés. Pour la marche du rayon et
    // les normales, un pixel dépend de la cible HDR (Retina, image souple).
    const float grain = 2.f / (std::max(1.f, hauteurPixels) * f);
    rencontre::SceneVue s{{f / aspect, f, grain, float(jeu.jeuTrip().temps)}, {v.oeil.x, v.oeil.y, v.oeil.z, 0},
        {float(b.Ball.X * std::max(40., m.X - r)), float(-b.Ball.Y * std::max(40., m.Y - r)), float(b.Travel) + b.BallDepth, b.bServiceDiffere || jeu.jeuTrip().abri ? 0.f : r},
        {float(b.Paddle.X * std::max(40., m.X - demi)), float(-b.Paddle.Y * std::max(40., m.Y - demi)), plan, demi}, {}, {l.cle[0], l.cle[1], l.cle[2], l.cle[3]}, {l.ciel[0], l.ciel[1], l.ciel[2], l.ciel[3]}, {confort ? 1.f : 0.f, v.monde.x, v.monde.y, e.genre == trip::Genre::Prisme ? (e.variante == 3 ? .86f : .66f) : e.genre == trip::Genre::Dub ? .30f : 0.f}};
    if (a.boss.active()) dessiner(a.boss, s, plan);
    // Le quatrième canal de l’œil est réservé au style du butin.
    s.oeil[3]=e.genre==trip::Genre::Enfer?1.f:0.f;
    dessiner(a.butin, s, plan);
}

#if defined(__APPLE__) && defined(__OBJC__)
template <class Scene> void dessinerRencontres(id<MTLRenderCommandEncoder> enc, id<MTLDepthStencilState> ecrit, const Partie& jeu, const Scene& sc, bool confort, float hauteurPixels) {
    if (!jeu.enTrip()) return;
    const auto& a = jeu.jeuTrip().aventure; auto& d = rencontre::dessins();
    d.preparer(rencontre::kButin); d.preparer(a.programme.quoi); d.preparer(a.programme.salle);
    projeterRencontres(jeu, sc, confort, hauteurPixels, [&](const rencontre::Rencontre& r, rencontre::SceneVue s, float plan) {
        [enc setDepthStencilState:ecrit]; [enc setCullMode:MTLCullModeNone];
        d.dessiner(enc, r, s, 0, 0, plan);
    });
}
#endif
}
