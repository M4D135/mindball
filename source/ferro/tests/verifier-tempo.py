from pathlib import Path
import sys
root=Path(sys.argv[1])
def charge(p):
    r={}
    for ligne in p.read_text().splitlines():
        if ligne.startswith("TEMPO "):
            f=tuple(map(float,ligne.split()[1:]))
            r[int(f[0])]=f[1:]
    assert len(r)>150
    return r
sans=charge(root/'Final-Parcours-non.txt')
avec=charge(root/'Final-Parcours-oui.txt')
assert sans.keys()==avec.keys()
assert all(sans[i][:5]==avec[i][:5] for i in sans)
assert all(sans[i][5:]==(0.,0.,0.,0.) for i in sans)
assert len({v[3] for v in avec.values()})>100
assert min(v[-1] for v in avec.values())<-.35 and max(v[-1] for v in avec.values())>.35
print(f"A/B : {len(avec)} positions et ouvertures identiques, y compris aux inversions de phase.")
v=charge(root/'Coulissement.txt')
assert min(x[5] for x in v.values())<-.9 and max(x[5] for x in v.values())>.9
assert all(x[-1]==0 for x in v.values())
print(f"Coulissement testé à droite et à gauche sur {len(v)} images consécutives.")
figee=charge(root/'Coulissement-bloque-par-la-coque.txt')
assert len({v[1:5] for v in figee.values()})==1
assert all(v[5:]==(0.,0.,0.,0.) for v in figee.values())
print(f"Porte déclarée coulissante mais bloquée par le cadre : aucun faux signal sur {len(figee)} images.")
