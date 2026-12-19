# Candidat isolé — remettre une bille en jeu hors de la matière

Basé sur le garde d'occlusion non livré. Un renvoi manqué garde son coût
historique (bouclier ou vie), mais un nouveau service ne démarre pas son
vol lorsque son centre est dans un volume traité par le garde. L'état
`bServiceDiffere` représente une position d'attente et non une bille
réelle : aucune collision primaire, volée ou faux événement de contact.
La nouvelle bille ne reprend qu'à la première position autorisée avec
la formule et la vitesse historiques. Portes déjà comptées, bonus,
briques et balles supplémentaires en vol ne sont pas réinitialisés à
la reprise. Multi reste ramassable mais attend une primaire réelle
avant de créer d'autres billes.

La recette CPU permanente vérifie une vraie perte dans la dalle, huit
ticks de maintien (dont la deuxième image), la première et la deuxième
position de la balle repartie dans le trou, puis un timeout avec des
extras en vol et un passage simulé au secteur suivant avec le service
encore suspendu. Une vraie position libre conserve sa formule.
Le test moteur du raccord n'est pas un test de tous les niveaux
juxtaposés ; il ne valide pas non plus une réouverture depuis une
sauvegarde. La sauvegarde du Voyage reprend au début de la section
selon son contrat actuel, et ne sérialise pas cette attente.
Aucune interface ni preuve de rendu natif : la suppression visuelle
de la primaire pendant l'attente, son indication à l'écran, la
qualification Windows et un test humain restent requis.

Les trois premiers refus des Épisodes sont rejoués dans la recette CPU.
Épisode 1 : service normal inchangé et variante QA qui relâche simplement
l'avance pendant 72 ticks avant l'obstacle. Épisode 2 : attente réelle
puis franchissement avec le bouclier d'origine, sans autre perte.
Épisode 3 : une extra est vraiment promue, sans interposition du service.

## Raccord adjacent et promotion au même pas

Le second témoin installe explicitement deux sections **de recette** et
un bloc latéral qui se poursuit en amont et en aval du raccord. Ce n'est
pas un élément identifié dans un niveau public. Le vaisseau franchit
la vraie transition de `Partie` en maintenant le service suspendu
et deux extras déjà obtenues par un véritable ramassage de Multi.
L'extra avance en profondeur absolue par-dessus le joint, sans être
réinitialisée. Le service reste refusé au premier pas aval, puis repart
par le côté libre. Aucun faux manque, son de renvoi simulé ou vie perdue
au raccord. C'est un test de la jointure présente dans le moteur, pas
des combinaisons de toutes les sections ni d'une réouverture de partie.

Le témoin contradictoire part d'états contrôlés de simulation : quand
une extra survit au même pas que la primaire manque la raquette, elle
est promue avec le même état qu'une extra qui aurait continué seule.
Il n'y a ni nouveau service ni perte de vie. Si l'extra manque aussi
la raquette sur ce pas, la vie diminue une fois, un vrai PaddleMiss est
émis, puis le service est suspendu en zone opaque. La jumelle n'est
pas considérée comme une balle supplémentaire.
