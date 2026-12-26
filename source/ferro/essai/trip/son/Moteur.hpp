// Moteur musical des trips, branché sur l'horloge du jeu (140, quatre temps).
// Le jeu donne des consignes (genre, niveau, envol, pénombre) et des gestes
// (renvoi, raté, objet pris) ; le rappel de sortie appelle pas() pour chaque
// échantillon de la mesure réellement jouée. Rien ne redémarre : le Dub, les
// arpèges et le retour à la musique du jeu entrent sur la barre de mesure.
//
// Dub (genre 2) : la musique du jeu cède la place. Demi-temps « one drop ».
//   1 basse et batterie · 1,5 charleston · 2 contretemps de guitare
//   2,5 orgue et ressort · 3 échos lancés et thème de mélodica (deux mesures)
//   3,5 thème entier · 4 bureau de mixage : coupures et filtres sur huit mesures
//   4,5 nappe d'orgue · envol : basse et espace seuls, puis la batterie revient.
// Prisme (genre 1) : la musique du jeu reste, des arpèges de verre s'ajoutent.
//   1 croches · 1,5 leur écho · 2 doubles croches à l'octave · 2,5 plus d'éclat
//   3 scintillement · 3,5 chant · 4 nappe claire · 4,5 doublure
//   envol : autre motif sur la barre, cascade sur trois octaves et grande nappe.
// Enfer (genre 3) : la musique du jeu s'effondre. Elle est relue sur une bande
//   deux fois trop lente et fausse, de plus en plus sourde ; les couches viennent
//   par-dessus : 1 bourdon et cœur · 1,5 souffle qui inspire et expire · 2 triton
//   dans le bourdon, la Chose gronde · 2,5 tambour · 3 chuchotements · 3,5 plainte
//   4 chœur en grappe et cris lointains · 4,5 le cœur s'affole.
//   envol : elle m'avale ; bourdon qui descend, grappe entière, tambour lent.
//   Raté : tout se tait sauf le bourdon, une inspiration, un coup.
//   Retour : le vent, puis la musique du jeu revient sur une barre de mesure.
// Voyage astral (sobre) : le chant des sphères, très doux, sous la musique.
// Le corps (tous genres) : le cœur dans la pénombre ; l'ouverture (cœur,
//   bourdonnement qui monte, l'air s'ouvre) ; la fin (la musique est aspirée à
//   l'envers, choc sourd, longue note grave, puis un cœur calme).
#pragma once
#include "Astral.hpp"
#include "Partitions.hpp"
#include "Scenes.hpp"
#include <atomic>
#include <climits>

namespace tripson {

// Niveau du Dub quand il a pris toute la place. Réglé à l'assemblage : dans le
// jeu des trips, la musique de base est celle de l'Infini (atelier 0), 3 dB plus
// faible et bien moins grave que le témoin de l'atelier du son ; à 1 le Dub
// entrait 7 dB plus fort qu'elle. À 0,71 (-3 dB) il reste 4 dB au-dessus.
inline constexpr float kNiveauDub = .71f;
// Même souci pour les couches d'Enfer, qui s'ajoutent à la musique ralentie :
// à 1 le trip était 5 à 6 dB plus fort que le couloir. À juger à l'oreille.
inline constexpr float kNiveauEnfer = .60f;
// Envol du Prisme : ses voix, par rapport à la première version (1,41 : +3 dB). À juger à l'oreille.
inline constexpr float kEnvolPrisme = 1.41f;
// Sa grande nappe tenue (2,4 : +7,6 dB) : pendant l'envol la musique du jeu perd 5 dB de bas-médium
// (plus de chocs pour la relancer) ; c'est la nappe qui remplit ce creux.
inline constexpr float kNappeEnvolPrisme = 2.4f;
// Entrée du Dub : il arrive à ce niveau sur la barre de mesure et atteint le sien en une
// mesure, au lieu d'entrer d'un bloc (+8 dB en moins d'une seconde ; +10 dB en sortant de
// la pénombre, d'où il part de plus bas).
inline constexpr float kEntreeDub = .50f, kEntreeDubPenombre = .30f;

struct Geste {
    enum Type : uint8_t { Coup, Rate, Objet, Fin, Ouverture, Passage, Fond, Anneau, Fait, Butin };
    Type type = Coup;
    int genre = 0;
    float niveau = 0, x = 0, y = 0;
    bool change = false;
    uint8_t rang = 1;
};

// Vent doux qui se lève et retombe avec la vitesse du joueur (largeur 0..1).
// À 0 : strictement muet et sans calcul.
struct Vent {
    Hasard hg{0x13579BDFu}, hd{0x2468ACE1u};
    Bosse bg1{}, bg2{}, bd1{}, bd2{};
    float gain = 0, cible = 0, ph = 0;
    float lg1 = 0, lg2 = 0, ld1 = 0, ld2 = 0, g1g = 0, g2g = 0, g1d = 0, g2d = 0;
    float aPlafond = pole(1900.f);
    unsigned n = 0;
    Stereo pas(bool confort) {
        gain += (cible - gain) * (cible > gain ? 1.f / (.28f * kFe) : 1.f / (.45f * kFe));
        if (gain < 1e-4f && cible == 0.f) { gain = 0.f; return {}; }
        if ((n++ & 31u) == 0u) {
            ph += 32.f * .34f / kFe; if (ph >= 1.f) ph -= 1.f;
            const float lfo = 1.f + .08f * (1.f - 4.f * std::abs(ph - .5f));
            const float u = gain;
            const float fg1 = (155.f + 275.f * u) * lfo, fg2 = (460.f + 980.f * u) * lfo;
            const float fd1 = (172.f + 295.f * u) * lfo, fd2 = (510.f + 1060.f * u) * lfo;
            bg1.regler(fg1, .85f); bg2.regler(fg2, .95f);
            bd1.regler(fd1, .85f); bd2.regler(fd2, .95f);
            g1g = .80f / std::sqrt(std::max(1e-5f, fg1 * .85f * (kPi / 3.f) / kFe));
            g2g = .40f / std::sqrt(std::max(1e-5f, fg2 * .95f * (kPi / 3.f) / kFe));
            g1d = .80f / std::sqrt(std::max(1e-5f, fd1 * .85f * (kPi / 3.f) / kFe));
            g2d = .40f / std::sqrt(std::max(1e-5f, fd2 * .95f * (kPi / 3.f) / kFe));
        }
        const float ng = hg.pas(), nd = hd.pas();
        float xg = g1g * bg1.pas(ng) + g2g * bg2.pas(ng);
        float xd = g1d * bd1.pas(nd) + g2d * bd2.pas(nd);
        lg1 += aPlafond * (xg - lg1); lg2 += aPlafond * (lg1 - lg2);
        ld1 += aPlafond * (xd - ld1); ld2 += aPlafond * (ld1 - ld2);
        const float e = gain * gain * (1.25f - .25f * gain); // presque rien près de 0
        const float f = (confort ? .028f : .050f) * e;
        return {lg2 * f, ld2 * f};
    }
};

class Moteur {
public:
    // ------------------------------------------------------------ fil du jeu
    void etat(int genre, float niveau, bool envol, float penombre, bool retour, bool fin, int variante = 3) {
        // Sans autre indication, la fin de l'envol est le début de l'atterrissage.
        if (envolVu_ && !envol && genre != 0) atterrit_ = true;
        if (genre == 0 || envol || niveau < 4.75f) atterrit_ = false;
        envolVu_ = envol;
        // Le Prisme ne se tait pas à l'atterrissage : ses couches se retirent une à une avec le
        // niveau qui redescend (5, 4, 3, 2, 1), comme l'image se rembobine. Sans cela il restait
        // trois secondes sans arpèges ni chocs de boule, 4 à 5 dB sous le reste (contrôle).
        const bool actif = genre >= 1 && genre <= 3 && (niveau >= 1.f || envol) && !fin &&
                           (genre == 1 || (!retour && !atterrit_));
        cGenre_.store(actif ? genre : 0, std::memory_order_relaxed);
        if (genre >= 1 && genre <= 3) cVariante_[genre].store(std::clamp(variante, 0, genre == 3 ? 2 : 3), std::memory_order_relaxed);
        cNiveau_.store(envol ? 5.f : std::clamp(niveau, 0.f, 5.f), std::memory_order_relaxed);
        cEnvol_.store(actif && envol, std::memory_order_relaxed);
        cPenombre_.store(std::clamp(fin ? 1.f : penombre, 0.f, 1.f), std::memory_order_relaxed);
        cFin_.store(fin, std::memory_order_relaxed);
        cAstral_.store(true, std::memory_order_relaxed);
        if (fin && !finVue_) accordFinal();
        finVue_ = fin;
    }
    void coup(int genre, float niveau, float x, float y, bool change) {
        pousser({Geste::Coup, genre, niveau, std::clamp(x, -1.f, 1.f), std::clamp(y, -1.f, 1.f), change});
    }
    // Le raté et la fin peuvent être annoncés deux fois (par le jeu et par la
    // simulation) : la sortie n'en joue qu'un, à l'horloge des échantillons.
    void rate(int genre, float niveau) { pousser({Geste::Rate, genre, niveau}); }
    void objet(int genre, int variante = 3) {
        if (genre >= 1 && genre <= 3) cVariante_[genre].store(std::clamp(variante, 0, genre == 3 ? 2 : 3), std::memory_order_relaxed);
        pousser({Geste::Objet, genre, 0.f, 0.f, 0.f, false, uint8_t(std::clamp(variante, 0, 3))});
    }
    void anneau(int genre, float niveau, float x, int rang) {
        pousser({Geste::Anneau, genre, niveau, std::clamp(x, -1.f, 1.f), 0.f, false, uint8_t(std::clamp(rang, 1, 4))});
    }
    void allure(float part) { cAllure_.store(std::clamp(part, 0.f, 1.f), std::memory_order_relaxed); }
    void accordFinal() { cFin_.store(true, std::memory_order_relaxed); pousser({Geste::Fin}); }
    // La Chose du fond : 0 au fond, 1 contre la vitre. revient : la boule n'éclaire plus le fond.
    void chose(float proche, bool revient) {
        cChose_.store(std::clamp(proche, 0.f, 1.f), std::memory_order_relaxed);
        cRevient_.store(revient, std::memory_order_relaxed);
    }
    void confort(bool oui) { cConfort_.store(oui, std::memory_order_relaxed); }
    // Sortie du corps. 0 seconde : le joueur l'a passée, l'air s'ouvre tout de suite.
    void ouverture(float secondes) { pousser({Geste::Ouverture, 0, std::max(0.f, secondes)}); }
    void dureeFin(float secondes) { cDureeFin_.store(std::clamp(secondes, .2f, 2.f), std::memory_order_relaxed); }
    // Ce qui attend au sommet : 0 rien, 1 un gardien, 2 à 9 une salle d'arcade. part : où il en est, de 0 à 1.
    void rencontre(int quoi, float part) { cRencontre_.store(quoi, std::memory_order_relaxed); cPart_.store(std::clamp(part, 0.f, 1.f), std::memory_order_relaxed); }
    bool salle() const { return cRencontre_.load(std::memory_order_relaxed) >= 2; }
    void fait(int sorte, float x, float y) { pousser({Geste::Fait, sorte, 0.f, std::clamp(x, -1.f, 1.f), std::clamp(y, -1.f, 1.f)}); }
    void butin(int quoi, float x, int rang) { pousser({Geste::Butin, quoi, 0.f, std::clamp(x, -1.f, 1.f), 0.f, false, uint8_t(std::clamp(rang, 0, 255))}); }
    // Chez lui : 0 à 4, le lieu ; -1, il n'y est pas. matin : la nuit est gagnée. temps : l'horloge de l'image.
    void chezLui(int scene, bool matin, float temps) { cScene_.store(scene, std::memory_order_relaxed); cMatin_.store(matin, std::memory_order_relaxed); cTemps_.store(temps, std::memory_order_relaxed); }
    void passage(float pan, bool joueur) { pousser({Geste::Passage, 0, 0.f, std::clamp(pan, -1.f, 1.f), 0.f, joueur}); }
    void fondTouche(int genre, float x, float y) { pousser({Geste::Fond, genre, 0.f, std::clamp(x, -1.f, 1.f), std::clamp(y, -1.f, 1.f)}); }

    // --------------------------------------------------------- fil de sortie
    // Vrai tant qu'un trip tient la musique : les anciens filtres de capsule se taisent.
    bool occupe() const { return a_.joue != 0 || a_.voulu != 0; }
    float fond() const { return lisse(a_.fondU); }

    void remettre() { // hors lecture seulement
        a_ = {}; echo_.vider(); ressort_.vider(); voile_ = {}; lointain_ = {}; bureau_ = {};
        crypte_.vider(); bande_.vider(); sombre_ = {};
        cGenre_ = 0; cVariante_[1] = 0; cVariante_[2] = 3; cVariante_[3] = 0; cNiveau_ = 0; cEnvol_ = false; cPenombre_ = 0; cAllure_ = 0;
        cFin_ = cAstral_ = cRevient_ = false; cChose_ = 0;
        borne_.vider(); chez_.vider(); chez_.scene = -1; cRencontre_ = 0; cPart_ = 0; cScene_ = -1; cMatin_ = false;
        debut_ = 0; fin_ = 0; envolVu_ = atterrit_ = finVue_ = false;
    }
    void vider() { Geste g; while (tirer(g)) {} } // musique coupée : aucun geste gardé en réserve

    // base : la musique du jeu, dans l'unité des voix. Rend toute la musique.
    Stereo pas(int mesure, int index, int total, Stereo base, float& mono) {
        auto& a = a_;
        if ((a.horloge++ & 63u) == 0u) consignes(mesure, index, total);
        if (mesure != a.mesure) { a.mesure = mesure; a.caseVue = -1; barre(mesure, total); }
        const int c = std::min(15, int(16LL * index / total));
        if (c != a.caseVue) { a.caseVue = c; declencher(mesure, c, total); }
        if (a.envol) ++a.tEnvol;
        corpsQuiParle();
        const float dehors = .5f * (base.g + base.d); // la musique telle qu'elle est : le tourne-disque de sa chambre la joue
        base = musiqueEffondree(base);

        // Voix.
        Stereo sec{};
        float versEcho = 0.f, versRessort = a.versLointain, versCrypte = 0.f;
        for (auto& v : a.cloches) if (v.actif) {
            const float x = v.pas(); versCrypte += x * v.crypte; sec.g += x * v.pG; sec.d += x * v.pD; versEcho += x * v.echo; versRessort += x * v.ressort;
        }
        for (auto& v : a.tenues) if (v.actif) {
            const float x = v.pas(); versCrypte += x * v.crypte; sec.g += x * v.pG; sec.d += x * v.pD; versEcho += x * v.echo; versRessort += x * v.ressort;
        }
        for (auto& v : a.frappes) if (v.actif()) {
            const float x = v.pas(); versCrypte += x * v.crypte; sec.g += x * v.pG; sec.d += x * v.pD; versEcho += x * v.echo; versRessort += x * v.ressort;
        }
        if (a.noir > 0.f) { const float n = 1.f - .80f * a.noir; sec.g *= n; sec.d *= n; versCrypte *= n; }
        a.retenue *= kRetenue_;
        if (a.entreeDub < 1.f) a.entreeDub = std::min(1.f, a.entreeDub + a.penteEntreeDub);
        const float basse = a.basse.pas(a.retenue) * a.entreeDub;

        // Bureau du Dub : passe-bas qui se ferme, passe-haut qui amaigrit. La basse y échappe.
        a.coupeBureau += (a.cibleCoupe - a.coupeBureau) * .0007f;
        a.maigre += (a.cibleMaigre - a.maigre) * .0007f;
        if ((a.horloge & 15u) == 0u) bureau_.regler(std::round(a.coupeBureau / 8.f) * 8.f, 1.1f);
        const Stereo ferme = bureau_.bas(sec);
        const float mf = lisse((15500.f - a.coupeBureau) * (1.f / 1500.f));
        sec.g += mf * (ferme.g - sec.g); sec.d += mf * (ferme.d - sec.d);
        a.basG += .05f * (sec.g - a.basG); a.basD += .05f * (sec.d - a.basD);
        sec.g -= a.maigre * a.basG; sec.d -= a.maigre * a.basD;

        const Stereo e = echo_.pas(versEcho, a.echoGenre == 1 ? 0.f : versEcho);
        const Stereo r = ressort_.pas(versRessort);
        Stereo trip{basse + sec.g + e.g + .5f * r.g, basse + sec.d + e.d + .5f * r.d};
        if (a.joue == 2 && a.variante != 3 && !a.fin) { const Stereo amb = ambiancePas(); trip.g += amb.g; trip.d += amb.d; }
        a.spheres += std::clamp(a.cibleSpheres - a.spheres, -1.f / (1.2f * kFe), 1.f / (2.5f * kFe));
        for (auto& v : a.chants) if (v.actif) {
            const float x = v.pas() * (v.proche ? 1.f : lisse(a.spheres));
            Stereo& ou = v.proche ? a.versCorps : trip;
            ou.g += .60f * x * v.pG; ou.d += .60f * x * v.pD; versCrypte += .55f * x;
        }

        // Musique du jeu : voilée avant l'entrée du Dub, puis elle cède la place.
        if (a.fondU != a.cibleFond) a.fondU += std::clamp(a.cibleFond - a.fondU, -a.penteFond, a.penteFond);
        // Enfer -> Dub : on garde gDirect à 0 tant que le fond descend, puis la bande se range en silence.
        if (a.joue == 2 && a.fondU == 0.f && a.bande == 1 && a.cBande == 0.f) a.cDirect = 1.f;
        const bool avantDub = (a.voulu == 2 && a.joue != 2) || (a.joue == 2 && a.cibleFond == 0.f && a.fondU > 0.f);
        if (avantDub) a.voile = std::min(1.f, a.voile + a.penteVoile);
        else if (a.joue == 2) a.voile = 0.f;
        else a.voile = std::max(0.f, a.voile - 1.f / (.25f * kFe));
        if ((a.horloge & 15u) == 0u) voile_.regler(std::round(17000.f * std::pow(380.f / 17000.f, a.voile)));
        const Stereo voilee = voile_.bas(base);
        const float mv = lisse(a.voile * 6.f), f = lisse(a.fondU);
        // entreeDub porte les voix du Dub (pas celles du trip quitté) : aucun saut en Prisme -> Dub.
        const float gt = 1.f - (1.f - kNiveauDub) * (1.f - f);
        Stereo tout{(base.g + mv * (voilee.g - base.g)) * f + trip.g * gt, (base.d + mv * (voilee.d - base.d)) * f + trip.d * gt};

        // Pénombre : toute la musique s'éloigne, filtrée, un peu de ressort autour.
        // Même chemin quand son corps le tient : l'ouverture et la fin.
        a.penombre += (a.ciblePenombre - a.penombre) * .0004f;
        a.recul += std::clamp(a.cibleRecul - a.recul, -a.penteRecul, a.penteRecul);
        if (a.penombre < 1e-4f && a.ciblePenombre == 0.f) a.penombre = 0.f;
        const float loinDe = std::max(a.penombre * a.voileAspire, a.recul);
        if ((a.horloge & 15u) == 0u) lointain_.regler(std::round(16000.f * std::pow(620.f / 16000.f, loinDe)));
        const Stereo loin = lointain_.bas(tout);
        const float ml = lisse(loinDe * 6.f), gl = (1.f - .40f * lisse(a.penombre * a.voileAspire)) * (1.f - .88f * lisse(a.recul));
        tout.g = (tout.g + ml * (loin.g - tout.g)) * gl;
        tout.d = (tout.d + ml * (loin.d - tout.d)) * gl;
        if (a.pullT > 0) { // pull-up : 0,5 s qui s'éteint, puis presque rien ; la barre suivante relance le morceau
            const float age = 1.5f - float(a.pullT) / kFe;
            const float pg = age < .5f ? 1.f - .58f * lisse(age / .5f) : .42f; // presque rien, mais pas de trou sous le seuil
            tout.g *= pg; tout.d *= pg;
            if (--a.pullT == 0) a.pullT = -1;
        }
        a.versLointain = .16f * a.penombre * (tout.g + tout.d);
        // Une salle d'arcade, ou le matin : la musique du voyage se retire.
        const Stereo borne = borne_.pas(a.rencontre >= 2, total);
        a.cede += std::clamp((a.rencontre >= 2 || a.matin ? 1.f : 0.f) - a.cede, -1.f / (.9f * kFe), 1.f / ((a.matin ? 2.2f : .45f) * kFe));
        if (a.cede > 0.f) { const float k = 1.f - lisse(a.cede); tout.g *= k; tout.d *= k; }
        tout.g += borne.g; tout.d += borne.d;
        // Ce qui n'est pas dans la musique : le bas astral et son corps. Jamais voilé.
        const Stereo hors = horsMusique(versCrypte, dehors);
        tout.g += hors.g; tout.d += hors.d;
        mono = .5f * (tout.g + tout.d);
        return tout;
    }

private:
    struct A { // tout ce qui appartient au rappel de sortie
        unsigned horloge = 0, dernierRate = 0, derniereFin = 0;
        bool rateVu = false, finJouee = false;
        int mesure = INT_MIN, caseVue = -1;
        int joue = 0, voulu = 0, echoGenre = 0, mesureEntree = 0;
        int variante = 3, skankCpt = 0, coupCpt = 0;
        float niveau = 0;
        int pullT = -1; // pull-up des lieux 0-2 : 0,5 s de rembobinage, puis 1 s de presque rien
        Hasard ambH{0xA53A91C7u};
        float ambGain = 0, ambLg = 0, ambLd = 0, ambPh = 0, ambPh2 = 0, ambBuzz = 0;
        bool envol = false, batterieRevenue = false, rappel = false, motifEnvol = false, departVol = false;
        int tEnvol = 0;
        float attenuationPrisme = 1;
        float fondU = 1, cibleFond = 1, penteFond = 1.f / (.43f * kFe);
        float entreeDub = 1, penteEntreeDub = 0; bool depuisPenombre = false;
        float voile = 0, penteVoile = 1.f / (.5f * kFe);
        float penombre = 0, ciblePenombre = 0, versLointain = 0;
        float coupeBureau = 16000, cibleCoupe = 16000, maigre = 0, cibleMaigre = 0, basG = 0, basD = 0;
        float retenue = 0;
        Basse basse;
        std::array<Cloche, 40> cloches{};
        std::array<Tenue, 36> tenues{};
        std::array<Frappe, 20> frappes{};

        // Voyage astral et Enfer.
        bool astral = false, fin = false, confort = false, revient = false;
        float chose = 0, spheres = 0, cibleSpheres = 0;
        struct ChantPlace : Chant { bool proche = false; };
        std::array<ChantPlace, 14> chants{};
        std::array<Souffle, 14> souffles{};
        std::array<Voix, 14> voix{};
        std::array<Frappe, 8> corps{};       // cœur, coups et choc : jamais voilés
        std::array<Tenue, 4> notesCorps{};
        Stereo versCorps{};
        Bourdon bourdon;
        Grondement grondement;
        Vibration vibration;
        Vent vent;
        // Bande : 0 à l'arrêt, 1 Enfer, 2 aspirée à l'envers (la fin).
        int bande = 0;
        float allure = 1, cibleAllure = 1, penteAllure = 0, phPleure = 0;
        float gDirect = 1, cDirect = 1, gBande = 0, cBande = 0, penteBande = 1.f / (.9f * kFe);
        float sourdBande = 0, cibleSourd = 0, hpG = 0, hpD = 0;
        float present = 0, ciblePresent = 0; // toutes les couches d'Enfer sauf le bourdon
        float noir = 0; int resteNoir = 0;   // raté : tout se tait un instant, sauf le bourdon
        float avale = 0;                     // début de l'envol : elle m'avale
        int tSortie = 0, sortieMin = 0;
        float approche = 0;
        // Ouverture et fin, en échantillons ; négatif : pas en cours.
        int tOuv = -1, dOuv = 1, coeurOuv = 0; bool ouvert = false, ouvertVu = false;
        int tFin = -1, dFin = 1; bool choc = false;
        int rencontre = 0, coups = 0, serie = 0; float part = 0, cede = 0; bool matin = false; unsigned dernierCoup = 0, dernierEclat = 0;
        Bips<16> bips{};
        float recul = 0, cibleRecul = 0, penteRecul = 1.f / (.25f * kFe), voileAspire = 1;
    } a_;
    Echo echo_;
    Ressort ressort_;
    Crypte crypte_;
    Bande bande_;
    Filtre voile_, lointain_, bureau_, sombre_;
    Borne borne_;
    Chez chez_;
    const float kRetenue_ = chute(.11f);

    // Consignes et file de gestes : un écrivain (le jeu), un lecteur (la sortie).
    // Le jeu annonce parfois le prochain lieu avant la fin de la mesure.
    // Garder les trois consignes séparées évite de changer le lieu sortant.
    std::atomic<int> cGenre_{0}, cVariante_[4]{{0}, {0}, {3}, {0}};
    std::atomic<float> cNiveau_{0}, cPenombre_{0}, cChose_{0}, cAllure_{0}, cDureeFin_{1.72f}; // 1,72 s : le choc de l'image (sortie.metal, 86 % de 2 s)
    std::atomic<int> cRencontre_{0}, cScene_{-1};
    std::atomic<float> cPart_{0}, cTemps_{0};
    std::atomic<bool> cMatin_{false};
    std::atomic<bool> cEnvol_{false}, cFin_{false}, cAstral_{false}, cConfort_{false}, cRevient_{false};
    std::array<Geste, 32> file_{};
    std::atomic<unsigned> debut_{0}, fin_{0};
    bool envolVu_ = false, atterrit_ = false, finVue_ = false;

    void pousser(const Geste& g) {
        const unsigned f = fin_.load(std::memory_order_relaxed);
        if (f - debut_.load(std::memory_order_acquire) >= file_.size()) return;
        file_[f % file_.size()] = g;
        fin_.store(f + 1, std::memory_order_release);
    }
    bool tirer(Geste& g) {
        const unsigned d = debut_.load(std::memory_order_relaxed);
        if (d == fin_.load(std::memory_order_acquire)) return false;
        g = file_[d % file_.size()];
        debut_.store(d + 1, std::memory_order_release);
        return true;
    }

    // ------------------------------------------------------------- outils
    template <class T, size_t N> static T& libre(std::array<T, N>& bassin) {
        auto* ancien = &bassin[0];
        for (auto& v : bassin) {
            if (!actif(v)) return v;
            if (v.age > ancien->age) ancien = &v;
        }
        return *ancien;
    }
    static bool actif(const Cloche& v) { return v.actif; }
    static bool actif(const Tenue& v) { return v.actif; }
    static bool actif(const Frappe& v) { return v.actif(); }

    void cloche(int demiTons, float force, float pan, float extinction, float eclat, Cloche::Timbre t,
                int attente = 0, float versEcho = 0.f, float versRessort = 0.f) {
        const float f = hz(float(demiTons));
        // Plus c'est haut, plus c'est court et léger : l'aigu brille sans percer.
        const float haut = std::sqrt(std::min(1.f, 620.f / f));
        libre(a_.cloches).lancer(f, force * haut, pan, extinction * haut, eclat, t, attente, versEcho, versRessort);
    }
    void tenue(const Recette& r) { libre(a_.tenues).lancer(r); }
    void frappe(Frappe::Type t, float force, float pan = 0.f, int attente = 0, float ton = 0.f,
                float versEcho = 0.f, float versRessort = 0.f) {
        libre(a_.frappes).lancer(t, force, pan, attente, ton, versEcho, versRessort);
    }
    void reglerEcho(int genre, int total, bool doux = false) {
        const float retard = genre == 2 ? .375f * float(total) : .1875f * float(total);
        const float retour = genre == 2 ? .50f : .42f;
        const float croise = genre == 2 ? 0.f : 1.f;
        const float aigu = pole(genre == 2 ? 2300.f : 7500.f);
        const float grave = pole(genre == 2 ? 190.f : 320.f);
        const float pleurage = genre == 2 ? .0016f : 0.f;
        if (a_.echoGenre != genre && doux && a_.echoGenre != 0) {
            echo_.changerDoux(retard, retour, croise, aigu, grave, pleurage);
        } else {
            if (a_.echoGenre != genre) echo_.vider();
            if (echo_.change) {
                echo_.cRetard = retard; echo_.cRetour = retour; echo_.cCroise = croise;
                echo_.cAigu = aigu; echo_.cGrave = grave; echo_.cPleurage = pleurage;
            } else {
                echo_.retard = retard; echo_.retour = retour; echo_.croise = croise;
                echo_.aigu = aigu; echo_.grave = grave; echo_.pleurage = pleurage;
            }
        }
        a_.echoGenre = genre;
    }

    // --------------------------------------------------- consignes et gestes
    void consignes(int mesure, int index, int total) {
        auto& a = a_;
        const int g = cGenre_.load(std::memory_order_relaxed);
        if (g == 2 && a.joue == 2) a.variante = cVariante_[2].load(std::memory_order_relaxed);
        a.niveau = cNiveau_.load(std::memory_order_relaxed);
        a.ciblePenombre = cPenombre_.load(std::memory_order_relaxed);
        a.fin = cFin_.load(std::memory_order_relaxed);
        a.astral = cAstral_.load(std::memory_order_relaxed);
        a.confort = cConfort_.load(std::memory_order_relaxed);
        a.chose = cChose_.load(std::memory_order_relaxed);
        a.revient = cRevient_.load(std::memory_order_relaxed);
        if (const int r = cRencontre_.load(std::memory_order_relaxed); r != a.rencontre) { a.rencontre = r; a.coups = 0; if (r >= 2) { borne_.vider(); borne_.salle = r - 2; } }
        a.part = cPart_.load(std::memory_order_relaxed); a.matin = cMatin_.load(std::memory_order_relaxed);
        // Chez lui, jusqu'à ce que l'air s'ouvre ; et au petit jour, tant qu'on y reste.
        const int scene = cScene_.load(std::memory_order_relaxed);
        chez_.scene = a.matin || (a.tOuv >= 0 && !a.ouvert) ? scene : -1; chez_.matin = a.matin; chez_.confort = a.confort; chez_.temps = cTemps_.load(std::memory_order_relaxed);
        chez_.crise = a.tOuv >= 0 && !a.ouvert && a.dOuv > 0 ? std::max(0, int(.53f * float(a.dOuv)) - a.tOuv) : -1;
        a.vent.cible = (a.fin || a.tOuv >= 0) ? 0.f : cAllure_.load(std::memory_order_relaxed);
        if (!a.fin && a.tFin >= 0) finirFin(); // on recommence : la fin s'arrête là
        if (!a.fin && a.tFin < 0 && a.tOuv < 0 && a.cibleRecul > 0.f) { a.cibleRecul = 0.f; a.penteRecul = 1.f / (1.2f * kFe); }
        if (g != a.voulu) {
            const int avant = a.voulu;
            // Envol(A) -> Montee(B) : on laisse l'envol se retirer en douceur jusqu'à la barre.
            if (a.joue != 0 && g != 0 && g != a.joue && a.envol) a.departVol = true;
            a.voulu = g;
            if (g == 3) {
                effondrer(index, total);
                // Dub -> Enfer : la musique ralentie monte doucement sur le reste de la mesure.
                if (a.joue == 2) { a.cibleFond = 1.f; a.penteFond = 1.f / float(std::max(int(.25f * kFe), total - index)); }
            } else if (avant == 3) quitterEnfer(mesure, g);
            // Le voile se ferme juste à temps pour la barre de mesure.
            if (g == 2 && a.joue != 2) a.penteVoile = 1.f / float(std::max(4800, total - index));
        }
        // Prisme quitté : ses arpèges s'effacent un peu avant la barre pour céder la place.
        if (a.joue == 1 && a.voulu != 1) a.attenuationPrisme = std::max(.38f, a.attenuationPrisme - 64.f / (.55f * kFe));
        else a.attenuationPrisme = 1.f;
        const bool vol = cEnvol_.load(std::memory_order_relaxed) && a.joue != 0;
        if (vol && !a.envol) debutEnvol(mesure, index, total);
        a.envol = vol;
        Geste e;
        while (tirer(e)) traiter(e, mesure, index, total);
        reglerEnfer();
    }

    void barre(int mesure, int total) { // premier échantillon d'une mesure
        auto& a = a_;
        const int ancien = a.joue;
        // Après l'envol d'Enfer, le vent a au moins une seconde à lui avant la musique.
        const bool attendre = a.joue == 3 && a.voulu == 0 && a.tSortie < a.sortieMin;
        if (a.voulu != a.joue && !attendre) {
            // Enfer -> Dub : gDirect reste à 0 tant que fondU s'éteint (aucune bouffée du jeu).
            if (a.joue == 3 && a.voulu != 3 && a.voulu != 2) { a.cDirect = 1.f; a.cBande = 0.f; a.penteBande = 1.f / (.95f * kFe); }
            else if (a.joue == 3 && a.voulu == 2) { a.cDirect = 0.f; a.cBande = 0.f; a.penteBande = 1.f / (.7f * kFe); }
            // Sortie du Dub : la basse tient une dernière note qui s'éteint sous la
            // musique revenue. Plus courte et douce vers Enfer pour éviter le frottement grave.
            if (a.joue == 2) {
                const bool versEnfer = a.voulu == 3;
                a.basse.note(hz(float(kRacine[accordDe(mesure)])), total, versEnfer ? .45f : a.voulu == 1 ? .60f : .70f, versEnfer ? .50f : a.voulu == 1 ? .85f : 1.0f);
            }
            a.joue = a.voulu; a.mesureEntree = mesure;
            a.departVol = false; a.attenuationPrisme = 1.f;
            if (a.joue == 2) {
                a.skankCpt = 0;
                a.entreeDub = a.depuisPenombre ? kEntreeDubPenombre : kEntreeDub;
                a.penteEntreeDub = (1.f - a.entreeDub) / float(std::max(1, total));
            } else a.penteEntreeDub = 1.f / (.20f * kFe);
            if (a.joue == 1 || a.joue == 2) reglerEcho(a.joue, total, ancien != 0);
            a.batterieRevenue = a.rappel = false;
        }
        if (a.joue) a.variante = cVariante_[a.joue].load(std::memory_order_relaxed);
        // La musique ralentie reprend sur la barre : elle reste fausse, mais en mesure.
        if (a.bande == 1 && a.joue == 3) bande_.repartir();
        a.cibleFond = a.joue == 2 ? 0.f : 1.f;
        a.penteFond = a.joue == 2 ? 1.f / (.43f * kFe) : (ancien == 2 && a.joue == 3 ? std::max(a.penteFond, 1.f / (.35f * kFe)) : std::max(a.penteFond, 1.f / (.10f * kFe)));
        if (a.joue != 2) { a.cibleCoupe = 16000.f; a.cibleMaigre = 0.f; }
        a.motifEnvol = a.envol && a.joue == 1; // le Prisme change de morceau sur la barre
        if (a.envol && a.joue == 2) {
            if (a.rappel) { a.batterieRevenue = true; a.rappel = false; }
            else if (!a.batterieRevenue && a.tEnvol >= int(3.f * kFe)) a.rappel = true;
        }
    }

    void debutEnvol(int mesure, int index, int total) {
        auto& a = a_;
        a.tEnvol = 0; a.batterieRevenue = a.rappel = false;
        const int acc = accordDe(mesure), reste = total - index;
        const float duree = float(reste) / kFe;
        if (a.joue == 2) {
            // La batterie se tait d'un coup : restent la basse, l'écho et le ressort.
            a.basse.note(hz(float(kRacine[acc])), reste, .68f);
            frappe(Frappe::Cercle, .30f, .1f, 0, 0.f, .7f, .8f);
            a.cibleCoupe = 16000.f; a.cibleMaigre = 0.f;
            nappeOrgue(acc, duree, .055f);
        } else if (a.joue == 1) {
            nappeClaire(acc, duree, .062f * kNappeEnvolPrisme, true);
        } else if (a.joue == 3) {
            // Elle m'avale : la gorge se referme, tout descend.
            a.avale = 1.f;
            coupCorps(Frappe::Tambour, .24f, 41.f, 0, .55f);
            souffle({.duree = 3.2f, .attaque = .25f, .relache = 2.2f, .f1a = 760.f, .f1b = 95.f, .f2a = 2100.f, .f2b = 260.f,
                     .amorti = .7f, .force = .095f, .panA = -.3f, .panB = .3f, .crypte = .6f, .plafond = 1800.f, .graine = 71u});
            grappe(mesure, duree + 1.2f, .060f, 4);
        }
    }

    // Les trois retours d'un coup de Dub : sur les contretemps (temps 2 et 4 du
    // jeu), chacun plus faible et plus sourd, accordé à l'accord du moment.
    void retoursDub(int degre, int mesure, int index, int total, float force, float pan) {
        const int quart = total / 4, demi = total / 2;
        int k = 0;
        while (quart + k * demi - index < int(.12f * kFe)) ++k;
        static constexpr float forces[3] = {.56f, .32f, .18f}, eclats[3] = {.45f, .25f, .10f};
        for (int j = 0; j < 3; ++j) {
            const int position = quart + (k + j) * demi;
            const int acc = accordDe(mesure + position / total);
            cloche(12 + gamme(acc, degre), force * forces[j], (j & 1) ? pan * .7f : -pan * .7f,
                   .80f - .12f * float(j), eclats[j], Cloche::Bois, position - index, .0f, .30f + .1f * float(j));
        }
    }

    void traiter(const Geste& e, int mesure, int index, int total) {
        auto& a = a_;
        const int acc = accordDe(mesure);
        switch (e.type) {
            case Geste::Coup: {
                if (a.rencontre >= 2) { borne_.coup(e.x, e.y); break; }
                const float f = e.change ? 1.f : .62f;
                if (e.genre == 1) {
                    // Une note de la gamme, plus haute à chaque demi-cran, déplacée par le point touché.
                    if (a.echoGenre != 1 && a.joue == 0) reglerEcho(1, total);
                    // Deux degrés par demi-cran, un de plus à droite de la vitre : jamais plus bas qu'avant.
                    const int degre = 1 + 2 * int(std::lround((std::clamp(e.niveau, 1.f, 5.f) - 1.f) * 2.f)) + (e.x > 0.f ? 1 : 0);
                    const int note = 12 + gamme(acc, degre);
                    cloche(note, .24f * f, e.x * .6f, 1.5f, .55f, Cloche::Verre, 0, .50f, .10f);
                    cloche(note - 12, .10f * f, -e.x * .3f, 1.1f, .2f, Cloche::Verre, 0, .15f, 0.f);
                } else if (e.genre == 2) {
                    const int degre = std::clamp(2 + int(std::lround(e.x * 2.f)) + int(std::floor(std::clamp(e.niveau, 1.f, 5.f) - 1.f)), 0, 9);
                    const int var = a.joue == 2 ? a.variante : cVariante_[2].load(std::memory_order_relaxed);
                    if (var == 3) {
                        cloche(12 + gamme(acc, degre), .34f * f, e.x * .5f, .95f, .6f, Cloche::Bois, 0, 0.f, .22f);
                        retoursDub(degre, mesure, index, total, .34f * f, e.x == 0.f ? .5f : e.x);
                    } else if ((a.coupCpt++ & 1) == 0) {
                        tenue({.f = hz(float(12 + gamme(acc, degre))), .force = .24f * f, .pan = e.x * .5f, .attaque = .002f, .tenue = .022f,
                               .relache = .058f, .coupeA = 3600.f, .coupeB = 820.f, .glisse = .055f, .echo = .56f, .ressort = .22f, .hp = 290.f});
                        retoursDub(degre, mesure, index, total, .22f * f, e.x == 0.f ? .5f : e.x);
                    } else {
                        cloche(12 + gamme(acc, degre), .30f * f, e.x * .5f, .72f, .68f, Cloche::Bois, 0, .50f, .24f);
                        retoursDub(degre, mesure, index, total, .24f * f, e.x == 0.f ? .5f : e.x);
                    }
                } else if (e.genre == 3) {
                    // Une cloche fendue, plus grave à chaque demi-niveau, et sa voisine fausse.
                    const int k = std::clamp(int(std::lround((std::clamp(e.niveau, 1.f, 5.f) - 1.f) * 2.f)), 0, 8);
                    glas(float(kGlas[k]) - .28f, .20f * f, e.x * .45f);
                    glas(float(kGlas[k]) + .74f, .07f * f, -e.x * .6f, int(.021f * kFe));
                }
                break;
            }
            case Geste::Rate:
                if (a.rateVu && a.horloge - a.dernierRate < unsigned(.12f * kFe)) break;
                a.rateVu = true; a.dernierRate = a.horloge;
                if (e.genre == 3) { // tout se tait sauf le bourdon, une inspiration, un coup
                    a.resteNoir = int(.62f * kFe);
                    souffle({.duree = .60f, .attaque = .56f, .relache = .035f, .courbe = 1.6f, .f1a = 420.f, .f1b = 900.f, .f2a = 1500.f, .f2b = 3300.f,
                             .amorti = .55f, .force = a.confort ? .045f : .11f, .crypte = .25f, .graine = a.horloge, .proche = true});
                    coupCorps(Frappe::Sourd, .50f, 0.f, int(.62f * kFe), .55f);
                    if (!a.confort) // puis elle recule, en soufflant
                        souffle({.duree = 1.5f, .attaque = .10f, .relache = 1.2f, .f1a = 380.f, .f1b = 170.f, .f2a = 900.f, .f2b = 420.f,
                                 .amorti = .5f, .force = .060f, .panA = .1f, .panB = -.3f, .crypte = .7f, .attente = int(.80f * kFe), .graine = a.horloge + 9u, .proche = true});
                    break;
                }
                // Coup sourd et doux ; dans le Dub, le ressort lui répond.
                frappe(Frappe::Sourd, .46f, 0.f, 0, 0.f, 0.f, e.genre == 2 ? .40f : .10f);
                break;
            case Geste::Objet:
                if (e.genre == 1) {
                    if (a.joue == 0) reglerEcho(1, total);
                    static constexpr int8_t montee[6] = {0, 2, 4, 5, 7, 9};
                    for (int k = 0; k < 6; ++k)
                        cloche(24 + gamme(acc, montee[k]), .13f, -.6f + .24f * float(k), 1.1f, .7f, Cloche::Verre,
                               int(.055f * kFe) * k, .40f, .10f);
                } else if (e.genre == 2) {
                    if (a.joue == 0) reglerEcho(2, total);
                    a.depuisPenombre = a.penombre > .25f; // il sort de la pénombre : le Dub entrera de plus bas
                    if (e.rang != 3 && e.rang >= 0 && e.rang <= 2) { // pull-up : rembobinage, presque rien, souffle
                        a.pullT = int(1.5f * kFe);
                        a.cibleCoupe = 700.f;
                        souffle({.duree = .45f, .attaque = .05f, .relache = .4f, .f1a = 900.f, .f1b = 180.f, .f2a = 2400.f, .f2b = 420.f,
                                 .amorti = .6f, .force = .07f, .panA = -.3f, .panB = .3f, .graine = 77u, .proche = true});
                        souffle({.duree = 1.1f, .attaque = .55f, .relache = .45f, .f1a = 420.f, .f1b = 900.f, .f2a = 1200.f, .f2b = 2600.f,
                                 .amorti = .55f, .force = .055f, .attente = int(1.05f * kFe), .graine = 78u, .proche = true});
                    } else {
                        frappe(Frappe::Sourd, .50f, 0.f, 0, 0.f, 0.f, .45f);
                        cloche(12 + gamme(acc, 0), .30f, 0.f, 1.0f, .5f, Cloche::Bois, 0, 0.f, .25f);
                        retoursDub(0, mesure, index, total, .30f, .5f);
                    }
                } else if (e.genre == 3) { // la capsule noire : un coup, un glas, une haleine froide
                    coupCorps(Frappe::Sourd, .28f, 0.f, 0, .5f);
                    glas(11.7f, .16f, 0.f); glas(-.3f, .13f, .2f, int(.03f * kFe));
                    souffle({.duree = 2.4f, .attaque = .7f, .relache = 1.5f, .f1a = 700.f, .f1b = 260.f, .f2a = 2600.f, .f2b = 800.f,
                             .amorti = .6f, .force = .050f, .panA = .5f, .panB = -.5f, .crypte = .6f, .graine = 33u, .proche = true});
                }
                break;
            case Geste::Fin:
                if (a.finJouee && a.horloge - a.derniereFin < unsigned(4.f * kFe)) break;
                a.finJouee = true; a.derniereFin = a.horloge;
                debutFin();
                break;
            case Geste::Ouverture: debutOuverture(e.niveau); break;
            case Geste::Passage: { // une membrane : un souffle grave qui enfle et passe derrière
                const float f = e.change ? 1.f : .42f, d = e.change ? 1.5f : .8f;
                souffle({.duree = d, .attaque = .38f * d, .relache = .55f * d, .f1a = 190.f, .f1b = 85.f, .f2a = 520.f, .f2b = 210.f,
                         .amorti = .7f, .force = .125f * f, .panA = e.x * .6f, .panB = -e.x * .3f, .crypte = .35f, .plafond = 520.f, .graine = a.horloge | 1u, .proche = true});
                break;
            }
            case Geste::Fond: // la membrane de lumière du fond : une goutte ; en Enfer, un heurt étouffé
                if (e.genre == 3) coupCorps(Frappe::Sourd, .10f, 0.f, 0, .30f);
                else {
                    static constexpr int8_t gouttes[5] = {36, 39, 41, 43, 48};
                    const int note = gouttes[std::clamp(int((e.x + 1.f) * 2.5f), 0, 4)] - (e.genre == 2 ? 12 : 0);
                    const float f = hz(float(note)), haut = std::sqrt(std::min(1.f, 620.f / f));
                    auto& v = libre(a.cloches);
                    v.lancer(f, .050f * haut, e.x * .6f, 1.1f, .05f, e.genre == 2 ? Cloche::Bois : Cloche::Verre, 0, 0.f, .05f);
                    v.crypte = .55f;
                }
                break;
            case Geste::Anneau: jouerAnneau(e, acc); break;
            case Geste::Fait: if (a.rencontre >= 2) borne_.fait(e.genre, e.x, e.y, a.horloge); else fait(e, acc); break;
            case Geste::Butin: butinPris(e, acc); break;
        }
    }

    // Anneau franchi : un souffle avant -> arrière (~0,5 s) et une note claire du trip.
    // Quatre de suite montent ; le quatrième s'ouvre (octave + quinte). Enfer : métal frotté grave.
    void jouerAnneau(const Geste& e, int acc) {
        auto& a = a_;
        const int r = std::clamp(int(e.rang), 1, 4), idx = r - 1;
        const float pan = e.x * .55f, douce = a.confort ? .65f : 1.f;
        const uint32_t graine = (a.horloge | 1u) ^ uint32_t(r * 131u);
        if (e.genre == 3) {
            souffle({.duree = .58f, .attaque = .16f, .relache = .34f, .f1a = 360.f, .f1b = 110.f, .f2a = 1100.f, .f2b = 260.f,
                     .amorti = .58f, .force = a.confort ? .045f : .080f, .panA = pan, .panB = -pan * .4f, .crypte = .45f,
                     .plafond = 1400.f, .graine = graine, .proche = true});
            static constexpr float notesEnfer[4] = {0.f, 3.f, 7.f, 12.f};
            const float note = notesEnfer[idx], f = hz(note);
            const auto archet = [&](float freq, float force, float p, float att, float ten, float rel, float cA, float cB, float des, int attente) {
                auto& v = libre(a.tenues);
                v.lancer({.f = freq, .force = force, .pan = p, .attaque = att, .tenue = ten, .relache = rel,
                          .coupeA = cA, .coupeB = cB, .glisse = .32f, .desaccord = des, .creux = .45f, .vibrato = .006f, .attente = attente});
                v.crypte = .62f;
            };
            archet(f, (a.confort ? .072f : .105f) * (r == 4 ? 1.0f : 1.f), pan, .15f, r == 4 ? .48f : .26f, r == 4 ? 1.35f : .90f,
                   300.f, a.confort ? 760.f : 1120.f + 150.f * float(idx), a.confort ? .004f : .009f, 0);
            archet(f * 2.756f, (a.confort ? .015f : .032f) * (r == 4 ? 1.1f : 1.f), pan * .3f, .18f, r == 4 ? .42f : .20f, r == 4 ? 1.2f : .80f,
                   800.f, a.confort ? 1400.f : 2300.f, .007f, 0);
            if (r == 4) {
                archet(f * .5f, a.confort ? .068f : .095f, -pan * .2f, .18f, .52f, 1.55f, 260.f, 680.f, .006f, int(.03f * kFe));
                archet(f * 1.498f, a.confort ? .035f : .055f, pan * .85f, .22f, .46f, 1.45f, 500.f, a.confort ? 950.f : 1500.f, .007f, int(.06f * kFe));
                glas(note - .16f, a.confort ? .025f : .052f, pan, int(.04f * kFe));
            }
            return;
        }
        const bool dub = e.genre == 2, prisme = e.genre == 1;
        souffle({.duree = .52f, .attaque = .14f, .relache = .32f, .f1a = dub ? 560.f : 680.f, .f1b = dub ? 175.f : 210.f,
                 .f2a = dub ? 1750.f : 2400.f, .f2b = dub ? 440.f : 580.f, .amorti = .52f, .force = .068f * douce,
                 .panA = pan, .panB = -pan * .35f, .crypte = .22f, .plafond = dub ? 1900.f : prisme ? 3600.f : 2600.f,
                 .graine = graine, .proche = true});
        static constexpr int8_t degres[4] = {0, 1, 3, 5}; // strictement montant sur les 4 accords
        const int base = dub ? 12 : 24;
        const int note = base + gamme(acc, degres[idx]);
        const Cloche::Timbre timbre = dub ? Cloche::Bois : Cloche::Verre;
        const float force = (dub ? .29f : prisme ? .20f : .17f) * douce;
        const float versEcho = (prisme && a.echoGenre == 1) ? .28f : (dub && a.echoGenre == 2) ? .30f : 0.f;
        const float versRessort = dub ? .30f : .18f;
        const float ext = (r == 4 ? (dub ? 1.6f : 2.0f) : (dub ? .95f : prisme ? 1.15f : .90f));
        const float eclat = (dub ? .50f : prisme ? .60f : .45f) + .10f * float(idx);
        cloche(note, force, pan, ext, eclat, timbre, 0, versEcho, versRessort);
        if (prisme && r < 4) cloche(note + 12, .055f * douce, pan * .5f, .80f, .85f, Cloche::Verre, 0, versEcho, .08f);
        if (r == 4) {
            cloche(base + gamme(acc, 0), force * .68f, -pan * .2f, ext * .9f, eclat * .75f, timbre, 0, versEcho * .5f, versRessort);
            cloche(base + gamme(acc, 8), force * .56f, pan * .85f, ext, .85f, timbre, int(.032f * kFe), versEcho, versRessort);
            if (prisme) cloche(note + 12, .065f * douce, pan * .6f, 1.5f, .9f, Cloche::Verre, int(.064f * kFe), versEcho, .10f);
        }
    }

    // ------------------------------------------------------------ partitions
    void declencher(int mesure, int c, int total) {
        auto& a = a_;
        const int acc = accordDe(mesure), dc = total / 16;
        if (a.joue == 2) dub(mesure, c, acc, dc);
        else if (a.joue == 1) prisme(mesure, c, acc, dc);
        else if (a.joue == 3 && a.voulu == 3) enfer(mesure, c, dc);
        chantDuLieu(mesure, c, acc, dc);
        if (a.rencontre >= 2) borne_.cas(mesure, c, dc, a.part);
        else if (a.rencontre == 1) combat(mesure, c, acc, dc);
        spheres(mesure, c);
        coeur(c, dc);
        // Avant l'entrée du Dub : trois toms qui descendent vers la barre.
        if (a.voulu == 2 && a.joue != 2 && c >= 13) roulement(c);
        // Avant le retour : la musique du jeu remonte (un peu plus tôt vers Prisme).
        if (a.joue == 2 && a.voulu == 1 && c == 13) { a.cibleFond = 1.f; a.penteFond = 1.f / float(std::max(1, 3 * dc)); }
        else if (a.joue == 2 && a.voulu != 2 && c == 15 && a.cibleFond < 1.f) { a.cibleFond = 1.f; a.penteFond = 1.f / float(std::max(1, dc)); }
    }
    // Une phrase s'étend sur deux mesures. La première paire annonce le lieu,
    // la deuxième lui répond dans un autre registre. Les quatre suivantes
    // rendent la place au mélodica ou au verre dans l'aigu.
    bool tourDuLieu(int mesure) const {
        return a_.niveau < 3.f || ((mesure - a_.mesureEntree) & 4) == 0 || a_.rencontre == 1;
    }
    void chantDuLieu(int mesure, int c, int acc, int dc) {
        auto& a = a_;
        const bool duel = a.rencontre == 1;
        if (!a.joue || a.joue != a.voulu || a.fin || a.matin || a.rencontre >= 2 ||
            (a.envol && !duel) || a.departVol || a.noir > .3f || a.pullT > 0) return;
        const int cycle = (mesure - a.mesureEntree) & 15, lieu = a.variante;
        const bool dub = a.joue == 2, enfer = a.joue == 3;
        if (!enfer && !tourDuLieu(mesure)) return;
        // Pendant une coupure, seules les queues des notes passent dans l'écho.
        if (dub && (a.cibleCoupe < 15000.f || (lieu == 3 && a.niveau >= 4.f && (mesure & 7) == 7))) return;

        const auto& phrase = enfer ? kChantEnfer[lieu] : dub ? kChantDub[lieu] : kChantPrisme[lieu];
        const float u = duel ? .55f + .45f * a.part :
            std::clamp(.19f * (a.niveau - 1.f) + .32f * a.vent.gain + (enfer ? .24f * a.chose : 0.f), 0.f, 1.f);
        for (const auto& note : phrase) {
            if (!note.cases || note.caseDebut != (cycle & 1) * 16 + c) continue;
            const bool appui = note.cases >= 4;
            if (!appui && u < .22f) continue;
            // Une respiration au bout du deuxième tour, sauf face à un gardien.
            if (!duel && (cycle & 7) == 3 && c >= 8) continue;
            const float duree = float(dc * note.cases) / kFe;
            const float gain = (.72f + .38f * u) * (appui ? 1.f : .76f) * (a.confort ? .70f : 1.f);
            const float pan = ((cycle ^ (cycle >> 1)) & 1 ? 1.f : -1.f) * (appui ? .22f : .45f);
            if (enfer) {
                // La Chair ponctue le battement, la Messe enfle à rebours. À
                // l'asile, une boîte à musique se désaccorde près de la Chose.
                const float hauteur = float(kGrappe[mesure & 1][note.degre]);
                if (lieu == 2) {
                    auto& v = libre(a.cloches);
                    v.lancer(hz(24.f + hauteur - .48f * a.chose), .098f * gain, pan, .78f, .34f,
                             Cloche::Verre, 0, 0.f, 0.f);
                    v.crypte = .55f;
                } else {
                    const bool messe = lieu == 1;
                    auto& v = libre(a.tenues);
                    v.lancer({.f = hz(12.f + hauteur), .force = (messe ? .100f : .158f) * gain, .pan = pan,
                              .attaque = messe ? .70f * duree : .006f, .tenue = messe ? .16f * duree : .032f,
                              .relache = messe ? .38f : .13f, .coupeA = messe ? 520.f : 1650.f + 740.f * u,
                              .coupeB = messe ? 1800.f : 360.f, .glisse = messe ? duree : .11f,
                              .desaccord = .006f, .creux = messe ? .68f : .23f, .hp = 185.f});
                    v.crypte = messe ? .70f : .26f;
                }
                continue;
            }

            // Les deux derniers temps changent de direction à la reprise.
            const int reponse = (cycle & 2) ? ((cycle & 8) ? -1 : 1) : 0;
            const int degre = note.degre + (c >= 8 ? reponse : 0);
            const int hauteur = 12 + gamme(acc, degre);
            const float f = gain * (dub ? a.entreeDub : 1.32f * a.attenuationPrisme);
            const float echo = appui && c >= 8 ? .52f : .16f;
            // La forêt et Negril se jouent au maillet. Bois mat d'un côté,
            // lames métalliques doublées d'une octave étouffée de l'autre.
            if (dub ? lieu == 0 : lieu == 2) {
                cloche(hauteur, .205f * f, pan, dub ? .96f : .66f, .40f + .36f * u,
                       dub ? Cloche::Verre : Cloche::Bois, 0, echo, .18f);
                if (dub) cloche(hauteur + 12, .060f * f, -pan, .40f, .48f, Cloche::Bois, 84, .12f);
            } else {
                const bool pince = lieu == 3, cuivre = dub && lieu == 2, flute = lieu == 1;
                const float attaque = pince ? .003f : cuivre ? .025f : flute ? .085f : .042f;
                const float ouverture = (pince ? 3600.f : cuivre ? 2000.f : flute ? 980.f : 1450.f) * (1.f + .54f * u);
                tenue({.f = hz(float(hauteur)), .force = (pince ? .195f : cuivre ? .17f : .130f) * f, .pan = pan,
                       .attaque = attaque, .tenue = pince ? .04f : std::max(.03f, duree - attaque - .09f),
                       .relache = pince ? .24f : .18f, .coupeA = ouverture, .coupeB = pince ? 660.f : ouverture * 1.22f,
                       .glisse = pince ? .10f : .24f, .desaccord = pince ? .001f : .003f,
                       .creux = flute ? .89f : .38f, .vibrato = pince ? 0.f : .0048f,
                       .echo = echo, .ressort = flute ? .38f : .14f, .hp = 220.f,
                       .vibHz = flute ? 4.2f : 5.3f, .timbre = uint8_t(cuivre)});
            }
            // Le gardien faiblit : une réponse harmonisée se rapproche du temps.
            if (duel && appui && a.part > .35f)
                cloche(12 + gamme(acc, degre + 2), .11f * f, -pan, .58f, .50f, Cloche::Bois,
                       a.part < .75f ? 2 * dc : dc, .18f, .16f);
        }
    }

    void roulement(int c, float gain = 1.f) {
        static constexpr float tons[4] = {147.f, 131.f, 110.f, 98.f}, forces[4] = {.24f, .20f, .25f, .29f};
        const int k = std::clamp(c - 12, 0, 3);
        frappe(Frappe::Tom, forces[k] * gain, -.4f + .27f * float(k), 0, tons[k], 0.f, .25f);
    }
    void nappeOrgue(int acc, float duree, float force) {
        for (int k = 0; k < 3; ++k)
            tenue({.f = hz(float(kContretemps[acc][k] - 12)), .force = force, .pan = -.45f + .45f * float(k),
                   .attaque = .32f, .tenue = std::max(.05f, duree - .30f), .relache = .55f,
                   .coupeA = 700.f, .coupeB = 1100.f, .glisse = 1.f, .desaccord = .004f, .creux = .7f, .ressort = .30f});
    }
    void nappeClaire(int acc, float duree, float force, bool grande) {
        const int notes = grande ? 5 : 3;
        for (int k = 0; k < notes; ++k) {
            const int note = k < 3 ? kArpege[acc][k] : k == 3 ? kArpege[acc][0] + 12 : kChantA[acc];
            tenue({.f = hz(float(note)), .force = force * (k < 3 ? 1.f : .7f), .pan = -.6f + 1.2f * float(k) / float(notes - 1),
                   .attaque = grande ? .40f : .30f, .tenue = std::max(.05f, duree - .25f), .relache = .75f,
                   .coupeA = grande ? 3200.f : 2400.f, .coupeB = grande ? 9000.f : 4800.f, .glisse = 1.2f,
                   .desaccord = .0045f, .ressort = .18f});
        }
    }

    void timbalesRoots(int c, float gd) {
        static constexpr float tons[3] = {293.66f, 220.f, 174.61f}, forces[3] = {.28f, .24f, .31f}, pans[3] = {-.42f, .06f, .38f};
        if (c >= 13 && c <= 15) frappe(Frappe::Timbale, forces[c - 13] * gd, pans[c - 13], 0, tons[c - 13], .78f, .30f);
    }

    Stereo ambiancePas() {
        auto& a = a_;
        const float cible = a.joue == 2 && a.variante != 3 && !a.fin ? 1.f : 0.f;
        a.ambGain += (cible - a.ambGain) * (1.f / (1.2f * kFe));
        if (a.ambGain < 1e-4f && cible == 0.f) { a.ambGain = 0.f; return {}; }
        const float per = a.variante == 1 ? 3.6f : a.variante == 2 ? 7.0f : 9.5f;
        a.ambPh += 1.f / (per * kFe); if (a.ambPh >= 1.f) a.ambPh -= 1.f;
        a.ambPh2 += 1.f / ((per * .63f + 1.3f) * kFe); if (a.ambPh2 >= 1.f) a.ambPh2 -= 1.f;
        const float tri = 1.f - 4.f * std::abs(a.ambPh - .5f);
        const float env = .22f + .78f * std::pow(.5f + .5f * tri, 1.6f);
        const float cut = a.variante == 1 ? .045f : a.variante == 2 ? .018f : .030f;
        const float ng = a.ambH.pas(), nd = a.ambH.pas();
        a.ambLg += cut * (ng - a.ambLg); a.ambLd += cut * (nd - a.ambLd);
        const float gain = (a.variante == 1 ? .030f : a.variante == 2 ? .020f : .024f) * env * a.ambGain;
        Stereo y{a.ambLg * gain * 1.6f, a.ambLd * gain * 1.6f};
        if (a.variante >= 1) {
            a.ambBuzz += 1.f / (13.f * kFe); if (a.ambBuzz >= 1.f) a.ambBuzz -= 1.f;
            const float pul = std::exp(-28.f * a.ambBuzz) * (.4f + .6f * (1.f - 4.f * std::abs(a.ambPh2 - .5f)));
            const float fz = a.variante == 1 ? 4300.f : 3900.f;
            y.g += .004f * pul * std::sin(kTau * fz * float(a.horloge) / kFe) * a.ambGain;
            y.d += .004f * pul * std::sin(kTau * (fz * 1.07f) * float(a.horloge) / kFe + 1.3f) * a.ambGain;
        }
        return y;
    }

    void basseLieu(int variante, int mesure, int c, int acc, int dc, float gd, float entree) {
        static constexpr int tierce[4] = {3, 3, 3, 2};
        const int tour = (mesure >> 2) & 1;
        const int racine = kRacine[acc];
        struct N { int c, iv; float dur, f; };
        static constexpr N plage0[] = {{0,0,3.4f,.96f},{6,7,1.6f,.80f},{8,3,2.9f,.92f},{12,5,1.6f,.74f},{14,12,1.7f,.82f}};
        static constexpr N plage1[] = {{0,0,2.7f,.95f},{4,12,1.6f,.82f},{7,2,1.0f,.72f},{8,7,2.9f,.92f},{12,5,1.5f,.76f},{14,7,1.6f,.84f}};
        static constexpr N mont0[] = {{4,0,3.2f,.95f},{8,7,2.6f,.88f},{12,3,1.7f,.80f}};
        static constexpr N mont1[] = {{0,0,2.5f,.96f},{8,7,2.4f,.90f},{12,3,1.6f,.82f},{15,12,1.0f,.72f}};
        static constexpr N king0[] = {{0,0,2.2f,1.f},{4,0,1.4f,.88f},{8,7,2.4f,.96f},{12,3,1.5f,.85f},{15,12,1.0f,.80f}};
        static constexpr N king1[] = {{0,0,2.2f,1.f},{4,12,1.4f,.90f},{8,7,2.4f,.96f},{11,5,1.2f,.80f},{12,3,1.4f,.85f},{14,7,1.6f,.88f}};
        const N* tab = variante == 1 ? (tour ? mont1 : mont0) : variante == 2 ? (tour ? king1 : king0) : (tour ? plage1 : plage0);
        const int nb = variante == 1 ? (tour ? 4 : 3) : variante == 2 ? (tour ? 6 : 5) : (tour ? 6 : 5);
        for (int i = 0; i < nb; ++i) if (tab[i].c == c) {
            int iv = tab[i].iv; if (iv == 3) iv = tierce[acc]; if (iv == 2) iv = tierce[acc] - 1;
            if (iv == 12 && racine + 12 > 0) iv = 10;
            a_.basse.note(hz(float(racine + iv)), int(tab[i].dur * float(dc)), .80f * tab[i].f * entree * gd, 0.f, variante == 2 ? 2 : 1);
        }
    }

    void dubRoots(int mesure, int c, int acc, int dc) {
        auto& a = a_;
        const float n = a.niveau, mesureS = float(16 * dc) / kFe;
        const float gd = a.entreeDub * (a.variante == 2 ? .76f : a.variante == 0 ? .93f : 1.f); // niveau moyen dans les 1,5 dB du Dub actuel
        const int cycle = ((mesure % 8) + 8) % 8;
        const bool vol = a.envol || a.departVol, espaceSeul = vol && !a.batterieRevenue, confortable = a.confort;
        const bool geste = n >= 4.f && !vol && (hasard(mesure, 17) % 8u == 0u || (n >= 4.5f && hasard(mesure, 23) % 4u == 0u));
        a.cibleCoupe = geste ? 850.f + 300.f * float(hasard(mesure, 19) & 255u) / 255.f : 16000.f;
        a.cibleMaigre = geste ? .55f : 0.f;
        if (!espaceSeul && a.variante == 1) { // nyabinghi : cœur, funde sur deux coups, repeater improvisé
            if (c == 0 || c == 8) { frappe(Frappe::Coeur, .58f * gd, 0.f, 0, 47.f, 0.f, .04f); a.retenue = .85f; }
            if (c == 3 || c == 11) frappe(Frappe::Coeur, .34f * gd, .1f, 0, 60.f, 0.f, .03f);
            if (c == 4 || c == 12) frappe(Frappe::Tambour, .42f * gd, -.15f, 0, c == 4 ? 43.f : 49.f, .25f, .18f);
            if ((c == 2 || c == 6 || c == 10 || c == 14 || c == 7 || c == 15) && hasard(mesure, c) % 3u != 0u)
                frappe(Frappe::Timbale, .17f * gd, -.3f + .13f * float(c % 4), 0, 170.f + 28.f * float((hasard(mesure, c + 40) >> 8) % 4u), .30f, .10f);
        }
        if (!espaceSeul && a.variante != 1) {
            if (a.variante == 2 && n >= 3.f && (c == 0 || c == 4 || c == 12)) // steppers
                frappe(Frappe::Caisse, .70f * gd, 0.f, 0, 0.f, .12f, .02f);
            if (c == 8) {
                frappe(Frappe::Caisse, .72f * gd, 0.f, 0, 0.f, 0.f, .02f);
                a.retenue = .95f;
                frappe(Frappe::CercleRoots, .48f * gd, .14f, 0, 0.f, geste ? .95f : (n >= 3.f && (cycle & 3) == 1) ? .68f : .08f, geste ? .32f : .26f);
            }
            if ((c & 1) == 0) {
                const bool surTemps = (c & 3) == 0;
                const int swing = surTemps ? 0 : int(.30f * float(dc));
                const float fCh = ((c == 4 || c == 12) ? .19f : surTemps ? .12f : .085f) * gd * (confortable ? .72f : 1.f);
                if (c == 14 && (cycle == 1 || cycle == 5)) frappe(Frappe::Ouvert, .12f * gd * (confortable ? .70f : 1.f), .32f, swing, 0.f, 0.f, .10f);
                else frappe(Frappe::Charley, fCh, .32f, swing, 0.f, 0.f, .02f);
            }
            if (cycle == 7) timbalesRoots(c, gd);
        }
        if (a.rappel && c >= 13) timbalesRoots(c, gd);
        const float entree = .82f + .18f * lisse(float(mesure - a.mesureEntree) * .5f + float(c) / 32.f);
        const uint8_t stB = a.variante == 2 ? 2 : 1;
        if (espaceSeul) {
            if (c == 0) a.basse.note(hz(float(kRacine[acc])), int(15.4f * float(dc)), .72f, 0.f, stB);
        } else basseLieu(a.variante, mesure, c, acc, dc, gd, entree);
        if (!espaceSeul && !geste && (c == 4 || c == 12)) {
            a.skankCpt = (a.skankCpt + 1) & 3;
            const float fSk = (confortable ? .18f : .25f) * gd, ress = a.skankCpt == 3 ? .72f : 0.f;
            for (int k = 0; k < 3; ++k)
                tenue({.f = hz(float(kContretemps[acc][k])), .force = fSk, .pan = -.44f + .12f * float(k),
                       .attaque = .0015f, .tenue = .020f, .relache = .052f, .coupeA = confortable ? 3200.f : 4400.f,
                       .coupeB = 1050.f, .glisse = .048f, .echo = a.variante == 2 ? .35f : .22f, .ressort = ress, .attente = k * int(.004f * kFe), .hp = 310.f});
        }
        if (!espaceSeul && !geste && (c == 2 || c == 6 || c == 10 || c == 14 || c == 4 || c == 12)) {
            const bool mainD = (c == 4 || c == 12);
            const float fOrg = (mainD ? .105f : .090f) * gd * (confortable ? .80f : 1.f);
            for (int k = 0; k < 3; ++k)
                tenue({.f = hz(float(kContretemps[acc][k] - (mainD ? 0 : 12))), .force = fOrg, .pan = mainD ? .40f : .26f,
                       .attaque = .004f, .tenue = mainD ? .032f : .026f, .relache = mainD ? .048f : .042f,
                       .coupeA = mainD ? 1280.f : 780.f, .coupeB = mainD ? 940.f : 580.f, .glisse = .045f,
                       .creux = .90f, .echo = .32f, .ressort = mainD ? .30f : .16f, .attente = mainD ? 0 : int(.20f * float(dc)), .hp = mainD ? 180.f : 115.f});
        }
        if (!vol && n >= 2.f && mesure % 16 == 0 && c == 0 && hasard(mesure, 29) % 2u == 0u) { // sirène sound-system, douce
            static constexpr float sir[8] = {420.f, 560.f, 720.f, 900.f, 1080.f, 900.f, 720.f, 560.f};
            for (int k = 0; k < 8; ++k)
                tenue({.f = sir[k], .force = .045f * gd, .pan = -.2f + .07f * float(k), .attaque = .06f, .tenue = .22f, .relache = .12f,
                       .coupeA = 900.f, .coupeB = 1400.f, .glisse = .1f, .echo = .8f, .ressort = .1f, .attente = int(.32f * kFe) * k});
        }
        if (!vol && c == 0) { // événements de lieu, discrets et jamais identiques
            if (a.variante == 0) souffle({.duree = mesureS * .9f, .attaque = .45f * mesureS, .relache = .45f * mesureS,
                .f1a = 280.f, .f1b = 900.f, .f2a = 850.f, .f2b = 2300.f, .amorti = .6f, .force = .030f, .panA = -.35f, .panB = .35f, .plafond = 2800.f, .graine = hasard(mesure, 31)});
            else if (a.variante == 2) souffle({.duree = mesureS, .attaque = .5f, .relache = .5f,
                .f1a = 180.f, .f1b = 320.f, .f2a = 500.f, .f2b = 900.f, .amorti = .5f, .force = .018f, .panA = .2f, .panB = -.2f, .plafond = 1200.f, .graine = hasard(mesure, 31)});
        }
        if (!vol && a.variante == 0 && c == 6 && hasard(mesure, 33) % 3u == 0u) // bois qui craque
            souffle({.duree = .16f, .attaque = .01f, .relache = .12f, .f1a = 900.f, .f1b = 240.f, .f2a = 2600.f, .f2b = 700.f, .amorti = .55f, .force = .045f, .panA = -.5f, .panB = -.5f, .graine = hasard(mesure, 33)});
        if (!vol && a.variante == 0 && c == 8 && hasard(mesure, 34) % 4u == 0u) // oiseaux de mer au loin
            tenue({.f = 2900.f + 500.f * float((hasard(mesure, 34) >> 8) % 4u), .force = .018f * gd, .pan = (hasard(mesure, 34) & 1u) ? .8f : -.8f,
                   .attaque = .04f, .tenue = .18f, .relache = .12f, .coupeA = 2600.f, .coupeB = 3200.f, .glisse = .1f, .vibrato = .01f, .echo = .3f, .vibHz = 9.f});
        if (!vol && a.variante == 1 && (c == 2 || c == 6 || c == 10 || c == 14) && hasard(mesure, c + 50) % 2u == 0u) // grenouilles qui se répondent
            tenue({.f = 2100.f + 700.f * float((hasard(mesure, c + 50) >> 8) % 3u), .force = .022f * gd, .pan = (hasard(mesure, c + 50) & 1u) ? .85f : -.85f,
                   .attaque = .02f, .tenue = .10f, .relache = .08f, .coupeA = 2000.f, .coupeB = 2900.f, .glisse = .08f, .echo = .45f});
        if (n >= 3.f && !vol && acc < 2) {
            for (const auto& nt : kTrombone[acc]) if (nt.c == c)
                tenue({.f = hz(float(nt.hauteur)) * .9948f, .force = .105f * nt.force * gd * (confortable ? .78f : 1.f), .pan = -.28f,
                       .attaque = .042f, .tenue = std::max(.05f, nt.duree * float(dc) / kFe - .12f), .relache = .14f,
                       .coupeA = 780.f, .coupeB = 1450.f, .glisse = .14f, .creux = .25f, .vibrato = .0030f,
                       .echo = nt.echo, .ressort = .20f, .hp = 150.f, .vibHz = 4.5f, .timbre = 1});
            for (const auto& nt : kSaxo[acc]) if (nt.c == c)
                tenue({.f = hz(float(nt.hauteur)) * 1.0040f, .force = .095f * nt.force * gd * (confortable ? .78f : 1.f), .pan = .34f,
                       .attaque = .034f, .tenue = std::max(.05f, nt.duree * float(dc) / kFe - .11f), .relache = .13f,
                       .coupeA = 1150.f, .coupeB = 2250.f, .glisse = .12f, .creux = .45f, .vibrato = .0042f,
                       .echo = nt.echo, .ressort = .22f, .hp = 210.f, .vibHz = 4.7f, .timbre = 1});
        }
        if (n >= 3.f && !vol && !tourDuLieu(mesure) && (n >= 3.5f || acc >= 1)) {
            const bool loin = a.variante == 1;
            for (const auto& nt : kMelodicaRoots[acc]) if (nt.c == c)
                tenue({.f = hz(float(nt.hauteur)), .force = (loin ? .075f : .115f) * nt.force * gd * (confortable ? .80f : 1.f), .pan = loin ? .55f : .18f,
                       .attaque = .038f, .tenue = std::max(.06f, nt.duree * float(dc) / kFe - .13f), .relache = .16f,
                       .coupeA = 1750.f, .coupeB = 2350.f, .glisse = .18f, .desaccord = .0028f, .creux = .38f,
                       .vibrato = .0048f, .echo = loin ? .85f : nt.echo, .ressort = .20f, .hp = 240.f, .vibHz = 3.7f});
        }
        if (vol && c == 0 && !(acc & 1))
            tenue({.f = hz(float(kPlane[acc])), .force = .095f * gd, .pan = -.1f, .attaque = .14f, .tenue = .62f * mesureS, .relache = .34f,
                   .coupeA = 1650.f, .coupeB = 2250.f, .glisse = .5f, .desaccord = .003f, .creux = .35f,
                   .vibrato = .0046f, .echo = .72f, .ressort = .30f, .vibHz = 3.6f});
        if (c == 0 && (vol || n >= 3.5f)) nappeOrgue(acc, mesureS, (vol ? .048f : .032f) * gd);
    }

    void dub(int mesure, int c, int acc, int dc) {
        if (a_.variante != 3) { dubRoots(mesure, c, acc, dc); return; }
        auto& a = a_;
        const float n = a.niveau, mesureS = float(16 * dc) / kFe, gd = a.entreeDub;
        const int cycle = ((mesure % 8) + 8) % 8;
        const bool vol = a.envol || a.departVol, espaceSeul = vol && !a.batterieRevenue;
        const bool bureau = n >= 4.f && !vol && a.voulu == 2;
        const bool sansBatterie = bureau && cycle == 2, sansBasse = bureau && cycle == 5 && c < 6, nu = bureau && cycle == 7;
        // Bureau de mixage : mesure 8, tout se ferme ; mesures 5 et 6, tout s'amaigrit.
        a.cibleCoupe = nu ? 16000.f * std::pow(520.f / 16000.f, float(c) / 15.f) : 16000.f;
        a.cibleMaigre = bureau && cycle == 4 && c >= 8 ? 1.f : 0.f;

        // Batterie « one drop » : grosse caisse et cercle ensemble sur le troisième temps.
        if (!espaceSeul && !sansBatterie) {
            if (sansBasse && c == 0) { // la basse se tait : un coup part dans l'écho et le ressort
                frappe(Frappe::Caisse, .56f * gd, 0.f, 0, 0.f, 0.f, .05f);
                frappe(Frappe::Cercle, .44f * gd, -.15f, 0, 0.f, .75f, .60f);
            }
            if (sansBasse && c >= 1 && c <= 3) roulement(c + 12, gd); // et les toms comblent le vide
            if (c == 8) {
                frappe(Frappe::Caisse, .74f * gd, 0.f, 0, 0.f, 0.f, .03f);
                a.retenue = 1.f;
                frappe(Frappe::Cercle, .42f * gd, .12f, 0, 0.f, n >= 3.f && (cycle & 3) == 1 ? .55f : 0.f, n >= 2.5f ? .42f : .16f);
            }
            if (n >= 1.5f && !nu) {
                if ((c & 3) == 0) frappe(Frappe::Charley, ((c == 4 || c == 12) ? .22f : .14f) * gd, .30f, 0, 0.f, 0.f, .03f);
                else if (n >= 2.5f && (c & 3) == 2) frappe(Frappe::Charley, .08f * gd, .30f);
                if (n >= 3.5f && c == 14 && (cycle & 1)) frappe(Frappe::Ouvert, .13f * gd, .30f, 0, 0.f, 0.f, .10f);
            }
            if (c >= 12 && ((n >= 3.f && cycle == 3) || nu)) roulement(c, gd);
        }
        if (a.rappel && c >= 12) roulement(c, gd); // la batterie s'annonce avant de revenir dans l'envol

        // Basse. Elle prend son poids sur les deux premières mesures : pas de marche de volume.
        const float entree = .78f + .22f * lisse(float(mesure - a.mesureEntree) * .5f + float(c) / 32.f);
        if (espaceSeul) {
            if (c == 0) a.basse.note(hz(float(kRacine[acc])), int(15.4f * float(dc)), .68f);
        } else if (!sansBasse && !(c & 1)) {
            for (const auto& nb : kBasse[(mesure >> 2) & 1][acc])
                if (nb.croche == c / 2) a.basse.note(hz(float(nb.hauteur)), int(nb.duree * 2.f * float(dc)), .82f * nb.force * entree);
        }

        // Contretemps : guitare étouffée sur les temps 2 et 4, l'orgue la double.
        if (n >= 2.f && !espaceSeul && !nu && (c == 4 || c == 12)) {
            const bool lance = (n >= 3.f && c == 12 && (acc == 1 || acc == 3)) || (sansBasse && c == 4); // écho lancé une mesure sur deux
            for (int k = 0; k < 3; ++k) {
                const float f = hz(float(kContretemps[acc][k]));
                tenue({.f = f, .force = .24f * gd, .pan = -.42f + .14f * float(k), .attaque = .002f, .tenue = .034f, .relache = .075f,
                       .coupeA = 4200.f, .coupeB = 950.f, .glisse = .065f, .echo = lance ? .85f : .07f, .ressort = .12f});
                if (n >= 2.5f) {
                    tenue({.f = f, .force = .13f * gd, .pan = .45f, .attaque = .004f, .tenue = .05f, .relache = .06f,
                           .coupeA = 1900.f, .coupeB = 1500.f, .glisse = .05f, .creux = .8f, .ressort = .2f});
                    tenue({.f = f, .force = .07f * gd, .pan = .45f, .attaque = .004f, .tenue = .03f, .relache = .05f,
                           .coupeA = 1700.f, .coupeB = 1300.f, .glisse = .05f, .creux = .8f, .ressort = .2f, .attente = dc});
                }
            }
        }

        // Mélodica : deux mesures au cran 3, les quatre ensuite ; dans l'envol, une note qui plane.
        if (n >= 3.f && !vol && !nu && !tourDuLieu(mesure) && !(c & 1) && (n >= 3.5f || acc < 2)) {
            for (const auto& nt : kTheme[acc])
                if (nt.croche == c / 2)
                    tenue({.f = hz(float(nt.hauteur)), .force = .15f * nt.force * gd, .pan = .16f, .attaque = .03f,
                           .tenue = std::max(.04f, nt.duree * 2.f * float(dc) / kFe - .10f), .relache = .09f,
                           .coupeA = 2100.f, .coupeB = 2700.f, .glisse = .12f, .desaccord = .003f, .creux = .35f,
                           .vibrato = .0038f, .echo = .34f, .ressort = .16f});
        }
        if (vol && c == 0 && !(acc & 1))
            tenue({.f = hz(float(kPlane[acc])), .force = .10f * gd, .pan = -.1f, .attaque = .12f, .tenue = .62f * mesureS, .relache = .30f,
                   .coupeA = 1800.f, .coupeB = 2500.f, .glisse = .5f, .desaccord = .003f, .creux = .35f,
                   .vibrato = .0045f, .echo = .70f, .ressort = .30f});

        // Espace : nappe d'orgue grave au cran 4,5 et pendant tout l'envol.
        if (c == 0 && (vol || (n >= 4.5f && !nu))) nappeOrgue(acc, mesureS, (vol ? .055f : .040f) * gd);
    }

    void prisme(int mesure, int c, int acc, int dc) {
        auto& a = a_;
        const float n = a.niveau, mesureS = float(16 * dc) / kFe, ap = a.attenuationPrisme;
        if (a.motifEnvol) {
            // Autre morceau : cascade qui monte sur trois octaves, d'un côté à l'autre.
            const int k = (c % 8) + 2 * (c / 8) + (mesure & 1);
            // Niveaux relevés de 3 dB à la finition (kEnvolPrisme) : le sommet était le passage
            // le moins fort de toute la musique (contrôle : -25 dB, contre -21 pendant la montée).
            cloche(arpege(acc, k) + ((c & 1) ? 12 : 0), .135f * kEnvolPrisme * ap, (c & 1) ? .6f : -.6f, .55f, .85f, Cloche::Verre, 0, .40f, .05f);
            if (!(c & 3)) cloche(arpege(acc, (c / 4) % 3) - 12, .10f * kEnvolPrisme * ap, 0.f, 1.3f, .25f, Cloche::Verre, 0, .10f, .10f);
            if (c == 0) nappeClaire(acc, mesureS, .062f * kNappeEnvolPrisme, true);
            return;
        }
        const bool chant = tourDuLieu(mesure);
        const int motif = kMotifA[a.variante][c / 2];
        if (n >= 1.f && !(c & 1) && motif >= 0) {
            const int note = arpege(acc, motif);
            cloche(note, (chant ? .116f : .17f) * ap, -.35f, .80f, .40f + .08f * (n - 1.f), Cloche::Verre, 0, n >= 1.5f ? .42f : 0.f, .04f);
            if (!chant && n >= 4.5f) cloche(note + 12, .085f * ap, .10f, .5f, .7f, Cloche::Verre, 0, .30f, 0.f);
        }
        if (n >= 2.f && (!chant || (kReponsePrisme[a.variante] >> c & 1u)))
            cloche(arpege(acc, kMotifB[c]) + 12, .10f * ap, .45f, .45f, n >= 2.5f ? .95f : .55f, Cloche::Verre, 0, n >= 2.5f ? .32f : 0.f, 0.f);
        if (n >= 3.f) {
            const uint32_t h = hasard(mesure, c);
            if (h % (n >= 3.5f ? 2u : 3u) == 0u) // plus serré au demi-cran suivant
                cloche(arpege(acc, int((h >> 8) % 6u)) + 24, .068f * ap, (float((h >> 16) & 255u) / 127.5f - 1.f) * .8f, .34f, .9f,
                       Cloche::Verre, 0, .45f, 0.f);
        }
        if (n >= 3.5f && !chant) {
            if (c == 0) cloche(kChantA[acc], .115f * ap, -.2f, 2.0f, .7f, Cloche::Verre, 0, .50f, .10f);
            if (c == 10) cloche(kChantB[acc], .095f * ap, .2f, 1.6f, .7f, Cloche::Verre, 0, .50f, .10f);
        }
        if (n >= 4.f && c == 0) nappeClaire(acc, mesureS, .046f, false);
    }

    // ------------------------------------------- voyage astral, corps, Enfer
    static bool actif(const Souffle& v) { return v.actif; }
    static bool actif(const Voix& v) { return v.actif; }
    static bool actif(const Chant& v) { return v.actif; }

    void souffle(const Air& r) { libre(a_.souffles).lancer(r); }
    void coupCorps(Frappe::Type t, float force, float ton, int attente, float crypte) {
        auto& v = libre(a_.corps);
        v.lancer(t, force, 0.f, attente, ton, 0.f, 0.f);
        v.crypte = crypte;
    }
    void glas(float demiTons, float force, float pan, int attente = 0) {
        auto& v = libre(a_.cloches);
        v.lancer(hz(demiTons), force, pan, 5.f, .55f, Cloche::Glas, attente, 0.f, 0.f);
        v.crypte = .75f;
    }
    void chant(float note, float force, float pan, float secondes, int attente, bool proche) {
        auto& v = libre(a_.chants);
        v.lancer(hz(note), force, pan, secondes, attente);
        v.proche = proche;
    }
    void grappe(int mesure, float duree, float force, int voix) {
        for (int k = 0; k < voix; ++k) {
            const float f = hz(float(kGrappe[mesure & 1][k]));
            libre(a_.voix).lancer({.duree = duree, .attaque = .42f * duree, .relache = .5f * duree, .fa = f, .fb = f * .994f, .fc = f * .972f, .sommet = .5f,
                                   .voyelleA = 0.f, .voyelleB = 1.5f, .force = force, .pan = -.75f + .5f * float(k), .sec = .30f, .crypte = .60f, .vibrato = .005f,
                                   .attente = int(.07f * kFe) * k, .graine = hasard(mesure, 40 + k)});
        }
    }

    // La musique du jeu, relue sur la bande : ralentie (Enfer) ou à l'envers (fin).
    Stereo musiqueEffondree(Stereo base) {
        auto& a = a_;
        bande_.ecrire(base);
        if (!a.bande) return base;
        a.allure += std::clamp(a.cibleAllure - a.allure, -a.penteAllure, a.penteAllure);
        a.phPleure += .31f / kFe; if (a.phPleure >= 1.f) a.phPleure -= 1.f;
        const float pleure = a.bande == 1 ? .014f * (1.f - 4.f * std::abs(a.phPleure - .5f)) * lisse((1.f - a.allure) * 3.f) : 0.f;
        Stereo b = bande_.lire(a.allure * (1.f - std::abs(pleure)));
        a.gDirect += std::clamp(a.cDirect - a.gDirect, -a.penteBande, a.penteBande);
        a.gBande += std::clamp(a.cBande - a.gBande, -a.penteBande, a.penteBande);
        a.sourdBande += std::clamp(a.cibleSourd - a.sourdBande, -1.f / (1.4f * kFe), 1.f / (1.4f * kFe));
        if ((a.horloge & 15u) == 0u) sombre_.regler(std::round(17000.f * std::pow(520.f / 17000.f, a.sourdBande)));
        const Stereo s = sombre_.bas(b);
        const float m = lisse(a.sourdBande * 8.f);
        b.g += m * (s.g - b.g); b.d += m * (s.d - b.d);
        // Ralentie, elle descend sous ce qui s'entend : on retire ce qui ne ferait que prendre de la place.
        a.hpG += .0046f * (b.g - a.hpG); a.hpD += .0046f * (b.d - a.hpD);
        const float mh = lisse((1.f - a.allure) * 2.f);
        b.g -= mh * a.hpG; b.d -= mh * a.hpD;
        const float gd = lisse(a.gDirect), gb = lisse(a.gBande) * (1.f - .80f * a.noir);
        if (a.gBande <= 0.f && a.cBande <= 0.f && a.gDirect >= 1.f) {
            a.bande = 0; a.allure = a.cibleAllure = 1.f; a.sourdBande = a.cibleSourd = 0.f;
        }
        return {base.g * gd + b.g * gb, base.d * gd + b.d * gb};
    }

    // Objet noir pris : la musique est saisie là où elle en est, et sa bande ralentit
    // jusqu'à la barre. Au premier échantillon rien ne change : aucune coupure.
    void saisirBande(int mode) {
        auto& a = a_;
        if (!a.bande) { bande_.saisir(); a.allure = 1.f; a.gDirect = 0.f; a.gBande = 1.f; a.hpG = a.hpD = 0.f; sombre_ = {}; a.sourdBande = 0.f; }
        a.bande = mode; a.cDirect = 0.f; a.cBande = 1.f;
    }
    float allureEnfer() const { return .5f * std::exp2(-(.18f + .30f * (std::clamp(a_.niveau, 1.f, 5.f) - 1.f)) / 12.f); }
    void effondrer(int index, int total) {
        auto& a = a_;
        saisirBande(1);
        a.penteAllure = .55f / float(std::max(int(.45f * kFe), total - index));
        a.penteBande = 1.f / (1.1f * kFe);
        a.tSortie = a.sortieMin = 0;
    }
    void quitterEnfer(int mesure, int vers = 0) {
        auto& a = a_;
        const bool sommet = a.envol, enchaine = vers != 0;
        a.tSortie = 0; a.sortieMin = int((sommet ? 1.f : .45f) * kFe);
        a.avale = 0.f;
        if (a.joue != 3) { a.cDirect = 1.f; a.cBande = 0.f; } // pris et perdu dans la même mesure
        else { a.cBande = sommet ? 0.f : .45f; a.penteBande = 1.f / (.7f * kFe); }
        // Le vent se lève, et retombe quand la musique revenue reprend la place.
        const float f = enchaine ? (sommet ? .105f : .055f) : (sommet ? .150f : .060f);
        const float d = enchaine ? 3.2f : (sommet ? 5.2f : 3.0f);
        souffle({.duree = d, .attaque = .55f, .relache = enchaine ? 2.0f : (sommet ? 3.0f : 2.0f), .f1a = 260.f, .f1b = 480.f, .f2a = 620.f, .f2b = 1500.f,
                 .amorti = .42f, .force = f, .panA = -.7f, .panB = .5f, .crypte = .25f, .plafond = 2600.f, .graine = hasard(mesure, 60), .proche = true});
        souffle({.duree = d - .5f, .attaque = .9f, .relache = enchaine ? 1.6f : (sommet ? 2.6f : 1.6f), .f1a = 420.f, .f1b = 330.f, .f2a = 1100.f, .f2b = 760.f,
                 .amorti = .22f, .force = .55f * f, .panA = .7f, .panB = -.6f, .crypte = .25f, .plafond = 2600.f, .graine = hasard(mesure, 61), .proche = true});
    }
    void reglerEnfer() { // toutes les 64 trames
        auto& a = a_;
        const bool dedans = a.voulu == 3;
        const float n = std::clamp(a.niveau, 1.f, 5.f);
        a.ciblePresent = dedans ? 1.f : 0.f;
        if (a.joue == 3 && !dedans) a.tSortie += 64;
        if (dedans && a.bande == 1) {
            a.cibleAllure = a.envol ? .41f : allureEnfer();
            if (a.joue == 3) a.penteAllure = .10f / kFe; // d'un niveau à l'autre : un lent glissement
            a.cibleSourd = a.envol ? 1.f : .42f + .13f * (n - 1.f);
            a.cBande = a.envol ? .22f : 1.f - .11f * (n - 1.f);
        }
        a.bourdon.cible = dedans ? kNiveauEnfer * (a.envol ? .28f : .22f + .014f * (n - 1.f)) : 0.f;
        a.bourdon.cibleF = a.envol ? 36.71f : n >= 3.f ? 51.91f : 55.f;
        a.bourdon.cibleFaux = !dedans ? 0.f : a.envol ? 1.f : std::clamp((n - 1.5f) / 2.f, 0.f, 1.f);
        a.bourdon.ouvert = a.envol ? .8f : .16f * (n - 1.f);
        // La Chose : plus fort quand elle est près, et quand la boule ne l'éclaire plus.
        a.approche += .0030f * ((a.revient ? 1.f : 0.f) - a.approche);
        const float c = dedans ? a.chose : 0.f;
        a.grondement.cible = kNiveauEnfer * (a.confort ? .35f : 1.f) * (1.f - .85f * a.noir) *
            (.22f * c * (.62f + .38f * a.approche) + .11f * a.avale);
        a.avale *= .9992f; // environ une seconde et demie
        a.cibleSpheres = a.astral && a.joue == 0 && a.voulu == 0 && !a.fin ? 1.f : 0.f;
    }

    void enfer(int mesure, int c, int dc) {
        auto& a = a_;
        const float n = a.niveau, mesureS = float(16 * dc) / kFe;
        const int cycle = ((mesure % 4) + 4) % 4;
        const bool vol = a.envol, montre = !a.confort;
        if (a.noir > .3f) return; // le raté laisse le noir

        // Une respiration, une mesure pour inspirer, une pour expirer. Pas la sienne.
        if (n >= 1.5f && !vol && c == 0) {
            const bool dedans = !(mesure & 1);
            const float cote = (cycle & 2) ? .55f : -.55f;
            souffle({.duree = dedans ? 1.35f : 1.65f, .attaque = dedans ? .95f : .30f, .relache = dedans ? .30f : 1.2f, .courbe = dedans ? 1.3f : 1.f,
                     .f1a = dedans ? 480.f : 560.f, .f1b = dedans ? 720.f : 300.f, .f2a = dedans ? 1500.f : 1300.f, .f2b = dedans ? 2300.f : 700.f,
                     .amorti = .5f, .force = .034f + .004f * n, .panA = cote, .panB = cote * .6f, .crypte = .35f, .graine = hasard(mesure, 1)});
        }
        // Grand tambour : une frappe toutes les deux mesures, puis à chaque mesure dans la gorge.
        const auto tambour = [&](float force, float ton, int attente = 0) {
            auto& v = libre(a.frappes); v.lancer(Frappe::Tambour, force * kNiveauEnfer, 0.f, attente, ton, 0.f, 0.f); v.crypte = .50f;
        };
        if (vol) {
            if (c == 0) tambour(.46f, 43.f);
            if (c == 12 && (mesure & 1)) tambour(.27f, 49.f);
        } else if (n >= 2.5f && c == 0 && !(mesure & 1)) tambour(.28f + .04f * (n - 2.5f), 46.f);

        // Chuchotements : d'une oreille à l'autre, jamais un mot.
        if (montre && n >= 3.f && !vol && (c == 3 || (c == 10 && n >= 3.5f))) {
            const uint32_t h = hasard(mesure, c);
            const float cote = (h & 1u) ? .92f : -.92f;
            souffle({.duree = .9f + .6f * float((h >> 4) & 255u) / 255.f, .attaque = .06f, .relache = .25f, .f1a = 620.f, .f1b = 480.f, .f2a = 2300.f, .f2b = 1900.f,
                     .amorti = .30f, .force = .046f, .panA = cote, .panB = cote * .5f, .crypte = .22f, .syllabes = 6.5f, .graine = h});
        }
        // Plainte : une voix qui tombe, loin derrière les murs.
        if (montre && n >= 3.5f && !vol && c == 6 && cycle == 1) {
            const float f = hz(12.f - .4f);
            libre(a.voix).lancer({.duree = 3.0f, .attaque = .7f, .relache = 1.5f, .fa = f * .94f, .fb = f, .fc = f * .79f, .sommet = .3f, .voyelleA = 0.f, .voyelleB = 1.2f,
                                  .force = .060f, .pan = .5f, .sec = .12f, .crypte = .60f, .vibrato = .014f, .rauque = .15f, .graine = hasard(mesure, 5)});
        }
        // Cris : très loin, noyés dans la crypte.
        if (montre && (n >= 4.f || vol) && c == 2 && (vol ? (mesure & 1) == 0 : cycle == 3)) {
            const uint32_t h = hasard(mesure, 7);
            const float f = 430.f + 190.f * float((h >> 8) & 255u) / 255.f;
            libre(a.voix).lancer({.duree = 1.5f + .7f * float((h >> 16) & 255u) / 255.f, .attaque = .10f, .relache = .9f, .fa = f * .72f, .fb = f, .fc = f * .52f, .sommet = .28f,
                                  .voyelleA = 1.4f, .voyelleB = 2.f, .force = .075f, .pan = (h & 1u) ? .8f : -.8f, .sec = .05f, .crypte = .62f, .vibrato = .022f, .rauque = .45f, .graine = h});
        }
        // Chœur en grappe : deux voix au niveau 4, quatre au sommet.
        if (c == 0 && (vol || n >= 4.f)) grappe(mesure, 2.3f * mesureS, vol ? .060f : .034f, vol ? 4 : 2);
    }

    // Musique des sphères : trois voix qui se relaient sous la musique du jeu.
    void spheres(int mesure, int c) {
        auto& a = a_;
        if (a.cibleSpheres <= 0.f) return;
        const int k = ((mesure % 8) + 8) % 8;
        if (c == 0) chant(float(kSpheres[k]), .039f, (k & 1) ? .55f : -.55f, 5.4f, 0, false);
        if (c == 8 && (k & 1)) chant(float(kSpheres[(k + 3) % 8] + 12), .013f, (k & 2) ? -.8f : .8f, 4.2f, 0, false);
        if (c == 4 && !(k & 3)) chant(k ? 7.f : 12.f, .036f, 0.f, 7.0f, 0, false);
    }

    // ------------------------------------------- gardiens et trouvailles
    // Tant qu'un gardien est là, des tambours et une basse poussent la musique ; plus il faiblit, plus ça serre.
    void combat(int mesure, int c, int acc, int dc) {
        auto& a = a_;
        const float f = (a.confort ? .60f : .80f) + .30f * a.part; const int cycle = ((mesure % 4) + 4) % 4;
        if (a.joue == 2) { // steppers : la grosse caisse sur chaque temps, et la sirène au bout de quatre mesures
            if ((c & 3) == 0) frappe(Frappe::Caisse, .36f * f);
            if (a.part > .35f && (c & 1)) frappe(Frappe::Charley, .055f * f, -.25f);
            if (cycle == 3 && c == 8) sirene(.045f * f, 520.f, 1.7f);
        } else if (a.voulu == 3) { // la peau, et un archet qui gratte
            static constexpr uint16_t peau = 0b0001010001001001; // 0, 3, 6, 10, 12
            if (peau >> c & 1u) { auto& v = libre(a.frappes); v.lancer(Frappe::Tambour, (c ? .15f : .24f) * f, c & 2 ? .3f : -.2f, 0, c ? 62.f : 44.f, 0.f, 0.f); v.crypte = .45f; }
            if (!(c & 3)) { static constexpr float note[4] = {0.f, 1.f, 0.f, -2.f}; auto& v = libre(a.tenues); v.lancer({.f = hz(note[c >> 2] + (cycle == 3 ? 1.f : 0.f)), .force = .070f * f, .pan = -.25f, .attaque = .008f, .tenue = .05f, .relache = .14f, .coupeA = 1100.f, .coupeB = 300.f, .glisse = .15f, .desaccord = .010f}); v.crypte = .40f; }
        } else {
            static constexpr uint16_t fut = 0b0100100001001001; // 0, 3, 6, 11, 14
            if (fut >> c & 1u) frappe(Frappe::Tom, (c ? .17f : .26f) * f, -.35f + .05f * float(c), 0, c == 0 ? 82.f : c & 1 ? 110.f : 98.f, 0.f, .10f);
            if (!(c & 1)) tenue({.f = hz(float(kRacine[acc] + (c == 14 ? 12 : 0))), .force = .115f * f, .pan = 0.f, .attaque = .003f, .tenue = .045f, .relache = .07f, .coupeA = 1300.f + 900.f * a.part, .coupeB = 260.f, .glisse = .09f, .desaccord = .005f});
            if (a.part > .4f && (c & 3) == 2) frappe(Frappe::Ouvert, .060f * f, .35f);
            if (a.part > .7f && (c & 1)) frappe(Frappe::Charley, .060f * f, -.3f);
        }
        (void)dc;
    }
    void sirene(float force, float f, float secondes) { // la sirène des sound-systems ; en Confort, une seule montée douce
        const bool doux = a_.confort;
        a_.bips.lancer({.onde = Bip::Triangle, .a = f, .b = doux ? 1.25f * f : 1.7f * f, .force = doux ? .6f * force : force, .pan = .3f, .duree = secondes, .attaque = .06f, .courbe = .5f, .crypte = .75f, .lfo = doux ? 0.f : 5.2f, .prof = doux ? 0.f : 3.2f});
    }
    void cuivres(const float* notes, int n, float force, float attaque, float tient, float relache, float ouvre) {
        for (int k = 0; k < n; ++k) { auto& v = libre(a_.tenues); v.lancer({.f = hz(notes[k]), .force = force, .pan = n > 1 ? -.5f + float(k) / float(n - 1) : 0.f, .attaque = attaque, .tenue = tient, .relache = relache, .coupeA = 320.f, .coupeB = ouvre, .glisse = 1.1f * attaque + .05f, .desaccord = .0045f, .creux = .2f, .ressort = .12f, .timbre = 1}); v.crypte = .35f; }
    }
    void fait(const Geste& e, int acc) { // rencontre::Dit::Sorte
        auto& a = a_;
        const bool enfer = a.voulu == 3, dub = a.voulu == 2; const float d = a.confort ? .65f : 1.f, p = .6f * e.x;
        const Cloche::Timbre t = dub ? Cloche::Bois : Cloche::Verre; const int base = dub ? 12 : 24;
        const auto sourd = [&](float force, float ton, float ecart = 0.f) { auto& v = libre(a.frappes); v.lancer(Frappe::Tambour, force * d, .4f * p, int(ecart * kFe), ton, 0.f, 0.f); v.crypte = .35f; };
        switch (e.genre) {
            case 0: { // le voilà
                static constexpr float clair[3] = {-12.f, -5.f, 0.f}, noir[3] = {-12.f, -11.f, -6.f};
                cuivres(enfer ? noir : clair, 3, .105f * d, .75f, .55f, 1.3f, enfer ? 900.f : 2300.f);
                for (int k = 0; k < 4; ++k) sourd(.24f + .07f * float(k), 44.f + 3.f * float(k & 1), .21f * float(k));
                if (dub) { sirene(.060f * d, 430.f, 2.2f); for (int k = 0; k < 5; ++k) frappe(Frappe::Timbale, (.14f + .03f * float(k)) * d, -.5f + .25f * float(k), int(.107f * kFe) * k, 294.f - 24.f * float(k), .5f, .3f); }
                else if (enfer) { glas(-.3f, .17f * d, -.3f); glas(5.7f, .11f * d, .4f, int(.42f * kFe)); }
                else for (int k = 0; k < 10; ++k) cloche(12 + gamme(acc, k), (.05f + .012f * float(k)) * d, k & 1 ? .6f : -.6f, .9f, .8f, Cloche::Verre, int(.082f * kFe) * k, .35f, .10f);
                break; }
            case 1: { // touché : le coup sonne, et la série monte
                a.coups = a.horloge - a.dernierCoup < unsigned(6.f * kFe) ? std::min(a.coups + 1, 9) : 0; a.dernierCoup = a.horloge;
                sourd(.27f, enfer ? 58.f : 74.f); frappe(Frappe::Cercle, .26f * d, p, 0, 0.f, dub ? .35f : 0.f, .25f);
                if (enfer) glas(float(kGlas[std::max(0, 8 - a.coups)]) + 12.f, .11f * d, p);
                else { const int n = base + gamme(acc, a.coups); cloche(n, .24f * d, p, 1.0f, .75f, t, 0, .30f, .20f); cloche(n + 7, .10f * d, -p, .7f, .8f, t, int(.045f * kFe), .30f, .10f); }
                break; }
            case 2: cloche(43, .085f * d, p, .22f, .95f, Cloche::Verre); frappe(Frappe::CercleRoots, .20f * d, p); break; // il est à l'abri
            case 3: { // cassé
                frappe(Frappe::Cercle, .30f * d, p); a.bips.lancer({.onde = Bip::Grain, .a = 13000.f, .b = 2600.f, .force = .085f * d, .pan = p, .duree = .26f, .courbe = 2.4f, .crypte = .25f});
                for (int k = 0; k < 4; ++k) cloche(base + 12 + gamme(acc, 6 - k - (k > 1)), (.11f - .015f * float(k)) * d, p + .2f * float(k) - .3f, .35f, .95f, t, int(.034f * kFe) * k, .20f, .08f);
                break; }
            case 4: cloche(base + gamme(acc, 4), .15f * d, p, .7f, .7f, t, 0, .25f, .1f); cloche(base + gamme(acc, 7), .15f * d, p, .9f, .7f, t, int(.07f * kFe), .25f, .1f); break;
            case 5: frappe(Frappe::CercleRoots, .40f * d, p, 0, 0.f, 0.f, .30f); cloche(base + gamme(acc, 2), .15f * d, p, .5f, .8f, Cloche::Bois, 0, .15f, .15f); break; // renvoyé
            case 6: // il a mal
                coupCorps(Frappe::Sourd, .50f * d, 0.f, 0, .45f); a.bips.lancer({.onde = Bip::Triangle, .a = 208.f, .b = 78.f, .force = .13f * d, .duree = .48f, .attaque = .006f, .courbe = .9f, .crypte = .35f, .lfo = 11.f, .prof = 1.2f});
                break;
            case 7: a.bips.lancer({.onde = Bip::Sinus, .a = enfer ? 520.f : 1250.f, .b = enfer ? 130.f : 420.f, .force = .040f * d, .pan = p, .duree = .24f, .attaque = .012f, .courbe = 1.1f, .crypte = .45f}); break;
            case 8: { // vaincu : do majeur, enfin
                static constexpr float accord[5] = {-9.f, 3.f, 7.f, 10.f, 15.f}; static constexpr int8_t monte[9] = {15, 19, 22, 27, 31, 34, 39, 43, 46};
                cuivres(accord, 5, .085f * d, .05f, 1.1f, 1.9f, 3400.f); sourd(.44f, 46.f); sourd(.22f, 60.f, .16f); sourd(.30f, 46.f, .32f);
                for (int k = 0; k < 9; ++k) cloche(monte[k] - (dub ? 12 : 0), .15f * d, k & 1 ? .55f : -.55f, 1.6f, .75f, t, int(.074f * kFe) * k, .35f, .15f);
                a.bips.lancer({.onde = Bip::Grain, .a = 20000.f, .b = 12000.f, .force = .060f * d, .pan = .1f, .duree = 2.6f, .attaque = .004f, .courbe = 3.2f, .crypte = .3f}); // la cymbale
                break; }
            case 9: { static constexpr float bas[3] = {-5.f, 0.f, 3.f}; cuivres(bas, 3, .075f * d, .12f, .5f, 1.4f, 700.f); for (int k = 0; k < 4; ++k) cloche(base + gamme(acc, 4 - k), .12f * d, .3f - .2f * float(k), .9f, .3f, Cloche::Bois, int(.17f * kFe) * k, 0.f, .25f); sourd(.24f, 42.f, .5f); break; }
            default: break;
        }
    }
    // bonus::Loot de 0 à 15 ; 20 un éclat, 21 deux charmes se présentent, 22 un charme gardé, 23 un souffle, 24 le jeton passe, 25 le jeton est pris, 26 plein cœur, 27 cinq de suite.
    void butinPris(const Geste& e, int acc) {
        auto& a = a_;
        const bool dub = a.voulu == 2; const float d = a.confort ? .7f : 1.f, p = .6f * e.x; const Cloche::Timbre t = dub ? Cloche::Bois : Cloche::Verre; const int base = dub ? 12 : 24;
        const auto bip = [&](Bip::Onde o, float f1, float f2, float force, float duree, float attente = 0.f, float courbe = 1.2f, float crypte = .3f, float lfo = 0.f, float prof = 0.f) {
            a.bips.lancer({.onde = o, .a = f1, .b = f2, .force = force * d, .pan = p, .duree = duree, .attaque = .004f, .courbe = courbe, .attente = attente, .crypte = crypte, .lfo = lfo, .prof = prof}); };
        const auto note = [&](int degre, float force, float quand, float tient = .8f) { cloche(base + gamme(acc, degre), force * d, p, tient, .8f, t, int(quand * kFe), .30f, .12f); };
        if (e.genre < 16) { note(3, .15f, 0.f, .5f); note(5, .15f, .055f, .5f); note(7, .17f, .11f, 1.1f); } // une trouvaille : trois notes, puis son bruit à elle
        switch (e.genre) {
            case 0: bip(Bip::Triangle, 82.f, 247.f, .15f, .55f, .10f, .6f); break;                                        // la vitre grandit
            case 1: bip(Bip::Triangle, 988.f, 2960.f, .055f, .30f, .10f, .8f); break;                                      // elle rapetisse
            case 2: for (int k = 0; k < 3; ++k) { note(7 + k, .15f, .17f + .09f * float(k), .6f); frappe(Frappe::CercleRoots, .22f * d, -.4f + .4f * float(k), int((.17f + .09f * float(k)) * kFe)); } break; // trois boules
            case 3: bip(Bip::Grain, 900.f, 9000.f, .12f, .55f, .05f, .7f, .4f); bip(Bip::Triangle, 65.f, 130.f, .13f, .5f, .05f); break; // le feu prend
            case 4: for (int k = 0; k < 5; ++k) note(k + 2, .085f, .14f + .022f * float(k), 1.3f); break;                  // le filet : une corde grattée
            case 5: bip(Bip::Triangle, 440.f, 82.f, .13f, .95f, .08f, .5f); break;                                         // le temps s'étire
            case 6: bip(Bip::Quart, 165.f, 1320.f, .055f, .42f, .08f, .5f); bip(Bip::Grain, 2500.f, 16000.f, .045f, .42f, .08f, .5f); break; // tout file
            case 7: souffle({.duree = .85f, .attaque = .80f, .relache = .04f, .courbe = 2.f, .f1a = 500.f, .f1b = 1700.f, .f2a = 1500.f, .f2b = 5200.f, .amorti = .6f, .force = .055f * d, .panA = -.4f, .panB = .4f, .graine = a.horloge | 1u, .proche = true}); note(2, .13f, .85f); break; // à l'envers
            case 8: bip(Bip::Sinus, 160.f, 640.f, .14f, .10f, .12f, .8f); bip(Bip::Sinus, 640.f, 130.f, .14f, .16f, .24f, .8f); break; // ça colle
            case 9: bip(Bip::Sinus, 220.f, 440.f, .10f, .75f, .08f, .5f, .4f, 9.f, 2.4f); break;                            // l'aimant
            case 10: { auto& v = libre(a.frappes); v.lancer(Frappe::Tambour, .42f * d, p, int(.12f * kFe), 58.f, 0.f, 0.f); v.crypte = .5f; bip(Bip::Triangle, 110.f, 98.f, .12f, .7f, .12f); break; } // la grosse boule
            case 11: bip(Bip::Sinus, 1320.f, 98.f, .085f, .70f, .08f, .5f, .5f); { auto& v = libre(a.frappes); v.lancer(Frappe::Tambour, .26f * d, p, int(.76f * kFe), 49.f, 0.f, 0.f); v.crypte = .4f; } break; // tout pèse
            case 12: souffle({.duree = 1.7f, .attaque = .25f, .relache = 1.3f, .f1a = 620.f, .f1b = 260.f, .f2a = 1900.f, .f2b = 700.f, .amorti = .7f, .force = .060f * d, .panA = -.3f, .panB = .5f, .crypte = .4f, .graine = a.horloge | 1u, .proche = true}); break; // le coton
            case 13: for (int k = 0; k < 4; ++k) { frappe(Frappe::Ouvert, .12f * d, .3f, int((.11f + .214f * float(k)) * kFe)); for (int j = 0; j < 3; ++j) tenue({.f = hz(float(kContretemps[acc][j] + (k & 1 ? 12 : 0))), .force = .075f * d, .pan = -.4f + .4f * float(j), .attaque = .003f, .tenue = .05f, .relache = .10f, .coupeA = 5200.f, .coupeB = 1800.f, .glisse = .1f, .desaccord = .006f, .ressort = .15f, .attente = int((.11f + .214f * float(k)) * kFe)}); } break; // la boule disco
            case 14: for (int k = 0; k < 8; ++k) note(k + 1, .10f, .15f + .058f * float(k), .8f); break;                    // l'arc-en-ciel
            case 15: for (int k = 0; k < 9; ++k) bip(Bip::Sinus, 900.f + 137.f * float((k * 5) % 9), 1500.f + 190.f * float((k * 5) % 9), .045f, .05f, .12f + .075f * float(k) + .02f * float(k % 3), 1.1f, .6f); break; // la pluie
            case 20: { // un éclat : à la suite, ils font une gamme
                a.serie = a.horloge - a.dernierEclat < unsigned(.7f * kFe) ? std::min(a.serie + 1, 12) : 0; a.dernierEclat = a.horloge;
                cloche(base + 12 + gamme(acc, a.serie) - (a.serie > 7 ? 12 : 0), .080f * d, p, .45f, .95f, t, 0, .22f, .06f); break; }
            case 21: { static constexpr float suspendu[4] = {-2.f, 5.f, 12.f, 17.f}; for (int k = 0; k < 4; ++k) { auto& v = libre(a.tenues); v.lancer({.f = hz(suspendu[k]), .force = .045f * d, .pan = -.6f + .4f * float(k), .attaque = .7f, .tenue = 1.9f, .relache = 1.6f, .coupeA = 500.f, .coupeB = 1900.f, .glisse = 1.8f, .desaccord = .005f, .vibrato = .003f}); v.crypte = .4f; } note(4, .10f, .30f, 1.4f); note(6, .10f, .62f, 1.4f); break; }
            case 22: { static constexpr float ouvert[5] = {-9.f, 3.f, 10.f, 15.f, 19.f}; cuivres(ouvert, 5, .060f * d, .03f, .8f, 1.7f, 2600.f); auto& v = libre(a.frappes); v.lancer(Frappe::Tambour, .34f * d, 0.f, 0, 48.f, 0.f, 0.f); v.crypte = .5f; static constexpr int8_t haut[5] = {27, 31, 34, 39, 43}; for (int k = 0; k < 5; ++k) cloche(haut[k] - (dub ? 12 : 0), .14f * d, k & 1 ? .4f : -.4f, 1.5f, .8f, t, int(.06f * kFe) * k, .30f, .15f); break; }
            case 23: { // un souffle de plus : on respire
                souffle({.duree = 1.3f, .attaque = .95f, .relache = .30f, .f1a = 420.f, .f1b = 820.f, .f2a = 1300.f, .f2b = 2700.f, .amorti = .6f, .force = .075f * d, .crypte = .2f, .graine = a.horloge | 1u, .proche = true});
                static constexpr float chaud[4] = {3.f, 10.f, 15.f, 19.f}; for (int k = 0; k < 4; ++k) { auto& v = libre(a.tenues); v.lancer({.f = hz(chaud[k]), .force = .050f * d, .pan = -.45f + .3f * float(k), .attaque = .85f, .tenue = .5f, .relache = 1.8f, .coupeA = 400.f, .coupeB = 2100.f, .glisse = 1.f, .desaccord = .004f}); v.crypte = .35f; } note(7, .12f, 1.0f, 1.8f); break; }
            case 24: for (int k = 0; k < 3; ++k) { bip(Bip::Quart, hz(27.f), hz(27.f), .040f, .07f, .30f * float(k), .6f, .35f); bip(Bip::Quart, hz(34.f), hz(34.f), .040f, .10f, .30f * float(k) + .08f, .8f, .35f); } break; // le jeton clignote au loin
            case 25: bip(Bip::Carre, hz(31.f), hz(31.f), .085f, .06f, 0.f, .4f, .2f); bip(Bip::Carre, hz(43.f), hz(43.f), .085f, .45f, .06f, 1.2f, .2f); bip(Bip::Triangle, 62.f, 500.f, .14f, .55f, .16f, .4f, .2f); break; // glissé dans la fente
            case 26: { const int r = std::min(int(e.rang), 5); cloche(base + 12 + gamme(acc, r), .13f * d, p, .9f, .95f, t, 0, .30f, .10f); cloche(base + 12 + gamme(acc, r + 2), .070f * d, -p, .7f, .95f, t, int(.05f * kFe), .30f, .10f); break; }
            case 27: for (int k = 0; k < 6; ++k) cloche(base + 12 + gamme(acc, k), .11f * d, k & 1 ? .5f : -.5f, .9f, .95f, t, int(.045f * kFe) * k, .35f, .12f); bip(Bip::Grain, 1200.f, 12000.f, .10f, .50f, 0.f, .7f, .4f); { auto& v = libre(a.frappes); v.lancer(Frappe::Tambour, .34f * d, 0.f, 0, 52.f, 0.f, 0.f); v.crypte = .4f; } break;
            case 28: { static constexpr float tons[6] = {0.f, 4.f, 8.f, 6.f, 10.f, 14.f}; for (int k = 0; k < 6; ++k) { cloche(36.f + tons[k], .12f * d, k & 1 ? .4f : -.4f, .8f, .95f, Cloche::Verre, int((.075f * float(k) + (k > 2 ? .06f : 0.f)) * kFe), .35f, .10f); bip(Bip::Quart, hz(24.f + tons[k]), hz(24.f + tons[k]), .030f, .10f, .075f * float(k) + (k > 2 ? .06f : 0.f), .8f, .4f); } break; } // un clin d'œil
            default: break;
        }
    }

    // Le cœur, sur le temps : deux bruits, soixante-dix par minute. En Enfer, il s'affole au niveau 4,5.
    void coeur(int c, int dc) {
        auto& a = a_;
        float f = 0.f;
        bool vite = false;
        if (a.tOuv >= 0 || a.rencontre >= 2) return; // l'ouverture a le sien ; dans une salle d'arcade, plus personne n'a de corps
        if (a.voulu == 3) {
            if (a.noir > .3f) return;
            f = kNiveauEnfer * (a.envol ? .24f : .31f + .020f * a.niveau);
            vite = !a.envol && a.niveau >= 4.5f;
        }
        if (a.fin) f = a.tFin >= 0 ? 0.f : .20f;                 // réintégré : un cœur calme
        else f = std::max(f, .50f * lisse(a.ciblePenombre * 1.4f)); // la pénombre : on n'entend que lui
        if (f < .02f) return;
        const int p = vite ? c % 4 : c % 8;
        if (p == 0) coupCorps(Frappe::Coeur, f, 47.f, 0, .10f);
        if (p == (vite ? 2 : 3)) coupCorps(Frappe::Coeur, .62f * f, 60.f, 0, .08f);
        (void)dc;
    }

    // ---- L'ouverture et la fin : son corps, hors de la mesure. ----
    void debutOuverture(float secondes) {
        auto& a = a_;
        if (secondes <= 0.f) { // passée d'un clic : l'air s'ouvre maintenant
            if (a.tOuv >= 0 && !a.ouvert) { a.tOuv = 0; a.dOuv = -1; }
            return;
        }
        if (a.tFin >= 0) finirFin();
        if (a.tOuv >= 0 && a.tOuv < int(.3f * kFe)) { a.dOuv = int(secondes * kFe); return; } // annoncée deux fois
        a.tOuv = 0; a.dOuv = int(secondes * kFe); a.coeurOuv = 0; a.ouvert = false;
        a.cibleRecul = secondes < 3.f ? .8f : 1.f; a.penteRecul = 1.f / (.9f * kFe); // on recommence : la musique s'écarte sans disparaître
        if (a.horloge < unsigned(kFe)) a.recul = 1.f; // tout premier départ : la musique n'a pas encore commencé
    }
    void ouvrirAir() {
        auto& a = a_;
        a.ouvert = true;
        souffle({.duree = 2.6f, .attaque = .45f, .relache = 1.9f, .f1a = 340.f, .f1b = 1500.f, .f2a = 900.f, .f2b = 5200.f,
                 .amorti = .8f, .force = .085f, .panA = -.25f, .panB = .25f, .crypte = .30f, .graine = 17u, .proche = true});
        for (int k = 0; k < 6; ++k) chant(float(kOuvre[k]), k < 2 ? .075f : .055f, -.7f + .28f * float(k), 4.6f + .2f * float(k), int(.09f * kFe) * k, true);
        a.vibration.cible = 0.f;
        a.cibleRecul = 0.f; a.penteRecul = 1.f / (2.1f * kFe);
    }
    void debutFin() {
        auto& a = a_;
        a.tOuv = -1; a.vibration.cible = 0.f;
        a.tFin = 0; a.dFin = std::max(1, int(cDureeFin_.load(std::memory_order_relaxed) * kFe)); a.choc = false;
        const float d = float(a.dFin) / kFe;
        if (!a.confort && a.bande != 1) { // la musique elle-même est aspirée à l'envers
            saisirBande(2);
            a.cibleAllure = -1.5f; a.penteAllure = 2.5f / (.55f * d * kFe); a.cibleSourd = 0.f; a.penteBande = 1.f / (.5f * kFe);
        }
        souffle({.duree = d + .03f, .attaque = d, .relache = .03f, .courbe = 2.2f, .f1a = 240.f, .f1b = 1300.f, .f2a = 700.f, .f2b = 4200.f,
                 .amorti = .6f, .force = a.confort ? .06f : .13f, .panA = -.4f, .panB = 0.f, .crypte = .15f, .graine = 91u, .proche = true});
    }
    void chocSourd() {
        auto& a = a_;
        a.choc = true;
        a.vibration.cible = 0.f;
        coupCorps(Frappe::Sourd, a.confort ? .40f : .54f, 0.f, 0, .45f);
        coupCorps(Frappe::Tambour, a.confort ? .15f : .24f, 38.f, 0, .35f);
        // Une longue note grave : la, son octave et sa quinte, presque sans aigu.
        static constexpr float notes[3] = {-12.f, 0.f, -5.f}, forces[3] = {.21f, .11f, .075f};
        for (int k = 0; k < 3; ++k) {
            auto& v = libre(a.notesCorps);
            v.lancer({.f = hz(notes[k]), .force = forces[k], .pan = 0.f, .attaque = .55f, .tenue = 3.0f, .relache = 13.f,
                      .coupeA = 620.f, .coupeB = 210.f, .glisse = 6.f, .desaccord = .0032f, .attente = int(.10f * kFe)});
            v.crypte = .25f;
        }
        // La musique est restée de l'autre côté : très loin, puis à peine plus près.
        a.recul = std::max(a.recul, .55f); a.cibleRecul = 1.f; a.penteRecul = 1.f / (.12f * kFe);
        if (a.bande) { a.cDirect = 1.f; a.cBande = 0.f; a.penteBande = 1.f / (.12f * kFe); }
    }
    void finirFin() {
        auto& a = a_;
        a.tFin = -1; a.vibration.cible = 0.f; a.voileAspire = 1.f;
        if (a.bande == 2) { a.cDirect = 1.f; a.cBande = 0.f; a.penteBande = 1.f / (.25f * kFe); }
        a.cibleRecul = 0.f; a.penteRecul = 1.f / (1.2f * kFe);
    }
    void corpsQuiParle() { // à chaque échantillon : suit l'ouverture ou la fin en cours
        auto& a = a_;
        if (a.tOuv >= 0) {
            const float q = a.dOuv > 0 ? float(a.tOuv) / float(a.dOuv) : 1.f;
            if (!a.ouvert) {
                // Le cœur, cinquante-huit par minute, comme le corps de l'image.
                if (a.dOuv > 0 && a.coeurOuv == 0) coupCorps(Frappe::Coeur, .56f, 47.f, 0, .12f);
                if (a.dOuv > 0 && a.coeurOuv == int(.31f * kFe)) coupCorps(Frappe::Coeur, .36f, 60.f, 0, .10f);
                if (++a.coeurOuv >= int(60.f / 58.f * kFe)) a.coeurOuv = 0;
                // L'état vibratoire monte d'une octave, de plus en plus serré.
                const float u = std::min(1.f, q / .53f);
                a.vibration.f = 55.f * std::exp2(1.2f * u * u); a.vibration.coupe = 170.f + 900.f * u * u; a.vibration.tremble = 6.f + 15.f * u;
                a.vibration.cible = .085f + .155f * u * u;
                if (q >= .53f) ouvrirAir();
            }
            if (++a.tOuv > (a.dOuv > 0 ? a.dOuv : int(1.7f * kFe)) && a.ouvert) { a.tOuv = -1; }
        }
        if (a.tFin >= 0) {
            const float u = std::min(1.f, float(a.tFin) / float(a.dFin));
            if (!a.choc) {
                a.voileAspire = 1.f - .75f * lisse(u * 1.6f); // aspiré, il passe à travers la musique
                a.vibration.f = 82.41f * std::exp2(1.4f * u * u); a.vibration.coupe = 240.f + 1500.f * u * u; a.vibration.tremble = 9.f + 14.f * u;
                a.vibration.cible = (a.confort ? .05f : .11f) * u * u;
                if (a.tFin >= a.dFin) chocSourd();
            } else a.voileAspire = std::min(1.f, a.voileAspire + 1.f / (.2f * kFe));
            if (++a.tFin > a.dFin + int(1.6f * kFe)) {
                a.tFin = -1; a.cibleRecul = .10f; a.penteRecul = 1.f / (5.5f * kFe);
            }
        }
    }

    // Le bas astral, le corps et la crypte : ajoutés après la musique et ses filtres.
    Stereo horsMusique(float versCrypte, float dehors) {
        auto& a = a_;
        a.present += std::clamp(a.ciblePresent - a.present, -1.f / (1.9f * kFe), 1.f / (.6f * kFe));
        if (a.resteNoir > 0) { --a.resteNoir; a.noir += (1.f - a.noir) * (1.f / (.045f * kFe)); }
        else a.noir += (0.f - a.noir) * (1.f / (.38f * kFe));
        const float couche = .80f * lisse(a.present) * (1.f - .85f * a.noir);
        Stereo y = a.versCorps; a.versCorps = {};
        for (auto& v : a.souffles) if (v.actif) {
            const float x = v.pas() * (v.r.proche ? 1.f : couche);
            y.g += x * v.pG * v.r.sec; y.d += x * v.pD * v.r.sec; versCrypte += x * v.r.crypte;
        }
        for (auto& v : a.voix) if (v.actif) {
            const float x = v.pas() * couche;
            y.g += x * v.pG * v.r.sec; y.d += x * v.pD * v.r.sec; versCrypte += x * v.r.crypte;
        }
        float milieu = 0.f;
        for (auto& v : a.corps) if (v.actif()) { const float x = v.pas(); milieu += x; versCrypte += x * v.crypte; }
        for (auto& v : a.notesCorps) if (v.actif) { const float x = v.pas(); milieu += x; versCrypte += x * v.crypte; }
        const float b = a.bourdon.pas(), g = a.grondement.pas(), t = a.vibration.pas();
        milieu += b + g + t; versCrypte += .10f * b + .30f * g + .12f * t;
        float perdu = 0.f; const Stereo bips = a.bips.pas(perdu, versCrypte), lieu = chez_.pas(dehors, versCrypte);
        y.g += bips.g + lieu.g; y.d += bips.d + lieu.d;
        const Stereo v = a.vent.pas(a.confort);
        const Stereo c = crypte_.pas(versCrypte);
        y.g += milieu + c.g + v.g; y.d += milieu + c.d + v.d;
        return y;
    }
};

} // namespace tripson
