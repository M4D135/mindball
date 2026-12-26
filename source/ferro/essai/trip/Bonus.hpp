// Ce qu'on ramasse. Les charmes : un gardien vaincu en propose deux, on en garde un toute la nuit. Les loots : lâchés par ce qui casse,
// ils durent quelques secondes. Les éclats : la monnaie de la nuit, cent valent un souffle. La règle seule (tests/Bonus.cpp).
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace bonus {
enum Charme { GrandeVitre, MainSure, Aimant, Braise, Jumelle, VentDos, Souffle, OeilLent, Echo, Gourmand, Jackpot, Ange, kCharmes };
enum Loot { Geante, Minuscule, Triple, Feu, Filet, Ralenti, Turbo, Envers, Colle, Attire, GrosseBoule, Gravite, Fumee, Disco, ArcEnCiel, Pluie, kLoots };
struct Nom { const char* nom[3]; const char* effet[3]; }; // français, anglais, espagnol
inline constexpr Nom kNomsCharmes[kCharmes] = {
    {{"GRANDE VITRE", "BIG GLASS", "GRAN CRISTAL"}, {"ta vitre grandit", "your glass grows", "tu cristal crece"}},
    {{"MAIN SÛRE", "SAFE HANDS", "MANO SEGURA"}, {"un raté sur trois ne compte pas", "one miss in three is free", "uno de cada tres fallos no cuenta"}},
    {{"AIMANT", "MAGNET", "IMÁN"}, {"la boule revient vers toi", "the ball comes back to you", "la bola vuelve hacia ti"}},
    {{"BRAISE", "EMBER", "BRASA"}, {"tous les cinq renvois, la boule s'enflamme", "every fifth return, the ball ignites", "cada cinco golpes, la bola arde"}},
    {{"DEUXIÈME BOULE", "SECOND BALL", "SEGUNDA BOLA"}, {"deux boules contre les gardiens", "two balls against guardians", "dos bolas contra los guardianes"}},
    {{"VENT DANS LE DOS", "TAILWIND", "VIENTO A FAVOR"}, {"tu avances plus vite", "you move faster", "avanzas más rápido"}},
    {{"SOUFFLE", "BREATH", "ALIENTO"}, {"une chance de plus", "one more chance", "una oportunidad más"}},
    {{"ŒIL LENT", "SLOW EYE", "OJO LENTO"}, {"la boule ralentit près de toi", "the ball slows near you", "la bola frena cerca de ti"}},
    {{"ÉCHO", "ECHO", "ECO"}, {"tes coups comptent double", "your hits count twice", "tus golpes valen doble"}},
    {{"GOURMAND", "SWEET TOOTH", "GOLOSO"}, {"les trouvailles durent deux fois plus longtemps", "finds last twice as long", "los hallazgos duran el doble"}},
    {{"JACKPOT", "JACKPOT", "JACKPOT"}, {"deux fois plus d'éclats", "twice the shards", "el doble de fragmentos"}},
    {{"ANGE GARDIEN", "GUARDIAN ANGEL", "ÁNGEL GUARDIÁN"}, {"un raté sauvé à chaque trip", "one miss saved each trip", "te salva un fallo en cada viaje"}}};
struct FicheLoot { Nom nom; float duree; bool malus; }; // duree 0 : tout de suite
inline constexpr FicheLoot kFichesLoots[kLoots] = {
    {{{"GÉANTE", "GIANT", "GIGANTE"}, {"", "", ""}}, 12, false}, {{{"MINUSCULE", "TINY", "DIMINUTO"}, {"éclats doublés", "double shards", "fragmentos dobles"}}, 8, true},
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
struct Trouvaille { std::uint32_t graine; std::int32_t objet; };
struct Offre { std::uint32_t graine; std::int32_t choix[2]; };
extern "C" Hasard trip_hasard_bonus(std::uint32_t graine);
extern "C" Trouvaille trip_butin(std::uint32_t graine, std::int32_t produit, std::int32_t dernier, std::uint32_t actifs,
                                 std::uint32_t malus, std::uint32_t connus, bool recompense, bool appui);
extern "C" Offre trip_charmes(std::uint32_t graine, std::uint32_t possedes, std::uint32_t doubles, std::uint32_t connus);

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
    bool actif(Loot l) const { return loots[size_t(l)] > 0; }
    int total() const { int n = 0; for (int c : charmes) n += c; return n; }
};
inline int prix(const Etat& b) { return int(b.cherte * float(kPrixSouffle + kPrixMonte * b.achetes) + .5f); }
inline void payer(Etat& b, int n) { // n éclats, plus ce que les bonus ajoutent
    n *= (b.charmes[Jackpot] ? 2 : 1) * (b.actif(Envers) ? 3 : b.actif(Minuscule) || b.actif(Disco) ? 2 : 1);
    b.gagnes += n; b.eclats += n; while (b.eclats >= prix(b)) { b.eclats -= prix(b); ++b.achetes; ++b.souffles; }
}
// Après deux chutes réelles, un peu plus de portée. Les deux prochains
// renvois rendent la vitre à sa taille normale, en douceur dans la simulation.
inline void rate(Etat& b) {
    b.renvois = 0;
    b.ratesDeSuite = std::min(2, b.ratesDeSuite + 1);
    if (b.ratesDeSuite == 2) b.appui = 2;
}
inline void renvoi(Etat& b) {
    ++b.renvois;
    b.ratesDeSuite = 0;
    if (b.appui > 0) --b.appui;
}
inline void guirlande(Etat& b) {
    // De quoi récupérer le cadeau du quatrième anneau sans lâcher la boule.
    b.loots[Attire] = std::max(b.loots[Attire], 4.5f);
}
inline int tirerLoot(Etat& b, int produit, bool recompense = false, unsigned connus = 0) {
    constexpr auto malus = [] {
        std::uint32_t masque = 0;
        for (int l = 0; l < kLoots; ++l) if (kFichesLoots[l].malus) masque |= 1u << l;
        return masque;
    }();
    std::uint32_t actifs = 0;
    for (int l = 0; l < kLoots; ++l) if (b.actif(Loot(l))) actifs |= 1u << l;
    const auto r = trip_butin(b.tirage, produit, b.dernierLoot, actifs, malus, connus, recompense, b.appui > 0);
    b.tirage = r.graine; b.dernierLoot = r.objet; b.depuisLoot = 0;
    return r.objet;
}
inline void ramasser(Etat& b, int l) {
    if (l < 0 || l >= kLoots) return;
    const float d = kFichesLoots[l].duree * (b.charmes[Gourmand] && !kFichesLoots[l].malus ? 2.f : 1.f);
    if (l == Geante) b.loots[Minuscule] = 0; if (l == Minuscule) b.loots[Geante] = 0; if (l == Turbo) b.loots[Ralenti] = 0; if (l == Ralenti) b.loots[Turbo] = 0;
    b.loots[size_t(l)] = std::max(b.loots[size_t(l)], d); payer(b, l == Pluie ? 12 : 1);
}
// Deux charmes à choisir : différents, et de préférence de ceux qu'il n'a pas encore. Un même charme se cumule deux fois au plus.
inline std::array<int, 2> proposer(Etat& b, unsigned connus = 0) {
    std::uint32_t possedes = 0, doubles = 0;
    for (int c = 0; c < kCharmes; ++c) {
        if (b.charmes[size_t(c)]) possedes |= 1u << c;
        if (b.charmes[size_t(c)] >= 2) doubles |= 1u << c;
    }
    const auto r = trip_charmes(b.tirage, possedes, doubles, connus);
    b.tirage = r.graine;
    return {r.choix[0], r.choix[1]};
}
inline void choisir(Etat& b, int c) { if (c < 0 || c >= kCharmes) return; ++b.charmes[size_t(c)]; if (c == Souffle) ++b.souffles; }
inline void nouveauTrip(Etat& b) { b.ange = false; b.ratesDeSuite = b.appui = 0; }
// Un raté : rend vrai s'il est sauvé, et dit pourquoi (le charme, ou -2 pour le filet).
inline bool sauver(Etat& b, int& parQui) {
    if (b.actif(Filet)) { parQui = -2; return true; }
    if (b.charmes[Ange] && !b.ange) { b.ange = true; parQui = Ange; return true; }
    if (b.charmes[MainSure] && ++b.ratesVus % 3 == 0) { parQui = MainSure; return true; }
    return false;
}
inline void pas(Etat& b, float dt) { b.depuisLoot += dt; for (float& l : b.loots) l = std::max(0.f, l - dt); }
// Ce que le jeu en fait à chaque pas.
struct Reglages { float vitre = 1, rythme = 1, avance = 1, attraction = 0, gravite = 0, boule = 1; bool envers = false, colle = false, feu = false, attire = false, oeilLent = false; int force = 1; };
inline Reglages reglages(const Etat& b) {
    Reglages r; const auto fondu = [&](Loot l) { return std::min(1.f, b.loots[size_t(l)] / .5f); }; // les derniers instants reviennent en douceur
    r.vitre = (1.f + .13f * float(b.charmes[GrandeVitre])) * (1.f + .45f * fondu(Geante)) * (1.f - .30f * fondu(Minuscule));
    if (b.appui) r.vitre = std::max(r.vitre, 1.f + .07f * float(b.appui));
    r.rythme = (1.f - .34f * fondu(Ralenti)) * (1.f + .12f * fondu(Turbo)); r.avance = (1.f + .16f * float(b.charmes[VentDos])) * (1.f + 1.4f * fondu(Turbo));
    r.attraction = b.charmes[Aimant] ? 1.f : 0.f; r.gravite = fondu(Gravite); r.boule = 1.f + .75f * fondu(GrosseBoule);
    r.envers = b.actif(Envers); r.colle = b.actif(Colle); r.attire = b.actif(Attire); r.oeilLent = b.charmes[OeilLent] > 0;
    r.feu = b.actif(Feu) || (b.charmes[Braise] && b.renvois > 0 && b.renvois % 5 == 0); r.force = b.charmes[Echo] ? 2 : 1; return r;
}
} // namespace bonus
