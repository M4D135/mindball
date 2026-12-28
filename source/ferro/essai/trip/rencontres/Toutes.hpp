// La liste des rencontres. Une fiche dont le fichier manque n'est jamais tirée : chacune s'écrit à part, dans rencontres/<Nom>.hpp et <Nom>.metal.
#pragma once
#include "../Rencontre.hpp"
#define RENCONTRES(X) \
    X(0, Fringale, fringale) X(1, Enceintes, enceintes) X(2, Chat, chat) X(3, Prunelle, prunelle) X(4, Chenille, chenille) X(5, RoiChampignon, roichampignon) \
    X(6, Masques, masques) X(7, Mante, mante) X(8, Duel, duel) X(9, Medecin, medecin) \
    X(10, Briques, briques) X(11, Automate, automate) X(12, Barils, barils) X(13, Envahisseurs, envahisseurs) X(14, Labyrinthe, labyrinthe) \
    X(15, Plateformes, plateformes) X(16, Boucles, boucles) X(17, PingPong, pingpong) \
    X(18, Bouc, bouc)
#if __has_include("Fringale.hpp")
#include "Fringale.hpp"
#define FICHE_Fringale &fringale::fiche
#else
#define FICHE_Fringale nullptr
#endif
#if __has_include("Enceintes.hpp")
#include "Enceintes.hpp"
#define FICHE_Enceintes &enceintes::fiche
#else
#define FICHE_Enceintes nullptr
#endif
#if __has_include("Chat.hpp")
#include "Chat.hpp"
#define FICHE_Chat &chat::fiche
#else
#define FICHE_Chat nullptr
#endif
#if __has_include("Prunelle.hpp")
#include "Prunelle.hpp"
#define FICHE_Prunelle &prunelle::fiche
#else
#define FICHE_Prunelle nullptr
#endif
#if __has_include("Chenille.hpp")
#include "Chenille.hpp"
#define FICHE_Chenille &chenille::fiche
#else
#define FICHE_Chenille nullptr
#endif
#if __has_include("RoiChampignon.hpp")
#include "RoiChampignon.hpp"
#define FICHE_RoiChampignon &roichampignon::fiche
#else
#define FICHE_RoiChampignon nullptr
#endif
#if __has_include("Masques.hpp")
#include "Masques.hpp"
#define FICHE_Masques &masques::fiche
#else
#define FICHE_Masques nullptr
#endif
#if __has_include("Mante.hpp")
#include "Mante.hpp"
#define FICHE_Mante &mante::fiche
#else
#define FICHE_Mante nullptr
#endif
#if __has_include("Duel.hpp")
#include "Duel.hpp"
#define FICHE_Duel &duel::fiche
#else
#define FICHE_Duel nullptr
#endif
#if __has_include("Medecin.hpp")
#include "Medecin.hpp"
#define FICHE_Medecin &medecin::fiche
#else
#define FICHE_Medecin nullptr
#endif
#if __has_include("Briques.hpp")
#include "Briques.hpp"
#define FICHE_Briques &briques::fiche
#else
#define FICHE_Briques nullptr
#endif
#if __has_include("Automate.hpp")
#include "Automate.hpp"
#define FICHE_Automate &automate::fiche
#else
#define FICHE_Automate nullptr
#endif
#if __has_include("Barils.hpp")
#include "Barils.hpp"
#define FICHE_Barils &barils::fiche
#else
#define FICHE_Barils nullptr
#endif
#if __has_include("Envahisseurs.hpp")
#include "Envahisseurs.hpp"
#define FICHE_Envahisseurs &envahisseurs::fiche
#else
#define FICHE_Envahisseurs nullptr
#endif
#if __has_include("Labyrinthe.hpp")
#include "Labyrinthe.hpp"
#define FICHE_Labyrinthe &labyrinthe::fiche
#else
#define FICHE_Labyrinthe nullptr
#endif
#if __has_include("Plateformes.hpp")
#include "Plateformes.hpp"
#define FICHE_Plateformes &plateformes::fiche
#else
#define FICHE_Plateformes nullptr
#endif
#if __has_include("Boucles.hpp")
#include "Boucles.hpp"
#define FICHE_Boucles &boucles::fiche
#else
#define FICHE_Boucles nullptr
#endif
#if __has_include("PingPong.hpp")
#include "PingPong.hpp"
#define FICHE_PingPong &pingpong::fiche
#else
#define FICHE_PingPong nullptr
#endif
#if __has_include("Bouc.hpp")
#include "Bouc.hpp"
#define FICHE_Bouc &bouc::fiche
#else
#define FICHE_Bouc nullptr
#endif
#include "Butin.hpp"
namespace rencontre {
inline constexpr int kNombre = 20, kPremiereSalle = 10, kSalles = 8, kButin = 19; // kButin : pas une rencontre, ce qui flotte vers la vitre
inline constexpr int kSalleAutomate = 11, kSallePlateformes = 15;       // celles qui cachent un clin d'œil
inline const char* nomFichier(int q) { // le dessin : rencontres/<nom>.metal
    static const char* n[kNombre] = {
#define X(i, N, e) #N,
        RENCONTRES(X) "Butin"
#undef X
    }; return q >= 0 && q < kNombre ? n[q] : "";
}
inline const Fiche* fiche(int q) {
    static const Fiche* const f[kNombre] = {
#define X(i, N, e) FICHE_##N,
        RENCONTRES(X) &butin::fiche
#undef X
    }; return q >= 0 && q < kNombre ? f[q] : nullptr;
}
}
