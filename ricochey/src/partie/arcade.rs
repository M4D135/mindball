//! Sept salles d'arcade, jouées seules ou réparties dans le Voyage. Elles
//! n'existent qu'en mémoire : la campagne n'est ni lue ni modifiée.
use super::Partie;
use crate::cloison;
use crate::modes::Mode;
use crate::niveaux::PackNiveaux;
use crate::types::{Bonus, Obstacle, Porte, Section, Texte, Theme, Trou};
use std::f32::consts::PI;

fn salle(
    nom: &'static str,
    longueur: f32,
    (teinte, saturation): (f32, f32),
    mur: &'static str,
    sol: &'static str,
) -> Section {
    Section {
        nom: nom.into(),
        longueur,
        theme: Theme {
            teinte,
            saturation,
            lumiere: "dark".into(),
            mur: mur.into(),
            sol: sol.into(),
            ..Theme::default()
        },
        ..Section::default()
    }
}
fn trou(forme: &'static str, largeur: f32, hauteur: f32) -> Trou {
    Trou {
        forme: forme.into(),
        largeur,
        hauteur,
        ..Trou::default()
    }
}
fn coulissant(t: Trou, amplitude: f32, periode: f32) -> Trou {
    Trou {
        mode: "slider".into(),
        axe: "x".into(),
        amplitude,
        periode,
        ..t
    }
}
fn porte(id: impl Into<Texte>, z: f32, epaisseur: f32, trous: Vec<Trou>) -> Porte {
    Porte {
        id: id.into(),
        z,
        epaisseur,
        trous,
        ..Porte::default()
    }
}
fn capsule(id: &'static str, genre: &'static str, [x, y, z]: [f32; 3]) -> Bonus {
    Bonus {
        id: id.into(),
        genre: genre.into(),
        x,
        y,
        z,
    }
}

/// Six panneaux à briser ouvrent la porte, fermée au départ.
fn sas_prisme() -> Section {
    let couleurs = ["ff67ad", "b98aff", "68dfff", "7fffc4", "ffe66d", "ffac60"];
    let cible = |(i, couleur): (usize, &'static str)| Obstacle {
        id: format!("effacement-{}", i + 1).into(),
        couleur: couleur.into(),
        x: (i as f32 - 2.5) * 112.,
        z: 2350.,
        largeur: 106.,
        hauteur: 337.,
        profondeur: 65.,
        cassable: true,
        vies: 1,
        ..Obstacle::default()
    };
    Section {
        obstacles: couleurs.into_iter().enumerate().map(cible).collect(),
        portes: vec![porte("sortie-effacement", 3470., 150., Vec::new())],
        ..salle(
            "SAS PRISME - EFFACEMENT 6",
            4180.,
            (0.57, 0.60),
            "brushed_steel",
            "checker",
        )
    }
}
/// Chambre de résonance : une capsule hors de l'axe, après le diaphragme.
fn resonance() -> Section {
    let ouverture = coulissant(trou("round", 705., 453.), 66., 3.8);
    Section {
        portes: vec![porte("diaphragme-resonance", 1790., 128., vec![ouverture])],
        bonus: vec![capsule("capsule-ganja", "ganja", [176., -48., 2400.])],
        ..salle(
            "CHAMBRE DE RESONANCE",
            2980.,
            (0.81, 0.71),
            "obsidian_mirror",
            "checker_grid",
        )
    }
}
/// Pont de maintenance : deux lignes laissent un couloir central, et la
/// capsule reste un choix.
fn essaim() -> Section {
    let drone = |ligne: usize, i: usize| {
        let (seconde, moitie) = (ligne == 1, if ligne == 0 { 3 } else { 2 });
        let rang = i as i32 - moitie + i32::from(i as i32 >= moitie);
        let ecart = 120. + (rang.abs() as f32 - 1.) * 79.;
        Obstacle {
            id: format!("essaim-{ligne}-{i}").into(),
            genre: "drone".into(),
            mode: "move_x".into(),
            couleur: if seconde { "ffcb68" } else { "ff9a4b" }.into(),
            x: if rang > 0 { ecart } else { -ecart },
            y: if seconde { 47. } else { -28. },
            z: 1630. + 825. * ligne as f32,
            largeur: 72.,
            hauteur: 106.,
            profondeur: 77.,
            amplitude: 29.,
            vitesse: 1.62,
            // Une ligne se rétracte quand l'autre arrive.
            phase: if seconde { PI } else { 0. },
            cassable: true,
            vies: 2,
            ..Obstacle::default()
        }
    };
    let travers = coulissant(trou("rect", 580., 478.), 69., 3.30);
    Section {
        obstacles: (0..6)
            .map(|i| drone(0, i))
            .chain((0..4).map(|i| drone(1, i)))
            .collect(),
        portes: vec![porte("ecoutille-essaim", 3540., 162., vec![travers])],
        bonus: vec![capsule("inverseur", "pierce", [0., 0., 630.])],
        ..salle(
            "PONT DE MAINTENANCE - ESSAIM",
            4270.,
            (0.32, 0.65),
            "riveted_steel",
            "grid",
        )
    }
}
/// Deux balises en vis-à-vis : la première prise oriente le secteur suivant.
fn observatoire() -> Section {
    Section {
        statut: "serre-voyage".into(),
        portes: vec![porte(
            "polarites",
            2260.,
            144.,
            vec![trou("rect", 620., 480.)],
        )],
        bonus: vec![
            capsule("balise-azur", "shield", [-235., 0., 960.]),
            capsule("balise-ambre", "x2", [235., 0., 960.]),
        ],
        ..salle(
            "OBSERVATOIRE",
            3100.,
            (0.54, 0.68),
            "obsidian_mirror",
            "grid",
        )
    }
}
/// Quatre lames mobiles puis une cloison de briques.
fn dephaseur() -> Section {
    let barrette = |i: usize| {
        let (impaire, k) = (i % 2 == 1, i as f32);
        Obstacle {
            id: format!("dephaseur-{i}").into(),
            mode: "move_y".into(),
            couleur: if impaire { "56e5ff" } else { "b486ff" }.into(),
            x: if impaire { -288. } else { 288. },
            y: if i < 2 { -127. } else { 127. },
            z: 1470. + 365. * k,
            largeur: 146.,
            hauteur: 73.,
            profondeur: 130.,
            amplitude: 48.,
            vitesse: 1.6,
            phase: 0.5 * k,
            cassable: true,
            vies: 2,
            ..Obstacle::default()
        }
    };
    let mut s = Section {
        portes: vec![
            porte(
                "dephaseur-entree",
                930.,
                122.,
                vec![trou("round", 602., 460.)],
            ),
            porte(
                "dephaseur-sortie",
                3100.,
                125.,
                vec![trou("rect", 622., 476.)],
            ),
        ],
        obstacles: (0..4).map(barrette).collect(),
        ..salle(
            "DÉPHASEUR",
            3940.,
            (0.79, 0.68),
            "riveted_steel",
            "checker_grid",
        )
    };
    cloison::ajouter(&mut s);
    s
}
/// Six anneaux traversables dans de vraies cloisons, chacun incliné.
fn vortex() -> Section {
    let largeurs = [520., 596., 670., 545., 658., 576.];
    let hauteurs = [510., 510., 425., 512., 439., 512.];
    let boucle = |i: usize| {
        let k = i as f32;
        let ouverture = Trou {
            phase: 0.71 * k,
            rotation: if i.is_multiple_of(2) {
                11. * k
            } else {
                -8. * k
            },
            ..coulissant(
                trou("round", largeurs[i], hauteurs[i]),
                28. + 5. * k,
                3.1 + 0.29 * k,
            )
        };
        porte(
            format!("vortex-{}", i + 1),
            760. + 580. * k,
            114. + (i % 3) as f32 * 15.,
            vec![ouverture],
        )
    };
    Section {
        portes: (0..6).map(boucle).collect(),
        ..salle("VORTEX", 4300., (0.10, 0.68), "brushed_steel", "grid")
    }
}
fn horizon() -> Section {
    let mut s = Section {
        portes: vec![porte(
            "horizon-hublot",
            1280.,
            144.,
            vec![trou("round", 746., 510.)],
        )],
        ..salle("HORIZON", 2900., (0.14, 0.68), "brushed_steel", "checker")
    };
    s.theme.lumiere = "bright".into();
    s
}

pub(super) fn salles() -> [Section; 7] {
    [
        sas_prisme(),
        resonance(),
        essaim(),
        observatoire(),
        dephaseur(),
        vortex(),
        horizon(),
    ]
}

impl Partie {
    pub fn demarrer_arcade(&mut self) -> bool {
        self.nettoyer_arcade();
        self.decor.pack = PackNiveaux {
            titre: "Effacement 6".into(),
            sections: salles().into(),
        };
        self.decor.infini = false;
        self.decor.indice = 0;
        self.salle_arcade = true;
        self.polarite = 0;
        self.charge_prise_archive = false;
        self.balises_rangees = false;
        self.choc_coque_tick = 0;
        self.ouverture_boss_tick = 0;
        self.ancres = [0, 1, 2, 3, 4, 5, 6];
        self.voyage_long = false;
        self.pose_forcee = false;
        self.regler_difficulte(1);
        self.lancer(b"RICOCHEY-ARCADE-EFFACEMENT-6", Mode::EPISODE_1, 0);
        true
    }
    pub fn arcade(&self) -> bool {
        self.salle_arcade
    }
    /// Plateau d'adresse : la raquette ne peut pas dépasser les cibles
    /// encore fermées.
    pub fn avance_suspendue(&self) -> bool {
        self.salle_arcade && !self.sortie_arcade && self.etat().travel >= 1570.
    }
    /// Porte du sas grande ouverte.
    pub fn sortie_arcade(&self) -> bool {
        self.salle_arcade && self.sortie_arcade
    }
    /// Panneaux du sas déjà brisés ; tous le sont une fois le sas quitté.
    pub fn cibles_arcade(&self) -> i32 {
        if !self.salle_arcade {
            0
        } else if self.decor.indice > 0 {
            6
        } else {
            (0..6).filter(|i| self.casse(*i)).count() as i32
        }
    }
    /// Capsule de l'essaim dépassée sans être prise.
    pub fn charge_expiree(&self) -> bool {
        self.salle_arcade && self.decor.indice as i32 >= self.ancres[2] && self.charge_expiree
    }
    pub fn charge_prise(&self) -> bool {
        self.salle_arcade
            && if self.ancre_ici(2) {
                self.simulation.est_pris(0)
            } else {
                self.decor.indice as i32 > self.ancres[2] && self.charge_prise_archive
            }
    }
}
