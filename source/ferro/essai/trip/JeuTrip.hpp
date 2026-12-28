// Le jeu de l'essai « Trip » : le couloir, les objets qui viennent à la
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
#include <type_traits>
#include <vector>

namespace jeutrip {
// Même départ pour le décor, la physique et l’aperçu de la section suivante.
inline constexpr float longueurCourbe=3200.f,rayonCourbe=10000.f;
inline float debutCourbe(float span){
    // Laisser la caméra sortir du second arc avant le raccord de secteur.
    const float fin=span-longueurCourbe-720.f;
    return fin<800.f?0.f:std::clamp(.26f*span,800.f,fin);
}

// --- Réglages de l'essai, tous au même endroit. ---
inline constexpr std::uint64_t kGraine = 20261222ULL; // le couloir des essais : le même à chaque fois, on peut comparer
inline bool& auHasard() { static bool h = false; return h; } // au vrai lancement : un autre couloir et un autre premier trip à chaque partie
// Ce qui reste d'une partie à l'autre : le record, les nuits gagnées, les lieux déjà vus. Lu une fois ; les essais n'y touchent pas, sauf TRIP_LIVRE=<fichier>.
inline std::filesystem::path cheminLivre() {
#ifdef _WIN32
    if (const wchar_t* p = _wgetenv(L"TRIP_LIVRE")) return p;
    const wchar_t* d = _wgetenv(L"LOCALAPPDATA");
    return !d || !*d || !auHasard() ? std::filesystem::path{} : std::filesystem::path(d) / TRIP_NOM / "nuits.txt";
#else
    if (const char* p = std::getenv("TRIP_LIVRE")) return p;
    const char* d = std::getenv("CFFIXED_USER_HOME"); if (!d) d = std::getenv("HOME");
    return !d || !*d || !auHasard() ? std::filesystem::path{} : std::filesystem::path(d) / "Library/Application Support/" TRIP_NOM "/nuits.txt";
#endif
}
// Un pilote de démonstration a son propre carnet, même si le joueur
// revient au titre après une nuit et que son livre est déjà chargé.
inline bool demonstration=false,rapide=false;
inline int difficulte=1;
inline nuit::Livre spectateur{};
inline void presenter(bool actif,int niveau=1,bool vitesse=false){
    demonstration=actif;
    if(actif)spectateur={};
    difficulte=actif?1:std::clamp(niveau,0,2);
    rapide=!actif&&vitesse;
}
inline nuit::Livre& livre() {
    if(demonstration)return spectateur;
    static nuit::Livre l; static bool lu = false; // l'avertissement prépare une partie avant que le chemin soit connu : on ne le tient pas pour lu
    if (!lu) if (const auto p = cheminLivre(); !p.empty()) {
        lu = true; std::error_code e;
        if (!nuit::charger(p, l) && std::filesystem::file_size(p, e) > 0 && !e) // illisible : une copie reste à côté
            std::filesystem::copy_file(p, p.parent_path() / "nuits-illisible.txt", std::filesystem::copy_options::skip_existing, e);
    }
    return l;
}
inline void ecrireLivre(bool robot) { if(demonstration)return; const auto p = cheminLivre(); if (!p.empty() && (!robot || std::getenv("TRIP_LIVRE"))) nuit::ecrire(p, livre()); }
inline constexpr int kPremiere = 1;          // la section 0 du jeu est très claire : on part de la suivante
inline constexpr int kPalier = 0;            // vitesses et vitre de la première section du jeu, pour tout l'essai
// Vitre et angle de l’atelier « main humaine ». La musique ne fixe plus la longueur des tirs.
inline constexpr humain::Depart kDepart{1150.f, humain::kDepartSouris.vitre, humain::kDepartSouris.angle, 4.f};
inline constexpr float kHorsArene = 1750.f; // après les cibles, le tir sort du jeu sans rebond
inline constexpr float kPlusVite = 1.04f, kPlusViteMax = 1.30f;
inline float elanVoyages(int voyages) { return std::min(kPlusViteMax, std::pow(kPlusVite, float(voyages))); }
// Un mur s’ouvre après la traversée de la boule, ou tout près du joueur (cm devant la vitre).
inline constexpr float kOuvreEn = .45f, kOuvrePres = 380.f, kFranchit = 1250.f; // s ; cm ; cm/s : au-delà, tout ce qu'il touche éclate
// Les anneaux : la vitre passe dedans, et le couloir défile. Pris, il en vient un autre plus loin, jusqu'à quatre de suite.
inline constexpr float kRayonAnneau = 162.f, kPriseAnneau = 128.f; // cm : son rayon ; du centre de la vitre au sien, au plus, sur chaque axe
inline constexpr float kEcartMurAnneau = 330.f; // cm entre le mur et un anneau
inline constexpr int kGuirlande = 4;
inline constexpr float kAnneauPart = .35f;   // s : pris, il s'ouvre et se défait
inline constexpr float kMursReviennent = 1.1f; // s : à l'atterrissage, les murs se referment autour de leurs ouvertures
inline constexpr float kVieEclat = 1.05f;     // s : les morceaux d'un obstacle cassé
inline constexpr float kTenueDepart = 3.f;   // s : la première boule attend sur la vitre, et lui avec elle
inline constexpr float kTenue = .9f;         // s : les suivantes
inline constexpr float kVitesseObjet = 560.f;// cm/s : l'objet vient à lui, toujours à la même allure, qu'il coure ou non
inline constexpr float kRayonObjet = 40.f;   // cm : ce que la vitre doit couvrir
inline constexpr float kPauseService = .18f; // s avant le service après un sommet
inline constexpr float kReculFin = 7000.f;   // cm : couloir vide remis derrière le joueur pour la fin
inline constexpr float kOuverture = 5.f;     // à l'envol, chaque ouverture grandit jusqu'à dégager tout le couloir
inline constexpr float kPassageMonte = .12f, kPassageTombe = .55f; // s : un mur s'ouvre, son bord s'éclaire une fois, puis s'éteint
// une vitre jumelle vient et s'en va en fondu court. Elle renvoie dès qu'elle
// existe et cesse dès que la règle l'ôte : on ne doit pas la voir sans qu'elle renvoie.
inline constexpr float kLisereJumelle = .5f; // liseré d'une jumelle, en part de celui de la vraie vitre
inline constexpr float kClarteJumelle = .25f;// sa clarté, en part de celle de la vraie
// Voir effets.rs pour les durées des fondus et les seuils de vitesse.
// Une vitre qui file pâlit, comme tout ce qui bouge trop vite pour l'œil, et revient dès qu'elle ralentit : son cadre clair qui
// balaie l'image faisait à lui seul deux à trois éclairs par seconde, plus avec quatre vitres (outils/eclairs.sh). Immobile, rien ne change.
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
inline constexpr float kJumelleVive = .10f, kJumelleViveOpaque = .3f; // les vitres jumelles, dans les deux modes : lumière, matière
inline constexpr float kJumelleConfort = .5f;                         // Confort : jumelles toujours à demi transparentes
inline constexpr float kVerreJumelle = .12f; // son verre : presque invisible, la boule passe devant tout

struct Objet {
    trip::Genre genre = trip::Genre::Aucun; // Aucun : place libre
    float x = 0, y = 0, z = 0;
    float vitesse = kVitesseObjet; // cm/s : à quelle allure il se rapproche de la vitre
    float age = 0;
    bool passe = false; // a dépassé la vitre sans être pris
    float ex = 0, ey = 0; // cm : de combien il s'est écarté pour ne pas cacher la boule (déjà compris dans x, y)
    float dx = 0, dy = 0; // cm : son détour par l'ouverture d'un mur ou entre deux obstacles (compris lui aussi dans x, y)
    int variante = -1; // destination décidée à l'apparition, identique au dessin et au contact
    float cote = 0.f; // trajectoire de base à l'arrivée, nulle pour les essais dirigés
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
    unsigned toursMur = 0, toursObstacle = 0, sortiesArene = 0, casses = 0; // sur quoi la boule a fait demi-tour au loin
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
    float attente = 5.f;      // le premier échange se joue dans le couloir commun
    int embranchement = -1;  // au plus une bifurcation par étape
    int choix = 0;            // paires déjà venues dans la partie
    bool abri = false;        // envol : la boule est à l'abri
    float ouverture = 1;      // facteur déjà appliqué aux ouvertures pendant l'envol
    bool ouvrir = false;
    trip::Phase phase = trip::Phase::Sobre; // phase au pas précédent
    // Boule manquée : elle file derrière la vitre et sort de l'image, au lieu de s'effacer.
    struct Fantome { float x = 0, y = 0, z = 0, vx = 0, vy = 0, vz = 0, reste = 0; } fantome;
    struct Trace { float x = 0, y = 0, z = 0; bool vol = false; } traces[2]; // deux derniers pas de la boule
    struct Tour { float x = 0, y = 0, z = 0, age = -1; } tour; // dernier demi-tour de la boule au loin (négatif : aucun)
    std::array<Anneau, 4> anneaux{};
    int guirlande = 0;           // anneaux pris de suite
    unsigned percees = 0;        // ouvertures enchaînées sur le même tir
    float prochainAnneau = 1.5f; // s de jeu avant qu'il en vienne un
    float ruee = 0;              // s de lancée qui restent
    float largeur = 0;           // 0..1 : l'image s'ouvre avec la vitesse
    std::uint64_t graine = kGraine;     // la graine de la partie (déterministe hors lancement réel)
    std::uint32_t tirage = 2463534242u; // le hasard des anneaux
    // Les murs qui s'ouvrent devant lui. cle : section × 64 + rang du mur + 1 ; but : combien de fois son ouverture grandit.
    struct Mur { std::uint64_t cle = 0; float age = 0, facteur = 1, but = kOuverture; bool touche = false; };
    std::vector<Mur> murs;
    // Une seule baie peut retenir la vitre. Ces impacts la rendent plus
    // accessible, sans valider la traversée ni ajouter une entrée dans murs.
    struct Patience {
        std::uint64_t cle = 0;
        std::uint32_t impacts = 0;
        float fraction = 0, largeur = 0, hauteur = 0;
    } patience;
    std::uint64_t verrouCle = 0;
    int tentatives = 0;
    float verrouZ = 0.f;
    bool verrou = false; // une cloison bloque encore l'accès à la prochaine rencontre
    std::array<std::uint64_t,rencontre::kBoules> traversees{}; // événement du pas courant, avant un éventuel raccord
    std::vector<std::uint64_t> heurtes; // un impact compte une fois, même avant le franchissement
    float vitesse = kDepart.vitesse;
    struct Grappe {
        int secteur = -1, debut = -1;
        float age = 0.f;
        bool droite = false, bas = false;
    } grappe;
    bool lancee = false;         // la première boule est partie : il avance
    bool choixVol = false;       // les deux objets du vol sont venus
    bool eclatsActifs = false;  // au moins un morceau reste à animer après le dernier pas
    float pose = -1;             // s depuis qu'il se pose dans le trip suivant (négatif : non)
    trip::Genre premier = trip::Genre::Prisme; // le premier objet de la partie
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
    bool parcoursDemo = false; // démo du menu, distincte des robots de test
    int approches = 0;
    bool revenait = false;
    // Main humaine simulée : la même à chaque partie de même rang.
    humain::Pilote main;
    bool mainPrete = false;
    int cibleMain = 0;        // 0 : la boule ; 1 : un objet
    int raterApproche = -1;   // scénario « ratés » : approche qu'il ne regarde pas
    bool aucunObjet() const { return objets[0].genre == trip::Genre::Aucun && objets[1].genre == trip::Genre::Aucun; }
};

// Les éclats et la boule fantôme sont modifiés sur place. Les sept valeurs
// de la vitre restent à leur emplacement habituel dans la partie.
struct Casse { float x,y,z,large,haut,profond; };
struct AnimationVitre { float ruee,passage,largeur,vive,vitreX,vitreY,allure; };
static_assert(sizeof(Etat::Eclat)==40 && sizeof(Etat::Fantome)==28);
static_assert(sizeof(Casse)==24 && sizeof(AnimationVitre)==28 && sizeof(int)==4);
static_assert(std::tuple_size_v<decltype(Etat::eclats)> == 42 && std::extent_v<decltype(Etat::jumelles)> == 3);
extern "C" {
    float trip_taille_eclat(const Etat::Eclat&,float distance,float allure,bool confort);
    void trip_eclater(Etat::Eclat*,int&,std::int64_t,Casse);
    bool trip_avancer_eclats(Etat::Eclat*,float);
    void trip_recaler_eclats(Etat::Eclat*,float);
    void trip_fantome(Etat::Fantome&,float);
    void trip_fondu_jumelles(float*,int,float);
    void trip_ecran(AnimationVitre&,float,bool,float,float);
}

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

// Touches 1, 2 et 3 : cet objet, seul, tout de suite.
inline void appeler(Etat& t, trip::Genre g, float devant) {
    t.objets = {};
    t.objets[0] = {g, 0.f, 0.f, devant + 1100.f, 620.f, 0.f, false};
    t.objets[0].variante = trip::lieuVoulu(trip::courant(), g);
}

} // namespace jeutrip
