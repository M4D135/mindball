# Ricochey : cahier des charges consolidé

La cible est un jeu complet, soigné et prêt à vendre, pas un aperçu. Mac
pilote, Windows à parité. Avancer de manière autonome et parallèle, contrôler
les versions réellement installées, puis livrer un ensemble cohérent. Ni le
label « terminé », ni « AAA », ni une sortie commerciale ne se déduisent
d'une maquette, d'un banc, ou d'un test logiciel seul.

## 1. Identité, contenu et progression
- Reprendre l'esprit de The Light Corridor sur Amiga : un vaisseau, un vrai
  cockpit, une raquette, une boule et des couloirs. FERRO est le moteur de
  référence. L'ancienne version Unreal est abandonnée, pas une cible de
  diffusion ni une raison de sacrifier la nouvelle direction artistique.
- Un voyage psychédélique continu et cohérent : surprises, rythme, sections
  de respiration, reprises de tension et une vraie conclusion. Ne pas faire
  un assemblage de mini-jeux sans rapport. Donner envie de voir la suite
  par le jeu, la découverte et la maîtrise, pas par la seule inflation du score.
- Deux modes séparés : **Voyage** entièrement conçu et **Infini** procédural.
  Voyage d'environ 60 min à vitesse normale (base : 160 sections, trois
  boss, fin et reprise), éléments introduits progressivement ; ni succession
  d'anciens « Épisodes » au menu, ni maquette vendue comme produit.
- Infini : nouvelle graine par partie, varier couleurs, relief, sections,
  ouvertures, rythmes, formes, combinaisons et décors (pas juste recolorer la
  même route). Tester la véritable diversité, les répétitions, la continuité
  et la jouabilité. Boss et transformations au service de cette progression.
- Clin d'œil reconnaissable sans copie de jeux, assets, personnages, noms
  déposés en produit ou musiques. Culture années 80 : arcade, cinéma,
  séries, mode de vie et ambiance musicale. Évoquer Arkanoid (briques qui
  cassent sous la boule), Tetris (empilements), Pac-Man/IK+ (apparitions
  insolites en arrière-plan), Space Invaders (formations), Mario/Donkey
  Kong/Sonic (rythme, montée, enchaînement) par les mécaniques et des formes
  originales. Les clins d'œil ne rendent pas les collisions ambiguës.

## 2. Jeu, mouvement, collisions
- Les murs et obstacles solides ne se traversent pas, même boule collée,
  en boost ou sous pilote Démo. Si on force, la raquette bute et un retour
  d'impact clair a du sens ; pas de disparition du mur ni de faux rebond.
- Ne pas changer la physique d'une boule jouable ni les vrais rebonds.
  Le garde ne doit refuser que les renvois et services illégitimes. Vérifier
  obstacles fixes et mobiles, maillages réels, formes inclinées, portes
  fermées, briques, premières images de remise en jeu et délais de reprise.
  Les balles supplémentaires et le bouclier licites gardent leurs règles.
- Caméra sans glisser automatiquement au passage d'un obstacle, sans
  anticipation par paliers ni saut latéral au raccord. Pas de correction
  qui désaxe la visée, la raquette ou la boule, ou qui avance dans la matière.
- Virages gauche/droite et haut/bas : tout le volume tourne, dont le sol
  et son damier, sans changer les règles de la boule. Passages ronds,
  ovales et vortex. Ne pas activer un simple trompe-l'œil comme géométrie
  jouable ; examiner les contrôles de collision avant mise en place.
- Ouvertures propres : casser complètement un coin ou découper une forme
  entière. Pas de poutre de retour/sous-bord parasite ni de trou qui ressemble
  à un bug ; décaler l'ouverture quand nécessaire. Ajouter, quand jouables,
  ouvertures mobiles, ascenseurs, portes doubles à guillotine et murs
  destructibles. Pas de vitrine/boîte décorative rapportée : essai rejeté.
- Transparence de proximité facultative : un seul fondu près du contact,
  pas de fondu lointain, de réapparition soudaine ni d'illusion de passage.
  Aucune transparence ne rend un obstacle traversable.
- Score contrôlé : événements lisibles, progression raisonnable, pas de
  milliards en quelques minutes. Démo du menu vraiment jouée, suffisamment
  longue (~3 min dans la recette), sans triche, sans sortie passive à 10 s,
  sans modifier le profil ou la progression.

## 3. Image, hallucinations et ambiance
- Qualité photo au moins au niveau de Bitume, et le dépasser si possible
  dans le rendu imaginaire : bon éclairage, géométrie et matières en 3D,
  reflets, eau/gouttes, cockpit crédible et lisible. Nature, feuillage et
  arbres soignés (réutiliser les procédures/tests Bitume/FERRO), couloirs à
  thèmes variés et transitions sans coupure. Possibilité de vues par les
  baies du couloir, pas de vitrines additionnelles de nouveau.
- Bonus plus petits et diversifiés : pilules, cachets et autres silhouettes
  utiles. Chaque collecte marquante modifie durablement et différemment la
  scène et parfois le son. Rendu fictif inspiré d'effets perceptifs
  documentés : déformations, géométrie, distorsion de temps et de son ;
  ne pas présenter cela comme la simulation exacte d'une substance réelle.
- Déformer en volume le sol, le plafond et les murs : fractales, plis,
  vortex, particules, irisations et changements de palette, pas des images
  sur les parois. Conte gothique et absurde : arches asymétriques, volutes,
  damier vivant, ambiances évoquant Beetlejuice/Alice/Tim Burton sans
  reproduire leurs décors. Déformation forte mais bille/sas/HUD lisibles.
- Symbolique d'œil/oculus, piliers, pyramides et géométries d'inspiration
  maçonnique/kabbalistique, traitée comme imaginaire du jeu. Faire émerger
  l'imagerie de la structure des vrais obstacles ou d'apparitions
  évanescentes en 3D, pas de posters ni de fausses portes solides.
- Onde de choc concentrique **issue du seul vrai point de contact de la
  boule**. Relief, anneaux ronds successifs puis propagation aux surfaces
  adjacentes, dosés et modelés par l'obstacle. Pas de carré qui descend le
  tunnel ni de départ simultané de chaque mur.
- Choix rouge/bleu en clin d'œil à Matrix, avec deux expériences originales
  différenciées autrement que par la couleur. Ganja optionnel pour abaisser
  brièvement le rythme, passage au reggae/dub et retour naturel. Autres
  types distinctifs, transition et durée testées ; mode Confort réellement
  neutre visuellement et auditivement sans changer le résultat du jeu.
- Plusieurs compositions/matières sonores originales. Moteur réactif façon
  iMUSE/Metal : la musique suit l'action, changements sur les temps sans
  redémarrage, montée/accalmie selon le jeu, qualité des timbres et des
  séquences MIDI. Rave, techno et basses : que le décor respire au vrai
  tempo, avec contrecoups, relief et couleurs. Pas de stroboscope ajouté.
- Optimiser FERRO comme dans Bitume : coût des matières, maillages,
  éclairage, reflets, ressources et cadence native ; ne pas inventer
  une intégration PhysX, n'employer que ce qui est réellement disponible
  et compatible. Les matières/assets génériques documentés et testés
  remontent dans FERRO master via sa procédure, pas les niveaux du jeu.

## 4. Interface, distribution et validations
- Refaire l'accueil et le cockpit avec une vraie identité, choix Voyage /
  Infini / Démo, accès clair aux options et à la reprise. Numéro visible,
  langue correcte (français par défaut attendu, pas d'écran espagnol
  involontaire), commandes claires, icône du jeu et du Dock.
- Touche D et bouton pour basculer portrait centré/paysage, retour au format
  large, pas de seconde bascule au maintien, pas de perte d'état.
- Installation Mac au raccourci normal, mise à jour interne comme les
  autres jeux, profils/sauvegardes préservés, pas de doublon. Mesurer
  fluidité, contrôles et sons sur le Mac pilote exact. Vérifier parcours
  complets et conditions concrètes avant commit/push et déploiement.
- Windows x64 à parité de jeu, effets et commandes. Construire, tester et
  faire tourner sur le **PC Windows réel du LAN** quand disponible ;
  Direct3D logiciel ne suffit pas pour le GPU, la manette et le son.
  Une tentative réseau ou une CI ne prouve pas une installation réelle.
- Fiche publique Ricochey : images du vrai build clairement identifiées ;
  séparer téléchargement natif complet optimisé et démo Web. Pas de site
  disant qu'un prototype ou un build indisponible est une version achevée.
  Commits/documentation/release cohérents; pas de publication commerciale
  ou de mise à jour forcée sur un lot non qualifié.

## 5. Catalogue index.estrasse.fr, chantier lié mais séparé
- Une fiche cliquable pour chaque jeu, avec la page de Bitume rapatriée et
  Ricochey inclus. Toutes les plateformes vraiment disponibles sur chaque
  fiche. Vignettes et fiches portent un badge d'état fidèle.
- Accueil animé au défilement, style Liquid Glass, fond char/chevaux derrière
  le contenu, plein écran sans bandes latérales ni bandeau de slogan/
  commentaire/titre ajouté. Tuiles aux pieds des chevaux, léger cadrage haut
  accepté uniquement si le fouet reste visible. Aucun jeu vedette imposé.
- Barre : lien « Jeux » à gauche avec joystick Atari rétro en 3D trois-quarts,
  lecteur à droite, musiques conservées. En bas logo GitHub Mad à côté de
  m4d135, pas de « Estrasse · m4d135 » en doublon. Typographie harmonisée,
  notamment OffRoad et Survie. OffRoad sous Chrome ; pas de chantier Safari
  ajouté après retrait du signalement.
- Ne pas gonfler les statuts : Bitume, OffRoad et Ricochey en développement
  (bêta = objectif, pas badge actuel) ; Metal et éventuellement Survie
  sont les autres jeux substantiels. Point de rupture = essai, Chair à canon
  et Doom encore moins, Voile = maquette Web, Emprise = ébauche, Ligne et
  Coup de main = concepts. Dernières corrections priment sur les anciens
  libellés, vérifier les cas non précisés au lieu de déclarer « abouti ».

## Ordre et preuves au moment de ce relevé
- Mac installé : build 35, Conte/Oculus/Ganja testés. Capsules rouge/bleue
  testées en candidat, build 36 à qualifier avant installation.
- Rebonds/service : vrais cas reproduits, test expérimental terminé
  sur deux Voyages recalculés, anciens replays non compatibles, anciens
  pilotes Épisodes encore rouges. Géométries non couvertes et raccord
  sous attente à qualifier. Aucun correctif de ce lot dans le build installé.
- Windows : ZIP Ganja vérifié en WARP logiciel, volume 3D en CI distincte,
  PC LAN actuellement sans réponse. Pas de promesse de parité complète.
- Continuer localement avec Qwen du Spark sur des conversations parallèles ;
  relire ses propositions par les tests et la source. Aucun mot de passe,
  conversation brute, données personnelles ou projet non pertinent à joindre.
