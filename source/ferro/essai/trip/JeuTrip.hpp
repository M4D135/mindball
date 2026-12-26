// Le jeu de l'essai « Ricochey Trip » : le couloir, les objets qui viennent à la
// vitre, l'envol et ce que la partie signale au son. La règle elle-même est dans
// Trip.hpp ; ici on ne fait que la brancher sur la vraie simulation du jeu.
// Repère des objets et des ondes : celui du rendu (x vers la droite, y vers le
// bas, z = profondeur dans la section courante, en cm), comme fx::Effets::position.
#pragma once
#include "RencontreTrip.hpp"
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
inline constexpr std::uint64_t kGraine = 20261222ULL; // le couloir des essais : le même à chaque fois, on peut comparer
inline bool& auHasard() { static bool h = false; return h; } // au vrai lancement : un autre couloir et un autre premier trip à chaque partie
// Ce qui reste d'une partie à l'autre : le record, les nuits gagnées, les lieux déjà vus. Lu une fois ; les essais n'y touchent pas, sauf TRIP_LIVRE=<fichier>.
inline std::filesystem::path cheminLivre() {
    if (const char* p = std::getenv("TRIP_LIVRE")) return p;
    const char* d = std::getenv("CFFIXED_USER_HOME"); if (!d) d = std::getenv("HOME");
    return !d || !auHasard() ? std::filesystem::path{} : std::filesystem::path(d) / "Library/Application Support/Ricochey Trip/nuits.txt";
}
inline nuit::Livre& livre() {
    static nuit::Livre l; static bool lu = false; // l'avertissement prépare une partie avant que le chemin soit connu : on ne le tient pas pour lu
    if (!lu) if (const auto p = cheminLivre(); !p.empty()) {
        lu = true; l = nuit::lire(p); std::error_code e;
        if (!l.parties && !l.nuits && !nuit::nombreCarnet(l) && l.record < 0 && std::filesystem::file_size(p, e) > 0 && !e) // illisible : une copie reste à côté
            std::filesystem::copy_file(p, p.parent_path() / "nuits-illisible.txt", std::filesystem::copy_options::skip_existing, e);
    }
    return l;
}
inline void ecrireLivre(bool robot) { const auto p = cheminLivre(); if (!p.empty() && (!robot || std::getenv("TRIP_LIVRE"))) nuit::ecrire(p, livre()); }
inline constexpr int kPremiere = 1;          // la section 0 du jeu est très claire : on part de la suivante
inline constexpr int kPalier = 0;            // vitesses et vitre de la première section du jeu, pour tout l'essai
// Vitre et angle de l'atelier « main humaine » (humain/Reglages.hpp), Mac à la souris. La boule va plus vite que son réglage de
// départ (900 cm/s, cinq temps de musique l'aller-retour) : « là c'est mou » (retour du 25 décembre 2026). Quatre temps, 1,71 s.
inline constexpr humain::Depart kDepart{1150.f, humain::kDepartSouris.vitre, humain::kDepartSouris.angle, 4.f};
inline constexpr float kFond = humain::mur(kDepart); // cm : demi-tour de la boule quand rien ne l'arrête (986 cm au premier trip)
// À chaque trip traversé, tout va un peu plus vite ; le fond recule d'autant, l'aller-retour reste sur quatre temps.
inline constexpr float kPlusVite = 1.04f, kPlusViteMax = 1.30f;
inline float elanVoyages(int voyages) { return std::min(kPlusViteMax, std::pow(kPlusVite, float(voyages))); }
// Il avance tout seul, toujours. Doigt appuyé, il va plus vite ; un anneau le lance. Plus rien ne l'arrête : les murs s'ouvrent.
inline constexpr float kAvance = 380.f, kAvanceVite = 950.f, kRuee = 2400.f; // cm/s
inline constexpr float kReprend = 2200.f, kPousse = 6000.f;                  // cm/s² : pour changer d'allure ; lancé par un anneau
inline constexpr float kDureeRuee = 1.12f;   // s de lancée par anneau
// Un mur s'ouvre quand la boule le touche, ou de lui-même quand le joueur en est là (cm devant la vitre).
inline constexpr float kOuvreEn = .45f, kOuvrePres = 380.f, kFranchit = 1250.f; // s ; cm ; cm/s : au-delà, tout ce qu'il touche éclate
inline float ouvreA(float allure) { return std::max({kOuvrePres, .55f * allure, allure > kFranchit ? 985.f + .5f * allure : 0.f}); }
// Les anneaux : la vitre passe dedans, et le couloir défile. Pris, il en vient un autre plus loin, jusqu'à quatre de suite.
inline constexpr float kRayonAnneau = 162.f, kPriseAnneau = 128.f; // cm : son rayon ; du centre de la vitre au sien, au plus, sur chaque axe
inline constexpr float kLoinAnneau = 2600.f, kSuiteAnneau = 2650.f, kEcartMurAnneau = 330.f; // cm : où il paraît ; le suivant ; loin des murs
inline constexpr float kElanAnneau = .10f;   // l'élan qu'il donne au trip
inline constexpr int kGuirlande = 4;
inline constexpr float kPauseAnneau = 8.4f, kPauseAnneauPlus = 3.5f; // s avant le suivant : au moins, et au hasard en plus
inline constexpr float kAnneauPart = .35f;   // s : pris, il s'ouvre et se défait
inline constexpr float kFondMur = 60.f;       // cm : un mur juste derrière le voile renvoie lui-même la boule, jusqu'à cette distance (0,13 s de plus)
inline constexpr float kVoileVient = .40f, kVoilePart = .22f; // s : le voile se tend et se retire en fondu
inline constexpr float kVoileCalme = .60f;    // s : après un choc, il est redevenu lisse
inline constexpr float kMursReviennent = 1.1f; // s : à l'atterrissage, les murs se referment autour de leurs ouvertures
// Quand le joueur avance, les morceaux viennent sur l'œil : à moins de kEclatLoin cm ils rapetissent, jusqu'à kEclatReste à
// kEclatPres. Ils gardent ainsi à peu près leur taille à l'image au lieu de la remplir (jusqu'à quatre éclairs par seconde).
inline constexpr float kEclatLoin = 900.f, kEclatPres = 200.f, kEclatReste = .15f;
inline constexpr float kVieEclat = 1.05f;     // s : les morceaux d'un obstacle cassé
inline constexpr float kTenueDepart = 3.f;   // s : la première boule attend sur la vitre, et lui avec elle
inline constexpr float kTenue = .9f;         // s : les suivantes
inline constexpr float kVitesseObjet = 560.f;// cm/s : l'objet vient à lui, toujours à la même allure, qu'il coure ou non
inline constexpr float kDepartObjet = 1750.f;// cm devant la vitre
inline constexpr float kRayonObjet = 40.f;   // cm : ce que la vitre doit couvrir
inline constexpr float kEcartPaire = 150.f;  // cm : Dub à gauche, Prisme à droite, jamais les deux d'un coup
inline constexpr float kGardeObjet = 420.f;  // cm : l'objet attend là, devant la vitre, que la boule soit renvoyée
inline constexpr float kPrioriteBoule = 1.8f;// s : la boule qui arrive dans ce délai passe avant l'objet
inline constexpr float kPauseObjets = 2.5f;  // s entre deux venues
// En plein vol, les deux autres trips viennent, un de chaque côté : celui qu'il attrape est le suivant, et il s'y pose tout de suite.
using trip::kChoixVol;                       // part du vol où ils paraissent ; la vitre revient en même temps
inline constexpr float kDepartVol = 2600.f, kVitesseVol = 650.f; // cm devant la vitre, cm/s : quatre secondes pour choisir
inline constexpr float kPoseBoule = 1.1f;    // s : il se pose, la boule redescend du ciel
inline constexpr float kPoseLoin = 2600.f;   // cm : d'où elle vient
inline constexpr float kVolPrisme = 2400.f;  // cm/s : envol vite et large, quand le couloir ne se voit plus
inline constexpr float kVolPrismeVu = 700.f; // cm/s : tant que ses cristaux se voient, au début et au retour : plus vite, ils clignotent (outils/eclairs.sh)
inline constexpr float kVolPrismeConfort = 1000.f; // cm/s : en Confort le couloir reste à l'image pendant tout l'envol
inline constexpr float kVolDub = 420.f;      // cm/s : on plane
inline constexpr float kVolEnfer = 900.f;    // cm/s : on tombe, sans aller vite
inline constexpr float kReculFin = 7000.f;   // cm : couloir vide remis derrière le joueur pour la fin
inline constexpr int kChoixEnfer = 3;        // à partir du troisième choix, la capsule noire remplace parfois l'un des deux
inline constexpr float kAbriLoin = 3000.f;   // cm : la boule partie devant n'est plus montrée
inline constexpr float kRetourBoule = 700.f; // cm/s : elle revient plus lentement à l'atterrissage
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
inline constexpr float kPassageMonte = .12f, kPassageTombe = .55f; // s : un mur s'ouvre, son bord s'éclaire une fois, puis s'éteint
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
inline constexpr float kAllureLente = 300.f, kAllureVive = 900.f;
inline constexpr float kJumelleVive = .10f, kJumelleViveOpaque = .3f; // les vitres jumelles, dans les deux modes : lumière, matière
inline constexpr float kJumelleConfort = .5f;                         // Confort : jumelles toujours à demi transparentes
inline constexpr float kVerreJumelle = .12f; // son verre : presque invisible, la boule passe devant tout
inline constexpr float kEcartBoule = 95.f;   // cm : l'objet qui attend s'écarte d'autant de la ligne de vue de la boule

struct Objet {
    trip::Genre genre = trip::Genre::Aucun; // Aucun : place libre
    float x = 0, y = 0, z = 0;
    float vitesse = kVitesseObjet; // cm/s : à quelle allure il se rapproche de la vitre
    float age = 0;
    bool passe = false; // a dépassé la vitre sans être pris
    float ex = 0, ey = 0; // cm : de combien il s'est écarté pour ne pas cacher la boule (déjà compris dans x, y)
    float dx = 0, dy = 0; // cm : son détour par l'ouverture d'un mur ou entre deux obstacles (compris lui aussi dans x, y)
};

// Un anneau de lumière debout dans le couloir. z : où il est, fixe comme les murs.
struct Anneau {
    float x = 0, y = 0, z = 0, age = 0;
    float pris = -1;                 // s depuis que la vitre l'a passé (négatif : pas encore)
    bool la = false, passe = false;  // il existe ; il est derrière la vitre
};

// Ce que la partie signale au son, à chaque pas.
struct Signal {
    enum Sorte { Objet, Coup, Rate, Choc, Anneau, Rencontre, Butin } sorte; // Choc : la fin, il retombe dans son corps
    // Rencontre : genre est un rencontre::Dit::Sorte. Butin : genre dit quoi (la liste est dans SonTrip.hpp, tripButin).
    int genre; float niveau;
    float x = 0, y = 0; // sur la vitre, de -1 à 1
    bool change = false;
    int rang = 0;       // Anneau : lequel de la guirlande
};

// Ce que l'essai hors écran imprime à la fin.
struct Bilan {
    unsigned renvois = 0, rates = 0, objets = 0, voyages = 0, parties = 1;
    unsigned envolsPrisme = 0, envolsDub = 0, envolsEnfer = 0, renvoisJumelles = 0;
    unsigned toursMur = 0, toursObstacle = 0, toursVoile = 0, casses = 0; // sur quoi la boule a fait demi-tour au loin
    unsigned anneaux = 0, anneauxManques = 0, mursOuverts = 0, mursTouches = 0, ratesLibres = 0; // ratés pendant une lancée : ils ne coûtent rien
    float metres = 0;
    std::vector<float> vols, ondes;
    std::vector<int> genres;
    float nuAvant = 0, nuApres = 0, allurePointe = 0;
    double allureSomme = 0;
    std::uint64_t allurePas = 0;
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
    std::array<Anneau, 4> anneaux{};
    int guirlande = 0;           // anneaux pris de suite
    float prochainAnneau = 1.5f; // s de jeu avant qu'il en vienne un
    float ruee = 0;              // s de lancée qui restent
    float largeur = 0;           // 0..1 : l'image s'ouvre avec la vitesse
    std::uint64_t graine = kGraine;     // la graine de la partie (déterministe hors lancement réel)
    std::uint32_t tirage = 2463534242u; // le hasard des anneaux
    // Les murs qui s'ouvrent devant lui. cle : section × 64 + rang du mur + 1 ; but : combien de fois son ouverture grandit.
    struct Mur { std::uint64_t cle = 0; float age = 0, facteur = 1, but = kOuverture; bool touche = false; };
    std::vector<Mur> murs;
    float vitesse = kDepart.vitesse, fond = kFond; // la boule et son demi-tour, dans ce trip
    bool lancee = false;         // la première boule est partie : il avance
    bool choixVol = false;       // les deux objets du vol sont venus
    float pose = -1;             // s depuis qu'il se pose dans le trip suivant (négatif : non)
    trip::Genre premier = trip::Genre::Prisme; // le premier objet de la partie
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
    float passage = -1, appelZ = 0; // s depuis qu'un mur s'ouvre (négatif : rien à montrer) ; où il est (Trip.metal, tripAppel)
    float jumelles[3]{}; // présence à l'image de chaque vitre jumelle, 0 à 1
    float vitreX = 0, vitreY = 0, vive = 0; // où était la vitre au pas précédent, cm ; 0 lente, 1 elle file (kVitreVive)
    float allure = 0;    // 0 : le joueur est arrêté, 1 : il avance (kAllureVive)
    std::vector<Signal> signaux;
    Bilan bilan;
    Aventure aventure; // gardiens, trouvailles, charmes (RencontreTrip.hpp)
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

inline bool murOuvert(const Etat& t, std::uint64_t cle) {
    for (const auto& mu : t.murs) if (mu.cle == cle) return true;
    return false;
}

// Ce que montre le bord d'un mur qui s'ouvre, 0 à 1.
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
    return kVolPrismeVu + (kVolPrisme - kVolPrismeVu) * lisse((e.envol - .10f) / .15f) * (1.f - lisse((e.envol - .50f) / .14f)); // il peut se poser dès 0,68
}

// Dans le couloir nu, au départ ou après avoir tout perdu : un seul objet la première fois, puis le choix.
// À partir du troisième choix, un choix sur deux, Enfer prend la place de l'un puis de l'autre.
inline void fairevenir(Etat& t, int voyages, float devant) {
    t.objets = {};
    const auto poser = [&](int i, trip::Genre g, float x) {
        t.objets[i] = {g, x, 0.f, devant + kDepartObjet, kVitesseObjet, 0.f, false};
    };
    if (voyages == 0 && t.bilan.objets == 0) { poser(0, t.premier, 0.f); return; }
    const int tour = ++t.choix - (voyages ? 1 : kChoixEnfer); // 0, 2, 4… : la capsule noire est là
    const bool noire = tour >= 0 && tour % 2 == 0, droite = tour % 4 == 0;
    poser(0, noire && !droite ? trip::Genre::Enfer : trip::Genre::Dub, -kEcartPaire);
    poser(1, noire && droite ? trip::Genre::Enfer : trip::Genre::Prisme, kEcartPaire);
}
// En plein vol : les deux autres trips, un de chaque côté. Il faut aller en chercher un. S'il n'en prend aucun, il se pose dans
// celui qu'il connaît le moins, jamais dans Enfer au premier vol.
inline void offrir(Etat& t, trip::Etat& e, float devant, float demiLargeur) {
    using G = trip::Genre;
    const G a = e.genre == G::Dub ? G::Enfer : G::Dub, b = e.genre == G::Prisme ? G::Enfer : G::Prisme;
    const float cote = std::clamp(.55f * demiLargeur, 190.f, 260.f);
    const bool tourne = e.voyages % 2;
    t.objets[0] = {tourne ? b : a, -cote, 0.f, devant + kDepartVol, kVitesseVol, 0.f, false};
    t.objets[1] = {tourne ? a : b, cote, 0.f, devant + kDepartVol, kVitesseVol, 0.f, false};
    const auto vus = [&](G g) { return e.visites[size_t(g)] + (g == G::Enfer && e.voyages < 2 ? 1000 : 0); };
    e.offert = vus(b) < vus(a) ? b : a;
}
// Ce que le robot d'un scénario veut prendre quand il a le choix. En vol, le sien n'est pas toujours là : il prend l'un des deux.
inline trip::Genre prefere(int scenario, const Etat& t, const trip::Etat& e) {
    using G = trip::Genre;
    const G g = scenario == RobotDub ? G::Dub : scenario == RobotPrisme ? G::Prisme : scenario == RobotEnfer ? G::Enfer : e.voyages % 2 ? G::Prisme : G::Dub;
    for (const auto& o : t.objets) if (o.genre == g) return g;
    return t.objets[size_t(e.voyages / 2 % 2)].genre;
}
// Touches 1, 2 et 3 : cet objet, seul, tout de suite.
inline void appeler(Etat& t, trip::Genre g, float devant) {
    t.objets = {};
    t.objets[0] = {g, 0.f, 0.f, devant + 1100.f, 620.f, 0.f, false};
}

} // namespace jeutrip
