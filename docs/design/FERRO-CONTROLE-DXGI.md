# FERRO · identifier le rendu réellement utilisé

## Critère de recette sous Windows

Vérifier chaque mode sur le périphérique ayant produit ses images. Une création D3D11 avec HARDWARE, le nom de la première carte Windows et un test réussi sur un autre mode ne permettent pas d’identifier cet adaptateur.

1. Conserver la demande, le pilote retenu et tout repli. Interroger le périphérique D3D11 qui a servi au rendu avec IDXGIDevice::GetAdapter puis IDXGIAdapter1::GetDesc1. Archiver le nom, VendorId, DeviceId, les drapeaux DXGI, le LUID et le niveau de fonctionnalités. Le LUID est local à la session système. Ne pas l’utiliser comme identifiant permanent de la carte.
2. Écarter de la qualification matérielle WARP, les adaptateurs signalés comme logiciels ou distants et Microsoft Basic Render Driver 1414/008C, même si les drapeaux sont nuls. Un modèle virtuel peut rester admissible au filtre. Confirmer le modèle sur le poste et documenter le contexte de session avant toute conclusion matérielle.
3. Séparer la validation du calcul et du rendu sur texture, la création de la chaîne DXGI et l’affichage réellement observé. Un événement D3D11_QUERY_EVENT confirme la fin du travail du GPU. Un appel Present réussi en fenêtre cachée ne mesure pas la fréquence affichée.
4. Vérifier les pas, les événements et les images de référence. Un écart de pixel reste un écart même si les trajectoires sont identiques. Sur le kit texture de Ricochey, lancer `python3 ComparerTexturesVirages.py DOSSIER_PREUVES` après la recette avec `-MaterielVirages -SansPresentation`. Le lecteur renvoie 1 au moindre écart et rejette les traces incomplètes.

## Application au candidat local Ricochey

- Le test classique conserve son comportement de rendu. Il journalise CLASSIQUE suivi de DXGI. Le champ admissible_materiel décrit le résultat du filtre et ne certifie pas la machine. Un repli WARP apparaît explicitement.
- Virages journalise VIRAGES suivi de DXGI. La demande matérielle refuse un adaptateur logiciel et quitte le test. En session sans bureau, le mode texture est une option explicite. Un refus de la chaîne DXGI reste visible.
- Ces diagnostics sont limités à la compilation locale de recette. Ce critère est réutilisable dans FERRO et ne constitue un résultat que pour les exécutables testés.
