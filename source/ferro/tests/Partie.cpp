#include "Misc/AutomationTest.h"
#include "Partie.hpp"
#include "RicocheyAutoPilotBrain.h"

#include <array>
#include <cmath>

#if !WITH_DEV_AUTOMATION_TESTS || UE_BUILD_SHIPPING
#error "Build tests with -DWITH_DEV_AUTOMATION_TESTS=1 -DUE_BUILD_SHIPPING=0"
#endif
#include "../heritage/moteur/Private/Tests/RicocheyAutoPilotBrainTests.cpp"

#define main entreePlaytestVoyage
#include "PlaytestVoyage.cpp"
#undef main
static bool piloteHistorique=false;

using Mode = ERicocheyRunMode;
using Evenement = ERicocheySimEvent;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(VueEtSouris, "Ricochey.Ferro.VueEtSouris", 0)
bool VueEtSouris::RunTest(const FString&)
{
    Partie jeu;
    FRicocheyInputFrame commande;
    jeu.pas(commande);
    TestEqual("Aucun pas avant chargement", jeu.etat().Tick, 0);
    jeu.fenetre(1280,720);
    TestEqual("Paysage", jeu.monde(), FVector2D(462,260));
    jeu.fenetre(800,600);
    TestEqual("Ratio minimum", jeu.monde(), FVector2D(390,260));
    jeu.fenetre(3000,1000);
    TestEqual("Ratio maximum", jeu.monde(), FVector2D(624,260));
    jeu.fenetre(720,1280);
    jeu.fenetre(0,0);
    TestEqual("Portrait conservé pendant une minimisation", jeu.monde(), FVector2D(360,480));
    if (!jeu.demarrer(Mode::Episode1)) return false;
    const float focale = jeu.focale();
    TestEqual("Raquette normale", jeu.demiRaquette(), 105.f);
    Partie::souris(commande, 540, 160, 720, 1280);
    jeu.pas(commande);
    TestEqual("Y écran vers le bas, Y simulation vers le haut", jeu.etat().Paddle, FVector2D(0.5,0.75));
    Partie::souris(commande, -10, 1420, 720, 1280);
    jeu.pas(commande);
    TestEqual("Hors fenêtre", jeu.etat().Paddle, FVector2D(-1,-1));
    commande = {};
    commande.PaddleX = 1;
    commande.bBoost = true;
    for (int i = 0; i < 60; ++i) jeu.pas(commande);
    TestTrue("Déplacement relatif", jeu.etat().Paddle.X > -1 && jeu.etat().Paddle.X < 0);
    TestTrue("Le boost accélère et ouvre le champ", jeu.etat().Speed > 500 && jeu.focale() < focale);
    const auto t = jeu.etat().Tick;
    jeu.fenetre(1280,720);
    TestEqual("Le redimensionnement ne relance pas le stage", jeu.etat().Tick, t);
    TestTrue("La partie dure 62 pas", std::abs(jeu.temps()-62./120.) < 1.e-6);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(DefaiteEtReprise, "Ricochey.Ferro.DefaiteEtReprise", 0)
bool DefaiteEtReprise::RunTest(const FString&)
{
    Partie jeu;
    if (!jeu.demarrer(Mode::Episode1, 3, 2)) return false;
    // Écarter la raquette de la balle à chaque pas, sans avancer.
    FRicocheyInputFrame commande;
    commande.bPaddleAbsolute = true;
    commande.bGodMode = true; // Doit rester sans effet dans le portage public.
    int rates = 0;
    for (int i = 0; i < 120 * 60 && !jeu.perdu(); ++i)
    {
        commande.PaddleX = jeu.etat().Ball.X > 0 ? -1 : 1;
        commande.PaddleY = jeu.etat().Ball.Y > 0 ? -1 : 1;
        jeu.pas(commande);
        for (const auto& evt : jeu.evenements())
            if (evt.Type == Evenement::PaddleMiss) ++rates;
    }
    TestTrue("Défaite après cinq ratés", jeu.perdu() && rates == 5);
    const auto fin = jeu.etat();
    jeu.pas(commande);
    TestEqual("Dernière image figée", jeu.etat().Tick, fin.Tick);
    TestTrue("Pas de deuxième notification de défaite", jeu.evenements().IsEmpty());
    jeu.rejouer();
    TestEqual("Reprise sur place", jeu.etat().Stage, 3);
    TestEqual("Horloge conservée", jeu.etat().Tick, fin.Tick);
    TestTrue("État du stage remis à zéro", jeu.etat().Lives == 5 && jeu.etat().Score == 0);
    jeu.pas({});
    TestEqual("Horloge repartie", jeu.etat().Tick, fin.Tick+1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(Fenetres, "Ricochey.Ferro.Enchainement", 0)
bool Fenetres::RunTest(const FString&)
{
    Partie jeu;
    if (!jeu.demarrer(Mode::Episode1, -1)) return false;
    TestEqual("Stage initial borné",jeu.etat().Stage, 0);
    auto position = jeu.etat().Ball;
    const auto premier = jeu.stage().Name;
    if (!jeu.demarrer(Mode::Daily)) return false;
    TestEqual("Le pawn utilise le pack 1 pour Daily",jeu.stage().Name,premier);
    TestEqual("Daily Unreal n'écourte pas le pack",jeu.nbStages(),50);
    TestNotEqual("Graine quotidienne distincte",jeu.etat().Ball,position);
    if (!jeu.demarrer(Mode::Episode1, 100)) return false;
    TestTrue("Fin de campagne sans 51e stage",jeu.etat().Stage == 49 && !jeu.suivant());
    if (!jeu.demarrer(Mode::Infinite,43)) return false;
    TestTrue("Infini, indice monotone et aperçu généré", jeu.suivant() && jeu.suivant()->Name != premier && jeu.indiceSuivant()==44);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(Parcours, "Ricochey.Ferro.Parcours", 0)
bool Parcours::RunTest(const FString&)
{
    // Tester les trois packs en accès direct, indépendamment des verrous du
    // menu public. Le pilote d'origine envoie uniquement des commandes de jeu.
    bool multi = false, twin = false, bonus = false;
    for (auto mode : {Mode::Episode1, Mode::Episode2, Mode::Episode3, Mode::Infinite})
    {
        Partie jeu;
        jeu.fenetre(1280,720);
        const bool infini = mode == Mode::Infinite;
        if (!(infini?jeu.demarrerInfiniQA(0xa417c077b862905dULL):jeu.demarrer(mode))) return false;
        PrevisionChamp strategie;
        strategie.prudent=strategie.fenetreEntree=true;
        strategie.surveilleObstacles=mode!=Mode::Episode3;
        strategie.recadrageService=mode==Mode::Episode3;
        std::array<bool,50> vus{};
        int transitions = 0, portes = 0, obstacles = 0, casses = 0, passages = 0, victoires = 0;
        while (!jeu.perdu() && !jeu.victoire() && transitions < 52 && jeu.etat().Tick < 1500000)
        {
            const auto& e = jeu.etat();
            if (e.Stage < 0 || (!infini && e.Stage >= 50)) return false;
            if(e.Stage<50)vus[e.Stage] = true;
            const int precedent = e.Stage;
            const auto* prochain = jeu.suivant();
            const auto commande=(infini||piloteHistorique)?jeu.pilote():strategie.pas(jeu);
            TestFalse("Ordre joueur, jamais GodMode",commande.bGodMode);
            jeu.pas(commande);
            if (!std::isfinite(e.BallDepth) || !std::isfinite(e.Ball.X) || !std::isfinite(e.Ball.Y)) return false;
            multi |= !e.ExtraBalls.IsEmpty();
            twin |= e.bTwinActive;
            if (precedent != e.Stage)
            {
                ++transitions;
                TestTrue("Section jouée identique à la prévisualisation", prochain == &jeu.stage());
                TestEqual("Ordre des sections", e.Stage, precedent+1);
            }
            if (jeu.impactPorte() >= 0)
            {
                if (!jeu.stage().Gates.IsValidIndex(jeu.impactPorte())) return false;
                ++portes;
            }
            if (jeu.impactObstacle() >= 0)
            {
                if (!jeu.stage().Obstacles.IsValidIndex(jeu.impactObstacle())) return false;
                ++obstacles;
                if (jeu.casse(jeu.impactObstacle())) ++casses;
            }
            for (const auto& evt : jeu.evenements())
            {
                if (evt.Type == Evenement::GatePass) ++passages;
                if (evt.Type == Evenement::Win) ++victoires;
                if (evt.Type == Evenement::PowerUp) bonus = true;
            }
        }
        AddInfo(FString::Printf("Mode %d, %d transitions, %d passages, %d portes heurtées, %d obstacles heurtés, %d casses",
            int(mode),transitions,passages,portes,obstacles,casses));
        TestTrue("Chaque section jouée", std::all_of(vus.begin(),vus.end(),[](bool v){return v;}));
        TestTrue("Impacts et passages traités", portes > 0 && passages > 0 && obstacles > 0 && casses > 0);
        TestEqual("Transitions de niveau", transitions, infini ? 52 : 49);
        TestEqual("Fin de campagne unique", victoires, infini ? 0 : 1);
        TestEqual("Victoire uniquement en campagne", jeu.victoire(), !infini);
        TestFalse("Pilote normal arrivé au bout", jeu.perdu());
        if (jeu.victoire())
        {
            const auto fin = jeu.etat();
            jeu.pas({});
            TestTrue("Fin figée", jeu.etat().Tick == fin.Tick && jeu.etat().Score == fin.Score && jeu.evenements().IsEmpty());
        }
    }
    TestTrue("Bonus ramassés", bonus);
    TestTrue("Multiballe et raquette jumelle observées", multi && twin);
    return true;
}
int main(int argc,char** argv) {
    piloteHistorique=argc==2&&std::string(argv[1])=="--diagnostic-pilote-historique";
    if(piloteHistorique)std::puts("Diagnostic volontaire : l'ancien pilote automatique ne qualifie pas les trois Épisodes.");
    return runRicocheyTests();
}
