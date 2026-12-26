// Essai de la nuit (Nuit.hpp), sans jeu ni écran :
//   xcrun clang++ -std=c++20 -O2 tests/Nuit.cpp -o nuit && ./nuit <dossier jetable>
// Vérifications : l'avance qui ne redescend pas, l'heure dans les trois langues, l'aube au huitième,
// les souffles, le livre absent, coupé, faux et relu, les onze lieux, le bonus de nuit.
#include "../Nuit.hpp"
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
using namespace nuit;
static int echecs = 0, compteur = 0;
static void dit(const char* quoi, bool ok) {
    std::printf("%s : %s\n", quoi, ok ? "oui" : "NON"); ++compteur; echecs += !ok;
}
static bool est(const std::string& a, const char* b) { return a == b; }

static void testerConstantesEtHeures() {
    dit("le debut de la nuit est a 22 h", kDebut == 22);
    dit("la nuit compte huit heures", kHeures == 8);
    dit("trois souffles par nuit", kSouffles == 3);
    dit("heure francaise a 22 h", est(heure(0, Langue::Francais), "22 h"));
    dit("heure francaise a 23 h", est(heure(60, Langue::Francais), "23 h"));
    dit("heure francaise a minuit", est(heure(120, Langue::Francais), "0 h"));
    dit("heure francaise a 23 h 40", est(heure(100, Langue::Francais), "23 h 40"));
    dit("heure francaise a 3 h 40", est(heure(340, Langue::Francais), "3 h 40"));
    dit("heure francaise a l'aube", est(heure(480, Langue::Francais), "6 h"));
    dit("heure anglaise a 22 h", est(heure(0, Langue::Anglais), "10:00 PM"));
    dit("heure anglaise a 23 h", est(heure(60, Langue::Anglais), "11:00 PM"));
    dit("heure anglaise a minuit", est(heure(120, Langue::Anglais), "12:00 AM"));
    dit("heure anglaise a 3 h 40", est(heure(340, Langue::Anglais), "3:40 AM"));
    dit("heure anglaise a l'aube", est(heure(480, Langue::Anglais), "6:00 AM"));
    dit("heure espagnole a 22 h", est(heure(0, Langue::Espagnol), "22:00"));
    dit("heure espagnole a 3 h 40", est(heure(340, Langue::Espagnol), "3:40"));
    dit("heure espagnole a l'aube", est(heure(480, Langue::Espagnol), "6:00"));
    dit("heure par numero de langue 0", est(heure(340, 0), "3 h 40"));
    dit("heure par numero de langue 1", est(heure(340, 1), "3:40 AM"));
    dit("heure par numero de langue 2", est(heure(340, 2), "3:40"));
    dit("heure en dessous de 22 h ramenee a 22 h", est(heure(-5, Langue::Francais), "22 h"));
    dit("heure au-dela de l'aube ramenee a 6 h", est(heure(9999, Langue::Francais), "6 h"));
    dit("heure en dessous de 22 h en anglais", est(heure(-5, Langue::Anglais), "10:00 PM"));
    dit("heure au-dela de l'aube en espagnol", est(heure(9999, Langue::Espagnol), "6:00"));
    dit("heure a 1 h 30 en francais", est(heure(90, Langue::Francais), "23 h 30"));
    dit("heure a 1 h 30 en anglais", est(heure(90, Langue::Anglais), "11:30 PM"));
    dit("heure a 1 h 30 en espagnol", est(heure(90, Langue::Espagnol), "23:30"));
}
static void testerLieux() {
    dit("Prisme 0 en francais", est(nomLieu(trip::Genre::Prisme, 0, Langue::Francais), "Le palais de cristal"));
    dit("Prisme 1 en anglais", est(nomLieu(trip::Genre::Prisme, 1, Langue::Anglais), "The Reef"));
    dit("Prisme 2 en espagnol", est(nomLieu(trip::Genre::Prisme, 2, Langue::Espagnol), "El bosque gigante"));
    dit("Prisme 3 en anglais", est(nomLieu(trip::Genre::Prisme, 3, Langue::Anglais), "The Watchers"));
    dit("Prisme 3 en francais", est(nomLieu(trip::Genre::Prisme, 3, Langue::Francais), "Ceux qui regardent"));
    dit("Prisme 3 en espagnol", est(nomLieu(trip::Genre::Prisme, 3, Langue::Espagnol), "Los que miran"));
    dit("Dub 0 en francais", est(nomLieu(trip::Genre::Dub, 0, Langue::Francais), "Negril, le soir"));
    dit("Dub 0 en espagnol", est(nomLieu(trip::Genre::Dub, 0, Langue::Espagnol), "Negril al atardecer"));
    dit("Dub 0 en anglais", est(nomLieu(trip::Genre::Dub, 0, Langue::Anglais), "Negril at Dusk"));
    dit("Dub 1 en francais", est(nomLieu(trip::Genre::Dub, 1, Langue::Francais), "Blue Mountains"));
    dit("Dub 1 en anglais", est(nomLieu(trip::Genre::Dub, 1, Langue::Anglais), "Blue Mountains"));
    dit("Dub 1 en espagnol", est(nomLieu(trip::Genre::Dub, 1, Langue::Espagnol), "Blue Mountains"));
    dit("Dub 2 en anglais", est(nomLieu(trip::Genre::Dub, 2, Langue::Anglais), "Kingston by Night"));
    dit("Dub 2 en francais", est(nomLieu(trip::Genre::Dub, 2, Langue::Francais), "Kingston, la nuit"));
    dit("Dub 2 en espagnol", est(nomLieu(trip::Genre::Dub, 2, Langue::Espagnol), "Kingston de noche"));
    dit("Dub 3 en francais", est(nomLieu(trip::Genre::Dub, 3, Langue::Francais), "La cabane"));
    dit("Dub 3 en anglais", est(nomLieu(trip::Genre::Dub, 3, Langue::Anglais), "The Shack"));
    dit("Dub 3 en espagnol", est(nomLieu(trip::Genre::Dub, 3, Langue::Espagnol), "La cabaña"));
    dit("Enfer 0 en francais", est(nomLieu(trip::Genre::Enfer, 0, Langue::Francais), "La chair"));
    dit("Enfer 0 en anglais", est(nomLieu(trip::Genre::Enfer, 0, Langue::Anglais), "The Flesh"));
    dit("Enfer 0 en espagnol", est(nomLieu(trip::Genre::Enfer, 0, Langue::Espagnol), "La carne"));
    dit("Enfer 1 en espagnol", est(nomLieu(trip::Genre::Enfer, 1, Langue::Espagnol), "La misa negra"));
    dit("Enfer 1 en anglais", est(nomLieu(trip::Genre::Enfer, 1, Langue::Anglais), "The Black Mass"));
    dit("Enfer 2 en anglais", est(nomLieu(trip::Genre::Enfer, 2, Langue::Anglais), "The Asylum"));
    dit("Enfer 2 en francais", est(nomLieu(trip::Genre::Enfer, 2, Langue::Francais), "L'asile"));
    dit("lieu inconnu donne un point d'interrogation", est(nomLieu(9, 0, Langue::Francais), "?"));
    dit("variante hors du tableau donne un point d'interrogation", est(nomLieu(trip::Genre::Enfer, 3, Langue::Francais), "?"));
    dit("genre Aucun donne un point d'interrogation", est(nomLieu(trip::Genre::Aucun, 0, Langue::Francais), "?"));
    dit("indice de Prisme 0", indiceLieu(1, 0) == 0);
    dit("indice de Dub 0", indiceLieu(2, 0) == 4);
    dit("indice de Enfer 2", indiceLieu(3, 2) == 10);
    dit("indice d'un genre inconnu", indiceLieu(9, 0) == -1);
    dit("indice d'une variante hors du tableau", indiceLieu(3, 3) == -1);
}
static void testerAvance() {
    Nuit nuit; trip::Etat e;
    suivre(nuit, e);
    dit("depart - aucune heure finie", nuit.heures == 0);
    dit("depart - avance nulle", nuit.avance == 0);
    dit("depart - trois souffles", nuit.souffles == 3);
    dit("depart - premiere nuit", nuit.numero == 1);
    dit("depart - pas d'aube", !nuit.aube);
    dit("depart - minutes nulles", minutes(nuit) == 0);
    dit("le premier trip se prend", trip::prendre(e, trip::Genre::Prisme, 0, 0, 0));
    suivre(nuit, e);
    dit("au palier 1, l'avance est nulle", nuit.avance == 0);
    e.elan = .5f; suivre(nuit, e);
    dit("l'elan monte l'avance du premier trip", nuit.avance == .125f);
    e.palier = 2; e.elan = 0; suivre(nuit, e);
    dit("le palier 2 donne le quart de l'heure", nuit.avance == .25f);
    e.elan = 1; suivre(nuit, e);
    dit("l'elan plein donne la moitie de l'heure", nuit.avance == .5f);
    e.palier = 1; e.elan = 0; suivre(nuit, e);
    dit("l'avance ne redescend pas dans un meme trip", nuit.avance == .5f);
    e.palier = 0; e.elan = 0; suivre(nuit, e);
    dit("l'avance ne redescend pas au palier 0", nuit.avance == .5f);
    dit("la moitie d'une heure vaut trente minutes", minutes(nuit) == 30);
    e.palier = 4; e.elan = 1; suivre(nuit, e);
    dit("le sommet remplit l'avance", nuit.avance == 1);
    dit("une heure pleine ecoulee", minutes(nuit) == 60);
    e.phase = trip::Phase::Envol; e.envol = .5f; suivre(nuit, e);
    dit("en envol, l'avance est pleine", nuit.avance == 1);
    trip::atterrir(e, trip::Genre::Dub);
    suivre(nuit, e);
    dit("un voyage de plus - une heure finie", nuit.heures == 1);
    dit("un voyage de plus - l'avance repart de zero", nuit.avance == 0);
    dit("le lieu traverse est retenu", nuit.lieux.size() == 1);
    dit("le lieu traverse est le Prisme", nuit.lieux[0].genre == 1);
    dit("le lieu traverse est la variante 0", nuit.lieux[0].variante == 0);
    e.elan = 1; suivre(nuit, e);
    dit("le depart des suivants est kNiveauPose", nuit.avance == 1.f / 3.f);
    e.palier = 5; e.elan = 0; suivre(nuit, e);
    dit("le sommet remplit l'avance des suivants", nuit.avance == 1);
    trip::atterrir(e, trip::Genre::Enfer);
    suivre(nuit, e);
    dit("deux voyages - deux heures finies", nuit.heures == 2);
    dit("deux lieux retenus dans l'ordre", nuit.lieux.size() == 2);
    dit("le second lieu est le Dub", nuit.lieux[1].genre == 2);
    dit("deux heures valent 120 minutes", minutes(nuit) == 120);
    e.phase = trip::Phase::Envol; suivre(nuit, e); e.phase = trip::Phase::Retour; suivre(nuit, e);
    dit("au retour, l'avance reste pleine", nuit.avance == 1);
}
static void testerAube() {
    Nuit nuit; trip::Etat e; e.voyages = 7;
    dit("le huitieme trip se prend", trip::prendre(e, trip::Genre::Prisme, 0, 0, 0)); e.variante = 2;
    suivre(nuit, e);
    dit("sept heures finies avant le huitieme", nuit.heures == 7);
    dit("pas d'aube avant la fin du huitieme", !nuit.aube);
    e.phase = trip::Phase::Fin; e.envol = 1; e.palier = trip::kSommet; suivre(nuit, e);
    dit("l'aube est atteinte au huitieme", nuit.aube);
    dit("huit heures finies a l'aube", nuit.heures == 8);
    dit("l'avance est pleine a l'aube", nuit.avance == 1);
    dit("l'aube vaut 480 minutes", minutes(nuit) == 480);
    dit("le dernier lieu est retenu", nuit.lieux.size() == 1);
    dit("le dernier lieu est la variante 2", nuit.lieux[0].variante == 2);
    dit("pas de reprise apres l'aube", !reprendrePossible(nuit));
    suivre(nuit, e);
    dit("l'aube repete ne compte le lieu qu'une fois", nuit.lieux.size() == 1);
    Nuit chute; trip::Etat f;
    dit("le trip se prend avant la chute", trip::prendre(f, trip::Genre::Prisme, 0, 0, 0));
    f.phase = trip::Phase::Fin; f.fin = 1; suivre(chute, f);
    dit("une chute n'est pas l'aube", !chute.aube);
    dit("une chute garde les heures finies", chute.heures == 0);
    dit("une chute garde l'avance", chute.avance >= 0);
}
static void testerSoufflesEtBonus() {
    Nuit nuit; trip::Etat e; suivre(nuit, e);
    dit("avant 23 h, pas de reprise", !reprendrePossible(nuit));
    e.voyages = 1; suivre(nuit, e);
    dit("a 23 h, la reprise est possible", reprendrePossible(nuit));
    nuit.souffles = 0;
    dit("sans souffle, pas de reprise", !reprendrePossible(nuit));
    nuit.souffles = 2;
    dit("avec un souffle, la reprise revient", reprendrePossible(nuit));
    nuit.souffles = 3;
    dit("trois souffles rendent la reprise", reprendrePossible(nuit));
    Nuit recommencee; recommencee.heures = 5; recommencee.avance = .7f; recommencee.souffles = 0; recommencee.aube = true; recommencee.lieux.push_back({1, 2});
    recommencer(recommencee, 3);
    dit("recommencer porte le numero de nuit", recommencee.numero == 3);
    dit("recommencer remet les heures a zero", recommencee.heures == 0);
    dit("recommencer remet l'avance a zero", recommencee.avance == 0);
    dit("recommencer rend les souffles", recommencee.souffles == 3);
    dit("recommencer eteint l'aube", !recommencee.aube);
    dit("recommencer vide les lieux", recommencee.lieux.empty());
    dit("aucune nuit gagnee - pas de bonus", bonusNuit(0) == 1);
    dit("une nuit gagnee - plus de 5 pour cent", bonusNuit(1) > 1.05f);
    dit("une nuit gagnee - moins de 7 pour cent", bonusNuit(1) < 1.07f);
    dit("quatre nuits gagnees - 24 pour cent", bonusNuit(4) == 1.24f);
    dit("le bonus plafonne a 24 pour cent", bonusNuit(10) == 1.24f);
    dit("un nombre negatif de nuits - pas de bonus", bonusNuit(-2) == 1);
    dit("deux nuits gagnees - 12 pour cent", bonusNuit(2) > 1.11f && bonusNuit(2) < 1.13f);
    dit("les gardiens apprennent, quatre rangs au plus", rangNuit(0) == 0 && rangNuit(3) == 3 && rangNuit(12) == 4 && rangNuit(-1) == 0);
    dit("un souffle coute plus cher, plus du double au plus", cherteNuit(0) == 1 && std::abs(cherteNuit(4) - 2.4f) < 1e-5f && cherteNuit(20) == cherteNuit(4));
}
static void testerLivre(const std::filesystem::path& base) {
    const std::filesystem::path d = base / "nuits-essai";
    { std::error_code err; std::filesystem::remove_all(d, err); }
    { std::error_code err; std::filesystem::create_directories(d, err); }
    {
        Livre absent = lire(d / "nuits.txt");
        dit("livre absent - aucun record", absent.record == -1);
        dit("livre absent - aucune nuit", absent.nuits == 0);
        dit("livre absent - aucune partie", absent.parties == 0);
        dit("livre absent - aucun lieu", absent.lieux == 0);
    }
    { std::ofstream(d / "nuits.txt") << "record 240\nnuits 1\n";
      Livre coupe = lire(d / "nuits.txt");
      dit("livre coupe - vide", coupe.record == -1);
      dit("livre coupe - aucune partie", coupe.parties == 0); }
    { std::ofstream(d / "nuits.txt") << "record abc\nnuits 1\nparties 2\nlieux 3\n";
      dit("livre faux - valeur non numerique", lire(d / "nuits.txt").record == -1); }
    { std::ofstream(d / "nuits.txt") << "record 240\nnuits 1\nparties 2\nlieux 3\ninconnu 0\n";
      dit("livre faux - cle inconnue", lire(d / "nuits.txt").parties == 0); }
    { std::ofstream(d / "nuits.txt") << "record 999\nnuits 1\nparties 2\nlieux 3\n";
      dit("livre faux - record au-dela de l'aube", lire(d / "nuits.txt").record == -1); }
    { std::ofstream(d / "nuits.txt") << "record 240\nnuits -1\nparties 2\nlieux 3\n";
      dit("livre faux - nombre negatif", lire(d / "nuits.txt").record == -1); }
    { std::ofstream(d / "nuits.txt") << "";
      dit("livre vide - vide", lire(d / "nuits.txt").record == -1); }
    { std::ofstream(d / "nuits.txt") << "record 240\nnuits 1\nparties 2\nlieux 2048\n";
      dit("livre faux - lieux au-dela des onze", lire(d / "nuits.txt").record == -1); }
    { std::ofstream(d / "nuits.txt") << "record 240\nnuits 1\nparties 2\n";
      dit("livre coupe - derniere cle manquante", lire(d / "nuits.txt").parties == 0); }
    { std::ofstream(d / "nuits.txt") << "record 240\nnuits 1\nparties 2\nlieux 3\nrecord 100\n";
      dit("livre faux - trop de lignes", lire(d / "nuits.txt").record == -1); }
    { std::ofstream(d / "nuits.txt") << "record 240\nnuits 1\nparties 2\nlieux 3\nsecrets 5\n";
      const Livre s = lire(d / "nuits.txt"); dit("livre relu - deux clins d'oeil", s.record == 240 && nombreSecrets(s) == 2); }
    { std::ofstream(d / "nuits.txt") << "record 240\nnuits 1\nparties 2\nlieux 3\n";
      const Livre s = lire(d / "nuits.txt"); dit("livre d'avant les clins d'oeil", s.record == 240 && nombreSecrets(s) == 0); }
    { std::ofstream(d / "nuits.txt") << "record 240\nnuits 1\nparties 2\nlieux 3\nsecrets 64\n";
      dit("livre faux - clins d'oeil au-dela des six", lire(d / "nuits.txt").record == -1); }
    { std::ofstream(d / "nuits.txt") << "record 240\nnuits 1\nparties 2\nlieux 3\nsecrets 1\ngardiens 262145\nsalles 3\ntrouvailles 7\ncharmes 1\n";
      const Livre s = lire(d / "nuits.txt"); dit("carnet relu - onze choses", nombreCarnet(s) == 2 + 1 + 2 + 2 + 3 + 1); }
    { std::ofstream(d / "nuits.txt") << "record 240\nnuits 1\nparties 2\nlieux 3\nsalles 3\nsalles 1\n";
      dit("carnet faux - deux fois la meme ligne", lire(d / "nuits.txt").record == -1); }
    { std::ofstream(d / "nuits.txt") << "record 240\nnuits 1\nparties 2\nlieux 3\ncharmes 4096\n";
      dit("carnet faux - charmes au-dela des douze", lire(d / "nuits.txt").record == -1); }
    { std::ofstream(d / "nuits.txt") << "salles 3\nrecord 240\nnuits 1\nparties 2\nlieux 3\n";
      dit("carnet faux - avant les quatre premieres lignes", lire(d / "nuits.txt").record == -1); }
    { std::ofstream(d / "nuits.txt") << "record\nnuits 1\nparties 2\nlieux 3\n";
      dit("livre faux - ligne sans valeur", lire(d / "nuits.txt").record == -1); }
    Livre l; l.record = 260; l.nuits = 2; l.parties = 17; l.gardiens = 1u << 18 | 5u; l.salles = 129; l.loots = 32769; l.charmes = 2048;
    decouvrir(l, trip::Genre::Prisme, 0);
    decouvrir(l, trip::Genre::Dub, 3);
    decouvrir(l, trip::Genre::Enfer, 2);
    dit("trois lieux decouverts", nombreDecouverts(l) == 3);
    dit("Enfer 2 decouvert", decouvert(l, trip::Genre::Enfer, 2));
    dit("Dub 0 pas decouvert", !decouvert(l, trip::Genre::Dub, 0));
    dit("lieu decouvert par numero", decouvert(l, 1, 0));
    dit("lieu inconnu jamais decouvert", !decouvert(l, 9, 0));
    dit("decouvrir un lieu deja connu ne change rien", [&] { decouvrir(l, 1, 0); return nombreDecouverts(l) == 3; }());
    dit("decouvrir un lieu inconnu ne change rien", [&] { decouvrir(l, 9, 0); return nombreDecouverts(l) == 3; }());
    dit("le livre s'ecrit", ecrire(d / "sous" / "nuits.txt", l));
    {
        Livre relu = lire(d / "sous" / "nuits.txt");
        dit("livre relu - record", relu.record == 260);
        dit("livre relu - nuits", relu.nuits == 2);
        dit("livre relu - parties", relu.parties == 17);
        dit("livre relu - lieux", relu.lieux == l.lieux);
        dit("livre relu - trois lieux decouverts", nombreDecouverts(relu) == 3);
        dit("livre relu - tout le carnet", relu.gardiens == l.gardiens && relu.salles == l.salles && relu.loots == l.loots && relu.charmes == l.charmes);
    }
    dit("aucun fichier provisoire apres ecriture", !std::filesystem::exists(d / "sous" / ".nuits.txt.tmp"));
    Livre l2; l2.record = 100; l2.nuits = 0; l2.parties = 18; l2.lieux = 1;
    dit("le livre se reecrit", ecrire(d / "sous" / "nuits.txt", l2));
    dit("livre reecrit - record", lire(d / "sous" / "nuits.txt").record == 100);
    dit("livre reecrit - parties", lire(d / "sous" / "nuits.txt").parties == 18);
    dit("livre reecrit - lieux", lire(d / "sous" / "nuits.txt").lieux == 1);
    Livre l3; l3.record = -1; l3.nuits = 0; l3.parties = 0; l3.lieux = 0;
    dit("un livre vide s'ecrit", ecrire(d / "vide.txt", l3));
    dit("un livre vide se relit vide", lire(d / "vide.txt").record == -1);
    { std::error_code err; std::filesystem::remove_all(d, err); }
}

int main(int n, char** v) {
    testerConstantesEtHeures();
    testerLieux();
    testerAvance();
    testerAube();
    testerSoufflesEtBonus();
    std::filesystem::path base = n >= 2 && v[1] && *v[1] ? std::filesystem::path(v[1]) : std::filesystem::temp_directory_path();
    { std::error_code err; if (std::filesystem::is_regular_file(base, err)) base = base.parent_path(); }
    testerLivre(base);
    std::printf("vérifications : %d, échecs : %d\n", compteur, echecs);
    std::printf(echecs ? "ÉCHEC : %d\n" : "Nuit : tout passe\n", echecs);
    return echecs ? 1 : 0;
}
