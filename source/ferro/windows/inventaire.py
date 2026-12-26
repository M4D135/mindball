"""Liste exhaustive des ressources communes produites par la construction Mac."""
from pathlib import Path

ferro = Path(__file__).resolve().parents[1]
noms = ['Neons.rgba16f', 'Pont-R01.jpg', 'MENTIONS.txt']
for png in sorted((ferro / 'heritage/ressources/Surfaces').rglob('*.png')):
    noms.append('Surfaces/' + (png.with_suffix('.rgba').name if png.stem.endswith('_ORME') else png.name))
for glb in sorted((ferro / 'heritage/ressources/Maillages').glob('SM_Ricochey*.glb')):
    noms.append('Maillages/' + glb.stem[len('SM_Ricochey'):] + '.sommets')
