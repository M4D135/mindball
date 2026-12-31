// Ce qu'on ramasse. Les charmes : un gardien vaincu en propose deux, on en garde un toute la nuit. Les loots : lâchés par ce qui casse,
// ils durent quelques secondes. Les éclats : la monnaie de la nuit, cent valent un souffle. La règle seule (tests/Bonus.cpp).
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstddef>

namespace bonus {
enum Charme { GrandeVitre, MainSure, Aimant, Braise, Jumelle, VentDos, Souffle, OeilLent, Echo, Gourmand, Jackpot, Ange, kCharmes };
enum Loot { Geante, Minuscule, Triple, Feu, Filet, Ralenti, Turbo, Envers, Colle, Attire, GrosseBoule, Gravite, Fumee, Disco, ArcEnCiel, Pluie, kLoots };
struct Nom { const char* nom[3]; const char* effet[3]; }; // français, anglais, espagnol
inline constexpr Nom kNomsCharmes[kCharmes] = {
    {{"GRANDE VITRE", "BIG GLASS", "GRAN CRISTAL"}, {"ta vitre grandit", "your glass grows", "tu cristal crece"}},
    {{"MAIN SÛRE", "SAFE HANDS", "MANO SEGURA"}, {"un raté sur trois ne compte pas", "one miss in three is free", "uno de cada tres fallos no cuenta"}},
    {{"AIMANT", "MAGNET", "IMÁN"}, {"la boule revient vers toi", "the ball comes back to you", "la bola vuelve hacia ti"}},
    {{"BRAISE", "EMBER", "BRASA"}, {"tous les cinq renvois, la boule s'enflamme", "every fifth return, the ball ignites", "cada cinco golpes, la bola arde"}},
    {{"DEUXIÈME BOULE", "SECOND BALL", "SEGUNDA BOLA"}, {"deux boules en salle d’arcade", "two balls in arcade rooms", "dos bolas en salas arcade"}},
    {{"VENT DANS LE DOS", "TAILWIND", "VIENTO A FAVOR"}, {"tu avances plus vite", "you move faster", "avanzas más rápido"}},
    {{"SOUFFLE", "BREATH", "ALIENTO"}, {"une chance de plus", "one more chance", "una oportunidad más"}},
    {{"ŒIL LENT", "SLOW EYE", "OJO LENTO"}, {"la boule ralentit près de toi", "the ball slows near you", "la bola frena cerca de ti"}},
    {{"ÉCHO", "ECHO", "ECO"}, {"tes coups comptent double", "your hits count twice", "tus golpes valen doble"}},
    {{"GOURMAND", "SWEET TOOTH", "GOLOSO"}, {"les trouvailles durent deux fois plus longtemps", "finds last twice as long", "los hallazgos duran el doble"}},
    {{"JACKPOT", "JACKPOT", "JACKPOT"}, {"deux fois plus d'éclats", "twice the shards", "el doble de fragmentos"}},
    {{"ANGE GARDIEN", "GUARDIAN ANGEL", "ÁNGEL GUARDIÁN"}, {"un raté sauvé à chaque trip", "one miss saved each trip", "te salva un fallo en cada viaje"}}};
struct FicheLoot { Nom nom; float duree; bool malus; }; // duree 0 : tout de suite
inline constexpr FicheLoot kFichesLoots[kLoots] = {
    {{{"GÉANTE", "GIANT", "GIGANTE"}, {"", "", ""}}, 12, false}, {{{"MINUSCULE", "TINY", "DIMINUTO"}, {"petite boule, éclats doublés", "small ball, double shards", "bola pequeña, fragmentos dobles"}}, 8, true},
    {{{"TROIS BOULES", "THREE BALLS", "TRES BOLAS"}, {"", "", ""}}, 0, false}, {{{"BOULE DE FEU", "FIREBALL", "BOLA DE FUEGO"}, {"", "", ""}}, 10, false},
    {{{"FILET", "SAFETY NET", "RED DE SEGURIDAD"}, {"rien ne passe", "nothing gets by", "nada se escapa"}}, 14, false}, {{{"AU RALENTI", "SLOW MOTION", "CÁMARA LENTA"}, {"", "", ""}}, 9, false},
    {{{"TURBO", "TURBO", "TURBO"}, {"", "", ""}}, 4, false}, {{{"À L'ENVERS", "UPSIDE DOWN", "AL REVÉS"}, {"éclats triplés", "triple shards", "fragmentos triples"}}, 7, true},
    {{{"COLLANTE", "STICKY", "PEGAJOSO"}, {"la boule reste, relâche-la", "the ball sticks; let it go", "la bola se pega, suéltala"}}, 12, false}, {{{"TOUT VIENT À TOI", "EVERYTHING COMES TO YOU", "TODO VIENE A TI"}, {"", "", ""}}, 14, false},
    {{{"GROSSE BOULE", "BIG BALL", "BOLA GRANDE"}, {"", "", ""}}, 12, false}, {{{"GRAVITÉ", "GRAVITY", "GRAVEDAD"}, {"la boule retombe", "the ball falls", "la bola cae"}}, 10, true},
    {{{"DANS LE COTON", "IN A HAZE", "ENTRE NUBES"}, {"", "", ""}}, 9, true}, {{{"DISCO", "DISCO", "DISCO"}, {"éclats doublés", "double shards", "fragmentos dobles"}}, 12, false},
    {{{"ARC-EN-CIEL", "RAINBOW", "ARCOÍRIS"}, {"chaque choc paie", "every hit pays", "cada golpe da premio"}}, 12, false}, {{{"PLUIE D'ÉCLATS", "SHARD RAIN", "LLUVIA DE FRAGMENTOS"}, {"", "", ""}}, 0, false}};
// Les numéros du carnet sont aussi ceux du module Rust semis/src/bonus.rs.
static_assert(Geante == 0 && Minuscule == 1 && Triple == 2 && Feu == 3 && Filet == 4 && Ralenti == 5 && Turbo == 6 &&
              Envers == 7 && Colle == 8 && Attire == 9 && GrosseBoule == 10 && Gravite == 11 && Fumee == 12 &&
              Disco == 13 && ArcEnCiel == 14 && Pluie == 15 && kLoots == 16);
static_assert(GrandeVitre == 0 && VentDos == 5 && Souffle == 6 && kCharmes == 12);
struct Hasard { std::uint32_t graine; float valeur; };
struct Offre { std::uint32_t graine; std::int32_t choix[2]; };
extern "C" Hasard trip_hasard_bonus(std::uint32_t graine);
inline constexpr int kPrixSouffle = 100, kPrixMonte = 50; // éclats : chaque souffle acheté rend le suivant plus cher

struct Etat {
    std::array<int, kCharmes> charmes{};   // combien de fois chacun a été choisi
    std::array<float, kLoots> loots{};     // s qui restent
    int eclats = 0, gagnes = 0, souffles = 0, achetes = 0; // éclats vers le prochain souffle ; de toute la nuit ; souffles gagnés, à prendre par le jeu
    int ratesVus = 0, renvois = 0; bool ange = false; // l'ange de ce trip a déjà servi
    int dernierLoot = -1; float depuisLoot = 0;
    int ratesDeSuite = 0, appui = 0; // propre à la partie, jamais inscrit au carnet
    float cherte = 1; // ce que coûte un souffle cette nuit (nuit::cherteNuit)
    std::uint32_t tirage = 88172645u;
    float hasard() { const auto h = trip_hasard_bonus(tirage); tirage = h.graine; return h.valeur; }
    bool actif(Loot l) const;
    int total() const;
};
struct Reglages { float vitre = 1, rythme = 1, avance = 1, attraction = 0, gravite = 0, boule = 1; bool envers = false, colle = false, feu = false, attire = false, oeilLent = false; int force = 1; };
static_assert(sizeof(Etat)==164 && alignof(Etat)==4 && offsetof(Etat,ange)==136 && offsetof(Etat,dernierLoot)==140);
static_assert(sizeof(Reglages)==36 && offsetof(Reglages,force)==32 && sizeof(Offre)==12);
struct Parure {
    std::array<float, kLoots> forces;
    float maximum, diametre;
};
static_assert(sizeof(Parure)==72 && alignof(Parure)==4 && offsetof(Parure,diametre)==68);
extern "C" Parure trip_parure_decor(const Etat&, bool plusieurs, bool feu, bool pluie, float age, int genre);
// Les tailles de vitre et les accélérations sont calculées dans bonus/effets.rs.
// La vitesse transversale reste en double précision dans la simulation.
struct Commandes {
    float dt, vitre, envers, x, y;
    bool robot, filet;
};
struct Vol {
    double vx, vy;
    float dt, rythme, croisiere, portage, minimum, profondeur, vitesse, colle, perce;
    float largeur, hauteur, x, y, cibleX, cibleY;
    int nuits;
    bool envol, retenue;
};
static_assert(sizeof(Commandes)==24 && offsetof(Commandes,robot)==20);
static_assert(sizeof(Vol)==88 && offsetof(Vol,nuits)==76 && offsetof(Vol,retenue)==81);
extern "C" void trip_bonus_commandes(const Etat&, Reglages&, Commandes&);
extern "C" void trip_bonus_alliage(const Etat&, Reglages&, Commandes&, int, float);
// Un second effet pendant quatre secondes. Le compteur est propre à chaque
// famille. Un cycle couvre les seize alliages sans consommer le hasard du jeu.
struct Alliage {
    std::array<std::uint8_t,kLoots> cycle{};
    int objet=-1, indice=0;
    float reste=0.f;
    void prendre(const Etat& b,int l){
        if(l<0||l>=kLoots)return;
        auto& rang=cycle[size_t(l)];
        if(!rang)rang=1+int(((b.tirage>>12)+7u*unsigned(l))&15u);
        objet=l;
        indice=int(rang)-1;
        rang=1+((indice+5)&15);
        reste=4.f;
    }
    void pas(float dt){reste=std::max(0.f,reste-dt);}
    float intensite(const Etat& b)const{
        if(reste<=0.f||objet<0)return 0.f;
        const bool malus=kFichesLoots[objet].malus;
        if(malus&&b.appui>0)return 0.f;
        const float k=std::min(1.f,reste*2.f);
        return malus?-k:k;
    }
    void appliquer(const Etat& b,Reglages& r,Commandes& c)const{
        if(reste>0.f)trip_bonus_alliage(b,r,c,indice,intensite(b));
    }
};
extern "C" void trip_bonus_vol(const Reglages&, Vol&);
extern "C" {
    bool trip_bonus_actif(const Etat&, int);
    int trip_bonus_total(const Etat&);
    int trip_bonus_prix(const Etat&);
    void trip_bonus_payer(Etat&, int);
    void trip_bonus_rate(Etat&);
    void trip_bonus_renvoi(Etat&);
    void trip_bonus_guirlande(Etat&);
    int trip_bonus_tirer_loot(Etat&, int, bool, unsigned, unsigned);
    void trip_bonus_ramasser(Etat&, int, float, bool);
    Offre trip_bonus_proposer(Etat&, unsigned);
    void trip_bonus_choisir(Etat&, int);
    void trip_bonus_nouveau_trip(Etat&);
    int trip_bonus_sauver(Etat&);
    void trip_bonus_pas(Etat&, float);
    void trip_bonus_reglages(const Etat&, Reglages&);
}
inline bool Etat::actif(Loot l) const { return trip_bonus_actif(*this, l); }
inline int Etat::total() const { return trip_bonus_total(*this); }
inline int prix(const Etat& b) { return trip_bonus_prix(b); }
inline void payer(Etat& b, int n) { trip_bonus_payer(b, n); }
inline void rate(Etat& b) { trip_bonus_rate(b); }
inline void renvoi(Etat& b) { trip_bonus_renvoi(b); }
inline void guirlande(Etat& b) { trip_bonus_guirlande(b); }
inline constexpr auto kMasqueMalus = [] {
    std::uint32_t masque = 0;
    for (int l = 0; l < kLoots; ++l) if (kFichesLoots[l].malus) masque |= 1u << l;
    return masque;
}();
inline int tirerLoot(Etat& b, int produit, bool recompense = false, unsigned connus = 0) {
    return trip_bonus_tirer_loot(b, produit, recompense, connus, kMasqueMalus);
}
inline void ramasser(Etat& b, int l) {
    if (l < 0 || l >= kLoots) return;
    trip_bonus_ramasser(b, l, kFichesLoots[l].duree, kFichesLoots[l].malus);
}
inline std::array<int, 2> proposer(Etat& b, unsigned connus = 0) {
    const auto r = trip_bonus_proposer(b, connus);
    return {r.choix[0], r.choix[1]};
}
inline void choisir(Etat& b, int c) { trip_bonus_choisir(b, c); }
inline void nouveauTrip(Etat& b) { trip_bonus_nouveau_trip(b); }
inline bool sauver(Etat& b, int& parQui) {
    const int cause = trip_bonus_sauver(b);
    if (cause == -1) return false;
    parQui = cause;
    return true;
}
inline void pas(Etat& b, float dt) { trip_bonus_pas(b, dt); }
inline Reglages reglages(const Etat& b) { Reglages r; trip_bonus_reglages(b, r); return r; }
} // namespace bonus
