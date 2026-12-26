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
// Ce que chaque produit fait pleuvoir le plus souvent : dans l'ordre Buvard, champignons, Neon, herbe, datura.
inline constexpr int kGouts[5][6] = {{ArcEnCiel, Disco, Triple, Feu, Attire, Pluie}, {Geante, Minuscule, GrosseBoule, Gravite, Filet, Pluie}, {Triple, Turbo, Disco, Feu, Attire, ArcEnCiel},
    {Ralenti, Fumee, Colle, Filet, GrosseBoule, Pluie}, {Envers, Minuscule, Gravite, Filet, Feu, Fumee}};
inline constexpr int kPrixSouffle = 100, kPrixMonte = 50; // éclats : chaque souffle acheté rend le suivant plus cher

struct Etat {
    std::array<int, kCharmes> charmes{};   // combien de fois chacun a été choisi
    std::array<float, kLoots> loots{};     // s qui restent
    int eclats = 0, gagnes = 0, souffles = 0, achetes = 0; // éclats vers le prochain souffle ; de toute la nuit ; souffles gagnés, à prendre par le jeu
    int ratesVus = 0, renvois = 0; bool ange = false; // l'ange de ce trip a déjà servi
    int dernierLoot = -1; float depuisLoot = 0;
    float cherte = 1; // ce que coûte un souffle cette nuit (nuit::cherteNuit)
    std::uint32_t tirage = 88172645u;
    float hasard() { tirage ^= tirage << 13; tirage ^= tirage >> 17; tirage ^= tirage << 5; return float(tirage & 0xffffu) / 65535.f; }
    bool actif(Loot l) const { return loots[size_t(l)] > 0; }
    int total() const { int n = 0; for (int c : charmes) n += c; return n; }
};
inline int prix(const Etat& b) { return int(b.cherte * float(kPrixSouffle + kPrixMonte * b.achetes) + .5f); }
inline void payer(Etat& b, int n) { // n éclats, plus ce que les bonus ajoutent
    n *= (b.charmes[Jackpot] ? 2 : 1) * (b.actif(Envers) ? 3 : b.actif(Minuscule) || b.actif(Disco) ? 2 : 1);
    b.gagnes += n; b.eclats += n; while (b.eclats >= prix(b)) { b.eclats -= prix(b); ++b.achetes; ++b.souffles; }
}
inline constexpr bool pret(int) { return true; }
inline int tirerLoot(Etat& b, int produit) { // trois fois sur quatre dans le goût du produit, jamais deux fois le même de suite
    int l = -1; for (int i = 0; i < 12 && (l < 0 || !pret(l) || l == b.dernierLoot || b.actif(Loot(l))); ++i) l = b.hasard() < .75f ? kGouts[std::clamp(produit, 0, 4)][int(b.hasard() * 5.999f)] : int(b.hasard() * (float(kLoots) - .001f));
    b.dernierLoot = l; b.depuisLoot = 0; return l;
}
inline void ramasser(Etat& b, int l) {
    if (l < 0 || l >= kLoots) return;
    const float d = kFichesLoots[l].duree * (b.charmes[Gourmand] && !kFichesLoots[l].malus ? 2.f : 1.f);
    if (l == Geante) b.loots[Minuscule] = 0; if (l == Minuscule) b.loots[Geante] = 0; if (l == Turbo) b.loots[Ralenti] = 0; if (l == Ralenti) b.loots[Turbo] = 0;
    b.loots[size_t(l)] = std::max(b.loots[size_t(l)], d); payer(b, l == Pluie ? 12 : 1);
}
// Deux charmes à choisir : différents, et de préférence de ceux qu'il n'a pas encore. Un même charme se cumule deux fois au plus.
inline std::array<int, 2> proposer(Etat& b) {
    std::array<int, 2> r{-1, -1};
    for (int k = 0; k < 2; ++k) for (int i = 0; i < 60 && r[size_t(k)] < 0; ++i) {
        const int c = int(b.hasard() * (float(kCharmes) - .001f)), eu = b.charmes[size_t(c)];
        const bool unSeul = c == MainSure || c == Aimant || c == Braise || c == Jumelle || c == Echo || c == Gourmand || c == Jackpot || c == Ange || c == OeilLent;
        if (c == r[0] || eu >= 2 || (unSeul && eu) || (eu && i < 30)) continue;
        r[size_t(k)] = c;
    }
    if (r[0] < 0) r[0] = Souffle; if (r[1] < 0) r[1] = r[0] == Souffle ? GrandeVitre : Souffle; return r;
}
inline void choisir(Etat& b, int c) { if (c < 0 || c >= kCharmes) return; ++b.charmes[size_t(c)]; if (c == Souffle) ++b.souffles; }
inline void nouveauTrip(Etat& b) { b.ange = false; }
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
    r.rythme = (1.f - .34f * fondu(Ralenti)) * (1.f + .12f * fondu(Turbo)); r.avance = (1.f + .16f * float(b.charmes[VentDos])) * (1.f + 1.4f * fondu(Turbo));
    r.attraction = b.charmes[Aimant] ? 1.f : 0.f; r.gravite = fondu(Gravite); r.boule = 1.f + .75f * fondu(GrosseBoule);
    r.envers = b.actif(Envers); r.colle = b.actif(Colle); r.attire = b.actif(Attire); r.oeilLent = b.charmes[OeilLent] > 0;
    r.feu = b.actif(Feu) || (b.charmes[Braise] && b.renvois > 0 && b.renvois % 5 == 0); r.force = b.charmes[Echo] ? 2 : 1; return r;
}
} // namespace bonus
