// Les rencontres : un gardien à la fin de chaque trip, ou une salle d'arcade. La règle seule, sans moteur ni image (tests/Rencontre.cpp).
// Chaque rencontre a sa fiche dans rencontres/<Nom>.hpp (ce qui bouge, ce qui se gagne) et son dessin dans rencontres/<Nom>.metal.
// Repère : cm, x à droite, y VERS LE BAS, centre du couloir ; z devant la vitre du joueur (0 : son plan). Tout avance avec lui.
// La boule part de la vitre, touche une cible, revient. Si elle passe derrière les cibles, le tir est sorti et la vitre sert de nouveau.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <type_traits>
#include <cstdint>
#include <vector>

namespace rencontre {
inline constexpr int kCibles = 56, kBoules = 6;
inline constexpr float kArrivee = 1.7f, kGagne = 2.0f, kPerdu = 1.6f; // s : il paraît ; il tombe ; il s'en va
inline constexpr float kCoteX = 520.f, kCoteY = 340.f;                 // cm/s : la boule ne file jamais plus vite de côté, on doit pouvoir la suivre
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

// Seules des données de taille fixe traversent la frontière avec Rust.
// La fiche et les effets qu'elle déclenche restent aux mains du jeu.
struct Contact { int indice = -1; float t = 2.f, n[3]{}; };
static_assert(kCibles == 56 && std::is_standard_layout_v<Cible> && sizeof(Cible) == 116);
static_assert(offsetof(Cible, ronde) == 40 && offsetof(Cible, vies) == 52 &&
              offsetof(Cible, mort) == 76 && offsetof(Cible, compteur) == 112);
static_assert(sizeof(Boule) == 28 && offsetof(Boule, la) == 24);
static_assert(sizeof(Contact) == 20 && offsetof(Contact, n) == 8);
extern "C" {
    void trip_cibles_avancer(Cible*, bool joue, float dt);
    int trip_cibles_chercher(const Cible*, const Boule*, const Boule*, float rayon, std::uint32_t debut, Contact*);
    int trip_cible_rebond(const Cible*, const Boule*, Boule*, float rayon, int force, const Contact*);
    void trip_cibles_guider(const Cible*, Boule*, int aide, float dt);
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
    detail::trip_cibles_avancer(r.cibles.data(), r.phase == Rencontre::Joue, dt);
    if (r.fiche->pas && r.phase == Rencontre::Joue) { const Boule rien{}; int i = 0; while (i < nb - 1 && !b[i].la) ++i; r.fiche->pas(r, m, nb > 0 ? b[i] : rien, v, dt); }
    const bool joue = r.phase == Rencontre::Joue;
    // Les boules.
    for (int i = 0; i < nb; ++i) {
        auto& q = b[i]; const auto p = r.avant[size_t(i)];
        if (joue && q.la && p.la) {
            // Une prise peut changer la suite des cibles. Reprendre juste après
            // elle en conservant le premier contact solide trouvé jusque-là.
            detail::Contact contact;
            std::uint32_t debut = 0;
            while (debut < kCibles) {
                const int prise = detail::trip_cibles_chercher(r.cibles.data(), &p, &q, m.rayon, debut, &contact);
                if (prise < 0) break;
                frapper(r, m, r.cibles[size_t(prise)], q, r.force);
                debut = std::uint32_t(prise) + 1;
            }
            if (contact.indice >= 0) {
                auto& c = r.cibles[size_t(contact.indice)];
                const int degats = detail::trip_cible_rebond(&c, &p, &q, m.rayon, r.force, &contact);
                frapper(r, m, c, q, degats);
            }
            detail::trip_cibles_guider(r.cibles.data(), &q, r.aide, dt);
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
