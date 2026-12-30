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
FRicocheyStageData secteurCloison();
extern "C" void ferro_curseur(FVector2D,double,double,FVector2D&);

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
