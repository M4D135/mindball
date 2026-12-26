// Les rencontres : un gardien à la fin de chaque trip, ou une salle d'arcade. La règle seule, sans moteur ni image (tests/Rencontre.cpp).
// Chaque rencontre a sa fiche dans rencontres/<Nom>.hpp (ce qui bouge, ce qui se gagne) et son dessin dans rencontres/<Nom>.metal.
// Repère : cm, x à droite, y VERS LE BAS, centre du couloir ; z devant la vitre du joueur (0 : son plan). Tout avance avec lui.
// La boule part de la vitre, touche une cible, revient. Les cibles tiennent entre z = 330 et z = 880 ; à 986 la boule fait demi-tour seule.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace rencontre {
inline constexpr int kCibles = 56, kBoules = 6;
inline constexpr float kArrivee = 1.7f, kGagne = 2.0f, kPerdu = 1.6f; // s : il paraît ; il tombe ; il s'en va
inline constexpr float kCoteX = 520.f, kCoteY = 340.f;                 // cm/s : la boule ne file jamais plus vite de côté, on doit pouvoir la suivre
inline constexpr float kGuide = 300.f, kPorteeGuide = 95.f;            // cm/s², cm : une boule bien partie se rapproche un peu de sa cible
inline constexpr int kCadeau = 90;                                     // genre d'une cible qui s'attrape avec la vitre (a : lequel)

struct Monde { float X = 462.f, Y = 260.f, rayon = 40.f; };            // demi-largeur et demi-hauteur du couloir ; rayon de la boule
struct Boule { float x = 0, y = 0, z = 0, vx = 0, vy = 0, vz = 0; bool la = false, feu = false; }; // feu : elle traverse ce qu'elle casse
struct Vitre { float x = 0, y = 0, demi = 82.f; };

struct Cible {
    int genre = 0;                       // 0 : place libre ; sinon ce qu'elle est dans sa rencontre, lu par son dessin
    float x = 0, y = 0, z = 0, vx = 0, vy = 0, vz = 0;
    float lx = 50, ly = 50, lz = 50;     // demi-tailles
    bool ronde = false;                  // ellipsoïde ; sinon boîte droite
    bool solide = true;                  // la boule y rebondit ; sinon elle la prend au passage (pièce, pastille)
    bool dure = false;                   // elle renvoie la boule sans rien perdre (bouclier, pare-chocs)
    bool compte = false;                 // toutes celles-là vaincues : gagné
    bool danger = false;                 // vient vers le joueur : la vitre la renvoie, sinon elle blesse
    bool renvoyee = false;               // renvoyée par la vitre : elle repart et blesse ce qu'elle atteint
    bool decor = false;                  // fait partie du lieu : la boule ne la rencontre pas
    bool cadeau = false;                 // vient vers le joueur : la vitre l'attrape
    bool cachee = false;                 // là, mais pas dessinée
    int vies = 1, toutes = 1, points = 10;
    float pousse = 0;                    // cm/s : ce qu'elle ajoute de côté à la boule (pare-chocs)
    float age = 0, choc = 9, mort = -1;  // s depuis sa venue ; depuis le dernier coup ; depuis sa fin (négatif : vivante)
    float finit = .7f;                   // s : la durée de sa disparition
    float tour = 0, marge = 14;          // degrés, autour de l'axe du couloir ; cm : ce que son dessin dépasse de sa boîte
    float a = 0, b = 0, c = 0, d = 0;    // à elle : ouverture, regard, phase… ; le dessin les reçoit
    int reste = 0; float compteur = 0;   // à elle aussi, pour la règle seulement
    bool vive() const { return genre && mort < 0; }
};
struct Dit { // ce qui vient de se passer : pour le son, les éclats, l'affichage
    enum Sorte { Paru, Touche, Dur, Casse, Prise, Pare, Blesse, Lance, Gagne, Perdu, Fini } sorte;
    float x = 0, y = 0, z = 0; int genre = 0; float a = 0; int suite = 0;
};
struct Fiche;
struct Rencontre {
    enum Phase { Rien, Arrive, Joue, Gagne, Perdu, Fini } phase = Rien;
    const Fiche* fiche = nullptr;
    int quoi = -1, rang = 0;             // laquelle ; difficulté : 0 au début de la nuit, 7 à l'aube, davantage les nuits suivantes
    float temps = 0, depuis = 0, reste = 0; // s depuis le début ; dans cette phase ; avant la fin du temps
    int blessures = 0, points = 0, suite = 0; // suite : coups sans que rien ne touche le joueur
    std::array<Cible, kCibles> cibles{};
    std::array<Boule, kBoules> avant{};  // les boules au pas précédent
    std::vector<Dit> dits;               // vidé à chaque pas
    std::uint32_t tirage = 2463534242u;
    std::array<float, 8> p{};            // à la fiche
    int force = 1;                       // dégâts d'un coup
    int aide = 0;                        // 0 à 3 : la main tendue à qui perd ; un coup de plus à encaisser, la boule vise mieux, un peu de temps

    bool active() const { return phase != Rien && phase != Fini; }
    float hasard() { tirage ^= tirage << 13; tirage ^= tirage >> 17; tirage ^= tirage << 5; return float(tirage & 0xffffu) / 65535.f; }
    float entre(float bas, float haut) { return bas + (haut - bas) * hasard(); }
    Cible* creer(int genre, float x, float y, float z, float lx, float ly, float lz, int vies = 1) {
        for (auto& c : cibles) if (!c.genre) {
            c = {}; c.genre = genre; c.x = x; c.y = y; c.z = z; c.lx = lx; c.ly = ly; c.lz = lz; c.vies = c.toutes = vies; return &c;
        }
        return nullptr;
    }
    int combien(int genre) const { int n = 0; for (const auto& c : cibles) n += c.vive() && c.genre == genre; return n; }
    Cible* premiere(int genre) { for (auto& c : cibles) if (c.vive() && c.genre == genre) return &c; return nullptr; }
    int aVaincre() const { int n = 0; for (const auto& c : cibles) n += c.vive() && c.compte; return n; }
    // Ce qu'il reste au gardien, 0 à 1 : la barre à l'écran.
    float vie() const { int v = 0, t = 0; for (const auto& c : cibles) if (c.genre && c.compte) { t += c.toutes; if (c.mort < 0) v += c.vies; } return t ? float(v) / float(t) : 0.f; }
    void dire(Dit::Sorte s, const Cible& c) { dits.push_back({s, c.x, c.y, c.z, c.genre, c.a, suite}); }
    // Un projectile parti de (x, y, z) vers le point (vx, vy) du plan de la vitre, en « duree » secondes.
    Cible* lancer(int genre, float x, float y, float z, float versX, float versY, float duree, float taille) {
        auto* c = creer(genre, x, y, z, taille, taille, taille);
        if (c) { c->danger = true; c->ronde = true; c->solide = false; c->points = 0; c->vx = (versX - x) / duree; c->vy = (versY - y) / duree; c->vz = -z / duree; dire(Dit::Lance, *c); }
        return c;
    }
};
struct Fiche {
    const char* nom[3];                  // français, anglais, espagnol
    bool salle;                          // une salle d'arcade ; sinon un gardien
    float duree;                         // s ; au bout, le gardien s'en va ; une salle se compte aux points
    int blessures;                       // à ce nombre, c'est perdu
    int but;                             // salle : les points qui la gagnent (0 : tout vaincre)
    void (*monter)(Rencontre&, const Monde&);
    void (*pas)(Rencontre&, const Monde&, const Boule&, const Vitre&, float dt);        // peut être nul
    void (*coup)(Rencontre&, const Monde&, Cible&, Boule&, bool morte);                 // après un coup ; peut être nul
};

namespace detail {
inline float lisse(float x) { x = std::clamp(x, 0.f, 1.f); return x * x * (3.f - 2.f * x); }
// Où le trajet p → q (relatif à la cible) entre dans elle, grossie du rayon de la boule. Rend 0 à 1, ou 2 : jamais. n : la face touchée.
inline float entree(const Cible& c, float r, const float p[3], const float q[3], float n[3]) {
    const float l[3] = {c.lx + r, c.ly + r, c.lz + r};
    if (c.ronde) {
        float a = 0, b = 0, k = -1.f;
        for (int i = 0; i < 3; ++i) { const float o = p[i] / l[i], d = (q[i] - p[i]) / l[i]; a += d * d; b += o * d; k += o * o; }
        if (k <= 0.f || a < 1e-9f || b >= 0.f) return 2.f;
        const float e = b * b - a * k; if (e < 0.f) return 2.f;
        const float t = (-b - std::sqrt(e)) / a; if (t < 0.f || t > 1.f) return 2.f;
        float m = 0; for (int i = 0; i < 3; ++i) { n[i] = (p[i] + (q[i] - p[i]) * t) / (l[i] * l[i]); m += n[i] * n[i]; }
        m = std::sqrt(std::max(m, 1e-12f)); for (int i = 0; i < 3; ++i) n[i] /= m;
        return t;
    }
    float t0 = 0.f, t1 = 1.f; int axe = -1; float signe = 0;
    for (int i = 0; i < 3; ++i) {
        const float d = q[i] - p[i];
        if (std::abs(d) < 1e-6f) { if (std::abs(p[i]) >= l[i]) return 2.f; continue; }
        float a = (-l[i] - p[i]) / d, b = (l[i] - p[i]) / d; if (a > b) std::swap(a, b);
        if (a > t0) { t0 = a; axe = i; signe = d > 0 ? -1.f : 1.f; }
        t1 = std::min(t1, b); if (t0 > t1) return 2.f;
    }
    if (axe < 0) return 2.f; // elle partait déjà du dedans
    n[0] = n[1] = n[2] = 0; n[axe] = signe; return t0;
}
}

// Un coup sur la cible, d'où qu'il vienne.
inline void frapper(Rencontre& r, const Monde& m, Cible& c, Boule& b, int force) {
    c.choc = 0;
    if (c.dure) { r.dire(Dit::Dur, c); r.points += c.points; if (r.fiche->coup) r.fiche->coup(r, m, c, b, false); return; }
    ++r.suite; c.vies -= force;
    const bool morte = c.vies <= 0;
    if (morte) { c.vies = 0; c.mort = 0; }
    r.points += c.points; r.dire(morte ? c.solide ? Dit::Casse : Dit::Prise : Dit::Touche, c);
    if (r.fiche->coup) r.fiche->coup(r, m, c, b, morte);
}

inline void commencer(Rencontre& r, int quoi, const Fiche& f, int rang, std::uint32_t graine, const Monde& m) {
    r = {}; r.quoi = quoi; r.fiche = &f; r.rang = std::max(0, rang); r.tirage = graine ? graine : 2463534242u;
    r.phase = Rencontre::Arrive; r.reste = f.duree; f.monter(r, m); r.dits.push_back({Dit::Paru});
}
inline void aider(Rencontre& r, int aide) { r.aide = std::clamp(aide, 0, 3); r.reste += 6.f * float(r.aide); }
// De combien il est là : 0 au loin, 1 en place. Le dessin s'en sert pour la venue et le départ.
inline float venue(const Rencontre& r) {
    if (r.phase == Rencontre::Arrive) return detail::lisse(r.depuis / kArrivee);
    if (r.phase == Rencontre::Perdu) return 1.f - detail::lisse(r.depuis / kPerdu);
    return r.active() ? 1.f : 0.f;
}
inline void finir(Rencontre& r, bool gagne) {
    if (r.phase != Rencontre::Joue) return;
    r.phase = gagne ? Rencontre::Gagne : Rencontre::Perdu; r.depuis = 0; r.dits.push_back({gagne ? Dit::Gagne : Dit::Perdu});
    for (auto& c : r.cibles) if (c.vive() && !c.cadeau && (gagne || c.danger || c.renvoyee)) c.mort = 0;
}

// Un pas. b : les boules, où le jeu vient de les mener ; ce qu'elles touchent les renvoie.
inline void avancer(Rencontre& r, const Monde& m, const Vitre& v, Boule* b, int nb, float dt) {
    r.dits.clear();
    if (!r.active()) return;
    r.temps += dt; r.depuis += dt; nb = std::min(nb, kBoules);
    for (auto& c : r.cibles) if (c.genre) {
        c.age += dt; c.choc += dt;
        if (c.mort >= 0) { c.mort += dt; if (c.mort > c.finit && !(c.compte && r.phase == Rencontre::Joue)) c.genre = 0; }
        else { c.x += c.vx * dt; c.y += c.vy * dt; c.z += c.vz * dt; }
    }
    if (r.fiche->pas && r.phase == Rencontre::Joue) { const Boule rien{}; int i = 0; while (i < nb - 1 && !b[i].la) ++i; r.fiche->pas(r, m, nb > 0 ? b[i] : rien, v, dt); }
    const bool joue = r.phase == Rencontre::Joue;
    // Les boules.
    for (int i = 0; i < nb; ++i) {
        auto& q = b[i]; const auto p = r.avant[size_t(i)];
        if (joue && q.la && p.la) {
            const bool saut = std::abs(q.x - p.x) + std::abs(q.y - p.y) + std::abs(q.z - p.z) > 160.f; // servie de nouveau : pas un trajet
            Cible* quelle = nullptr; float t = 2.f, n[3]{};
            if (!saut) for (auto& c : r.cibles) {
                if (!c.vive() || c.cadeau || c.danger || c.renvoyee || c.decor) continue;
                const float a[3] = {p.x - c.x, p.y - c.y, p.z - c.z}, e[3] = {q.x - c.x, q.y - c.y, q.z - c.z}; float k[3]{};
                if (!c.solide) { // elle la prend au passage : une fois, sans dévier
                    if (std::abs(e[0]) < c.lx + m.rayon && std::abs(e[1]) < c.ly + m.rayon && std::abs(e[2]) < c.lz + m.rayon && c.choc > .3f) frapper(r, m, c, q, r.force);
                    continue;
                }
                const float u = detail::entree(c, m.rayon, a, e, k);
                if (u < t) { t = u; quelle = &c; std::copy(k, k + 3, n); }
            }
            if (quelle && t <= 1.f) {
                auto& c = *quelle; const float allure = std::abs(q.vz);
                const bool traverse = q.feu && !c.dure && c.vies <= 3 * r.force;
                if (!traverse) {
                    q.x = p.x + (q.x - p.x) * t + n[0] * .5f; q.y = p.y + (q.y - p.y) * t + n[1] * .5f; q.z = p.z + (q.z - p.z) * t + n[2] * .5f;
                    if (std::abs(n[2]) > .3f) { // de face : elle revient, et s'écarte du côté où elle a touché
                        q.vz = n[2] < 0 ? -allure : allure;
                        q.vx = .75f * q.vx + (q.x - c.x) / (c.lx + m.rayon) * 210.f; q.vy = .75f * q.vy + (q.y - c.y) / (c.ly + m.rayon) * 140.f;
                    } else { // sur le côté : elle ricoche et continue
                        if (std::abs(n[0]) >= std::abs(n[1])) q.vx = std::copysign(std::max(std::abs(q.vx), 120.f), n[0]);
                        else q.vy = std::copysign(std::max(std::abs(q.vy), 90.f), n[1]);
                    }
                    if (c.pousse > 0) { const float dx = q.x - c.x, dy = q.y - c.y, l = std::max(1.f, std::hypot(dx, dy)); q.vx += dx / l * c.pousse; q.vy += dy / l * c.pousse; }
                }
                frapper(r, m, c, q, q.feu ? 3 * r.force : r.force);
            }
            // Une boule bien partie se rapproche un peu de ce qu'elle vise : jamais un virage, juste de la chance.
            if (q.vz > 0) {
                const Cible* vise = nullptr; float mieux = kPorteeGuide * (1.f + .30f * float(r.aide)); const float guide = kGuide * (1.f + .45f * float(r.aide));
                for (const auto& c : r.cibles) if (c.vive() && c.compte && !c.dure && !c.decor && c.z > q.z + 60.f) {
                    const float u = (c.z - q.z) / q.vz, e = std::hypot(std::max(0.f, std::abs(c.x - q.x - q.vx * u) - .5f * c.lx), std::max(0.f, std::abs(c.y - q.y - q.vy * u) - .5f * c.ly));
                    if (e < mieux) { mieux = e; vise = &c; }
                }
                if (vise) { const float u = (vise->z - q.z) / q.vz, ex = vise->x - q.x - q.vx * u, ey = vise->y - q.y - q.vy * u, l = std::max(1.f, std::hypot(ex, ey)); q.vx += ex / l * guide * dt; q.vy += ey / l * guide * dt; }
            }
            q.vx = std::clamp(q.vx, -kCoteX, kCoteX); q.vy = std::clamp(q.vy, -kCoteY, kCoteY);
        }
        r.avant[size_t(i)] = q;
    }
    // Ce qui vient vers le joueur, et ce qu'il a renvoyé.
    for (auto& c : r.cibles) {
        if (!c.vive()) continue;
        if ((c.danger || c.cadeau) && c.z <= 0.f) {
            const bool dessus = std::abs(c.x - v.x) <= v.demi + .7f * c.lx && std::abs(c.y - v.y) <= v.demi + .7f * c.ly;
            if (c.cadeau) { if (dessus) { r.points += c.points; r.dire(Dit::Prise, c); c.mort = 0; Boule rien{c.x, c.y, c.z}; if (r.fiche->coup) r.fiche->coup(r, m, c, rien, true); } else if (c.z < -260.f) c.genre = 0; }
            else if (dessus) {
                const Cible* but = nullptr; float pres = 1e9f;
                for (const auto& k : r.cibles) if (k.vive() && k.compte) { const float e = std::hypot(k.x - c.x, k.y - c.y); if (e < pres) { pres = e; but = &k; } }
                ++r.suite; c.danger = false; c.renvoyee = true; c.z = 1.f; c.vz = 1050.f; c.age = 0;
                const float u = (but ? but->z : 800.f) / c.vz; c.vx = but ? (but->x - c.x) / u : 0.f; c.vy = but ? (but->y - c.y) / u : 0.f;
                r.dire(Dit::Pare, c);
            } else { r.suite = 0; ++r.blessures; c.mort = 0; r.dire(Dit::Blesse, c); }
        } else if (c.renvoyee) {
            for (auto& k : r.cibles) if (k.vive() && &k != &c && !k.danger && !k.renvoyee && !k.cadeau && (k.compte || (k.solide && !k.decor && !k.dure)) &&
                std::abs(k.x - c.x) < k.lx + c.lx && std::abs(k.y - c.y) < k.ly + c.ly && std::abs(k.z - c.z) < k.lz + c.lz + 20.f) {
                Boule rien{c.x, c.y, c.z}; const bool dure = k.dure; k.dure = false; frapper(r, m, k, rien, r.force); if (k.genre) k.dure = dure; c.mort = 0; break;
            }
            if (c.vive() && c.z > 1100.f) c.genre = 0;
        }
    }
    if (r.phase == Rencontre::Arrive && r.depuis >= kArrivee) { r.phase = Rencontre::Joue; r.depuis = 0; }
    else if (r.phase == Rencontre::Joue) {
        r.reste -= dt;
        if (r.fiche->but > 0 ? r.points >= r.fiche->but : r.aVaincre() == 0) finir(r, true);
        else if (r.blessures >= r.fiche->blessures + r.aide || r.reste <= 0.f) finir(r, false);
    } else if ((r.phase == Rencontre::Gagne && r.depuis >= kGagne) || (r.phase == Rencontre::Perdu && r.depuis >= kPerdu)) { r.phase = Rencontre::Fini; r.dits.push_back({Dit::Fini}); }
}
} // namespace rencontre
