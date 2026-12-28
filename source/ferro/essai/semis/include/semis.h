// Règle « Semis » en Rust : les rebonds construisent le couloir.
// Centimètres, x à droite, y vers le bas, z depuis le début de la salle.
#pragma once
#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef struct Semis Semis;

// Plans d'ouverture : triangles Ferro (position, u, normale, v), 0 si invalides.
uint32_t trip_chambre_verifier(const uint8_t* octets, size_t taille);
typedef struct { float projection[16], oeil[4]; } CadreFilm;
typedef struct {
    CadreFilm camera, poses[2];
    float jeu[4], mouvement[4], expression[4];
} PlanFilm;
bool trip_film_cadrer(PlanFilm* film, int32_t scene, bool matin, bool calme,
                      float progression, float temps, float format, float encre);

// Scènes de contrôle (--poses). Même grammaire et mêmes limites sur les deux hôtes.
enum ModePose {
    PoseSobre, PoseAstral, PosePenombre, PoseSortie, PoseMatin, PoseFin,
    PoseNiveau, PoseOnde, PoseArrivee, PoseRate, PoseEnvol, PoseRetour
};
enum OptionPose {
    PoseSimple, PoseRencontre, PoseCharmes, PoseButin, PoseTrouvaille,
    PoseCoeur, PoseSecret, PoseNuit
};
typedef struct {
    int32_t mode, genre, avant, variante, variante_avant, delire, scene, confort, astral, panneau;
    float de, vers, position, temps, horloge, chemin, chose, pulsation, mesure;
    int32_t option, indice, autre;
    float instant;
} ParametresPose;
bool trip_lire_pose(const uint8_t* octets, size_t taille, ParametresPose* sortie);

// Solides visibles dans les deux secteurs. En cm, angles en degrés.
typedef struct {
    float centre_z, taille[3], angles[3];
    uint32_t cloison; // ancrée sur la face avant, les obstacles sont centrés
} ObjetLoge;
typedef struct {
    float avant, arriere, visible, pivot;
    uint32_t actif;
} ResultatLoge;
ResultatLoge trip_loge(const ObjetLoge* objets, size_t compte, float vitre, float envie);

enum SemisPhase { SemisService=0, SemisVol=1, SemisManque=2, SemisEnvol=3, SemisFin=4 };
enum SemisGenre {
    SemisParoi=1, SemisRebond=2, SemisCasse=3, SemisEclat=4, SemisPousse=5, SemisLancer=6,
    SemisRenvoi=7, SemisManquee=8, SemisAvance=9, SemisRecul=10, SemisFente=11, SemisPorte=12,
    SemisNote=13, SemisEntree=14, SemisEchange=15, SemisPerdu=16
};

typedef struct { float x,y; uint8_t avance,lance,echange,libre; } SemisCommandes;

typedef struct {
    int64_t tick; uint64_t score;
    uint32_t salle, serie; int32_t cran;
    uint8_t phase, boule_couleur, file[3], couleurs, vies, presence;
    float distance, porte, section, envol;
    float vitre[3], boule[3], vitesse[3];
    uint32_t renvois, casses, pousses, plus_grosse, reculs, fentes, manques, libre;
} SemisEtat;

typedef struct {
    float min[3], max[3], origine[3];
    float age, eclat, note;
    int16_t cellule[3];
    uint8_t couleur, voisins, axe; int8_t sens; uint8_t libre[2];
} SemisCristal;

typedef struct {
    uint8_t genre, couleur, axe; int8_t sens;
    uint32_t n; float p[3]; int16_t cellule[3], libre;
} SemisEvenement;

typedef struct { float p[3]; uint8_t genre, couleur, libre[2]; uint32_t n; } SemisEtape;

// n = 0 : salles livrées avec le module. Rend NULL si le texte est illisible.
Semis* semis_nouveau(const uint8_t* texte, size_t n, uint64_t graine, uint32_t salle);
void semis_liberer(Semis*);
void semis_pas(Semis*, SemisCommandes);
SemisEtat semis_etat(const Semis*);
size_t semis_evenements(const Semis*, const SemisEvenement**);
size_t semis_cristaux(Semis*, const SemisCristal**);
size_t semis_horizon(Semis*, const SemisCristal**);
size_t semis_prevision(Semis*, uint32_t chocs, float* delai, const SemisEtape**);
uint8_t semis_arrivee(const Semis*, float* delai, float point[3]);
size_t semis_nom(const Semis*, const uint8_t**);
// Une salle à venir ou en cours : longueur avec la liaison, début puis fin de la
// porte. Rend la taille du nom.
size_t semis_salle(const Semis*, uint32_t salle, float mesures[3], const uint8_t** nom);
// Ce que jouerait le robot au prochain pas : captures et contrôles.
SemisCommandes semis_piloter(Semis*, uint64_t graine, float bruit);
uint64_t semis_tailles(void);

#ifdef __cplusplus
}
#endif
