# Filtre de prise opaque : périmètre et preuves Mac pilote 30

Le filtre s'applique aux étapes normales, à Prisme, à Infini et à Démo par
la même entrée Partie::pas, sans ajouter de pilotage au jeu. Avant de
publier le catch ou ses points, il vérifie le centre et la ligne de la
bille face à l'ouverture qui existe réellement. Il ne change ni formule
du renvoi admis, ni dimensions, ni durée/taille de bonus, ni sauvegardes.
Une pose de composition QA forcée ne change pas le parcours normal.

## Preuves et limites

- La recette contrôlée du sas gauche/droite bloque le vrai faux renvoi
  du tick 131 avant tout PaddleCatch, conserve les deux prises légales
  devant la dalle et les quatre vrais GateHit.
- Test géométrique ciblé pilote 30, aux deux formats : bord intérieur,
  bord dans la matière, coin arrondi, face avant/arrière, vraie fermeture
  d'une porte qui coulisse et caisse fixe. Une balle collée ne relance
  pas dans la matière, ni pendant le passage latéral depuis la matière ;
  elle peut relancer dès que sa position et sa trajectoire sont dans le
  trou réel. L'avance reste bloquée pendant le service, comme avant.
- Inventaire de l'intégralité du Voyage et de 7 200 secteurs Infini
  (200 graines × 36 secteurs) :

| Partie | Portes | Portes cassables exclues | Portes mobiles / multi | Obstacles | Inclinés X/Y exclus | Mobiles |
|---|---:|---:|---:|---:|---:|---:|
| Voyage | 1 204 | 206 | 715 / 22 | 1 110 | 160 | 646 |
| Infini (échantillon) | 20 578 | 0 | 11 270 / 0 | 62 452 | 0 | 41 820 |

Les exclusions Voyage (17,1 % des portes, 14,4 % des obstacles) sont
significatives. Les segments de portes et d'obstacles mobiles sont
échantillonnés : pas de preuve du cas arbitraire très rapide, superposé,
cassable ou incliné. La profondeur d'obstacle lue est celle dessinée ;
le moteur historique de balle limite ses tests à 10…700 cm. Dans
cet inventaire, aucun des 63 562 obstacles ne diverge de cette limite.
On ne déclare pas les collisions universellement corrigées.

## Raccords, commandes et compatibilité

L'assertion de l'ancien pilote supposait une égalité stricte des vies au
raccord. Au tick 27 915 du vieux portrait, section 12→13, le moteur a
**rendu** une vie (1→2), sans PaddleMiss et avec la bille sortante à
+1595,8 cm/s. Reprendre le même état avant le tick et la même commande,
mais avec un plafond juste avant la fin (9819,763648 cm), laisse les vies
à 1 et n'émet aucun PaddleMiss : c'est bien la récupération historique.
La recette vérifie exactement le nombre de vies attendu (récupération
incluse), préserve le tick et l'ordre des secteurs, et n'accepte pas une
perte silencieuse. Les pertes des deux traces réussies sont toutes des
PaddleMiss ou expirations **en dehors** d’un raccord.

| Traces réellement relues sans planification | Temps simulé | Boss | Vies | Pertes | Portes | Renvois / trajets classés opaques |
|---|---:|---:|---:|---:|---:|---:|
| 1100×690 | 3 694,88 s | 3 | 9 | 3 | 1 084 | 0 / 0 |
| 440×680 | 3 840,77 s | 3 | 8 | 5 | 1 099 | 0 / 0 |

Les suites de test de Voyage incluent un pilote **uniquement dans les
tests** : il essaie une commande et la rejoue si elle dégage le sas
sans perte. Le jeu ne choisit pas les commandes du joueur. Les traces
de « test-PlaytestVoyage -15 paysage /tmp/paysage.trace » (ou compact)
peuvent être relues sans planification en ajoutant « rejouer ». Les
colonnes sont cible X, Y, avance, relance et boost. Pas de preuve
d'équilibrage humain complet, ni de test natif en mouvement du build
candidat. Le build Mac QA a été compilé hors installation ; le code
du menu, de Config et des masques est inchangé.

## Couverture élargie, branche d'essai non installable

Les 206 portes marquées « cassable » dans le Voyage ont **toutes** une
ouverture réelle, un couvre-joint « plein » et sont opaques. Dans le
code historique, le drapeau ne décide du passage de la bille que lorsque
le tableau des ouvertures est vide ; le rendu n'en tient pas compte et
dessine le même maillage. Il n'y a pas de porte cassable sans ouverture
dans ce Voyage. Le candidat élargi couvre donc la matière autour des
206 vrais trous, sans les transformer en murs pleins. Un éventuel ancien
niveau externe marqué cassable sans trou est toujours hors qualification :
la scène le dessinerait plein, tandis que le moteur autorise son passage,
et il n'existe pas ici de preuve de disparition géométrique ou de casse.

L'audit des deux **anciennes traces** confirme un contenu réel : 158
renvois à centre opaque dans ces portes en paysage (143 conservés) et
328 en portrait (309 conservés). Par exemple l35_g04 au tick 90 232, et
l27_g04 au tick 68 684. Les traces anciennes divergent dès que ces
renvois sont refusés ; recalculées avec le même pilote QA, elles
s'arrêtent aux secteurs 96 (paysage, 638 portes et un boss) et 37
(portrait, 192 portes et aucun boss). Il ne s'agit pas d'une preuve
d'impossibilité du Voyage, mais d'une invalidation de cette recette
pour favoriser une sortie. Le témoin dynamique et les deux bords du
trou marqué cassable (autorisé voisin, matière refusée) restent distincts.

### Obstacles inclinés

Le nouveau sous-lot ne remplace pas toutes les silhouettes par une boîte.
Il utilise l'inverse X/Y/Z de la scène, déjà utilisé pour la navigation :
la boîte est une borne d'approche ; les plans exacts des cônes, cylindres
et pyramides GLB conservent leurs coins vides. Les sommets de ces trois
volumes sont vérifiés par le même export des GLB que Metal. La coupe
est analytique pour les formes fixes et ponctuellement échantillonnée
pour les mobiles. La réponse de la bille sur ces volumes n'a pas été
réécrite : seul le test d'occlusion d'un renvoi projeté s'y ajoute.

87 des 160 obstacles inclinés Voyage sont de ces trois formes et ne sont
pas des bumpers. Les 73 restants (boîtes biseautées, sphères tessellées
ou bumpers spécifiques) ne sont pas déclarés sûrs. Exemple concret : aux
coordonnées normalisées (0,49 ; 0,49 ; 0,10), la boîte à demi-côtés 0,5
contient le point, mais une sonde de parité du véritable maillage Brick le
classe hors matière ; l'approximation en boîte bloquerait des trajets
visuellement libres. Aucun matériau retiré, aucune modification du moteur
de rebond ni publication.

### Qualification portrait : caisse du secteur 37

Avec les maillages inclinés qualifiés ci-dessus, le parcours 1100×690
sous garde atteint 160 secteurs et trois boss en 3693,74 s,
empreinte `fa93a13f61630463`, sans retour opaque audité.
Le parcours initial 440×680 bloque en revanche au **secteur 37**
(index 36, Episode 1 — Stage 35). Ce n'est pas le raccord : les neuf
pertes sont des `PaddleMiss` dans le même secteur à z=3651,43 cm.
La caisse mobile l35_o02 (3387,484–3725,670 cm) couvre alors l'axe de la
coque (marge 18 cm) et le centre XY de la bille. Au premier miss
(tick 91477), son centre vaut (−50,63 ; +34,27) cm, la bille
(+69,27 ; −36,87) et la raquette normalisée (+0,278 ; +0,118),
facteur bonus 0,695. Au premier recouvrement avec marge (tick 91327),
le déplacement de z=3365,687 à 3369,854 cm est nécessaire : au nouveau
temps sans cette avance, la caisse mobile ne recouvre pas encore l'axe.
Le test ne déduit pas la trajectoire de la coque entière de sa seule
empreinte d'axe.

Sur une copie du véritable état au tick 91246 (z=3053,014 cm, neuf vies,
demi-cadre 59,852 cm), on essaie au plus sept attentes initiales avant
une conduite QA utilisant les véritables fenêtres de portes et
d'obstacles mobiles, sans changer l'état ni forcer de bonus. Une attente
de 100 ticks (0,833 s) permet de rejoindre le secteur 38 après 19,18 s
avec trois vies, 165 prises/relances et sept portes dans cet extrait.
Aucun retour mesuré à travers de la matière. Une prévision obstacle
activée partout d'emblée échoue plus tôt (secteur 35) : ce n'est pas
un remplaçant du pilote, ni une preuve de difficulté générale.

La recette `test-PlaytestVoyage -17 compact` isole ce passage ;
`test-PlaytestVoyage -18 compact trace` démarre normalement au secteur 1,
applique seulement ces commandes de secours au secteur 37 puis revient
au pilote de recette. `test-PlaytestVoyage -18 compact trace rejouer`
ne consulte aucun planificateur et joue exactement la trace enregistrée.
Tous deux reproduisent l'empreinte `5390868223f262b0` mais sortent avec
code 1 : quatre nouveaux PaddleMiss consomment les dernières vies
au secteur 41, z=5741,54 à 5812,49 cm, avant le prochain sas de ce
secteur, sans perte au raccord ni retour opaque audité. La branche ne
qualifie pas un Voyage portrait complet et n'est pas installable.

### Secours QA orienté survie : secteur 41

Depuis le même départ portrait, le plus petit attendu du secteur 41 n'est
pas impossible. À z=5002,070 cm (tick 105039, quatre vies, demi-cadre
75,910 cm), onze attentes réelles de 0 à 550 ticks ont été comparées ;
sept franchissent le secteur, dont quatre sans perdre de vie. Le banc
choisit la première parmi les meilleures en vies conservées : 100 ticks
sans avance puis pilotage normal avec prévision d'obstacle, quatre vies
en sortie, 17,21 s de commandes. Avancer trop tôt peut conduire à des
renvois manqués ; une attente légale permet de maintenir les reprises
sans restaurer le faux contact. On ne déduit pas de ce succès une
réussite automatique pour le joueur ou un bon équilibrage.

Deux secours (37 et 41) sont activés en `-19 compact trace` uniquement.
Sans planification, le rejeu complet de sa trace produit la même
empreinte `f047fb7ba065850b` et le même arrêt : 299 portes en 1133 s,
six manques au secteur 49 avant le premier boss, aucun renvoi opaque
audité. Le terrain et le moteur exécutés sont les vrais, comme les
commandes à pas fixe ; ce n'est pas une session native interactive
ou un test de l'application installée.

### Trois secours, qualification portrait complète

Devancer la première perte du secteur 49, plutôt que réagir au milieu
de la dalle, qualifie aussi la séquence suivante : tick 135646,
z=5523,403 cm, six vies, avant le sas rond mobile et la pyramide mobile
inclinée. Quatre essais d'attente et reprise terminent avec les six
vies. Le choix retenu attend 210 ticks puis passe en 20,07 s, sans
renvoi opaque audité. Les trois secours 37/41/49 réutilisent le même
mécanisme : fenêtre légale sur une copie de l'état véritable et
exécution des commandes retenues depuis le vrai déroulé. Ils ne
rentrent ni dans Partie, ni dans le pilote de la Démo, ni dans le jeu.

En `-20 compact trace`, l'enregistrement depuis la première section
atteint les **160 secteurs, trois boss, 1080 portes, 3749,97 s
simulées, neuf vies finales**. Les seules six pertes sont de vrais
manques de raquette dans le secteur 37, jamais des pertes au raccord.
Le rejeu `-20 compact trace rejouer` sans planificateur restitue la
même empreinte `fa7c8786aa72b658`, avec 0/0 points/segments opaques
audités sur 6158 prises (43 supplémentaires). Les deux sorties sont
0. SHA-256 de la trace de 449996 commandes :
`af65527f568d381a78edd20b2d088cb11842cad712763e800fb37ca6c1197453`.
Le test de campagne portrait par défaut utilise cette même recette QA.
Le paysage reste sur sa recette d'origine (160 secteurs, trois boss).
La limite de couverture de 73 obstacles inclinés demeure ; ce résultat
ne vaut ni test de confort d'un joueur ni autorisation de publier.

La recette exhaustive a également reproduit un arrêt du témoin Arcade
historique après les six cibles et cinq raccords, dans Vortex avec
capsule. Ce n'est pas un verrou du niveau : lever la commande d'avance
100 ticks (0,833 s) en amont de la porte, à z~2440 cm, préserve les
cinq vies. La recette QA avec capsule termine en 7908 entrées
(1 drone brisé, polarité −1), celle sans capsule en 7124 entrées
(polarité +1, capsule expirée). Chacune franchit les six raccords et ne
présente aucun renvoi opaque audité ; le jeu et la Démo restent inchangés.
