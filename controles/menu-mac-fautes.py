#!/usr/bin/env python3
"""Fautes volontaires dans les menus Mac : chacune doit changer le flux.

Appelé par comparer-menu-mac.sh avec FAUTES=1, qui fournit le témoin installé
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

# Quatre fautes essayées ne changent aucune sortie, parce que l'original n'emploie
# jamais la valeur touchée. Elles ne sont pas dans la liste :
# - rayon du verre borné à 0,5 fois sa largeur au lieu de 0,49 : aucun verre de
#   l'interface n'est plus haut que large au point que ce terme l'emporte ;
# - chiffres du bilan sur 0,9 au lieu de 0,88 : avec sept chiffres au plus, la
#   hauteur fixe l'emporte toujours ;
# - bandes du fond du cockpit à 0,2 et 0,92 au lieu de 0,202 et 0,915 : la coque
#   s'arrête à 0,19 de la largeur et commence à 0,93 de la hauteur.
# fichier, variante et scénario où la faute doit se voir, nom, texte d'origine, texte fautif.
FAUTES = [
    # Toile et tracés communs.
    ("toile.rs", "paquet:outils", "pente du noir sRGB", "c * 12.92\n", "c * 12.9\n"),
    ("toile.rs", "paquet:outils", "seuil du noir sRGB", "if c <= 0.003_130_8 {", "if c < 0.003_130_8 {"),
    ("toile.rs", "paquet:options", "rayon du verre à la moitié de sa hauteur", "r.taille.hauteur * 0.49,",
     "r.taille.hauteur * 0.5,"),
    ("toile.rs", "paquet:options", "verre sans son retrait", "r.retrait(0.6, 0.6)", "r.retrait(0.5, 0.5)"),
    ("toile.rs", "paquet:options", "reflet du verre plus haut", "r.taille.hauteur * 0.18,", "r.taille.hauteur * 0.19,"),
    ("toile.rs", "paquet:vol", "dégradé croisé à égalité",
     "            > (teinte(ca) - teinte(cd)).abs()", "            >= (teinte(ca) - teinte(cd)).abs()"),
    ("toile.rs", "paquet:titre", "corps du texte", "taille * self.k * 1.16", "taille * self.k * 1.15"),
    ("toile.rs", "paquet:options", "plus petite police", "borner(taille.round() as i64 as i32, 5, 256)",
     "borner(taille.round() as i64 as i32, 6, 256)"),
    ("toile.rs", "paquet:carte", "bandes du fond de la carte", "let p = i as f32 / 23.;", "let p = i as f32 / 24.;"),
    ("toile.rs", "paquet:toiles", "toile jamais effacée", "} else if !remplace_tout && let", "} else if remplace_tout && let"),
    ("toile.rs", "paquet:toiles", "deux textures au lieu de trois",
     "self.tour as usize % self.textures.len()", "self.tour as usize % 2"),
    ("quartz.rs", "paquet:vol", "grain en incrustation", "const FUSION_LUMIERE_DOUCE: i32 = 8;",
     "const FUSION_LUMIERE_DOUCE: i32 = 3;"),
    ("quartz.rs", "paquet:vol", "fond du cockpit interpolé", "const SANS_INTERPOLATION: i32 = 1;",
     "const SANS_INTERPOLATION: i32 = 0;"),
    ("verre.rs", "paquet:voyage", "rayon du dialogue", "rayon: if portrait { 25. } else { 29. },",
     "rayon: if portrait { 25. } else { 28. },"),
    # Cockpit et pièces.
    ("cockpit.rs", "paquet:vol", "grain du métal", "fil + fil_long + v / 3", "fil + fil_long + v / 2"),
    ("cockpit.rs", "paquet:vol", "fil long du métal", "grain(x / 48, y)", "grain(x / 47, y)"),
    ("cockpit.rs", "paquet:vol", "bande latérale du fond", "(fw * 0.202).ceil()", "(fw * 0.18).ceil()"),
    ("cockpit.rs", "paquet:vol", "bande basse du fond", "(fh * 0.915).ceil()", "(fh * 0.935).ceil()"),
    ("cockpit.rs", "paquet:vol", "fond gardé sans plafond", "borner(n.round() as i64 as i32, 1, 4096)",
     "borner(n.round() as i64 as i32, 1, 8192)"),
    ("cockpit.rs", "paquet:vol", "vitesse tronquée", "(vol.vitesse + 0.5) as i32", "vol.vitesse as i32"),
    ("cockpit.rs", "paquet:vol", "premier segment de poussée", "if k > f / 16. {", "if k >= f / 16. {"),
    ("cockpit.rs", "paquet:vol", "seuils des barres de vitesse", "k > (j + 1) as f32 * 0.18", "k > j as f32 * 0.18"),
    ("pieces.rs", "paquet:vol", "segments du chiffre 6", "109, 125, 7,", "109, 124, 7,"),
    ("pieces.rs", "paquet:vol", "anneaux de la bille à l'envers", "for anneau in (1..=ANNEAUX).rev() {",
     "for anneau in 1..=ANNEAUX {"),
    # Pages.
    ("pages.rs", "paquet:titre", "zone de la démo", "        Action::Demonstration,\n", "        Action::Aide,\n"),
    ("pages.rs", "paquet:titre", "souffle des diodes", "(horloge.lire() * 1.25).sin()", "(horloge.lire() * 1.26).sin()"),
    ("pages.rs", "paquet:titre", "pose du pont centrée", "place.milieu_y() - ih_vue * 0.49,",
     "place.milieu_y() - ih_vue * 0.5,"),
    ("pages.rs", "paquet:titre", "Voyage illisible proposé", "!moderne || porte.principale != Route::Aucune", "true"),
    ("pages.rs", "paquet:titre", "numéro du sas de reprise", "imprimer(modele, &[&sas.wrapping_add(1).to_string()])",
     "imprimer(modele, &[&sas.to_string()])"),
    ("pages.rs", "paquet:carte", "section suivante après la dernière", "let prochain = min(termines, 49);",
     "let prochain = min(termines, 50);"),
    ("pages.rs", "paquet:carte", "serpentin de la carte", "let colonne = if rang % 2 == 1 {",
     "let colonne = if rang % 2 == 0 {"),
    ("pages.rs", "paquet:options", "pas des boutons de réglage", "max_std(mini, r.valeur.wrapping_sub(5)),",
     "max_std(mini, r.valeur.wrapping_sub(10)),"),
    ("pages.rs", "paquet:options", "glissière sans lecture du clic", "zones.ajouter(c.rect(sx, yy, sw, 33), r.action, -1);",
     "zones.ajouter(c.rect(sx, yy, sw, 33), r.action, 0);"),
    ("vol.rs", "paquet:vol", "hauteur des chiffres du score", "vue.choisir(149f32, 188.) / (0.88 * score.len() as f32),",
     "vue.choisir(149f32, 188.) / (0.9 * score.len() as f32),"),
    ("pages.rs", "paquet:vol", "record du défi du jour", "e.records[borner(e.mode, 0, 4) as usize];",
     "e.records[borner(e.mode, 0, 3) as usize];"),
    # Menu.
    ("mod.rs", "paquet:options", "bascule du Confort comme les autres", "i32::from(valeur == 0)", "valeur"),
    ("mod.rs", "paquet:options", "sensibilité tronquée", "(25. + t * 175.).round() as i32", "(25. + t * 175.).floor() as i32"),
    ("mod.rs", "paquet:voyage", "aide de la pause hors du clavier", "Ecran::Pause => c.action == A::Aide || dialogue,",
     "Ecran::Pause => dialogue,"),
    ("mod.rs", "paquet:titre", "Infini avant le nouveau Voyage", "Action::Infini => 2,", "Action::Infini => 0,"),
    ("mod.rs", "paquet:titre", "premier choix à l'envers", "let bout = if direction < 0 { n - 1 } else { 0 };",
     "let bout = if direction < 0 { 0 } else { n - 1 };"),
    ("mod.rs", "paquet:options", "cadre du clavier", "dedans.taille.hauteur * 0.32,", "dedans.taille.hauteur * 0.33,"),
    ("mod.rs", "paquet:vol", "porte heurtée sans alerte", "genre::TEMPS | genre::PORTE =>", "genre::TEMPS =>"),
    ("mod.rs", "paquet:vol", "rattrapage au bord ignoré", "ev.clutch || ev.aux == RATTRAPAGE", "ev.clutch"),
    ("mod.rs", "paquet:vol", "extinction du danger", "self.danger - dt / 0.30", "self.danger - dt / 0.31"),
    ("mod.rs", "paquet:vol", "rappel oublié sous l'aide en pause", "if !etat.aide_en_pause {", "if true {"),
    ("mod.rs", "paquet:options", "langue hors bornes", "etat.langue.clamp(0, 2)", "etat.langue.rem_euclid(3)"),
    ("mod.rs", "paquet:toiles", "taille nulle dessinée", "if largeur <= 0. || hauteur <= 0. {", "if largeur < 0. || hauteur < 0. {"),
    # Vol.
    ("vol.rs", "paquet:outils", "marge de la focale", "let x = 0.89 * aspect", "let x = 0.9 * aspect"),
    ("vol.rs", "paquet:vol", "marge du rappel devant la raquette", "(demi_d * sx + 1., demi_d * sy + 1.)",
     "(demi_d * sx, demi_d * sy)"),
    ("vol.rs", "paquet:voyage", "marge du rappel dans la courbe", "borner((ecart - 1.) / 8., 0., 1.)",
     "borner(ecart / 8., 0., 1.)"),
    ("vol.rs", "paquet:vol", "score lissé", "* 7. + 240.) * dt,", "* 7. + 200.) * dt,"),
    ("vol.rs", "paquet:vol", "conseil d'Infini en Voyage", "s.stage == 0 && etat.vol == Vol::Infini && s.tick < 530",
     "s.stage == 0 && etat.vol == Vol::Voyage && s.tick < 530"),
    ("vol.rs", "paquet:vol", "dix vies affichées", "let vies = min(s.lives, 9);", "let vies = min(s.lives, 10);"),
    ("vol.rs", "paquet:vol", "urgence du temps", "s.stage_time < 10.;", "s.stage_time < 9.;"),
    ("vol.rs", "paquet:voyage", "code du rappel de l'essaim", "50 + chapitre * 4 + valeur", "50 + chapitre * 4"),
    ("vol.rs", "paquet:voyage", "consigne de la cloison plus tard", "f64::from(profondeur_mur - 2600.)",
     "f64::from(profondeur_mur - 2599.)"),
    ("vol.rs", "paquet:voyage", "plaque basse à l'essaim", "(ancre && (chapitre == 0 || chapitre == 2))",
     "(ancre && chapitre == 0)"),
    ("vol.rs", "paquet:voyage", "œil du Voyage long", "z: s.travel - f64::from(focale),", "z: s.travel,"),
    # Consignes.
    ("../../../ricochey/src/consigne.rs", "paquet:outils", "entrée du rappel", "borner(age as f32 / 28., 0., 1.)",
     "borner(age as f32 / 29., 0., 1.)"),
    ("../../../ricochey/src/consigne.rs", "paquet:outils", "rappel relancé sans recul de l'horloge",
     "|| tick < self.vu {", "|| tick <= self.vu {"),
    ("../../../ricochey/src/consigne.rs", "paquet:outils", "sas du boss avant le duel",
     "        return if e.cibles < e.requis {\n            Phase::Duel", "        return if e.cibles <= e.requis {\n            Phase::Duel"),
    # Relecture : valeurs limites du scénario « limites » et échelle de la toile.
    ("cockpit.rs", "paquet:limites", "taille du fond sans troncature à 32 bits",
     "borner(n.round() as i64 as i32, 1, 4096);", "borner(n.round() as i64, 1, 4096) as i32;"),
    ("toile.rs", "paquet:limites", "police sans troncature à 32 bits",
     "borner(taille.round() as i64 as i32, 5, 256)", "borner(taille.round() as i64, 5, 256) as i32"),
    ("cockpit.rs", "paquet:limites", "fond gardé quand seule l'orientation change",
     "if lw != self.largeur || lh != self.hauteur || portrait != self.portrait {",
     "if lw != self.largeur || lh != self.hauteur {"),
    ("toile.rs", "paquet:toiles", "changement d'échelle seule ignoré", " || self.h != hauteur || e != self.echelle {",
     " || self.h != hauteur {"),
    ("vol.rs", "paquet:limites", "plus grand écart sans NaN", "grand = max_std(grand, x);",
     "grand = if grand.partial_cmp(&x).is_none() { x } else { max_std(grand, x) };"),
    ("mod.rs", "paquet:limites", "signal de coque sans plancher", "self.impact = max_std(0., self.impact - dt / 0.16);",
     "self.impact -= dt / 0.16;"),
    # Seul le client nu dessine le sas de repli.
    ("pages.rs", "nu:titre", "liserés du sas de repli", "let v = u + (1. - u) * 0.06;", "let v = u + (1. - u) * 0.07;"),
    ("quartz.rs", "partiel:titre", "build non textuel accepté",
     "if champ.is_null() || CFGetTypeID(champ) != CFStringGetTypeID() {", "if champ.is_null() {"),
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
                    "menu_mac_c1", "--", "-C", "link-arg=-mmacosx-version-min=15.0"], cwd=copie, env=env, check=True,
                   stderr=subprocess.PIPE)
    for variante in "paquet", "partiel", "nu":
        subprocess.run(["cp", "-c", dest / "cible/release/examples/menu_mac_c1", lanceur(variante, "f")], check=True)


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
