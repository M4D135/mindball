# Perspective orientée Windows (prototype QA, base 0.1.7)
La version publiée conserve exactement ses entrées HLSL normales. Le
prototype est isolé derrière RICOCHEY_QA côté C++ et un passage dédié
RICO_CAMERA_DEMO_QA / tunnelDemo côté HLSL : aucun chargement ni nouveau
registre caméra dans les shaders de production ;
aucune commande de joueur, case de menu ou caméra active en Démo publiée.

- La base b8 représente droite, verticale et avant. orienter accepte
  la focale, le lacet et le tangage du descripteur Metal en cm et radians ;
  X est mis à l'échelle par l'aspect, Y du tunnel est négatif dans le clip.
  La perspective transforme le triangle et sa profondeur, pas seulement la
  translation de l'œil. Deux poses distinctes (fixe et suivi) sont sondées.
- Sans silhouette, sans support, en mode Confort, hors corridor, derrière le
  sens d'avancement ou si le shader QA ne charge pas, l'API renvoie faux ;
  l'appelant doit reprendre sa voie cockpit habituelle sans RI ni HUD changé.
  Les plans externes actifs en QA isolent volontairement le miroir et la
  réfraction axiale. Ils n'attestent pas le rendu du vaisseau depuis l'extérieur.
- Test CPU : orthogonalité, profondeur, vraie convergence et variation de
  lacet/tangage, fallback derrière/aux bords et les projections au bit près pour
  identité, miroir/Confort, paysage/portrait. Comparaison IR Clang DXIL après
  retrait de 2 lignes de nom de fichier : tunnel, surface et
  surimpression compilés identiques à 1281ba5. La macro QA compile séparément.
  Les shims HLSL locaux ont neutralisé le discard existant de manière
  identique dans témoin et candidat ; ce n'est pas la validation du D3DCompile.
- Une recette native à venir est déjà embarquée dans Ricochey --essai --warp
  si compilé avec QA : captures originale, fixe, poursuite et repli exacte
  dans le vrai pipeline Direct3D, trace des deux projections distinctes.
  Pas exécutée dans le lot actuel (pas de GPU, CI, push ni déploiement).
