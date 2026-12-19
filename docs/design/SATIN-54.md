# Ricochey • suivi du 20 décembre 2026 (CET)

La 0.1.9 build 54 reste publique. Les deux candidats sont isolés, sans
changement de version, de ZIP, de physique, de progression ou de bonus.

| Plateforme | Base publiée | Branche de qualification | Code à reprendre pour le rendu seul |
|---|---|---|---|
| Mac | b7a946b8b398b124df78c1fe62817bdc0f51f237 | codex/ricochey-satin-54-mac | 828f77f puis 8d1a140, ensemble |
| Windows | c2c764bc5544cd12c709d1a42e02efc1e00912d1 | codex/ricochey-satin-54-win | 8c28db0 |

## Sas mobile

Le vrai sas l03_g01 de la section 4 est observé à 535 unités du plan
d'entrée. La hauteur passe de 318 à 178,08 entre les ticks 95 et 443.
Les compteurs indiquent les pixels RGB modifiés par rapport au témoin
de chaque moteur, puis ceux dont un canal varie d'au moins 8/255.

| Pose | Metal 1912 × 880 | Direct3D 11 WARP 956 × 440 |
|---|---:|---:|
| Ouverte | 63 585 / 44 130 | 8 022 / 7 114 |
| Rétrécie | 64 146 / 44 192 | 8 208 / 7 410 |
| Dalle fixe l02_g00 | 0 / 0 | 0 / 0 |
| Confort ouverte | 0 / 0 | 0 / 0 |
| Confort rétrécie | 0 / 0 | 0 / 0 |

Sur Mac, trois séries donnent dix PNG identiques entre séries. Le témoin
est b7a946b avec les seuls ajouts QA de 3f3e967, c562c0b et 8222b62,
branche locale codex/ricochey-satin-54-temoin (48ad97d). Par rapport à
ce témoin, f655d53 ne modifie que Scene.hpp et Jeu.metal. Le comparateur
dbe0429 refuse l'app standard avant tout lancement. Pour rejouer depuis
le candidat avec le témoin dans un second dossier et une sortie neuve :

```sh
sortie=$(mktemp -d)
RICOCHEY_QA=1 bash "$temoin/source/ferro/construire.sh" "$sortie/avant"
RICOCHEY_QA=1 bash source/ferro/construire.sh "$sortie/apres"
swiftc -O source/ferro/tests/SatinMetal.swift -o "$sortie/satin"
"$sortie/satin" "$sortie/avant/Ricochey.app" "$sortie/apres/Ricochey.app" "$sortie/metal"
python3 source/ferro/tests/RepriseNative.py --hors-ecran "$sortie/apres/Ricochey.app/Contents/MacOS/Ricochey"
bash source/ferro/tester.sh "$sortie"
bash source/ferro/construire.sh "$sortie/standard"
bash source/ferro/tests/MiseAJour.sh "$sortie/standard/Ricochey.app"
bash source/ferro/verifier-distribution-mac.sh "$sortie/standard/Ricochey.app"
```

Sous Windows, [le banc dédié](https://github.com/M4D135/ricochey-pack/actions/runs/50553659829)
sur c5ebf0a compile les deux shaders avec D3DCompileFromFile et compare
une même scène sans fenêtre, sans HUD ni miroir, au shader exact de c2c764b.
Il contrôle aussi le marqueur de matière de la porte et l'horloge physique.

La suite Mac tester.sh termine avec le code 0. Les deux Voyages simulés
franchissent les trois boss et atteignent la victoire en 3 844,27 s
(paysage) et 3 757,25 s (portrait). Les tests de redémarrage sur profils
temporaires préservent les anciennes versions et les fichiers endommagés.
Le banc natif 9065a36 relance quatre processus Metal hors écran et muets.
L'ancien profil reprend en section 106, avec 43 210 points, trois vies,
polarité et bouclier. Le nouveau reprend en section 2 avec 218 points
et cinq vies. Les octets restent intacts à la lecture et la version
tronquée est refusée sans écrasement. Une reprise humaine reste à faire.

La [suite Windows du même commit](https://github.com/M4D135/ricochey-pack/actions/runs/50553659833)
passe 6/6 tests standard et 59/59 étendus, dont les Voyages paysage et
compact, la reprise et le premier sas. Les contrôles d'images et de
masques passent. Le ZIP interne extrait contient le même exécutable
que celui testé. Son SHA-256 est
`25395a71abcf672e7f4439b09b0c696a4a171e08427dfd86b0fed4819e3f200b`.
Il reste un artefact de CI. Le binaire standard Mac est identique avant
et après le changement du banc de reprise. SHA-256 de l'exécutable
`ca303461bde7768965e92a6d203acf8951c9665b817f184782eb1040703937a9`.

## Virages et ascenseurs hors produit

- Mac 0f4d19a et 831ee16, Metal hors écran. Prise et raté dans les
  quatre directions, arrêt et pincement unique, bille distante inchangée.
- Windows MSVC [9/9 CPU](https://github.com/M4D135/ricochey-pack/actions/runs/50549964371),
  puis [10/10 avec WARP](https://github.com/M4D135/ricochey-pack/actions/runs/50553604738)
  sur 3af6617. Virage gauche aux pas 218, 233 et 248, écart maximal
  de projection de 0,081522 pixel, témoin inchangé hors silhouette.
  Commandes injectées et matériaux diagnostiques.
- Banc CPU a3fb668 sur 831ee16. Cinq sas fixes, gauche et montée,
  1 500 intervalles sans chevauchement en 12,5 s, trois services, trois
  prises et seize contacts décor. Vitesse XYZ monde conservée sur les
  1 396 pas libres. Rejeu identique sans pilote. Le scénario de raté
  distinct perd une fois au pas 521 et attend une commande de redépart.
- [Quatre directions WARP](https://github.com/M4D135/ricochey-pack/actions/runs/50553727390)
  validées, 13/13, douze captures, erreur de projection inférieure à
  0,259 pixel. [Pont Win32 93c4a4ca](https://github.com/M4D135/ricochey-pack/actions/runs/50553818598)
  validé, 14/14, quinze captures. Fenêtre cachée, événements synthétiques,
  service sur impulsion, prise maintenue, avance et perte de focus.
  Les 3 569 ordres concordent avec le Mac, quatre prises et un raté.
  Les matériaux restent diagnostiques, sans validation humaine ni PC réel.
- Avant intégration, qualifier ensemble le pont existant, le rendu du jeu,
  les entrées matérielles et les ascenseurs dynamiques.
  Vérifier la boucle complète, les contacts de la coque en rotation,
  les bonus, les sauvegardes et les raccords Voyage/Infini. Garder la
  trajectoire rectiligne en XYZ monde entre vrais contacts.

## Décision de diffusion

1. Rejouer les tests des deux candidats après intégration coordonnée.
   Vérifier versions, numéros, empreintes et contenu des paquets exacts.
2. Sur Mac et PC réels disponibles, tester le parcours humain, la reprise
   après sas et après mise à jour, les profils anciens et invalides, la
   manette et le son. Mesurer la cadence en mouvement et l'endurance,
   notamment aux raccords. Conserver les profils du joueur à part.
3. Sur Mac, échange et restauration hors ligne validés sur copie, avec
   rejet des quatre archives ou métadonnées invalides. Le précontrôle
   de distribution sort avec le code 3, aucune identité Developer ID
   Application disponible. Signature, notarisation, ticket et Gatekeeper
   restent à valider. Sur Windows, conserver la vérification SSH stricte
   et vérifier installation et retour arrière sur le matériel cible.
4. Maintenir les téléchargements actuels jusqu'à validation des deux
   plateformes et décision de publication. Les critères complets figurent
   dans [JALON-BETA.md](JALON-BETA.md).
