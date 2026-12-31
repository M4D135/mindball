use super::{GenreContact, Partie};
use ferro_arcade::{
    boss,
    son::{Choc, PartieSonore, Pas, Son, passage_boss},
};
impl PartieSonore for Partie {
    fn sonner(&self, son: &mut Son, boost: bool, reactif: bool) {
        let e = self.etat();
        let s = self.section();
        let pas = Pas {
            tick: e.tick,
            stage: e.stage,
            lives: e.lives,
            speed: e.speed,
            travel: e.travel,
            ball_depth: e.ball_depth,
            mur: &s.theme.mur,
            monde: self.monde(),
            longueur: s.longueur.into(),
            atelier_musical: s.theme.atelier_musical,
            perdu: self.perdu(),
            victoire: self.victoire(),
            arcade: self.arcade(),
            cibles_arcade: self.cibles_arcade(),
            sortie_arcade: self.sortie_arcade(),
            voyage_long: self.voyage_long(),
            presentation90: self.presentation90(),
            boss: boss::est_boss(s),
            passage_boss: passage_boss(s, self.monde(), self.temps()),
            noyaux_detruits: self.noyaux_detruits(),
            evenements: self.evenements(),
            boost,
            reactif,
        };
        son.ecouter(
            pas,
            self.contacts().iter().map(|c| {
                let g = &c.origine;
                Choc {
                    matiere: &g.matiere,
                    secteur: g.secteur,
                    longueur: g.longueur,
                    ouverture: g.ouverture,
                    electrique: g.electrique,
                    porte: c.genre == GenreContact::Porte,
                    casse: c.genre == GenreContact::Casse,
                }
            }),
            s.portes.iter().map(|p| f64::from(p.z)),
            None,
        )
    }
}
