#pragma once
#include "CloisonBriques.hpp"
#include "RicocheyAutoPilotBrain.h"
#include "RicocheyLevelData.h"
#include "RicocheySimulation.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

namespace democronus {
// Démo pilotée ~90 s (10 800 pas à 120 Hz), partagée à l'identique Mac / Windows.
// Conçue sans altérer Voyage ni Infini : réutilise la vraie simulation, le vrai
// générateur Infini, la vraie CloisonBriques (Alternateur) et des commandes
// FRicocheyInputFrame légales (aucune triche, aucune invulnérabilité).
inline constexpr unsigned secondes = 90;
inline constexpr int pasTotal = int(secondes) * 120;
inline constexpr uint64_t graine = 0x47731ULL;
inline constexpr float spanCloison = 4350.f;

// Inverse exact de Partie::souris(entree, x, y, largeur, hauteur) pour une
// prise en main à tout instant sans aucun saut de raquette.
inline std::pair<double, double> curseurDepuisRaquette(FVector2D paddle, double largeur, double hauteur) {
    const double x = (std::clamp(paddle.X, -1.0, 1.0) * 0.5 + 0.5) * largeur;
    const double y = (0.5 - std::clamp(paddle.Y, -1.0, 1.0) * 0.5) * hauteur;
    return {x, y};
}

// Construit uniquement le secteur mur destructible de la démo 90 s (réutilise
// cloisonbriques::ajouter sans modifier Voyage ni Infini).
inline FRicocheyStageData secteurCloison() {
    FRicocheyStageData s;
    s.Name = "DERIVE / CLOISON ORBITALE";
    s.Span = spanCloison;
    s.Theme.Hue = .79f;
    s.Theme.Saturation = .68f;
    s.Theme.ValueScale = .46f;
    s.Theme.Wall = "riveted_steel";
    s.Theme.Floor = "checker_grid";
    s.Theme.Light = "normal";
    s.Theme.AtelierMusical = 3;
    s.Theme.BaieSpatiale = true;
    {
        FRicocheyGateData entree;
        entree.Id = "dephaseur-entree";
        entree.Z = 930.f;
        entree.Thickness = 122.f;
        entree.Color = "69d1ca";
        FRicocheyHoleData trou;
        trou.Shape = "round";
        trou.Width = 602.f;
        trou.Height = 460.f;
        entree.Holes.Add(trou);
        s.Gates.Add(entree);
    }
    for (int i = 0; i < 4; ++i) {
        FRicocheyObstacleData barrette;
        barrette.Id = FString::Printf("demo-barrette-%d", i);
        barrette.Kind = "block";
        barrette.Mode = "move_y";
        barrette.Shape = "box";
        barrette.X = (i % 2 ? -1.f : 1.f) * 288.f;
        barrette.Y = (i < 2 ? -1.f : 1.f) * 127.f;
        barrette.Z = 1470.f + 365.f * i;
        barrette.Width = 146.f;
        barrette.Height = 73.f;
        barrette.Depth = 130.f;
        barrette.Color = i % 2 ? "56e5ff" : "b486ff";
        barrette.Amplitude = 48.f;
        barrette.Speed = 1.6f;
        barrette.Phase = .5f * i;
        barrette.bBreakable = true;
        barrette.HitPoints = 2;
        s.Obstacles.Add(barrette);
    }
    {
        FRicocheyGateData sortie;
        sortie.Id = "dephaseur-sortie";
        sortie.Z = cloisonbriques::z;
        sortie.Thickness = cloisonbriques::epaisseur;
        sortie.Color = "69d1ca";
        FRicocheyHoleData trou;
        trou.Shape = "rect";
        trou.Width = cloisonbriques::largeur;
        trou.Height = cloisonbriques::hauteur;
        sortie.Holes.Add(trou);
        s.Gates.Add(sortie);
    }
    cloisonbriques::ajouter(s);
    return s;
}

// Instantané d'état utilisé pour vérifier la continuité bit-à-bit lors d'une
// prise en main au sol (bille tenue) ou en vol (bille libre).
struct Instantane {
    int64 tick = 0;
    int32 stage = 0;
    int32 score = 0;
    int32 lives = 0;
    double travel = 0.0;
    float speed = 0.f;
    bool stuck = false;
    FVector2D paddle{};
    FVector2D ball{};
    FVector2D ballVel{};
    double ballDepth = 0.0;
    double ballDepthVel = 0.0;
    int extraBalls = 0;

    static Instantane lire(const FRicocheySimulationState& e) {
        return {
            e.Tick, e.Stage, e.Score, e.Lives,
            e.Travel, e.Speed, e.bBallStuck,
            e.Paddle, e.Ball, e.BallVelocity,
            e.BallDepth, e.BallDepthVelocity,
            int(e.ExtraBalls.Num())
        };
    }

    bool operator==(const Instantane& o) const {
        return tick == o.tick && stage == o.stage && score == o.score && lives == o.lives &&
               travel == o.travel && speed == o.speed && stuck == o.stuck &&
               paddle.X == o.paddle.X && paddle.Y == o.paddle.Y &&
               ball.X == o.ball.X && ball.Y == o.ball.Y &&
               ballVel.X == o.ballVel.X && ballVel.Y == o.ballVel.Y &&
               ballDepth == o.ballDepth && ballDepthVel == o.ballDepthVel &&
               extraBalls == o.extraBalls;
    }
};
}
