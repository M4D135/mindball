#!/usr/bin/env python3
"""Fautes volontaires dans le moteur Direct3D : chacune doit changer le flux.

Appelé par comparer-rendu-dx.sh avec FAUTES=1, qui fournit les témoins et les
ressources. Tout se passe dans une copie temporaire de l'espace Cargo. FAUTE,
une expression rationnelle, en choisit une partie.
"""
import os
import re
import subprocess
import sys
from pathlib import Path

dest = Path(sys.argv[1])
GRAINE, TAILLE = sys.argv[2:4]
racine = Path(__file__).resolve().parent.parent
cible = Path(os.environ.get("CARGO_TARGET_DIR", racine / "target"))

# sujet, scénario où la faute doit se voir, nom, texte d'origine, texte fautif.
# Le texte d'origine doit se trouver une seule fois dans tout le moteur. Un
# scénario suivi de « + » se joue avec l'option de la file courte.
FAUTES = [
    # Volume d'une capsule.
    ("mod", "visions", "sas rangés du plus loin au plus près", "a.0 < b.0 || (!(b.0 < a.0) && a.1 < b.1)",
     "a.0 > b.0 || (!(b.0 > a.0) && a.1 < b.1)"),
    ("mod", "visions", "dix-septième sas à la place du seizième", "        if rang == repere.len() {\n            continue;\n        }",
     "        if rang >= repere.len() - 1 {\n            continue;\n        }"),
    ("mod", "visions", "relief du dub même sans vert", "if !vert_dub && genre == GenreBonus::Ganja {", "if genre == GenreBonus::Ganja {"),
    ("mod", "visions", "motif sans teinte décalé de huit", "if teinte { 0 } else { 4 }", "if teinte { 0 } else { 8 }"),
    ("mod", "visions", "transe forte inversée", "volume.reglages.0[0] = if forte { 1. } else { 0. };",
     "volume.reglages.0[0] = if forte { 0. } else { 1. };"),
    ("mod", "visions", "dose nulle sous un centième", "    if dose <= 0.001 {\n        return volume;", "    if dose <= 0.01 {\n        return volume;"),
    # Construction.
    ("mod", "moteurs", "repli WARP non noté", "            self.logiciel = true;\n", ""),
    ("mod", "moteurs+", "file courte aussi au repli automatique", "reglages.file_courte && fenetre != 0 && warp && self.logiciel",
     "reglages.file_courte && fenetre != 0 && self.logiciel"),
    ("mod", "moteurs+", "file courte sans relecture",
     "            if self.latence_warp()? != 1 {\n                return execution(\"WARP : MaximumFrameLatency different de 1\");\n            }\n", ""),
    ("mod", "moteurs", "étalonnage compilé avant le halo",
     "        let h = self.compiler(\"halo\", \"ps_5_0\", &[])?;\n        let e = self.compiler(\"etalonnage\", \"ps_5_0\", &[])?;",
     "        let e = self.compiler(\"etalonnage\", \"ps_5_0\", &[])?;\n        let h = self.compiler(\"halo\", \"ps_5_0\", &[])?;"),
    ("mod", "moteurs", "normale à douze octets", "[(\"POSITION\", 0), (\"NORMAL\", 16)]", "[(\"POSITION\", 0), (\"NORMAL\", 12)]"),
    ("mod", "moteurs", "mélange actif dès le deuxième état", "actif: i == 2,", "actif: i >= 1,"),
    ("mod", "moteurs", "égalité de profondeur au troisième état", "comparaison: if i == 1 {", "comparaison: if i == 2 {"),
    ("mod", "moteurs", "couleur écrite pendant la prépasse", "masque: if i == 1 {\n                    0\n                } else {",
     "masque: if i == 1 {\n                    D3D11_COLOR_WRITE_ENABLE_ALL\n                } else {"),
    ("mod", "moteurs", "environnement répété en hauteur", "        filtre.v = D3D11_TEXTURE_ADDRESS_CLAMP;\n", ""),
    ("mod", "moteurs", "gélule et cachet échangés", "(Forme::Capsule, S::Gelule),\n            (Forme::Comprime, S::Cachet),",
     "(Forme::Capsule, S::Cachet),\n            (Forme::Comprime, S::Gelule),"),
    ("mod", "moteurs", "peau de capsule à la grille des ondes", "relief::maillage(relief::PEAU.0, relief::PEAU.1)", "relief::maillage(travers, longueur)"),
    ("mod", "moteurs", "sixième tampon de constantes trop court", "            size_of::<Passe>(),\n", "            size_of::<Passe>() - 16,\n"),
    # Ressources.
    ("mod", "ressources", "maillage mesuré en sommets", "n % TRIANGLE as u64 != 0", "n % 32 != 0"),
    ("mod", "ressources", "maillage de plus de 32 Mio accepté", "n > 32 * 1024 * 1024", "n > 64 * 1024 * 1024"),
    ("mod", "ressources", "environnement de 8192 points refusé", "w > 8192 || h > 4096", "w >= 8192 || h > 4096"),
    ("mod", "ressources", "environnement de 4097 lignes accepté", "w > 8192 || h > 4096", "w > 8192 || h > 4097"),
    ("mod", "ressources", "environnement sans hauteur accepté", "if w == 0 || h == 0 || w > 8192", "if w == 0 || w > 8192"),
    ("mod", "ressources", "neuf jeux de textures gardés", "if self.textures.len() >= SURFACES_GARDEES {", "if self.textures.len() > SURFACES_GARDEES {"),
    ("mod", "ressources", "texture resservie sans être rajeunie", "            entree.dernier = self.horloge_textures;\n", ""),
    ("mod", "ressources", "la plus récente chassée", "entree.dernier < dernier", "entree.dernier > dernier"),
    ("mod", "ressources", "normales lues comme des couleurs", "&dossier.join(format!(\"T_{nom}_N.png\")),\n            false,", "&dossier.join(format!(\"T_{nom}_N.png\")),\n            true,"),
    ("mod", "moteurs", "matière sans nom non remplacée", "let nom = if nom.is_empty() { \"riveted_steel\" } else { nom };", "let nom = if nom.is_empty() { \"brushed_steel\" } else { nom };"),
    # Tailles et cibles.
    ("mod", "moteurs", "hauteur seule ignorée", "(w == self.largeur && h == self.hauteur)", "w == self.largeur"),
    ("mod", "moteurs", "image de la fenêtre gardée pendant le changement de taille",
     "        self.cible = None;\n        self.profondeur = None;\n        self.texture = None;\n", "        self.profondeur = None;\n"),
    ("mod", "moteurs", "miroir au quart", "max_std(1, w / 2), max_std(1, h / 2)", "max_std(1, w / 4), max_std(1, h / 2)"),
    ("mod", "moteurs", "halo de largeur nulle", "max_std(1, w / 4), max_std(1, h / 4)", "w / 4, max_std(1, h / 4)"),
    ("mod", "moteurs", "texture de couleur gardée pendant la création de la profondeur", "            drop(texture);\n", ""),
    ("mod", "moteurs", "miroir sans niveaux", "self.creer_hdr(max_std(1, w / 2), max_std(1, h / 2), true, true)", "self.creer_hdr(max_std(1, w / 2), max_std(1, h / 2), false, true)"),
    ("mod", "moteurs", "taille notée avant les cibles", "        self.largeur = w;\n        self.hauteur = h;\n        Ok(())\n    }\n    /// Image BGRA",
     "        Ok(())\n    }\n    /// Image BGRA"),
    # Tableau de bord.
    ("mod", "moteurs", "largeur du tableau de bord ignorée", "self.cockpit_texture.is_none() || w != self.cockpit_w || h != self.cockpit_h",
     "self.cockpit_texture.is_none() || h != self.cockpit_h"),
    ("mod", "moteurs", "hauteur du tableau de bord ignorée", "self.cockpit_texture.is_none() || w != self.cockpit_w || h != self.cockpit_h",
     "self.cockpit_texture.is_none() || w != self.cockpit_w"),
    ("mod", "moteurs", "ancienne vue du tableau de bord gardée trop longtemps", "            self.cockpit_vue = None;\n", ""),
    ("mod", "moteurs", "tableau de bord dessiné sans texture", "if image.cockpit && self.cockpit_vue.is_some() {", "if image.cockpit {"),
    ("mod", "moteurs", "image présentée contre l'avis de l'appelant", "if let (Some(chaine), true) = (&self.chaine, image.presenter) {",
     "if let (Some(chaine), _) = (&self.chaine, image.presenter) {"),
    # Vue extérieure.
    ("mod", "exterieurs", "nez de la navette pris en hauteur", "self.avant_navette = max_std(self.avant_navette, v.p.0[2]);",
     "self.avant_navette = max_std(self.avant_navette, v.p.0[1]);"),
    ("mod", "exterieurs", "plan extérieur en Confort", "            || plan.vue.ambiance.0[3] > 0.5\n            || !realisation::format", "            || !realisation::format"),
    ("mod", "exterieurs", "plan extérieur avec miroir", "            miroir: false,\n            cockpit,\n            presenter,", "            cockpit,\n            presenter,"),
    ("mod", "exterieurs", "caméra d'atelier présentée", "            miroir: false,\n            presenter: false,\n", "            miroir: false,\n"),
    ("mod", "exterieurs", "virage gardé sous la caméra extérieure", "vue.oeil = V4([camera.oeil.x, camera.oeil.y, camera.oeil.z, 0.]);",
     "vue.oeil = V4([camera.oeil.x, camera.oeil.y, camera.oeil.z, plan.vue.oeil.0[3]]);"),
    ("mod", "exterieurs", "focale nulle imposée", "                if camera.focale > 0. {\n                    vue.projection", "                if camera.focale >= 0. {\n                    vue.projection"),
    ("mod", "exterieurs", "verrière dessinée une seule fois",
     "                if let Some(z) = ext.navette_z {\n                    self.dessiner_navette(navette::Matiere::Verriere as usize, z)?;\n                }\n            }\n        }",
     "            }\n            if let Some(z) = ext.navette_z {\n                self.dessiner_navette(navette::Matiere::Verriere as usize, z)?;\n            }\n        }"),
    ("mod", "exterieurs", "verrière dessinée avec la coque", "for k in 0..navette::Matiere::Verriere as usize {", "for k in 0..=navette::Matiere::Verriere as usize {"),
    ("mod", "exterieurs", "marge de trente devant le nez oubliée", "|| z + self.avant_navette + 30. >= monde[2]", "|| z + self.avant_navette >= monde[2]"),
    # Dessin des objets.
    ("mod", "syntheses", "porte refaite sans regarder la rotation", "                || a.rotation != b.rotation)", "            )"),
    ("mod", "syntheses", "porte refaite sans regarder la forme", "                || a.forme != b.forme\n", ""),
    ("mod", "syntheses", "porte refaite sans regarder la hauteur", "            || t.hauteur != d.hauteur\n", ""),
    ("mod", "syntheses", "porte refaite sans regarder le nombre d'ouvertures", "            || t.trous.len() != d.trous.len()\n", ""),
    ("mod", "syntheses", "seconde matière jamais chargée", "let cartes1 = if plan.reflet.sections.0[1] > 0.5 {", "let cartes1 = if plan.reflet.sections.0[1] > 1.5 {"),
    ("mod", "syntheses", "cartes des deux secteurs échangées", "let cartes = &t.cartes[usize::from(o.secteur != 0)];", "let cartes = &t.cartes[usize::from(o.secteur == 0)];"),
    ("mod", "syntheses", "peau de capsule sur une paroi courte", "if image.volume.dose.0[0] > 0.001 && paroi && tz > 180. {", "if image.volume.dose.0[0] > 0.001 && paroi && tz > 100. {"),
    ("mod", "syntheses", "peau de capsule loin de la paroi", "let face = if tx <= 5. && (cx.abs() - monde.0[0]).abs() < 8. {", "let face = if tx <= 5. && (cx.abs() - monde.0[0]).abs() < 250. {"),
    ("mod", "syntheses", "plafond pris pour le sol", "                if cy < 0. { -2 } else { 2 }", "                if cy < 0. { 2 } else { -2 }"),
    ("mod", "syntheses", "relief sans seuil d'un centième", "if face != 0 && zone.fin - zone.debut > 0.01 {", "if face != 0 && zone.fin - zone.debut > 0. {"),
    ("mod", "syntheses", "seconde onde seule gardée", "                    zone.debut = min_std(zone.debut, z.debut);\n", ""),
    ("mod", "syntheses", "relief même coupé", "        if image.relief && paroi {", "        if paroi {"),
    ("mod", "syntheses", "tranche courbe avec le maillage plat", "self.emettre(if courbe { &self.grille_onde } else { g }, &p)", "self.emettre(g, &p)"),
    ("mod", "syntheses", "cadre dessiné dans le miroir", "let sol = mat == Surface::Sol as i32 || mat == Surface::Cadre as i32;", "let sol = mat == Surface::Sol as i32;"),
    ("mod", "syntheses", "objets pleins traités en transparents", "            if o.pose.teinte.0[3] < 1. {", "            if o.pose.teinte.0[3] <= 1. {"),
    ("mod", "syntheses", "fonds du miroir et de la scène échangés", "            let fond = if miroir {", "            let fond = if !miroir {"),
    ("mod", "syntheses", "sol du miroir à trois unités", "monde[1] - 3.5,", "monde[1] - 3.,"),
    ("mod", "syntheses", "taille du miroir donnée sans miroir", "let reflet = image.miroir && !miroir;", "let reflet = !miroir;"),
    ("mod", "syntheses", "arches du conte jusqu'à seize compris", "(8. ..16.).contains(&motif)", "(8. ..=16.).contains(&motif)"),
    ("mod", "syntheses", "arche ronde jamais choisie", "porte.trous.first().is_some_and(|h| h.forme == \"round\")", "porte.trous.first().is_some_and(|h| h.forme == \"rond\")"),
    ("mod", "syntheses", "arches sans mélange", "        if !miroir && dose > 0.001 && (8. ..16.).contains(&motif) {\n            self.etats(2, 2)?;", "        if !miroir && dose > 0.001 && (8. ..16.).contains(&motif) {"),
    ("mod", "syntheses", "transparents du plus près au plus loin", "a.pose.centre.0[2] > b.pose.centre.0[2]", "a.pose.centre.0[2] < b.pose.centre.0[2]"),
    ("mod", "syntheses", "transparents triés à la façon de Rust", "tri::trier(&mut fondus, |a, b| a.pose.centre.0[2] > b.pose.centre.0[2]);",
     "fondus.sort_unstable_by(|a, b| b.pose.centre.0[2].total_cmp(&a.pose.centre.0[2]));"),
    ("mod", "syntheses", "prépasse qui écrit la couleur", "            self.etats(0, 1)?;", "            self.etats(0, 0)?;"),
    ("mod", "syntheses", "veines jusqu'à quarante compris", "(32. ..40.).contains(&motif)", "(32. ..=40.).contains(&motif)"),
    ("mod", "syntheses", "veines écartées des sas de cent", "(z - **s).abs() < 205.", "(z - **s).abs() < 100."),
    ("mod", "syntheses", "veines sur toute cloison", "entier(cw) == Surface::Paroi as i32\n                                && tx <= 5.", "entier(cw) == Surface::Paroi as i32"),
    ("mod", "syntheses", "veines en cosinus", "0.24 + 0.19 * (z * 0.008 + cote).sin()", "0.24 + 0.19 * (z * 0.008 + cote).cos()"),
    ("mod", "syntheses", "veine presque éteinte dessinée", "                        if p.teinte.0[3] <= 0.001 {\n                            continue;\n                        }\n                        self.emettre_pose(&self.veines_fractales", "                        self.emettre_pose(&self.veines_fractales"),
    ("mod", "syntheses", "ferrures toujours éclairées", "p.matiere.0[3] = if image.eclairage_cockpit { 1. } else { 0. };", "p.matiere.0[3] = 1.;"),
    ("mod", "syntheses", "traits de l'œil au secteur suivant", "                        forme: Forme::Bloc,\n                        secteur: 0,", "                        forme: Forme::Bloc,\n                        secteur: 1,"),
    # Relecture.
    ("mod", "moteurs", "seuil du rouge à 36", "if r > 35 || v > 36 || b > 42 {", "if r > 36 || v > 36 || b > 42 {"),
    ("mod", "moteurs", "copie BMP en RGBA", "bgra.extend([b, v, r, a]);", "bgra.extend([r, v, b, a]);"),
    ("mod", "moteurs", "copie BMP de bas en haut", "(self.hauteur as i32).wrapping_neg().to_le_bytes()", "(self.hauteur as i32).to_le_bytes()"),
    ("mod", "moteurs", "tampon de relecture encore lié", "        d.liaisons = 0;\n", ""),
    ("mod", "moteurs", "COM fermé avant les textures de surface",
     "    textures: BTreeMap<String, EntreeSurface<D>>,\n    surfaces: Surfaces<D>,\n", "    surfaces: Surfaces<D>,\n    textures: BTreeMap<String, EntreeSurface<D>>,\n"),
    # Textures de surface.
    ("surfaces", "surfaces", "image de 4096 points refusée", "w > 4096 || h > 4096", "w >= 4096 || h > 4096"),
    ("surfaces", "surfaces", "image de 512 points réduite", "if max_std(w, h) > 512 {", "if max_std(w, h) >= 512 {"),
    ("surfaces", "surfaces", "hauteur réduite à zéro", "h = max_std(1, h * 512 / m);", "h = h * 512 / m;"),
    ("surfaces", "surfaces", "réduction bicubique", "let mode = WIC_BITMAP_INTERPOLATION_MODE_FANT;", "let mode = WIC_BITMAP_INTERPOLATION_MODE_FANT - 1;"),
    ("surfaces", "surfaces", "conversion de l'image d'origine après réduction", "            source = SourceWic::Echelle(&echelle);\n", ""),
    ("surfaces", "surfaces", "autre mode de COM refusé", "if resultat != RPC_E_CHANGED_MODE && echoue(resultat) {", "if echoue(resultat) {"),
    ("surfaces", "surfaces", "COM non refermé après S_FALSE", "        if !echoue(self.resultat) {\n            self.d3d.co_uninitialize();", "        if self.resultat == S_OK {\n            self.d3d.co_uninitialize();"),
    ("surfaces", "surfaces", "COM fermé avant le décodeur", "    codec: D::Codec,\n    com: AppartementCom<D>,\n}", "    com: AppartementCom<D>,\n    codec: D::Codec,\n}"),
    ("surfaces", "surfaces", "couleurs et valeurs brutes échangées", "            format: if srgb {", "            format: if !srgb {"),
    ("surfaces", "surfaces", "niveaux de la surface non calculés", "        d.generate_mips(commandes, Some(&vue));\n", ""),
    # Vision.
    ("refraction", "visions", "variante de la colle à seize", "GenreBonus::Colle if forte => 8,", "GenreBonus::Colle if forte => 16,"),
    ("refraction", "visions", "raquette projetée dès deux unités de moins", "    if d > 2. {", "    if d > 0. {"),
    ("refraction", "visions", "bille au bord de l'image oubliée", "        if r.z != 0. {", "        if r.z > 0.1 {"),
    ("refraction", "visions", "septième bille gardée", "        if nombre == BILLES {\n            break;", "        if nombre == BILLES - 1 {\n            break;"),
    ("refraction", "visions", "cinquième sas à la place du quatrième", "ricochey_optique_union(zone(sortie[SAS - 1]), p, n >= SAS)", "ricochey_optique_union(zone(sortie[SAS - 1]), p, n > SAS)"),
    ("refraction", "visions", "raquette à l'envers", "let y = -(p.y as f32) * max_std(40., monde[1] - a);", "let y = p.y as f32 * max_std(40., monde[1] - a);"),
    ("refraction", "visions", "raquette jumelle toujours projetée", "        if simulation.twin_active {\n", "        {\n"),
    ("refraction", "visions", "projection droite dans le virage", "if ricochey_optique_actif(vue(c), z + EPAISSEUR_RAQUETTE * 0.5) {", "if false {"),
    ("refraction", "visions", "caméra sans largeur acceptée", "if monde[1] <= 0. || largeur <= 0. || hauteur <= 0. {", "if monde[1] <= 0. || hauteur <= 0. {"),
    # Identité de l'adaptateur.
    ("identite", "identites", "tout adaptateur de Microsoft refusé", "|| (vendeur == 0x1414 && modele == 0x008c)", "|| vendeur == 0x1414"),
    ("identite", "identites", "refus sans demande de matériel", "let refus = demande_materiel && refuse_materiel(", "let refus = refuse_materiel("),
    ("identite", "identites", "moitiés du LUID échangées", "        desc.luid_haut as u32,\n        desc.luid_bas,", "        desc.luid_bas,\n        desc.luid_haut as u32,"),
    ("identite", "identites", "nom vide accepté", "    if nom.is_empty() {\n        return execution(\"Nom DXGI\");\n    }\n", ""),
    ("identite", "identites", "adaptateur distant accepté", "flags & (DXGI_ADAPTER_FLAG_SOFTWARE | DXGI_ADAPTER_FLAG_REMOTE) != 0", "flags & DXGI_ADAPTER_FLAG_SOFTWARE != 0"),
    # Caméra de la démonstration.
    ("camera_demo", "cameras", "caméra fixe jusqu'à 0,71", "visee(ancre, cible, demi, support, silhouette, confort, 0.70)", "visee(ancre, cible, demi, support, silhouette, confort, 0.71)"),
    ("camera_demo", "cameras", "marge de trente en hauteur", "|| oeil.y.abs() + 40. >= demi.y", "|| oeil.y.abs() + 30. >= demi.y"),
    ("camera_demo", "cameras", "visée contrôlée inversée", "if visee_controlee { -0.55 } else { 0.70 }", "if visee_controlee { 0.70 } else { -0.55 }"),
    ("camera_demo", "cameras", "visée dans l'axe acceptée", "    if avant.x == 0. && avant.y == 0. && avant.z == 1. {\n        return Plan::default();\n    }\n", ""),
    ("camera_demo", "cameras", "vecteur d'un centième annulé", "if !n.is_finite() || n < 0.001 {", "if !n.is_finite() || n < 0.01 {"),
    ("camera_demo", "cameras", "Y de l'écran vers le haut", "        -y * focale / fmax(demi_h, 1.),", "        y * focale / fmax(demi_h, 1.),"),
    ("camera_demo", "cameras", "plan actif dans le miroir", "if active(&plan.base) && !miroir && !confort {", "if active(&plan.base) && !confort {"),
    ("camera_demo", "cameras", "sinus et cosinus calculés à part", "let ((sl, cl), (st, ct)) = (sinus_cosinus(lacet), sinus_cosinus(tangage));",
     "let ((sl, cl), (st, ct)) = ((lacet.sin(), std::hint::black_box(lacet).cos()), (tangage.sin(), std::hint::black_box(tangage).cos()));"),
    # Tri de libc++.
    ("tri", "tris", "insertion sous seize éléments", "            if longueur < 24 {", "            if longueur < 16 {"),
    ("tri", "tris", "médiane de neuf dès soixante-quatre", "            if longueur > 128 {", "            if longueur > 64 {"),
    ("tri", "tris", "égaux du pivot jamais mis à gauche", "if !gauche && premier > 0 && !self.c(premier - 1, premier) {", "if false {"),
    ("tri", "tris", "plage déjà partagée non reconnue", "            if deja {", "            if false {"),
    ("tri", "tris", "abandon après quatre déplacements", "                if compte == 8 {", "                if compte == 4 {"),
    ("tri", "tris", "quatrième élément inséré sans comparaison au premier", "        self.inserer(&[a, b, c], d);", "        self.inserer(&[b, c], d);"),
    # Relecture : l'état gardé après une erreur, que seules les pannes montrent.
    ("demo", "pannes", "navette réessayée après un échec", "                Err(_) => return false,",
     "                Err(_) => {\n                    self.navette_essaye = false;\n                    return false;\n                }"),
    ("demo", "pannes", "programmes de la caméra réessayés après un échec", "        self.camera_demo_essaye = true;\n        self.programmes_demo().is_ok()",
     "        self.camera_demo_essaye = self.programmes_demo().is_ok();\n        self.camera_demo_essaye"),
    ("mod", "pannes", "taille du tableau de bord notée avant sa vue", "            self.cockpit_vue = None;\n            if let Some(texture) = &self.cockpit_texture {",
     "            self.cockpit_w = w;\n            self.cockpit_h = h;\n            self.cockpit_vue = None;\n            if let Some(texture) = &self.cockpit_texture {"),
    ("mod", "pannes", "taille de la fenêtre notée avant ses cibles", "        let d3d = self.d3d.clone();\n        d3d.om_set_render_targets(self.commandes()?, &[], None);",
     "        (self.largeur, self.hauteur) = (w, h);\n        let d3d = self.d3d.clone();\n        d3d.om_set_render_targets(self.commandes()?, &[], None);"),
    # Relecture : valeurs limites.
    ("image", "limites", "nombre de sas arrondi", ".take(usize::try_from(entier(sas)).unwrap_or(0))", ".take(sas.round().max(0.) as usize)"),
    ("image", "limites", "secteur négatif pris pour le premier", "let cartes = &t.cartes[usize::from(o.secteur != 0)];", "let cartes = &t.cartes[usize::from(o.secteur > 0)];"),
    ("mod", "limites", "matière arrondie vers le bas", "fn entier(x: f32) -> i32 {\n    x as i32\n}", "fn entier(x: f32) -> i32 {\n    x.floor() as i32\n}"),
    ("mod", "limites", "matière arrondie au plus proche", "fn entier(x: f32) -> i32 {\n    x as i32\n}", "fn entier(x: f32) -> i32 {\n    x.round() as i32\n}"),
]

# Changements sans effet, à ne pas prendre pour des fautes : le banc ne doit
# justement rien y voir.
EQUIVALENTES = [
    # Les rangs de service sont tous différents : pas d'égalité à départager.
    ("mod", "ressources", "la dernière des plus anciennes chassée", "entree.dernier < dernier", "entree.dernier <= dernier"),
    # Le maillage de la navette est toujours le même, au-delà de 2 000 triangles.
    ("mod", "exterieurs", "navette de moins de 2 000 triangles refusée", "if !(1550..=navette::BUDGET_TRIANGLES).contains(&total) {", "if !(2000..=navette::BUDGET_TRIANGLES).contains(&total) {"),
]

choix = re.compile(os.environ.get("FAUTE", ""))
copie = dest / "copie"
copie.mkdir()
for nom in subprocess.run(["git", "ls-files", "-co", "--exclude-standard"], cwd=racine, check=True,
                          capture_output=True, text=True).stdout.splitlines():
    (copie / nom).parent.mkdir(parents=True, exist_ok=True)
    subprocess.run(["cp", "-c", racine / nom, copie / nom], check=True)
sources = sorted((copie / "ricochey-natif/src/rendu_dx").glob("*.rs"))


def fichier_de(nom, avant):
    """Seul fichier du moteur qui porte le texte d'origine, une seule fois."""
    places = [(f, f.read_text(encoding="utf-8").count(avant)) for f in sources]
    places = [(f, n) for f, n in places if n]
    assert len(places) == 1 and places[0][1] == 1, f"{nom} : {[(f.name, n) for f, n in places]}"
    return places[0][0]


for _, _, nom, avant, _ in FAUTES + EQUIVALENTES:
    fichier_de(nom, avant)
subprocess.run(["cp", "-cR", cible, dest / "cible"], check=True)
env = os.environ | {"CARGO_TARGET_DIR": str(dest / "cible")}
ressources = dest / "res" / "bonnes"


def jouer(programme, mode, scenario, flux):
    travail = dest / f"travail-fautes-{flux.name}"
    subprocess.run(["rm", "-rf", travail], check=True)
    travail.mkdir()
    arguments = [flux, GRAINE, TAILLE, ressources, travail, scenario]
    return subprocess.run([programme, *([mode] if mode else []), *arguments], stdout=subprocess.DEVNULL,
                          stderr=subprocess.DEVNULL, timeout=900).returncode


def attendu(scenario, courte):
    """Flux de l'original, produit une seule fois par scénario."""
    f = dest / f"attendu{'-courte' if courte else ''}.{scenario}"
    if not f.exists():
        assert jouer(dest / ("temoin-file-courte" if courte else "temoin"), None, scenario, f) == 0
    return f


def compiler():
    subprocess.run(["cargo", "build", "-q", "--release", "--locked", "-p", "ricochey-natif", "--features", "essais",
                    "--example", "rendu_dx_c1"], cwd=copie, env=env, check=True, stderr=subprocess.PIPE)


def differe(scenario):
    courte = scenario.endswith("+")
    scenario = scenario.rstrip("+")
    reference = attendu(scenario, courte)
    obtenu = dest / "obtenu"
    try:
        code = jouer(dest / "cible/release/examples/rendu_dx_c1", "faux-file-courte" if courte else "faux", scenario, obtenu)
    except subprocess.TimeoutExpired:
        return True
    return code != 0 or subprocess.run(["cmp", "-s", reference, obtenu]).returncode != 0


def essayer(_, scenario, nom, avant, apres, attendue):
    fichier = fichier_de(nom, avant)
    origine = fichier.read_text(encoding="utf-8")
    fichier.write_text(origine.replace(avant, apres), encoding="utf-8")
    try:
        compiler()
        vue = differe(scenario)
    except subprocess.CalledProcessError as e:
        # Une faute qui ne compile pas n'a rien prouvé.
        print(f"« {nom} » ne compile pas : {e.stderr.decode(errors='replace')[-600:]}", flush=True)
        return False
    finally:
        fichier.write_text(origine, encoding="utf-8")
    print(f"{'faute' if attendue else 'équivalente'} « {nom} » ({scenario}) : {'détectée' if vue else 'non détectée'}", flush=True)
    return vue == attendue


compiler()
scenarios = sorted({s for _, s, *_ in FAUTES + EQUIVALENTES})
assert not any(differe(s) for s in scenarios), "la copie intacte diffère déjà du témoin"
fautes = [f for f in FAUTES if choix.search(f[2])]
equivalentes = [f for f in EQUIVALENTES if choix.search(f[2])]
justes = sum(essayer(*f, True) for f in fautes)
neutres = sum(essayer(*f, False) for f in equivalentes)
print(f"{justes} fautes détectées sur {len(fautes)} ; {neutres} changements sans effet non vus sur {len(equivalentes)}")
sys.exit(justes != len(fautes) or neutres != len(equivalentes))
