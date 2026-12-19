# Candidat QA Windows : raccord des rails

Base `1281ba5`. Le premier commit prépare les données de `Pose`
communes et le banc CPU uniquement sous RICOCHEY_QA. Le second
importe le passage de teinte dans le vrai pixel shader `surface`
pour mat 9 et les seules poses de rail marquées. Les calculs de
lumière, d'impact et de musique restent ceux de Direct3D. Le Dub,
la serre encore différente sur Windows, les collisions et le
checkout pilote ne sont pas modifiés. Le binaire ordinaire ne
produit pas de marqueurs de rail nouveaux.

Les quatre vrais franchissements 79→80→81 et 132→133→134 sont
passés sur le moteur Windows compilé pour Mac, 24 comparaisons
témoin/candidat chacun. Les données de scènes, les plans de
camera et les portes ne changent pas hors pigments de rails.
Le test C++ est également cross-compilé en exécutable PE x86-64.
Le pixel shader réel témoin/candidat passe la syntaxe HLSL avec
Clang en cible DXIL SM6 ; le candidat produit aussi le LLVM IR
DXIL. Pour contournement du mot-clé déjà présent que Clang ne
reconnaît pas à cette version, la commande de qualification
substitue `discard` par `clip(-1.f)` à la précompilation
uniquement. Le runtime Win32 reste sur D3DCompile PS 5.0 tel
quel. Aucun WARP, PC physique, affichage ni test cadence.
La validation visuelle Windows demande encore une vraie capture
D3D, elle ne découle pas de ces tests.
