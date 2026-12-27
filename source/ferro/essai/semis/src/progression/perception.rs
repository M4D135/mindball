//! Horloge, battement, traînée et chocs projetés dans la caméra de Trip.
mod piste;
mod projection;
mod virage;

use super::{AUCUN, DUB, ENFER, ENVOL, Etat, MONTEE, PRISME, RETOUR_AU_COULOIR};
use piste::{EchBille, Entree};

const PRODUITS: usize = 5;

#[repr(C)]
pub struct Perception {
    derniere: u32,
    force: f32,
    niveau: f32,
    poids: [f32; PRODUITS],
    delires: [i32; PRODUITS],
    trouvailles: [f32; 3],
    echos: [f32; 3],
    prochain: i32,
    mesure: f32,
    silence: f32,
    coeur: f32,
    horloge: f32,
    temps: f32,
    chemin: f32,
    piste: [EchBille; 48],
    tete: i32,
}

#[derive(Default)]
#[repr(C)]
pub struct Instant {
    image: u32,
    dt: f32,
    rencontre: f32,
    mesure: f32,
    bonus: [f32; 3],
    boule: [f32; 4],
    produit: i32,
    delire: i32,
    impose: bool,
    confort: bool,
    sans_historique: bool,
}

#[derive(Default)]
struct Rythme {
    dt: f32,
    battement: f32,
    neuf: bool,
    maj: bool,
}

// Même disposition que PerceptionCommune.hpp.
const _: () = {
    use std::mem::{align_of, offset_of, size_of};
    assert!(size_of::<Perception>() == 1260);
    assert!(offset_of!(Perception, piste) == 104 && offset_of!(Perception, tete) == 1256);
    assert!(size_of::<Instant>() == 56 && offset_of!(Instant, produit) == 44);
    assert!(offset_of!(Instant, sans_historique) == 54);
    assert!(size_of::<projection::Vue>() == 48 && offset_of!(projection::Vue, oeil) == 32);
    assert!(size_of::<Uniformes>() == 288 && align_of::<Uniformes>() == 16);
    assert!(offset_of!(Uniformes, trainee) == 64 && offset_of!(Uniformes, chocs) == 192);
    assert!(offset_of!(Uniformes, delires) == 256 && offset_of!(Uniformes, extra) == 272);
};

fn produit(genre: i32, variante: i32) -> Option<usize> {
    match (genre, variante) {
        (DUB, _) => Some(0),
        (PRISME, 2) => Some(2),
        (PRISME, 3) => Some(3),
        (PRISME, _) => Some(1),
        (ENFER, _) => Some(4),
        _ => None,
    }
}

fn lisse(t: f32) -> f32 {
    let t = t.clamp(0., 1.);
    t * t * (3. - 2. * t)
}

fn intensite(e: &Etat) -> f32 {
    let n = e.niveau;
    match e.phase {
        ENVOL => 1.,
        RETOUR_AU_COULOIR if e.avant == AUCUN => 1. - lisse(e.retour),
        MONTEE if n <= 0. => 0.,
        MONTEE if n < 1. => 0.25 * n,
        MONTEE if n < 2. => 0.25 + 0.25 * (n - 1.),
        MONTEE if n < 3. => 0.50 + 0.30 * (n - 2.),
        MONTEE if n < 4. => 0.80 + 0.20 * (n - 3.),
        MONTEE => 1.,
        _ => 0.,
    }
}

fn frequence(niveau: f32) -> f32 {
    (50. + 30. * ((niveau - 1.) / 3.).clamp(0., 1.)) / 60.
}

impl Perception {
    fn echo(&mut self) {
        self.echos[self.prochain as usize] = 0.;
        self.prochain = (self.prochain + 1) % 3;
    }

    fn battre(&mut self, dt: f32, mesure: f32) {
        self.coeur = (self.coeur + dt * frequence(self.niveau)) % 1.;
        for age in &mut self.echos {
            if *age >= 0. {
                *age += dt;
                if *age > 2.05 {
                    *age = -1.;
                }
            }
        }
        // Lancer les échos sur les contretemps, avec un relais dans le silence.
        if (mesure - self.mesure).abs() > 1e-4 {
            self.silence = 0.;
            if (self.mesure < 0.5 && mesure >= 0.5) || mesure < self.mesure - 0.5 {
                self.echo();
            }
            self.mesure = mesure;
        } else {
            self.silence += dt;
            if self.silence >= 0.85 {
                self.silence -= 0.85;
                self.echo();
            }
        }
    }

    fn installer(&mut self, e: &Etat, i: &Instant, r: &Rythme, avance: bool) {
        let impose = ((i.produit as usize) < PRODUITS).then_some(i.produit as usize);
        let actuel = impose.or_else(|| produit(e.genre, e.variante));
        let avant = produit(e.avant, e.varianteAvant);
        let mut cible = [0.; PRODUITS];
        if let Some(p) = actuel {
            cible[p] = 1.;
        }
        // Garder le plastron et les salles lisibles au milieu des effets.
        let force = intensite(e)
            * if i.rencontre > 1.5 {
                0.15
            } else if i.rencontre > 0.5 {
                0.07
            } else {
                1.
            };
        if r.neuf {
            self.force = force;
            self.niveau = e.niveau;
            self.poids = cible;
            if impose.is_none() && e.avant != AUCUN && e.phase == MONTEE {
                self.poids = [0.; PRODUITS];
                let s = lisse(e.retour);
                if let Some(p) = avant {
                    self.poids[p] += 1. - s;
                }
                if let Some(p) = actuel {
                    self.poids[p] += s;
                }
            }
            self.echos = [0.28, 0.96, 1.62];
            self.prochain = 0;
            self.mesure = i.mesure;
            self.silence = 0.;
            self.coeur = (e.horloge.max(0.) * frequence(e.niveau)) % 1.;
        } else if avance {
            let k = 1. - (-r.dt / 0.27).exp();
            self.force += (force - self.force) * k;
            if force == 0. && self.force < 0.001 {
                self.force = 0.;
            }
            self.niveau += (e.niveau - self.niveau) * k;
            let k = 1. - (-r.dt / 0.48).exp();
            for (p, but) in self.poids.iter_mut().zip(cible) {
                *p += (but - *p) * k;
                if *p < 0.0005 {
                    *p = 0.;
                }
            }
            self.battre(r.dt, i.mesure);
        }
        // Une variante déjà visible ne change plus jusqu'à l'extinction du produit.
        for (p, d) in [(avant, e.delireAvant), (actuel, e.delire)] {
            if let Some(p) = p
                && (r.neuf || self.poids[p] < 0.02)
            {
                self.delires[p] = if i.impose { i.delire } else { d };
            }
        }
        if r.neuf || avance {
            let k = if r.neuf {
                1.
            } else {
                1. - (-r.dt / 0.22).exp()
            };
            for (p, but) in self.trouvailles.iter_mut().zip(i.bonus) {
                *p += (but - *p) * k;
            }
        }
    }
}

fn avancer(
    p: &mut Perception,
    e: &Etat,
    i: &Instant,
    r: &mut Rythme,
    points: &mut [EchBille; 8],
) -> bool {
    if e.genre == AUCUN {
        p.force = 0.;
        p.poids = [0.; PRODUITS];
        p.derniere = i.image;
        return false;
    }
    // Une image de pause peut arriver avec dt positif, sans pas de simulation.
    let avance = (e.horloge - p.horloge).abs() > 1e-5 || (e.temps - p.temps).abs() > 1e-5;
    r.neuf = i.sans_historique
        || i.image != p.derniere.wrapping_add(1)
        || i.dt < 0.
        || (i.dt == 0. && avance)
        || e.horloge + 0.5 < p.horloge;
    r.dt = i.dt.clamp(0., 0.1);
    r.maj = r.neuf || (avance && !i.confort);
    p.derniere = i.image;
    p.installer(e, i, r, avance);
    let decalage = e.chemin - p.chemin;
    p.horloge = e.horloge;
    p.temps = e.temps;
    p.chemin = e.chemin;
    if p.force <= 0.0005 || p.poids.iter().sum::<f32>() <= 0.0005 {
        if r.neuf {
            p.piste.fill(EchBille::default());
            p.tete = 0;
        }
        return false;
    }
    let entree = Entree {
        boule: i.boule,
        dt: r.dt,
        chemin: decalage,
        neuf: r.neuf,
        maj: r.maj,
    };
    piste::avancer(&mut p.piste, &mut p.tete, &entree, points);
    let pic = |centre: f32, largeur: f32| {
        let d: f32 = (p.coeur - centre) / largeur;
        (-(d * d)).exp()
    };
    r.battement = (pic(0.16, 0.065) + 0.65 * pic(0.36, 0.075)).clamp(0., 1.);
    true
}

// Disposition identique au bloc PerceptionU de Metal et Direct3D.
#[derive(Default)]
#[repr(C, align(16))]
pub struct Uniformes {
    force: f32,
    neuf: f32,
    confort: f32,
    dt: f32,
    poids0: [f32; 4],
    poids1: [f32; 4],
    ages: [f32; 4],
    trainee: [[f32; 4]; 8],
    chocs: [[f32; 4]; 4],
    delires: [f32; 4],
    extra: [f32; 4],
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_perception_image(
    p: &mut Perception,
    e: &Etat,
    i: &Instant,
    vue: &projection::Vue,
    impact: &[f32; 4],
    fronts: &[[f32; 4]; super::FRONTS],
    u: &mut Uniformes,
) -> bool {
    let mut r = Rythme::default();
    let mut points = [EchBille::default(); 8];
    if !avancer(p, e, i, &mut r, &mut points) {
        return false;
    }

    u.force = p.force;
    u.neuf = f32::from(r.neuf);
    u.confort = f32::from(i.confort);
    u.dt = r.dt;
    u.poids0.copy_from_slice(&p.poids[..4]);
    u.poids1 = [p.poids[4], r.battement, p.niveau, f32::from(r.maj)];
    u.ages[..3].copy_from_slice(&p.echos);
    u.ages[3] = p.coeur;
    u.delires = std::array::from_fn(|k| p.delires[k] as f32);
    u.extra[0] = p.delires[4] as f32;
    for (x, bonus) in u.extra[1..].iter_mut().zip(p.trouvailles) {
        *x = if bonus < 0.004 { 0. } else { bonus };
    }
    projection::projeter(vue, &points, impact, fronts, &mut u.trainee, &mut u.chocs);
    true
}

#[cfg(test)]
mod tests {
    use super::super::SOBRE;
    use super::*;

    #[derive(Default)]
    struct Essai {
        p: Perception,
        e: Etat,
        i: Instant,
        r: Rythme,
    }
    impl Default for Perception {
        fn default() -> Self {
            Self {
                derniere: 0,
                force: 0.,
                niveau: 0.,
                poids: [0.; PRODUITS],
                delires: [0; PRODUITS],
                trouvailles: [0.; 3],
                echos: [-1.; 3],
                prochain: 0,
                mesure: -1.,
                silence: 0.,
                coeur: 0.16,
                horloge: -1.,
                temps: -1.,
                chemin: 0.,
                piste: [EchBille::default(); 48],
                tete: 0,
            }
        }
    }

    impl Essai {
        fn lancer() -> Self {
            let mut a = Self::default();
            a.e.genre = PRISME;
            a.e.phase = MONTEE;
            a.e.niveau = 2.;
            a.i.produit = -1;
            a.i.dt = 0.1;
            a.i.image = 20;
            a.i.boule = [1., 2., 300., 40.];
            a
        }
        fn pas(&mut self, dt: f32) -> bool {
            self.e.horloge += dt;
            self.i.image = self.i.image.wrapping_add(1);
            let mut points = [EchBille::default(); 8];
            avancer(&mut self.p, &self.e, &self.i, &mut self.r, &mut points)
        }
    }
    #[test]
    fn blocs_ecrits_pour_les_deux_moteurs() {
        let mut a = Essai::lancer();
        a.i.bonus = [0.0039, 0.004, 1.];
        a.i.impose = true;
        a.i.delire = 2;
        a.i.produit = 4;
        a.i.sans_historique = true;
        let mut u = Uniformes {
            trainee: [[99.; 4]; 8],
            chocs: [[99.; 4]; 4],
            ..Default::default()
        };
        let vue = projection::Vue {
            projection: [1280., 720., 520., 0.],
            monde: [462., 260., 0., 0.],
            oeil: [0.; 4],
        };
        let fronts = [[20., -10., 100., super::super::VITESSE_ONDE]; 4];
        assert!(trip_perception_image(
            &mut a.p,
            &a.e,
            &a.i,
            &vue,
            &[0., 0., 100., 0.25],
            &fronts,
            &mut u
        ));
        assert_eq!(u.extra, [2., 0., 0.004, 1.]);
        assert_eq!(u.poids1[0], 1.);
        assert_eq!(u.poids1[3], 1.);
        assert_eq!(u.chocs[0], [0.5, 0.5, 0.25, 1.]);
        assert_eq!(u.chocs[3], [0.6125, 0.4, 1., 3.]);
        assert_eq!(u.trainee[7], [0.; 4]);
        a.i.sans_historique = false;
        a.i.image += 1;
        a.i.confort = true;
        assert!(trip_perception_image(
            &mut a.p,
            &a.e,
            &a.i,
            &vue,
            &[0., 0., 0., -1.],
            &[[0., 0., 0., -1.]; 4],
            &mut u
        ));
        assert_eq!(u.chocs, [[0., 0., -1., 0.]; 4]);
        assert_eq!([u.confort, u.neuf, u.poids1[3]], [1., 0., 0.]);
    }

    #[test]
    fn aucun_effet_aucune_ecriture_dans_le_tampon() {
        let mut a = Essai::lancer();
        a.e.genre = AUCUN;
        let mut u = Uniformes {
            force: 0.72,
            ..Default::default()
        };
        assert!(!trip_perception_image(
            &mut a.p,
            &a.e,
            &a.i,
            &projection::Vue::default(),
            &[0.; 4],
            &[[0.; 4]; 4],
            &mut u
        ));
        assert_eq!(u.force, 0.72);
    }

    #[test]
    fn montee_et_retour_sur_un_couloir_vide() {
        let mut a = Essai::lancer();
        for (n, f) in [
            (0., 0.),
            (1., 0.25),
            (2., 0.50),
            (3., 0.80),
            (4., 1.),
            (5., 1.),
        ] {
            a.e.niveau = n;
            assert_eq!(intensite(&a.e), f);
        }
        a.e.phase = RETOUR_AU_COULOIR;
        a.e.retour = 0.5;
        assert_eq!(intensite(&a.e), 0.5);
        a.e.avant = DUB;
        assert_eq!(intensite(&a.e), 0.);
        a.e.phase = ENVOL;
        assert_eq!(intensite(&a.e), 1.);
        a.e.phase = SOBRE;
        assert_eq!(intensite(&a.e), 0.);
    }
    #[test]
    fn croisement_et_lisibilite_des_rencontres() {
        let mut a = Essai::lancer();
        a.e.avant = DUB;
        a.e.variante = 3;
        a.e.retour = 0.5;
        a.e.delireAvant = 1;
        a.e.delire = 2;
        a.i.rencontre = 1.;
        assert!(a.pas(0.));
        assert_eq!(a.p.poids, [0.5, 0., 0., 0.5, 0.]);
        assert_eq!(a.p.delires, [1, 0, 0, 2, 0]);
        assert_eq!(a.p.force, 0.035);
        a.i.sans_historique = true;
        a.i.rencontre = 2.;
        a.e.avant = PRISME;
        a.e.varianteAvant = 3;
        assert!(a.pas(0.));
        assert_eq!(a.p.force, 0.075);
        assert_eq!(a.p.poids, [0., 0., 0., 1., 0.]);
        assert_eq!(a.p.delires[3], 2);
        a.i.produit = 4;
        a.i.impose = true;
        a.i.delire = 1;
        assert!(a.pas(0.));
        assert_eq!(a.p.poids, [0., 0., 0., 0., 1.]);
        assert_eq!(a.p.delires[4], 1);
    }
    #[test]
    fn la_pause_et_le_confort_ne_deplacent_pas_la_trainee() {
        let mut a = Essai::lancer();
        assert!(a.pas(0.));
        assert!(a.r.neuf && a.r.maj);
        let tete = a.p.tete;
        let phase = a.p.coeur;
        a.i.bonus = [1.; 3];
        a.i.mesure = 0.51;
        for _ in 0..120 {
            assert!(a.pas(0.));
            assert!(!a.r.neuf && !a.r.maj);
            assert_eq!(a.p.coeur, phase);
            assert_eq!(a.p.tete, tete);
            assert_eq!(a.p.trouvailles, [0.; 3]);
        }
        a.i.confort = true;
        assert!(a.pas(0.1));
        assert_ne!(a.p.coeur, phase);
        assert!(!a.r.maj);
        assert_eq!(a.p.tete, tete);
        assert_eq!(a.p.echos[0], 0.);
        assert!(a.p.trouvailles[0] > 0.);
        a.i.confort = false;
        assert!(a.pas(0.1));
        assert_eq!(a.p.tete, tete + 1);
    }
    #[test]
    fn le_silence_relaie_le_contretemps() {
        let mut a = Essai::lancer();
        assert!(a.pas(0.));
        for _ in 0..8 {
            assert!(a.pas(0.1));
        }
        assert_eq!(a.p.prochain, 0);
        assert!(a.pas(0.1));
        assert_eq!(a.p.prochain, 1);
        assert_eq!(a.p.echos[0], 0.);
        for m in [0.51, 0.96, 0.02] {
            a.i.mesure = m;
            assert!(a.pas(0.1));
        }
        assert_eq!(a.p.prochain, 0);
        assert_eq!(a.p.echos[1], 0.2);
        assert_eq!(a.p.echos[2], 0.);
    }
    #[test]
    fn redimensionnement_retour_en_arriere_et_sortie() {
        let mut a = Essai::lancer();
        a.i.image = u32::MAX - 1;
        assert!(a.pas(1.) && a.r.neuf);
        assert!(a.pas(0.1) && !a.r.neuf);
        assert!(a.pas(-0.7) && a.r.neuf);
        assert_eq!(a.p.tete, 1);
        a.i.sans_historique = true;
        a.e.niveau = 0.;
        assert!(!a.pas(0.));
        assert_eq!(a.p.tete, 0);
        assert!(a.p.piste.iter().all(|v| !v.valide));
        a.e.genre = AUCUN;
        assert!(!a.pas(0.1));
        assert_eq!(a.p.poids, [0.; 5]);
    }
}
