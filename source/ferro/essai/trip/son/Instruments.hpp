// Les voix sont calculées dans ferro-arcade, instruments.rs.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace tripson {

struct Cloche;
struct Recette;
struct Tenue;
struct Frappe;
struct Basse;

extern "C" {
float ferro_instrument_lisse(float);
float ferro_instrument_pole(float);
float ferro_instrument_chute(float);
float ferro_instrument_hz(float);
float ferro_instrument_sature(float);
float ferro_instrument_scie(float, float);
void ferro_instrument_cloche_lancer(Cloche*, float, float, float, float, float, uint8_t, int, float, float);
float ferro_instrument_cloche_pas(Cloche*);
void ferro_instrument_tenue_lancer(Tenue*, const Recette*);
float ferro_instrument_tenue_pas(Tenue*);
void ferro_instrument_frappe_lancer(Frappe*, uint8_t, float, float, int, float, float, float);
float ferro_instrument_frappe_bruit(Frappe*);
float ferro_instrument_frappe_pas(Frappe*);
void ferro_instrument_basse_note(Basse*, float, int, float, float, uint8_t);
float ferro_instrument_basse_pas(Basse*, float);
}

constexpr float kFe = 48000.f;
constexpr float kPi = 3.14159265358979f, kTau = 2.f * kPi;

struct Stereo { float g = 0.f, d = 0.f; };

inline float lisse(float a) { return ferro_instrument_lisse(a); }
inline float pole(float hz) { return ferro_instrument_pole(hz); }
inline float chute(float secondes) { return ferro_instrument_chute(secondes); }
inline float hz(float demiTons) { return ferro_instrument_hz(demiTons); }
inline float sature(float x) { return ferro_instrument_sature(x); }
inline float scie(float p, float dt) { return ferro_instrument_scie(p, dt); }

struct Cloche {
    enum Timbre : uint8_t { Verre, Bois, Glas };
    static constexpr int kPartiels = 6;
    struct Partiel { float y1 = 0, y2 = 0, a1 = 0, a2 = 0, gain = 0; };
    std::array<Partiel, kPartiels> p{};
    int n = 0, retard = 0, age = 0, duree = 0;
    float pG = 0, pD = 0, echo = 0, ressort = 0, crypte = 0;
    bool actif = false;

    void lancer(float f, float force, float pan, float extinction, float eclat, Timbre t,
                int attente, float versEcho, float versRessort) {
        ferro_instrument_cloche_lancer(this, f, force, pan, extinction, eclat,
                                       static_cast<uint8_t>(t), attente, versEcho, versRessort);
    }
    float pas() { return ferro_instrument_cloche_pas(this); }
};

struct Recette {
    float f = 440, force = .1f, pan = 0;
    float attaque = .01f, tenue = .1f, relache = .1f;
    float coupeA = 2000, coupeB = 2000, glisse = .1f;
    float desaccord = 0, creux = 0, vibrato = 0;
    float echo = 0, ressort = 0;
    int attente = 0;
    float hp = 0;
    float vibHz = 5.1f;
    uint8_t timbre = 0;
};

struct Tenue {
    bool actif = false;
    int retard = 0, age = 0, attaque = 1, tenue = 0, relache = 1, glisse = 1;
    float pas1 = 0, pas2 = 0, ph1 = 0, ph2 = .37f, creux = 0, vibrato = 0, phV = 0, vibPas = 5.1f / kFe;
    float force = 0, pG = 0, pD = 0, echo = 0, ressort = 0, crypte = 0;
    float aA = 0, aB = 0, l1 = 0, l2 = 0, aHp = 0, hpE = 0;
    uint8_t timbre = 0;
    uint32_t s = 0x51A7BEEFu;

    void lancer(const Recette& r) { ferro_instrument_tenue_lancer(this, &r); }
    float pas() { return ferro_instrument_tenue_pas(this); }
};

struct Frappe {
    enum Type : uint8_t { Rien, Caisse, Cercle, Charley, Ouvert, Tom, Sourd, Coeur, Tambour, Timbale, CercleRoots };
    Type type = Rien;
    int retard = 0, age = 0, fin = 0;
    float force = 0, pG = 0, pD = 0, echo = 0, ressort = 0, crypte = 0, ton = 0;
    float ph = 0, ph2 = 0, e1 = 1, e2 = 1, e3 = 1, k1 = 1, k2 = 1, k3 = 1, f1 = 0, f2 = 0;
    uint32_t s = 0x9E3779B9u;

    bool actif() const { return type != Rien; }

    void lancer(Type t, float f, float pan, int attente, float hauteur, float versEcho, float versRessort) {
        ferro_instrument_frappe_lancer(this, static_cast<uint8_t>(t), f, pan, attente, hauteur, versEcho, versRessort);
    }
    float bruit() { return ferro_instrument_frappe_bruit(this); }
    float pas() { return ferro_instrument_frappe_pas(this); }
};

struct Basse {
    float ph = 0, f = 55, cible = 55, env = 0, force = 0, lp = 0, lp2 = 0, declin = 1;
    int reste = 0;
    uint8_t style = 0;

    void note(float hauteur, int duree, float intensite, float extinction = 0.f, uint8_t st = 0) {
        ferro_instrument_basse_note(this, hauteur, duree, intensite, extinction, st);
    }
    float pas(float retenue) { return ferro_instrument_basse_pas(this, retenue); }
};

static_assert(sizeof(Stereo) == 8);
static_assert(alignof(Stereo) == 4);
static_assert(offsetof(Stereo, g) == 0);
static_assert(offsetof(Stereo, d) == 4);
static_assert(sizeof(Cloche::Partiel) == 20);
static_assert(alignof(Cloche::Partiel) == 4);
static_assert(offsetof(Cloche::Partiel, y1) == 0);
static_assert(offsetof(Cloche::Partiel, y2) == 4);
static_assert(offsetof(Cloche::Partiel, a1) == 8);
static_assert(offsetof(Cloche::Partiel, a2) == 12);
static_assert(offsetof(Cloche::Partiel, gain) == 16);
static_assert(sizeof(Cloche) == 160);
static_assert(alignof(Cloche) == 4);
static_assert(offsetof(Cloche, p) == 0);
static_assert(offsetof(Cloche, n) == 120);
static_assert(offsetof(Cloche, retard) == 124);
static_assert(offsetof(Cloche, age) == 128);
static_assert(offsetof(Cloche, duree) == 132);
static_assert(offsetof(Cloche, pG) == 136);
static_assert(offsetof(Cloche, pD) == 140);
static_assert(offsetof(Cloche, echo) == 144);
static_assert(offsetof(Cloche, ressort) == 148);
static_assert(offsetof(Cloche, crypte) == 152);
static_assert(offsetof(Cloche, actif) == 156);
static_assert(sizeof(Recette) == 72);
static_assert(alignof(Recette) == 4);
static_assert(offsetof(Recette, f) == 0);
static_assert(offsetof(Recette, force) == 4);
static_assert(offsetof(Recette, pan) == 8);
static_assert(offsetof(Recette, attaque) == 12);
static_assert(offsetof(Recette, tenue) == 16);
static_assert(offsetof(Recette, relache) == 20);
static_assert(offsetof(Recette, coupeA) == 24);
static_assert(offsetof(Recette, coupeB) == 28);
static_assert(offsetof(Recette, glisse) == 32);
static_assert(offsetof(Recette, desaccord) == 36);
static_assert(offsetof(Recette, creux) == 40);
static_assert(offsetof(Recette, vibrato) == 44);
static_assert(offsetof(Recette, echo) == 48);
static_assert(offsetof(Recette, ressort) == 52);
static_assert(offsetof(Recette, attente) == 56);
static_assert(offsetof(Recette, hp) == 60);
static_assert(offsetof(Recette, vibHz) == 64);
static_assert(offsetof(Recette, timbre) == 68);
static_assert(sizeof(Tenue) == 116);
static_assert(alignof(Tenue) == 4);
static_assert(offsetof(Tenue, actif) == 0);
static_assert(offsetof(Tenue, retard) == 4);
static_assert(offsetof(Tenue, age) == 8);
static_assert(offsetof(Tenue, attaque) == 12);
static_assert(offsetof(Tenue, tenue) == 16);
static_assert(offsetof(Tenue, relache) == 20);
static_assert(offsetof(Tenue, glisse) == 24);
static_assert(offsetof(Tenue, pas1) == 28);
static_assert(offsetof(Tenue, pas2) == 32);
static_assert(offsetof(Tenue, ph1) == 36);
static_assert(offsetof(Tenue, ph2) == 40);
static_assert(offsetof(Tenue, creux) == 44);
static_assert(offsetof(Tenue, vibrato) == 48);
static_assert(offsetof(Tenue, phV) == 52);
static_assert(offsetof(Tenue, vibPas) == 56);
static_assert(offsetof(Tenue, force) == 60);
static_assert(offsetof(Tenue, pG) == 64);
static_assert(offsetof(Tenue, pD) == 68);
static_assert(offsetof(Tenue, echo) == 72);
static_assert(offsetof(Tenue, ressort) == 76);
static_assert(offsetof(Tenue, crypte) == 80);
static_assert(offsetof(Tenue, aA) == 84);
static_assert(offsetof(Tenue, aB) == 88);
static_assert(offsetof(Tenue, l1) == 92);
static_assert(offsetof(Tenue, l2) == 96);
static_assert(offsetof(Tenue, aHp) == 100);
static_assert(offsetof(Tenue, hpE) == 104);
static_assert(offsetof(Tenue, timbre) == 108);
static_assert(offsetof(Tenue, s) == 112);
static_assert(sizeof(Frappe) == 88);
static_assert(alignof(Frappe) == 4);
static_assert(offsetof(Frappe, type) == 0);
static_assert(offsetof(Frappe, retard) == 4);
static_assert(offsetof(Frappe, age) == 8);
static_assert(offsetof(Frappe, fin) == 12);
static_assert(offsetof(Frappe, force) == 16);
static_assert(offsetof(Frappe, pG) == 20);
static_assert(offsetof(Frappe, pD) == 24);
static_assert(offsetof(Frappe, echo) == 28);
static_assert(offsetof(Frappe, ressort) == 32);
static_assert(offsetof(Frappe, crypte) == 36);
static_assert(offsetof(Frappe, ton) == 40);
static_assert(offsetof(Frappe, ph) == 44);
static_assert(offsetof(Frappe, ph2) == 48);
static_assert(offsetof(Frappe, e1) == 52);
static_assert(offsetof(Frappe, e2) == 56);
static_assert(offsetof(Frappe, e3) == 60);
static_assert(offsetof(Frappe, k1) == 64);
static_assert(offsetof(Frappe, k2) == 68);
static_assert(offsetof(Frappe, k3) == 72);
static_assert(offsetof(Frappe, f1) == 76);
static_assert(offsetof(Frappe, f2) == 80);
static_assert(offsetof(Frappe, s) == 84);
static_assert(sizeof(Basse) == 40);
static_assert(alignof(Basse) == 4);
static_assert(offsetof(Basse, ph) == 0);
static_assert(offsetof(Basse, f) == 4);
static_assert(offsetof(Basse, cible) == 8);
static_assert(offsetof(Basse, env) == 12);
static_assert(offsetof(Basse, force) == 16);
static_assert(offsetof(Basse, lp) == 20);
static_assert(offsetof(Basse, lp2) == 24);
static_assert(offsetof(Basse, declin) == 28);
static_assert(offsetof(Basse, reste) == 32);
static_assert(offsetof(Basse, style) == 36);

} // namespace tripson
