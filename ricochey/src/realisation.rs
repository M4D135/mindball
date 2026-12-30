//! Lecture de la partie par le réalisateur commun de Ferro.
use crate::{partie::Partie, simulation::Extra};
pub use ferro_arcade::realisation::*;

impl Prise for Partie {
    fn instant(&self) -> Instant {
        let e = self.etat();
        Instant {
            tick: e.tick,
            travel: e.travel,
            speed: e.speed,
            stage: e.stage,
            bille: Extra {
                p: e.ball,
                v: e.ball_velocity,
                spin: e.ball_spin,
                z: e.ball_depth,
                vz: e.ball_depth_velocity,
            },
            choc: self.choc_coque(),
            collee: e.ball_stuck,
            differee: e.service_differe,
            contact: !self.contacts().is_empty(),
            demo90: self.presentation90(),
            monde: self.monde(),
            focale: self.focale(false),
            baie: self.section().theme.baie_spatiale,
        }
    }
    fn evenements(&self) -> impl Iterator<Item = u8> {
        self.evenements().iter().map(|q| q.genre)
    }
    fn capsules(&self) -> impl Iterator<Item = f32> {
        self.section()
            .bonus
            .iter()
            .enumerate()
            .filter(|(i, _)| !self.pris(*i as i32))
            .map(|(_, b)| b.z)
    }
    fn extras(&self) -> impl Iterator<Item = Extra> {
        self.etat().extras.actives().iter().copied()
    }
    fn couloir(&self) -> &impl Couloir {
        self.section()
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::infini::Plateforme;
    #[test]
    fn la_demo_quitte_le_cockpit() {
        let mut p = Partie::new(true, Plateforme::Mac);
        assert!(p.demarrer_presentation(1, false));
        let mut r = Realisateur::default();
        let mut exterieurs = 0;
        for _ in 0..120 * 60 {
            p.pas(&p.pilote_presentation());
            r.pas(&p, true, false, 1280., 720., false);
            let confort = r;
            exterieurs += usize::from(r.plan.exterieur());
            // En Confort ou dans une fenêtre étroite, la vue reste au cockpit.
            let mut calme = confort;
            calme.pas(&p, true, true, 1280., 720., false);
            assert!(!calme.plan.exterieur());
        }
        assert!(exterieurs > 100);
        r.nouveau();
        assert_eq!(r, Realisateur::default());
    }
}
