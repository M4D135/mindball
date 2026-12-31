#!/usr/bin/env python3
"""Fautes volontaires dans l'application Windows : chacune doit changer le flux.

Appelé par comparer-hote-win.sh avec FAUTES=1, qui fournit le témoin et les
ressources. Les fautes sont compilées ensemble, dans une copie temporaire de
l'espace Cargo ; la variable FAUTE_HOTE choisit celle qui agit. FAUTE, une
expression rationnelle, en choisit une partie.
"""
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

dest = Path(sys.argv[1])
GRAINE, TAILLE = sys.argv[2:4]
racine = Path(__file__).resolve().parent.parent
cible = Path(os.environ.get("CARGO_TARGET_DIR", racine / "target"))
choix = re.compile(os.environ.get("FAUTE", ""))

# fichier, scénario où la faute doit se voir, nom, expression ou suite
# d'instructions d'origine (une seule fois dans le fichier), texte fautif.
A, P, E, M = "application.rs", "procedure.rs", "entrees.rs", "mod.rs"
FAUTES = [
    (A, "gestes", "titre : sas principal d'une unité trop bas", "return p.reprise.section + 1;", "return p.reprise.section;"),
    (A, "seule", "titre : reprise proposée après la fin", "p.is_some_and(|p| !terminee(&p))", "p.is_some()"),
    (A, "gestes", "accueil : avertissement sans l'état illisible", "|| self.lecture_v3.get().etat == EtatV3::Invalide", "|| false"),
    (A, "gestes", "croix : reprise absente visitée", "if i != 2 || self.deux_routes()", "if i != 9 || self.deux_routes()"),
    (A, "gestes", "tabulation : reprise absente visitée", "if i != 1 || self.deux_routes()", "if i != 9 || self.deux_routes()"),
    (A, "raretes", "options : menu ouvert au bord haut", "((o.y + o.h) * l.sy()) as i32", "(o.y * l.sy()) as i32"),
    # Oublier « proteger » pendant l'attente ne change rien : toute suite d'une
    # attente relâche et protège déjà la manette.
    (A, "attentes", "manette : A sans effet pendant l'attente", "if g.nouveau_a {\n                self.action(REJOUER);\n            }\n            let mut pad", "let mut pad"),
    (A, "gestes", "manette : service perdu au tour suivant", "self.service_pad.set(self.service_pad.get() | g.service);", "self.service_pad.set(g.service);"),
    (A, "gestes", "menu : ligne Nouveau toujours active", "s.modifier_ligne(jouer, NOUVEAU, MF_BYCOMMAND | MF_STRING | etat, &autre);", "s.modifier_ligne(jouer, NOUVEAU, MF_BYCOMMAND | MF_STRING, &autre);"),
    (A, "essais", "sauvegarde : délai de contrôle oublié", "S::dormir(DELAI_CONTROLE);", "{}"),
    (A, "vols", "attente : fermeture après échec retenue", "if ordre == FERMER {\n                    return false;\n                }", "{}"),
    (A, "vols", "attente : fermeture oubliée pendant l'écriture", "} else if ordre == FERMER {\n                self.suite_v3.set(FERMER);\n            }", "}"),
    (A, "vols", "attente : erreur ancienne ignorée", "|| !self.file_occupee() && !self.file_en_erreur()", "|| !self.file_occupee()"),
    (A, "vols", "attente : capture gardée", "if self.systeme.capture() == self.fenetre.get() {\n            self.systeme.relacher_capture();\n        }", "{}"),
    (A, "essais", "attente : reprise dans une fenêtre réduite", "if (suite == REJOUER || suite == INFINI) && (w == 0 || h == 0) {\n            return;\n        }", "{}"),
    (A, "vols", "titre du vol : section comptée depuis zéro", 'nom += &format!("Section {}", e.stage + 1);', 'nom += &format!("Section {}", e.stage);'),
    (A, "vols", "titre du vol : bille à servir oubliée", 'nom += " · Lance la bille pour avancer";', '{}'),
    (A, "vols", "vol : prédécesseur du point en vol faux", "(f.proposer_en_vol(p, precedent), f.erreur())", "(f.proposer_en_vol(p, None), f.erreur())"),
    (A, "vols", "vol : échec de la file ignoré", "self.echec_v3.set(!retenu || erreur);", "self.echec_v3.set(!retenu);"),
    (A, "seule", "vol V1 : point proposé sans suivre", "self.point.set(Some(candidate));", "{}"),
    (A, "essais", "départ : graine d'essai ignorée", "graine = self.graine_essai();", "{}"),
    (A, "gestes", "départ : format de la fenêtre oublié", "neuf.fenetre(w.into(), h.into());", "{}"),
    (A, "gestes", "départ : croisière oubliée", "self.activer();\n        self.selection.set(quoi);", "self.activer();"),
    (A, "gestes", "retour : lecture du disque oubliée", "if self.route_produit {\n            self.lecture_v3.set(self.depot_v3.lire());\n            self.afficher_point();\n        }", "{}"),
    (A, "seule", "retour : tableau de bord gardé", "self.cockpit.borrow_mut().invalider();", "{}"),
    (A, "derives", "démo : croisière ignorée", "demarrer_presentation(1, rapide)", "demarrer_presentation(1, false)"),
    (A, "seule", "nouveau Voyage : confirmation du classique", "if p.bareme == 1 {", "if p.bareme == 2 {"),
    (A, "attentes", "bilan : reprise au lieu d'un nouveau départ", "(true, true) => Action::RecommencerCapsules,", "(true, true) => Action::ReprendreCapsules,"),
    (A, "derives", "musique : atelier ignoré", "if atelier >= 0 {", "if atelier > 99 {"),
    (A, "vols", "musique : polarité oubliée", "polarite: jeu.polarite(),", "polarite: 0,"),
    (A, "gestes", "stick : gain de la visée", "lisse.y as f32 * Stick::GAIN", "lisse.y as f32"),
    (A, "gestes", "service : clic répété à chaque pas", "lancers.iter().for_each(|l| l.set(false));", "self.lancer.set(false);"),
    (A, "attentes", "pas : changement de chapitre sans éclat", "effets.accent_arcade(GenreBonus::Bouclier);", "{}"),
    (A, "derives", "démo : réalisateur sans la dose", "effets.dose_capsule(confort) > 0.001;", "effets.dose_capsule(confort) > 2.;"),
    (A, "gestes", "son : cibles de l'ambiance hors du Voyage", "-1\n            };\n            let fini", "0\n            };\n            let fini"),
    (A, "gestes", "image : portrait non ajusté", "ajuster_portrait: jeu_normal,", "ajuster_portrait: false,"),
    (A, "gestes", "image : pulsation en pause", "&& !pause\n            && !confort", "&& !confort"),
    (A, "gestes", "image : tempo moins vif", "borner(ecoule * 8., 0., 1.)", "borner(ecoule * 7., 0., 1.)"),
    (A, "seule", "image : basses des glyphes muets", "if audio.audible { audio.basses } else { 0. }", "audio.basses"),
    (A, "seule", "image : optique gardée sous une capsule", "cadre.reflet.optique = V4::default();", "{}"),
    (A, "derives", "démo : vue extérieure jamais tentée", "&& effets.dose_capsule(false) <= 0.001", "&& effets.dose_capsule(false) < 0."),
    (A, "raretes", "vol sans fil : échec du disque ignoré", "self.depot_v3.sauver(&p, precedent.as_ref())", "{ self.depot_v3.sauver(&p, precedent.as_ref()); true }"),
    (A, "raretes", "confirmation : fichier changé entre-temps accepté", "v3 != confirme", "false"),
    (A, "raretes", "démo : obstacle ignoré", "jeu.obstruction_demo().is_some()", "false"),
    (A, "raretes", "turbo : choc de coque oublié", "jeu.choc_coque() <= 0.08", "true"),
    (P, "vols", "messages : fermeture non différée", "message == WM_CLOSE && self.differer_v3(FERMER)", "message == WM_CLOSE && self.differer_v3(9)"),
    (P, "raretes", "messages : R répété pendant l'attente", "wp == touche(b'R') && lp & REPETITION == 0", "wp == touche(b'R')"),
    (P, "essais", "messages : borne de taille oubliée", "s.etendre_suivi(lp, SUIVI_ESSAI);", "{}"),
    (P, "gestes", "souris : visée volée au stick par une dérive", "(x - avant_x).abs() > 4 ||", "(x - avant_x).abs() > 3 ||"),
    (P, "gestes", "souris : service gardé après la perte de capture", "self.lancer_clic.set(false);", "{}"),
    (P, "gestes", "souris : capture rendue trop tôt", "self.rendre_capture(f, self.clic.get());", "self.rendre_capture(f, false);"),
    (P, "gestes", "clavier : répétition prise pour un appui", "if enfoncee && premiere {\n                self.lancer.set(true);\n            }", "if enfoncee {\n                self.lancer.set(true);\n            }"),
    (P, "gestes", "peinture : contexte perdu", "gdi.delete_dc(memoire);", "{}"),
    (P, "essais", "version : troisième nombre faux", 'format!("{majeure}.{mineure}.{}", mot_haut(basse))', 'format!("{majeure}.{mineure}.{}", mot_bas(basse))'),
    (E, "gestes", "manette : zone morte", "((x.abs() - 0.05) / 0.95).copysign(x)", "x"),
    (E, "gestes", "manette : négatifs divisés par 32767", "if v < 0 { 32768. } else { 32767. }", "32767."),
    (E, "seule", "manette : direction relâchée entre deux seuils", "d = self.derniere_direction;", "{}"),
    (E, "gestes", "manette : sonde sans délai", "self.sonder = s.tic().wrapping_add(125);", "self.sonder = s.tic();"),
    (E, "gestes", "manette : gâchette à 127", "p.gachette_droite >= 128", "p.gachette_droite >= 127"),
    (E, "vols", "cadence : reste perdu", "self.attente -= Self::PAS;", "self.attente = 0.;"),
    (E, "gestes", "cadence : rattrapage sans borne", "min_std(0.10, self.attente + max_std(0., secondes))", "self.attente + max_std(0., secondes)"),
    (M, "gestes", "boucle : titre à chaque image", "if maintenant - titre >= 200_000_000 {", "if maintenant - titre >= 1 {"),
    (M, "vols", "boucle : attente rattrapée en jeu", "// Le temps passé sur le disque ne se rattrape jamais en jeu.\n            cadence.reinitialiser();\n            ancien = s.maintenant();", "cadence.reinitialiser();"),
    (M, "gestes", "boucle : attente longue avec une manette", "s.patienter(if manette.branchee() { 16 } else { 125 });", "s.patienter(125);"),
    (M, "gestes", "boucle : focus sans la réduction", "s.premier_plan() == f && !s.est_reduite(f)", "s.premier_plan() == f"),
    (M, "options", "options : essais incompatibles acceptés", "if (o.controle_reprise || o.essai_en_cours) && (o.endurance || o.courant()) {\n        return 2;\n    }", "{}"),
]

copie = dest / "copie"
source = copie / "ricochey-natif/src/hote_win"
fautes = [f for f in FAUTES if choix.search(f[2])]


def semer():
    """Une copie de l'espace où chaque faute attend son numéro."""
    subprocess.run(["rsync", "-a", "--exclude", ".git", "--exclude", "target", f"{racine}/", copie], check=True)
    for i, (fichier, _, nom, avant, apres) in enumerate(FAUTES):
        f = source / fichier
        t = f.read_text(encoding="utf-8")
        assert t.count(avant) == 1, f"{nom} : {t.count(avant)} fois dans {fichier}"
        f.write_text(t.replace(avant, melanger(i, avant, apres)), encoding="utf-8")
    m = source / M
    m.write_text(m.read_text(encoding="utf-8") + """
pub(crate) fn faute(i: usize) -> bool {
    static CHOIX: std::sync::OnceLock<usize> = std::sync::OnceLock::new();
    let lire = || std::env::var("FAUTE_HOTE").ok().and_then(|v| v.parse().ok());
    *CHOIX.get_or_init(|| lire().unwrap_or(usize::MAX)) == i
}
""", encoding="utf-8")


def melanger(i, avant, apres):
    si = f"crate::hote_win::faute({i})"
    # Un opérateur en tête ou en fin : la faute porte sur l'opérande.
    if avant.startswith("|| ") or avant.startswith("&& ") or avant.startswith("|| !"):
        op, corps = avant[:2], avant[3:]
        assert apres.startswith(op), avant
        return f"{op} (if {si} {{ {apres[3:]} }} else {{ {corps} }})"
    if avant.endswith("||"):
        return f"(if {si} {{ {apres[:-2]} }} else {{ {avant[:-2]} }}) ||"
    if m := re.fullmatch(r"(if )(.*?)( \{)", avant):  # condition seule
        a = re.fullmatch(r"(if )(.*?)( \{)", apres)
        return f"if (if {si} {{ {a[2]} }} else {{ {m[2]} }}) {{"
    if avant.startswith("if i != "):
        return f"if (if {si} {{ {apres[3:]} }} else {{ {avant[3:]} }})"
    if avant.endswith("let mut pad"):  # la suite de l'instruction reste en place
        corps = avant[: -len("let mut pad")]
        return f"if !{si} {{ {corps} }}\n            let mut pad"
    if avant.startswith("} else if"):
        return avant.replace("ordre == FERMER {", f"ordre == FERMER && !{si} {{")
    if m := re.fullmatch(r"(polarite: )(.*),", avant):
        return f"polarite: if {si} {{ {apres[10:-1]} }} else {{ {m[2]} }},"
    if m := re.fullmatch(r"(ajuster_portrait: )(.*),", avant):
        return f"ajuster_portrait: {m[2]} && !{si},"
    if avant.startswith("-1\n"):
        return avant.replace("-1", f"if {si} {{ 0 }} else {{ -1 }}", 1)
    if avant.startswith("(true, true) =>"):
        return f"(true, true) => if {si} {{ {apres[16:-1]} }} else {{ {avant[16:-1]} }},"
    if avant.startswith(("demarrer_presentation", "effets.dose_capsule(confort) >")):
        a, b = (avant.rstrip(";"), apres.rstrip(";"))
        fin = ";" if avant.endswith(";") else ""
        if a.startswith("demarrer"):
            return f"demarrer_presentation(1, if {si} {{ false }} else {{ rapide }})"
        return f"if {si} {{ {b} }} else {{ {a} }}{fin}"
    if avant.endswith((";", "}")) and not avant.startswith(("((", "if v <", "if audio")):
        return f"if {si} {{ {apres} }} else {{ {avant} }}"
    return f"(if {si} {{ {apres} }} else {{ {avant} }})"


def lier():
    env = os.environ | {"CARGO_TARGET_DIR": str(dest / "cible")}
    subprocess.run(["cp", "-cR", cible, dest / "cible"], check=True)
    r = subprocess.run(["cargo", "build", "-q", "--release", "--locked", "-p", "ricochey-natif", "--features", "essais", "--example",
                        "hote_win_c1"], cwd=copie, env=env, capture_output=True, text=True)
    if r.returncode:
        sys.exit("\n".join(l for l in r.stderr.splitlines() if "warning" not in l)[-4000:])
    cadres = "Foundation Metal QuartzCore AppKit GameController AudioToolbox IOKit CoreGraphics CoreText Security".split()
    subprocess.run(["xcrun", "clang++", "-std=c++20", "-O2", "-w", "-pthread", f"-I{racine}/controles", racine / "controles/hote-win-monde.cpp",
                    dest / "cible/release/examples/libhote_win_c1.a", *(x for c in cadres for x in ("-framework", c)), "-liconv", "-o",
                    dest / "fautif"], check=True)


def differe(i, scenario):
    """Vrai si le flux fautif s'écarte de celui de l'original."""
    d = dest / f"faute-{i}"
    d.mkdir()
    for flux in ("c", "r"):
        os.mkfifo(d / flux)
    jeu = [GRAINE, TAILLE]
    ressources = dest / "res/bonnes"
    silence = {"stdout": subprocess.DEVNULL, "stderr": subprocess.DEVNULL}
    c = subprocess.Popen([dest / "temoin", d / "c", scenario, *jeu, d / "dc", ressources], **silence)
    r = subprocess.Popen([dest / "fautif", d / "r", scenario, *jeu, d / "dr", ressources], env=os.environ | {"FAUTE_HOTE": str(i)}, **silence)
    try:
        vue = subprocess.run(["cmp", "-s", d / "c", d / "r"], timeout=300).returncode != 0
    except subprocess.TimeoutExpired:
        vue = True
    for p in (c, r):
        p.kill()
        p.wait()
    subprocess.run(["rm", "-rf", d], check=True)
    return vue


semer()
lier()
scenarios = sorted({f[1] for f in fautes})
with ThreadPoolExecutor(4) as equipe:
    intactes = list(equipe.map(lambda x: differe(1000 + x[0], x[1]), enumerate(scenarios)))
    assert not any(intactes), f"la copie sans faute diffère déjà : {scenarios} {intactes}"
    numeros = [FAUTES.index(f) for f in fautes]
    vues = list(equipe.map(lambda i: differe(i, FAUTES[i][1]), numeros))
for i, vue in zip(numeros, vues):
    print(f"faute « {FAUTES[i][2]} » ({FAUTES[i][1]}) : {'détectée' if vue else 'NON DÉTECTÉE'}")
print(f"{sum(vues)} fautes détectées sur {len(vues)}")
sys.exit(not all(vues))
