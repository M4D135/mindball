//! Preuves de la règle sur des parties jouées au hasard.

use crate::grille::*;
use crate::niveaux;
use crate::salle::*;

struct Hasard(u64);
impl Hasard {
    fn u(&mut self) -> f64 {
        self.0 ^= self.0 << 13;
        self.0 ^= self.0 >> 7;
        self.0 ^= self.0 << 17;
        (self.0 >> 11) as f64 / (1u64 << 53) as f64
    }
}

fn commande(p: &Partie, h: &mut Hasard, but: &mut [f64; 2]) -> Commandes {
    if h.u() < 0.02 {
        *but = [h.u() * 2. - 1., h.u() * 2. - 1.];
    }
    // La plupart du temps, la vitre va chercher la boule, de travers.
    if let (Phase::Vol, Some((t, false, v, _))) = (p.phase, p.avenir(p.cran)) {
        let l = p.limites();
        if t < 0.1 && h.u() < 0.6 {
            let c = [
                v.p[0] - (h.u() * 2. - 1.) * 0.9,
                v.p[1] - (h.u() * 2. - 1.) * 0.9,
            ];
            *but = [
                (c[0] - l[0][0]) / (l[0][1] - l[0][0]) * 2. - 1.,
                ((f64::from(NY) - c[1]) - l[1][0]) / (l[1][1] - l[1][0]) * 2. - 1.,
            ];
        }
    }
    Commandes {
        x: but[0],
        y: but[1],
        avance: h.u() < 0.9,
        lance: true,
        echange: h.u() < 0.01,
    }
}

fn reglages() -> Reglages {
    let mut r = niveaux::lire(niveaux::SALLES).expect("salles livrées lisibles");
    r.vies = 200;
    r
}

#[test]
fn la_boule_ne_penetre_jamais_la_matiere() {
    let mut h = Hasard(0x51ce);
    for graine in 0..24 {
        let mut p = Partie::nouvelle(reglages(), graine);
        p.aller(graine as u32 % 9);
        let mut but = [0.; 2];
        for _ in 0..12_000 {
            let c = commande(&p, &mut h, &mut but);
            p.pas(c);
            let Some(v) = &p.vol else { continue };
            if p.phase != Phase::Vol {
                continue;
            }
            assert_eq!(p.grille.couleur(v.case), 0, "boule dans un cristal");
            for k in 0..3 {
                let a = f64::from(v.case[k]);
                assert!(
                    v.p[k] >= a - 1e-9 && v.p[k] <= a + 1. + 1e-9,
                    "hors de sa case"
                );
            }
            assert!(v.case[2] >= p.cran, "boule derrière la vitre");
            assert!(v.v.iter().all(|s| s.is_finite()) && v.v[2].abs() > 9.);
        }
    }
}

#[test]
fn la_vitre_ne_traverse_jamais_la_matiere() {
    let mut h = Hasard(0xa11ce);
    for graine in 0..24 {
        let mut p = Partie::nouvelle(reglages(), graine);
        p.aller(graine as u32 % 9);
        let mut but = [0.; 2];
        for _ in 0..12_000 {
            let c = commande(&p, &mut h, &mut but);
            p.pas(c);
            if !matches!(p.phase, Phase::Vol | Phase::Service) {
                continue;
            }
            // Plusieurs reculs peuvent se suivre avant que l'image ne rattrape.
            assert!(p.z <= f64::from(p.cran) + 4. && p.z >= f64::from(p.cran) - 1. - 1e-9);
            assert!(p.cran >= 0 && p.cran < p.grille.longueur - 1);
        }
    }
}

#[test]
fn les_chocs_de_profondeur_tombent_sur_la_double_croche() {
    let mut h = Hasard(0xbea7);
    let mut p = Partie::nouvelle(reglages(), 3);
    p.aller(3);
    let mut but = [0.; 2];
    let mut depart = 0;
    let mut vus = 0;
    for _ in 0..40_000 {
        let c = commande(&p, &mut h, &mut but);
        p.pas(c);
        for e in &p.evenements {
            match e {
                Evenement::Lancer { .. } => depart = p.tick,
                Evenement::Renvoi { .. } => {
                    let t = (p.tick - depart) as f64 * PAS / DOUBLE;
                    // Le contact a lieu pendant ce pas, long de 0,078 double croche.
                    let ecart = (t - 1e-6).ceil() - t;
                    assert!(ecart <= PAS / DOUBLE + 1e-6, "renvoi hors temps : {t}");
                    vus += 1;
                }
                _ => {}
            }
        }
    }
    assert!(vus > 100, "{vus} renvois observés");
}

#[test]
fn une_partie_se_rejoue_au_bit_pres() {
    let jouer = || {
        let mut h = Hasard(0xd0d0);
        let mut p = Partie::nouvelle(reglages(), 11);
        let mut but = [0.; 2];
        let mut trace = 0u64;
        for _ in 0..30_000 {
            let c = commande(&p, &mut h, &mut but);
            p.pas(c);
            for v in [p.z, p.vitre[0], p.vitre[1]] {
                trace = trace.rotate_left(7) ^ v.to_bits();
            }
            if let Some(v) = &p.vol {
                trace =
                    v.p.iter()
                        .fold(trace, |t, x| t.rotate_left(5) ^ x.to_bits());
            }
        }
        (trace, p.score, p.salle)
    };
    assert_eq!(jouer(), jouer());
}

#[test]
fn la_prevision_dit_vrai() {
    let mut h = Hasard(0xf00d);
    let mut p = Partie::nouvelle(reglages(), 5);
    p.aller(3);
    let mut but = [0.; 2];
    let mut juste = 0;
    for _ in 0..40_000 {
        // Prévision prise juste avant le contact, vitre immobile ensuite.
        let mut annonce = Vec::new();
        let r = p.prevoir(1, |e| annonce.push(e));
        let proche = p.phase == Phase::Vol && r.is_some_and(|(t, _)| t < PAS * 0.99);
        if proche {
            let couleur = p.file[0];
            let l = p.limites();
            let c = Commandes {
                x: (p.vitre[0] - l[0][0]) / (l[0][1] - l[0][0]) * 2. - 1.,
                y: ((f64::from(NY) - p.vitre[1]) - l[1][0]) / (l[1][1] - l[1][0]) * 2. - 1.,
                ..Default::default()
            };
            let attendu = annonce[1];
            for _ in 0..600 {
                p.pas(c);
                let choc = p.evenements.iter().find_map(|e| match e {
                    Evenement::Fait(Fait::Paroi { p, .. }) => Some((*p, 1, 0)),
                    Evenement::Fait(Fait::Rebond { p, .. }) => Some((*p, 1, 0)),
                    Evenement::Fait(Fait::Casse { p, n, .. }) => Some((*p, 2, *n)),
                    _ => None,
                });
                let fendue = p
                    .evenements
                    .iter()
                    .any(|e| matches!(e, Evenement::Fente { .. }));
                if let (Some((q, genre, n)), false) = (choc, fendue) {
                    assert_eq!(
                        (genre, n, couleur),
                        (attendu.genre, attendu.n, attendu.couleur)
                    );
                    for k in 0..3 {
                        assert!(
                            (q[k] - attendu.p[k]).abs() < 1e-6,
                            "{q:?} au lieu de {:?}",
                            attendu.p
                        );
                    }
                    juste += 1;
                    break;
                }
                // Une vitre fendue change la salle : l'annonce ne tient plus.
                if p.phase != Phase::Vol || fendue {
                    break;
                }
            }
        }
        let c = commande(&p, &mut h, &mut but);
        p.pas(c);
    }
    assert!(juste > 40, "{juste} prévisions vérifiées");
}

#[test]
fn sa_couleur_casse_les_autres_poussent() {
    let mut g = Grille::vide(8);
    for x in 0..NX {
        for y in 0..NY {
            g.poser([x, y, 7], 1);
        }
    }
    let r = Regle::default();
    let mut faits = Vec::new();
    let mut v = Vol::depart(2.5, 1.5, 0, [0., 0., r.vz], 2);
    let mut h = g.clone();
    assert!(matches!(
        v.avancer(&mut h, &r, 0, 10., &mut |f| faits.push(f)),
        Suite::Vitre(_)
    ));
    assert_eq!(
        h.nombre(),
        18 + 5,
        "une grappe de cinq pousse sur l'autre couleur"
    );
    let mut v = Vol::depart(2.5, 1.5, 0, [0., 0., r.vz], 1);
    faits.clear();
    assert!(matches!(
        v.avancer(&mut g, &r, 0, 10., &mut |f| faits.push(f)),
        Suite::Sortie(_)
    ));
    assert_eq!(g.nombre(), 0, "tout l'amas éclate et la boule passe");
    assert!(faits.iter().any(|f| matches!(f, Fait::Casse { n: 18, .. })));
}

#[test]
fn tailles_de_l_interface() {
    use crate::interface::*;
    assert_eq!(size_of::<SemisEtat>(), 120);
    assert_eq!(size_of::<SemisCristal>(), 60);
    assert_eq!(size_of::<SemisEvenement>(), 28);
    assert_eq!(size_of::<SemisEtape>(), 20);
}
