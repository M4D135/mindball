#!/usr/bin/env python3
"""Fautes volontaires dans les menus Mac : chacune doit changer le flux.

Appelé par comparer-fin-rico-client-mac.sh avec FAUTES=1, qui fournit le témoin installé
dans ses trois variantes. Tout se passe dans une copie temporaire de l'espace
Cargo. FAUTE, une expression rationnelle, en choisit une partie.
"""
import hashlib
import os
import re
import subprocess
import sys
from pathlib import Path

dest = Path(sys.argv[1])
racine = Path(__file__).resolve().parent.parent
cible = Path(os.environ.get("CARGO_TARGET_DIR", racine / "target"))
GRAINE = os.environ.get("GRAINE", "20261223")
TAILLE = "1"
MENU = "ricochey-natif/src/menu_mac/"

# fichier, variante et scénario où la faute doit se voir, nom, texte d'origine, texte fautif.
FAUTES = [
    # Verre et capsules (toile).
    ("toile.rs", "paquet:options", "trait fin du verre à 0,90", "trait_fin = borner(self.k * 0.92, 0.8, 1.65)",
     "trait_fin = borner(self.k * 0.90, 0.8, 1.65)"),
    ("toile.rs", "paquet:options", "étape du dégradé du verre à 0,70", "let etapes = [0., 0.71, 1.];",
     "let etapes = [0., 0.70, 1.];"),
    ("toile.rs", "paquet:titre", "capsule à 0,49 de sa hauteur", "let rayon = 0.5 * min_std(rect.taille.largeur, rect.taille.hauteur);",
     "let rayon = 0.49 * min_std(rect.taille.largeur, rect.taille.hauteur);"),
    # Appui et cadres du clavier (Menu).
    ("mod.rs", "paquet:titre", "appui sans rectangle retenu", "**cible = zone.rect;",
     "**cible = Rect::default();"),
    ("mod.rs", "paquet:titre", "rayon du retour d'appui à 17", "plus_petit([18., r.taille.largeur * 0.47, r.taille.hauteur * 0.47])",
     "plus_petit([17., r.taille.largeur * 0.47, r.taille.hauteur * 0.47])"),
    ("mod.rs", "paquet:options", "rayon du cadre clavier à 18", "            19.,\n            dedans.taille.largeur * 0.47,",
     "            18.,\n            dedans.taille.largeur * 0.47,"),
    # Fond du pont et pages.
    ("pages.rs", "paquet:titre", "halo du pont déplacé", "halo(0.02, 0.63, 0.44, 0.04, 0.68, 0.77, 0.25);",
     "halo(0.03, 0.63, 0.44, 0.04, 0.68, 0.77, 0.25);"),
    ("pages.rs", "paquet:titre", "coin de la photo à 29", "choisir(22., 30.)", "choisir(22., 29.)"),
    ("pages.rs", "paquet:titre", "destination à 0,70", "c.verre(x, p, cw, ch, 22, accent, actif, 0.71);",
     "c.verre(x, p, cw, ch, 22, accent, actif, 0.70);"),
    ("pages.rs", "paquet:carte", "verrière de la carte à 0,71", "c.verre(91, 198, 1194, 697, 32, CYAN, false, 0.72);",
     "c.verre(91, 198, 1194, 697, 32, CYAN, false, 0.71);"),
    ("pages.rs", "paquet:options", "panneau d'options à 0,71", "c.verre(x, y, largeur, haut, 22, accent, false, 0.72);",
     "c.verre(x, y, largeur, haut, 22, accent, false, 0.71);"),
    ("pages.rs", "paquet:voyage", "statut d'effacement à cinq cibles", "let n = 6 - detruites;",
     "let n = 5 - detruites;"),
    # Cockpit.
    ("cockpit.rs", "paquet:vol", "instrument debout à 14", "if portrait { 13 } else { 15 }",
     "if portrait { 14 } else { 15 }"),
    ("cockpit.rs", "paquet:vol", "fond gardé sans changement de solide", "|| c.solide != self.solide",
     "|| false"),
    # Vol et pièces.
    ("vol.rs", "paquet:vol", "rappel à 0,48 de sa hauteur", "            h * 0.49,\n            rvb(0.06, 0.76, 0.79),",
     "            h * 0.48,\n            rvb(0.06, 0.76, 0.79),"),
    ("vol.rs", "paquet:voyage", "plaque du Voyage à 0,79", "c.verre(x, y, 284, haut, 13, accent, false, 0.80);",
     "c.verre(x, y, 284, haut, 13, accent, false, 0.79);"),
    ("vol.rs", "paquet:vol", "marge de gauche à 46", "vue.choisir(22., 47.)", "vue.choisir(22., 46.)"),
    ("pieces.rs", "paquet:vol", "barre de pause à -4", "for dx in [-5., 1.75]", "for dx in [-4., 1.75]"),
    ("pieces.rs", "paquet:carte", "bouton encadré à 18", "c.verre(x, y, w, h, 19, accent, false, 0.80);",
     "c.verre(x, y, w, h, 18, accent, false, 0.80);"),
    # Quartz : diffusion du pont.
    ("quartz.rs", "paquet:titre", "diffusion en qualité 4", "const INTERPOLATION_HAUTE: i32 = 3;",
     "const INTERPOLATION_HAUTE: i32 = 4;"),
]

copie = dest / "copie"
copie.mkdir()
for nom in subprocess.run(["git", "ls-files", "-co", "--exclude-standard"], cwd=racine, check=True,
                          capture_output=True, text=True).stdout.splitlines():
    (copie / nom).parent.mkdir(parents=True, exist_ok=True)
    subprocess.run(["cp", "-c", racine / nom, copie / nom], check=True)
for fichier, _, nom, avant, _ in FAUTES:
    places = (copie / MENU / fichier).read_text(encoding="utf-8").count(avant)
    assert places == 1, f"{nom} : {places} places"
subprocess.run(["cp", "-cR", cible, dest / "cible"], check=True)
env = os.environ | {"CARGO_TARGET_DIR": str(dest / "cible")}
# Le client fautif prend la place du client Rust dans les trois variantes.
for variante in "paquet", "partiel":
    subprocess.run(["cp", "-cR", dest / variante / "r.app", dest / variante / "f.app"], check=True)
(dest / "nu/f").mkdir()


def lanceur(variante, nom):
    return dest / (f"nu/{nom}/banc" if variante == "nu" else f"{variante}/{nom}.app/Contents/MacOS/banc")


def empreinte(programme, scenario):
    """Code de sortie et condensé du flux, lu dans un tube."""
    tube = dest / "tube"
    tube.unlink(missing_ok=True)
    os.mkfifo(tube)
    p = subprocess.Popen([programme, tube, GRAINE, TAILLE, scenario], stdout=subprocess.DEVNULL,
                         stderr=subprocess.DEVNULL)
    h = hashlib.sha256()
    with open(tube, "rb") as f:
        while bloc := f.read(1 << 22):
            h.update(bloc)
    return p.wait(), h.hexdigest()


attendus = {}


def attendu(cas):
    """Flux de l'original, produit une seule fois par cas."""
    if cas not in attendus:
        variante, scenario = cas.split(":")
        attendus[cas] = empreinte(lanceur(variante, "c"), scenario)
        assert attendus[cas][0] == 0, cas
    return attendus[cas]


def compiler():
    subprocess.run(["cargo", "rustc", "-q", "--release", "--locked", "-p", "ricochey-natif", "--example",
                    "menu_mac_a", "--", "-C", "link-arg=-mmacosx-version-min=15.0"], cwd=copie, env=env, check=True,
                   stderr=subprocess.PIPE)
    for variante in "paquet", "partiel", "nu":
        subprocess.run(["cp", "-c", dest / "cible/release/examples/menu_mac_a", lanceur(variante, "f")], check=True)


def differe(cas):
    variante, scenario = cas.split(":")
    return empreinte(lanceur(variante, "f"), scenario) != attendu(cas)


choix = os.environ.get("FAUTE", "")
essais = [f for f in FAUTES if re.search(choix, " ".join(f[:3]))]
compiler()
for cas in dict.fromkeys(f[1] for f in essais):
    assert not differe(cas), f"la copie saine doit donner le flux attendu : {cas}"
manquees = 0
for fichier, cas, nom, avant, apres in essais:
    source = copie / MENU / fichier
    sain = source.read_text(encoding="utf-8")
    source.write_text(sain.replace(avant, apres), encoding="utf-8")
    try:
        compiler()
    except subprocess.CalledProcessError as e:
        sys.exit(f"{nom} : ne compile pas\n{e.stderr.decode()}")
    vue = differe(cas)
    source.write_text(sain, encoding="utf-8")
    manquees += not vue
    print(f"faute « {Path(fichier).name} : {nom} » : {'détectée par ' + cas if vue else 'NON DÉTECTÉE'}", flush=True)
print(f"{len(essais) - manquees} fautes détectées sur {len(essais)}")
sys.exit(bool(manquees))
