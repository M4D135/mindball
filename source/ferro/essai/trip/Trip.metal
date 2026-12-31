// Trip.metal : partie commune de l'image des trips (essai « Trip »).
// Au chargement, la source du nuanceur du jeu devient :
//     Trip.metal + Satellites.metal + moteur/Jeu.metal + Prisme.metal + Dub.metal + Enfer.metal + Astral.metal + Murs.metal + Voile.metal
// Ce fichier donne à Jeu.metal le niveau du trip en chaque point du couloir et
// la suite des cinq fonctions que chaque trip écrit dans son propre fichier.
// Astral.metal est le niveau 0 : le couloir du jeu, vu hors de son corps.
// Voile.metal passe sur l'image finie : présences en volume, corde, ouverture, fin.
#include <metal_stdlib>
using namespace metal;

// Ce que le jeu envoie à chaque image : trip::Uniformes (Trip.hpp, 160 octets),
// puis ce que l'image ajoute (essai/trip/ImageTrip.hpp).
// Ici tout est dans le repère du couloir : x à droite, y VERS LE BAS, z profondeur, en cm.
struct TripU {
    float genre, phase, base, niveau;      // genre : 1 Prisme, 2 Dub, 3 Enfer. phase : 0 sobre, 1 montée, 2 envol, 3 retour, 4 pénombre, 5 fin
    float envol, retour, penombre, temps;  // progressions 0..1 ; temps : secondes depuis la prise de l'objet
    float battement, confort, voyages, mesure; // battement : 1 sur le temps de basse puis retombe ; mesure : 0..1 d'un temps de basse au suivant
    float4 vers;                           // niveau laissé par chaque front
    float4 fronts[4];                      // xyz : origine du front ; w : rayon (négatif : libre)
    float sortie, fin, effroi, horloge;    // ouverture 0..1 (1 : dans le couloir) ; fin 0..1 ; secondes depuis un raté en Enfer
                                           // (négatif : rien) ; secondes depuis le départ, sans arrêt (figées en Confort)
    float lanterne, chose, noir, chemin;   // Enfer : 0..1, la boule est la seule lumière ; place de la Chose, 0 au fond, 1 contre
                                           // la vitre ; noir du raté 0..1. chemin : cm déjà parcourus, à ajouter à z pour un
                                           // motif continu d'une section à l'autre
    float4 boule;                          // xyz : centre de la boule ; w : rayon (0 : pas de boule)
    float4 vitre;                          // xyz : centre de la vitre ; w : demi-côté
    float4 reglages;                       // x : 1 si le trip ou la pénombre agit sur l'image ; y : taille d'un pixel (tangente de l'angle de vue) ;
                                           // z : 1 hors de son corps (l'essai), 0 le couloir nu du jeu ; w : largeur / hauteur de l'image
    float4 tour;                           // dernier demi-tour de la boule au loin : xyz, w : secondes depuis (négatif : aucun)
    float4 cloison[2];                     // les deux prochaines cloisons : xy centre de la première ouverture, z de la face avant,
                                           // w : forme (0 rectangle, 1 rond, 2 losange, négatif : pas de cloison)
    float4 baie[2];                        // leur ouverture : demi-largeur, demi-hauteur ; z : épaisseur de la cloison ;
                                           // baie[0].w : ce qui reste de la vitre, 0..1 (elle s'efface au sommet)
    float4 feu;                            // x : ce que porte la boule-lanterne, 0..1 (une nouvelle boule s'allume en 0,7 s) ;
                                           // yzw, passe du couloir : le bord de l'ouverture qui arrête le joueur (tripAppel) : lueur chaude, lueur froide,
                                           // passage de la boule, 0..1 chacun (négatif : seconde cloison) ;
                                           // zw, passes plein écran : taille de l'image des présences, en pixels (elle occupe le coin de sa cible)
    float4 rideau;                         // le voile où la boule fait demi-tour (Murs.metal) : x : son plan, z en cm ; y : présence 0..1 ;
                                           // z : secondes depuis son dernier choc (négatif : aucun) ; w : numéro de ce choc
    float4 choc;                           // xy : où la boule l'a touché ; z : allure du joueur, 0 arrêté, 1 il avance ; w : nombre d'obstacles donnés ci-dessous
    float4 solides[12][2];                 // les obstacles proches : centre, demi-taille de leur boîte. En Enfer la chair des murs ne pousse pas dessus
    float4 rencontre;                      // x : nombre de boîtes ci-dessous ; y : 1 quand un gardien est là ; z : part du carnet déjà trouvée, 0..1 (la couleur de ses tatouages)
    float4 objets[16][2];                  // le gardien et ce qui flotte vers la vitre : centre, demi-taille de leur boîte. Les murs d'Enfer ne s'y peignent pas
    float4 loge,oeilChose,axeChose;
};

// Passe des présences (Voile.metal) : ce que ce pipeline sait dessiner. Non données : tout.
constant bool kSansAstral [[function_constant(20)]];
constant bool kSansChair [[function_constant(21)]];
constant bool kSansGouffre [[function_constant(22)]];
// Le lieu pour lequel un programme de surface est préparé (Lieux.hpp). Fixé, le compilateur jette la matière de tous les autres.
constant int kLieuGenre [[function_constant(23)]];      // 0 aucun trip, 1 Prisme, 2 Dub, 3 Enfer
constant int kLieuVariante [[function_constant(24)]];
constant bool kLieuQuitte [[function_constant(25)]];    // ne dessine que le ciel de ce lieu, là où le suivant n'est pas encore posé
constant int kEnferVariante [[function_constant(26)]];  // le bad trip que montrent les deux passes du voile
constant bool lieuFixe=is_function_constant_defined(kLieuGenre)&&is_function_constant_defined(kLieuVariante);
constant bool lieuQuitte=is_function_constant_defined(kLieuQuitte)&&kLieuQuitte;
constant bool enferFixe=is_function_constant_defined(kEnferVariante);
constant bool avecAstral=!(is_function_constant_defined(kSansAstral)&&kSansAstral);
constant bool avecChair=!(is_function_constant_defined(kSansChair)&&kSansChair);       // enferCouloir : murs, arches, Chose, fantômes
constant bool avecGouffre=!(is_function_constant_defined(kSansGouffre)&&kSansGouffre); // enferVol : la gueule avale l'œil, le gouffre, l'aube

// Un point d'une surface du couloir, tel que les fonctions d'un trip le reçoivent.
struct TripPoint {
    float3 repos;     // le point avant toute déformation, cm (x droite, y bas, z profondeur)
    float3 normale;   // normale de la surface, relief compris, unitaire
    float3 regard;    // de l'œil vers le point, unitaire
    float2 demi;      // demi-largeur et demi-hauteur du couloir, cm
    float  distance;  // de l'œil au point, cm
    float  bord;      // abscisse le long du tour du couloir, cm : plafond, mur droit, sol, mur gauche (continue aux angles)
    float  temps;     // secondes depuis la prise de l'objet
    float  battement; // 1 sur le temps de basse, puis retombe vers 0 ; toujours 0 en Confort
    float  mesure;    // 0..1 d'un temps de basse au suivant
    float  niveau;    // niveau du trip en ce point, 0..5, bord de l'onde adouci
    float  crete;     // 0..1 : la crête fine du front passe ici
    float  grain;     // taille d'un pixel sur la surface, en cm : pour adoucir un bord, s'en servir
                      // plutôt que de fwidth (les dérivées d'écran sautent aux arêtes du maillage fin)
    int    sorte;     // 0 mur de côté, 1 plafond, 2 sol, 3 porte, 4 obstacle, 5 rail ou petit décor
    float3 oeil;      // d'où l'on regarde (sous le sol quand on dessine le reflet du sol)
    float3 boule;     // centre de la boule, même repère que repos
    float  rayon;     // rayon de la boule ; 0 : pas de boule à l'image
    float  lanterne;  // Enfer : 0..1, la boule est la seule lumière (en fondu)
    float  feu;       // 0..1 : ce que porte la boule en ce moment (0 sans boule, puis elle s'allume)
    float  chose;     // Enfer : 0 la Chose est au fond, 1 contre la vitre
    float  chemin;    // cm déjà parcourus : repos.z + chemin est continu d'une section à l'autre
    float  horloge;   // secondes depuis le départ, sans arrêt ; figée en Confort
    float  calme;     // 1 en Confort
    float  file;      // 0..1 : le joueur avance et ce point passe tout près de l'œil (tripFile)
};

// Ce que rend la fonction « lieu » d'un trip. Deux couches, dans cet ordre :
// la surface peut changer de nature (couleur, part), puis s'ouvrir sur l'autre
// monde (ciel), vu à travers un verre teinté (verre). L'autre monde n'est
// calculé que là où ciel n'est pas nul.
struct TripLieu {
    float3 couleur; // ce que devient la surface elle-même
    float  part;    // 0 : la surface garde sa matière ; 1 : elle devient « couleur »
    float3 verre;   // teinte du verre devant l'autre monde (1 : verre clair)
    float  ciel;    // 0 : on ne voit pas au travers ; 1 : on voit l'autre monde
};
// Un pixel de l'image finie, tel que les présences et les voiles le reçoivent.
struct TripVue {
    float2 uv;        // 0..1 sur l'image, y vers le bas
    float2 ecran;     // centre à 0, demi-hauteur 1, y vers le bas ; x va de -format à +format
    float  format;    // largeur / hauteur
    float  focale;    // en demi-hauteurs : regard = normalize(float3(ecran/focale,1))
    float3 oeil;      // œil, cm, repère du couloir
    float3 regard;    // unitaire
    float  distance;  // de l'œil à la première chose dessinée sous ce pixel, cm (très grand : le fond)
    float2 demi;      // demi-largeur et demi-hauteur du couloir, cm
    float  pixel;     // taille d'un pixel de cette passe, tangente de l'angle de vue
    float  astral;    // 1 au niveau 0, 0 dans un trip (à l'endroit de la vitre) : poids du voyage astral
};
// Un lieu s'ouvre en venant du fond : au-delà du front, l'autre décor, entier ; en deçà, les murs d'avant. Le front vient
// vers l'œil avec l'élan (k1 va de 0 à 0,45 entre deux ondes), et l'onde ouvre le reste. Un fondu sur toute la paroi
// superposait les deux décors pendant la moitié du palier, et la carte calculait les deux partout.
static float lieuFront(float distance,float k1){
    const float front=1.f/(1.f/8000.f+saturate(k1*1.25f)/385.f);
    return max(smoothstep(front*.80f,front*1.20f,distance)*smoothstep(0.f,.06f,k1),smoothstep(.72f,.95f,k1));
}
static TripLieu tripLieuFerme(){TripLieu l;l.couleur=float3(0.f);l.part=0.f;l.verre=float3(1.f);l.ciel=0.f;return l;}

// --- Les cinq fonctions d'un trip. Mêmes signatures dans Prisme.metal et Dub.metal. ---
// 1. couleur : reçoit la couleur du jeu, éclairée ; rend la couleur du trip (niveau 1).
// 2. matière : reçoit la couleur de 1 ; rend la matière éclairée (niveau 2).
// 3. relief  : reçoit un point au repos de la coque ; rend de combien la paroi recule,
//              en part de la demi-largeur (x) et de la demi-hauteur (y). Jamais négatif :
//              la paroi ne s'approche jamais de la boule (niveau 3).
// 4. lieu    : ce que devient ce point au niveau 4 (voir TripLieu). k va de 0 à 1 du
//              niveau 3 au niveau 4, puis jusqu'à 2 quand l'onde de l'envol arrive.
// 5. envol   : couleur de l'autre monde dans une direction de regard. Seule cette fonction
//              dessine le vol : elle ne dépend que du regard, donc elle est continue d'une
//              surface à l'autre et le couloir disparaît sans couture. pixel : taille d'un
//              pixel en tangente de l'angle de vue (pour adoucir les bords ; pas de fwidth).
#define TRIP_DECLARER(L) float3 L##Couleur(TripPoint p,float3 jeu); float3 L##Matiere(TripPoint p,float3 couleur,texture2d<float> hdr); \
    float2 L##Relief(float3 repos,float2 demi,float temps,float battement); TripLieu L##Lieu(TripPoint p,float k); \
    float3 L##Envol(float3 regard,float envol,float retour,float temps,float battement,float mesure,float pixel);
// Un lieu par produit et par variante (l'ordre de Trip.hpp). Les fichiers sont chargés, et leurs fonctions rebaptisées, par
// NuanceursTrip.hpp ; un lieu dont le fichier manque montre celui d'origine.
TRIP_DECLARER(prisme) TRIP_DECLARER(dub)
#ifdef LIEU_PRISME1
namespace lieu_prisme1 {TRIP_DECLARER(prisme1)}
#define TRIP_P1(F,...) if(varie==1)return lieu_prisme1::prisme1##F(__VA_ARGS__);
#else
#define TRIP_P1(F,...)
#endif
#ifdef LIEU_PRISME2
namespace lieu_prisme2 {TRIP_DECLARER(prisme2)}
#define TRIP_P2(F,...) if(varie==2)return lieu_prisme2::prisme2##F(__VA_ARGS__);
#else
#define TRIP_P2(F,...)
#endif
#ifdef LIEU_PRISME3
namespace lieu_prisme3 {TRIP_DECLARER(prisme3)}
#define TRIP_P3(F,...) if(varie==3)return lieu_prisme3::prisme3##F(__VA_ARGS__);
#else
#define TRIP_P3(F,...)
#endif
#ifdef LIEU_DUB0
namespace lieu_dub0 {TRIP_DECLARER(dub0)}
#define TRIP_D0(F,...) if(varie==0)return lieu_dub0::dub0##F(__VA_ARGS__);
#else
#define TRIP_D0(F,...)
#endif
#ifdef LIEU_DUB1
namespace lieu_dub1 {TRIP_DECLARER(dub1)}
#define TRIP_D1(F,...) if(varie==1)return lieu_dub1::dub1##F(__VA_ARGS__);
#else
#define TRIP_D1(F,...)
#endif
#ifdef LIEU_DUB2
namespace lieu_dub2 {TRIP_DECLARER(dub2)}
#define TRIP_D2(F,...) if(varie==2)return lieu_dub2::dub2##F(__VA_ARGS__);
#else
#define TRIP_D2(F,...)
#endif
#define TRIP_CHOISIR(F,...) \
    if(genre<2){TRIP_P1(F,__VA_ARGS__) TRIP_P2(F,__VA_ARGS__) TRIP_P3(F,__VA_ARGS__) return prisme##F(__VA_ARGS__);} \
    if(genre>2)return enfer##F(__VA_ARGS__); \
    TRIP_D0(F,__VA_ARGS__) TRIP_D1(F,__VA_ARGS__) TRIP_D2(F,__VA_ARGS__) return dub##F(__VA_ARGS__);

// Enfer.metal : les mêmes cinq fonctions, plus la boule-lanterne, ce qui rôde et le noir.
float3 enferCouleur(TripPoint p,float3 jeu);
float3 enferMatiere(TripPoint p,float3 couleur,texture2d<float> hdr);
float2 enferRelief(float3 repos,float2 demi,float temps,float battement);
TripLieu enferLieu(TripPoint p,float k);
float3 enferEnvol(float3 regard,float envol,float retour,float temps,float battement,float mesure,float pixel);
// 6. boule    : reçoit la couleur de la boule de chrome et combien ce point nous fait face (0..1) ;
//               rend la boule-lanterne. Elle doit rester ce qu'il y a de plus lisible, sans halo.
float3 enferBoule(float3 jeu,float3 n,float3 v,constant TripU& t);
// 7. présence : la Chose et les fantômes, en volume. Rend une couleur prémultipliée et son opacité ;
//               prof : distance de l'œil, en cm, où cela se trouve (rien n'est dessiné devant plus près).
float4 enferPresence(TripVue v,constant TripU& t,thread float& prof);
// 8. voile    : dernière main sur l'image pendant Enfer (le noir du raté).
float3 enferVoile(TripVue v,float3 image,texture2d<float> vue,constant TripU& t);

// --- Astral.metal : le niveau 0, hors de son corps. ---
// 1. surface   : reçoit un point et la couleur finie du jeu, brume comprise ; rend celle du couloir astral.
// 2. ciel      : ce qu'on voit au bout du couloir et au-delà des murs, dans une direction.
// 3. lointain  : part (0..1) d'une surface déjà fondue dans ce ciel, selon sa distance.
// 4. pénombre  : le couloir pâlit ; k de 0 à 1.
// 5. présence  : poussières, corps et figures en volume (mêmes règles que enferPresence).
// 6. onde      : déplacement de l'image, en part de l'image (la grande ondulation du retour).
// 7. voile     : dernière main en jeu : corde d'argent, vue qui se resserre.
// 8. ouverture : reçoit l'image du couloir ; rend la sortie du corps (t.sortie de 0 à 1 ; à 1, l'image intacte).
// 9. fin       : reçoit l'image du couloir dont la caméra recule déjà ; rend la fin (t.fin de 0 à 1 ; à 1, noir).
float3 astralSurface(TripPoint p,float3 jeu,constant TripU& t);
float3 astralCiel(float3 regard,constant TripU& t);
float astralLointain(float distance);
float3 astralPenombre(float3 c,float k,constant TripU& t);
float4 astralPresence(TripVue v,constant TripU& t,thread float& prof);
float2 astralOnde(TripVue v,constant TripU& t);
float3 astralVoile(TripVue v,float3 image,texture2d<float> vue,constant TripU& t);
float3 astralOuverture(TripVue v,float3 image,texture2d<float> vue,constant TripU& t);
float3 astralFin(TripVue v,float3 image,texture2d<float> vue,constant TripU& t);

// --- Murs.metal : les obstacles, dans la matière de chaque monde. quoi : forme (scene::Forme), graine 0..1, 1 pour un morceau. ---
float3 tripSolide(float3 monde,float3 normale,float3 oeil,float2 demi,float3 centre,float3 taille,float3 angles,float3 quoi,
                  constant TripU& t,texture2d<float> hdr);

// Au niveau 0 de l'essai, les ondes d'impact du jeu d'origine (la paroi qui recule en trois
// anneaux autour du point touché) restent, adoucies : à pleine force elles creusaient tout le
// couloir de gros anneaux en relief. 1 : comme dans le jeu. À 0,22, les trois anneaux d'un choc près de l'œil, sur une
// paroi claire, faisaient jusqu'à cinq éclairs par seconde (outils/eclairs.sh) ; à 0,10, encore 3,5.
static constant float kTripOndeImpact=.05f;
// La même onde sur la face des cloisons, où elle n'est qu'une lumière. Chaque choc y fait passer trois anneaux en 0,2 s : à pleine
// force, deux chocs dans la même seconde, contre une cloison déjà proche, y allumaient jusqu'à cinq éclairs par seconde.
static constant float kTripOndeFace=.25f;

// Ce qui file sous l'œil. 0 : le joueur est arrêté, ou c'est loin ; 1 : il avance et c'est tout près. Un dessin net qui passe là
// (gravure, arête, pétale) change chaque point de l'image bien plus de trois fois par seconde : il doit fondre dans sa
// teinte moyenne, comme dans un flou de vitesse. À l'arrêt, l'image ne change pas.
static float tripFile(float distance,constant TripU& t){return t.choc.z*(1.f-smoothstep(400.f,1000.f,distance));}

// --- Outils communs, libres d'usage dans les deux fichiers. ---
static float tripLum(float3 c){return dot(c,float3(.2126f,.7152f,.0722f));}
// Le bruit est partagé par les lieux, les reflets et les voiles. Imposer
// le même ordre de sommation avant fract, même si le pilote sait fusionner
// une multiplication et une addition. Les motifs dépendent de ces derniers bits.
static float tripHash(float2 p){
#ifdef __METAL_VERSION__
#pragma clang fp contract(off)
#pragma clang fp reassociate(off)
#define TRIP_CALCUL
#else
#define TRIP_CALCUL precise
#endif
    TRIP_CALCUL float3 v=fract(float3(p.xyx)*.1031f);
    TRIP_CALCUL float3 t=v*(v.yzx+33.33f);
    TRIP_CALCUL float d=(t.x+t.y)+t.z;
    v+=d;
    TRIP_CALCUL float g=(v.x+v.y)*v.z;
#undef TRIP_CALCUL
    return fract(g);
}
// Quand le tirage choisit une facette, une couleur ou une silhouette, le
// moindre écart d'arrondi change tout un motif. Les indices de la grille et
// le mélange restent entiers ; les 24 bits restants tiennent dans un float.
static float tripMotif(int2 cellule,uint graine){
    uint n=uint(cellule.x)*0x9e3779b1u+uint(cellule.y)*0x85ebca77u+graine*0xc2b2ae3du;
    n=(n^(n>>16u))*0x7feb352du;
    n=(n^(n>>15u))*0x846ca68bu;
    return float((n^(n>>16u))>>8u)*(1.f/16777216.f);
}
// Bruit de valeur lissé, 0..1.
static float tripBruit(float2 p){
    const float2 i=floor(p);
    float2 f=fract(p);
    f=f*f*(3.f-2.f*f);
    return mix(mix(tripHash(i),tripHash(i+float2(1,0)),f.x),
               mix(tripHash(i+float2(0,1)),tripHash(i+float2(1,1)),f.x),f.y);
}
static float tripNuage(float2 p){
    return .57f*tripBruit(p)+.29f*tripBruit(p*2.03f+float2(17.f,5.f))+.14f*tripBruit(p*4.01f+float2(3.f,29.f));
}
// Coordonnées à plat d'une surface, en cm : (tour du couloir, profondeur) pour la
// coque ; le plan de la face pour une porte ou un obstacle.
static float2 tripPlan(TripPoint p){
    if(p.sorte<=2)return float2(p.bord,p.repos.z);
    return abs(p.normale.z)>.6f?p.repos.xy:abs(p.normale.x)>.6f?p.repos.zy:p.repos.xz;
}
// Distance de l'œil aux parois nues du couloir dans une direction : plus près que
// cela, le pixel montre une chose posée dedans (boule, vitre, cloison, objet).
static float tripParoi(float3 oeil,float3 regard,float2 demi){
    const float2 r=max(abs(regard.xy),float2(1e-5f));
    const float2 d=(demi-sign(regard.xy)*oeil.xy)/r;
    return min(d.x,d.y);
}
// 0 sur la boule et tout près d'elle à l'écran, 1 ailleurs : à multiplier par ce qui
// flotte dans l'air, pour que rien ne la gêne.
static float tripDegage(float3 oeil,float3 regard,constant TripU& t){
    if(t.boule.w<=0.f)return 1.f;
    const float3 vb=t.boule.xyz-oeil;
    const float le=dot(vb,regard);
    if(le<=0.f)return 1.f;
    return smoothstep(1.3f,4.2f,length(vb-regard*le)/t.boule.w);
}
// Deux directions dans le plan de la surface, pour plier une normale.
static void tripRepere(float3 n,thread float3& t,thread float3& b){
    const float3 a=abs(n.z)>.9f?float3(1,0,0):float3(0,0,1);
    t=normalize(a-n*dot(a,n));
    b=cross(n,t);
}

// --- Le niveau du trip en un point au repos (référence : trip::niveauAu). ---
// x : niveau 0..5 ; y : crête fine du front. Chaque front, du plus ancien au plus
// récent, installe son niveau derrière lui ; le bord est adouci sur « largeur » cm.
static float2 tripNiveau(float3 repos,float oeilZ,constant TripU& t,float largeur){
    if(lieuFixe&&kLieuGenre==0)return float2(0.f);
    // Un front est rangé à 90 m de son origine : au-delà de 86 m de l'œil on lit
    // le niveau à 86 m, pour que le lointain change avec l'onde et non d'un coup.
    repos.z=min(repos.z,oeilZ+8600.f);
    // En Enfer la paroi s'ouvre par grands trous noirs : un front plus large, sinon un pan
    // de mur clair, tout près de la vitre, s'éteint en une à cinq images (18 à 27 % de lumière).
    // Finition : 14 au lieu de 6. À la prise de la capsule noire, la nuit tombait sur les parois
    // proches en huit images, 10 à 14 % de lumière en moins à chacune ; à 14, moins de 8 %.
    if(t.genre>2.5f)largeur*=14.f;
    float n=t.base,crete=0.f;
    for(int i=0;i<4;++i){
        const float4 f=t.fronts[i];
        if(f.w<0.f)break;
        const float d=f.w-distance(repos,f.xyz); // positif : le front est déjà passé
        const float k=smoothstep(0.f,largeur,d);
        const float u=(d-.42f*largeur)/(.085f*largeur);
        crete=max(crete*(1.f-k),exp(-u*u)*step(.01f,abs(t.vers[i]-n)));
        n=mix(n,t.vers[i],k);
    }
    if(t.phase>2.5f&&t.phase<3.5f){
        // Atterrissage : le couloir revient du joueur vers le fond, et le trip se
        // rembobine dans la bande qui avance (5, 4, 3, 2, 1, puis le couloir sobre).
        // En Enfer l'aube grise revient dans le noir : le couloir part plus lentement.
        const float avance=t.genre>2.5f?t.retour*sqrt(t.retour):t.retour;
        const float g=saturate((avance*15500.f-(repos.z-oeilZ))/2900.f);
        n*=1.f-g*g*(3.f-2.f*g);
        crete=0.f;
    }
    return float2(n,crete);
}
// Encodage dans t.voyages : variante + 4 × avant + 16 × varianteAvant (Trip.hpp).
static int tripGenre(constant TripU& t){return lieuFixe?kLieuGenre:int(floor(t.genre+.5f));}
static int tripVariante(constant TripU& t){return lieuFixe?kLieuVariante:int(floor(t.voyages+.5f))&3;}
static int tripAvant(constant TripU& t){return (int(floor(t.voyages+.5f))>>2)&3;}
static int tripVarianteAvant(constant TripU& t){return (int(floor(t.voyages+.5f))>>4)&3;}
// Front de construction du nouveau monde : naît au loin (au-delà du fond à 0,01), puis avance
// vers nous (2330 cm à 0,15 ; 1100 cm à 0,40 ; 520 cm à 0,65 ; 447 cm à 0,70 ; -319 cm à 0,80).
static float tripFrontPose(float oeilZ,constant TripU& t){
    const float r=saturate(t.retour);
    const float d=3650.f*exp(-3.0f*r)-650.f*smoothstep(.70f,.80f,r)+9200.f*(1.f-smoothstep(.015f,.10f,r));
    return oeilZ+d;
}
// Découpe stable (cm, positif vers nous) du bord selon la matière du nouveau trip.
static float tripPoseCoupe(float3 repos,float2 demi,int genre,thread float& pointe){
    float2 u=repos.xy/max(demi,float2(1.f));
    if(dot(u,u)<1e-8f)u=float2(1.f,0.f);
    const float ang=atan2(u.y,u.x);
    const float tour=fract(ang/6.2831853f);
    if(genre<2){
        // Prisme : éclats de cristal taillés en deux rangs de facettes qui s'emboîtent.
        const float s1=tour*16.f,id1=floor(s1),t1=1.f-abs(fract(s1)-.5f)*2.f;
        const float s2=tour*32.f+.5f,id2=floor(s2),t2=1.f-abs(fract(s2)-.5f)*2.f;
        const float h1=tripHash(float2(id1,3.1f)),h2=tripHash(float2(id2,11.7f));
        pointe=saturate(t1*.7f+t2*.3f);
        return clamp(t1*(170.f+210.f*h1)-185.f+t2*(70.f+110.f*h2)-55.f,-280.f,280.f);
    }
    const float2 dir=normalize(u);
    if(genre>2){
        // Enfer : racines et veines noires qui rampent vers nous.
        const float n1=tripBruit(dir*2.6f+float2(2.3f,5.1f));
        const float c1=.5f+.5f*cos(ang*9.f+2.6f*n1),rac=c1*c1*c1;
        const float n2=.5f+.5f*sin(dir.x*6.3f-dir.y*5.1f+n1*4.f);
        const float s2=.5f+.5f*sin(ang*23.f-2.4f*n2),vei=s2*s2*s2*s2;
        pointe=saturate(rac*.85f+vei*.55f);
        return clamp(-240.f+380.f*rac+155.f*vei,-280.f,280.f);
    }
    // Dub : planches décalées et volutes de fumée qui s'étirent.
    const float pId=floor(tour*16.f);
    const float decal=(tripHash(float2(pId,4.3f))-.5f)*260.f;
    const float b1=tripBruit(dir*3.2f+float2(3.7f,1.9f));
    const float b2=.5f+.5f*sin(dir.x*9.7f+dir.y*8.3f+b1*5.f);
    const float vol=(b1-.5f)*280.f+(b2-.5f)*110.f;
    pointe=saturate(.5f+vol/300.f);
    return clamp(.58f*decal+.76f*vol,-280.f,280.f);
}
// Écart en cm au front découpé : < 0 ciel de l'envol quitté, >= 0 matière pleine du nouveau trip.
static float tripEcartPose(float3 repos,float oeilZ,float2 demi,constant TripU& t,thread float& pointe){
    const float dz=repos.z-tripFrontPose(oeilZ,t);
    if(dz>290.f||dz<-290.f){pointe=0.f;return dz;}
    return dz+tripPoseCoupe(repos,demi,int(floor(t.genre+.5f)),pointe);
}
// 1 plus près que le front (ciel de l'envol quitté), 0 plus loin (nouveau monde plein), sans fondu laiteux.
static float tripQuitte(float3 repos,float oeilZ,constant TripU& t){
    if(tripAvant(t)==0)return 0.f;
    float pointe=0.f;
    return 1.f-smoothstep(-10.f,10.f,tripEcartPose(repos,oeilZ,float2(462.f,260.f),t,pointe));
}
// Arête vive du nouveau monde sur son front d'avancée (rien dans le ciel quitté).
static float3 tripBordPose(float3 c,float ecart,float pointe,float3 repos,float2 demi,constant TripU& t){
    if(ecart<-10.f||ecart>240.f)return c;
    const float e=max(ecart,0.f);
    const int g=int(floor(t.genre+.5f));
    float2 u=repos.xy/max(demi,float2(1.f));
    if(dot(u,u)<1e-8f)u=float2(1.f,0.f);
    if(g<2){
        // Prisme : arête de cristal irisée et facettes qui s'emboîtent.
        const float id=floor(fract(atan2(u.y,u.x)/6.2831853f)*16.f);
        const float arete=exp(-e/10.f),halo=exp(-e/48.f);
        const float facette=smoothstep(.42f,.5f,abs(fract(e/92.f+.18f*pointe)-.5f))*exp(-e/190.f);
        const float3 iris=.5f+.5f*cos(6.2831853f*(id*.13f+e*.004f+float3(0.f,.67f,.33f)));
        const float3 teinte=mix(float3(.58f,.84f,1.f),iris,.55f);
        return c+teinte*(arete*.62f+halo*.22f+facette*.18f);
    }
    if(g>2){
        // Enfer : racines noires au bord, braises contenues à leur pointe.
        const float noir=smoothstep(4.f,110.f,e);
        const float braise=exp(-e/10.f)*smoothstep(.36f,.86f,pointe);
        const float sillon=exp(-e/48.f)*smoothstep(.58f,.95f,pointe);
        return mix(float3(.003f,.002f,.002f),c,noir)+float3(.82f,.22f,.05f)*(braise*.48f)+float3(.32f,.08f,.025f)*(sillon*.16f);
    }
    // Dub : volutes de fumée dorée et chant chaud des planches.
    const float fumee=tripBruit(normalize(u)*4.2f+float2(e*.006f,1.7f));
    return c+float3(1.f,.68f,.28f)*(exp(-e/16.f)*.46f+exp(-e/78.f)*(.45f+.85f*fumee)*.22f);
}
static bool tripPrisme(constant TripU& t){return tripGenre(t)<2;}
// Part du relief (niveau 2 à 3). Bord large : les sommets sont espacés de 20 à 90 cm.
static float tripForme(float3 repos,float oeilZ,constant TripU& t){
    return smoothstep(0.f,1.f,saturate(tripNiveau(repos,oeilZ,t,460.f).x-2.f));
}
static bool tripEnfer(constant TripU& t){return tripGenre(t)>2;}
static bool tripAstral(constant TripU& t){return t.reglages.z>.5f;}
static float3 lieuCouleur(int genre,int varie,TripPoint p,float3 jeu){TRIP_CHOISIR(Couleur,p,jeu)}
static float3 lieuMatiere(int genre,int varie,TripPoint p,float3 couleur,texture2d<float> hdr){TRIP_CHOISIR(Matiere,p,couleur,hdr)}
static float2 lieuRelief(int genre,int varie,float3 repos,float2 demi,float temps,float bat){TRIP_CHOISIR(Relief,repos,demi,temps,bat)}
static TripLieu lieuLieu(int genre,int varie,TripPoint p,float k){TRIP_CHOISIR(Lieu,p,k)}
static float3 lieuEnvol(int genre,int varie,float3 regard,float envol,float retour,float temps,float bat,float mes,float pixel){
    TRIP_CHOISIR(Envol,regard,envol,retour,temps,bat,mes,pixel)
}
// En Confort les lieux sont les mêmes, mais rien n'y bouge : l'instant de leurs matières est toujours celui-ci.
static float tripTemps(constant TripU& t){return t.confort>.5f?20.f:t.temps;}
static float2 tripRelief(float3 repos,float2 demi,constant TripU& t){
    return max(lieuRelief(tripGenre(t),tripVariante(t),repos,demi,tripTemps(t),t.battement),float2(0.f));
}
static float3 tripAilleurs(float3 regard,constant TripU& t){
    const int genre=tripGenre(t),varie=tripVariante(t);
    if(t.confort<.5f)return lieuEnvol(genre,varie,regard,t.envol,t.retour,t.temps,t.battement,t.mesure,t.reglages.y);
    // En Confort l'autre monde ne bouge pas : par les ouvertures du lieu, son paysage ; puis, une fois en vol, une seule
    // image, celle du milieu, où l'on passe en deux secondes de fondu. À l'atterrissage, le ciel quitté la garde.
    const float vol=t.phase>1.5f||tripAvant(t)>0?smoothstep(.02f,.16f,t.envol):0.f;
    float3 c=float3(0.f);
    if(vol<1.f)c=lieuEnvol(genre,varie,regard,0.f,0.f,0.f,0.f,0.f,t.reglages.y);
    if(vol>0.f)c=mix(c,lieuEnvol(genre,varie,regard,.5f,0.f,0.f,0.f,0.f,t.reglages.y),vol);
    return c;
}
// La pénombre : le décor se retire, froid et bas, jamais noir.
// Le plancher bleu nuit a été relevé à l'assemblage : dans le vrai couloir de
// l'essai, dont les parois sont déjà sombres, un tiers de l'image tombait au noir.
static float3 tripPenombre(float3 c,float k,constant TripU& t){
    if(k<=.0005f)return c;
    if(tripAstral(t))return astralPenombre(c,k,t);
    const float l=tripLum(c);
    return mix(c,mix(float3(l),c,.35f)*float3(.25f,.29f,.36f)+float3(.010f,.015f,.030f),k);
}
// Le décor s'assombrit derrière la boule : large et doux, sans anneau ni lueur.
static float tripOmbreBoule(float3 regard,float distance,float3 oeil,constant TripU& t,float niveau){
    if(t.boule.w<=0.f)return 1.f;
    const float3 vb=t.boule.xyz-oeil;
    const float le=dot(vb,regard);
    if(le<=0.f||distance<le)return 1.f;
    const float r=length(vb-regard*le)/t.boule.w;
    // Renforcé à la finition (.10 devenu .16 par niveau, tache un peu plus large) : dans les
    // cristaux du Prisme aux niveaux 3 et 4, très chargés, la boule doit rester ce qu'on voit d'abord.
    const float force=(.26f*saturate(niveau)+.16f*clamp(niveau-1.f,0.f,3.f))*smoothstep(0.f,2.f*t.boule.w,distance-le);
    return 1.f-force*exp(-r*r/12.f);
}
// Le bout du couloir au niveau n : le ciel astral, puis l'autre monde du trip à partir
// du niveau 3. En Enfer, la nuit avale le ciel dès le niveau 1.
static float3 tripBoutAvec(float3 regard,float n,float3 a,constant TripU& t){
    const float3 nuit=float3(.0015f,.0022f,.006f);
    float3 c=nuit;
    if(tripAstral(t)&&n<3.995f){
        c=astralCiel(regard,t);
        if(n>.0005f)c=mix(c,tripEnfer(t)?float3(.0035f,.0016f,.0014f):c*.55f,saturate(n));
    }
    if(n>3.f){
        const float exces=max(0.f,a.r-.55f*(a.r+a.g+a.b));
        a.gb+=exces*1.1f+.004f*step(.0001f,exces);
        if(t.confort>.5f)a=mix(nuit,a,.35f);
        c=mix(c,a,saturate(n-3.f));
    }
    return c;
}
static float3 tripBout(float3 regard,float n,constant TripU& t){
    return tripBoutAvec(regard,n,n>3.f?tripAilleurs(regard,t):float3(0.f),t);
}
// Fond lointain : ferme l'image derrière la dernière section.
// Retour d'Enfer : l'aube grise se dissout dans le couloir astral. On ne repasse pas par les
// niveaux 4 à 1, qui sont la nuit : ils faisaient une bande noire devant le joueur, et la
// lumière plongeait puis remontait en six images (10 à 14 % par image). 0 : pas ce cas.
static float tripAube(float n,constant TripU& t){
    if(t.genre<2.5f||t.phase<2.5f||t.phase>3.5f||t.reglages.z<.5f||t.confort>.5f)return 0.f;
    const float k=saturate(n/5.f);
    return max(k*k*(3.f-2.f*k),1e-4f);
}
// Vrai là où tripSurface ne lit pas la couleur du jeu : l'envol installé, et la nuit d'Enfer, dont les
// parois ne rendent que du noir (la lanterne les éclaire ensuite, dans enferPresence). Jeu.metal y
// saute alors tout le calcul de la matière. La crête d'une onde lit la normale : là, on calcule tout.
static bool tripCouvre(float3 repos,float oeilZ,constant TripU& t){
    if(t.confort>.5f||t.genre<.5f)return false;
    if(tripAvant(t)>0)return tripQuitte(repos,oeilZ,t)>.9995f;
    const float2 e=tripNiveau(repos,oeilZ,t,150.f);
    if(e.x>4.995f)return true;
    return tripEnfer(t)&&t.phase<2.5f&&e.x>.9996f&&e.y<=.0005f&&(1.f-t.lanterne)*(1.f-smoothstep(3.f,4.f,e.x))<.0005f;
}
static float3 tripGarderRouge(float3 c){
    const float exces=max(0.f,c.r-.55f*(c.r+c.g+c.b));
    c.gb+=exces*1.1f+.004f*step(.0001f,exces);
    return c;
}
// Là où le monde suivant n'est pas encore posé : rien. Le ciel du vol quitté y est dessiné ensuite, par-dessus, par le
// programme de son propre lieu (tripQuitteCiel) ; en quittant un bad trip, c'est le noir.
static bool tripPasPose(float3 repos,float oeilZ,float2 demi,constant TripU& t,thread float3& rien){
    if(tripAvant(t)==0)return false;
    float pointe=0.f;
    if(tripEcartPose(repos,oeilZ,demi,t,pointe)>-10.f)return false;
    rien=tripAvant(t)==3&&t.confort<.5f?float3(.0010f,.0011f,.0013f):float3(0.f);
    return true;
}
// Le ciel du vol quitté : couleur, et part de l'image qu'il garde.
static float4 tripQuitteCiel(float3 regard,float dist,float3 repos,float3 oeil,float2 demi,bool fond,bool solide,constant TripU& t){
    float pointe=0.f;
    const float q=1.f-smoothstep(-10.f,10.f,tripEcartPose(repos,oeil.z,demi,t,pointe));
    if(q<=.001f)return float4(0.f);
    float3 c=tripAilleurs(regard,t);
    if(t.confort>.5f)c=mix(float3(.0015f,.0022f,.006f),c,.35f);
    else if(!fond)c*=tripOmbreBoule(regard,dist,oeil,t,5.f);
    return float4(tripPenombre(tripGarderRouge(c),t.penombre*(solide?.72f:1.f),t),q);
}
static float3 tripFond(float3 regard,float3 repos,float3 oeil,constant TripU& t){
    const float2 demi=float2(462.f,260.f);
    float3 rien;
    if(tripPasPose(repos,oeil.z,demi,t,rien))return rien;
    const float n=tripNiveau(repos,oeil.z,t,150.f).x;
    const bool pose=tripAvant(t)>0;
    const float aube=pose?0.f:tripAube(n,t);
    float3 ailleurs=float3(0.f);
    if(aube>0.f||n>3.f)ailleurs=tripAilleurs(regard,t);
    if(pose){
        float pointe=0.f;
        const float ecart=tripEcartPose(repos,oeil.z,demi,t,pointe);
        return tripPenombre(tripGarderRouge(tripBordPose(tripBoutAvec(regard,n,ailleurs,t),ecart,pointe,repos,demi,t)),t.penombre,t);
    }
    if(aube>0.f)return tripPenombre(mix(tripBoutAvec(regard,0.f,float3(0.f),t),ailleurs,aube),t.penombre,t);
    return tripPenombre(tripBoutAvec(regard,n,ailleurs,t),t.penombre,t);
}
// --- La lisière du voile : là où il est tendu, il éclaire les quatre parois. On sait où la boule va faire demi-tour. ---
// k : 0 dans le couloir astral, 1 dans le trip.
static float3 tripLisiereTeinte(float k,constant TripU& t){
    const float3 trip=tripPrisme(t)?float3(.62f,.82f,1.f):tripEnfer(t)?float3(.30f,.24f,.235f):float3(1.f,.70f,.36f);
    return mix(float3(.70f,.84f,1.f),trip,k);
}
static float3 tripLisiere(float3 c,float3 repos,float niveau,constant TripU& t){
    const float force=t.rideau.y;
    const float e=abs(repos.z-t.rideau.x);
    if(force<=.002f||e>260.f)return c;
    const float l=(.34f*exp(-e*e/110.f)+.20f*exp(-e/38.f))*force*force*(3.f-2.f*force)*(1.f-.45f*t.penombre)*(1.f-smoothstep(4.4f,5.f,niveau));
    return c+tripLisiereTeinte(saturate(niveau),t)*(l*(1.f-.5f*saturate(tripLum(c))));
}
// --- La face d'un mur percé, tant que le trip n'en a pas encore changé la matière (niveaux 0 à 2) : elle était unie et
// presque noire, on la prenait pour du vide. De la pierre qui prend la lumière, appareillée en grandes dalles gravées.
// Dans le Prisme, elles restent à tous les niveaux, en cristal bleu : ses cristaux noirs en rosace passaient pour un tunnel. ---
static float3 tripFace(float3 c,float3 repos,float3 monde,float3 normale,float dist,float2 demi,float niveau,constant TripU& t){
    const float mue=smoothstep(1.2f,2.4f,niveau),force=(tripPrisme(t)?1.f:1.f-mue)*exp(-dist/6500.f);
    if(abs(normale.z)<.6f||force<=.004f)return c;
    const float grain=t.reglages.y*dist;
    const float2 dalle=float2(demi.x*.5f,demi.y*(2.f/3.f)),u=(repos.xy+demi)/dalle,k=floor(u),q=(fract(u)-.5f)*dalle;
    const float2 b=.5f*dalle-abs(q);
    const float net=1.f-.8f*tripFile(dist,t);
    const float joint=min(b.x,b.y),creux=net*exp(-joint/max(3.f,grain)),chanfrein=net*exp(-pow((joint-7.f)/max(3.f,grain),2.f));
    // Sur chaque dalle, une rosace de cercles gravée.
    const float r=length(q),R=.36f*min(dalle.x,dalle.y);
    float d=abs(r-R);
    for(int i=0;i<6;++i){const float a=1.0472f*float(i);d=min(d,max(abs(length(q-R*.5f*float2(cos(a),sin(a)))-R*.5f),0.f));}
    const float trait=net*exp(-pow(d/max(1.5f,.8f*grain),2.f))*min(1.f,1.8f/max(grain,.5f));
    const float haut=saturate(.60f-.40f*repos.y/demi.y),nuance=.80f+.40f*tripHash(k+3.f),pierre=.82f+.36f*tripNuage(repos.xy*.021f);
    const float3 teinte=mix(mix(float3(.30f,.36f,.56f),tripLisiereTeinte(1.f,t)*.52f,saturate(niveau)),float3(.22f,.46f,.72f),tripPrisme(t)?mue:0.f);
    const float clair=tripEnfer(t)?1.f-saturate(niveau):1.f;
    const float3 face=teinte*(.33f*haut*nuance*pierre)*(1.f-.72f*creux)+teinte*(.26f*chanfrein*step(q.y,0.f)+.13f*trait);
    return c+face*(force*clair*(1.f-.45f*t.penombre));
}
// --- Arrêté à six mètres d'une cloison : le bord de son ouverture dit pourquoi, sans un mot. ---
// 1. La vitre n'est pas en face : il luit doucement, chaud, comme une lampe derrière un chambranle. Un trait
//    clair sur l'arête, un halo court sur la face, la même couleur dans les trois trips ; il respire à peine.
// 2. La vitre est en face, la boule doit passer d'abord : la lumière chaude s'en va, il reste un fil froid, de la
//    lumière de la boule, sans halo et sans respiration, plus clair du côté où elle est : il se tourne vers elle.
// 3. Elle passe : le fil s'éclaire une fois, tout autour, et s'éteint. La voie est libre.
// En Confort, rien ne bouge : le fil est égal partout, et il s'éteint sans s'éclairer.
static bool tripRepereAllume(constant TripU& t){return max3(abs(t.feu.y),abs(t.feu.z),abs(t.feu.w))>.002f;}
static float4 tripCloisonRepere(constant TripU& t){return t.cloison[min3(t.feu.y,t.feu.z,t.feu.w)<0.f?1:0];}
// bord : distance au bord de l'ouverture en cm (Jeu.metal, bordAppel) ; très grand partout ailleurs.
static float3 tripAppel(float3 c,float bord,float3 monde,constant TripU& t){
    if(bord>160.f)return c;
    const float d=max(bord,0.f),souffle=t.confort>.5f?1.f:.92f+.08f*sin(t.horloge*1.9f);
    const float lueur=(.54f*exp(-d*d/60.f)+.30f*exp(-d/26.f))*souffle*abs(t.feu.y);
    // Sur une face déjà claire (le couloir astral), une lumière de plus ne se verrait pas : c'est sa couleur qui chauffe.
    const float clarte=smoothstep(.03f,.18f,tripLum(c)),chaud=exp(-d/42.f)*souffle*abs(t.feu.y);
    c*=mix(float3(1.f),float3(1.04f,.66f,.30f),.85f*clarte*chaud);
    c+=float3(1.f,.84f,.60f)*lueur*(1.f-.55f*saturate(tripLum(c)));
    const float froid=abs(t.feu.z),passe=abs(t.feu.w);
    if(max(froid,passe)<=.002f)return c;
    float cote=1.f;
    if(t.confort<.5f&&t.boule.w>0.f){
        // Boule au milieu de l'ouverture : le fil est égal ; de côté : il pâlit à l'opposé d'elle.
        const float2 centre=tripCloisonRepere(t).xy,vb=t.boule.xy-centre,vp=monde.xy-centre;
        const float loin=length(vb);
        cote=mix(1.f,.42f+1.33f*smoothstep(-.55f,1.f,dot(vb,vp)/max(loin*length(vp),1.f)),smoothstep(15.f,130.f,loin));
    }
    // Un sillon sombre de chaque côté du fil : il se lit aussi bien sur la pierre claire que dans les cristaux.
    const float sillon=exp(-d*d/900.f)*max(.88f*froid*saturate(1.3f*cote),.60f*passe);
    const float fil=.85f*exp(-d*d/52.f)+.11f*exp(-d/20.f);
    return c*(1.f-sillon)+float3(.44f,.74f,1.f)*(froid*cote*fil*(1.f-passe))+
           float3(.18f,1.f,.68f)*(passe*(1.55f*exp(-d*d/68.f)+.45f*exp(-d/40.f)));
}
// Toute surface du couloir passe ici. teinte : la couleur du jeu, éclairée, avant sa
// brume (air, brume). Au niveau 0 et sans pénombre, rend exactement l'image du jeu.
static float3 tripSurface(float3 teinte,float3 air,float brume,float3 repos,float3 monde,float3 normale,
                          float3 oeil,float2 demi,int sorte,float rasant,
                          constant TripU& t,texture2d<float> hdr){
    const float2 etat=tripNiveau(repos,oeil.z,t,150.f);
    const float n=etat.x;
    float3 c=mix(air,teinte,brume);
    const bool astral=tripAstral(t);
    if(n<=.0005f&&etat.y<=.0005f&&t.penombre<=.0005f&&!astral)return c;
    const float3 versPoint=monde-oeil;
    const float dist=max(length(versPoint),1.f);
    const float3 regard=versPoint/dist;
    const bool calme=t.confort>.5f;
    float3 rien;
    if(tripPasPose(repos,oeil.z,demi,t,rien))return rien;
    const bool enVol=n>4.995f&&!calme;
    const bool corps=!enVol&&(n>.0005f||etat.y>.0005f||astral);
    const int genre=tripGenre(t),varie=tripVariante(t);
    const bool prisme=genre<2,enfer=genre>2;
    TripPoint p;
    TripLieu l=tripLieuFerme();
    const float aube=corps?tripAube(n,t):0.f;
    float loin=0.f,envolCiel=0.f,ciel=0.f;
    float3 bas=float3(0.f);
    if(corps){
        p.repos=repos;p.normale=normale;p.regard=regard;p.demi=demi;p.distance=dist;
        const float w=demi.x,h=demi.y;
        p.bord=sorte==1?repos.x+w:sorte==2?4.f*w+2.f*h-(repos.x+w):
               sorte==0?(repos.x>0.f?2.f*w+repos.y+h:4.f*w+4.f*h-(repos.y+h)):repos.x;
        p.temps=tripTemps(t);p.battement=calme?0.f:t.battement;p.mesure=calme?0.f:t.mesure;
        p.niveau=n;p.crete=etat.y;p.sorte=sorte;
        p.grain=t.reglages.y*dist/max(abs(dot(regard,normale)),.12f);
        p.oeil=oeil;p.boule=t.boule.xyz;p.rayon=t.boule.w;p.lanterne=t.lanterne;p.feu=t.feu.x;p.chose=t.chose;
        p.chemin=t.chemin;p.horloge=t.horloge;p.calme=t.confort;p.file=tripFile(dist,t);
        if(aube>0.f){
            // Retour d'Enfer (voir tripAube) : le couloir astral sort de l'aube grise.
            bas=astralSurface(p,c,t);
            loin=astralLointain(dist);
            if(loin>.001f)bas=mix(bas,tripBoutAvec(regard,0.f,float3(0.f),t),loin);
        }else{
            // Le lieu d'abord : là où la surface est entièrement remplacée ou ouverte,
            // inutile de calculer sa couleur et sa matière.
            // Confort : le lieu reste ouvert comme au sommet pendant tout l'envol, il ne se défait pas.
            if(n>3.0005f&&sorte<=4)l=lieuLieu(genre,varie,p,min(n-3.f,calme?1.f:2.f));
            if(n>3.0005f){
                envolCiel=calme?0.f:smoothstep(4.55f,5.f,n);
                ciel=max(saturate(l.ciel),envolCiel);
            }
            if(astral&&n<4.9f)loin=astralLointain(dist);
        }
    }
    float3 ailleurs=float3(0.f);
    if(enVol||aube>0.f||(corps&&n>3.0005f&&((calme&&n>4.f)||ciel>.002f||loin>.001f)))ailleurs=tripAilleurs(regard,t);
    if(enVol){
        // Envol installé : il ne reste que l'autre monde.
        c=ailleurs*tripOmbreBoule(regard,dist,oeil,t,n);
    }else if(corps){
        if(aube>0.f)return tripPenombre(mix(bas,ailleurs,aube),t.penombre*(sorte==5?.72f:1.f),t);
        // Niveau 0 : le couloir du jeu tel quel, ou le couloir astral dans l'essai.
        bas=!astral?c:n<.9995f?astralSurface(p,c,t):float3(0.f);
        if(n<=.0005f)c=bas;
        if(n>.0005f&&l.part<.995f&&l.ciel<.995f){
            float3 m=lieuCouleur(genre,varie,p,teinte);
            if(!astral)m=mix(teinte,m,saturate(n));
            if(n>1.0005f&&sorte<=4){
                m=mix(m,lieuMatiere(genre,varie,p,m,hdr),saturate(n-1.f));
                m*=1.f+rasant*saturate(n-2.f);
            }
            // En Enfer l'air du couloir ne porte aucune lumière : il s'éteint avec elle.
            const float3 souffle=enfer?air*.06f:air;
            c=mix(souffle,max(m,0.f),brume);
            if(astral)c=mix(bas,c,saturate(n));
        }
        if(n>3.0005f){
            c=mix(c,l.couleur,saturate(l.part));
            if(ciel>.002f)c=mix(c,ailleurs*mix(l.verre,float3(1.f),envolCiel),ciel);
            // Confort, pendant l'envol : la couleur de l'autre monde en lavis, le couloir reste.
            if(calme&&n>4.f)c=mix(c,ailleurs*(.35f+tripLum(c)),.30f*saturate(n-4.f));
        }
        // Sur une face qui regarde l'onde (porte, obstacle), le front arrive à plat
        // et couvrirait toute la face d'un coup : la crête y est retenue.
        if(etat.y>.0005f&&!calme){
            const float3 fil=prisme?float3(.78f,.88f,1.f):enfer?float3(.62f,.40f,.34f):float3(1.f,.82f,.46f);
            // Pareil là où le front touche une paroi presque à plat, près de la vitre :
            // il y allumait d'un coup un grand disque (en jeu : 13 à 16 % de lumière en
            // plus en une image). La crête est retenue selon l'angle entre la paroi et
            // la direction de l'onde, qui part de la vitre.
            const float3 versOnde=repos-t.vitre.xyz;
            const float aplat=dot(versOnde,normale)/max(length(versOnde),1.f);
            const float k=etat.y*(1.f-.80f*normale.z*normale.z)*(1.f-.92f*saturate(aplat*aplat*1.6f));
            c=c*(1.f+.45f*k)+fil*(.26f*k*brume);
        }
        // Le lointain se fond dans le bout du couloir : plus de rectangle noir au fond.
        if(loin>.001f)c=mix(c,tripBoutAvec(regard,n,ailleurs,t),loin);
        // En Enfer c'est la boule qui éclaire : pas d'ombre derrière elle.
        if(n>.0005f&&!enfer)c*=(sorte==3&&!prisme)?mix(1.f,tripOmbreBoule(regard,dist,oeil,t,n),.35f):tripOmbreBoule(regard,dist,oeil,t,n);   // Dub : sur le bois sombre, l'ombre entière faisait un trou noir au choc
    }
    if(sorte<=2)c=tripLisiere(c,repos,n,t);
    else if(sorte==3&&(n<2.6f||tripPrisme(t))&&t.reglages.z>.5f)c=tripFace(c,repos,monde,normale,dist,demi,n,t);
    // Front de pose net : le bord brille côté nouveau monde ; aucun fondu laiteux.
    if(tripAvant(t)>0){
        float pointe=0.f;
        const float ecart=tripEcartPose(repos,oeil.z,demi,t,pointe);
        c=tripBordPose(c,ecart,pointe,repos,demi,t);
    }
    // Garder le contraste des objets en comprimant seulement les éclats du décor.
    if(sorte<=2&&!enfer&&!calme&&n>2.f&&n<5.f){
        const float k=smoothstep(2.f,3.f,n)*(1.f-smoothstep(4.3f,5.f,n));
        c*=1.f-.22f*k*smoothstep(.55f,1.3f,tripLum(c));
    }
    // Garde-fou commun : pas de rouge saturé en grande surface. L'étalonnage du
    // jeu resserre encore les couleurs après nous, d'où la marge (0,55 ici pour
    // rester sous 0,75 à l'écran). Les verts et les bleus n'ont pas de limite.
    if(n>.0005f){
        const float exces=max(0.f,c.r-.55f*(c.r+c.g+c.b));
        c.gb+=exces*1.1f+.004f*step(.0001f,exces);
    }
    return tripPenombre(c,t.penombre*(sorte==5?.72f:1.f),t);
}
