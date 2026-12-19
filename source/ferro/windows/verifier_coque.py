"""L'ancienne caméra pénètre, la nouvelle non ; aucune différence de trajectoire."""
import re
import subprocess
import sys

pattern = re.compile(r"Coque (\d+x\d+) : (\d+) contacts ; (\d+) images .*? ; (\d+) travers.es obstacle ; (\d+) relances ; trace ([0-9a-f]{16}), score (\d+)")
def charger(chemin):
    resultat = subprocess.run([chemin], check=True, stdout=subprocess.PIPE)
    txt = resultat.stdout.decode("utf-8", errors="replace")
    matches = pattern.findall(txt)
    assert len(matches) == 2, txt
    return {f: (c, p, int(t), r, h, s) for f,c,p,t,r,h,s in matches}

actuel, ancien = (charger(f) for f in sys.argv[1:])
assert actuel.keys() == ancien.keys()
for f, a in actuel.items():
    b=ancien[f]
    c, p, t, r, h, s = a
    assert t == 0 < b[2] and p != "0"
    assert (c, r, h, s) == (b[0], b[3], b[4], b[5]), (f,a,b)
    print(f"Coque {f}: ancien {b[2]} -> nouveau {t} pénétration(s), {c} rebonds, {r} relances, trace {h}, score {s} identiques.")
