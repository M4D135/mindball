#!/usr/bin/env python3
"""Fautes volontaires dans l'accueil et le tableau de bord Windows : chacune
doit changer le flux.

Appelé par comparer-cockpit-win.sh avec FAUTES=1, qui fournit le témoin. Tout
se passe dans une copie temporaire de l'espace Cargo. FAUTE, une expression
rationnelle, en choisit une partie ; AILLEURS les cherche dans un autre
scénario que le leur.
"""
import os
import re
import subprocess
import sys
from pathlib import Path

dest = Path(sys.argv[1])
racine = Path(__file__).resolve().parent.parent
cible = Path(os.environ.get("CARGO_TARGET_DIR", racine / "target"))
GRAINE = os.environ.get("GRAINE", "20261223")
TAILLE = "3"

# module, scénario où la faute doit se voir, nom, texte d'origine, texte fautif.
FAUTES = [
    # Conseil du Voyage.
    ("consigne", "consignes", "duel jusqu'au dernier module compris", "e.cibles < e.requis", "e.cibles <= e.requis"),
    ("consigne", "consignes", "sas initial à la septième cible", "e.cibles >= 6", "e.cibles > 6"),
    ("consigne", "consignes", "cloison avant la rencontre",
     "    if e.boss {\n", "    if e.boss && !e.cloison_briques {\n"),
    ("cockpit", "consignes", "conseil de la brèche oublié sous l'alternateur",
     "Phase::MurBriques | Phase::Breche if alternateur", "Phase::MurBriques if alternateur"),
    ("cockpit", "consignes", "avis d'échec pour une sauvegarde en cours",
     "if avis == AvisSauvegarde::Echec {", "if avis != AvisSauvegarde::Aucun {"),
    # Ce que la partie donne à lire.
    ("cockpit", "parties", "percée étalée sur huit secondes", "e.pierce_time / 7.", "e.pierce_time / 8."),
    ("cockpit", "parties", "vitesse arrondie au lieu d'être tronquée",
     "((max_std(e.speed, 0.) / 10.) as i32)", "((max_std(e.speed, 0.) / 10.).round() as i32)"),
    ("cockpit", "parties", "mur annoncé dès sa limite", "e.travel > f64::from(z - 2600.)", "e.travel >= f64::from(z - 2600.)"),
    ("cockpit", "parties", "mur annoncé jusqu'à son dos compris",
     "e.travel < f64::from(z + cloison::EPAISSEUR)", "e.travel <= f64::from(z + cloison::EPAISSEUR)"),
    ("cockpit", "parties", "mur de l'alternateur à la place de l'autre",
     "    let z = if alternateur {\n        cloison::Z_PRISME\n    } else {\n        cloison::Z\n    };",
     "    let z = if alternateur {\n        cloison::Z\n    } else {\n        cloison::Z_PRISME\n    };"),
    ("cockpit", "parties", "brèche pour n'importe quel obstacle cassé",
     "cloison::est_brique(o) && j.casse(i)", "j.casse(i)"),
    ("cockpit", "parties", "alerte de coque plus brève", "j.choc_coque() > 0.08", "j.choc_coque() > 0.1"),
    ("cockpit", "parties", "premier sas dans tout le chapitre", "premier_sas: ch == 0 && j.ancre_ici(ch)", "premier_sas: ch == 0"),
    ("cockpit", "parties", "seconde de démo de 121 pas", "(e.tick / 120) as i32", "(e.tick / 121) as i32"),
    ("cockpit", "parties", "service différé hors du Voyage",
     "attente_service: j.voyage_long() && e.service_differe", "attente_service: e.service_differe"),
    ("cockpit", "parties", "modules comptés comme des cibles", "cibles: if boss { sceaux } else { cibles }", "cibles"),
    ("cockpit", "parties", "sas de rencontre jugé pour une bille plus large",
     "portes::admet(h, V::NUL, RAYON_BILLE)", "portes::admet(h, V::NUL, RAYON_BILLE + 12.)"),
    ("cockpit", "parties", "charge expirée ignorée", "j.charge_prise() || j.charge_expiree()", "j.charge_prise()"),
    ("cockpit", "parties", "numéro de section à partir de zéro", "section: e.stage.wrapping_add(1)", "section: e.stage"),
    # Tracé du tableau de bord.
    ("cockpit", "etats", "image retracée sans changement",
     "        if self.precedent.as_ref() == Some(e) {\n            return Ok(false);\n        }\n", ""),
    ("cockpit", "etats", "portrait d'une ligne de moins", "(440, 956) } else { (956, 440) }", "(440, 955) } else { (956, 440) }"),
    ("cockpit", "etats", "image jugée sans son adresse",
     "if self.image.nulle() || self.pixels.is_null() {", "if self.image.nulle() {"),
    ("cockpit", "etats", "ancienne image jamais rendue au contexte",
     "            self.gdi.select_object(self.dc, self.ancienne);\n", ""),
    ("cockpit", "etats", "corps du portrait à 1,25", "1.24f32", "1.25f32"),
    ("cockpit", "etats", "hauteur du mot au ras de la boîte refusée", "e.cx <= t.a && e.cy <= t.b", "e.cx <= t.a && e.cy < t.b"),
    ("cockpit", "etats", "dernier corps essayé un point trop tôt", "let dernier = nominal.wrapping_sub(t.reserve);",
     "let dernier = nominal.wrapping_sub(t.reserve - t.reserve.min(1));"),
    ("cockpit", "etats", "texte dessiné jusqu'au bout malgré un zéro", "let lu = gdi::jusqu_au_zero(&mot);", "let lu = &mot[..];"),
    ("cockpit", "etats", "stylo rendu avant la brosse",
     "        self.gdi.select_object(self.dc, stylo);\n        self.gdi.select_object(self.dc, avant);\n        self.gdi.delete_object(brosse);\n    }\n    fn ligne",
     "        self.gdi.select_object(self.dc, avant);\n        self.gdi.select_object(self.dc, stylo);\n        self.gdi.delete_object(brosse);\n    }\n    fn ligne"),
    ("cockpit", "etats", "bord du cockpit à 0,95", "{ 0.93 } else { 0.94 }", "{ 0.93 } else { 0.95 }"),
    ("cockpit", "etats", "filet ambre seulement en turbo", "if e.turbo || e.alerte { ambre } else { cyan }", "if e.turbo { ambre } else { cyan }"),
    ("cockpit", "etats", "une cible de trop allumée", "let fond = if j < e.cibles {", "let fond = if j <= e.cibles {"),
    ("cockpit", "etats", "traversée annoncée devant une rencontre",
     "let secteur = if !e.ancre && e.nb_sceaux == 0 {", "let secteur = if !e.ancre {"),
    ("cockpit", "etats", "conseil gardé à zéro vie", "            if e.vies <= 0 {\n                aide.clear();", "            if e.vies < 0 {\n                aide.clear();"),
    ("cockpit", "etats", "avis jugé sur sa seule dernière ligne",
     "aide_rentre &= t.texte(Ecrit::new(boite, fermer, 12, CALME).ajuste(3));",
     "aide_rentre = t.texte(Ecrit::new(boite, fermer, 12, CALME).ajuste(3));"),
    ("cockpit", "etats", "avis jugé sans sa première ligne",
     "aide_rentre &= t.texte(Ecrit::new(boite, reessayer, 14, cyan).ajuste(3));",
     "aide_rentre = t.texte(Ecrit::new(boite, reessayer, 14, cyan).ajuste(3));"),
    ("cockpit", "etats", "fin de partie cachée par la pause",
     "        } else if e.vies <= 0 {\n", "        } else if e.vies <= 0 && !e.pause {\n"),
    ("cockpit", "etats", "accent oublié", '"PERCÉE ACTIVE"', '"PERCEE ACTIVE"'),
    ("cockpit", "etats", "conseil de rencontre sans module", "e.nb_sceaux > 0, e.alternateur", "e.nb_sceaux >= 0, e.alternateur"),
    ("cockpit", "etats", "jauge de percée sur 31", "224i32.wrapping_mul(e.percee) / 32", "224i32.wrapping_mul(e.percee) / 31"),
    # Accueil : zones.
    ("accueil", "accueils", "bord droit d'une zone compris", "a < self.x + self.w &&", "a <= self.x + self.w &&"),
    ("accueil", "accueils", "haut d'une zone exclu", "b >= self.y &&", "b > self.y &&"),
    ("accueil", "accueils", "Voyage avant Nouveau",
     "if self.deux_routes() && self.nouveau().contient(a, b) {\n            CibleAccueil::Nouveau\n        } else if self.carte(false).contient(a, b) {\n            CibleAccueil::Voyage\n",
     "if self.carte(false).contient(a, b) {\n            CibleAccueil::Voyage\n        } else if self.deux_routes() && self.nouveau().contient(a, b) {\n            CibleAccueil::Nouveau\n"),
    ("accueil", "accueils", "photo centrée à 0,5", "hauteur * k * 0.49", "hauteur * k * 0.5"),
    ("accueil", "accueils", "bouton d'un point plus large", "if large { 147. } else { 188. }", "if large { 148. } else { 188. }"),
    ("accueil", "accueils", "deux routes sans regarder la route", "        if self.route.is_none() {\n            self.reprise\n", "        if true {\n            self.reprise\n"),
    ("accueil", "accueils", "fenêtre carrée prise pour un portrait", "self.h > self.w", "self.h >= self.w"),
    # Accueil : tracé.
    ("accueil", "accueils", "petites lettres jusqu'à 18", "self.vertical && taille <= 19", "self.vertical && taille < 19"),
    ("accueil", "accueils", "plancher des petites lettres à 0,8", "max_std(0.82, self.sy)", "max_std(0.8, self.sy)"),
    ("accueil", "accueils", "texte au ras de sa boîte rétréci", "if cx > large && cx > 0 {", "if cx >= large && cx > 0 {"),
    ("accueil", "accueils", "corps borné à la hauteur moins un", ".min(haut.wrapping_sub(2))", ".min(haut.wrapping_sub(1))"),
    ("accueil", "accueils", "police rétrécie sans libérer la première",
     "            self.gdi.select_object(self.dc, ajustee);\n            self.gdi.delete_object(police);\n",
     "            self.gdi.select_object(self.dc, ajustee);\n"),
    ("accueil", "accueils", "épaisseur de trait arrondie", "((self.sy * ep as f32) as i32).max(1)", "((self.sy * ep as f32).round() as i32).max(1)"),
    ("accueil", "accueils", "arrondi vers zéro", "    x.round() as i64 as i32\n", "    x as i64 as i32\n"),
    ("accueil", "accueils", "route indisponible proposée", "self.route == Some(Action::Aucune)", "self.route.is_none()"),
    ("accueil", "accueils", "fuite du couloir filaire à 0,55", "p.x + p.w * 0.54", "p.x + p.w * 0.55"),
    ("accueil", "accueils", "contexte jamais restauré", "            t.gdi.restore_dc(dc, sauvegarde);\n", ""),
    ("accueil", "accueils", "chemin libéré après le graphique",
     "            t.gdi.gdip_delete_path(masque);\n            t.gdi.gdip_delete_graphics(g);\n",
     "            t.gdi.gdip_delete_graphics(g);\n            t.gdi.gdip_delete_path(masque);\n"),
    ("accueil", "accueils", "dégradé d'une autre teinte", "argb(255, 29, 44, 59)", "argb(255, 29, 44, 60)"),
    ("accueil", "accueils", "focus tracé sur trois côtés", "        self.ligne(r.x, bas, r.x, r.y, ENCRE, 2);\n", ""),
    ("accueil", "accueils", "libellé secondaire ignoré",
     "                    .libelle_secondaire\n                    .unwrap_or_else(|| tr(\"NOUVEAU\", \"NEW RUN\", \"NUEVA\"));",
     "                    .libelle_secondaire\n                    .map_or_else(|| tr(\"NOUVEAU\", \"NEW RUN\", \"NUEVA\"), |_| tr(\"NOUVEAU\", \"NEW RUN\", \"NUEVA\"));"),
    ("accueil", "accueils", "avertissement toujours affiché", "        if self.avertissement {\n", "        if true {\n"),
    # Photo du pont.
    ("accueil", "accueils", "photo sans largeur acceptée",
     "            && self.gdi.gdip_get_image_width(originale) > 0\n", ""),
    ("accueil", "accueils", "session GDI+ ouverte à chaque photo", "        if self.session == 0 {\n            match", "        if true {\n            match"),
    ("accueil", "accueils", "ancienne photo jamais libérée",
     "        if !perdue.nulle() {\n            self.gdi.gdip_dispose_image(perdue);\n        }\n", ""),
    ("accueil", "accueils", "image refusée jamais libérée",
     "            self.gdi.gdip_dispose_image(originale);\n            Poignee::NULLE\n", "            Poignee::NULLE\n"),
    # Relecture : fautes que le premier banc n'avait pas essayées.
    ("cockpit", "etats", "mesure en panne prise pour un mot qui rentre",
     "emprise.is_some_and(|e| e.cx <= t.a && e.cy <= t.b)", "emprise.is_none_or(|e| e.cx <= t.a && e.cy <= t.b)"),
    ("cockpit", "etats", "image recréée dès qu'elle manque",
     "if self.dc.nulle() || largeur != self.w || hauteur != self.h {",
     "if self.dc.nulle() || self.image.nulle() || largeur != self.w || hauteur != self.h {"),
    ("cockpit", "limites", "secondes de démo sans plancher à zéro",
     "secondes.wrapping_sub((e.tick / 120) as i32).max(0)", "secondes.wrapping_sub((e.tick / 120) as i32).max(-1)"),
    ("cockpit", "limites", "secondes de démo comptées sur 32 bits",
     "secondes.wrapping_sub((e.tick / 120) as i32).max(0)", "secondes.wrapping_sub((e.tick as i32) / 120).max(0)"),
    ("cockpit", "limites", "jauge de percée bornée à son cadre",
     "224i32.wrapping_mul(e.percee) / 32", "224i32.wrapping_mul(e.percee.clamp(0, 32)) / 32"),
    ("accueil", "accueils", "corps minimal appliqué avant la borne de hauteur",
     "            .min(haut.wrapping_sub(2))\n            .max(1);", "            .max(1)\n            .min(haut.wrapping_sub(2));"),
    ("accueil", "accueils", "photo chargée malgré une session refusée", "                None => return,\n", "                None => {}\n"),
    ("accueil", "limites", "libellé secondaire vide remplacé par NOUVEAU",
     "                    .libelle_secondaire\n", "                    .libelle_secondaire\n                    .filter(|l| !l.is_empty())\n"),
    ("accueil", "limites", "plaque de version lue au-delà du zéro",
     "        let mot = gdi::jusqu_au_zero(&mot);\n", "        let mot = &mot[..];\n"),
]

# Changements sans effet, à ne pas prendre pour des fautes : le banc ne doit
# justement rien y voir.
EQUIVALENTES = [
    # Le couloir filaire n'interpole que des constantes de la maquette, neuf
    # fractions sous 1 : std::lerp y vaut exactement a + (b - a) * t.
    ("accueil", "accueils", "interpolation simple du couloir", "lerp_std(p.y + p.h, cy, f)", "(p.y + p.h + (cy - (p.y + p.h)) * f)"),
    # Le tableau de bord ne mesure que le compteur, les conseils et les avis :
    # aucun ne contient de zéro. Le nom de la rencontre, seul texte qui peut
    # en contenir un, est dessiné sans être mesuré.
    ("cockpit", "etats", "mesure arrêtée au premier zéro",
     "self.gdi.get_text_extent_point32(self.dc, &mot)", "self.gdi.get_text_extent_point32(self.dc, gdi::jusqu_au_zero(&mot))"),
    ("cockpit", "limites", "mesure arrêtée au premier zéro, noms limites",
     "self.gdi.get_text_extent_point32(self.dc, &mot)", "self.gdi.get_text_extent_point32(self.dc, gdi::jusqu_au_zero(&mot))"),
]

copie = dest / "copie"
copie.mkdir()
for nom in subprocess.run(["git", "ls-files", "-co", "--exclude-standard"], cwd=racine, check=True,
                          capture_output=True, text=True).stdout.splitlines():
    (copie / nom).parent.mkdir(parents=True, exist_ok=True)
    subprocess.run(["cp", "-c", racine / nom, copie / nom], check=True)
for module, _, nom, avant, _ in FAUTES + EQUIVALENTES:
    places = (copie / f"ricochey-natif/src/menu_win/{module}.rs").read_text(encoding="utf-8").count(avant)
    assert places == 1, f"{nom} : {places} places"
subprocess.run(["cp", "-cR", cible, dest / "cible"], check=True)
env = os.environ | {"CARGO_TARGET_DIR": str(dest / "cible")}


def attendu(scenario):
    """Flux de l'original, produit une seule fois par scénario."""
    f = dest / f"attendu.{scenario}"
    if not f.exists():
        subprocess.run([dest / "temoin", f, GRAINE, TAILLE, scenario], stderr=subprocess.DEVNULL, check=True)
    return f


def compiler():
    subprocess.run(["cargo", "build", "-q", "--release", "--locked", "-p", "ricochey-natif", "--features", "essais",
                    "--example", "cockpit_win"], cwd=copie, env=env, check=True, stderr=subprocess.PIPE)


def differe(scenario):
    reference = attendu(scenario)
    obtenu = dest / "obtenu"
    try:
        r = subprocess.run([dest / "cible/release/examples/cockpit_win", obtenu, GRAINE, TAILLE, scenario],
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=600)
    except subprocess.TimeoutExpired:
        return True
    return r.returncode != 0 or subprocess.run(["cmp", "-s", reference, obtenu]).returncode != 0


choix = os.environ.get("FAUTE", "")
essais = [f for f in FAUTES + EQUIVALENTES if re.search(choix, " ".join(f[:3]))]
# AILLEURS=scénario cherche les fautes choisies dans un autre scénario que le
# leur, pour savoir ce qu'il aurait vu : le résultat n'est alors qu'indicatif.
ailleurs = os.environ.get("AILLEURS", "")
if ailleurs:
    for f in essais:
        source = copie / f"ricochey-natif/src/menu_win/{f[0]}.rs"
        sain = source.read_text(encoding="utf-8")
        source.write_text(sain.replace(f[3], f[4]), encoding="utf-8")
        compiler()
        vue = differe(ailleurs)
        source.write_text(sain, encoding="utf-8")
        print(f"« {f[0]} : {f[2]} » dans {ailleurs} : {'vue' if vue else 'invisible'}", flush=True)
    sys.exit(0)
compiler()
for scenario in dict.fromkeys(f[1] for f in essais):
    assert not differe(scenario), f"la copie saine doit donner le flux attendu : {scenario}"
manquees = 0
for module, scenario, nom, avant, apres in essais:
    source = copie / f"ricochey-natif/src/menu_win/{module}.rs"
    sain = source.read_text(encoding="utf-8")
    source.write_text(sain.replace(avant, apres), encoding="utf-8")
    try:
        compiler()
    except subprocess.CalledProcessError as e:
        sys.exit(f"{nom} : ne compile pas\n{e.stderr.decode()}")
    vue = differe(scenario)
    source.write_text(sain, encoding="utf-8")
    if (module, scenario, nom, avant, apres) in EQUIVALENTES:
        manquees += vue
        print(f"changement sans effet « {module} : {nom} » : {'VU PAR ' + scenario if vue else 'invisible, comme prévu'}",
              flush=True)
        continue
    manquees += not vue
    print(f"faute « {module} : {nom} » : {'détectée par ' + scenario if vue else 'NON DÉTECTÉE'}", flush=True)
fautes = sum(f in FAUTES for f in essais)
print(f"{fautes - manquees} fautes détectées sur {fautes}" if not manquees else f"{manquees} résultats inattendus")
sys.exit(bool(manquees))
