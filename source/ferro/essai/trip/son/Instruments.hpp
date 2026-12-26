// Instruments des trips : tout est calculé échantillon par échantillon dans le
// rappel de sortie, sans allocation, sans verrou, sans fichier son.
// Une voix rend un signal mono ; le moteur la place et l'envoie vers l'écho
// à bande et la réverbération à ressort.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace tripson {

constexpr float kFe = 48000.f;
constexpr float kPi = 3.14159265358979f, kTau = 2.f * kPi;

struct Stereo { float g = 0.f, d = 0.f; };

inline float lisse(float a) { a = std::clamp(a, 0.f, 1.f); return a * a * (3.f - 2.f * a); }
inline float pole(float hz) { return 1.f - std::exp(-kTau * hz / kFe); } // coefficient d'un passe-bas à un pôle
inline float chute(float secondes) { return std::exp(-1.f / (secondes * kFe)); } // facteur par échantillon
inline float hz(float demiTons) { return 110.f * std::exp2(demiTons / 12.f); } // demi-tons depuis La 110 Hz
inline float sature(float x) { return x / (1.f + std::abs(x)); }

// Dent de scie sans repliement audible (correction polynomiale du saut).
inline float scie(float p, float dt) {
    float v = 2.f * p - 1.f;
    if (p < dt) { const float t = p / dt; v -= t + t - t * t - 1.f; }
    else if (p > 1.f - dt) { const float t = (p - 1.f) / dt; v -= t * t + t + t + 1.f; }
    return v;
}

// Lame frappée : quelques partiels amortis, chacun une récurrence du second
// ordre. Verre pour le Prisme, bois creux pour les coups du Dub, glas pour
// Enfer : une cloche fendue, dont les partiels ne s'accordent pas.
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
        static constexpr float rapports[3][kPartiels] = {{1.f, 2.f, 2.756f, 5.404f}, {1.f, 2.f, 3.f, 4.2f}, {.5f, 1.f, 1.197f, 1.533f, 2.081f, 2.77f}};
        static constexpr float durees[3][kPartiels] = {{1.f, .62f, .42f, .20f}, {1.f, .36f, .20f, .09f}, {1.f, .85f, .62f, .44f, .34f, .20f}};
        const float gains[3][kPartiels] = {{1.f, .22f + .25f * eclat, .10f + .22f * eclat, .03f + .12f * eclat},
                                           {1.f, .38f * (.4f + eclat), .16f * (.3f + eclat), .07f * eclat},
                                           {.55f, 1.f, .62f, .30f + .15f * eclat, .16f + .34f * eclat, .06f + .24f * eclat}};
        n = 0;
        for (int k = 0; k < kPartiels; ++k) {
            const float fk = f * rapports[t][k];
            if (fk > .42f * kFe || gains[t][k] < 1e-4f) continue;
            const float w = kTau * fk / kFe;
            const float r = std::exp(-6.91f / (std::max(.02f, extinction * durees[t][k]) * kFe));
            p[size_t(n++)] = {0.f, -std::sin(w) / r, 2.f * r * std::cos(w), -r * r, force * gains[t][k]};
        }
        const float a = std::clamp(pan, -1.f, 1.f);
        pG = std::sqrt(.5f * (1.f - a)); pD = std::sqrt(.5f * (1.f + a));
        retard = attente; age = 0; duree = std::max(480, int(extinction * kFe));
        echo = versEcho; ressort = versRessort; crypte = 0.f; actif = n > 0;
    }
    float pas() {
        if (retard > 0) { --retard; return 0.f; }
        float s = 0.f;
        for (int k = 0; k < n; ++k) {
            auto& q = p[size_t(k)];
            const float y = q.a1 * q.y1 + q.a2 * q.y2;
            q.y2 = q.y1; q.y1 = y; s += y * q.gain;
        }
        const float attaque = std::min(1.f, float(age) * (1.f / 72.f));
        const float queue = std::min(1.f, float(duree - age) * (1.f / 480.f));
        if (++age >= duree) actif = false;
        return s * attaque * queue;
    }
};

// Son tenu : une ou deux scies légèrement désaccordées, une part d'onde
// creuse, deux pôles de filtre qui glissent. Sert à la guitare en contretemps,
// à l'orgue, au mélodica, aux nappes et à l'accord de fin.
struct Recette {
    float f = 440, force = .1f, pan = 0;
    float attaque = .01f, tenue = .1f, relache = .1f; // secondes
    float coupeA = 2000, coupeB = 2000, glisse = .1f;  // Hz, Hz, secondes pour aller de A à B
    float desaccord = 0, creux = 0, vibrato = 0;
    float echo = 0, ressort = 0;
    int attente = 0;
    float hp = 0;        // passe-haut optionnel (Hz, 0 : inactif -> identique à l'original)
    float vibHz = 5.1f;  // vitesse du vibrato (Hz)
    uint8_t timbre = 0;  // 0 : original, 1 : cuivre chaud (attaque soufflée, saturation douce)
};
struct Tenue {
    bool actif = false;
    int retard = 0, age = 0, attaque = 1, tenue = 0, relache = 1, glisse = 1;
    float pas1 = 0, pas2 = 0, ph1 = 0, ph2 = .37f, creux = 0, vibrato = 0, phV = 0, vibPas = 5.1f / kFe;
    float force = 0, pG = 0, pD = 0, echo = 0, ressort = 0, crypte = 0;
    float aA = 0, aB = 0, l1 = 0, l2 = 0, aHp = 0, hpE = 0;
    uint8_t timbre = 0;
    uint32_t s = 0x51A7BEEFu;

    void lancer(const Recette& r) {
        actif = true; retard = r.attente; age = 0;
        attaque = std::max(1, int(r.attaque * kFe)); tenue = std::max(0, int(r.tenue * kFe));
        relache = std::max(1, int(r.relache * kFe)); glisse = std::max(1, int(r.glisse * kFe));
        pas1 = r.f / kFe; pas2 = r.desaccord > 0.f ? r.f * (1.f + r.desaccord) / kFe : 0.f;
        ph1 = 0.f; ph2 = .37f; creux = r.creux; vibrato = r.vibrato; phV = 0.f; vibPas = r.vibHz / kFe;
        force = r.force * (pas2 > 0.f ? .6f : 1.f);
        const float a = std::clamp(r.pan, -1.f, 1.f);
        pG = std::sqrt(.5f * (1.f - a)); pD = std::sqrt(.5f * (1.f + a));
        echo = r.echo; ressort = r.ressort; crypte = 0.f;
        aA = pole(std::min(r.coupeA, 16000.f)); aB = pole(std::min(r.coupeB, 16000.f)); l1 = l2 = 0.f;
        aHp = r.hp > 0.f ? pole(std::min(r.hp, 4000.f)) : 0.f; hpE = 0.f;
        timbre = r.timbre;
        s = uint32_t(r.f * 131.f) ^ 0x51A7BEEFu;
    }
    float pas() {
        if (retard > 0) { --retard; return 0.f; }
        float e;
        if (age < attaque) e = lisse(float(age) / float(attaque));
        else if (age < attaque + tenue) e = 1.f;
        else {
            const float r = float(age - attaque - tenue) / float(relache);
            if (r >= 1.f) { actif = false; return 0.f; }
            e = (1.f - r) * (1.f - r);
        }
        float v = 1.f;
        if (vibrato > 0.f) {
            phV += vibPas; if (phV >= 1.f) phV -= 1.f;
            v += vibrato * std::sin(kTau * phV) * std::min(1.f, float(age) * (1.f / (.22f * kFe)));
        }
        ph1 += pas1 * v; if (ph1 >= 1.f) ph1 -= 1.f;
        float x = scie(ph1, pas1);
        if (pas2 > 0.f) { ph2 += pas2 * v; if (ph2 >= 1.f) ph2 -= 1.f; x += scie(ph2, pas2); }
        if (creux > 0.f) { float q = ph1 + .5f; if (q >= 1.f) q -= 1.f; x -= creux * scie(q, pas1); }
        if (timbre == 1 && age < int(.09f * kFe)) { // léger souffle de cuivre à l'embouchure
            s ^= s << 13; s ^= s >> 17; s ^= s << 5;
            const float att = 1.f - float(age) * (1.f / (.09f * kFe));
            x += .18f * att * att * float(int32_t(s)) * (1.f / 2147483648.f);
        }
        const float a = aA + (aB - aA) * std::min(1.f, float(age) / float(glisse));
        l1 += a * (x - l1); l2 += a * (l1 - l2);
        float y = timbre == 1 ? 1.30f * sature(1.18f * l2) : l2;
        if (aHp > 0.f) { hpE += aHp * (y - hpE); y -= hpE; }
        ++age;
        return force * e * y;
    }
};

// Percussions : grosse caisse, coup de cercle, charleston, tom, coup sourd ;
// cœur (un seul des deux bruits, « ton » donne sa hauteur), grand tambour de peau,
// et timbres roots/nyabinghi (Timbale, CercleRoots).
struct Frappe {
    enum Type : uint8_t { Rien, Caisse, Cercle, Charley, Ouvert, Tom, Sourd, Coeur, Tambour, Timbale, CercleRoots };
    Type type = Rien;
    int retard = 0, age = 0, fin = 0;
    float force = 0, pG = 0, pD = 0, echo = 0, ressort = 0, crypte = 0, ton = 0;
    float ph = 0, ph2 = 0, e1 = 1, e2 = 1, e3 = 1, k1 = 1, k2 = 1, k3 = 1, f1 = 0, f2 = 0;
    uint32_t s = 0x9E3779B9u;
    bool actif() const { return type != Rien; }

    void lancer(Type t, float f, float pan, int attente, float hauteur, float versEcho, float versRessort) {
        type = t; retard = attente; age = 0; force = f; ton = hauteur; echo = versEcho; ressort = versRessort; crypte = 0.f;
        const float a = std::clamp(pan, -1.f, 1.f);
        pG = std::sqrt(.5f * (1.f - a)); pD = std::sqrt(.5f * (1.f + a));
        ph = ph2 = f1 = f2 = 0.f; e1 = e2 = e3 = 1.f; k1 = k2 = k3 = 1.f;
        switch (t) {
            case Caisse: k1 = chute(.17f); k2 = chute(.032f); k3 = chute(.004f); fin = int(.62f * kFe); break;
            case Cercle: k1 = chute(.016f); k2 = chute(.042f); k3 = chute(.018f); fin = int(.24f * kFe); break;
            case Charley: k1 = chute(.019f); fin = int(.12f * kFe); break;
            case Ouvert: k1 = chute(.095f); fin = int(.45f * kFe); break;
            case Tom: k1 = chute(.13f); k2 = chute(.035f); fin = int(.55f * kFe); break;
            case Sourd: k1 = chute(.20f); k2 = chute(.07f); k3 = chute(.085f); fin = int(1.05f * kFe); break;
            case Coeur: k1 = chute(.060f); k2 = chute(.045f); k3 = chute(.030f); fin = int(.36f * kFe); break;
            case Tambour: k1 = chute(.42f); k2 = chute(.055f); k3 = chute(.030f); fin = int(1.9f * kFe); break;
            case Timbale: k1 = chute(.14f); k2 = chute(.024f); k3 = chute(.009f); fin = int(.52f * kFe); break;
            case CercleRoots: k1 = chute(.012f); k2 = chute(.036f); k3 = chute(.011f); fin = int(.18f * kFe); break;
            default: fin = 1; break;
        }
    }
    float bruit() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return float(int32_t(s)) * (1.f / 2147483648.f); }
    float pas() {
        if (retard > 0) { --retard; return 0.f; }
        float x = 0.f;
        float attaque = std::min(1.f, float(age) * (1.f / 40.f));
        switch (type) {
            case Caisse: { // e1 : amplitude ; e2 : descente de hauteur ; e3 : clic de mailloche
                ph += (47.f + 62.f * e2) / kFe; if (ph >= 1.f) ph -= 1.f;
                f1 += .25f * (bruit() - f1);
                x = std::sin(kTau * ph) * e1 + .20f * f1 * e3;
                break;
            }
            case Cercle: {
                ph += 1710.f / kFe; if (ph >= 1.f) ph -= 1.f;
                ph2 += 452.f / kFe; if (ph2 >= 1.f) ph2 -= 1.f;
                const float b = bruit(); f1 += .55f * (b - f1); f2 += .12f * (b - f2);
                x = .55f * std::sin(kTau * ph) * e1 + .50f * std::sin(kTau * ph2) * e2 + .42f * (f1 - f2) * e3;
                break;
            }
            case Charley: case Ouvert: {
                const float b = bruit(); f1 += .62f * (b - f1);
                x = (b - f1) * e1;
                break;
            }
            case Tom: {
                ph += ton * (1.f + .45f * e2) / kFe; if (ph >= 1.f) ph -= 1.f;
                x = std::sin(kTau * ph) * e1;
                break;
            }
            case Sourd: { // coup feutré : pas d'attaque, pas d'aigu, une octave pour les petits haut-parleurs
                ph += (52.f + 34.f * e2) / kFe; if (ph >= 1.f) ph -= 1.f;
                f1 += .022f * (bruit() - f1);
                attaque = lisse(float(age) * (1.f / 620.f));
                const float s1 = std::sin(kTau * ph), c1 = std::cos(kTau * ph);
                x = (s1 + .38f * 2.f * s1 * c1) * e1 + 2.2f * f1 * e3;
                break;
            }
            case Coeur: { // sourd et rond, avec deux harmoniques pour les petits haut-parleurs
                ph += ton * (1.f + .55f * e2) / kFe; if (ph >= 1.f) ph -= 1.f;
                f1 += .030f * (bruit() - f1);
                attaque = lisse(float(age) * (1.f / 340.f));
                const float s1 = std::sin(kTau * ph), c1 = std::cos(kTau * ph);
                x = (s1 + .45f * 2.f * s1 * c1 + .16f * s1 * (3.f - 4.f * s1 * s1)) * e1 + 1.3f * f1 * e3;
                break;
            }
            case Tambour: {
                ph += ton * (1.f + .60f * e2) / kFe; if (ph >= 1.f) ph -= 1.f;
                ph2 += ton * 1.593f * (1.f + .30f * e2) / kFe; if (ph2 >= 1.f) ph2 -= 1.f;
                f1 += .10f * (bruit() - f1);
                attaque = lisse(float(age) * (1.f / 160.f));
                x = std::sin(kTau * ph) * e1 + .42f * std::sin(kTau * ph2) * e1 * e1 + 1.1f * f1 * e3;
                break;
            }
            case Timbale: { // fût métallique accordé, attaque claquante pour l'écho roots
                ph += ton * (1.f + .34f * e2) / kFe; if (ph >= 1.f) ph -= 1.f;
                ph2 += ton * 1.61f * (1.f + .18f * e2) / kFe; if (ph2 >= 1.f) ph2 -= 1.f;
                const float b = bruit(); f1 += .48f * (b - f1); f2 += .15f * (b - f2);
                x = .78f * std::sin(kTau * ph) * e1 + .30f * std::sin(kTau * ph2) * e1 * e1 + .42f * (f1 - f2) * e3;
                break;
            }
            case CercleRoots: { // coup de baguette sec sur le bord de caisse claire (cross-stick boisé)
                ph += 1960.f / kFe; if (ph >= 1.f) ph -= 1.f;
                ph2 += 590.f / kFe; if (ph2 >= 1.f) ph2 -= 1.f;
                const float b = bruit(); f1 += .65f * (b - f1); f2 += .18f * (b - f2);
                attaque = std::min(1.f, float(age) * (1.f / 20.f));
                x = .62f * std::sin(kTau * ph) * e1 + .46f * std::sin(kTau * ph2) * e2 + .52f * (f1 - f2) * e3;
                break;
            }
            default: break;
        }
        e1 *= k1; e2 *= k2; e3 *= k3;
        const float queue = std::min(1.f, float(fin - age) * (1.f / 240.f));
        if (++age >= fin) type = Rien;
        return x * force * attaque * queue;
    }
};

// Basse ronde, une seule voix : sinus et deux harmoniques pour qu'elle
// s'entende aussi sur de petits haut-parleurs. Les notes se lient sans clic.
struct Basse {
    float ph = 0, f = 55, cible = 55, env = 0, force = 0, lp = 0, lp2 = 0, declin = 1;
    int reste = 0;
    uint8_t style = 0; // 0 : cabane (original exact), 1 : roots, 2 : sound-system
    // extinction : secondes pour que la note s'éteigne d'elle-même (0 : elle tient).
    void note(float hauteur, int duree, float intensite, float extinction = 0.f, uint8_t st = 0) {
        cible = hauteur; if (env < .02f) f = hauteur;
        reste = duree; force = intensite; declin = extinction > 0.f ? chute(extinction) : 1.f;
        style = st;
    }
    float pas(float retenue) {
        if (style == 0) {
            f += (cible - f) * .0035f;
            ph += f / kFe; if (ph >= 1.f) ph -= 1.f;
            force *= declin;
            const float but = reste > 0 ? force : 0.f;
            env += (but - env) * (but > env ? .0045f : .0011f);
            if (reste > 0) --reste;
            const float s = std::sin(kTau * ph), c = std::cos(kTau * ph);
            const float x = s + .30f * (2.f * s * c) + .11f * s * (3.f - 4.f * s * s);
            lp += .055f * (1.25f * sature(x) - lp); // autour de 430 Hz : rond, sans souffle
            return env * lp * (1.f - .6f * retenue);
        }
        // Basse roots / sound-system : attaque douce, très ronde, dominante entre 45 et 110 Hz.
        f += (cible - f) * (style == 2 ? .0024f : .0028f);
        ph += f / kFe; if (ph >= 1.f) ph -= 1.f;
        force *= declin;
        const float but = reste > 0 ? force : 0.f;
        env += (but - env) * (but > env ? .0020f : .00085f);
        if (reste > 0) --reste;
        const float s = std::sin(kTau * ph), c = std::cos(kTau * ph);
        const float h2 = style == 2 ? .18f : .22f, h3 = style == 2 ? .04f : .06f;
        const float x = s + h2 * (2.f * s * c) + h3 * s * (3.f - 4.f * s * s);
        const float drv = style == 2 ? 1.48f : 1.32f, cut = style == 2 ? .028f : .036f;
        lp += cut * (drv * sature(x) - lp);
        lp2 += cut * (lp - lp2);
        const float poids = style == 2 ? 1.24f : 1.12f;
        return env * lp2 * poids * (1.f - .52f * retenue);
    }
};

} // namespace tripson
