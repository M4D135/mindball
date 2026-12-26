// Banc sans GPU. Après la construction de Trip, sourcer env.sh puis « banc banc-libre ».
// Le seul état imposé est la disposition du couloir et le tir initial.
// Pas de simulation de remplacement : Partie::pas traite les vrais contacts.
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>
#define private public
#include "Partie.hpp"
#undef private
#include "Son.hpp"
#include "essai/trip/DessinTrip.hpp"
#include "essai/trip/Geometrie.hpp"

namespace {
constexpr float rayon = FRicocheyOriginalArtSpec::BallGameplayRadius;
bool proche(double a, double b) { return std::abs(a - b) < .001; }
#define VERIFIER(test) do { if (!(test)) { std::fprintf(stderr, "%s, ligne %d : %s\n", __func__, __LINE__, #test); return false; } } while (false)

// L'ouverture à x = 200 ne laisse pas passer un tir dans l'axe.
void mur(FRicocheyStageData& section, float z, float x) {
    FRicocheyGateData g;
    g.Id = "banc-libre"; g.Z = z; g.Thickness = 80;
    FRicocheyHoleData h;
    h.X = x; h.Width = h.Height = 180;
    g.Holes.Add(h);
    section.Gates.Add(g);
}

enum class Trajet { Vide, Mur, Percee };
bool tir(Trajet trajet, bool avance) {
    Partie jeu{ERicocheyBareme::Ferro};
    VERIFIER(jeu.demarrerTrip());
    trip::recommencer(trip::courant());
    jeu.fenetre(1710, 1107);
    jeu.viderCouloirTrip();
    jeu.Trip.attente = jeu.Trip.prochainAnneau = 60.f;
    auto& section = jeu.LevelPack.Stage(jeu.CurrentStageIndex);
    section.Span = 12000;
    const bool vide = trajet == Trajet::Vide, percee = trajet == Trajet::Percee;
    const float face = vide ? 8000.f : percee ? 3500.f : 2200.f;
    if (trajet == Trajet::Mur) mur(section, face, 200);
    if (percee) {
        for (float z : {1250.f, 1950.f, 2650.f}) mur(section, z, 0);
        FRicocheyObstacleData bloc;
        bloc.Id = "banc-bloc"; bloc.Z = face; bloc.bBreakable = false;
        section.Obstacles.Add(bloc);
    }
    jeu.ResetGateTraversalState();
    auto& s = jeu.Simulation.etatEssai();
    s.Ball = s.BallVelocity = s.BallSpin = FVector2D::ZeroVector;
    s.bBallStuck = s.bServiceDiffere = false;
    s.BallDepth = 1.f; s.BallDepthVelocity = jeutrip::kDepart.vitesse;
    FRicocheyInputFrame commande{};
    commande.bAdvance = avance;
    int passages = 0;
    for (int i = 0; i < 12 * 120; ++i) {
        const double avant = s.Travel + s.BallDepth;
        jeu.pas(commande);
        const double z = s.Travel + s.BallDepth;
        VERIFIER(!s.bBallStuck && !s.bServiceDiffere && !jeu.Trip.abri);
        for (const auto& e : jeu.evenements()) {
            using E = ERicocheySimEvent;
            VERIFIER(e.Type != E::FarBounce && e.Type != E::PaddleCatch && e.Type != E::PaddleMiss);
            if (e.Type == E::GatePass) {
                VERIFIER(percee && passages < 3);
                const auto& g = section.Gates[passages++];
                const float sortie = g.Z + g.Thickness + rayon;
                VERIFIER(avant < sortie && z >= sortie);
            }
        }
        VERIFIER(jeu.Trip.percees == passages && jeu.Trip.aventure.laches == passages / 3);
        if (!jeu.contactsVisuels().IsEmpty()) {
            VERIFIER(!vide && jeu.contactsVisuels().Num() == 1);
            const auto& choc = jeu.contactsVisuels()[0];
            VERIFIER(choc.genre == (percee ? ContactVisuel::Obstacle : ContactVisuel::Porte));
            VERIFIER(proche(choc.surface, face) && proche(z, face - rayon - .5));
            VERIFIER(s.BallDepthVelocity < 0 && s.BallDepth > 986 && passages == (percee ? 3 : 0));
            std::printf("%s à %.0f cm, retour à %.1f cm de la raquette, %d passages, %d trouvaille(s)\n",
                        percee ? "Bloc" : "Mur", face, s.BallDepth, passages, int(jeu.Trip.aventure.laches));
            return true;
        }
        VERIFIER(s.BallDepthVelocity > 0 && z > avant);
        if (vide && z >= face) {
            VERIFIER(s.BallDepth > 1700);
            std::printf("Vide, avance %d, %.1f cm parcourus, %.1f cm devant la raquette, aucun retour\n", avance, z, s.BallDepth);
            return true;
        }
    }
    std::fprintf(stderr, "Délai dépassé avant %.0f cm\n", face);
    return false;
}

bool bloc() {
    using Point = std::array<float, 3>;
    struct Sommet { Point p, n; };
    const auto m = jeutrip::blocBiseaute<Sommet>();
    VERIFIER(m.size() == 300 * 3);
    std::map<Point, Point> normales;
    std::map<std::pair<Point, Point>, int> aretes;
    for (size_t i = 0; i < m.size(); i += 3) {
        const auto& a = m[i].p; const auto& b = m[i + 1].p; const auto& c = m[i + 2].p;
        double orientation = 0;
        for (int j = 0; j < 3; ++j) {
            const int k = (j + 1) % 3, l = (j + 2) % 3;
            orientation += a[j] * ((b[k] - a[k]) * (c[l] - a[l]) - (c[k] - a[k]) * (b[l] - a[l]));
            const auto& v = m[i + j];
            double norme = 0, sens = 0;
            for (int d = 0; d < 3; ++d) {
                VERIFIER(std::abs(v.p[d]) <= .500001f);
                norme += v.n[d] * v.n[d]; sens += v.n[d] * v.p[d];
            }
            VERIFIER(proche(norme, 1.) && sens > 0.);
            const auto [it, nouveau] = normales.emplace(v.p, v.n);
            VERIFIER(nouveau || it->second == v.n);
            VERIFIER(++aretes[std::make_pair(v.p, m[i + k].p)] == 1);
        }
        VERIFIER(orientation > 0.); // triangle ni inversé ni dégénéré
    }
    for (const auto& [e, n] : aretes) VERIFIER(aretes.contains({e.second, e.first}));
    VERIFIER(normales.size() == 152 && aretes.size() == 900);
    std::puts("Bloc fermé, 300 triangles orientés, 450 arêtes partagées, normales unitaires et continues");
    return true;
}

bool cadre(bool confort) {
    Partie jeu{ERicocheyBareme::Ferro};
    VERIFIER(jeu.demarrerTrip());
    trip::recommencer(trip::courant());
    jeu.fenetre(1710, 1107);
    jeu.viderCouloirTrip();
    jeu.Simulation.etatEssai().Paddle = {.42, -.33};
    jeutrip::enConfort() = confort;
    scene::Scene original;
    original.construire(jeu, 1710, 1107, false, confort);
    jeutrip::dessiner(original, jeu);
    const auto centre = original.reflet.raquette;
    const auto main = jeu.Simulation.PaddleWorldPosition();
    const float demi = jeu.demiRaquette();
    VERIFIER(proche(centre.x, main.X) && proche(centre.y, -main.Y));
    for (float basse : {0.f, .5f, 1.f}) for (float phase : {0.f, .1666667f}) {
        auto sc = original;
        jeutrip::accorderCadre(sc, basse, phase, !confort);
        VERIFIER(proche(sc.reflet.raquette.x, centre.x) && proche(sc.reflet.raquette.y, centre.y));
        int montants = 0, vitres = 0;
        for (size_t i = 0; i < sc.objets.size(); ++i) {
            const auto& p = sc.objets[i].pose; const auto& q = original.objets[i].pose;
            if (int(p.centre.w) == scene::Verre) {
                ++vitres;
                VERIFIER(proche(p.centre.x, centre.x) && proche(p.centre.y, centre.y) && proche(p.centre.z, q.centre.z));
                VERIFIER(proche(p.taille.x, q.taille.x) && proche(p.taille.y, q.taille.y) && proche(p.taille.z, q.taille.z));
            }
            if (int(p.centre.w) != scene::Cadre) continue;
            ++montants;
            const bool vertical = q.taille.y > q.taille.x;
            const auto interieur = [&](const scene::Pose& v) {
                return vertical ? std::abs(v.centre.x - centre.x) - .5f * v.taille.x :
                                  std::abs(v.centre.y - centre.y) - .5f * v.taille.y;
            };
            VERIFIER(proche(interieur(p), interieur(q)));
            if (confort || basse == 0.f) {
                VERIFIER(p.teinte.x == q.teinte.x && p.teinte.y == q.teinte.y && p.teinte.z == q.teinte.z);
                VERIFIER(p.matiere.z == q.matiere.z && p.matiere.w == q.matiere.w);
                VERIFIER(proche(p.centre.x, q.centre.x) && proche(p.centre.y, q.centre.y));
                VERIFIER(proche(p.taille.x, q.taille.x) && proche(p.taille.y, q.taille.y));
            } else VERIFIER(p.taille.x > q.taille.x && p.taille.y > q.taille.y);
        }
        VERIFIER(montants == 4 && vitres == 1);
        VERIFIER(jeu.demiRaquette() == demi);
        const auto pad = jeu.Simulation.PaddleWorldPosition();
        VERIFIER(proche(pad.X, main.X) && proche(pad.Y, main.Y));
        for (FVector2D axe : {FVector2D{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) {
            VERIFIER(jeu.Simulation.PaddleCoversPoint(pad, main + axe * (demi + rayon - .1f)));
            VERIFIER(!jeu.Simulation.PaddleCoversPoint(pad, main + axe * (demi + rayon + .1f)));
        }
    }
    std::printf("Cadre %s, verre, centre et limites de collision intacts\n", confort ? "fixe en Confort" : "pulsé");
    return true;
}
}

int main() {
    bool bon = true;
    for (bool avance : {false, true}) bon &= tir(Trajet::Vide, avance);
    bon &= tir(Trajet::Mur, false);
    bon &= tir(Trajet::Percee, false);
    bon &= bloc();
    for (bool confort : {false, true}) bon &= cadre(confort);
    return bon ? 0 : 1;
}
