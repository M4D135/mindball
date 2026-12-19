# Variante musicale d'un Slow nommé Ganja

## Intégration dans le Voyage

Deux rencontres optionnelles dans le Voyage : un premier répit en section 6,
après les trois familles de premiers obstacles et le bonus Multi existant ;
puis le rendez-vous original, à droite après le diaphragme de la Chambre de
résonance (section 27). La première gélule est seule dans une portion sans
obstacle, avec 20,5 m libres avant le sas suivant. Aucun bonus précédent n'est
déplacé ou remplacé ; aucun ajout au Voyage court, à l'Infini ou au mode
Épisodes historique. La collecte émet `PowerUp(Ganja)` et le mixeur lit son identité : jamais de
déduction par coordonnées ni de substitution aux autres Slow. Ganja partage
le même traitement que Slow : ×0,60 lors de la collecte, si la bille n'est pas
collée, pas de minuterie physique ajoutée. Vision/arrangement : 9 s. Le profil
Confort conserve le ralentissement mais neutralise la vision et le dub. Aucun
nouveau champ de sauvegarde ; la valeur historique de chaque type est conservée.

Le skank au contretemps, la basse en demi-temps et les réponses brèves
sont synthétisés à partir de l'accord de la mesure jouée. Entrée et
sortie attendent le temps suivant et passent par un fondu d'un tiers
de temps. L'horloge, l'accompagnement et les commandes ne redémarrent
pas. Le traitement ne choisit pas de nouvelle piste et ne change aucun
volume système. Confort contourne les deux traitements à l'instant de
l'appel, en gardant la partition sèche.

## Vérification PCM

Construire `RenduMirages` comme dans [MIRAGES-SON.md](MIRAGES-SON.md).
Puis :

```sh
for c in actif dub dub-confort sec; do "$g/rendu" slow "$c" "$g/slow-$c.f32" >"$g/slow-$c.log"; done
for c in actif dub; do "$g/rendu" fog "$c" "$g/fog-$c.f32" >"$g/fog-$c.log"; done
for c in actif confort; do "$g/rendu" ganja "$c" "$g/ganja-$c.f32" >"$g/ganja-$c.log"; done
python3 "$f/tests/ComparerDubGanja.py" "$g" "$g/extraits"
```

Le banc compare huit collectes réelles simulées et la phase du même
transport. Il confirme l'absence de changement sur Fog, en Confort,
avant activation et après le retour. Le fichier WAV A/B présente d'abord
le Slow standard, puis Slow-Ganja, sans renormalisation ni piste ajoutée.


## Contrôle de la première respiration

La recette CPU part du début du Voyage et rejoue les vraies commandes dans
les deux formats. Elle atteint la section 8 sans perte ; Multi est encore
ramassé et le Ganja est reçu exactement une fois, avec vitesse longitudinale
de bille multipliée par 0,60. La durée du filtre et de la vision reste la
même que pour la Chambre de résonance. Le test standard `DubRespiration`
repart d'une reprise légale de la section 6 dans les deux orientations.

Le mixeur a aussi été rejoué hors sortie système sur les traces à deux
formats : le Ganja diffère du Slow pendant sa fenêtre et le rejoint
exactement après, sans changement de phase. En Confort, la sortie égale
le mix sec. C’est une mesure PCM, pas une écoute en sortie ni un test GPU.
