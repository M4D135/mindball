//! Vues du joueur dans le repère du décor.
use super::{Partie, decor::Decor};
use ferro_arcade::camera::Camera;
pub use ferro_arcade::camera::{PointVue, VueSasMobile};

impl Partie {
    /// Distance de l'œil à la raquette.
    pub fn focale(&self, confort: bool) -> f32 {
        ferro_arcade::fenetre::ferro_focale(
            self.monde().y as f32,
            self.etat().speed,
            self.boost,
            confort,
        )
    }

    fn camera(&self, confort: bool) -> Camera<'_, Decor> {
        Camera {
            scene: &self.decor,
            z: self.etat().travel - f64::from(self.focale(confort)),
            temps: self.temps(),
            forcee: self.pose_forcee,
        }
    }
    pub fn vue_securisee(&self, confort: bool) -> PointVue {
        self.camera(confort).vue_securisee()
    }
    pub fn vue_jeu_securisee(&self, suivi: &mut VueSasMobile, confort: bool) -> PointVue {
        let e = self.etat();
        self.camera(confort)
            .vue_jeu_securisee(suivi, e.tick, e.stage, confort)
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::{
        infini::Plateforme,
        types::{Obstacle, Porte, Section, Trou},
    };

    fn ascenseur() -> Partie {
        let mut p = Partie::new(true, Plateforme::Mac);
        assert!(p.demarrer_arcade());
        let trou = Trou {
            mode: "elevator".into(),
            amplitude: 64.,
            ..Default::default()
        };
        let porte = Porte {
            z: 500.,
            epaisseur: 142.3,
            trous: vec![trou],
            ..Default::default()
        };
        p.poser_section(Section {
            longueur: 2200.,
            portes: vec![porte],
            ..Default::default()
        });
        p.etat_mut().tick = 120;
        let z = 420. + f64::from(p.focale(false));
        p.etat_mut().travel = z;
        p
    }
    #[test]
    fn ascenseur_meme_tick_reprise_et_pose_forcee() {
        let mut p = ascenseur();
        let mut s = VueSasMobile::default();
        let initial = p.vue_jeu_securisee(&mut s, false);
        assert_eq!(s.face, 500.);
        p.etat_mut().travel += 100.;
        assert_eq!(p.vue_jeu_securisee(&mut s, false), initial);
        p.etat_mut().tick += 1;
        let suite = p.vue_jeu_securisee(&mut s, false);
        assert!((suite.z - initial.z).abs() <= 13.);
        p.etat_mut().tick += 25;
        assert_eq!(p.vue_jeu_securisee(&mut s, false), p.vue_securisee(false));
        p.pose_forcee = true;
        let v = p.vue_jeu_securisee(&mut s, false);
        assert_eq!(s, VueSasMobile::default());
        assert_eq!(
            (v.x, v.y, v.z),
            (0., 0., p.etat().travel - f64::from(p.focale(false)))
        );
    }
    #[test]
    fn bloc_voisin_meme_casse_empeche_le_lissage() {
        let mut p = ascenseur();
        let mut niveau = p.section().clone();
        niveau.obstacles.push(Obstacle {
            z: 540.,
            ..Default::default()
        });
        p.poser_section(niveau);
        p.casser(0, false);
        let mut s = VueSasMobile::default();
        assert_eq!(p.vue_jeu_securisee(&mut s, false), p.vue_securisee(false));
        assert_eq!(s, VueSasMobile::default());
    }
}
