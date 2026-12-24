#include "BaieSpatiale.hpp"
#include "ChampRaquetteAudit.hpp"
#include "DemoCronus.hpp"
#include "RealisationDemo.hpp"
#include "Scene.hpp"
#include "Son.hpp"
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <thread>
#include <vector>

namespace {
void exiger(bool ok, const char* raison) {
    if (!ok) throw std::runtime_error(raison);
}

uint64_t melanger(uint64_t h, uint64_t v) {
    h ^= v + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2);
    return h;
}
} // namespace

int main() {
    constexpr int largeur = 1280, hauteur = 720;

    // 1) Démo pilotée ~90 s (10 800 pas) : comparer simulation nue (sans caméra)
    //    et mode spectateur/capture (avec Realisateur + Scene).
    Partie jeuNu{ERicocheyBareme::Ferro};
    Partie jeuCam{ERicocheyBareme::Ferro};
    jeuNu.fenetre(largeur, hauteur);
    jeuCam.fenetre(largeur, hauteur);
    exiger(jeuNu.demarrerPresentation90(1, false), "Démarrage Démo 90 s nu");
    exiger(jeuCam.demarrerPresentation90(1, false), "Démarrage Démo 90 s caméra");

    fx::Effets effets;
    realisationdemo::Realisateur realisateur;
    realisationdemo::Realisateur confort;
    scene::Scene sceneHaute, sceneBasse;

    int boosts = 0, rebonds = 0, ondes = 0, prises = 0, briquesCassees = 0, portes = 0;
    int epaisseurPortes = 0, plansBaie = 0;
    std::array<int, 5> plans{};
    int tickPriseEnMainVol = -1;
    uint64_t trace = 0x51a7c92d8f3b1e41ULL;
    float focaleRef = 0.f;

    // Instantané de prise en main AU SOL / DÉPART (tick 0, vitesse nulle)
    // ET BILLE TENUE SUR RAQUETTE (bBallStuck == true après capture Glue réelle).
    {
        Partie sol{ERicocheyBareme::Ferro};
        sol.fenetre(largeur, hauteur);
        exiger(sol.demarrerPresentation90(1, false), "Démarrage prise en main sol");
        exiger(sol.etat().Speed == 0.f && sol.etat().Tick == 0, "Départ au repos (vitesse nulle)");
        const auto avant = democronus::Instantane::lire(sol.etat());
        sol.prendreEnMainPresentation();
        const auto apres = democronus::Instantane::lire(sol.etat());
        exiger(avant == apres, "Saut d'état à la prise en main au départ");
        const auto [cx, cy] = Partie::curseurDepuisRaquette(sol.etat().Paddle, 1.0, 1.0);
        FRicocheyInputFrame in{};
        Partie::souris(in, cx, cy, 1.0, 1.0);
        exiger(std::abs(in.PaddleX - avant.paddle.X) < 1e-6f &&
               std::abs(in.PaddleY - avant.paddle.Y) < 1e-6f,
               "Saut de raquette à la prise en main au départ");
        in.bAdvance = true;
        sol.pas(in);
        exiger(sol.etat().Tick == 1 && sol.etat().Speed > 0.f, "Avance joueur après prise en main au départ");
        std::printf("PRISE_EN_MAIN_DEPART OK tick=0 speed=0->%.1f paddle=(%.4f,%.4f)\n",
                    sol.etat().Speed, avant.paddle.X, avant.paddle.Y);
    }
    // Prise en main BILLE TENUE AU SOL (bBallStuck == true après vraie capture Glue).
    {
        FRicocheySimulation sim;
        sim.Reset("PRIS_SOL_GLUE", ERicocheyRunMode::Infinite, ERicocheyBareme::Ferro);
        sim.SetWorldHalfExtents({462.0, 260.0});
        sim.SetQaState(200.0, 80.0, 0.0, 120.0);
        sim.SetStagePayload({{ERicocheyPowerUpKind::Glue, 0.f, 0.f, 200.f, false}}, {});
        sim.StepFixed(FRicocheyInputFrame{});
        exiger(sim.GetState().GlueArmTime > 4.5f, "Fenêtre Glue armée");
        sim.SetQaPaddleCollisionState(FVector2D(0.18, -0.12), FVector2D(0.18, -0.12), 0.5f, -1120.0f);
        sim.StepFixed(FRicocheyInputFrame{});
        exiger(sim.GetState().bBallStuck, "Capture réelle Glue pour test prise en main au sol");
        const auto avant = democronus::Instantane::lire(sim.GetState());
        const auto [cx, cy] = democronus::curseurDepuisRaquette(avant.paddle, 1280.0, 720.0);
        FRicocheyInputFrame joueur{};
        Partie::souris(joueur, cx, cy, 1280.0, 720.0);
        exiger(std::abs(joueur.PaddleX - avant.paddle.X) < 1e-6f &&
               std::abs(joueur.PaddleY - avant.paddle.Y) < 1e-6f,
               "Saut de raquette sur bille tenue au sol");
        joueur.bLaunch = true;
        sim.StepFixed(joueur);
        exiger(!sim.GetState().bBallStuck && sim.GetState().BallDepthVelocity > 0.0,
               "Relance joueur sur bille tenue au sol");
        std::printf("PRISE_EN_MAIN_SOL_GLUE OK tick=%lld stuck=1->0 paddle=(%.4f,%.4f)\n",
                    (long long)avant.tick, avant.paddle.X, avant.paddle.Y);
    }

    for (int tick = 1; tick <= democronus::pasTotal; ++tick) {
        exiger(!jeuCam.obstructionDemo(), "Obstruction détectée en Démo 90 s");
        const auto inNu = jeuNu.pilotePresentation90();
        const auto inCam = jeuCam.pilotePresentation90();
        exiger(inCam.bPaddleAbsolute && !inCam.bGodMode && inCam.TravelLimit < 0.0 &&
               std::abs(inCam.PaddleX) <= 1.0f && std::abs(inCam.PaddleY) <= 1.0f,
               "Commande Démo 90 s illégale");
        exiger(inNu.PaddleX == inCam.PaddleX && inNu.PaddleY == inCam.PaddleY &&
               inNu.bAdvance == inCam.bAdvance && inNu.bBoost == inCam.bBoost &&
               inNu.bLaunch == inCam.bLaunch,
               "Divergence d'entrée entre jeu nu et caméra");

        jeuNu.pas(inNu);
        jeuCam.pas(inCam);

        // Égalité bit-à-bit de l'état, du score et des événements avec et sans caméra.
        const auto snapNu = democronus::Instantane::lire(jeuNu.etat());
        const auto snapCam = democronus::Instantane::lire(jeuCam.etat());
        exiger(snapNu == snapCam, "Divergence d'état entre simulation nue et caméra");
        exiger(jeuNu.evenements().Num() == jeuCam.evenements().Num(),
               "Divergence du nombre d'événements avec/sans caméra");
        for (int i = 0; i < jeuNu.evenements().Num(); ++i) {
            exiger(jeuNu.evenements()[i].Type == jeuCam.evenements()[i].Type &&
                   jeuNu.evenements()[i].Aux == jeuCam.evenements()[i].Aux,
                   "Divergence d'événement avec/sans caméra");
        }

        const auto& e = jeuCam.etat();
        exiger(e.Tick == tick && !jeuCam.perdu() && !jeuCam.victoire(), "Vol 90 s interrompu");

        const auto neon = scene::Scene::paletteNeon(jeuCam.stage().Theme, false);
        effets.pas(jeuCam, {neon.x, neon.y, neon.z, neon.w}, false, false);
        realisateur.pas(jeuCam, true, false, largeur, hauteur, effets.doseCapsule(false) > 0.001f);
        confort.pas(jeuCam, true, true, largeur, hauteur, effets.doseCapsule(true) > 0.001f);
        exiger(!confort.plan, "Le mode Confort doit rester strictement au cockpit");

        const int genre = int(realisateur.plan.genre);
        ++plans[size_t(genre)];
        if (realisateur.plan.genre == realisationdemo::Genre::Baie) ++plansBaie;
        if (tickPriseEnMainVol < 0 && !e.bBallStuck && realisateur.plan && tick > 900)
            tickPriseEnMainVol = tick;

        if (inCam.bBoost && jeuCam.boost() > 0.02f && !e.bBallStuck) ++boosts;
        if (effets.onde(false).w > 0.001f) ++ondes;
        for (const auto& ev : jeuCam.evenements()) {
            using E = ERicocheySimEvent;
            if (ev.Type == E::WallBounce || ev.Type == E::PaddleCatch || ev.Type == E::FarBounce) ++rebonds;
            if (ev.Type == E::GatePass) ++portes;
            if (ev.Type == E::PowerUp) {
                ++prises;
                std::printf("LOOT_90S t=%d S%d kind=%d score=%d vies=%d\n",
                            tick, e.Stage + 1, ev.Aux, e.Score, e.Lives);
            }
        }
        if (cloisonbriques::presente(jeuCam.stage())) {
            const int debut = jeuCam.stage().Obstacles.Num() - int(cloisonbriques::cases);
            int n = 0;
            for (int j = debut; j < jeuCam.stage().Obstacles.Num(); ++j) n += jeuCam.casse(j) ? 1 : 0;
            briquesCassees = std::max(briquesCassees, n);
        }

        // Vérifier l'absence de décalage aux portes au cockpit.
        if (tick == 1 || (tick % 10 == 0) || !realisateur.plan) {
            sceneHaute.construire(jeuCam, largeur, hauteur, false, false, &effets,
                                  true, true, true, true, true, true, true, nullptr, false, false);
            const auto& v = sceneHaute.vue;
            if (tick == 1) focaleRef = v.projection.z;
            exiger(v.oeil.x == 0.f && v.oeil.y == 0.f &&
                   std::abs(v.oeil.z - (float(e.Travel) - focaleRef)) < 0.002f,
                   "Décalage caméra au cockpit");
            if (!realisateur.plan) {
                for (const auto& g : jeuCam.stage().Gates) {
                    if (v.oeil.z < g.Z || v.oeil.z > g.Z + std::clamp(g.Thickness, 40.f, 700.f)) continue;
                    ++epaisseurPortes;
                    exiger(champraquette::admet(g, FVector2D::ZeroVector, jeuCam.monde(), jeuCam.temps(), 21.f),
                           "Œil décalé dans un montant de porte");
                }
            }
        }

        // Empreinte déterministe de la simulation (pour parité Mac / Windows).
        trace = melanger(trace, uint64_t(e.Stage) ^ (uint64_t(e.Score) << 16) ^ (uint64_t(e.Lives) << 40));
        trace = melanger(trace, uint64_t(std::llround(e.Travel * 100.0)));
        trace = melanger(trace, uint64_t(std::llround(e.Ball.X * 10000.0)) ^
                                (uint64_t(std::llround(e.Ball.Y * 10000.0)) << 32));
    }

    exiger(boosts >= 20, "Boost absent en Démo 90 s");
    exiger(rebonds >= 10, "Rebonds insuffisants en Démo 90 s");
    exiger(ondes >= 15, "Onde concentrique absente en Démo 90 s");
    exiger(briquesCassees >= 1, "Mur destructible non brisé en Démo 90 s");
    exiger(prises >= 1, "Loot réellement collecté absent en Démo 90 s");
    exiger(portes >= 8, "Passages de portes/obstacles insuffisants en Démo 90 s");
    exiger(plans[1] + plans[2] + plans[3] + plans[4] > 0, "Aucun plan caméra extérieur déclenché");

    // 2) Prise en main EN VOL (bille libre, pendant un plan extérieur actif).
    exiger(tickPriseEnMainVol > 0, "Aucun instant de prise en main en vol trouvé");
    {
        Partie vol{ERicocheyBareme::Ferro};
        vol.fenetre(largeur, hauteur);
        exiger(vol.demarrerPresentation90(1, false), "Démarrage prise en main vol");
        fx::Effets fxVol;
        realisationdemo::Realisateur realVol;
        for (int t = 1; t <= tickPriseEnMainVol; ++t) {
            const auto in = vol.pilotePresentation90();
            vol.pas(in);
            const auto neon = scene::Scene::paletteNeon(vol.stage().Theme, false);
            fxVol.pas(vol, {neon.x, neon.y, neon.z, neon.w}, false, false);
            realVol.pas(vol, true, false, largeur, hauteur, fxVol.doseCapsule(false) > 0.001f);
        }
        exiger(!vol.etat().bBallStuck && bool(realVol.plan), "Condition en vol + caméra extérieure requise");
        const auto avant = democronus::Instantane::lire(vol.etat());
        vol.prendreEnMainPresentation();
        realVol.cockpit(vol.etat().Tick);
        const auto apres = democronus::Instantane::lire(vol.etat());
        exiger(avant == apres, "Saut d'état à la prise en main en vol");
        exiger(!realVol.plan, "Retour cockpit immédiat à la prise en main");
        const auto [cx, cy] = Partie::curseurDepuisRaquette(vol.etat().Paddle, double(largeur), double(hauteur));
        FRicocheyInputFrame in{};
        Partie::souris(in, cx, cy, double(largeur), double(hauteur));
        exiger(std::abs(in.PaddleX - avant.paddle.X) < 1e-6f &&
               std::abs(in.PaddleY - avant.paddle.Y) < 1e-6f,
               "Saut de raquette à la prise en main en vol");
        // Jouer ensuite 180 pas avec de vraies commandes joueur.
        in.bAdvance = true;
        for (int k = 0; k < 180; ++k) {
            in.PaddleX = std::clamp(in.PaddleX + (k < 60 ? 0.003f : -0.002f), -0.9f, 0.9f);
            vol.pas(in);
        }
        exiger(vol.etat().Tick == avant.tick + 180 && vol.etat().Travel > avant.travel,
               "La simulation continue normalement après prise en main en vol");
        std::printf("PRISE_EN_MAIN_VOL OK tick=%d plan_avant=exterieur->cockpit travel=%.1f->%.1f\n",
                    tickPriseEnMainVol, avant.travel, vol.etat().Travel);
    }

    // 3) Boule indépendante de la courbure (simulation strictement invariante).
    {
        Partie droit{ERicocheyBareme::Ferro}, courbe{ERicocheyBareme::Ferro};
        droit.fenetre(largeur, hauteur);
        courbe.fenetre(largeur, hauteur);
        exiger(droit.demarrerVoyage(0), "Voyage droit");
        exiger(courbe.demarrerVoyage(0), "Voyage courbe");
        for (int t = 0; t < 360; ++t) {
            auto in = droit.pilote();
            in.bBoost = false;
            if (droit.etat().bBallStuck) { in.bLaunch = true; in.bAdvance = false; }
            droit.pas(in);
            courbe.pas(in);
            exiger(democronus::Instantane::lire(droit.etat()) == democronus::Instantane::lire(courbe.etat()),
                   "La boule ne doit pas dépendre de la courbure");
        }
        std::printf("BOULE_INDEPENDANTE_COURBURE OK 360 pas identiques\n");
    }

    // 4) BaieSpatiale, LOD à hystérésis sans pop, qualité basse et ombre de contact.
    {
        baiespatiale::EtatLod lod;
        exiger(lod.evaluer(2500.f, false) == 0, "LOD proche");
        exiger(lod.evaluer(3200.f, false) == 1, "LOD moyen au seuil haut");
        // Oscillation autour de 2950 cm : ne doit pas revenir à 0 avant le seuil bas (2750).
        exiger(lod.evaluer(2950.f, false) == 1, "Hystérésis LOD : pas de pop");
        exiger(lod.evaluer(2700.f, false) == 0, "Retour LOD proche sous le seuil bas");

        Partie p{ERicocheyBareme::Ferro};
        p.fenetre(largeur, hauteur);
        exiger(p.demarrerPresentation90(1, false), "Scène baie spatiale");
        sceneHaute.construire(p, largeur, hauteur, false, false, nullptr, true, true, true, true, true, true, true, nullptr, false, false);
        sceneBasse.construire(p, largeur, hauteur, false, false, nullptr, true, true, true, true, true, true, true, nullptr, false, true);
        int nbCielHaute = 0, nbCielBasse = 0;
        for (const auto& o : sceneHaute.objets) if (int(o.pose.centre.w) == scene::CielSpatial) ++nbCielHaute;
        for (const auto& o : sceneBasse.objets) if (int(o.pose.centre.w) == scene::CielSpatial) ++nbCielBasse;
        exiger(nbCielHaute >= 6 && nbCielBasse >= 6, "BaieSpatiale doit émettre CielSpatial");
        exiger(sceneBasse.objets.size() < sceneHaute.objets.size(), "Qualité basse doit alléger la géométrie distante");
        exiger(sceneHaute.reflet.atmosphere.w > 0.5f && sceneHaute.reflet.atmosphere.w < 1.5f, "Marqueur qualité haute");
        exiger(sceneBasse.reflet.atmosphere.w > 1.5f, "Marqueur qualité basse");

        // Vérifier le contact au sol fort près du plancher et son relâchement en altitude.
        float ombreProche = 0.f, ombreHaute = 1.f;
        bool vuProche = false, vuHaut = false;
        Partie pOmbre{ERicocheyBareme::Ferro};
        pOmbre.fenetre(largeur, hauteur);
        exiger(pOmbre.demarrerPresentation90(1, false), "Scène ombre de contact");
        for (int t = 0; t < 1600; ++t) {
            const auto in = pOmbre.pilotePresentation90();
            pOmbre.pas(in);
            sceneHaute.construire(pOmbre, largeur, hauteur, false, false);
            const double by = pOmbre.etat().Ball.Y; // -1 = bas (plancher), +1 = haut (plafond)
            const float zBille = float(pOmbre.etat().Travel + pOmbre.etat().BallDepth);
            float wBille = 0.f;
            const int n = int(sceneHaute.contactsSol.compteur.x);
            for (int i = 0; i < n; ++i) {
                if (std::abs(sceneHaute.contactsSol.empreintes[i].y - zBille) < 12.f)
                    wBille = std::max(wBille, sceneHaute.contactsSol.parametres[i].x);
            }
            if (by < -0.55) { vuProche = true; ombreProche = std::max(ombreProche, wBille); }
            if (by > 0.55) { vuHaut = true; ombreHaute = std::min(ombreHaute, wBille); }
        }
        exiger(vuProche && vuHaut && ombreProche > 0.16f && ombreHaute < 0.01f,
               "Ombre de contact doit s'affirmer au sol et se relâcher en vol libre");
        std::printf("BAIE_LOD_QUALITE_OMBRE OK objets=%zu->%zu ciel=%d ombreProche=%.3f ombreHaute=%.4f\n",
                    sceneHaute.objets.size(), sceneBasse.objets.size(), nbCielHaute, ombreProche, ombreHaute);
    }

    // 5) Son spatialisé + transition iMUSE continue sans coupure à la prise en main.
    {
        son::detail::demarrer();
        son::volumes(1.f, 1.f);
        son::detail::couchesVoyageQA(true);
        son::lancer();
        for (int tries = 0; tries < 200 && !son::detail::musiquePreteQA(4096); ++tries)
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        Partie audioJeu{ERicocheyBareme::Ferro};
        audioJeu.fenetre(largeur, hauteur);
        exiger(audioJeu.demarrerPresentation90(1, false), "Démarrage audio Démo 90 s");
        std::vector<float> pcm(2 * 2048);
        float pic = 0.f;
        double diffLR = 0.0;
        double energieAvant = 0.0, energieApres = 0.0;
        bool prisEnMain = false;
        for (int t = 1; t <= 1200; ++t) {
            FRicocheyInputFrame in{};
            if (prisEnMain) {
                in.bPaddleAbsolute = true;
                in.bAdvance = true;
            } else {
                in = audioJeu.pilotePresentation90();
            }
            audioJeu.pas(in);
            son::pas(audioJeu, in.bBoost, true);
            if (t == 600) {
                audioJeu.prendreEnMainPresentation();
                prisEnMain = true;
                // Aucune relance son::lancer() : la musique reste continue.
            }
            if (t % 20 == 0) {
                son::detail::melanger(pcm.data(), 2048);
                double e = 0.0;
                for (int i = 0; i < 2048; ++i) {
                    const float l = pcm[2 * i], r = pcm[2 * i + 1];
                    pic = std::max(pic, std::max(std::abs(l), std::abs(r)));
                    e += double(l) * l + double(r) * r;
                    diffLR += std::abs(double(l) - double(r));
                }
                if (t == 600) energieAvant = e;
                if (t == 620) energieApres = e;
            }
        }
        const unsigned spatiaux = son::detail::passagesSpatiauxQA();
        son::detail::arreter();
        exiger(spatiaux >= 1, "Aucun passage sonore spatialisé déclenché");
        exiger(diffLR > 0.1, "Séparation stéréo absente");
        exiger(energieAvant > 1e-4 && energieApres > 1e-4, "Coupure musicale à la prise en main");
        exiger(pic <= 1.0f, "Écrêtage PCM détecté");
        std::printf("SON_SPATIAL_IMUSE OK passages=%u diffLR=%.2f E_avant=%.4f E_apres=%.4f pic=%.4f\n",
                    spatiaux, diffLR, energieAvant, energieApres, pic);
    }

    // 6) Non-régression stricte d'Infini : demarrerInfini(grainePresentation) reste inchangé.
    {
        Partie inf{ERicocheyBareme::Ferro};
        inf.fenetre(1100, 690);
        exiger(inf.demarrerInfiniQA(Partie::grainePresentation, 0, 1), "Infini témoin");
        exiger(!inf.stage().Theme.BaieSpatiale, "Infini standard ne doit pas être modifié");
        std::printf("NON_REGRESSION_INFINI OK\n");
    }

    std::printf("DEMO90 pas=%d boosts=%d rebonds=%d ondes=%d briques=%d prises=%d portes=%d epaisseur=%d plans=%d,%d,%d,%d,%d baie=%d trace=%016llx\n",
                democronus::pasTotal, boosts, rebonds, ondes, briquesCassees, prises, portes, epaisseurPortes,
                plans[0], plans[1], plans[2], plans[3], plans[4], plansBaie, (unsigned long long)trace);
    return 0;
}
