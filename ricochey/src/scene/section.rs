//! Une section du couloir : coque, décor, portes, obstacles, bonus et aimants,
//! dans l'ordre de dessin de l'original.
use super::{
    Forme, PorteActive, Regard, Scene, Surface, dessin_loot, forme_loot, matiere, opacite_obstacle,
    ouverture, palette_neon, passage, teinte, tempo, v4,
};
use crate::decors::{Plateforme, baie_spatiale};
use crate::effets::{profil_capsule, type_capsule};
use crate::nombres::{borner, lerp_std, max_std, min_std, sinus_cosinus};
use crate::types::{Couleur, Section, est};
use crate::{cloison, portes};
use ferro_rendu::V4;
use std::f32::consts::PI;

/// Matière, éclat et début de section communs aux objets d'une même section.
pub(super) struct Habit {
    surface: V4,
    eclat: f32,
    base: f32,
}
impl Habit {
    fn habiller(&self, o: &mut super::Pose) {
        o.matiere = self.surface;
        o.angles.0[3] = self.eclat;
        o.taille.0[3] = self.base;
    }
}
/// Ce qui se voit d'une section, et ses couleurs.
pub(super) struct Cadre {
    pub slot: usize,
    pub index: i32,
    pub base: f32,
    pub w: f32,
    pub h: f32,
    pub camera: f32,
    pub visible: f32,
    pub loin: f32,
    pub neon: V4,
}

impl Scene {
    pub(super) fn section(
        &mut self,
        regard: &Regard,
        s: &Section,
        index: i32,
        slot: usize,
        base: f32,
    ) {
        use Forme::Bloc;
        let (jeu, o) = (regard.jeu, regard.o);
        let [w, h, raquette, _] = self.vue.monde.0;
        let camera = self.vue.oeil.0[2];
        let lo = base - if slot == 0 { 800. } else { 0. };
        let hi = base + s.longueur;
        let visible = max_std(camera + 2., lo);
        let loin = camera + 11998.;
        if hi <= visible || lo > loin {
            return;
        }
        let t = &s.theme;
        let mat = matiere(s, index);
        self.textures[slot] = mat.nom;
        let lumineux = (!jeu.arcade() && index == 0) || t.lumiere == "bright";
        let ton = if lumineux {
            teinte(t, 0.98, 0.70, 0.)
        } else {
            teinte(t, 0.90, 0.88, 0.)
        };
        let metal = borner((mat.metal - 0.8) * 5., 0., 1.);
        let m = lerp_std(
            max_std(0.92, mat.influence_theme),
            0.3,
            metal * metal * (3. - 2. * metal),
        );
        let [r, v, b, _] = ton.0.map(|c| lerp_std(1., c, m));
        let mut mur = v4(r, v, b, 1.);
        if jeu.arcade() {
            mur.0[0] *= 0.61;
            mur.0[1] *= 0.71;
            mur.0[2] *= 0.82;
        }
        let habit = Habit {
            surface: v4(mat.motif, mat.rugosite, mat.metal, mat.emission),
            eclat: if lumineux {
                1.16
            } else if t.lumiere == "dark" {
                0.74
            } else {
                1.
            },
            base,
        };
        self.reflet.tint[slot] = mur;
        self.reflet.mat[slot] = habit.surface;
        let z = (hi + lo) * 0.5;
        let neon = palette_neon(t, self.vue.ambiance.0[2] != 0.);
        let pulse = if self.vue.ambiance.0[3] > 0.5 {
            0.90
        } else {
            0.90 + 0.28 * (jeu.temps() * 2.1).sin()
        };
        let rail = v4(neon.0[0] * pulse, neon.0[1] * pulse, neon.0[2] * pulse, 1.);
        self.reflet.neon[slot] = v4(rail.0[0], rail.0[1], rail.0[2], s.longueur);
        let damier = ["checker", "disco", "grid"]
            .iter()
            .any(|motif| t.sol.contains(motif));
        let cadre = Cadre {
            slot,
            index,
            base,
            w,
            h,
            camera,
            visible,
            loin,
            neon,
        };
        // Serre et galeries : décors du Mac, que le jeu ne montre pas.
        let galeries = regard.mac && o.galeries;
        let hydro = galeries && s.statut == "serre-voyage";
        let abysses = galeries && t.galerie_abyssale;
        let industriel = galeries && t.atelier_magnetique;
        let fantome = galeries && t.arcade_fantome;
        // La baie spatiale est un vrai passage orbital, pas une vitrine.
        // Windows n'a pas de commutateur : la baie suit le thème.
        let activer_baie = !regard.mac || o.activer_baie;
        let baie = activer_baie && t.baie_spatiale && !abysses && !industriel && !fantome && !hydro;
        let niche = abysses || industriel || fantome || baie;
        let debut_coque = self.objets.len();
        let retrait = if hydro {
            crate::decors::serre::RETRAIT
        } else {
            0.
        };
        let longueur = hi - lo;
        for i in [-1f32, 1.] {
            if !niche {
                let ton = if hydro {
                    v4(0.067, 0.24, 0.16, 1.)
                } else {
                    mur
                };
                let centre = [i * (w + retrait + 2.), 0., z];
                let paroi = self.poser(
                    Bloc,
                    Surface::Paroi,
                    centre,
                    [4., 2. * h, longueur],
                    ton,
                    slot,
                );
                habit.habiller(paroi);
                paroi.ouvertures[0][0].0[0] = s.longueur;
            }
            let bas = i == 1.;
            let centre = [0., i * (h + 2.) - if bas { 3.5 } else { 0. }, z];
            let dalle = self.poser(
                Bloc,
                if bas { Surface::Sol } else { Surface::Paroi },
                centre,
                [2. * (w + retrait), 4., longueur],
                if bas { neon } else { mur },
                slot,
            );
            habit.habiller(dalle);
            dalle.ouvertures[0][0].0[0] = s.longueur;
            // En Dérive, les trois noms passaient tous pour un damier.
            // Conserver le marquage historique de Voyage et du plafond.
            let mut motif = if damier { 1. } else { 0. };
            if bas && jeu.mode() == crate::modes::Mode::INFINI {
                if &*t.sol == "grid" {
                    motif = 0.;
                }
                if &*t.sol == "checker_grid" {
                    motif = 2.;
                }
            }
            dalle.ouvertures[0][1].0[3] = motif;
        }
        for i in [-1f32, 1.] {
            for j in [-1f32, 1.] {
                let centre = [i * (w - 1.), j * (h - 1.), z];
                let arete = self.poser(
                    Bloc,
                    Surface::Ligne,
                    centre,
                    [4.5, 4.5, longueur],
                    rail,
                    slot,
                );
                arete.taille.0[3] = base;
            }
        }
        self.decouper_coque(debut_coque, lo, hi);
        if hydro {
            self.serre(&cadre, s.longueur, o.condensation);
        }
        if baie {
            self.baie(&cadre, s, o.qualite_basse, jeu.plateforme());
        } else if niche {
            self.galerie(&cadre, s, o.lod_atelier);
        }
        if s.statut == "infini" && !niche {
            self.service(&cadre, s);
        }
        let chapitre = jeu.chapitre(index);
        if chapitre >= 3 && jeu.ancre(chapitre, index) {
            self.balises(&cadre, chapitre, jeu.polarite());
        }
        let fin = min_std(hi, loin);
        let (temps, monde) = (jeu.temps(), jeu.monde());
        for (i, g) in s.portes.iter().enumerate() {
            let debut = base + g.z;
            let epaisseur = borner(g.epaisseur, 40., 700.);
            if debut + epaisseur <= visible || debut > fin {
                continue;
            }
            let sortie = if self.vue_axiale {
                self.opacite_sortie(debut, debut + epaisseur, hi)
            } else {
                1.
            };
            // Ne pas écrire de profondeur invisible.
            if sortie <= 0. {
                continue;
            }
            let rang = self.portes.len() as i32;
            let dessin = self.ajouter(Bloc, Surface::Porte, [0., 0., debut], [1.; 3], mur, slot);
            dessin.porte = rang;
            let p = &mut dessin.pose;
            habit.habiller(p);
            if regard.mac {
                super::mac::habiller_trame(g, p);
            }
            // Profondeur du chambranle, pas un angle.
            p.angles.0[3] = epaisseur;
            if o.fondu {
                p.teinte.0[3] = opacite_obstacle(raquette, camera, debut, debut + epaisseur);
            }
            p.teinte.0[3] *= sortie;
            let trous: Vec<_> = g.trous.iter().map(|h| ouverture(h, temps, monde)).collect();
            // Une dalle à plusieurs ouvertures garde l'habillage ordinaire.
            if let ([source], [actuel]) = (&g.trous[..], &trous[..]) {
                if o.repere {
                    p.ouvertures[0][0] = tempo(source, actuel, temps, monde);
                    p.ouvertures[1] = passage(actuel);
                }
                // Oculus de la première manche du Vortex, indépendant de l'aide.
                if regard.mac && i == 0 && jeu.ancre(5, index) && actuel.forme == "round" {
                    p.ouvertures[0][1].0[3] = 1.;
                    p.ouvertures[1] = passage(actuel);
                }
            }
            self.portes.push(PorteActive {
                cle: (slot * 1000 + i) as i32,
                largeur: w,
                hauteur: h,
                epaisseur,
                trous,
            });
        }
        let essaim = jeu.ancre(2, index);
        for (i, b) in s.obstacles.iter().enumerate() {
            let casse = if slot != 0 {
                jeu.casse_apercu(i)
            } else {
                jeu.casse(i)
            };
            if casse || b.z + base + b.profondeur < visible || b.z + base > fin {
                continue;
            }
            let centre = portes::deplacer(b.into(), temps, monde);
            let forme = if est(&b.genre, "bumper") {
                Forme::Rebond
            } else {
                match &*b.forme {
                    "cylinder" => Forme::Cylindre,
                    "sphere" => Forme::Bille,
                    "cone" => Forme::Cone,
                    "pyramid" => Forme::Pyramide,
                    _ => Forme::Brique,
                }
            };
            let c = Couleur::hexa(&b.couleur).unwrap_or_else(|| t.couleur(1.));
            let (x, y) = (centre.x as f32, centre.y as f32);
            let pose = self.poser(
                forme,
                Surface::Obstacle,
                [x, y, base + b.z + b.profondeur * 0.5],
                [b.largeur, b.hauteur, b.profondeur],
                v4(c.r, c.v, c.b, 1.),
                slot,
            );
            pose.angles = v4(b.rotation_x, b.rotation_y, b.angle, 0.);
            habit.habiller(pose);
            let brique = cloison::est_brique(b);
            if brique {
                pose.ouvertures[1][1].0[3] = 1.;
            }
            if o.fondu && !brique {
                let demi = b.profondeur * 0.5;
                let (sa, ca) = sinus_cosinus(b.rotation_y * PI / 180.);
                let (sb, cb) = sinus_cosinus(b.rotation_x * PI / 180.);
                let rayon = demi * (ca * cb).abs()
                    + b.largeur * 0.5 * sa.abs()
                    + b.hauteur * 0.5 * (sb * ca).abs();
                let z = pose.centre.0[2];
                pose.teinte.0[3] = opacite_obstacle(raquette, camera, z - rayon, z + rayon);
            }
            let opacite = pose.teinte.0[3];
            if essaim && b.genre == "drone" && opacite >= 1. {
                let voyant = if jeu.etat().pierce_time > 0. {
                    v4(0.14, 1., 0.73, 1.)
                } else {
                    v4(1., 0.34, 0.075, 1.)
                };
                let nez = base + b.z - 1.8;
                let barre = [b.largeur * 0.60, 4., 2.];
                self.poser(Bloc, Surface::Ligne, [x, y - 14., nez], barre, voyant, slot);
                let socle = [b.largeur * 0.43, 8., 2.];
                let acier = v4(0.10, 0.17, 0.24, 1.);
                self.poser(Bloc, Surface::Fer, [x, y + 11., nez], socle, acier, slot);
            }
        }
        for (i, b) in s.bonus.iter().enumerate() {
            let i = i as i32;
            let serrure = cloison::dependance(s, i);
            let cache = usize::try_from(serrure).is_ok_and(|n| slot != 0 || !jeu.casse(n));
            let pris = slot == 0 && jeu.pris(i);
            if cache || pris || b.z + base < visible || b.z + base > fin {
                continue;
            }
            let genre = type_capsule(&b.genre);
            let profil = profil_capsule(genre);
            let [r, v, bleu, _] = profil.couleur.0;
            let mut c = v4(r, v, bleu, 1.);
            let (objet, temoin) = dessin_loot(regard, genre, profil.capsule);
            let forme = forme_loot(objet.forme);
            if essaim && b.genre == "pierce" {
                c = v4(0.30, 1., 0.78, 1.);
                // Deux anneaux de signalisation latérale, pas d'obstacle.
                for signe in [-1f32, 1.] {
                    let centre = [signe * w * 0.66, -h + 21., b.z + base];
                    self.poser(Bloc, Surface::Ligne, centre, [52., 4., 12.], c, slot);
                }
            }
            let echelle = if jeu.loot_en_vol() { 0.74 } else { 1. };
            let p = self.poser(
                forme,
                Surface::Bonus,
                [b.x, b.y, b.z + base],
                objet.taille.map(|x| x * echelle),
                c,
                slot,
            );
            p.angles = v4(18., -temps * 75., 25., 0.);
            p.matiere = v4(
                if forme == Forme::Capsule { 1. } else { 0. },
                genre as i32 as f32,
                if temoin {
                    0.
                } else {
                    1. + objet.forme as i32 as f32
                },
                0.,
            );
        }
        for b in &s.aimants {
            if b.z + base + 200. < visible || b.z + base > fin {
                continue;
            }
            let k = max_std(0.4, b.taille);
            let centre = [b.x * w / 360., b.y, base + b.z];
            let taille = [100. * k, 100. * max_std(10., b.epaisseur) / 44., 100. * k];
            let angles = v4(b.rotation_x, -b.rotation_y, b.rotation_z, 0.);
            let rouge = v4(1., 0.08, 0.05, 1.);
            self.poser(Forme::Aimant, Surface::Fer, centre, taille, rouge, slot)
                .angles = angles;
            let blanc = v4(0.93, 0.95, 1., 1.);
            self.poser(Forme::Embouts, Surface::Fer, centre, taille, blanc, slot)
                .angles = angles;
        }
        for bord in [-1f32, 1.] {
            let montant = [bord * (w - 4.), 0., hi - 2.];
            self.poser(Bloc, Surface::Ligne, montant, [8., 2. * h, 4.], rail, slot);
            let traverse = [0., bord * (h - 4.), hi - 2.];
            self.poser(Bloc, Surface::Ligne, traverse, [2. * w, 8., 4.], rail, slot);
        }
    }

    /// Voyage : un seul bloc sur toute la section couperait la corde du
    /// virage. La coque de l'aperçu est donc découpée en dix-huit tranches.
    fn decouper_coque(&mut self, debut_coque: usize, lo: f32, hi: f32) {
        let debut = self.vue.oeil.0[3];
        if !(debut > 0. && debut >= lo && debut + 1600. <= hi) {
            return;
        }
        for i in debut_coque..self.objets.len() {
            let mut morceau = self.objets[i];
            let mut de = lo;
            for j in 0..=17 {
                let a = if j == 17 { hi } else { debut + 100. * j as f32 };
                morceau.pose.centre.0[2] = (de + a) * 0.5;
                morceau.pose.taille.0[2] = a - de;
                if j == 0 {
                    self.objets[i] = morceau;
                } else {
                    self.objets.push(morceau);
                }
                de = a;
            }
        }
    }

    /// Décor de service d'une section d'Infini, tiré de sa teinte, de sa
    /// longueur et de son rang : densité, motifs et volumes.
    fn service(&mut self, c: &Cadre, s: &Section) {
        let cle = (s.theme.teinte * 16777216.) as u32
            ^ (s.longueur * 16.) as u32
            ^ (c.index as u32).wrapping_mul(0x9e37_79b9);
        let mut etat = if cle != 0 { cle } else { 1 };
        let mut hasard = || {
            etat ^= etat << 13;
            etat ^= etat >> 17;
            etat ^= etat << 5;
            (etat & 65535) as f32 / 65535.
        };
        let n = 5 + (hasard() * 6.) as i32;
        let [r, v, b, _] = c.neon.0;
        let fer = v4(0.06 + r * 0.10, 0.07 + v * 0.10, 0.10 + b * 0.10, 1.);
        let tube = hasard() > 0.53;
        for i in 0..n {
            let (f, q, y, d, p) = (hasard(), hasard(), hasard(), hasard(), hasard());
            let signe = if f > 0.5 { 1f32 } else { -1. };
            let (hauteur, longueur) = (24. + q * 65., 88. + d * 280.);
            let z0 = c.base + (i as f32 + 0.26 + 0.42 * p) * s.longueur / n as f32;
            if z0 + longueur < c.visible || z0 - longueur > c.loin {
                continue;
            }
            let x = signe * (c.w - 11.);
            let dy = (y - 0.5) * c.h * 1.6;
            let forme = if tube { Forme::Cylindre } else { Forme::Bloc };
            self.poser(
                forme,
                Surface::Fer,
                [x, dy, z0],
                [10., hauteur, longueur],
                fer,
                c.slot,
            );
            let lisere = [3.6, 2.4, longueur * 0.80];
            let centre = [signe * (c.w - 17.), dy, z0];
            self.poser(Forme::Bloc, Surface::Ligne, centre, lisere, c.neon, c.slot);
        }
    }

    /// Voyage : décor vissé aux parois des quatre derniers chapitres. Les
    /// volumes restent hors du gabarit de vol.
    fn balises(&mut self, c: &Cadre, chapitre: i32, polarite: i32) {
        use Forme::Bloc;
        let azur = v4(0.14, 0.72, 1.30, 1.);
        let ambre = v4(1.46, 0.58, 0.13, 1.);
        let acier = v4(0.072, 0.12, 0.18, 1.);
        let choix = if polarite > 0 { ambre } else { azur };
        let (w, h, slot) = (c.w, c.h, c.slot);
        let panneau =
            |scene: &mut Self, x: f32, y: f32, p: f32, hauteur: f32, profondeur: f32, ton: V4| {
                let z0 = c.base + p;
                if z0 + profondeur < c.visible || z0 - profondeur > c.loin {
                    return;
                }
                scene.poser(
                    Bloc,
                    Surface::Fer,
                    [x, y, z0],
                    [11., hauteur, profondeur],
                    acier,
                    slot,
                );
                let lisere = [5., 2.4, profondeur * 0.88];
                scene.poser(Bloc, Surface::Ligne, [x * 0.983, y, z0], lisere, ton, slot);
            };
        for cote in [-1f32, 1.] {
            match chapitre {
                // Deux observatoires optiques et un chemin lumineux.
                3 => {
                    let ton = if cote > 0. { ambre } else { azur };
                    let x = cote * (w - 11.);
                    for i in 0..4 {
                        panneau(self, x, (i as f32 - 1.5) * 36., 1480., 26., 550., ton);
                    }
                    let centre = [cote * w * 0.57, h - 6.5, c.base + 1500.];
                    self.poser(Bloc, Surface::Ligne, centre, [4., 3.8, 1180.], ton, slot);
                }
                // Rubans de données, à la manière d'un écran vectoriel.
                4 => {
                    for i in 0..4 {
                        let (y, p) = ((i as f32 - 1.5) * 77., 1100. + 470. * i as f32);
                        panneau(self, cote * (w - 11.), y, p, 55., 175., choix);
                    }
                }
                // Dents froides et chaudes autour des anneaux du réacteur.
                5 => {
                    for i in 0..5 {
                        let (haut, bas) = if i % 2 != 0 {
                            (azur, ambre)
                        } else {
                            (ambre, azur)
                        };
                        let (x, p) = (cote * (w - 12.), 690. + 710. * i as f32);
                        panneau(self, x, -h * 0.67, p, 38., 172., haut);
                        panneau(self, x, h * 0.67, p, 38., 172., bas);
                    }
                }
                // Lumière fixe, sans éclair de sortie.
                6 => {
                    for i in 0..4 {
                        let ton = v4(1.14, 1.02, 0.78, 1.);
                        panneau(
                            self,
                            cote * (w - 9.),
                            (i as f32 - 1.5) * 64.,
                            1720.,
                            51.,
                            770.,
                            ton,
                        );
                    }
                }
                _ => {}
            }
        }
    }

    /// Baie spatiale : vitrage, meneaux, pylônes et ciel directionnel.
    fn baie(&mut self, c: &Cadre, s: &Section, qualite_basse: bool, plateforme: Plateforme) {
        use Forme::Bloc;
        let graine = (s.theme.teinte * 16777216.) as u32
            ^ (s.longueur * 16.) as u32
            ^ (c.index as u32).wrapping_mul(0x9e37_79b9)
            ^ 0x51a7_c92d;
        let slot = c.slot;
        baie_spatiale::construire(
            c.w,
            c.h,
            c.base,
            s.longueur,
            c.camera,
            c.visible,
            c.loin,
            graine,
            qualite_basse,
            plateforme,
            |d| {
                let p = [d.p.x, d.p.y, d.p.z];
                let t = [d.t.x, d.t.y, d.t.z];
                let o = match d.type_ {
                    baie_spatiale::Element::CielFond => {
                        let o = self.poser(
                            Bloc,
                            Surface::CielSpatial,
                            p,
                            t,
                            v4(0.04, 0.07, 0.14, 1.),
                            slot,
                        );
                        o.matiere.0[0] = if qualite_basse { 1. } else { 0. };
                        o
                    }
                    baie_spatiale::Element::Vitre => {
                        let o = self.poser(
                            Bloc,
                            Surface::Verre,
                            p,
                            t,
                            v4(0.08, 0.19, 0.29, 0.045),
                            slot,
                        );
                        o.matiere.0[0] = -1.;
                        o
                    }
                    baie_spatiale::Element::Meneau => {
                        self.poser(Bloc, Surface::Fer, p, t, v4(0.068, 0.084, 0.108, 1.), slot)
                    }
                    baie_spatiale::Element::Lisere => {
                        self.poser(Bloc, Surface::Ligne, p, t, v4(0.18, 0.62, 0.82, 1.), slot)
                    }
                    baie_spatiale::Element::PyloneMilieu => {
                        let o = self.poser(
                            Bloc,
                            Surface::Fer,
                            p,
                            t,
                            v4(
                                0.085 + 0.05 * d.nuance,
                                0.105 + 0.05 * d.nuance,
                                0.145 + 0.06 * d.nuance,
                                d.alpha,
                            ),
                            slot,
                        );
                        o.angles = v4(d.angles.x, d.angles.y, d.angles.z, 0.);
                        o
                    }
                    baie_spatiale::Element::EclatAnneau => {
                        let o = self.poser(
                            Forme::Pyramide,
                            Surface::Fer,
                            p,
                            t,
                            v4(
                                0.14 + 0.09 * d.nuance,
                                0.18 + 0.10 * d.nuance,
                                0.24 + 0.12 * d.nuance,
                                d.alpha,
                            ),
                            slot,
                        );
                        o.angles = v4(d.angles.x, d.angles.y, d.angles.z, 0.);
                        o
                    }
                    baie_spatiale::Element::BaliseLoin => {
                        let o = self.poser(
                            Bloc,
                            Surface::Fer,
                            p,
                            t,
                            v4(
                                0.19 + 0.06 * d.nuance,
                                0.15 + 0.05 * d.nuance,
                                0.12 + 0.04 * d.nuance,
                                d.alpha,
                            ),
                            slot,
                        );
                        o.angles = v4(d.angles.x, d.angles.y, d.angles.z, 0.);
                        o
                    }
                };
                o.taille.0[3] = c.base;
            },
        );
    }
}
