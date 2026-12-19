#!/usr/bin/env python3
"""Compare les collisions à celles du pawn Unreal à chaque pas simulé.

Le pilote, les niveaux et la simulation sont communs aux deux parcours.
Seule la gestion des traversées et des collisions du pawn est comparée.
Cet essai ne lance ni le moteur Unreal ni le rendu Mac.
"""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

FERRO = Path(__file__).resolve().parents[1]
RICOCHEY = FERRO.parent / "unreal/Source/Ricochey"


def extraire(texte, debut, fin):
    i = texte.index(debut)
    j = texte.index(fin, i)
    return f'#line {1 + texte.count(chr(10), 0, i)} "RicocheyTunnelPawn.cpp"\n' + texte[i:j]


def comparer():
    source = (RICOCHEY / "Private/RicocheyTunnelPawn.cpp").read_text(encoding="utf-8")
    const = extraire(source, "constexpr float BallRadius =", "constexpr int32 ImpactAudioVoiceCount")
    methodes = extraire(source, "void ARicocheyTunnelPawn::ResetGateTraversalState()",
                        "FLinearColor ARicocheyTunnelPawn::CurrentThemeColor")
    with tempfile.TemporaryDirectory(prefix="ricochey-parite-") as dossier:
        build = Path(dossier)
        subprocess.run([sys.executable, FERRO / "niveaux.py", build], check=True)
        test = build / "Parite.cpp"
        test.write_text(ADAPTATEUR + const + methodes + PARCOURS, encoding="utf-8")
        executable = build / "Parite"
        subprocess.run([os.environ.get("CXX", "c++"), "-std=c++20", "-O2", "-ffp-contract=off",
                        "-DUE_BUILD_SHIPPING=1", "-I", FERRO, "-I", RICOCHEY / "Public", "-I", build,
                        test, FERRO / "Partie.cpp", FERRO / "Simulation.cpp", FERRO / "Niveaux.cpp",
                        RICOCHEY / "Private/RicocheyAutoPilotBrain.cpp", "-o", executable], check=True)
        subprocess.run([executable], check=True)


# Fournir les membres attendus par le code d'origine. Seules les sorties
# de présentation et la recherche de matériaux sont neutralisées.
ADAPTATEUR = r"""
#include "RicocheyOriginalArtSpec.h"
#include "Partie.hpp"
#include <cstdio>
struct ARicocheyTunnelPawn {
    FRicocheyLevelPack LevelPack;
    FRicocheySimulation Simulation;
    int CurrentStageIndex=0;
    ERicocheyRunMode CurrentMode=ERicocheyRunMode::Episode1;
    int PendingVictoryScore=-1, PendingVictoryStage=-1;
    int PendingGameOverScore=-1, PendingGameOverStage=-1, ImpactAudioThisFrame=0;
    bool bVictoryReached=false, bGameOverLatched=false;
    float StageClearT=0, DangerFlashT=0, ImpactFlashT=0, LastImpactAudioClock=0;
    FVector2D DemiMonde;
    TArray<uint8> GateTraversalStates, ObstacleTraversalStates;
    TArray<int32> ObstacleHitPoints;
    TArray<bool> ObstacleBrokenStates;
    TArray<float> GateImpactFlash;
    TArray<FName> GateSurfaceTokens;
    bool IsGodMode() const { return false; }
    FVector2D CurrentWorldHalfExtents() const { return DemiMonde; }
    void ResetGateTraversalState();
    void ProcessStageProgress(const FRicocheySimulationState&, const FRicocheySimulationState&);
    bool BallFitsOpening(const FRicocheyGateData&, const FVector2D&, float, const FVector2D&) const;
    bool BallHitsObstacle(const FRicocheyObstacleData&, const FVector2D&, float, const FVector2D&) const;
    void AdvanceStage();
};
struct FRicocheySurfaceCatalog {
    static FName EffectiveToken(FString, FString, int, int) { return ""; }
};
enum class ERicocheyImpactSound { Electric, Break, Obstacle };
#define PlaySurfaceImpact(...)
#define TriggerImpactFx(...)
#define RequestVibration(...)
#define RequestShake(...)
#define PlayStingerInternal(...)
#define RebuildStageVisuals(...)
#define StopImpactAudioPool(...)
"""

PARCOURS = r"""
#line 1 "Parcours"
using Mode = ERicocheyRunMode;

const char* comparer(const Partie& jeu, const ARicocheyTunnelPawn& ref) {
    const auto& a = jeu.etat();
    const auto& b = ref.Simulation.GetState();
    if (a.Ball != b.Ball || a.BallDepth != b.BallDepth || a.BallVelocity != b.BallVelocity
        || a.BallDepthVelocity != b.BallDepthVelocity || a.BallSpin != b.BallSpin) return "bille";
    if (a.Paddle != b.Paddle || a.TwinPaddle != b.TwinPaddle || a.bTwinActive != b.bTwinActive)
        return "raquettes";
    if (a.Travel != b.Travel || a.Speed != b.Speed || a.StageTime != b.StageTime
        || a.Tick != b.Tick || a.Stage != b.Stage) return "avance";
    if (a.Score != b.Score || a.Lives != b.Lives || a.Bounces != b.Bounces || a.Combo != b.Combo)
        return "score ou vies";
    if (a.ExtraBalls.Num() != b.ExtraBalls.Num()) return "multiballe";
    for (int i=0; i<a.ExtraBalls.Num(); ++i) {
        const auto& x = a.ExtraBalls[i];
        const auto& y = b.ExtraBalls[i];
        if (x.Ball != y.Ball || x.BallDepth != y.BallDepth || x.BallVelocity != y.BallVelocity
            || x.BallDepthVelocity != y.BallDepthVelocity || x.BallSpin != y.BallSpin)
            return "bille secondaire";
    }
    if (jeu.victoire() != ref.bVictoryReached || jeu.perdu() != ref.bGameOverLatched) return "fin";
    const auto& attendu = ref.Simulation.PendingEvents();
    if (jeu.evenements().Num() != attendu.Num()) return "nombre d'événements";
    for (int i=0; i<attendu.Num(); ++i) {
        const auto& x = jeu.evenements()[i];
        const auto& y = attendu[i];
        if (x.Type != y.Type || x.Ball != y.Ball || x.Depth != y.Depth || x.Strength != y.Strength
            || x.Combo != y.Combo || x.Aux != y.Aux || x.bClutch != y.bClutch) return "événement";
    }
    for (int i=0; i<ref.ObstacleBrokenStates.Num(); ++i)
        if (jeu.casse(i) != ref.ObstacleBrokenStates[i]) return "obstacle";
    for (int i=0; i<jeu.stage().PowerUps.Num(); ++i)
        if (jeu.pris(i) != ref.Simulation.IsPowerUpTaken(i)) return "bonus";
    return nullptr;
}

int main() {
    int total = 0;
    for (auto mode : {Mode::Episode1, Mode::Episode2, Mode::Episode3, Mode::Infinite, Mode::Daily}) {
        for (FVector2D m : {FVector2D{462,260}, {360,480}, {390,260}, {624,260}}) {
            Partie jeu;
            jeu.dimensions(m);
            ARicocheyTunnelPawn ref;
            ref.DemiMonde = m;
            ref.CurrentMode = mode;
            const int pack = mode == Mode::Episode2 ? 2 : mode == Mode::Episode3 ? 3 : 1;
            if (!jeu.demarrer(mode) || !ref.LevelPack.LoadBundledEpisode(pack)) return 1;
            ref.Simulation.Reset(mode == Mode::Daily ? "RICOCHEY-DAILY" : "RICOCHEY-RUN", mode);
            ref.Simulation.SetWorldHalfExtents(m);
            ref.Simulation.ResetStage(0, false);
            ref.ResetGateTraversalState();
            int transitions = 0;
            while (!jeu.perdu() && !jeu.victoire() && transitions < 52 && jeu.etat().Tick < 1500000) {
                const int ancien = ref.CurrentStageIndex;
                auto commande = jeu.pilote();
                jeu.pas(commande);
                if (commande.bBoost) commande.bAdvance = true;
                ref.Simulation.ClearEvents();
                const auto avant = ref.Simulation.GetState();
                ref.Simulation.StepFixed(commande);
                const auto apres = ref.Simulation.GetState();
                ref.ProcessStageProgress(avant, apres);
                if (ancien != ref.CurrentStageIndex) ++transitions;
                if (const auto* ecart = comparer(jeu, ref)) {
                    std::fprintf(stderr, "Mode %d, stage %d, %.0fx%.0f, pas %lld, divergence %s\n",
                                 int(mode), ancien+1, m.X, m.Y, (long long)jeu.etat().Tick, ecart);
                    return 1;
                }
                ++total;
            }
            std::printf("Mode %d, demi-section %.0fx%.0f, %d transitions, %lld pas\n",
                        int(mode), m.X, m.Y, transitions, (long long)jeu.etat().Tick);
            if (jeu.perdu() || (mode == Mode::Infinite ? transitions != 52 : !jeu.victoire())) return 1;
        }
    }
    std::printf("%d pas comparés sans divergence.\n", total);
}
"""

if __name__ == "__main__":
    comparer()
