// Les rencontres : un gardien à la fin de chaque trip, ou une salle d'arcade. La règle seule, sans moteur ni image (tests/Rencontre.cpp).
// Chaque rencontre a sa fiche dans rencontres/<Nom>.hpp, ses règles dans semis/src/rencontre et son dessin dans rencontres/<Nom>.metal.
// Repère : cm, x à droite, y VERS LE BAS, centre du couloir ; z devant la vitre du joueur (0 : son plan). Tout avance avec lui.
// En duel, la garde ou le plastron adverse renvoie la vraie balle. Dans les salles, les cibles gardent leurs propres règles.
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
    enum Sorte : int { Paru, Touche, Dur, Casse, Prise, Pare, Blesse, Lance, Gagne, Perdu, Fini } sorte;
    float x = 0, y = 0, z = 0; int genre = 0; float a = 0; int suite = 0;
};
// Rust reçoit cet état numérique et les tableaux du jeu. La fiche, la liste des événements
// du jeu, le dessin et les rappels restent du côté de l'hôte.
struct Situation {
    enum Phase : int { Rien, Arrive, Joue, Gagne, Perdu, Fini } phase = Rien;
    float temps = 0, depuis = 0, reste = 0;
    int blessures = 0, points = 0, suite = 0;
    int force = 1, aide = 0;
};
namespace detail {
// Le pas revient à l'hôte pour les seuls rappels des fiches et les annonces.
// Les boules et la trajectoire sont conservées entre deux reprises.
struct Contact { int indice = -1; float t = 2.f, n[3]{}; };
struct Trajet { Contact contact; std::uint32_t debut = 0; int cible = -1; };
struct Cycle {
    std::array<Boule,kBoules> boules;
    Boule rien;
    Vitre vitre;
    float rayon, dt;
    int nb, but, blessures, avecPas;
    Trajet trajet;
    int etape, joue, i;
    std::uint32_t debut;
    int cible, sorte, projectile, dure;
};
static_assert(kBoules == 6 && std::is_standard_layout_v<Cycle> && sizeof(Cycle) == 292);
static_assert(offsetof(Cycle, vitre) == 196 && offsetof(Cycle, rayon) == 208 &&
              offsetof(Cycle, trajet) == 232 && offsetof(Cycle, etape) == 260 &&
              offsetof(Cycle, debut) == 272 && offsetof(Cycle, dure) == 288);
extern "C" int trip_rencontre_cycle(Situation*, Cible*, Boule*, Cycle*);
}

struct Fiche;
struct Rencontre : Situation {
    const Fiche* fiche = nullptr;
    int quoi = -1, rang = 0;
    std::array<Cible, kCibles> cibles{};
    struct PointImpact {float x=0,y=0;};
    std::array<PointImpact,kCibles> impacts{};
    std::array<Boule, kBoules> avant{};  // les boules au pas précédent
    std::vector<Dit> dits;               // vidé à chaque pas
    std::uint32_t tirage = 2463534242u;
    std::array<float, 8> p{};            // à la fiche
    // Rust réécrit les n premiers événements, sans effacer 56 cases à chaque pas.
    std::array<Dit,kCibles+1> evenementsSalle{}; // le coup, puis les effets en chaîne
    int arcade = -1;
    detail::Cycle cycle{}; // Réutilisé à chaque pas de 120 Hz.
    bool duel = false;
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

// Le trajet garde le premier contact solide pendant qu'une prise ou un
// ricochet rend la main à la fiche. Les indices désignent le tableau fixe.
struct Action { int indice = -1, cible = -1; };
static_assert(std::is_standard_layout_v<Situation> && sizeof(Situation) == 36);
static_assert(offsetof(Situation, temps) == 4 && offsetof(Situation, blessures) == 16 &&
              offsetof(Situation, suite) == 24 && offsetof(Situation, aide) == 32);
static_assert(sizeof(Trajet) == 28 && offsetof(Trajet, debut) == 20 && sizeof(Action) == 8);
static_assert(sizeof(Vitre) == 12 && offsetof(Vitre, demi) == 8);
static_assert(Dit::Touche == 1 && Dit::Dur == 2 && Dit::Casse == 3 && Dit::Prise == 4 &&
              Dit::Pare == 5 && Dit::Blesse == 6 && Dit::Gagne == 8 && Dit::Perdu == 9 && Dit::Fini == 10);
static_assert(Situation::Rien == 0 && Situation::Arrive == 1 && Situation::Joue == 2 &&
              Situation::Gagne == 3 && Situation::Perdu == 4 && Situation::Fini == 5);
static_assert(kCibles == 56 && std::is_standard_layout_v<Cible> && sizeof(Cible) == 116);
static_assert(offsetof(Cible, ronde) == 40 && offsetof(Cible, vies) == 52 &&
              offsetof(Cible, mort) == 76 && offsetof(Cible, compteur) == 112);
static_assert(sizeof(Boule) == 28 && offsetof(Boule, la) == 24);
static_assert(sizeof(Contact) == 20 && offsetof(Contact, n) == 8);
extern "C" {
    void trip_cibles_guider(const Cible*, Boule*, int aide, float dt);
    int trip_rencontre_boule(Situation*, Cible*, const Boule*, Boule*, float rayon, float dt, Trajet*);
    int trip_rencontre_frapper(Situation*, Cible*, int force);
    int trip_rencontre_projectile(Situation*, Cible*, const Vitre*, std::uint32_t debut, Action*);
    int trip_rencontre_finir(Situation*, Cible*, bool gagne);
    float trip_rencontre_venue(const Situation*);
    void trip_rencontre_aider(Situation*, int aide);
    void trip_gardien_monter(int, Cible*, float*, int, std::uint32_t*);
    int trip_gardien_coup(int, Cible*, float*, std::uint32_t*, int, float, float, float,
                          const Boule*, int, bool, int*);
    int trip_gardien_pas(int, Cible*, float*, std::uint32_t*, int, float, float, float,
                         const Boule*, const Vitre*, float, int*);
}

// Le gardien conserve son modèle. Sa garde et le fond qu'il défend
// sont les deux dernières pièces, communes à toutes les sculptures.
struct CadreDefi { int id,rang;float x,y,rayon,dt; };
static_assert(sizeof(CadreDefi)==24 && offsetof(CadreDefi,dt)==20);
extern "C" void trip_defi_monter(Cible*, const CadreDefi&);
struct PasDefi { CadreDefi cadre; Vitre vitre; std::uint32_t tirage; int blessures, nb; };
static_assert(sizeof(PasDefi)==48 && offsetof(PasDefi,tirage)==36 && offsetof(PasDefi,nb)==44);
static_assert(sizeof(Rencontre::PointImpact)==8 && offsetof(Rencontre::PointImpact,y)==4);
extern "C" int trip_defi_pas(Situation*, Cible*, float*, const PasDefi&, Boule*, Boule*, Rencontre::PointImpact*, Dit*);
template<int Id> inline void pasGardien(Rencontre&, const Monde&, const Boule&, const Vitre&, float);
template<int Id> inline void monterGardien(Rencontre& r, const Monde& m) {
    trip_gardien_monter(Id, r.cibles.data(), r.p.data(), r.rang, &r.tirage);
    // La vague d'envahisseurs utilise aussi ce constructeur, mais elle
    // appartient aux huit salles et garde sa propre règle de collision.
    if(r.fiche && r.fiche->salle){
        if constexpr(Id==13) if(r.fiche->pas==pasGardien<Id> && !r.fiche->coup) r.arcade=Id;
        return;
    }
    r.duel=true;
    r.p={};
    trip_defi_monter(r.cibles.data(),{Id,r.rang,m.X,m.Y,m.rayon,0.f});
}
template<int Id> inline void pasGardien(Rencontre& r, const Monde& m, const Boule& b, const Vitre& v, float dt) {
    int tirs[2]{};
    const int n = trip_gardien_pas(Id, r.cibles.data(), r.p.data(), &r.tirage, r.rang, r.depuis,
                                    m.X, m.Y, &b, &v, dt, tirs);
    for (int i = 0; i < n; ++i) r.dire(Dit::Lance, r.cibles[tirs[i]]);
}

template<int Id> inline void coupGardien(Rencontre& r, const Monde& m, Cible& c, Boule& b, bool morte) {
    int tirs[2]{};
    const int indice = int(&c - r.cibles.data());
    const int n = trip_gardien_coup(Id, r.cibles.data(), r.p.data(), &r.tirage, r.rang, r.depuis,
                                     m.X, m.Y, &b, indice, morte, tirs);
    for (int i = 0; i < n; ++i) r.dire(Dit::Lance, r.cibles[tirs[i]]);
}

// Pour chaque salle l’hôte transmet les dimensions et la cible du coup.
// Les explosions en chaîne sont rendues au jeu dans leur ordre d’origine.
struct CadreSalle {
    int numero, rang;
    float mx, my, rayon;
    Vitre vitre;
    float dt;
    int indice, morte;
};
static_assert(sizeof(CadreSalle) == 44 && offsetof(CadreSalle, vitre) == 20 && offsetof(CadreSalle, indice) == 36);
static_assert(sizeof(Dit) == 28 && offsetof(Dit, genre) == 16 && offsetof(Dit, suite) == 24 && Dit::Lance == 7);
extern "C" int trip_salle(Situation*, Cible*, float*, std::uint32_t*, const CadreSalle*, Boule*, Dit*);
inline void salle(Rencontre& r, const CadreSalle& cadre, Boule& b) {
    auto& dits = r.evenementsSalle;
    const int n = trip_salle(&r,r.cibles.data(),r.p.data(),&r.tirage,&cadre,&b,dits.data());
    if(n>0) r.dits.insert(r.dits.end(),dits.begin(),dits.begin()+n);
}
struct Lot { int nombre, fini; };
static_assert(sizeof(Lot)==8 && offsetof(Lot,fini)==4);
extern "C" Lot trip_arcade_pas(Situation*, Cible*, float*, std::uint32_t*, const CadreSalle&,
                               Boule*, Cycle*, Rencontre::PointImpact*, Dit*);
template<int Id> inline void pasSalle(Rencontre&, const Monde&, const Boule&, const Vitre&, float);
template<int Id> inline void coupSalle(Rencontre&, const Monde&, Cible&, Boule&, bool);
template<int Id> inline void monterSalle(Rencontre& r, const Monde& m) {
    // Une fiche personnalisée conserve ses rappels.
    if(r.fiche && r.fiche->pas==pasSalle<Id> && r.fiche->coup==coupSalle<Id>) r.arcade=Id;
    Boule rien{};
    salle(r,{Id,r.rang,m.X,m.Y,m.rayon,{},0,-2,0},rien);
}
template<int Id> inline void pasSalle(Rencontre& r, const Monde& m, const Boule& b, const Vitre& v, float dt) {
    Boule vue=b;
    salle(r,{Id,r.rang,m.X,m.Y,m.rayon,v,dt,-1,0},vue);
}
template<int Id> inline void coupSalle(Rencontre& r, const Monde& m, Cible& c, Boule& b, bool morte) {
    const int indice=int(&c-r.cibles.data());
    salle(r,{Id,r.rang,m.X,m.Y,m.rayon,{},0,indice,int(morte)},b);
}

inline void signaler(Rencontre& r, const Monde& m, Cible& c, Boule& b, int sorte) {
    r.dire(Dit::Sorte(sorte), c);
    if (r.fiche->coup) r.fiche->coup(r, m, c, b, sorte == Dit::Casse || sorte == Dit::Prise);
}
}

inline void frapper(Rencontre& r, const Monde& m, Cible& c, Boule& b, int force) {
    const int sorte = detail::trip_rencontre_frapper(&r, &c, force);
    detail::signaler(r, m, c, b, sorte);
}

inline void commencer(Rencontre& r, int quoi, const Fiche& f, int rang, std::uint32_t graine, const Monde& m) {
    r = {}; r.quoi = quoi; r.fiche = &f; r.rang = std::max(0, rang); r.tirage = graine ? graine : 2463534242u;
    r.phase = Rencontre::Arrive; r.reste = f.duree; f.monter(r, m); r.dits.push_back({Dit::Paru});
}
inline void aider(Rencontre& r, int aide) { detail::trip_rencontre_aider(&r, aide); }
inline float venue(const Rencontre& r) { return detail::trip_rencontre_venue(&r); }
inline void finir(Rencontre& r, bool gagne) {
    const int sorte = detail::trip_rencontre_finir(&r, r.cibles.data(), gagne);
    if (sorte >= 0) r.dits.push_back({Dit::Sorte(sorte)});
}

// Duels et salles renvoient les événements dans leur ordre d'apparition.
// Seules les fiches personnalisées interrompent le pas pour un rappel C++.
inline void avancer(Rencontre& r, const Monde& m, const Vitre& v, Boule* b, int nb, float dt) {
    r.dits.clear();
    if (!r.active()) return;
    nb = b ? std::clamp(nb, 0, kBoules) : 0;
    auto& t = r.cycle;
    if (nb == 1) t.boules[0] = b[0];
    else if (nb > 1) std::copy_n(b, nb, t.boules.begin());
    if (!r.duel) {
        t.etape = 0;
        t.rien = {};
        t.vitre = v;
        t.rayon = m.rayon;
        t.dt = dt;
        t.nb = nb;
        t.but = r.fiche->but;
        t.blessures = r.fiche->blessures;
        t.avecPas = r.fiche->pas != nullptr;
    }
    enum { Termine, Pas, Signal, Annonce, Transition };
    auto* dits = r.evenementsSalle.data();
    if (r.duel) {
        const detail::PasDefi pas{{r.quoi,r.rang,m.X,m.Y,m.rayon,dt},v,r.tirage,r.fiche->blessures,nb};
        const int n = detail::trip_defi_pas(&r,r.cibles.data(),r.p.data(),pas,r.avant.data(),
                                           t.boules.data(),r.impacts.data(),dits);
        if(n) r.dits.insert(r.dits.end(),dits,dits+n);
    } else if (r.arcade >= 0) {
        const detail::CadreSalle cadre{r.arcade,r.rang,m.X,m.Y,m.rayon,v,dt,-1,0};
        for (;;) {
            const auto lot = detail::trip_arcade_pas(&r,r.cibles.data(),r.p.data(),&r.tirage,cadre,
                                                     r.avant.data(),&t,r.impacts.data(),dits);
            if(lot.nombre) r.dits.insert(r.dits.end(),dits,dits+lot.nombre);
            if(lot.fini) break;
        }
    } else for (;;) {
        const int action = detail::trip_rencontre_cycle(&r, r.cibles.data(), r.avant.data(), &t);
        if (action == Termine) break;
        if (action == Transition) {
            r.dits.push_back({Dit::Sorte(t.sorte)});
            break;
        }
        if (action == Annonce) {
            r.dire(Dit::Sorte(t.sorte), r.cibles[t.cible]);
            continue;
        }
        auto& boule = t.i < 0 ? t.rien : t.boules[t.i];
        if (action == Pas) r.fiche->pas(r, m, boule, v, dt);
        else if (action == Signal) detail::signaler(r, m, r.cibles[t.cible], boule, t.sorte);
    }
    if (nb == 1) b[0] = t.boules[0];
    else if (nb > 1) std::copy_n(t.boules.begin(), nb, b);
}
} // namespace rencontre
