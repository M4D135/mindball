// Le jeu de l'essai « Ricochey Trip » : le couloir, les objets qui viennent à la
// vitre, l'envol et ce que la partie signale au son. La règle elle-même est dans
// Trip.hpp ; ici on ne fait que la brancher sur la vraie simulation du jeu.
// Repère des objets et des ondes : celui du rendu (x vers la droite, y vers le
// bas, z = profondeur dans la section courante, en cm), comme fx::Effets::position.
#pragma once
#include "Trip.hpp"
#include "humain/Reglages.hpp"
#include "humain/PiloteHumain.hpp"
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace jeutrip {

// --- Réglages de l'essai, tous au même endroit. ---
inline constexpr std::uint64_t kGraine = 20261222ULL; // même couloir à chaque partie : on peut comparer
inline constexpr int kPremiere = 1;          // la section 0 du jeu est très claire : on part de la suivante
inline constexpr int kPalier = 0;            // vitesses et vitre de la première section du jeu, pour tout l'essai
// Valeurs de départ de l'atelier « main humaine » (humain/Reglages.hpp), Mac à la
// souris : boule à 900 cm/s, vitre de 250 cm, angle de renvoi à 70 %, aller-retour
// de 5 temps de musique (2,14 s) joueur arrêté. Pour le pouce : humain::kDepartPouce.
inline constexpr humain::Depart kDepart = humain::kDepartSouris;
inline constexpr float kFond = humain::mur(kDepart); // cm : demi-tour de la boule quand rien ne l'arrête
                                             // (964 cm ; 34 m dans le jeu, 16 m dans la première version de l'essai)
inline constexpr float kFondMur = 60.f;       // cm : un mur juste derrière le voile renvoie lui-même la boule, jusqu'à cette distance (0,13 s de plus)
inline constexpr float kVoileVient = .40f, kVoilePart = .22f; // s : le voile se tend et se retire en fondu
inline constexpr float kVoileCalme = .60f;    // s : après un choc, il est redevenu lisse
inline constexpr float kMursReviennent = 1.1f; // s : à l'atterrissage, les murs se referment autour de leurs ouvertures
// Quand le joueur avance, les morceaux viennent sur l'œil : à moins de kEclatLoin cm ils rapetissent, jusqu'à kEclatReste à
// kEclatPres. Ils gardent ainsi à peu près leur taille à l'image au lieu de la remplir (jusqu'à quatre éclairs par seconde).
inline constexpr float kEclatLoin = 900.f, kEclatPres = 200.f, kEclatReste = .15f;
inline constexpr float kVieEclat = 1.05f;     // s : les morceaux d'un obstacle cassé
inline constexpr float kTenueDepart = 5.f;   // s : la première boule attend sur la vitre
inline constexpr float kTenue = 2.f;         // s : les suivantes, comme la colle du jeu
inline constexpr float kVitesseObjet = 430.f;// cm/s : l'objet vient seul, même si le joueur n'avance pas
inline constexpr float kDepartObjet = 1750.f;// cm devant la vitre
inline constexpr float kRayonObjet = 40.f;   // cm : ce que la vitre doit couvrir
inline constexpr float kEcartPaire = 150.f;  // cm : Dub à gauche, Prisme à droite, jamais les deux d'un coup
inline constexpr float kGardeObjet = 420.f;  // cm : l'objet attend là, devant la vitre, que la boule soit renvoyée
inline constexpr float kPrioriteBoule = 1.8f;// s : la boule qui arrive dans ce délai passe avant l'objet
inline constexpr float kPauseObjets = 4.f;   // s entre deux venues
inline constexpr float kVolPrisme = 2400.f;  // cm/s : envol vite et large, quand le couloir ne se voit plus
inline constexpr float kVolPrismeVu = 700.f; // cm/s : tant que ses cristaux se voient, au début et au retour : plus vite, ils clignotent (outils/eclairs.sh)
inline constexpr float kVolPrismeConfort = 1000.f; // cm/s : en Confort le couloir reste à l'image pendant tout l'envol
inline constexpr float kVolDub = 420.f;      // cm/s : on plane
inline constexpr float kVolEnfer = 900.f;    // cm/s : on tombe, sans aller vite
inline constexpr float kReculFin = 7000.f;   // cm : couloir vide remis derrière le joueur pour la fin
inline constexpr int kChoixEnfer = 3;        // à partir du troisième choix, la capsule noire remplace parfois l'un des deux
inline constexpr float kAbriLoin = 3000.f;   // cm : la boule partie devant n'est plus montrée
inline constexpr float kRetourBoule = 480.f; // cm/s : elle revient lentement à l'atterrissage
// À la prise d'un objet, le temps s'étire : la boule ralentit d'un coup, puis reprend son allure en douceur. En partie réelle,
// trois boules manquées sur huit l'ont été 0,5 à 1,6 s après une prise : le monde change et l'œil perd la boule.
inline constexpr float kEtireMin = .30f;     // part de l'allure de la boule, au plus lent
inline constexpr float kEtireTenue = .75f, kEtireReprise = 1.15f; // s : au plus lent, puis retour à l'allure
inline constexpr float kEtireDevant = 90.f;  // cm/s : partie devant, elle s'éloigne toujours au moins de cela, même s'il avance
inline float etirer(float age) {             // age : s depuis la prise (négatif : aucune)
    if (age < 0.f || age >= kEtireTenue + kEtireReprise) return 1.f;
    const float u = std::clamp(age <= kEtireTenue ? 1.f - age / .12f : (age - kEtireTenue) / kEtireReprise, 0.f, 1.f);
    return kEtireMin + (1.f - kEtireMin) * u * u * (3.f - 2.f * u);
}
inline constexpr float kOuverture = 5.f;     // à l'envol, chaque ouverture grandit jusqu'à dégager tout le couloir
inline constexpr float kGardeCloison = 620.f; // cm : on n'approche pas une cloison de plus près tant que la vitre n'est pas devant son ouverture.
                                             // À 620 cm la boule fait l'aller-retour contre la cloison en trois temps de musique (1,29 s).
inline constexpr float kFonduAppel = .45f;   // s : arrêté devant une cloison, le bord de l'ouverture s'allume et s'éteint en fondu
inline constexpr float kPassageMonte = .12f, kPassageTombe = .55f; // s : la boule passe l'ouverture qui l'arrêtait, le bord s'éclaire une fois, puis s'éteint
inline constexpr float kFonduJumelle = .12f; // s : une vitre jumelle vient et s'en va en fondu court. Elle renvoie dès qu'elle
                                             // existe et cesse dès que la règle l'ôte : on ne doit pas la voir sans qu'elle renvoie.
inline constexpr float kLisereJumelle = .5f; // liseré d'une jumelle, en part de celui de la vraie vitre
inline constexpr float kClarteJumelle = .25f;// sa clarté, en part de celle de la vraie
// Une vitre qui file pâlit, comme tout ce qui bouge trop vite pour l'œil, et revient dès qu'elle ralentit : son cadre clair qui
// balaie l'image faisait à lui seul deux à trois éclairs par seconde, plus avec quatre vitres (outils/eclairs.sh). Immobile, rien ne change.
inline constexpr float kVitreLente = 150.f, kVitreVive = 650.f; // cm/s : elle commence à pâlir ; elle est au plus pâle
inline constexpr float kPalitEn = .03f, kRevientEn = .12f;   // s
// Ce qui reste alors de sa lumière (cadre, verre) et de la matière du cadre, propre à chaque mode. Normal : on ne perd jamais sa
// raquette des yeux, même si un film repasse au-dessus de trois éclairs par seconde (décision de la direction). Confort : elle s'efface presque.
struct VitreVive { float cadre, verre, matiere; };
inline constexpr VitreVive kVive{.60f, .50f, .90f}, kViveConfort{.15f, .20f, .40f};
// Un cadre clair qui balaie un couloir sombre compte pour un éclair à chaque passage (outils/eclairs.hpp). Au-delà de
// cette part de « vive » (5 m/s), sa lumière ne dépasse plus que de kEcartVif celle de ce qu'il recouvre : on le voit
// toujours, il ne balaie plus.
inline constexpr float kLancee = .70f, kEcartVif = .12f;
// En Enfer, dès que le joueur avance, arches et plis des murs passent devant l'œil : clair, sombre, clair, plus de trois
// fois par seconde. Entre ces deux allures (cm/s) la lanterne quitte ce qui est tout près de l'œil (Enfer.metal, enferPres).
// À l'arrêt, rien ne change.
inline constexpr float kAllureLente = 100.f, kAllureVive = 350.f;
inline constexpr float kJumelleVive = .10f, kJumelleViveOpaque = .3f; // les vitres jumelles, dans les deux modes : lumière, matière
inline constexpr float kJumelleConfort = .5f;                         // Confort : jumelles toujours à demi transparentes
inline constexpr float kVerreJumelle = .12f; // son verre : presque invisible, la boule passe devant tout
inline constexpr float kEcartBoule = 95.f;   // cm : l'objet qui attend s'écarte d'autant de la ligne de vue de la boule

struct Objet {
    trip::Genre genre = trip::Genre::Aucun; // Aucun : place libre
    float x = 0, y = 0, z = 0;
    float vitesse = kVitesseObjet;
    float age = 0;
    bool passe = false; // a dépassé la vitre sans être pris
    float ex = 0, ey = 0; // cm : de combien il s'est écarté pour ne pas cacher la boule (déjà compris dans x, y)
    float dx = 0, dy = 0; // cm : son détour par l'ouverture d'un mur ou entre deux obstacles (compris lui aussi dans x, y)
};

// Ce que la partie signale au son, à chaque pas.
struct Signal {
    enum Sorte { Objet, Coup, Rate, Choc } sorte; // Choc : la fin, il retombe dans son corps
    int genre; float niveau;
    float x = 0, y = 0; // sur la vitre, de -1 à 1
    bool change = false;
};

// Ce que l'essai hors écran imprime à la fin.
struct Bilan {
    unsigned renvois = 0, rates = 0, objets = 0, voyages = 0, parties = 1;
    unsigned envolsPrisme = 0, envolsDub = 0, envolsEnfer = 0, renvoisJumelles = 0;
    unsigned toursMur = 0, toursObstacle = 0, toursVoile = 0, casses = 0; // sur quoi la boule a fait demi-tour au loin
    unsigned contactsGenes = 0, rebondsCloison = 0; // une cloison occupait le plan de la vitre : renvois sauvés, dont rebonds dans sa matière
    float niveauMax = 0, rythmeMin = 1, rythmeMax = 1;
    float vitesseMin = 1e9f, vitesseMax = 0; // cm/s : vitesse mesurée de la boule en vol pendant un trip, en profondeur
    float envolA = -1, sobreA = -1; // s : premier envol, puis retour au niveau 0
    float attenteMax = 0;           // s : plus long temps sans renvoi ni raté, hors envol et atterrissage
    int vitresMax = 1;
};

enum Scenario { Humain = 0, RobotPrisme, RobotDub, RobotLibre, RobotRates, RobotEnfer };

// Qui tient la vitre dans les essais hors écran (--pilote, ou TRIP_PILOTE) :
// le robot parfait, ou une main humaine simulée (humain/PiloteHumain.hpp).
enum class Pilote : int { Parfait = 0, DebutantSouris, HabitueSouris };
inline bool& enConfort() { static bool c = false; return c; } // la vue l'écrit à chaque pas
inline Pilote& piloteChoisi() { static Pilote p = Pilote::Parfait; return p; }
inline const char* nomPilote(Pilote p) {
    return p == Pilote::DebutantSouris ? "debutant-souris" : p == Pilote::HabitueSouris ? "habitue-souris" : "parfait";
}
inline bool choisirPilote(const char* nom) {
    for (Pilote p : {Pilote::Parfait, Pilote::DebutantSouris, Pilote::HabitueSouris})
        if (nom && !std::strcmp(nom, nomPilote(p))) { piloteChoisi() = p; return true; }
    return false;
}

// TRIP_SECOUE=<f>[,<part>] : la main secoue la vitre de gauche à droite, f allers-retours par seconde, sur cette part du couloir (0,9) ;
// pour le contrôle des éclairs, avec un robot.
template <class Entree> void secouer(Entree& in, double temps) {
    static const char* choix = std::getenv("TRIP_SECOUE");
    if (!choix) return;
    double f = 0, part = .9; std::sscanf(choix, "%lf,%lf", &f, &part);
    in.PaddleX = float(part * std::sin(6.283185307 * f * temps));
}

struct Etat {
    bool actif = false;
    std::array<Objet, 2> objets{};
    float attente = .6f;      // s avant la prochaine venue
    int choix = 0;            // paires déjà venues dans la partie
    bool abri = false;        // envol : la boule est à l'abri
    float abriProfondeur = 0; // cm devant la vitre
    float ouverture = 1;      // facteur déjà appliqué aux ouvertures pendant l'envol
    bool ouvrir = false;
    trip::Phase phase = trip::Phase::Sobre; // phase au pas précédent
    // Boule manquée : elle file derrière la vitre et sort de l'image, au lieu de s'effacer.
    struct Fantome { float x = 0, y = 0, z = 0, vx = 0, vy = 0, vz = 0, reste = 0; } fantome;
    struct Trace { float x = 0, y = 0, z = 0; bool vol = false; } traces[2]; // deux derniers pas de la boule
    struct Tour { float x = 0, y = 0, z = 0, age = -1; } tour; // dernier demi-tour de la boule au loin (négatif : aucun)
    // Le voile tendu là où la boule fait demi-tour quand aucun mur ne l'arrête. Il se voit avant qu'elle n'arrive.
    struct Voile { float presence = 0, z = 0, x = 0, y = 0, age = -1; int chocs = 0; } voile; // z : plan touché par la boule ; x, y, age : dernier choc
    // Morceaux des obstacles cassés, dans la matière du monde où ils étaient.
    struct Eclat { float x = 0, y = 0, z = 0, vx = 0, vy = 0, vz = 0, taille = 0, tour = 0, reste = 0; int forme = 0; };
    std::array<Eclat, 42> eclats{};
    int prochainEclat = 0;
    float refermer = -1;      // s depuis que les murs reviennent, à l'atterrissage (négatif : rien)
    std::uint64_t refermerJusqua = 0; // dernière section concernée
    double temps = 0;
    float sansBoule = 0; // s depuis le dernier renvoi ou raté
    float prise = -1;    // s depuis la dernière prise, tant que le temps est étiré (négatif : allure normale)
    // Il est arrêté devant une cloison : le bord de son ouverture dit pourquoi (reperer, plus bas ; Trip.metal, tripAppel).
    float appel = 0, appelZ = 0; // lueur chaude, 0 à 1 : la vitre n'est pas devant l'ouverture ; face de cette cloison
    float appelBoule = 0;        // lueur froide, 0 à 1 : la vitre y est, c'est la boule qui doit passer d'abord
    float passage = -1;          // s depuis que la boule est passée (négatif : rien à montrer)
    bool guette = false, froid = false, franchie = false; // on attend la boule ; repère froid en cours ; elle vient de passer la face
    float jumelles[3]{}; // présence à l'image de chaque vitre jumelle, 0 à 1
    float vitreX = 0, vitreY = 0, vive = 0; // où était la vitre au pas précédent, cm ; 0 lente, 1 elle file (kVitreVive)
    float allure = 0;    // 0 : le joueur est arrêté, 1 : il avance (kAllureVive)
    std::vector<Signal> signaux;
    Bilan bilan;
    // Robot des essais hors écran.
    bool absent = false; // personne aux commandes : la vitre reste dans un coin
    int rateUnSur = 0;   // le pilote des essais laisse passer une boule sur n (0 : aucune)
    bool fuit = false;   // le joueur qui rate tout : la vitre part à l'opposé de la boule (pour voir la fin)
    bool fonce = false;  // le joueur qui garde toujours le doigt sur « avancer »
    int approches = 0;
    bool revenait = false;
    // Main humaine simulée : la même à chaque partie de même rang.
    humain::Pilote main;
    bool mainPrete = false;
    int cibleMain = 0;        // 0 : la boule ; 1 : un objet
    int raterApproche = -1;   // scénario « ratés » : approche qu'il ne regarde pas
    bool aucunObjet() const { return objets[0].genre == trip::Genre::Aucun && objets[1].genre == trip::Genre::Aucun; }
};

// Le bord de l'ouverture dit, sans un mot, ce qui arrête le joueur. À chaque pas du jeu.
//   chaud : amène ta vitre ici. Froid : ta vitre y est, la boule passe d'abord ; il le reste tant qu'elle
//   est en chemin, même si le joueur repart déjà. Elle passe et la voie est libre : le bord s'éclaire une fois et s'éteint.
// arrete : le jeu le retient devant la cloison dont la face est en z ; vitre : la vitre est devant l'ouverture ; moi : où il est, cm.
inline void reperer(Etat& t, bool enJeu, bool arrete, bool vitre, float z, float moi, float dt) {
    if (arrete) { t.appelZ = z; t.guette = true; t.froid = vitre; }
    else if (!enJeu || moi > t.appelZ) t.guette = t.froid = false;
    if (t.franchie && !arrete && t.guette) { t.passage = 0; t.guette = t.froid = false; }
    t.franchie = false;
    const float pas = dt / kFonduAppel;
    t.appel += std::clamp((arrete && !vitre ? 1.f : 0.f) - t.appel, -pas, pas);
    t.appelBoule += std::clamp((t.froid ? 1.f : 0.f) - t.appelBoule, -pas, pas);
    if (t.passage >= 0) t.passage = t.passage > kPassageMonte + kPassageTombe ? -1.f : t.passage + dt;
}
// Ce que montre le passage de la boule, 0 à 1.
inline float eclatPassage(const Etat& t) {
    if (t.passage < 0) return 0.f;
    const float k = t.passage < kPassageMonte ? t.passage / kPassageMonte : std::max(0.f, 1.f - (t.passage - kPassageMonte) / kPassageTombe);
    return k * k * (3.f - 2.f * k);
}

// Vitesse de l'envol du Prisme : lente tant que l'onde n'a pas ouvert le couloir, vite quand il n'y a plus que la fleur,
// de nouveau lente avant que le couloir ne revienne.
inline float volPrisme(const trip::Etat& e) {
    if (enConfort()) return kVolPrismeConfort;
    if (e.phase != trip::Phase::Envol) return kVolPrismeVu;
    const auto lisse = [](float x) { x = std::clamp(x, 0.f, 1.f); return x * x * (3.f - 2.f * x); };
    return kVolPrismeVu + (kVolPrisme - kVolPrismeVu) * lisse((e.envol - .10f) / .15f) * (1.f - lisse((e.envol - .80f) / .17f));
}

// Qui vient, dans l'ordre du cadre : Prisme seul, puis Dub seul, puis les deux ;
// à partir du troisième choix, un choix sur deux, Enfer prend la place de l'un puis de l'autre.
inline void fairevenir(Etat& t, int voyages, float devant) {
    t.objets = {};
    const auto poser = [&](int i, trip::Genre g, float x) {
        t.objets[i] = {g, x, 0.f, devant + kDepartObjet, kVitesseObjet, 0.f, false};
    };
    if (voyages == 0) poser(0, trip::Genre::Prisme, 0.f);
    else if (voyages == 1) poser(0, trip::Genre::Dub, 0.f);
    else {
        const int tour = ++t.choix - kChoixEnfer; // 0, 2, 4… : la capsule noire est là
        const bool noire = tour >= 0 && tour % 2 == 0, droite = tour % 4 == 0;
        poser(0, noire && !droite ? trip::Genre::Enfer : trip::Genre::Dub, -kEcartPaire);
        poser(1, noire && droite ? trip::Genre::Enfer : trip::Genre::Prisme, kEcartPaire);
    }
}
// Touches 1, 2 et 3 : cet objet, seul, tout de suite.
// Ce que le robot d'un scénario veut prendre quand il a le choix.
inline trip::Genre prefere(int scenario, int voyages) {
    return scenario == RobotDub ? trip::Genre::Dub : scenario == RobotPrisme ? trip::Genre::Prisme :
        scenario == RobotEnfer ? trip::Genre::Enfer : voyages % 2 ? trip::Genre::Prisme : trip::Genre::Dub;
}
inline void appeler(Etat& t, trip::Genre g, float devant) {
    t.objets = {};
    t.objets[0] = {g, 0.f, 0.f, devant + 1100.f, 620.f, 0.f, false};
}

} // namespace jeutrip
