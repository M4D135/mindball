"""L'empreinte visible provient du rendu avec et sans l'unique obstacle."""
from pathlib import Path
import sys
from comparer_captures import lire
d = Path(sys.argv[1])
for fmt in ("Compact", "Paysage"):
    def vue(nom):
        return lire(d / f"ObstacleDub-{fmt}-{nom}.bmp")
    taille, temoin = vue("Temoin")
    t, actif = vue("Actif")
    o, omis = vue("Omis")
    assert taille == t == o
    assert vue("Confort-Temoin") == vue("Confort-Actif"), fmt
    def fort(a, b, i):
        return max(abs(a[i+j]-b[i+j]) for j in range(3)) >= 12
    masque = [i for i in range(0, len(temoin), 3) if fort(temoin, omis, i)]
    touches = sum(fort(temoin, actif, i) for i in masque)
    assert len(masque) >= 100 and touches >= 40, (fmt, len(masque), touches)
    print(fmt, len(masque), "pixels attribuables à l'obstacle,", touches, "modifiés ; Confort exact.")
