// L'avertissement avant de jouer : le texte, sa version, et dans quelle langue le montrer. Dessin : AffichageTrip.hpp ;
// entrées : VueTrip.mm. Inclus par l'affichage et par la vue du jeu.
#pragma once
#ifdef __APPLE__
#include <CoreFoundation/CoreFoundation.h>
#endif
#include <array>
#include <cstdio>
#include <cstdlib>

namespace avertissement {

// À augmenter quand le texte change de sens : l'écran revient alors une fois chez tout le monde. Zéro : jamais lu.
inline constexpr int kVersion = 2; // 2 : la 0.2.0 et ses scènes nouvelles, dont les araignées

enum Place : int { Absent = 0, AvantDeJouer = 1, Relu = 2, Carnet = 3 };   // Etat::avertissement ; Relu : ouvert depuis la pause ; Carnet : ce qu'il a trouvé (AffichageCollection.hpp)
enum Choix : int { Ouvrir = 0, Jouer = 1, JouerConfort = 2, Fermer = 3, OuvrirCarnet = 4 };  // valeur de l'action Avertissement

struct Texte {
    const char *titre, *contenu, *crises, *medecin, *malaise;
    const char *jouer, *confort, *noteConfort, *retour;
};
// La note du bouton Confort ne dit que ce qu'il fait : des couleurs calmes, presque rien qui bouge, ni la Chose, ni les mains, ni le
// gouffre. Il reste des crânes, des os et de la chair sur les obstacles d'Enfer : ne pas écrire « sans sang ni monstres ».
// Il réduit les éclairs sans les empêcher tous (ECLAIRS.md) : ne jamais écrire qu'il protège.
inline constexpr std::array<Texte, 3> kTextes{{
    {"Avertissement",
     "Ce jeu contient des éclairs, des mouvements rapides et des scènes sombres (sang, monstres, araignées).",
     "Il peut provoquer des crises d’épilepsie chez les personnes photosensibles, même sans antécédent.",
     "Si vous êtes concerné, demandez l’avis d’un médecin avant de jouer.",
     "Arrêtez-vous tout de suite en cas de malaise.",
     "Jouer", "Jouer en Confort", "moins d’éclairs et de mouvement, scènes sombres adoucies", "Retour"},
    {"Warning",
     "This game contains flashing lights, fast motion and dark scenes (blood, monsters, spiders).",
     "It may trigger epileptic seizures in people with photosensitivity, even with no previous history.",
     "If this applies to you, ask a doctor before playing.",
     "Stop playing immediately if you feel unwell.",
     "Play", "Play in Comfort mode", "fewer flashes, less motion, softer dark scenes", "Back"},
    {"Advertencia",
     "Este juego contiene destellos, movimientos rápidos y escenas oscuras (sangre, monstruos, arañas).",
     "Puede provocar crisis epilépticas en personas fotosensibles, incluso sin antecedentes.",
     "Si es tu caso, consulta a un médico antes de jugar.",
     "Deja de jugar de inmediato si te encuentras mal.",
     "Jugar", "Jugar en modo Confort", "menos destellos y movimiento, escenas oscuras suavizadas", "Volver"},
}};

// La première langue du système : 0 français, 1 anglais, 2 espagnol, comme FRicocheyUserSettings. Toute autre : anglais.
// TRIP_LANGUE=fr, en ou es : pour les photos.
inline int langue(const char* langueSysteme = nullptr) {
    char code[16] = "en";
    if (const char* v = std::getenv("TRIP_LANGUE")) std::snprintf(code, sizeof code, "%s", v);
    else if (langueSysteme) std::snprintf(code, sizeof code, "%s", langueSysteme);
#ifdef __APPLE__
    else if (CFArrayRef langues = CFLocaleCopyPreferredLanguages()) {
        if (CFArrayGetCount(langues) > 0) CFStringGetCString(CFStringRef(CFArrayGetValueAtIndex(langues, 0)), code, sizeof code, kCFStringEncodingUTF8);
        CFRelease(langues);
    }
#endif
    const auto est = [&](char a, char b) { return code[0] == a && code[1] == b && (!code[2] || code[2] == '-' || code[2] == '_'); };
    return est('f', 'r') ? 0 : est('e', 's') ? 2 : 1;
}

} // namespace avertissement
