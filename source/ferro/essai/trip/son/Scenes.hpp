// Ce qui s'entend autour des trips : les petits sons qui glissent (coups,
// trouvailles, sirène), la borne des salles d'arcade (deux carrés, un triangle,
// du bruit, comme les puces de l'époque), et chez lui, la nuit et au petit jour.
// Tout est calculé échantillon par échantillon ; toutes les mélodies sont à nous.
#pragma once
#include "Astral.hpp"
#include "Partitions.hpp"
#include <climits>

namespace tripson {

// Un son court dont la hauteur glisse de A à B. arpege : trois notes qui se relaient à toute vitesse.
struct Bip {
    enum Onde : uint8_t { Carre, Quart, Fin, Triangle, Sinus, Grain };
    struct Note {
        Onde onde = Sinus; float a = 440, b = 440;   // Hz ; Grain : la finesse du bruit
        float force = .1f, pan = 0, duree = .1f, attaque = .002f, courbe = 1.6f; // courbe : petite, il tient ; grande, il claque
        float attente = 0, echo = 0, crypte = 0;     // attente en secondes
        float lfo = 0, prof = 0;                     // battements par seconde, demi-tons
        float arp1 = 0, arp2 = 0;                    // demi-tons au-dessus ; 0 : pas d'arpège
    };
    bool actif = false; Note n{}; Hasard h{};
    int retard = 0, age = 0, duree = 1, attaque = 1; float ph = 0, dt = 0, phL = 0, pG = 0, pD = 0, tenu = 0, amp = 1;
    void lancer(const Note& x, uint32_t graine = 1) {
        n = x; actif = true; retard = int(x.attente * kFe); age = 0; duree = std::max(32, int(x.duree * kFe)); attaque = std::max(24, int(x.attaque * kFe));
        ph = phL = 0.f; h.s = graine * 2654435761u | 1u; tenu = h.pas(); amp = 1.f;
        const float p = std::clamp(x.pan, -1.f, 1.f); pG = std::sqrt(.5f * (1.f - p)); pD = std::sqrt(.5f * (1.f + p));
    }
    float pas() {
        if (retard > 0) { --retard; return 0.f; }
        if ((age & 15) == 0) {
            const float u = float(age) / float(duree);
            float f = n.a * std::pow(n.b / n.a, u);
            if (n.prof > 0.f) { phL += 16.f * n.lfo / kFe; phL -= std::floor(phL); f *= std::exp2(n.prof * std::sin(kTau * phL) / 12.f); }
            if (n.arp1 > 0.f) { const int k = (age / 880) % 3; if (k) f *= std::exp2((k == 1 ? n.arp1 : n.arp2) / 12.f); }
            dt = std::min(f / kFe, .45f); amp = std::pow(1.f - u, n.courbe);
        }
        ph += dt; bool tour = false; if (ph >= 1.f) { ph -= 1.f; tour = true; }
        float x = 0.f;
        const auto carre = [&](float part) { float q = ph + part; if (q >= 1.f) q -= 1.f; return scie(ph, dt) - scie(q, dt); };
        switch (n.onde) {
            case Carre: x = .5f * carre(.5f); break;
            case Quart: x = .58f * carre(.75f); break;
            case Fin: x = .70f * carre(.875f); break;
            case Triangle: { const float t = 1.f - 4.f * std::abs(ph - .5f); x = std::round(t * 7.5f) * (1.f / 7.5f); break; } // en escalier, comme sur la puce
            case Sinus: x = std::sin(kTau * ph); break;
            case Grain: if (tour) tenu = h.pas(); x = .8f * tenu; break;
        }
        const float e = std::min(1.f, float(age) / float(attaque)) * amp * std::min(1.f, float(duree - age) * (1.f / 48.f));
        if (++age >= duree) actif = false;
        return x * e * n.force;
    }
};
template <size_t N> struct Bips {
    std::array<Bip, N> v{}; uint32_t compte = 1;
    void lancer(const Bip::Note& n) {
        Bip* ou = &v[0];
        for (auto& b : v) { if (!b.actif) { ou = &b; break; } if (b.age > ou->age) ou = &b; }
        ou->lancer(n, ++compte);
    }
    void vider() { for (auto& b : v) b.actif = false; }
    Stereo pas(float& versEcho, float& versCrypte) {
        Stereo s{};
        for (auto& b : v) if (b.actif) { const float x = b.pas(); s.g += x * b.pG; s.d += x * b.pD; versEcho += x * b.n.echo; versCrypte += x * b.n.crypte; }
        return s;
    }
};

// ------------------------------------------------------------- la borne
// Quatre mesures par salle. Un signe par double croche : 0-9 puis a-f, un degré
// de la gamme ; z y x w v, un degré en dessous ; « . » : la note tient ; « - » : rien.
// Basse : 0 la fondamentale de l'accord, 3 la tierce, 5 la quinte, 8 l'octave.
// Tambours : k grosse caisse, s caisse claire, h charleston, t tom, c cymbale.
struct MusiqueSalle {
    int8_t racine; int8_t gamme[7]; int8_t accords[4];
    const char* chant[4]; const char* reponse[4]; // la réponse peut manquer : l'arpège joue alors l'accord
    const char* basse; const char* tambours[2]; Bip::Onde onde;
};
inline constexpr MusiqueSalle kSalles[8] = {
    // Les briques : claire et têtue.
    {15, {0, 2, 4, 5, 7, 9, 11}, {0, 5, 3, 4},
     {"4.42..0.2..4..5.", "7.75..4.2..4..2.", "5.53..5.7..9..8.", "8.86..4.6.8.7.6."}, {},
     "0.0.8.0.0.0.8.5.", {"k-h-s-h-k-hks-h-", "k-h-s-h-k-hks-ss"}, Bip::Quart},
    // L'automate : ça groove, avec des trous.
    {12, {0, 2, 3, 5, 7, 9, 10}, {0, 3, 0, 6},
     {"0..0-.2.0.-4..3.", "5..5-.4.3.-1..-.", "0..0-.2.4.-7..6.", "6..4-.3.1.-z..-."}, {},
     "0--08-0-5-0-8-5-", {"k-h-s-hkk-h-s-hh", "k-h-s-hkk-hks-hc"}, Bip::Carre},
    // Les barils : la grue qui boite.
    {12, {0, 2, 3, 5, 7, 8, 10}, {0, 0, 5, 4},
     {"0-2-4-2-5-4-2---", "0-2-4-2-7-5-4---", "5-7-9-7-5-4-2-4-", "1-4-6-8-6-4-1---"}, {},
     "0---5---0---5---", {"k--tk---s--t----", "k--tk---s--ttt--"}, Bip::Quart},
    // Les envahisseurs : elle marche vers toi.
    {7, {0, 1, 3, 5, 7, 8, 10}, {0, 1, 0, 6},
     {"0.0.-.0.1.1.-.0.", "0.0.-.0.3.1.-.z.", "4.4.-.4.5.5.-.4.", "3.1.0.-.z.-.0.-."}, {"7---------8-----", "7---------a-9---", "b---------c-----", "a-8-7-----------"},
     "0.0.0.0.0.0.0.0.", {"k---k---k---k-s-", "k---k---k-k-kss-"}, Bip::Carre},
    // Le labyrinthe : on court, on tourne, on court.
    {17, {0, 2, 3, 5, 7, 8, 10}, {0, 0, 3, 4},
     {"0-2-4-3-2-4-7-4-", "0-2-4-3-2-1-z-1-", "3-5-7-5-3-5-a-7-", "4-6-8-6-7-6-4-1-"}, {},
     "0-5-0-5-0-5-0-5-", {"k-h-k-h-k-h-k-hh", "k-h-k-h-k-h-kshs"}, Bip::Fin},
    // Les plateformes : à cloche-pied, contente.
    {20, {0, 2, 4, 5, 7, 9, 11}, {0, 5, 1, 4},
     {"4..2.4..7..5.4.-", "5..3.5..7..9.7.-", "8..5.3..1..3.5.-", "4..6.8..b..a.8.-"}, {},
     "0--0--5-0--0--5-", {"k--hs--hk--hs--h", "k--hs--hk-khs-sh"}, Bip::Quart},
    // Les boucles : à fond, tout droit.
    {12, {0, 2, 3, 5, 7, 8, 10}, {0, 5, 2, 6},
     {"0.247.4.2.4.7.9.", "5.79c.9.7.9.5.7.", "2.469.6.4.6.9.b.", "6.8ad.a.8.a.8.6."}, {},
     "0.8.0.8.0.8.0.85", {"k-h-s-h-k-k-s-hh", "k-h-s-h-k-kks-ss"}, Bip::Carre},
    // Le ping-pong : deux voix qui se renvoient la note.
    {12, {0, 3, 5, 7, 10, 12, 15}, {0, 0, 3, 3},
     {"0-------4-------", "0-------6-------", "1-------3-------", "1-------0-------"}, {"----2-------3---", "----4-------3---", "----2-------5---", "----4-------2---"},
     "0-------0-----0-", {"k-------k-------", "k---h---k---h-h-"}, Bip::Carre}};

struct Borne {
    static constexpr int kEcho = 16384;
    Bips<18> voix{}; Bip::Note reserve{};
    std::array<float, kEcho> ligne{}; int ici = 0; float retour = 0;
    float gain = 0, l1 = 0, l2 = 0, ld1 = 0, ld2 = 0; int salle = -1, depart = INT_MIN; int suite = 0; unsigned dernier = 0, n = 0;
    void vider() { voix.vider(); ligne.fill(0.f); retour = 0; gain = 0; l1 = l2 = ld1 = ld2 = 0; salle = -1; depart = INT_MIN; suite = 0; }
    static int degre(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 't' && c <= 'z' ? c - 'z' - 1 : INT_MIN; }
    static float demiTons(const MusiqueSalle& m, int d) {
        const int o = d >= 0 ? d / 7 : -((6 - d) / 7), k = d - 7 * o;
        return float(m.racine + m.gamme[k] + (m.gamme[6] > 11 ? 24 : 12) * o); // la gamme du ping-pong couvre deux octaves
    }
    static int longueur(const char* s, int c) { int n = 1; while (c + n < 16 && s[c + n] == '.') ++n; return n; }
    void cas(int mesure, int c, int dc, float part) { // une double croche
        if (salle < 0) return;
        if (depart == INT_MIN) depart = mesure;
        const auto& m = kSalles[salle & 7]; const int b = (mesure - depart) & 3, acc = m.accords[b]; const float s = float(dc) / kFe;
        const bool tour = ((mesure - depart) >> 2) & 1;
        if (const int d = degre(m.chant[b][c]); d != INT_MIN) {
            const float f = hz(demiTons(m, d) + 12.f), du = float(longueur(m.chant[b], c)) * s;
            voix.lancer({.onde = m.onde, .a = f, .b = f, .force = .150f, .pan = salle == 7 ? -.6f : -.12f, .duree = std::max(.09f, du * .96f), .courbe = .55f, .echo = .34f, .lfo = 5.6f, .prof = du > .3f ? .16f : 0.f});
            if (tour && part > .5f) voix.lancer({.onde = Bip::Fin, .a = 2.f * f, .b = 2.f * f, .force = .040f, .pan = .4f, .duree = std::max(.07f, du * .6f), .courbe = 1.2f}); // la fin approche : l'octave la double
        }
        if (m.reponse[0]) {
            if (const int d = degre(m.reponse[b][c]); d != INT_MIN) { const float f = hz(demiTons(m, d) + 12.f); voix.lancer({.onde = Bip::Quart, .a = f, .b = f, .force = .11f, .pan = .6f, .duree = 2.6f * s, .courbe = 1.1f, .echo = .30f}); }
        }
        if ((!m.reponse[0] || part > .4f) && !(c & (part > .3f ? 1 : 3))) { // l'accord, en arpège serré
            const float a = demiTons(m, acc), f = hz(a);
            voix.lancer({.onde = Bip::Fin, .a = f, .b = f, .force = .052f, .pan = .38f, .duree = 1.7f * s, .courbe = 1.4f, .arp1 = demiTons(m, acc + 2) - a, .arp2 = demiTons(m, acc + 4) - a});
        }
        if (const char k = m.basse[c]; k != '-' && k != '.') {
            const float a = demiTons(m, acc) - 12.f - (demiTons(m, acc) > 20.f ? 12.f : 0.f), f = hz(a + (k == '8' ? 12.f : k == '5' ? demiTons(m, acc + 4) - demiTons(m, acc) : k == '3' ? demiTons(m, acc + 2) - demiTons(m, acc) : 0.f));
            voix.lancer({.onde = Bip::Triangle, .a = f, .b = f, .force = .250f, .duree = float(std::max(2, longueur(m.basse, c))) * s * .92f, .courbe = .35f});
        }
        switch (m.tambours[((mesure - depart) & 3) == 3][c]) {
            case 'k': voix.lancer({.onde = Bip::Triangle, .a = 190.f, .b = 42.f, .force = .34f, .duree = .13f, .courbe = 1.1f}); break;
            case 's': voix.lancer({.onde = Bip::Grain, .a = 11000.f, .b = 6000.f, .force = .115f, .pan = .08f, .duree = .13f, .courbe = 2.2f}); voix.lancer({.onde = Bip::Triangle, .a = 260.f, .b = 130.f, .force = .12f, .duree = .06f}); break;
            case 'h': voix.lancer({.onde = Bip::Grain, .a = 21000.f, .b = 21000.f, .force = .040f, .pan = .25f, .duree = .035f, .courbe = 2.f}); break;
            case 't': voix.lancer({.onde = Bip::Triangle, .a = 230.f - 9.f * float(c), .b = 74.f, .force = .24f, .pan = -.3f + .04f * float(c), .duree = .15f, .courbe = 1.2f}); break;
            case 'c': voix.lancer({.onde = Bip::Grain, .a = 16000.f, .b = 5200.f, .force = .085f, .pan = -.2f, .duree = .55f, .courbe = 2.4f}); break;
            default: break;
        }
    }
    void suiteDe(Bip::Onde o, const float* notes, int n, float ecart, float duree, float force, float pan = 0.f) {
        for (int k = 0; k < n; ++k) voix.lancer({.onde = o, .a = hz(notes[k]), .b = hz(notes[k]), .force = force, .pan = pan, .duree = k == n - 1 ? 2.6f * duree : duree, .courbe = k == n - 1 ? 1.1f : .6f, .attente = ecart * float(k), .echo = .3f});
    }
    void coup(float x, float y) { // la balle sur la raquette
        const float f = hz(24.f + 7.f * std::floor(1.5f - 1.5f * y)); voix.lancer({.onde = Bip::Carre, .a = f, .b = f, .force = .13f, .pan = .5f * x, .duree = .055f, .courbe = .4f});
    }
    void fait(int sorte, float x, float y, unsigned horloge) {
        const float p = .6f * x; (void)y;
        switch (sorte) {
            case 0: { static constexpr float n[6] = {12, 19, 24, 27, 31, 36}; suiteDe(Bip::Quart, n, 6, .062f, .07f, .15f); voix.lancer({.onde = Bip::Triangle, .a = 55.f, .b = 440.f, .force = .20f, .duree = .5f, .courbe = .5f}); break; }
            case 1: case 3: case 4: { // touché, cassé, pris : chaque coup de la série monte d'un cran
                suite = horloge - dernier < unsigned(1.6f * kFe) ? std::min(suite + 1, 9) : 0; dernier = horloge;
                static constexpr int8_t monte[10] = {0, 3, 5, 7, 10, 12, 15, 17, 19, 24}; const float n = 27.f + float(monte[suite]);
                voix.lancer({.onde = Bip::Carre, .a = hz(n), .b = hz(n), .force = .12f, .pan = p, .duree = .07f, .courbe = .5f});
                voix.lancer({.onde = Bip::Carre, .a = hz(n + (sorte == 4 ? 7.f : 12.f)), .b = hz(n + (sorte == 4 ? 7.f : 12.f)), .force = .12f, .pan = p, .duree = .10f, .courbe = 1.f, .attente = .05f, .echo = .25f});
                if (sorte == 3) voix.lancer({.onde = Bip::Grain, .a = 9000.f, .b = 1500.f, .force = .11f, .pan = p, .duree = .16f, .courbe = 1.8f});
                break; }
            case 2: voix.lancer({.onde = Bip::Quart, .a = hz(39.f), .b = hz(39.f), .force = .075f, .pan = p, .duree = .035f}); break;
            case 5: voix.lancer({.onde = Bip::Carre, .a = hz(19.f), .b = hz(31.f), .force = .12f, .pan = p, .duree = .09f, .courbe = .8f}); break;
            case 6: voix.lancer({.onde = Bip::Quart, .a = 330.f, .b = 62.f, .force = .19f, .pan = p, .duree = .42f, .courbe = .7f, .lfo = 23.f, .prof = 2.f}); voix.lancer({.onde = Bip::Grain, .a = 3000.f, .b = 500.f, .force = .12f, .duree = .30f}); break;
            case 7: voix.lancer({.onde = Bip::Fin, .a = 1500.f, .b = 380.f, .force = .045f, .pan = p, .duree = .13f, .courbe = 1.2f}); break;
            case 8: { static constexpr float n[8] = {15, 19, 22, 27, 22, 27, 31, 39}; suiteDe(Bip::Quart, n, 8, .085f, .10f, .17f, -.2f); static constexpr float g[8] = {3, 7, 10, 15, 10, 15, 19, 27}; suiteDe(Bip::Triangle, g, 8, .085f, .10f, .24f, .1f); break; }
            case 9: { static constexpr float n[5] = {24, 22, 19, 15, 12}; suiteDe(Bip::Quart, n, 5, .15f, .16f, .15f); break; }
            default: voix.lancer({.onde = Bip::Triangle, .a = 660.f, .b = 40.f, .force = .20f, .duree = .5f, .courbe = .8f}); break; // on éteint
        }
    }
    Stereo pas(bool allumee, int total) {
        gain += std::clamp((allumee ? 1.f : 0.f) - gain, -1.f / (.5f * kFe), 1.f / (.25f * kFe));
        if (gain <= 0.f) { if (salle >= 0) vider(); return {}; }
        float echo = 0.f, crypte = 0.f; const Stereo s = voix.pas(echo, crypte);
        const int retard = std::clamp(total * 3 / 16, 1, kEcho - 1);
        const float e = ligne[size_t((ici - retard) & (kEcho - 1))]; retour += .42f * (e - retour);
        ligne[size_t(ici)] = echo + .38f * retour; ici = (ici + 1) & (kEcho - 1);
        // Un haut-parleur de borne : un peu sourd, un peu serré.
        l1 += .62f * (s.g + .35f * e - l1); l2 += .62f * (l1 - l2); ld1 += .62f * (s.d + .75f * e - ld1); ld2 += .62f * (ld1 - ld2);
        const float g = lisse(gain); return {g * 1.5f * sature(1.6f * l2), g * 1.5f * sature(1.6f * ld2)};
    }
};

// -------------------------------------------------------------- chez lui
// Un piano électrique : une note et sa lame qui tinte.
struct Piano {
    bool actif = false; int retard = 0, age = 0; float ph = 0, pm = 0, dt = 0, force = 0, e = 1, k = 1, i = 1, ki = 1, t = 1, kt = 1, pG = 0, pD = 0, crypte = 0;
    void lancer(float f, float fo, float pan, float tient, float attente, float cr) {
        actif = true; retard = int(attente * kFe); age = 0; ph = pm = 0.f; dt = f / kFe; force = fo; e = i = t = 1.f; k = chute(tient); ki = chute(.38f); kt = chute(.05f); crypte = cr;
        const float p = std::clamp(pan, -1.f, 1.f); pG = std::sqrt(.5f * (1.f - p)); pD = std::sqrt(.5f * (1.f + p));
    }
    float pas() {
        if (retard > 0) { --retard; return 0.f; }
        ph += dt; if (ph >= 1.f) ph -= 1.f; pm += 14.f * dt; if (pm >= 1.f) pm -= std::floor(pm);
        const float x = std::sin(kTau * ph + (.25f + .95f * i) * std::sin(kTau * ph)) + (dt < .03f ? .10f * t * std::sin(kTau * pm) : 0.f);
        const float y = x * e * std::min(1.f, float(age) * (1.f / 130.f)); e *= k; i *= ki; t *= kt; if (++age > 4800 && e < .0012f) actif = false;
        return y * force;
    }
};

struct Chez { // la pièce, la forêt, la plage : ce qu'on y entend quand il y est
    int scene = -1, vu = -1; bool matin = false, matinVu = false, confort = false; float temps = 0, gain = 0; // temps : l'horloge de l'image (le néon hésite avec elle)
    int age = 0, crise = -1; // depuis qu'il y est ; dans combien de temps l'air s'ouvre (négatif : jamais)
    Hasard h{0x6D2B79F5u}; std::array<Tenue, 10> nappes{}; std::array<Piano, 12> piano{}; Bips<14> bips{}; std::array<Souffle, 9> airs{}, poumons{}; std::array<Voix, 3> gorges{}, cris{};
    std::array<int, 6> dans{}; int accord = 0, fredonne = 0; bool cri = false, respire = false;
    Bosse craque, tique, buzzA, buzzB, radioA, radioB; float eC = 0, eT = 0, sC = 1, ph = 0, ronfle = 0, r1 = 0, r2 = 0, sombre1 = 0, sombre2 = 0;
    struct Grillon { float f, ph, pan; int reste, pousse; }; std::array<Grillon, 3> grillons{{{4310.f, 0, -.7f, 9000, 0}, {4720.f, 0, .55f, 21000, 0}, {3980.f, 0, .1f, 30000, 0}}};

    template <class T, size_t N> static T& libre(std::array<T, N>& b) { T* x = &b[0]; for (auto& v : b) { if (!v.actif) return v; if (v.age > x->age) x = &v; } return *x; }
    int s(float secondes) const { return int(secondes * kFe); }
    float entre(float a, float b) { return a + (b - a) * h.unite(); }
    void vider() { for (auto& v : nappes) v.actif = false; for (auto& v : piano) v.actif = false; bips.vider(); for (auto& v : airs) v.actif = false; for (auto& v : gorges) v.actif = false; for (auto& v : poumons) v.actif = false; for (auto& v : cris) v.actif = false; gain = 0; vu = -1; eC = eT = 0; }
    void entrer() { // on y arrive
        vu = scene; matinVu = matin; age = 0; accord = fredonne = 0; cri = respire = false;
        dans = {s(.02f), s(matin ? .8f : .55f), s(matin ? 1.5f : .5f), s(1.1f), s(matin ? 2.4f : 1.1f), s(3.2f)};
    }
    void oiseau() { // le matin : un chant de quatre espèces, jamais deux fois le même
        const int k = int(4.f * h.unite()) & 3; const bool dedans = scene == 0 || scene == 4; const float fo = (dedans ? .016f : .030f) * entre(.6f, 1.f), p = entre(-.85f, .85f), cr = dedans ? .25f : .45f; float t = 0.f;
        if (k == 0) for (int i = 0, n = 3 + int(3.f * h.unite()); i < n; ++i) { const float a = entre(1750.f, 2700.f), d = entre(.11f, .24f); bips.lancer({.onde = Bip::Sinus, .a = a, .b = a * entre(.78f, 1.25f), .force = fo, .pan = p, .duree = d, .attaque = .02f, .courbe = .5f, .attente = t, .crypte = cr, .lfo = 19.f, .prof = .25f}); t += d + entre(.02f, .09f); }
        else if (k == 1) for (int i = 0, n = 4 + 2 * int(2.f * h.unite()); i < n; ++i) { const float a = i & 1 ? 3480.f : 4380.f; bips.lancer({.onde = Bip::Sinus, .a = a, .b = a * .985f, .force = .75f * fo, .pan = p, .duree = .10f, .attaque = .012f, .courbe = .5f, .attente = t, .crypte = cr}); t += i & 1 ? .16f : .115f; }
        else if (k == 2) for (int i = 0, n = 3 + int(5.f * h.unite()); i < n; ++i) { const float a = entre(3100.f, 4200.f); bips.lancer({.onde = Bip::Sinus, .a = a, .b = a * entre(1.2f, 1.5f), .force = .7f * fo, .pan = p, .duree = .05f, .attaque = .006f, .courbe = .7f, .attente = t, .crypte = cr}); t += entre(.09f, .21f); }
        else { static constexpr float d[3] = {.26f, .52f, .34f}, f[3] = {470.f, 505.f, 455.f}; for (int i = 0; i < 3; ++i) { bips.lancer({.onde = Bip::Sinus, .a = f[i] * .97f, .b = f[i] * .94f, .force = 1.2f * fo, .pan = p, .duree = d[i], .attaque = .06f, .courbe = .4f, .attente = t, .crypte = .7f, .lfo = 6.f, .prof = .15f}); t += d[i] + .13f; } }
    }
    void aube() { // huit accords, puis rien que les oiseaux ; et on recommence autrement
        static constexpr float basse[8] = {-16, -14, -17, -12, -19, -14, -21, -21}, voix[8][4] = {{3, 7, 12, 22}, {5, 14, 19, 22}, {2, 10, 17, 22}, {7, 15, 19, 26}, {8, 12, 15, 19}, {5, 8, 15, 19}, {7, 10, 14, 17}, {7, 10, 14, 22}};
        static constexpr int8_t chante[8][3] = {{31, 34, 0}, {29, 26, 0}, {26, 29, 0}, {27, 24, 0}, {24, 27, 31}, {29, 27, 0}, {31, 0, 0}, {38, 34, 0}};
        const int k = accord % 10; ++accord; if (k > 7) return; const bool deux = (accord / 10) & 1; const float f = confort ? .8f : 1.f;
        for (int i = 0; i < 4; ++i) libre(nappes).lancer({.f = hz(voix[k][i]), .force = .020f * f, .pan = -.6f + .4f * float(i), .attaque = 1.3f, .tenue = 1.5f, .relache = 2.4f, .coupeA = 420.f, .coupeB = 1250.f, .glisse = 2.6f, .desaccord = .0042f, .creux = .4f});
        libre(piano).lancer(hz(basse[k]), .085f * f, 0.f, 2.6f, 0.f, .20f);
        for (int i = 0; i < 4; ++i) { const int j = deux ? (i * 2 + 1) % 4 : i; libre(piano).lancer(hz(voix[k][j]), (.046f - .005f * float(i)) * f, -.35f + .2f * float(j), 1.5f, .02f + (deux ? .21f : .13f) * float(i) + .01f * h.unite(), .35f); }
        for (int i = 0; i < 3; ++i) if (chante[k][i]) libre(piano).lancer(hz(float(chante[k][i])), .058f * f, .15f, 1.9f, .86f + .86f * float(i) + .015f * h.unite(), .50f);
    }
    void nuitDe() { // les rendez-vous de chaque lieu, en échantillons
        switch (scene) {
            case 0: break;
            case 1: // la forêt : la chouette, les feuilles
                if (--dans[0] <= 0) { dans[0] = s(entre(3.8f, 5.f)); libre(airs).lancer({.duree = 6.2f, .attaque = 2.4f, .relache = 3.2f, .f1a = 520.f, .f1b = 700.f, .f2a = 1900.f, .f2b = 2600.f, .amorti = .9f, .force = matin ? .012f : .017f, .panA = entre(-.8f, .8f), .panB = entre(-.8f, .8f), .graine = h.s, .proche = true}); }
                if (!matin && --dans[4] <= 0) { dans[4] = s(entre(6.5f, 9.f)); static constexpr float t[4] = {0.f, .95f, 1.22f, 1.50f}, d[4] = {.42f, .16f, .16f, .85f}; for (int i = 0; i < 4; ++i) bips.lancer({.onde = Bip::Sinus, .a = 372.f, .b = 352.f, .force = .050f, .pan = -.45f, .duree = d[i], .attaque = .05f, .courbe = .45f, .attente = t[i], .crypte = .95f, .lfo = 7.5f, .prof = i == 3 ? .35f : .1f}); }
                break;
            case 2: // la plage : une vague en chasse une autre
                if (--dans[0] <= 0) { dans[0] = s(entre(3.3f, 4.4f)); const float p = entre(-.6f, .6f); libre(airs).lancer({.duree = 6.8f, .attaque = 2.3f, .relache = 3.9f, .courbe = 1.7f, .f1a = 210.f, .f1b = 460.f, .f2a = 700.f, .f2b = 2700.f, .amorti = 1.f, .force = .060f, .panA = p, .panB = -.5f * p, .graine = h.s, .proche = true}); }
                if (!matin && --dans[2] <= 0) { // le poste : un petit reggae au bout du sable
                    dans[2] = s(.857f); const int m = accord++, a = (m >> 1) & 3; static constexpr float b[4] = {0, -4, 3, -2};
                    for (int i = 0; i < 3; ++i) bips.lancer({.onde = Bip::Quart, .a = hz(float(kContretemps[a][i])), .b = hz(float(kContretemps[a][i])), .force = .034f, .pan = .55f, .duree = .085f, .attaque = .003f, .courbe = 1.4f, .attente = .428f, .echo = 1.f});
                    bips.lancer({.onde = Bip::Triangle, .a = hz(b[a]), .b = hz(b[a]), .force = .060f, .pan = .55f, .duree = .33f, .courbe = .8f, .attente = m & 1 ? .214f : 0.f, .echo = 1.f});
                    if (const auto& n = kTheme[a][size_t(m & 1) * 2]; n.croche >= 0) bips.lancer({.onde = Bip::Quart, .a = hz(float(n.hauteur)), .b = hz(float(n.hauteur)), .force = .030f, .pan = .55f, .duree = .50f, .attaque = .03f, .courbe = .5f, .attente = .02f, .echo = 1.f, .lfo = 5.f, .prof = .12f});
                }
                if (matin && --dans[3] <= 0) { // une mouette, loin
                    dans[3] = s(entre(5.f, 9.f)); const float p = entre(-.8f, .8f); for (int i = 0, n = 3 + int(3.f * h.unite()); i < n; ++i) libre(gorges).lancer({.duree = .30f, .attaque = .04f, .relache = .16f, .fa = 830.f, .fb = 1180.f - 40.f * float(i), .fc = 760.f, .sommet = .35f, .voyelleA = 1.6f, .voyelleB = 2.f, .force = .016f, .pan = p, .sec = .5f, .crypte = .5f, .attente = int((.02f + .34f * float(i)) * kFe), .graine = h.s + unsigned(i)});
                }
                break;
            case 3: // les bougies : le hochet, le tambour, une voix qui fredonne
                if (!matin && --dans[0] <= 0) { const float u = crise < 0 ? 0.f : lisse(1.f - float(crise) / (4.f * kFe)); dans[0] = s(.30f - .12f * u); const int k = accord++; bips.lancer({.onde = Bip::Grain, .a = 15000.f, .b = 9000.f, .force = k & 1 ? .020f : .034f, .pan = .5f, .duree = .075f, .attaque = .012f, .courbe = 1.6f, .crypte = .25f}); if (!(k & 3)) bips.lancer({.onde = Bip::Sinus, .a = 96.f, .b = 54.f, .force = .17f, .pan = -.2f, .duree = .42f, .attaque = .004f, .courbe = 1.7f, .crypte = .35f}); }
                if (--dans[2] <= 0) { static constexpr float n[5] = {0, 3, 5, 3, -2}; dans[2] = s(1.9f); if (!matin) { const float f = hz(n[fredonne++ % 5]); libre(gorges).lancer({.duree = 2.3f, .attaque = .7f, .relache = 1.1f, .fa = f * .97f, .fb = f, .fc = f * .985f, .sommet = .3f, .voyelleA = 0.f, .voyelleB = .6f, .force = .042f, .pan = -.35f, .sec = .25f, .crypte = .8f, .vibrato = .007f, .graine = h.s}); } }
                break;
            default: // la salle de bains : la goutte
                if (--dans[2] <= 0) { dans[2] = s(entre(1.3f, matin ? 5.5f : 2.9f)); const float a = entre(620.f, 900.f), p = entre(.3f, .8f); bips.lancer({.onde = Bip::Sinus, .a = a, .b = 2.1f * a, .force = .075f, .pan = p, .duree = .055f, .attaque = .002f, .courbe = 1.2f, .crypte = .9f}); bips.lancer({.onde = Bip::Sinus, .a = 3.1f * a, .b = 2.6f * a, .force = .022f, .pan = p, .duree = .02f, .crypte = .6f}); }
                break;
        }
    }
    // Lui : il respire trop vite, puis sa voix part avec la lumière.
    void lui() {
        if (matin || crise < 0) return;
        const float reste = float(crise) / kFe;
        if (reste > .75f && --dans[1] <= 0) {
            const float u = lisse(1.f - reste / 3.6f), d = .62f - .26f * u; dans[1] = s(d); const bool in = respire = !respire;
            libre(poumons).lancer({.duree = d * (in ? .92f : 1.05f), .attaque = in ? .7f * d : .16f * d, .relache = in ? .10f * d : .8f * d, .f1a = in ? 480.f : 620.f, .f1b = in ? 760.f : 330.f, .f2a = in ? 1700.f : 1500.f, .f2b = in ? 2900.f : 800.f, .amorti = .55f, .force = (confort ? .018f : .030f + .024f * u) * (in ? 1.f : .8f), .panA = .05f, .crypte = .12f, .graine = h.s, .proche = true});
        }
        if (!cri && reste <= .62f) {
            cri = true; if (confort) return;
            for (int i = 0; i < 2; ++i) libre(cris).lancer({.duree = 2.1f, .attaque = .50f, .relache = 1.25f, .fa = i ? 233.f : 156.f, .fb = i ? 494.f : 330.f, .fc = i ? 440.f : 294.f, .sommet = .5f, .voyelleA = .8f, .voyelleB = 2.f, .force = i ? .020f : .048f, .pan = i ? .3f : -.05f, .sec = .30f, .crypte = .85f, .vibrato = .010f, .rauque = i ? 0.f : .10f, .graine = 501u + unsigned(i)});
        }
    }
    // base : la musique du jeu ; dans sa chambre, elle sort du tourne-disque.
    Stereo pas(float base, float& versCrypte) {
        const bool la = scene >= 0; if (la && (vu != scene || matinVu != matin)) { if (matin != matinVu || vu < 0) entrer(); vu = scene; matinVu = matin; }
        gain += std::clamp((la ? 1.f : 0.f) - gain, -1.f / (.7f * kFe), 1.f / ((matin ? 2.2f : .5f) * kFe));
        if (gain <= 0.f) { if (vu >= 0) vider(); return {}; }
        const float g = lisse(gain); if (crise > 0) --crise; ++age;
        if (la) { nuitDe(); lui(); if (matin) { if (--dans[1] <= 0) { dans[1] = s(entre(.8f, 2.7f)); oiseau(); } if (--dans[4] <= 0) { dans[4] = s(3.43f); aube(); } } }
        Stereo y{}; float cr = 0.f, poste = 0.f; const float n = h.pas();
        // Le fond de l'air : la ville derrière la vitre, la nuit, la salle qui résonne.
        sombre1 += .016f * (n - sombre1); sombre2 += .016f * (sombre1 - sombre2); const float air = sombre2 * (scene == 0 ? .16f : scene == 4 ? .10f : .07f); y.g += air; y.d += air;
        if (vu == 0) { // le disque : il craque, il tourne, il gratte à chaque tour
            if (h.unite() < 26.f / kFe) { eC = .2f + .8f * std::pow(h.unite(), 4.f); sC = h.unite() < .5f ? -1.f : 1.f; craque.regler(entre(1600.f, 5200.f), .7f); }
            ph += .5556f / kFe; if (ph >= 1.f) { ph -= 1.f; eT = 1.f; tique.regler(900.f, .5f); }
            const float c = craque.pas(sC * eC) * .32f + tique.pas(n * eT) * (matin ? .30f : .10f); eC *= .90f; eT *= .996f; y.g += .55f * c; y.d += .9f * c;
            if (!matin) { if ((age & 63) == 1) { radioA.regler(620.f * (1.f + .003f * std::sin(kTau * ph)), 1.5f); radioB.regler(1900.f, 1.2f); } const float r = 1.05f * sature(.9f * radioA.pas(base) + .8f * radioB.pas(base)); y.g += .30f * r; y.d += .52f * r; cr += .10f * r; }
        } else if (vu == 2 && !matin) { // le feu : il souffle et il éclate
            if (h.unite() < 13.f / kFe) { eC = .25f + .75f * std::pow(h.unite(), 3.f); craque.regler(entre(900.f, 3800.f), .8f); }
            r1 += .00009f * (h.unite() - r1); const float f = craque.pas(n * eC) * .20f; eC *= .9972f; sombre1 += .03f * (n - sombre1); y.g += .9f * f + .06f * sombre1; y.d += .5f * f + .04f * sombre1; cr += .06f * f;
        } else if (vu == 4 && !matin) { // le néon : cent battements par seconde, qui hésitent avec l'image
            const auto saut = [](float a, float b, float x) { return lisse((x - a) / (b - a)); };
            if ((age & 63) == 1) { const float v = .13f * saut(.90f, .985f, std::sin(temps * 1.7f)) + .06f * saut(.86f, .97f, std::sin(temps * 2.9f + 1.f)); ronfle = v; buzzA.regler(410.f, .9f); buzzB.regler(2500.f, .7f); }
            ph += 100.f / kFe; if (ph >= 1.f) ph -= 1.f; const float x = scie(ph, 100.f / kFe) + ronfle * 5.f * n; const float b = (.030f * buzzA.pas(x) + .020f * buzzB.pas(x)) * (1.f - 3.2f * ronfle); y.g += .55f * b; y.d += b; cr += .25f * b;
        } else if (vu == 1 && !matin) for (auto& q : grillons) { // les grillons : trois petits coups d'archet, un silence
            if (--q.reste <= 0) { q.reste = s(entre(.50f, .74f)); q.pousse = 4400; }
            if (q.pousse > 0) { const float u = float(4400 - q.pousse) / 1466.f, a = std::sin(kPi * (u - std::floor(u))); q.ph += q.f / kFe; if (q.ph >= 1.f) q.ph -= 1.f; const float x = .022f * a * a * std::sin(kTau * q.ph); y.g += x * (.5f - .5f * q.pan); y.d += x * (.5f + .5f * q.pan); cr += .3f * x; --q.pousse; }
        }
        for (auto& v : airs) if (v.actif) { const float x = v.pas(); y.g += x * v.pG; y.d += x * v.pD; cr += x * v.r.crypte; }
        for (auto& v : gorges) if (v.actif) { const float x = v.pas(); y.g += x * v.pG * v.r.sec; y.d += x * v.pD * v.r.sec; cr += x * v.r.crypte; }
        for (auto& v : nappes) if (v.actif) { const float x = v.pas(); y.g += x * v.pG; y.d += x * v.pD; cr += .35f * x; }
        for (auto& v : piano) if (v.actif) { const float x = v.pas(); y.g += x * v.pG; y.d += x * v.pD; cr += x * v.crypte; }
        for (auto& b : bips.v) if (b.actif) { const float x = b.pas(); if (b.n.echo > 0.f) poste += x; else { y.g += x * b.pG; y.d += x * b.pD; } cr += x * b.n.crypte; }
        if (vu == 2 && !matin) { if ((age & 63) == 1) { radioA.regler(560.f, 1.6f); radioB.regler(1750.f, 1.3f); } const float r = sature(1.5f * (radioA.pas(poste) + .7f * radioB.pas(poste))); y.g += .30f * r; y.d += .66f * r; cr += .10f * r; }
        // Le lieu s'entend d'abord ; quand la montée le prend, il n'entend plus que lui.
        const float lieu = matin ? 1.35f : (confort ? 1.4f : 2.1f) * (crise < 0 ? .25f : 1.f - .75f * lisse(1.f - float(crise) / (1.9f * kFe)));
        y.g *= lieu; y.d *= lieu; cr *= lieu;
        for (auto& v : poumons) if (v.actif) { const float x = v.pas(); y.g += x * v.pG; y.d += x * v.pD; cr += x * v.r.crypte; }
        for (auto& v : cris) if (v.actif) { const float x = v.pas(); y.g += x * v.pG * v.r.sec; y.d += x * v.pD * v.r.sec; cr += x * v.r.crypte; }
        versCrypte += g * cr; return {g * y.g, g * y.d};
    }
};

} // namespace tripson
