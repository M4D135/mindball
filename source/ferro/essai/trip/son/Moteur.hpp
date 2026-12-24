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
    enum Type : uint8_t { Coup, Rate, Objet, Fin, Ouverture, Passage, Fond };
    Type type = Coup;
    int genre = 0;
    float niveau = 0, x = 0, y = 0;
    bool change = false;
};

class Moteur {
public:
    // ------------------------------------------------------------ fil du jeu
    void etat(int genre, float niveau, bool envol, float penombre, bool retour, bool fin) {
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
    void objet(int genre) { pousser({Geste::Objet, genre}); }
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
    void passage(float pan, bool joueur) { pousser({Geste::Passage, 0, 0.f, std::clamp(pan, -1.f, 1.f), 0.f, joueur}); }
    void fondTouche(int genre, float x, float y) { pousser({Geste::Fond, genre, 0.f, std::clamp(x, -1.f, 1.f), std::clamp(y, -1.f, 1.f)}); }

    // --------------------------------------------------------- fil de sortie
    // Vrai tant qu'un trip tient la musique : les anciens filtres de capsule se taisent.
    bool occupe() const { return a_.joue != 0 || a_.voulu != 0; }
    float fond() const { return lisse(a_.fondU); }

    void remettre() { // hors lecture seulement
        a_ = {}; echo_.vider(); ressort_.vider(); voile_ = {}; lointain_ = {}; bureau_ = {};
        crypte_.vider(); bande_.vider(); sombre_ = {};
        cGenre_ = 0; cNiveau_ = 0; cEnvol_ = false; cPenombre_ = 0;
        cFin_ = cAstral_ = cRevient_ = false; cChose_ = 0;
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
        const float basse = a.basse.pas(a.retenue);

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
        a.spheres += std::clamp(a.cibleSpheres - a.spheres, -1.f / (1.2f * kFe), 1.f / (2.5f * kFe));
        for (auto& v : a.chants) if (v.actif) {
            const float x = v.pas() * (v.proche ? 1.f : lisse(a.spheres));
            Stereo& ou = v.proche ? a.versCorps : trip;
            ou.g += .60f * x * v.pG; ou.d += .60f * x * v.pD; versCrypte += .55f * x;
        }

        // Musique du jeu : voilée avant l'entrée du Dub, puis elle cède la place.
        if (a.fondU != a.cibleFond) a.fondU += std::clamp(a.cibleFond - a.fondU, -a.penteFond, a.penteFond);
        const bool avantDub = (a.voulu == 2 && a.joue != 2) || (a.joue == 2 && a.cibleFond == 0.f && a.fondU > 0.f);
        if (avantDub) a.voile = std::min(1.f, a.voile + a.penteVoile);
        else if (a.joue == 2) a.voile = 0.f;
        else a.voile = std::max(0.f, a.voile - 1.f / (.25f * kFe));
        if ((a.horloge & 15u) == 0u) voile_.regler(std::round(17000.f * std::pow(380.f / 17000.f, a.voile)));
        const Stereo voilee = voile_.bas(base);
        const float mv = lisse(a.voile * 6.f), f = lisse(a.fondU);
        // Le niveau du Dub suit la place qu'il a prise : aucune marche, et le Prisme n'est pas touché.
        if (a.entreeDub < 1.f) a.entreeDub = std::min(1.f, a.entreeDub + a.penteEntreeDub);
        const float gt = (1.f - (1.f - kNiveauDub) * (1.f - f)) * (a.joue == 2 ? a.entreeDub : 1.f);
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
        a.versLointain = .16f * a.penombre * (tout.g + tout.d);
        // Ce qui n'est pas dans la musique : le bas astral et son corps. Jamais voilé.
        const Stereo hors = horsMusique(versCrypte);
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
        float niveau = 0;
        bool envol = false, batterieRevenue = false, rappel = false, motifEnvol = false;
        int tEnvol = 0;
        float fondU = 1, cibleFond = 1, penteFond = 1.f / (.43f * kFe);
        float entreeDub = 1, penteEntreeDub = 0; bool depuisPenombre = false;
        float voile = 0, penteVoile = 1.f / (.5f * kFe);
        float penombre = 0, ciblePenombre = 0, versLointain = 0;
        float coupeBureau = 16000, cibleCoupe = 16000, maigre = 0, cibleMaigre = 0, basG = 0, basD = 0;
        float retenue = 0;
        Basse basse;
        std::array<Cloche, 40> cloches{};
        std::array<Tenue, 28> tenues{};
        std::array<Frappe, 14> frappes{};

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
        float recul = 0, cibleRecul = 0, penteRecul = 1.f / (.25f * kFe), voileAspire = 1;
    } a_;
    Echo echo_;
    Ressort ressort_;
    Crypte crypte_;
    Bande bande_;
    Filtre voile_, lointain_, bureau_, sombre_;
    const float kRetenue_ = chute(.11f);

    // Consignes et file de gestes : un écrivain (le jeu), un lecteur (la sortie).
    std::atomic<int> cGenre_{0};
    std::atomic<float> cNiveau_{0}, cPenombre_{0}, cChose_{0}, cDureeFin_{1.72f}; // 1,72 s : le choc de l'image (sortie.metal, 86 % de 2 s)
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
    void reglerEcho(int genre, int total) {
        if (a_.echoGenre != genre) echo_.vider();
        a_.echoGenre = genre;
        if (genre == 2) { // croche pointée lente : les répétitions tombent entre les temps
            echo_.retard = .375f * float(total); echo_.retour = .50f; echo_.croise = 0.f;
            echo_.aigu = pole(2300.f); echo_.grave = pole(190.f); echo_.pleurage = .0016f;
        } else {
            echo_.retard = .1875f * float(total); echo_.retour = .42f; echo_.croise = 1.f;
            echo_.aigu = pole(7500.f); echo_.grave = pole(320.f); echo_.pleurage = 0.f;
        }
    }

    // --------------------------------------------------- consignes et gestes
    void consignes(int mesure, int index, int total) {
        auto& a = a_;
        const int g = cGenre_.load(std::memory_order_relaxed);
        a.niveau = cNiveau_.load(std::memory_order_relaxed);
        a.ciblePenombre = cPenombre_.load(std::memory_order_relaxed);
        a.fin = cFin_.load(std::memory_order_relaxed);
        a.astral = cAstral_.load(std::memory_order_relaxed);
        a.confort = cConfort_.load(std::memory_order_relaxed);
        a.chose = cChose_.load(std::memory_order_relaxed);
        a.revient = cRevient_.load(std::memory_order_relaxed);
        if (!a.fin && a.tFin >= 0) finirFin(); // on recommence : la fin s'arrête là
        if (!a.fin && a.tFin < 0 && a.tOuv < 0 && a.cibleRecul > 0.f) { a.cibleRecul = 0.f; a.penteRecul = 1.f / (1.2f * kFe); }
        if (g != a.voulu) {
            const int avant = a.voulu;
            a.voulu = g;
            if (g == 3) effondrer(index, total);
            else if (avant == 3) quitterEnfer(mesure);
            // Le voile se ferme juste à temps pour la barre de mesure.
            if (g == 2 && a.joue != 2) a.penteVoile = 1.f / float(std::max(4800, total - index));
        }
        const bool vol = cEnvol_.load(std::memory_order_relaxed) && a.joue != 0;
        if (vol && !a.envol) debutEnvol(mesure, index, total);
        a.envol = vol;
        Geste e;
        while (tirer(e)) traiter(e, mesure, index, total);
        reglerEnfer();
    }

    void barre(int mesure, int total) { // premier échantillon d'une mesure
        auto& a = a_;
        // Après l'envol d'Enfer, le vent a au moins une seconde à lui avant la musique.
        const bool attendre = a.joue == 3 && a.voulu == 0 && a.tSortie < a.sortieMin;
        if (a.voulu != a.joue && !attendre) {
            if (a.joue == 3 && a.voulu != 3) { a.cDirect = 1.f; a.cBande = 0.f; a.penteBande = 1.f / (.95f * kFe); }
            // Sortie du Dub : la basse tient une dernière note qui s'éteint sous la
            // musique du jeu revenue. Le grave redescend en deux mesures, pas en une.
            if (a.joue == 2) a.basse.note(hz(float(kRacine[accordDe(mesure)])), total, .70f, 1.0f);
            a.joue = a.voulu; a.mesureEntree = mesure;
            if (a.joue == 2) { a.entreeDub = a.depuisPenombre ? kEntreeDubPenombre : kEntreeDub; a.penteEntreeDub = (1.f - a.entreeDub) / float(std::max(1, total)); }
            else a.entreeDub = 1.f;
            if (a.joue == 1 || a.joue == 2) reglerEcho(a.joue, total);
            a.batterieRevenue = a.rappel = false;
        }
        // La musique ralentie reprend sur la barre : elle reste fausse, mais en mesure.
        if (a.bande == 1 && a.joue == 3) bande_.repartir();
        a.cibleFond = a.joue == 2 ? 0.f : 1.f;
        a.penteFond = a.joue == 2 ? 1.f / (.43f * kFe) : std::max(a.penteFond, 1.f / (.10f * kFe));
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
                    cloche(12 + gamme(acc, degre), .34f * f, e.x * .5f, .95f, .6f, Cloche::Bois, 0, 0.f, .22f);
                    retoursDub(degre, mesure, index, total, .34f * f, e.x == 0.f ? .5f : e.x);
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
                    frappe(Frappe::Sourd, .50f, 0.f, 0, 0.f, 0.f, .45f);
                    cloche(12 + gamme(acc, 0), .30f, 0.f, 1.0f, .5f, Cloche::Bois, 0, 0.f, .25f);
                    retoursDub(0, mesure, index, total, .30f, .5f);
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
        }
    }

    // ------------------------------------------------------------ partitions
    void declencher(int mesure, int c, int total) {
        auto& a = a_;
        const int acc = accordDe(mesure), dc = total / 16;
        if (a.joue == 2) dub(mesure, c, acc, dc);
        else if (a.joue == 1) prisme(mesure, c, acc, dc);
        else if (a.joue == 3 && a.voulu == 3) enfer(mesure, c, dc);
        spheres(mesure, c);
        coeur(c, dc);
        // Avant l'entrée du Dub : trois toms qui descendent vers la barre.
        if (a.voulu == 2 && a.joue != 2 && c >= 13) roulement(c);
        // Avant le retour : la musique du jeu remonte sur la dernière case.
        if (a.joue == 2 && a.voulu != 2 && c == 15) { a.cibleFond = 1.f; a.penteFond = 1.f / float(dc); }
    }
    void roulement(int c) {
        static constexpr float tons[4] = {147.f, 131.f, 110.f, 98.f}, forces[4] = {.24f, .20f, .25f, .29f};
        const int k = std::clamp(c - 12, 0, 3);
        frappe(Frappe::Tom, forces[k], -.4f + .27f * float(k), 0, tons[k], 0.f, .25f);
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

    void dub(int mesure, int c, int acc, int dc) {
        auto& a = a_;
        const float n = a.niveau, mesureS = float(16 * dc) / kFe;
        const int cycle = ((mesure % 8) + 8) % 8;
        const bool vol = a.envol, espaceSeul = vol && !a.batterieRevenue;
        const bool bureau = n >= 4.f && !vol && a.voulu == 2;
        const bool sansBatterie = bureau && cycle == 2, sansBasse = bureau && cycle == 5 && c < 6, nu = bureau && cycle == 7;
        // Bureau de mixage : mesure 8, tout se ferme ; mesures 5 et 6, tout s'amaigrit.
        a.cibleCoupe = nu ? 16000.f * std::pow(520.f / 16000.f, float(c) / 15.f) : 16000.f;
        a.cibleMaigre = bureau && cycle == 4 && c >= 8 ? 1.f : 0.f;

        // Batterie « one drop » : grosse caisse et cercle ensemble sur le troisième temps.
        if (!espaceSeul && !sansBatterie) {
            if (sansBasse && c == 0) { // la basse se tait : un coup part dans l'écho et le ressort
                frappe(Frappe::Caisse, .56f, 0.f, 0, 0.f, 0.f, .05f);
                frappe(Frappe::Cercle, .44f, -.15f, 0, 0.f, .75f, .60f);
            }
            if (sansBasse && c >= 1 && c <= 3) roulement(c + 12); // et les toms comblent le vide
            if (c == 8) {
                frappe(Frappe::Caisse, .74f, 0.f, 0, 0.f, 0.f, .03f);
                a.retenue = 1.f;
                frappe(Frappe::Cercle, .42f, .12f, 0, 0.f, n >= 3.f && (cycle & 3) == 1 ? .55f : 0.f, n >= 2.5f ? .42f : .16f);
            }
            if (n >= 1.5f && !nu) {
                if ((c & 3) == 0) frappe(Frappe::Charley, (c == 4 || c == 12) ? .22f : .14f, .30f, 0, 0.f, 0.f, .03f);
                else if (n >= 2.5f && (c & 3) == 2) frappe(Frappe::Charley, .08f, .30f);
                if (n >= 3.5f && c == 14 && (cycle & 1)) frappe(Frappe::Ouvert, .13f, .30f, 0, 0.f, 0.f, .10f);
            }
            if (c >= 12 && ((n >= 3.f && cycle == 3) || nu)) roulement(c);
        }
        if (a.rappel && c >= 12) roulement(c); // la batterie s'annonce avant de revenir dans l'envol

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
                tenue({.f = f, .force = .24f, .pan = -.42f + .14f * float(k), .attaque = .002f, .tenue = .034f, .relache = .075f,
                       .coupeA = 4200.f, .coupeB = 950.f, .glisse = .065f, .echo = lance ? .85f : .07f, .ressort = .12f});
                if (n >= 2.5f) {
                    tenue({.f = f, .force = .13f, .pan = .45f, .attaque = .004f, .tenue = .05f, .relache = .06f,
                           .coupeA = 1900.f, .coupeB = 1500.f, .glisse = .05f, .creux = .8f, .ressort = .2f});
                    tenue({.f = f, .force = .07f, .pan = .45f, .attaque = .004f, .tenue = .03f, .relache = .05f,
                           .coupeA = 1700.f, .coupeB = 1300.f, .glisse = .05f, .creux = .8f, .ressort = .2f, .attente = dc});
                }
            }
        }

        // Mélodica : deux mesures au cran 3, les quatre ensuite ; dans l'envol, une note qui plane.
        if (n >= 3.f && !vol && !nu && !(c & 1) && (n >= 3.5f || acc < 2)) {
            for (const auto& nt : kTheme[acc])
                if (nt.croche == c / 2)
                    tenue({.f = hz(float(nt.hauteur)), .force = .15f * nt.force, .pan = .16f, .attaque = .03f,
                           .tenue = std::max(.04f, nt.duree * 2.f * float(dc) / kFe - .10f), .relache = .09f,
                           .coupeA = 2100.f, .coupeB = 2700.f, .glisse = .12f, .desaccord = .003f, .creux = .35f,
                           .vibrato = .0038f, .echo = .34f, .ressort = .16f});
        }
        if (vol && c == 0 && !(acc & 1))
            tenue({.f = hz(float(kPlane[acc])), .force = .10f, .pan = -.1f, .attaque = .12f, .tenue = .62f * mesureS, .relache = .30f,
                   .coupeA = 1800.f, .coupeB = 2500.f, .glisse = .5f, .desaccord = .003f, .creux = .35f,
                   .vibrato = .0045f, .echo = .70f, .ressort = .30f});

        // Espace : nappe d'orgue grave au cran 4,5 et pendant tout l'envol.
        if (c == 0 && (vol || (n >= 4.5f && !nu))) nappeOrgue(acc, mesureS, vol ? .055f : .040f);
    }

    void prisme(int mesure, int c, int acc, int dc) {
        auto& a = a_;
        const float n = a.niveau, mesureS = float(16 * dc) / kFe;
        if (a.motifEnvol) {
            // Autre morceau : cascade qui monte sur trois octaves, d'un côté à l'autre.
            const int k = (c % 8) + 2 * (c / 8) + (mesure & 1);
            // Niveaux relevés de 3 dB à la finition (kEnvolPrisme) : le sommet était le passage
            // le moins fort de toute la musique (contrôle : -25 dB, contre -21 pendant la montée).
            cloche(arpege(acc, k) + ((c & 1) ? 12 : 0), .135f * kEnvolPrisme, (c & 1) ? .6f : -.6f, .55f, .85f, Cloche::Verre, 0, .40f, .05f);
            if (!(c & 3)) cloche(arpege(acc, (c / 4) % 3) - 12, .10f * kEnvolPrisme, 0.f, 1.3f, .25f, Cloche::Verre, 0, .10f, .10f);
            if (c == 0) nappeClaire(acc, mesureS, .062f * kNappeEnvolPrisme, true);
            return;
        }
        if (n >= 1.f && !(c & 1)) {
            const int note = arpege(acc, kMotifA[c / 2]);
            cloche(note, .17f, -.35f, .80f, .40f + .08f * (n - 1.f), Cloche::Verre, 0, n >= 1.5f ? .42f : 0.f, .04f);
            if (n >= 4.5f) cloche(note + 12, .085f, .10f, .5f, .7f, Cloche::Verre, 0, .30f, 0.f);
        }
        if (n >= 2.f)
            cloche(arpege(acc, kMotifB[c]) + 12, .10f, .45f, .45f, n >= 2.5f ? .95f : .55f, Cloche::Verre, 0, n >= 2.5f ? .32f : 0.f, 0.f);
        if (n >= 3.f) {
            const uint32_t h = hasard(mesure, c);
            if (h % (n >= 3.5f ? 2u : 3u) == 0u) // plus serré au demi-cran suivant
                cloche(arpege(acc, int((h >> 8) % 6u)) + 24, .068f, (float((h >> 16) & 255u) / 127.5f - 1.f) * .8f, .34f, .9f,
                       Cloche::Verre, 0, .45f, 0.f);
        }
        if (n >= 3.5f) {
            if (c == 0) cloche(kChantA[acc], .115f, -.2f, 2.0f, .7f, Cloche::Verre, 0, .50f, .10f);
            if (c == 10) cloche(kChantB[acc], .095f, .2f, 1.6f, .7f, Cloche::Verre, 0, .50f, .10f);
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
    void quitterEnfer(int mesure) {
        auto& a = a_;
        const bool sommet = a.envol;
        a.tSortie = 0; a.sortieMin = int((sommet ? 1.f : .45f) * kFe);
        a.avale = 0.f;
        if (a.joue != 3) { a.cDirect = 1.f; a.cBande = 0.f; } // pris et perdu dans la même mesure
        else { a.cBande = sommet ? 0.f : .45f; a.penteBande = 1.f / (.7f * kFe); }
        // Le vent se lève, et retombe quand la musique du jeu est revenue.
        const float f = sommet ? .150f : .060f;
        souffle({.duree = sommet ? 5.2f : 3.0f, .attaque = .55f, .relache = sommet ? 3.0f : 2.0f, .f1a = 260.f, .f1b = 480.f, .f2a = 620.f, .f2b = 1500.f,
                 .amorti = .42f, .force = f, .panA = -.7f, .panB = .5f, .crypte = .25f, .plafond = 2600.f, .graine = hasard(mesure, 60), .proche = true});
        souffle({.duree = sommet ? 4.6f : 2.6f, .attaque = .9f, .relache = sommet ? 2.6f : 1.6f, .f1a = 420.f, .f1b = 330.f, .f2a = 1100.f, .f2b = 760.f,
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

    // Le cœur, sur le temps : deux bruits, soixante-dix par minute. En Enfer, il s'affole au niveau 4,5.
    void coeur(int c, int dc) {
        auto& a = a_;
        float f = 0.f;
        bool vite = false;
        if (a.tOuv >= 0) return; // l'ouverture a le sien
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
    Stereo horsMusique(float versCrypte) {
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
        const Stereo c = crypte_.pas(versCrypte);
        y.g += milieu + c.g; y.d += milieu + c.d;
        return y;
    }
};

} // namespace tripson
