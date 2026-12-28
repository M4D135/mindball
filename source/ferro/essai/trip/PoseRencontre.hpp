// Mise en scène de --poses, commune aux deux hôtes. L'option a déjà été
// décodée et ses indices vérifiés dans semis/src/poses.rs.
#pragma once
#include "../../Partie.hpp"
#include "ImageTrip.hpp"
#include "tests/MainSimulee.hpp"

namespace imagetrip {
// Les deux hôtes préparent des images avant la première pose. Ni cette
// préparation ni la partie suivante ne doivent hériter d'une vue imposée,
// même si une photo intermédiaire a échoué.
class SeancePoses {
    const trip::Etat avant = trip::courant();
    bool& confort;
    const bool preference, rendu = jeutrip::enConfort();
    static void liberer() {
        vuePose().reset();
        battementImpose().reset();
    }
public:
    explicit SeancePoses(bool& c) : confort(c), preference(c) { liberer(); }
    SeancePoses(const SeancePoses&) = delete;
    SeancePoses& operator=(const SeancePoses&) = delete;
    ~SeancePoses() {
        liberer();
        confort = preference;
        jeutrip::enConfort() = rendu;
        trip::courant() = avant;
    }
};

inline bool placerRencontre(Partie& partie, const Pose& pose, int numero) {
    const auto& q = pose.parametres;
    auto& a = partie.aventureEssai();
    namespace bt = rencontre::butin;
    if (pose.etat.phase == trip::Phase::Fin) partie.preparerFinTrip();
    if (q.option == PoseSimple) return true;
    if (q.option == PoseCoeur) {
        a.coeur = {-70.f, 30.f, .16f, q.indice};
        return true;
    }
    if (q.option == PoseSecret) {
        a.dire(jeutrip::Aventure::Secret, q.indice);
        a.message.age = .6f;
        return true;
    }
    a.bonus.gagnes = 137;
    a.bonus.eclats = 37;
    if (q.option == PoseNuit) {
        auto& n = a.laNuit;
        n.heures = int(q.instant);
        n.avance = q.instant - float(n.heures);
        n.souffles = q.autre;
        n.aube = n.heures >= nuit::kHeures;
        if (pose.etat.phase == trip::Phase::Fin) {
            a.recordAvant = n.heures > 4 ? 120 : 300;
            a.neufs = 3;
        }
        return true;
    }
    partie.viderCouloirTrip();
    rencontre::commencer(a.butin, rencontre::kButin, bt::fiche, 0, 7, rencontre::Monde{});
    a.butin.phase = rencontre::Rencontre::Joue;
    if (q.option == PoseRencontre) {
        if (!rencontre::fiche(q.indice) || q.indice >= rencontre::kButin) return false;
        bool pris = false;
        rencontre::jouer(q.indice, q.autre, 1.f, 3,
            [&](const rencontre::Rencontre& r, const rencontre::Boule& b, const rencontre::Vitre& v) {
                if (pris || r.temps < q.instant) return;
                a.boss = r;
                partie.poserEchange(b,v);
                pris = true;
            });
        return pris;
    }
    const auto poser = [&](int g, float x, float y, float z, float t) {
        if (auto* c = a.butin.creer(g, x, y, z, t, t, t)) {
            c->ronde = c->cadeau = true;
            c->age = z * .004f;
        }
    };
    if (q.option == PoseCharmes) {
        a.offre = {q.indice, q.autre};
        a.choix = 3.f;
        poser(bt::kCharme + q.indice, -jeutrip::kCoteCharme, 0, jeutrip::kAttenteCharme, 58);
        poser(bt::kCharme + q.autre,   jeutrip::kCoteCharme, 0, jeutrip::kAttenteCharme, 58);
        return true;
    }
    if (q.option != PoseTrouvaille && q.option != PoseButin) return false;
    const int k = numero * 3, l = q.option == PoseTrouvaille ? q.indice : k % bonus::kLoots;
    // Seul +b montre les objets à ramasser. +lN compare la bille dans le
    // même cadre, indépendamment du rang de cette photo dans la série.
    if (q.option == PoseButin) {
        poser(1+k%bonus::kLoots, -250,-60,420,42);
        poser(1+(k+1)%bonus::kLoots, 40,70,620,42);
        poser(1+(k+2)%bonus::kLoots, 260,-20,300,42);
        for (int i=0; i<9; ++i)
            poser(bt::kEclat,-300+75.f*i,150.f-40.f*std::sin(.4f*i),260+70.f*i,17);
        a.bonus.loots[size_t((k+2)%bonus::kLoots)] = 3.f;
    } else {
        a.bonus.loots.fill(0.f);
    }
    a.bonus.loots[size_t(l)] = 6.f;
    a.alliage.prendre(a.bonus,l);
    // Mêmes matériaux sur les deux cartes quel que soit le rang de la pose.
    a.alliage.indice=q.option==PoseTrouvaille&&q.autre>=0?q.autre:(7*l+3)&15;
    partie.poserReglages();
    a.dire(jeutrip::Aventure::Trouve,l);
    a.message.age = .6f;
    return true;
}
} // namespace imagetrip
