//! Tableau de bord pendant le vol : plaque du Voyage, compteurs d'Infini,
//! rappels de commande et dialogues de pause ou de fin.
use super::cockpit;
use super::pages::{bilan, imprimer, statut_effacement};
use super::pieces::{bille, bouton_pause, chiffres_led, icone_orientation, largeur_led, remplir};
use super::quartz::Contexte;
use super::toile::{
    Canevas, ENCRE, ORANGE, SOURDINE, VERT, borner, melange, plus_petit, pt, rvb, rvba,
};
use super::{Action, Ecran, Etat, Menu, Vol, Zones};
use ricochey::consigne::{self, Phase, Rappel};
use ricochey::nombres::{arrondi_i32, max, max_std, min, min_std, plafond_i32, plancher_i32};
use ricochey::partie::{Partie, PointVue};
use ricochey::simulation::PAS;
use ricochey::textes::{Texte, texte};
use ricochey::types::V;
use ricochey::types::gabarit::{EPAISSEUR_RAQUETTE, RAYON_BILLE};
use ricochey::{boss, cloison, portes, voyage};

/// `std::max` d'une liste : le premier des plus grands.
fn plus_grand<T: PartialOrd + Copy, const N: usize>(liste: [T; N]) -> T {
    let mut grand = liste[0];
    for x in liste {
        grand = max_std(grand, x);
    }
    grand
}

/// `formatfenetre::focaleAffichee` : une limite de projection, jamais un
/// déplacement de l'œil. Elle garde l'enveloppe de jeu entière à la
/// profondeur de la raquette dans une fenêtre plus haute que large.
pub fn focale_affichee(
    base: f32,
    aspect: f64,
    [demi_largeur, demi_hauteur]: [f64; 2],
    [oeil_x, oeil_y]: [f64; 2],
    profondeur_raquette: f64,
) -> f32 {
    if !(aspect > 0.
        && aspect < 1.
        && demi_largeur > 0.
        && demi_hauteur > 0.
        && profondeur_raquette > 2.)
    {
        return base;
    }
    let x = 0.89 * aspect * demi_hauteur * profondeur_raquette / (demi_largeur + oeil_x.abs());
    let y = 0.89 * demi_hauteur * profondeur_raquette / (demi_hauteur + oeil_y.abs());
    plus_petit([f64::from(base), x, y]) as f32
}

/// Nom de la section du Voyage : celui du boss, de la salle qui ouvre un
/// chapitre, ou une simple traversée.
pub fn titre_voyage(jeu: &Partie, langue: i32) -> &str {
    let tr = |fr, en, es| match langue {
        1 => en,
        2 => es,
        _ => fr,
    };
    if boss::est_boss(jeu.section()) {
        return &jeu.section().nom;
    }
    let chapitre = jeu.chapitre(jeu.etat().stage);
    if !jeu.ancre_ici(chapitre) {
        return tr("TRAVERSÉE", "TRAVERSE", "TRAVESÍA");
    }
    match chapitre {
        0 => tr("EFFACEMENT 6", "WIPEOUT 6", "BORRADO 6"),
        1 => tr("RÉSONANCE", "RESONANCE", "RESONANCIA"),
        2 => tr("ESSAIM", "SWARM", "ENJAMBRE"),
        3 => tr("OBSERVATOIRE", "OBSERVATORY", "OBSERVATORIO"),
        4 => tr("DÉPHASEUR", "PHASE SHIFTER", "DESFASADOR"),
        5 => tr("VORTEX", "VORTEX", "VÓRTICE"),
        6 => tr("HORIZON", "HORIZON", "HORIZONTE"),
        _ => tr("TRAVERSÉE", "TRAVERSE", "TRAVESÍA"),
    }
}

/// Ce que tous les tracés du vol partagent.
struct Vue<'a> {
    c: &'a Canevas<'a>,
    etat: &'a Etat,
    jeu: &'a Partie,
    largeur: f64,
    hauteur: f64,
    portrait: bool,
    w: f32,
    h: f32,
}
impl Vue<'_> {
    fn choisir<T>(&self, debout: T, couche: T) -> T {
        if self.portrait { debout } else { couche }
    }
    fn badge_demo(&self) {
        let (c, w, h) = (self.c, self.choisir(280., 258.), self.choisir(28., 24.));
        let (x, y) = ((self.w - w) * 0.5, self.h - h - 12.);
        c.verre(x, y, w, h, 12, rvb(0.68, 0.71, 0.79), false, 0.73);
        c.centre(
            x + 5.,
            y,
            w - 10.,
            h,
            c.tr(
                "DÉMO · Échap ou clic pour quitter",
                "DEMO · Esc or click to exit",
                "DEMO · Esc o clic para salir",
            ),
            self.choisir(14, 12),
            ENCRE,
            true,
        );
    }
    /// Rappel de commande en bas de la verrière. Il s'efface devant la
    /// raquette rendue : même projection que le tunnel, sans déplacer la
    /// visée ni masquer le verre.
    fn consigne(&self, rappel: &mut Rappel, code: i32, libelle: Option<&str>) {
        let (c, etat, jeu) = (self.c, self.etat, self.jeu);
        if etat.ecran != Ecran::Jeu || etat.demo {
            return;
        }
        let s = jeu.etat();
        let mut alpha = rappel.lire(s.stage, code, s.tick, etat.confort);
        let Some(libelle) = libelle else {
            return;
        };
        if alpha <= 0.002 {
            return;
        }
        // Les deux instruments latéraux gardent leurs gabarits. Debout, le
        // rappel s'arrête aux marges intérieures du cockpit.
        let (h, w): (f32, f32) = (self.choisir(27., 22.), self.choisir(294., 300.));
        let x = (self.w - w) * 0.5;
        let y = self.choisir(self.h - 96., self.h - 64. - h);
        let long = jeu.voyage_long();
        let focale = jeu.focale(long || etat.confort);
        let oeil = if long {
            PointVue {
                x: 0.,
                y: 0.,
                z: s.travel - f64::from(focale),
            }
        } else {
            jeu.vue_securisee(etat.confort)
        };
        let monde = jeu.monde();
        let raquette = s.travel + f64::from(EPAISSEUR_RAQUETTE);
        let z = raquette - oeil.z;
        if z > 2. {
            let demi = jeu.demi_raquette();
            let (demi_d, lw, lh) = (f64::from(demi), f64::from(self.w), f64::from(self.h));
            let aspect = self.largeur / self.hauteur;
            let f = f64::from(focale_affichee(
                focale,
                aspect,
                [monde.x, monde.y],
                [oeil.x, oeil.y],
                z,
            )) / (2. * z);
            let sx = f * lw / max_std(1., monde.y * self.largeur / self.hauteur);
            let sy = f * lh / max_std(1., monde.y);
            let (course_x, course_y) = (
                max_std(40., monde.x - demi_d),
                max_std(40., monde.y - demi_d),
            );
            let bords = [x, x + w, y, y + h].map(f64::from);
            let adoucir = |u: f32| u * u * (3. - 2. * u);
            let visible = |p: V| {
                let debut = jeu.debut_virage();
                if debut > 0. {
                    // Les quatre coins dans le repère du rail, comme le
                    // sommet de la raquette dans le nuanceur.
                    let vue = voyage::pose(oeil.z - debut);
                    let cadre = voyage::pose(raquette - debut);
                    let haut = voyage::V(0., 1., 0.);
                    let (mut gauche, mut droite, mut dessus, mut dessous) = (1e9, -1e9, 1e9, -1e9);
                    for i in [-1f32, 1.] {
                        for j in [-1f32, 1.] {
                            let lx = p.x * course_x + f64::from(i * demi);
                            let ly = -p.y * course_y + f64::from(j * demi);
                            let q = cadre.centre + cadre.droite * lx + haut * ly - vue.centre;
                            let k = z / max_std(2., q.dot(vue.avant));
                            let ex = lw * 0.5 + q.dot(vue.droite) * sx * k;
                            let ey = lh * 0.5 + q.1 * sy * k;
                            gauche = min_std(gauche, ex);
                            droite = max_std(droite, ex);
                            dessus = min_std(dessus, ey);
                            dessous = max_std(dessous, ey);
                        }
                    }
                    let ecart = plus_grand([
                        bords[0] - droite,
                        gauche - bords[1],
                        bords[2] - dessous,
                        dessus - bords[3],
                    ]);
                    return adoucir(borner((ecart - 1.) / 8., 0., 1.) as f32);
                }
                let px = lw * 0.5 + (p.x * course_x - oeil.x) * sx;
                let py = lh * 0.5 + (-p.y * course_y - oeil.y) * sy;
                let (dx, dy) = (demi_d * sx + 1., demi_d * sy + 1.);
                let distance = plus_grand([
                    bords[0] - (px + dx),
                    px - dx - bords[1],
                    bords[2] - (py + dy),
                    py - dy - bords[3],
                ]);
                adoucir(borner(distance / 8., 0., 1.) as f32)
            };
            alpha *= visible(s.paddle.into());
            if s.twin_active {
                alpha *= visible(s.twin_paddle.into());
            }
        }
        if alpha <= 0.002 {
            return;
        }
        c.verre_presence(
            x,
            y,
            w,
            h,
            h * 0.49,
            rvb(0.06, 0.76, 0.79),
            false,
            0.79,
            alpha,
            false,
        );
        c.centre(
            x + 8.,
            y,
            w - 16.,
            h,
            libelle,
            self.choisir(15, 13),
            rvba(ENCRE.r, ENCRE.v, ENCRE.b, alpha * 0.95),
            true,
        );
    }
}

impl Menu {
    pub(super) fn dessiner_vol(
        &mut self,
        ctx: &Contexte,
        [largeur, hauteur]: [f64; 2],
        etat: &Etat,
        jeu: &Partie,
        langue: i32,
    ) {
        let portrait = hauteur > largeur;
        let s = jeu.etat();
        let (w, h): (f32, f32) = if portrait { (440., 956.) } else { (956., 440.) };
        let mut c = Canevas::new(ctx, largeur, hauteur, w.into(), h.into(), langue);
        c.solide = etat.confort || etat.reduire_transparence;
        let c = &c;
        let vue = Vue {
            c,
            etat,
            jeu,
            largeur,
            hauteur,
            portrait,
            w,
            h,
        };
        if etat.demo && etat.plan_exterieur_demo {
            vue.badge_demo();
            return;
        }
        // Horloge de simulation : une pause gèle les effets de présentation.
        cockpit::cadre(
            c,
            w,
            h,
            portrait,
            cockpit::Vol {
                vitesse: s.speed,
                turbo: etat.boost,
                bouclier: s.shield,
                confort: etat.confort,
                palette: etat.palette,
            },
        );
        if jeu.arcade() {
            self.plaque_voyage(&vue);
            let mut zones = Zones(&mut self.zones);
            if etat.ecran == Ecran::Jeu && !etat.demo {
                let (bx, by) = (vue.choisir(186., w - 90.), vue.choisir(782., 18.));
                bouton_pause(c, bx, by, 68., 27.);
                zones.ajouter(c.rect(bx - 6., by - 6., 80, 39), Action::Pause, 0);
            }
            if etat.ecran != Ecran::Jeu {
                bilan(c, portrait, etat, w, h, s, &mut zones, true);
            }
            self.dessiner_focus(ctx);
            return;
        }

        let maintenant = s.tick as f64 * PAS;
        let dt = borner(maintenant - self.horloge, 0., 0.1);
        if maintenant < self.horloge {
            self.dernier_stage = -1;
            (self.dernier_score, self.dernier_combo) = (0, 0);
            self.score = 0.;
            self.oublier_debuts();
        }
        if self.dernier_stage >= 0 && s.stage != self.dernier_stage {
            self.debut_stage = maintenant;
            self.impact = max_std(0.4, self.impact);
        }
        if s.score > self.dernier_score {
            self.debut_score = maintenant;
        }
        if s.combo > self.dernier_combo {
            self.debut_combo = maintenant;
        }
        self.score = min_std(
            f64::from(s.score),
            self.score + ((f64::from(s.score) - self.score) * 7. + 240.) * dt,
        );
        self.horloge = maintenant;
        self.dernier_stage = s.stage;
        self.dernier_score = s.score;
        self.dernier_combo = s.combo;
        let pouls =
            |debut: f64, duree: f64| borner(1. - (maintenant - debut) / duree, 0., 1.) as f32;
        let pouls_score = if etat.confort {
            0.
        } else {
            pouls(self.debut_score, 0.30)
        };
        let pouls_combo = if etat.confort {
            0.
        } else {
            pouls(self.debut_combo, 0.35)
        };
        let (banniere, parfait) = (pouls(self.debut_stage, 1.8), pouls(self.debut_parfait, 0.9));
        let score_lisse = self.score as f32;
        let agrandi: f32 = if etat.grand_hud { 1.20 } else { 1. };
        if !etat.confort {
            // L'alerte ne change ni l'exposition ni la couleur de la
            // verrière : quatre courts traits sur la coque, moins de 1 % de
            // l'image.
            let force = plus_grand([self.impact, self.danger, self.victoire]);
            if force > 0. {
                let teinte = if self.danger > 0. {
                    rvba(
                        1.,
                        if etat.palette { 0.68 } else { 0.33 },
                        0.18,
                        0.39 * force,
                    )
                } else if self.victoire > 0. {
                    rvba(0.47, 0.88, 0.72, 0.32 * force)
                } else {
                    rvba(0.34, 0.78, 1., 0.31 * force)
                };
                for bord in [0.18f32, 0.73] {
                    c.boite(3, h * bord, 3, h * 0.09, teinte);
                    c.boite(w - 6., h * bord, 3, h * 0.09, teinte);
                }
            }
        }

        let (haut, gauche): (f32, f32) = (vue.choisir(72., 20.), vue.choisir(22., 47.));
        let police_section = arrondi_i32(vue.choisir(20f32, 14.) * agrandi);
        let section = remplir(
            texte(Texte::StageFormat, langue),
            &[&s.stage.wrapping_add(1).to_string()],
        );
        let rayon_vie = min(
            vue.choisir(15f32, 9.) * agrandi,
            vue.choisir(96f32, 270.) / (2.16 * ricochey::nombres::borner(s.lives, 5, 9) as f32),
        );
        let vie_y = haut + police_section as f32 + vue.choisir(25., 15.);
        let vies = min(s.lives, 9);
        let bloc_vies = plus_grand([106., rayon_vie * 2.16 * max(5, vies) as f32 + 10.]);
        c.verre(
            gauche - 6.,
            haut - 6.,
            bloc_vies,
            vie_y - haut + rayon_vie + 12.,
            14,
            rvb(0.06, 0.76, 0.79),
            false,
            0.72,
        );
        c.centre(
            gauche,
            haut,
            bloc_vies - 12.,
            police_section as f32 + 3.,
            &section,
            police_section,
            ENCRE,
            true,
        );
        for vie in 0..max(5, vies) {
            bille(
                c,
                gauche + rayon_vie + vie as f32 * rayon_vie * 2.16,
                vie_y,
                rayon_vie,
                vie < vies,
            );
        }
        if s.shield {
            let largeur_bouclier = max(5, vies) as f32 * rayon_vie * 2.16 + 6.;
            c.bordure(
                gauche - 4.,
                vie_y - rayon_vie - 4.,
                largeur_bouclier,
                rayon_vie * 2. + 8.,
                rvba(0.0, 0.9, 1.0, 0.75),
                1.5,
            );
        }
        if s.score_multiplier_time > 0. {
            let badge_y = vie_y + rayon_vie + 9.;
            c.verre(gauche, badge_y, 76, 20, 10, ORANGE, false, 0.80);
            c.centre(
                gauche,
                badge_y,
                76,
                20,
                &remplir(
                    texte(Texte::MultiplierFormat, langue),
                    &[&plafond_i32(s.score_multiplier_time).to_string()],
                ),
                10,
                rvb(1.0, 0.85, 0.35),
                true,
            );
        }

        let mut zones = Zones(&mut self.zones);
        {
            let x = vue.choisir((w - 54.) * 0.5, w * 0.5 - 112.);
            let y: f32 = vue.choisir(15., 20.);
            c.verre(x, y, 54, 22, 11, rvb(0.06, 0.76, 0.79), false, 0.80);
            c.texte(x + 8., y + 5., "D", 8, SOURDINE, true);
            icone_orientation(c, x + 33., y + 4., portrait, rvba(0.0, 0.72, 0.65, 0.72));
            zones.ajouter(c.rect(x, y, 54, 22), Action::Orientation, 0);
        }

        let temps = format!("{:03}", borner(plancher_i32(s.stage_time), 0, 999));
        let hauteur_temps = vue.choisir(34f32, 18.) * agrandi;
        let largeur_temps = largeur_led(temps.len() as i32, hauteur_temps);
        let urgent = !etat.confort && s.stage_time < 10.;
        let alerte = if urgent {
            0.5 + 0.5 * (s.stage_time * 9.).sin()
        } else {
            0.
        };
        let braise = rvb(1.0, 0.28, 0.02);
        let couleur_temps = if urgent {
            melange(braise, rvb(1.0, 0.02, 0.02), alerte)
        } else {
            braise
        };
        let droite: f32 = vue.choisir(22., 26.);
        let temps_x = w - droite - largeur_temps;
        c.verre(
            temps_x - 8.,
            haut - vue.choisir(16., 13.),
            largeur_temps + 16.,
            hauteur_temps + vue.choisir(25., 22.),
            13,
            ORANGE,
            false,
            0.72,
        );
        let etiquette = rvba(0.52, 0.62, 0.66, 0.85);
        c.texte(
            temps_x,
            haut - vue.choisir(12., 9.),
            c.tr("TEMPS", "TIME", "TIEMPO"),
            vue.choisir(9, 8),
            etiquette,
            true,
        );
        chiffres_led(c, temps_x, haut + 2., &temps, hauteur_temps, couleur_temps);
        if s.combo > 1 {
            let police = arrondi_i32(16. * (1. + 0.45 * pouls_combo));
            let couleur = melange(ORANGE, rvb(1.0, 0.95, 0.6), pouls_combo);
            c.verre(
                w - 87.,
                haut + hauteur_temps + 11.,
                68,
                24,
                12,
                ORANGE,
                false,
                0.72,
            );
            c.centre(
                w - 87.,
                haut + hauteur_temps + 11.,
                68,
                24,
                &format!("×{}", s.combo),
                police,
                couleur,
                true,
            );
        }

        let montre = min(s.score, arrondi_i32(score_lisse));
        let score = format!("{:03}", borner(montre, 0, 9_999_999));
        let hauteur_score = min(
            vue.choisir(26f32, 18.) * agrandi * (1. + 0.09 * pouls_score),
            vue.choisir(149f32, 188.) / (0.88 * score.len() as f32),
        );
        let largeur_score = largeur_led(score.len() as i32, hauteur_score);
        let score_y: f32 = vue.choisir(78., 23.);
        let score_x = vue.choisir((w - largeur_score) * 0.5, temps_x - largeur_score - 34.);
        let couleur_score = if s.speed > 900. {
            rvb(1.0, 0.42, 0.0)
        } else {
            rvb(1.0, 0.10, 0.06)
        };
        let record = etat.records[borner(etat.mode, 0, 4) as usize];
        let battu = record > 0 && s.score > record;
        let panneau_score = plus_grand([largeur_score + 15., 80.]);
        let gauche_score = score_x + largeur_score * 0.5 - panneau_score * 0.5;
        c.verre(
            gauche_score,
            score_y - vue.choisir(7., 16.),
            panneau_score,
            hauteur_score + vue.choisir(14., 22.),
            14,
            ORANGE,
            false,
            0.76,
        );
        if !portrait {
            let (libelle, couleur) = if battu {
                let t = if etat.confort {
                    0.5
                } else {
                    0.5 + 0.5 * (s.stage_time * 6.).sin()
                };
                (
                    texte(Texte::NewRecord, langue),
                    melange(rvb(1.0, 0.78, 0.10), rvb(1.0, 1.0, 0.72), t),
                )
            } else {
                ("SCORE", etiquette)
            };
            c.centre(
                gauche_score,
                score_y - 12.,
                panneau_score,
                11,
                libelle,
                8,
                couleur,
                true,
            );
        }
        chiffres_led(c, score_x, score_y, &score, hauteur_score, couleur_score);
        if parfait > 0.01 {
            let alpha = min(1.0, parfait * 1.6);
            c.verre_presence(
                (w - 260.) * 0.5,
                // L'original multiplie H (float) par .36 (double) pour le
                // verre, puis par .36f pour le texte centré.
                vue.choisir(f64::from(h) * 0.36, 143.),
                260,
                32,
                16,
                ORANGE,
                true,
                0.72,
                alpha,
                false,
            );
            c.centre(
                (w - 260.) * 0.5,
                vue.choisir(h * 0.36, 143.),
                260,
                32,
                texte(Texte::Perfect, langue),
                if etat.confort {
                    24
                } else {
                    arrondi_i32(24. + 5. * parfait)
                },
                rvba(1.0, 0.95, 0.55, alpha),
                true,
            );
        }
        if banniere > 0.01 {
            let entree = ricochey::nombres::borner((1. - banniere) * 6., 0., 1.);
            let alpha = min(1.0, banniere * 2.6) * entree;
            let y = vue.choisir(h * 0.27, 96.)
                - if etat.confort {
                    0.
                } else {
                    (1. - entree) * 26.
                };
            c.verre_presence(
                (w - 340.) * 0.5,
                y,
                340,
                44,
                21,
                rvb(0.06, 0.76, 0.79),
                false,
                0.68,
                alpha,
                false,
            );
            c.centre(
                (w - 340.) * 0.5,
                y,
                340,
                44,
                &section,
                34,
                rvba(0.85, 0.94, 1.0, alpha),
                true,
            );
        }

        {
            let mut x: f32 = if s.score_multiplier_time > 0. {
                gauche + 84.
            } else {
                16.
            };
            let y: f32 = vue.choisir(150., 76.);
            let mut pastille = |cle: Texte, couleur| {
                let libelle = texte(cle, langue);
                let largeur = 14. + 8.2 * libelle.len() as f32;
                c.verre(x, y, largeur, 22, 11, couleur, false, 0.80);
                c.centre(x, y + 4., largeur, 14, libelle, 11, couleur, true);
                x += largeur + 8.;
            };
            if s.glue_arm_time > 0. || s.ball_stuck {
                pastille(Texte::ChipGlue, rvb(0.90, 0.80, 0.30));
            }
            if s.pierce_time > 0. {
                pastille(Texte::ChipPierce, rvb(1.0, 0.60, 1.0));
            }
            if s.fast_time > 0. {
                pastille(Texte::ChipFast, rvb(1.0, 0.40, 0.30));
            }
            if s.twin_active {
                pastille(Texte::ChipTwin, rvb(1.0, 0.72, 0.35));
            }
        }

        let rappel = &mut self.rappel;
        if s.service_differe {
            let aide = c.tr(
                "Replace la raquette",
                "Reposition the paddle",
                "Recoloca la pala",
            );
            vue.consigne(rappel, 100, Some(aide));
        } else if s.ball_stuck {
            let aide = c.tr(
                "Relance · Espace ou A",
                "Serve · Space or A",
                "Lanza · Espacio o A",
            );
            vue.consigne(rappel, 101, Some(aide));
        } else if s.stage == 0 && etat.vol == Vol::Infini && s.tick < 530 {
            let aide = c.tr(
                "Viser : souris · Avancer : Espace",
                "Aim: mouse · Drive: Space",
                "Apuntar: ratón · Avanzar: Espacio",
            );
            vue.consigne(rappel, 102, Some(aide));
        } else {
            vue.consigne(rappel, 0, None);
        }

        if !etat.demo {
            let croix = rvba(0.035, 0.010, 0.012, 0.96);
            c.verre_presence(6, 6, 28, 28, 14, rvb(1., 0.25, 0.19), true, 0.94, 1., true);
            c.ligne(&[pt(14.72, 14.72), pt(25.28, 25.28)], croix, 2);
            c.ligne(&[pt(25.28, 14.72), pt(14.72, 25.28)], croix, 2);
            zones.ajouter(c.rect(2, 2, 36, 36), Action::Menu, 0);
            let (px, py): (f32, f32) = (vue.choisir(186., 442.), vue.choisir(782., 16.));
            let (pw, ph): (f32, f32) = (vue.choisir(68., 72.), vue.choisir(26., 32.));
            bouton_pause(c, px, py, pw, ph);
            zones.ajouter(
                c.rect(px - 6., py - 6., pw + 12., ph + 12.),
                Action::Pause,
                0,
            );
        } else {
            vue.badge_demo();
        }
        if !etat.demo && etat.ecran != Ecran::Jeu {
            // Aucun clic ne traverse un écran de fin ou de pause.
            zones.0.clear();
            bilan(c, portrait, etat, w, h, s, &mut zones, false);
        }
        self.dessiner_focus(ctx);
    }

    /// Plaque haute du Voyage : nom de la section, progression de la salle
    /// ou du boss, et le rappel qui convient à l'instant.
    fn plaque_voyage(&mut self, vue: &Vue) {
        let (c, etat, jeu) = (vue.c, vue.etat, vue.jeu);
        let s = jeu.etat();
        let (x, y): (f32, f32) = (vue.w * 0.5 - 142., vue.choisir(28., 18.));
        let accent = rvb(0.98, 0.38, 0.70);
        let n = jeu.cibles_arcade();
        let chapitre = jeu.chapitre(s.stage);
        let ancre = jeu.ancre_ici(chapitre);
        let section = jeu.section();
        let est_boss = boss::est_boss(section);
        let progression = est_boss || (ancre && (chapitre == 0 || chapitre == 2));
        let haut: f32 = if progression { 48. } else { 26. };
        let statut = statut_effacement(jeu, etat, n);
        let retenue = !statut.is_empty();
        c.verre(x, y, 284, haut, 13, accent, false, 0.80);
        c.centre(
            x,
            y + if retenue { 1. } else { 3. },
            284,
            if retenue { 19 } else { 21 },
            titre_voyage(jeu, c.langue),
            if retenue { 15 } else { 17 },
            ENCRE,
            true,
        );
        c.centre(
            x + 237.,
            y + 5.,
            43,
            16,
            &format!("{} / {}", s.stage.wrapping_add(1), jeu.nombre_sections()),
            9,
            SOURDINE,
            true,
        );
        if retenue {
            c.centre(x + 8., y + 27., 268, 18, &statut, 13, ENCRE, true);
        }
        if chapitre == 0 && ancre {
            for k in 0..6 {
                let ligne = y + if retenue { 21. } else { 31. };
                c.capsule(
                    x + 31. + (k * 38) as f32,
                    ligne,
                    30,
                    if retenue { 5. } else { 12. },
                    if k < n {
                        accent
                    } else {
                        rvb(0.11, 0.065, 0.21)
                    },
                );
                c.capsule(
                    x + 34. + (k * 38) as f32,
                    ligne + 1.,
                    24,
                    1,
                    rvba(0.86, 0.57, 0.95, 0.64),
                );
            }
        }
        let (cibles_boss, requis_boss) = if est_boss {
            (jeu.noyaux_detruits(), boss::requis(section))
        } else {
            (0, 0)
        };
        let passage_boss = est_boss
            && section.portes.first().is_some_and(|porte| {
                porte.trous.iter().any(|trou| {
                    let ouvert = portes::ouvrir(trou.into(), jeu.temps(), jeu.monde());
                    portes::admet(ouvert, V::NUL, RAYON_BILLE)
                })
            });
        let alternateur = cloison::est_prisme(section);
        let profondeur_mur = if alternateur {
            cloison::Z_PRISME
        } else {
            cloison::Z
        };
        let mur = cloison::presente(section)
            && s.travel > f64::from(profondeur_mur - 2600.)
            && s.travel < f64::from(profondeur_mur + cloison::EPAISSEUR);
        let breche = mur
            && (section.obstacles.iter().enumerate())
                .any(|(i, o)| cloison::est_brique(o) && jeu.casse(i));
        let phase = consigne::lire(consigne::Etat {
            bille_collee: s.ball_stuck,
            premier_sas: chapitre == 0 && ancre,
            sas_initial_ouvert: jeu.sortie_arcade(),
            boss: est_boss,
            sas_boss_passable: passage_boss,
            cibles: if est_boss { cibles_boss } else { n },
            volees: s.volleys,
            requis: requis_boss,
            cloison_briques: mur,
            breche,
        });
        let mut aide = match phase {
            Phase::Viser => Some(c.tr(
                "Suis la bille · souris ou stick",
                "Track the ball · mouse or stick",
                "Sigue la bola · ratón o stick",
            )),
            Phase::Renvoyer => Some(c.tr(
                "Renvoie la bille sur les cibles",
                "Return the ball at the targets",
                "Devuelve la bola a los blancos",
            )),
            Phase::Relancer => Some(c.tr(
                "RELANCE · ESPACE OU A",
                "SERVE · SPACE OR A",
                "LANZA · ESPACIO O A",
            )),
            Phase::Avancer if est_boss => Some(c.tr(
                "AVANCE · ESPACE OU A",
                "DRIVE · SPACE OR A",
                "AVANZA · ESPACIO O A",
            )),
            Phase::Avancer => Some(c.tr(
                "SAS OUVERT · ESPACE OU A",
                "AIRLOCK OPEN · SPACE OR A",
                "ESCLUSA ABIERTA · ESPACIO O A",
            )),
            Phase::SasInitial => {
                if retenue {
                    None
                } else {
                    Some(c.tr(
                        "Le sas s’ouvre",
                        "The airlock is opening",
                        "Se abre la esclusa",
                    ))
                }
            }
            Phase::Duel => Some(c.tr(
                "RENVOIE LA BILLE SUR LES MODULES",
                "RETURN THE BALL AT THE MODULES",
                "DEVUELVE LA BOLA A LOS MÓDULOS",
            )),
            Phase::MurBriques | Phase::Breche if alternateur => Some(c.tr(
                "PASSE EN HAUT · BONUS SOUS LES BRIQUES",
                "GO HIGH · BONUSES BELOW",
                "PASA ARRIBA · BONOS ABAJO",
            )),
            Phase::Breche => Some(c.tr(
                "PASSE PAR LA BRÈCHE",
                "THROUGH THE BREACH",
                "CRUZA POR LA BRECHA",
            )),
            Phase::MurBriques => Some(c.tr(
                "CASSE LES BRIQUES",
                "BREAK THE BRICKS",
                "ROMPE LOS LADRILLOS",
            )),
            Phase::Normale | Phase::SasBossOuvre => None,
        };
        let service = jeu.voyage_long() && s.service_differe;
        if service {
            aide = Some(c.tr(
                "Déplace la raquette pour servir",
                "Move the paddle to serve",
                "Mueve la pala para sacar",
            ));
        }
        let charge = jeu.charge_prise() || jeu.charge_expiree();
        let txt = match chapitre {
            _ if !ancre => None,
            6 => Some(c.tr("Vers la lumière", "Into the light", "Hacia la luz")),
            5 => Some(c.tr("Suis les anneaux", "Thread the rings", "Cruza los anillos")),
            4 if jeu.polarite() < 0 => Some(c.tr("Voie azur", "Azure route", "Ruta azul")),
            4 if jeu.polarite() > 0 => Some(c.tr("Voie ambre", "Amber route", "Ruta ámbar")),
            4 => Some(c.tr("Voie neutre", "Neutral route", "Ruta neutra")),
            3 => Some(c.tr(
                "Azur à gauche · Ambre à droite",
                "Azure left · Amber right",
                "Azul izq. · Ámbar der.",
            )),
            2 if s.pierce_time > 0. => {
                Some(c.tr("Percée active", "Pierce active", "Perforación activa"))
            }
            2 if charge => Some(c.tr(
                "Franchis la formation",
                "Through the formation",
                "Cruza la formación",
            )),
            2 => Some(c.tr(
                "Capte la charge avec la raquette",
                "Catch the charge with the paddle",
                "Captura la carga con la pala",
            )),
            1 => Some(c.tr("Suis la bille", "Follow the ball", "Sigue la bola")),
            _ => None,
        };
        if ancre && chapitre == 2 {
            c.capsule(x + 30., y + 33., 224, 6, rvb(0.13, 0.23, 0.28));
            if s.pierce_time > 0. {
                c.capsule(
                    x + 30.,
                    y + 33.,
                    224. * borner(s.pierce_time / 7., 0., 1.),
                    6,
                    rvb(0.24, 1., 0.72),
                );
            }
        }
        if est_boss {
            let statut = if passage_boss {
                c.tr("SAS OUVERT", "AIRLOCK OPEN", "ESCLUSA ABIERTA")
                    .to_owned()
            } else if cibles_boss == requis_boss {
                c.tr("OUVERTURE DU SAS", "AIRLOCK OPENING", "ABRIENDO LA ESCLUSA")
                    .to_owned()
            } else {
                imprimer(
                    c.tr("MODULES  %d / %d", "MODULES  %d / %d", "MÓDULOS  %d / %d"),
                    &[&cibles_boss.to_string(), &requis_boss.to_string()],
                )
            };
            c.centre(
                x,
                y + 29.,
                284,
                20,
                &statut,
                14,
                if passage_boss { VERT } else { ENCRE },
                true,
            );
        }
        let valeur = if chapitre == 2 {
            i32::from(s.pierce_time > 0.) * 2 + i32::from(charge)
        } else {
            0
        };
        let code = if service {
            90
        } else if aide.is_some() {
            phase as i32 + 1
        } else if txt.is_some() {
            50 + chapitre * 4 + valeur
        } else {
            0
        };
        vue.consigne(&mut self.rappel, code, aide.or(txt));
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn focale_bornee_debout_seulement() {
        // Fenêtre couchée, ou raquette trop proche : la focale du jeu.
        assert_eq!(
            focale_affichee(900., 1.5, [462., 260.], [0., 0.], 800.),
            900.
        );
        assert_eq!(focale_affichee(900., 0.6, [462., 260.], [0., 0.], 2.), 900.);
        assert_eq!(
            focale_affichee(900., f64::NAN, [462., 260.], [0., 0.], 800.),
            900.
        );
        let debout = focale_affichee(900., 0.46, [462., 260.], [30., -20.], 800.);
        let x = 0.89 * 0.46 * 260. * 800. / (462. + 30.);
        assert_eq!(debout, x as f32);
    }

    #[test]
    fn listes() {
        assert_eq!(plus_grand([1., 3., 2.]), 3.);
        // Comme `std::max`, un NaN en tête reste, ailleurs il est ignoré.
        assert!(plus_grand([f64::NAN, 1.]).is_nan());
        assert_eq!(plus_grand([1., f64::NAN]), 1.);
    }
}
