#!/usr/bin/env python3
"""Fautes volontaires dans le moteur de rendu Mac : chacune doit changer les
commandes Metal, les textures, les pixels ou les captures.

Appelé par comparer-rendu-mac.sh avec FAUTES=1, qui relève d'abord le client
d'origine pour chaque essai nommé ici. Tout se passe dans une copie temporaire
de l'espace Cargo. FAUTE, une expression rationnelle, en choisit une partie.
« --essais » liste les essais nécessaires.
"""
import os
import re
import subprocess
import sys
from pathlib import Path

racine = Path(__file__).resolve().parent.parent
cible = Path(os.environ.get("CARGO_TARGET_DIR", racine / "target"))

# fichier de ricochey-natif/src/rendu_mac, essai où la faute doit se voir, nom,
# texte d'origine, texte fautif.
FAUTES = [
    # Ordre et choix des tracés.
    ("passes", "campagne", "fondus du plus proche au plus lointain", "fond(x) > fond(y)", "fond(x) < fond(y)"),
    ("passes", "vol", "cadre de la raquette reflété au sol",
     "(m == Surface::Sol as i32 || m == Surface::Cadre as i32)", "(m == Surface::Sol as i32)"),
    ("passes", "vol", "portes sans leur variante de matière",
     "(Surface::Paroi as i32..=Surface::Porte as i32)", "(Surface::Paroi as i32..=Surface::Sol as i32)"),
    ("passes", "oeil", "peau de capsule du mauvais côté", "if c[0] < 0. { -1 } else { 1 }", "if c[0] < 0. { 1 } else { -1 }"),
    ("passes", "campagne-courte", "paroi jamais découpée par l'onde", "zone.fin - zone.debut > 0.01", "zone.fin - zone.debut > 1e9"),
    ("passes", "campagne-sans", "relief gardé malgré le réglage", "if o.relief && paroi {", "if paroi {"),
    ("passes", "vol-sans", "cockpit toujours éclairé",
     "if o.eclairage_cockpit { 1. } else { 0. }", "if o.eclairage_cockpit { 1. } else { 1. }"),
    ("passes", "demo", "lacet et tangage de la navette échangés", "n.lacet, n.tangage]), plan]", "n.tangage, n.lacet]), plan]"),
    ("passes", "conte-16", "sas du plus lointain au plus proche",
     "a.0 < b.0 || (!(b.0 < a.0) && a.1 < b.1)", "a.0 > b.0 || (!(b.0 > a.0) && a.1 > b.1)"),
    ("passes", "fractal-12", "veines trop près des sas", ".abs() < 205.)", ".abs() < 5.)"),
    ("passes", "fractal-12", "veines tous les 700", "const DISTANCE: f32 = 720.;", "const DISTANCE: f32 = 700.;"),
    # Constantes des nuanceurs.
    ("passes", "vol", "miroir du sol trop haut", "scene.vue.monde.0[1] - 3.5", "scene.vue.monde.0[1] - 3."),
    ("passes", "oeil", "âge de la vision oublié", "                age_vision,\n", "                0.,\n"),
    ("passes", "conte", "relief de la vision sans son motif", "(effets.motif as i32 + variante) as f32", "variante as f32"),
    ("passes", "oeil-sans", "teinte du volume gardée", "volume.dose.0[2] += 4.;", "volume.dose.0[2] += 0.;"),
    ("passes", "oeil-sans", "glyphes gardés", "if glyphes { dose_capsule } else { 0. }", "dose_capsule"),
    ("passes", "vol-confort", "grain du Confort", "if confort { 0.04 } else { 0.06 }", "if confort { 0.06 } else { 0.06 }"),
    ("passes", "vitrail-colle", "optique forte de la colle", "GenreBonus::Colle => 8.,", "GenreBonus::Colle => 9.,"),
    ("passes", "vitrail-jumelle", "seconde raquette sur la première",
     "cadres[1] = projeter(jumelle);", "cadres[1] = projeter(vol.raquette);"),
    ("passes", "vision-virage", "raquettes jamais pliées dans le virage",
     "if ricochey_optique_actif(vue, z + EPAISSEUR_RAQUETTE * 0.5) {", "if false && ricochey_optique_actif(vue, z) {"),
    ("passes", "vision-virage", "demi-épaisseur oubliée dans le virage",
     "                        z,\n                        EPAISSEUR_RAQUETTE * 0.5,", "                        z,\n                        0.,"),
    ("passes", "vision-reacteur", "prismes du réacteur cherchés dans la section jouée",
     "appui(objets(), trous, oeil, vol.portee)", "appui(objets(), trous, oeil, 0.)"),
    ("passes", "manette", "rayon du verre sur le grand côté", "p.rayon * min_std(sx, sy)", "p.rayon * max_std(sx, sy)"),
    ("passes", "chrome", "exposition du premier secteur", "        0.34\n", "        0.35\n"),
    # Passes et cibles.
    ("moteur", "vol", "fond du miroir", "red: 0.013,", "red: 0.014,"),
    ("moteur", "vol", "découpe du miroir une ligne plus bas", "let limite = rh / 2 - 3;", "let limite = rh / 2 - 2;"),
    ("moteur", "campagne", "maillage de porte jamais refait", "if !g.meme(p) {", "if g.tampon.is_none() {"),
    ("moteur", "vol", "halo à demi-taille", "((w / 4).max(1), (h / 4).max(1))", "((w / 2).max(1), (h / 2).max(1))"),
    ("moteur", "vol", "reflet sans niveaux réduits", "            enc.generateMipmapsForTexture(&reflet);\n", ""),
    ("moteur", "clavier", "lignes de capture alignées sur 64", "(taille.0 * 4 + 255) & !255", "(taille.0 * 4 + 63) & !63"),
    ("moteur", "campagne", "cartes de la section suivante jamais prises", "usize::from(secteur != 0)", "usize::from(secteur > 1)"),
    # Fautes du contrôle : fenêtre redimensionnée et bords du virage.
    ("moteur", "tailles", "découpe du miroir même sur une cible minuscule", "if rh >= 8 {", "if rh >= 6 {"),
    ("moteur", "tailles", "reflet gardé quand la hauteur change",
     ".is_some_and(|t| (t.width(), t.height()) == (rw, rh))", ".is_some_and(|t| t.width() == rw)"),
    ("moteur", "tailles", "halo nul sous quatre pixels de large", "((w / 4).max(1), (h / 4).max(1))", "((w / 4).max(2), (h / 4).max(1))"),
    ("passes", "tailles-pause", "dialogue carré pris pour un portrait", "let portrait = hauteur > largeur;",
     "let portrait = hauteur >= largeur;"),
    ("passes", "vision-sortie", "optique forte de la brume", "GenreBonus::Brouillard => 16.,", "GenreBonus::Brouillard => 8.,"),
    ("passes", "fractal-24-longue", "épaisseur du sas oubliée par l'optique", "                porte.epaisseur,\n", "                0.,\n"),
    ("passes", "vitrail-multi", "une seule bille protégée", "if o.masques_multiples { BILLES } else { 1 }", "1"),
    # Rythme du décor.
    ("mod", "campagne-rythme", "tempo lissé plus vite", "if vibre { 1. } else { 0. }, 8.);", "if vibre { 1. } else { 0. }, 9.);"),
    ("mod", "campagne-rythme", "basses suivies sans musique audible",
     "if vibre { phase.basses } else { 0. }, 22.);", "phase.basses, 22.);"),
    ("mod", "campagne-rythme", "phase gardée quand la musique se tait",
     "        if vibre {\n            self.temps = phase.temps;", "        if en_musique {\n            self.temps = phase.temps;"),
    # Lecture de la partie.
    ("mod", "partie", "réacteur cherché au chapitre 4", "const REACTEUR: i32 = 5;", "const REACTEUR: i32 = 4;"),
    ("mod", "partie", "thème clair pris pour sombre", 'sombre: lumiere == "dark",', 'sombre: lumiere == "bright",'),
    ("mod", "partie", "seconde raquette toujours lue",
     "jumelle: e.twin_active.then(|| e.twin_paddle.into()),", "jumelle: Some(e.twin_paddle.into()),"),
    ("mod", "partie", "longueur de la section suivante",
     "portee: section.longueur,", "portee: p.suivante().map_or(0., |s| s.longueur),"),
    ("mod", "partie", "temps de jeu en pas", "temps: p.temps(),", "temps: e.tick as f32,"),
    # Chargement.
    ("ressources", "vol", "normales lues en sRGB", '.charger(&chemin, genre == "BC")', '.charger(&chemin, genre == "N")'),
    ("ressources", "vol", "masque ORME sans niveaux réduits",
     "if !remplir(&orme, &pixels, Self::COTE * 4) || !niveaux(file, &orme) {", "if !remplir(&orme, &pixels, Self::COTE * 4) {"),
    ("ressources", "vol", "environnement sans niveaux réduits",
     "if !remplir(&t, &pixels[8..], w * 8) || !niveaux(file, &t) {", "if !remplir(&t, &pixels[8..], w * 8) {"),
    ("ressources", "chrome", "bobine lointaine détaillée",
     "BobineAtelierLoin => atelier::bobine(true),", "BobineAtelierLoin => atelier::bobine(false),"),
    ("ressources", "chrome", "mélange additif", "c.setDestinationRGBBlendFactor(MTLBlendFactor::OneMinusSourceAlpha);",
     "c.setDestinationRGBBlendFactor(MTLBlendFactor::One);"),
    ("ressources", "chrome", "profondeur inférieure ou égale",
     "d.setDepthCompareFunction(MTLCompareFunction::Less);", "d.setDepthCompareFunction(MTLCompareFunction::LessEqual);"),
    ("ressources", "chrome", "arches du conte échangées", "[arche(false)?, arche(true)?]", "[arche(true)?, arche(false)?]"),
    ("ressources", "chrome", "variante du sol pour la paroi",
     'paire(false, "surface", true, 1)?,', 'paire(false, "surface", true, 0)?,'),
    ("image", "chrome", "capture avec transparence", "const BGRX: u32 = (2 << 12) | 6;", "const BGRX: u32 = (2 << 12) | 2;"),
]

choix = os.environ.get("FAUTE", "")
essais = [f for f in FAUTES if re.search(choix, " ".join(f[:3]))]
if sys.argv[1:] == ["--essais"]:
    print(" ".join(dict.fromkeys(f[1] for f in essais)))
    sys.exit(0)

dest = Path(sys.argv[1])
copie = dest / "copie"
copie.mkdir()
for nom in subprocess.run(["git", "ls-files", "-co", "--exclude-standard"], cwd=racine, check=True,
                          capture_output=True, text=True).stdout.splitlines():
    (copie / nom).parent.mkdir(parents=True, exist_ok=True)
    subprocess.run(["cp", "-c", racine / nom, copie / nom], check=True)
for module, _, nom, avant, _ in FAUTES:
    places = (copie / f"ricochey-natif/src/rendu_mac/{module}.rs").read_text(encoding="utf-8").count(avant)
    assert places == 1, f"{nom} : {places} places"
subprocess.run(["cp", "-cR", cible, dest / "cible"], check=True)
env = os.environ | {"CARGO_TARGET_DIR": str(dest / "cible")}
binaire = dest / "cible/release/examples/rendu_mac_c1"
binaire_vol = dest / "cible/release/examples/vol_c1"


def compiler(essai):
    """Seul l'exemple de l'essai est refait."""
    exemple = ["--features", "essais", "--example", "vol_c1"] if essai == "partie" else ["--example", "rendu_mac_c1"]
    subprocess.run(["lourd", "cargo", "build", "-q", "--release", "--offline", "-p", "ricochey-natif", *exemple],
                   cwd=copie, env=env, check=True, stderr=subprocess.PIPE)


def differe(essai):
    """Rejoue le relevé d'origine de l'essai avec le moteur de la copie."""
    r = subprocess.run(["bash", racine / "controles/comparer-rendu-mac.sh"], capture_output=True, text=True,
                       env=os.environ | {"REJOUER": essai, "RUST_BANC": str(binaire), "RUST_VOL": str(binaire_vol)})
    global ecart
    ecart = (r.stdout + r.stderr).strip()[-600:]
    return r.returncode != 0


ecart = ""
for essai in dict.fromkeys(f[1] for f in essais):
    compiler(essai)
    assert not differe(essai), f"la copie saine doit rendre comme l'original : {essai}\n{ecart}"
manquees = 0
for module, essai, nom, avant, apres in essais:
    source = copie / f"ricochey-natif/src/rendu_mac/{module}.rs"
    sain = source.read_text(encoding="utf-8")
    source.write_text(sain.replace(avant, apres), encoding="utf-8")
    try:
        compiler(essai)
    except subprocess.CalledProcessError as e:
        sys.exit(f"{nom} : ne compile pas\n{e.stderr.decode()}")
    vue = differe(essai)
    source.write_text(sain, encoding="utf-8")
    manquees += not vue
    print(f"faute « {module} : {nom} » : {'détectée par ' + essai if vue else 'NON DÉTECTÉE'}", flush=True)
print(f"{len(essais) - manquees} fautes détectées sur {len(essais)}")
sys.exit(bool(manquees))
