#!/usr/bin/env python3
"""Fautes volontaires dans ricochey/src/decors, sur une copie temporaire.

Après env.sh. Paramètre : le dossier gardé par
« GARDER=dossier GRAINES=54 controles/comparer-maillages.sh », dont les
programmes d'origine servent de référence ; puis, si besoin, un mot du nom des
fautes à rejouer. Une faute est détectée si un des
flux diffère ou si le programme échoue.
"""
import os, pathlib, shutil, subprocess as sp, sys, tempfile

PORT, TEMOINS = pathlib.Path(__file__).resolve().parent.parent, pathlib.Path(sys.argv[1])
HOTES = ("mac", "win", "winqa")
# fichier, nom, texte, remplacement
FAUTES = [
    ("mod", "cube : ordre des coins", "[0, 1, 2, 0, 2, 3]", "[0, 2, 1, 0, 2, 3]"),
    ("mod", "pavé : normale du mauvais axe", "n[axe] = signe;", "n[u] = signe;"),
    ("arcade", "borne : creux de l'écran", "0.78 * y * y", "0.77 * y * y"),
    ("atelier", "bobine : jupe comptée depuis le dessus", "phase < 0.146", "phase <= 0.2"),
    ("atelier", "ruban : sinus et cosinus séparés", "let (s, c) = sinus_cosinus(t * TAU * 6.);", "let a = std::hint::black_box(t * TAU * 6.);\n        let (s, c) = (a.sin(), std::hint::black_box(a).cos());"),
    ("atelier", "allègement une distance trop tôt", "z_proche < 2200.", "z_proche < 2100."),
    ("bonus", "gélule : rayon non borné", "0.245 * max_std(0., u)", "0.245 * u"),
    ("bonus", "facettes sans demi-pas", "Pastille | Cristal) {\n        0.5", "Pastille) {\n        0.5"),
    ("bonus", "réduction en V43", "FACTEUR_V43: f32 = 0.82", "FACTEUR_V43: f32 = 0.83"),
    ("cockpit", "vis : tête inversée", "bords[2], bords[1]", "bords[1], bords[2]"),
    ("cockpit", "format haut non élargi", "aspect < 1.", "aspect < 0."),
    ("cockpit", "déport non borné", "-3.65 * echelle, 3.65 * echelle", "-3.65 * echelle, 3.66 * echelle"),
    ("galerie", "bord de visibilité exclu", "taille.z * 0.5 <= loin", "taille.z * 0.5 <= loin - 1."),
    ("galerie", "bassin : une méduse de trop", "i % 3 == 1", "i % 3 != 2"),
    ("galerie", "hachage : décalage", "x ^= x >> 15;", "x ^= x >> 16;"),
    ("galerie", "thème trop tôt", "index >= 16", "index >= 5"),
    ("navette", "dégénérés gardés à l'ovale", "if brut.dot(brut) < 1e-7 {", "if brut.dot(brut) < 0. {"),
    ("navette", "coque : bande métallique", "4 | 9 => Metal", "4 | 10 => Metal"),
    ("navette", "canopée : un montant en moins", "j == 0 || j == 4", "j == 0"),
    # La borne haute, 0,99, n'agit jamais : le test de prisme.rs le montre.
    ("prisme", "enveloppe : borne basse", "0., 0.99)", "-1., 0.99)"),
    ("prisme", "ordre des rameaux", "[-1., 0., 1.]", "[1., 0., -1.]"),
    ("relief", "poids de la troisième crête", "0.48)", "0.47)"),
    ("relief_porte", "cellules de 30 au lieu de 29", "let nx = ((x1 - x0) / 29.)", "let nx = ((x1 - x0) / 30.)"),
    ("relief_porte", "poids de jonction", "poids[k] = 0.62;", "poids[k] = 0.63;"),
    ("relief_solide", "arêtes coupées à 0,09", "> 0.08 * 0.08", "> 0.09 * 0.09"),
    ("relief", "face : sol pris pour le plafond", "2 * cote(1)", "-2 * cote(1)"),
    ("relief", "portée sans marge", "+ 52.", "+ 51."),
    ("serre", "Windows : deux tirages échangés", "let axe = pt(d.x, self.r.tirer(-0.75, 0.45), d.z);\n                let ecart = pt(\n                    self.r.tirer(-0.065, 0.065),", "let e = self.r.tirer(-0.065, 0.065);\n                let axe = pt(d.x, self.r.tirer(-0.75, 0.45), d.z);\n                let ecart = pt(\n                    e,"),
    ("serre", "Mac : un limbe en moins", "if i == 2 { 12 } else { 8 }", "if i == 2 { 11 } else { 8 }"),
    ("serre", "Mac : tangente à l'extrémité", "(i + 1).min(N - 1)", "(i + 1) % N"),
    ("serre", "nombre de modules arrondi", "(span / 380.) as i32", "(span / 380.).round() as i32"),
    ("serre", "fougères trop loin", "visible + 2650.", "visible + 2651."),
    ("serre", "norme sans mise à l'échelle ni ordre", "max_std(0.000001, hypot3(a.x, a.y, a.z))", "max_std(0.000001, hypot3(a.z, a.y, a.x))"),
    ("transe", "coins d'une ouverture droite", "max_std(x.abs(), y.abs())", "max_std(x.abs(), y.abs() * 0.999)"),
    ("transe", "sinus et cosinus séparés", "let (sin, cos) = sinus_cosinus(t);\n        let (x, y)", "let (sin, cos) = (std::hint::black_box(t).sin(), std::hint::black_box(t).cos());\n        let (x, y)"),
    ("transe", "fondu lointain", "3650.", "3600."),
    ("vitrail", "raccord de section oublié", "self.base -= self.span;", ""),
    ("vitrail", "dernière porte gardée", "z < c.z", "z > c.z"),
    ("vitrail", "vision d'un genre", "| RealiteRouge => Famille::Pyramide", "=> Famille::Pyramide,\n        RealiteRouge => Famille::Piliers"),
    # Seuils exacts : seule la partie « limites » du banc les atteint.
    ("transe", "seuil : porte à 4700 refusée", "avant > 4700.", "avant >= 4700."),
    ("serre", "seuil : fougère à 2650 gardée", "z < visible + 2650.", "z <= visible + 2650."),
    ("relief", "train raccourci à 300", "train: 368.,", "train: 300.,"),
    ("relief", "seuil : bloc de 180 soulevé", "taille.0[2] <= 180.", "taille.0[2] < 180."),
    ("vitrail", "seuil : sas à 260 refusé", "z - oeil_z < 260.", "z - oeil_z <= 260."),
    ("vitrail", "seuil : dernier de deux sas égaux", "z < c.z", "z <= c.z"),
    ("galerie", "seuil : petite méduse à 3600", "z - 240. < proche + 3600.", "z - 240. <= proche + 3600."),
    ("atelier", "seuil : 0,72 pixel inclus", "< 0.72", "<= 0.72"),
]
FILE = ["lourd"] if shutil.which("lourd") else []

with tempfile.TemporaryDirectory(prefix="fautes-") as d:
    d = pathlib.Path(d)
    shutil.copytree(PORT, d / "rust", ignore=shutil.ignore_patterns(".git", "target"))
    # Copie APFS du dossier de compilation : les dépendances n'y sont pas refaites.
    cible = pathlib.Path(os.environ.get("CARGO_TARGET_DIR", PORT / "target"))
    sp.run(["cp", "-cR", cible, d / "cible"], check=True)
    env = {**os.environ, "CARGO_TARGET_DIR": str(d / "cible")}
    reference = {h: sp.run([TEMOINS / h, "54"], stdout=sp.PIPE, stderr=sp.DEVNULL, check=True).stdout for h in HOTES}

    def differe():
        r = sp.run([*FILE, "cargo", "build", "-q", "--release", "--locked", "-p", "ricochey", "--example", "maillages_c1"],
                   cwd=d / "rust", env=env, stderr=sp.PIPE, text=True)
        assert r.returncode == 0, r.stderr
        ecarts = []
        for h in HOTES:
            r = sp.run([d / "cible/release/examples/maillages_c1", h, "54"], stdout=sp.PIPE, stderr=sp.DEVNULL)
            if r.returncode or r.stdout != reference[h]:
                ecarts.append(h)
        return ecarts

    assert differe() == [], "la copie intacte doit être identique"
    print("copie intacte : identique", flush=True)
    choix = [f for f in FAUTES if len(sys.argv) < 3 or sys.argv[2] in f[1]]
    manquees = 0
    for fichier, nom, avant, apres in choix:
        cible = d / f"rust/ricochey/src/decors/{fichier}.rs"
        intact = cible.read_text()
        assert intact.count(avant) == 1, (nom, intact.count(avant))
        cible.write_text(intact.replace(avant, apres))
        ecarts = differe()
        manquees += not ecarts
        print(f"{fichier} : {nom} : {'détectée (' + ', '.join(ecarts) + ')' if ecarts else 'NON DÉTECTÉE'}", flush=True)
        cible.write_text(intact)
    print(f"{len(choix) - manquees} fautes détectées sur {len(choix)}")
sys.exit(manquees != 0)
