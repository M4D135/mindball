#!/usr/bin/env python3
"""Fautes volontaires dans l'application Mac : chacune doit changer les
commandes Metal, les pixels, le journal de la fenêtre, le son ou les
sauvegardes d'un scénario.

Appelé par comparer-hote-mac.sh avec FAUTES=1, qui joue d'abord l'original.
Tout se passe dans une copie temporaire de l'espace Cargo. FAUTE, une
expression rationnelle, en choisit une partie. « --liste » donne les scénarios
nécessaires.
"""
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile

# Module, scénario, nom, texte sain, texte fautif.
FAUTES = [
    ("etats", "menus", "réglage non enregistré", "        if reglage {\n", "        if reglage && c.action != A::Palette {\n"),
    ("etats", "recoins", "clic muet", "self.systeme.son_interface(signal::CLIC);", ""),
    ("etats", "voyage", "aide sans retour en pause", "e.aide_en_pause = e.ecran == Ecran::Pause;", "e.aide_en_pause = false;"),
    ("etats", "termine", "reprise au dernier sas après l'abandon", "e.sas_voyage_v3 = lecture.section();", "e.sas_voyage_v3 = -1;"),
    ("etats", "voyage", "défaite rejouée comme une victoire", "if e.ecran == Ecran::Fin {", "if e.ecran == Ecran::Victoire {"),
    ("etats", "ancien", "échec d'écriture oublié", "echec.store(true, Ordering::SeqCst);", ""),
    ("etats", "ancien", "croisière perdue à la reprise", "croisiere_rapide(long && rapide)", "croisiere_rapide(false)"),
    ("etats", "ancien", "point écrit au départ d'une reprise", "if long && reprise.is_none() && neuf {", "if long && !neuf {"),
    ("etats", "arrivee", "refus pris pour un accord", "if !accepte || self", "if false || self"),
    ("etats", "termine", "ancien Voyage terminé proposé", "point.filter(|r| !ricochey::depot::terminee(r))", "point"),
    ("etats", "infini", "record sans la section franchie", "records.terminer_stage(mode, self.dernier_stage_profil.get(), score)", "false"),
    ("etats", "recoins", "fermeture sans score", "if self.partie_profil.get() {\n            self.terminer_partie(false);", "if false {\n            self.terminer_partie(false);"),
    ("etats", "fenetre", "orientation du plein écran oubliée", "self.orientation_apres_plein_ecran.set(Some(portrait));", ""),
    ("etats", "fenetre", "gabarit changé en vol", "!super::format::fige_monde(e.ecran >= Ecran::Jeu, e.aide_en_pause)", "true"),
    ("etats", "abimes", "profil illisible écrasé", ".filter(|p| !p.corrompu())", ""),
    ("etats", "disque", "avis de sauvegarde manquant", "if !p.sauver_v3(point) {", "if !p.sauver_v3(point) && false {"),
    ("etats", "termine", "refus sans avis", "self.relire_capsules();\n        self.changer(|e| e.voyage_non_sauve = true);", "self.relire_capsules();"),
    ("etats", "recoins", "musique coupée encore jouée", "si(e.musique_active, r.musique)", "r.musique"),
    ("etats", "recoins", "effets coupés encore joués", "si(e.son_actif, r.effets)", "r.effets"),
    ("entrees", "menus", "tabulation arrière en avant", "if t.majuscule { -1 } else { 1 }", "1"),
    ("entrees", "menus", "raccourci de macOS avalé", "if t.raccourci || self.systeme.feuille() {", "if self.systeme.feuille() {"),
    ("entrees", "arrivee", "clavier actif sous la boîte", "if t.raccourci || self.systeme.feuille() {", "if t.raccourci {"),
    ("entrees", "demo", "souris qui quitte la démonstration", "if !self.presentation() && !self.geste_attract() {\n            self.poser_souris", "if !self.geste_attract() {\n            self.poser_souris"),
    ("entrees", "recoins", "touche de sortie encore active", "if t.repetee && self.touche_demo.get() == Some(t.code) {", "if false {"),
    ("entrees", "manette", "zone morte absente", "if v > 0.05 {", "if v > 0. {"),
    ("entrees", "manette", "répétition du stick", "max_std(brut.x.abs(), brut.y.abs()) > 0.40", "max_std(brut.x.abs(), brut.y.abs()) > 0.54"),
    ("entrees", "manette", "bouton tenu qui fait avancer", "p.avance || (p.a && !pad.retenir_a)", "p.avance || p.a"),
    ("entrees", "manette", "branchement pris pour un geste", "!branchement && s.fenetre_active()", "s.fenetre_active()"),
    ("entrees", "manette", "stick non lissé", "pad.lisse.suivre(pad.brut.courbe(), 1. / 120.)", "pad.brut.courbe()"),
    ("entrees", "fleches", "souris décalée d'un demi-point", "x / max_std(1., largeur)", "(x + 0.5) / max_std(1., largeur)"),
    ("entrees", "fleches", "deux flèches contraires", "sens(k.droite, k.gauche)", "sens(k.droite, false)"),
    ("etats", "ancien_fin", "victoire non enregistrée", "if victoire && self.partie.borrow().voyage_long() {", "if false {"),
    ("dessin", "fleches", "rattrapage sans plafond", "const RATTRAPAGE: f64 = 0.1;", "const RATTRAPAGE: f64 = 1.;"),
    ("dessin", "voyage", "point de sas non écrit", "if long && !victoire && stage != avant.0 {", "if false {"),
    ("dessin", "recoins", "effets figés au bilan", "self.effets.borrow_mut().avancer(dt as f32, e.confort);", ""),
    ("dessin", "recoins", "atelier musical ignoré", "if en_vol && atelier >= 0 {", "if false && atelier >= 0 {"),
    ("dessin", "demo", "vaisseau montré en plein écran", "let confort = e.confort || self.bascule_plein_ecran.get();", "let confort = e.confort;"),
    ("dessin", "demo", "présentation sans fin", "tick >= i64::from(120 * SECONDES_PRESENTATION)", "tick >= i64::from(125 * SECONDES_PRESENTATION)"),
    ("dessin", "recoins", "transparence jamais relue", "images < 2 || images.is_multiple_of(60)", "images < 2"),
    ("dessin", "recoins", "clavier gardé en arrière-plan", "if !self.systeme.fenetre_active() {", "if false {"),
    ("dessin", "son", "musique en pause", "if e.ecran == Ecran::Pause {", "if false {"),
    ("format", "fenetre", "paysage non restauré", "if !portrait && !large.vide()", "if false && !large.vide()"),
    ("format", "fenetre", "marge de l'écran", "visible.hauteur - 20.", "visible.hauteur - 21."),
    ("format", "fenetre", "taille minimale", "[320., 410.]", "[320., 400.]"),
    ("fenetre", "menus", "suivi de souris hors fenêtre active", "1 << 1 | 1 << 9 | 1 << 5", "1 << 1 | 1 << 9 | 1 << 6"),
    ("fenetre", "menus", "touche inconnue avalée", "msg_send![super(self), keyDown: e]", "{ let _ = e; }"),
    ("fenetre", "arrivee", "boutons échangés", "for (titre, touche) in d.boutons {", "for (titre, touche) in d.boutons.into_iter().rev() {"),
]
choix = re.compile(os.environ.get("FAUTE", ""))
essais = [f for f in FAUTES if choix.search(f[2]) or choix.search(f[0])]
scenarios = list(dict.fromkeys(f[1] for f in essais))
if sys.argv[1:] == ["--liste"]:
    print(*scenarios)
    sys.exit()

racine = pathlib.Path(__file__).resolve().parent.parent
temporaire = pathlib.Path(tempfile.mkdtemp(prefix="fautes-hote-mac."))
copie = temporaire / "rust"
subprocess.run(["cp", "-cR", racine, copie], check=True)
cible = pathlib.Path(os.environ.get("CARGO_TARGET_DIR", racine / "target"))
env = os.environ | {"CARGO_TARGET_DIR": str(temporaire / "cible")}
subprocess.run(["cp", "-cR", cible, temporaire / "cible"], check=True)
binaire = temporaire / "cible/release/ricochey-mac"


def compiler():
    subprocess.run(["lourd", "cargo", "build", "-q", "--release", "--offline", "-p", "ricochey-natif", "--bin", "ricochey-mac"],
                   cwd=copie, env=env, check=True, stderr=subprocess.PIPE)


def differe(scenario):
    r = subprocess.run(["bash", racine / "controles/comparer-hote-mac.sh"], capture_output=True, text=True,
                       env=os.environ | {"REJOUER": scenario, "RUST_HOTE": str(binaire), "FAUTES": ""})
    return r.returncode != 0, (r.stdout + r.stderr).strip()[-600:]


manquees = 0
try:
    for m, _, nom, avant, _ in essais:
        n = (copie / f"ricochey-natif/src/hote_mac/{m}.rs").read_text(encoding="utf-8").count(avant)
        assert n == 1, f"{m}, {nom} : {n} fois dans la source"
    compiler()
    for s in scenarios:
        ecart, texte = differe(s)
        assert not ecart, f"la copie saine doit jouer comme l'original : {s}\n{texte}"
    for module, scenario, nom, avant, apres in essais:
        source = copie / f"ricochey-natif/src/hote_mac/{module}.rs"
        sain = source.read_text(encoding="utf-8")
        source.write_text(sain.replace(avant, apres), encoding="utf-8")
        try:
            compiler()
        except subprocess.CalledProcessError as e:
            sys.exit(f"{nom} : ne compile pas\n{e.stderr.decode()}")
        vue, _ = differe(scenario)
        source.write_text(sain, encoding="utf-8")
        manquees += not vue
        print(f"faute « {module} : {nom} » : {'détectée par ' + scenario if vue else 'NON DÉTECTÉE'}", flush=True)
finally:
    shutil.rmtree(temporaire, ignore_errors=True)
print(f"{len(essais) - manquees} fautes détectées sur {len(essais)}")
sys.exit(bool(manquees))
