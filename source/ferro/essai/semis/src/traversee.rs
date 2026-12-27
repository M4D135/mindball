//! Traversée des portes et obstacles entre deux pas de la partie.
//! Un seul contact est traité par balle et par pas. Une sphère qui a évité
//! la face peut encore être rattrapée par un obstacle mobile dans sa profondeur.

mod decoupes;
mod impact;
mod recalage;

use std::ffi::c_void;

const AVANT: u8 = 0;
const ALLER: u8 = 1;
const APRES: u8 = 2;
const RETOUR: u8 = 3;
const POSITION: u8 = 3;
const FRANCHIE: u8 = 0x80;
const RAYON: f64 = 40.;
const PAS: f64 = 1. / 120.;

#[repr(C)]
pub struct Trajet {
    depart: [f64; 2],
    arrivee: [f64; 2],
    z0: f64,
    z1: f64,
    echelle: [f64; 2],
    avant: i64,
    apres: i64,
    libre: bool,
    extra: bool,
}

#[derive(Default, Debug)]
#[repr(C)]
pub struct Contact {
    bille: [f64; 2],
    profondeur: f64,
    surface: f64,
    centre: f64,
    etat: u8,
    touche: bool,
    fond: bool,
}

const _: () = {
    use std::mem::{offset_of, size_of};
    assert!(size_of::<Trajet>() == 88 && offset_of!(Trajet, libre) == 80);
    assert!(size_of::<Contact>() == 48 && offset_of!(Contact, etat) == 40);
};

impl Trajet {
    fn fraction(&self, z: f64) -> f64 {
        ((z - self.z0) / (self.z1 - self.z0)).clamp(0., 1.)
    }

    fn traverse(&self, z: f64) -> bool {
        (self.z0 < z && self.z1 >= z) || (self.z0 > z && self.z1 <= z)
    }

    fn position(&self, fraction: f64) -> [f64; 2] {
        // La position est interpolée avec le coefficient f32 du jeu, le
        // temps du contact garde la fraction de pas en double précision.
        let u = (fraction as f32) as f64;
        std::array::from_fn(|i| self.depart[i] + (self.arrivee[i] - self.depart[i]) * u)
    }

    fn monde(&self, [x, y]: [f64; 2]) -> [f64; 2] {
        [x * self.echelle[0], -y * self.echelle[1]]
    }

    fn passage(
        &self,
        face: f64,
        dos: f64,
        porte: bool,
        apercu: bool,
        etat: u8,
        mut bloque: impl FnMut([f64; 2], f32) -> bool,
    ) -> Contact {
        let mut c = Contact {
            etat,
            ..Contact::default()
        };
        let avance = self.z1 > self.z0;
        let gauche = face - RAYON;
        let droite = dos + RAYON;
        let entree = if avance { gauche } else { droite };
        let sortie = if avance { droite } else { gauche };
        let bord = if avance { face } else { dos };
        let signe = if avance { -0.5 } else { 0.5 };
        let temps = |u: f64| ((self.avant as f64 + u) * PAS) as f32;
        let maintenant = (self.apres as f64 * PAS) as f32;
        // La Multi n'a pas d'état de traversée. Seule la face d'entrée
        // compte. Le secteur suivant est évalué à l'instant de l'impact.
        if self.extra {
            if self.traverse(entree) {
                let u = self.fraction(entree);
                let [x, y] = self.monde(self.position(u));
                if bloque([x, y], if apercu { temps(u) } else { maintenant }) {
                    c = Contact {
                        bille: [x / self.echelle[0], -y / self.echelle[1]],
                        centre: entree + signe,
                        profondeur: entree,
                        surface: bord,
                        fond: !avance,
                        touche: true,
                        etat,
                    };
                }
            }
            return c;
        }
        let dedans = if avance { ALLER } else { RETOUR };
        let origine = if avance { AVANT } else { APRES };
        let destination = if avance { APRES } else { AVANT };
        let conserve = if porte { etat & FRANCHIE } else { 0 };
        if c.etat & POSITION == AVANT && self.libre && (gauche..=droite).contains(&self.z0) {
            c.etat = conserve | dedans;
        }
        if c.etat & POSITION == destination {
            return c;
        }
        let choc = |c: &mut Contact, z: f64, fond: bool| {
            c.touche = true;
            c.fond = fond;
            c.centre = z;
            c.profondeur = z;
            c.surface = (z + if fond { -RAYON - 0.5 } else { RAYON + 0.5 }).clamp(face, dos);
            c.bille = self.position(self.fraction(z));
            if !porte {
                c.etat = if fond { APRES } else { AVANT };
            }
        };
        let mut au_plan = |z: f64| {
            let u = self.fraction(z);
            bloque(self.monde(self.position(u)), temps(u))
        };
        if c.etat & POSITION == origine {
            if !self.traverse(entree) {
                return c;
            }
            if au_plan(if apercu { entree } else { bord }) {
                choc(&mut c, entree + signe, !avance);
                return c;
            }
            c.etat = conserve | dedans;
        }
        if porte {
            let bord_sortie = if avance { dos } else { face };
            let plan = if avance { dos - RAYON } else { face + RAYON };
            if self.traverse(plan) && au_plan(bord_sortie) {
                choc(&mut c, plan + signe, !avance);
            }
        }
        if self.traverse(sortie) {
            c.etat = destination | if porte && avance { FRANCHIE } else { conserve };
        } else if !c.touche
            && self.libre
            && self.z1 > gauche
            && self.z1 < droite
            && bloque(self.monde(self.arrivee), maintenant)
        {
            // Le sens d'entrée, et non le sens actuel, décide de la face
            // qui éjecte la boule quand le passage se referme sur elle.
            let retour = c.etat & POSITION == RETOUR;
            choc(
                &mut c,
                if retour { droite + 0.5 } else { gauche - 0.5 },
                retour,
            );
        }
        c
    }
}

// La sonde emprunte le niveau du moteur pendant cet appel seulement.
type Sonde = extern "C" fn(*const c_void, f64, f64, f32) -> bool;
#[unsafe(no_mangle)]
pub extern "C" fn trip_traversee(
    t: &Trajet,
    face: f64,
    dos: f64,
    porte: bool,
    apercu: bool,
    etat: u8,
    cible: *const c_void,
    sonde: Sonde,
) -> Contact {
    t.passage(face, dos, porte, apercu, etat, |[x, y], s| {
        sonde(cible, x, y, s)
    })
}

#[cfg(test)]
mod tests {
    use super::*;
    const FACE: f64 = 240.;
    const DOS: f64 = 440.;
    fn trajet(z0: f64, z1: f64) -> Trajet {
        Trajet {
            depart: [0., 0.],
            arrivee: [0.5, -0.5],
            z0,
            z1,
            echelle: [400., 320.],
            avant: 30,
            apres: 31,
            libre: true,
            extra: false,
        }
    }
    #[test]
    fn le_plan_d_arrivee_est_inclus_une_seule_fois() {
        for (z0, plan, etat, fond) in [(180., 200., AVANT, false), (500., 480., APRES, true)] {
            let c = trajet(z0, plan).passage(FACE, DOS, true, false, etat, |_, _| true);
            assert!(c.touche);
            assert_eq!(c.fond, fond);
            assert_eq!(c.centre, if fond { 480.5 } else { 199.5 });
            assert_eq!(c.surface, if fond { DOS } else { FACE });
            let t = Trajet {
                libre: false,
                ..trajet(plan, 300.)
            };
            assert!(
                !t.passage(FACE, DOS, true, false, etat, |_, _| panic!())
                    .touche
            );
        }
    }
    #[test]
    fn la_face_d_entree_reste_la_meme_apres_demi_tour() {
        for porte in [true, false] {
            for (etat, z0, z1, centre) in [(ALLER, 350., 340., 199.5), (RETOUR, 340., 350., 480.5)]
            {
                let c = trajet(z0, z1).passage(FACE, DOS, porte, false, etat, |p, s| {
                    assert_eq!(p, [200., 160.]);
                    assert_eq!(s, (31. / 120.) as f32);
                    true
                });
                assert_eq!(c.centre, centre);
                assert_eq!(c.fond, etat == RETOUR);
                assert_eq!(
                    c.etat,
                    if porte {
                        etat
                    } else if c.fond {
                        APRES
                    } else {
                        AVANT
                    }
                );
            }
        }
    }
    #[test]
    fn apercu_sonde_le_plan_avance_du_rayon() {
        for (apercu, u) in [(false, 0.75), (true, 0.25)] {
            let c = trajet(180., 260.).passage(FACE, DOS, true, apercu, AVANT, |p, s| {
                assert_eq!(p, [200. * u, 160. * u]);
                assert_eq!(s, ((30. + u) / 120.) as f32);
                true
            });
            assert!(c.touche);
            assert_eq!(c.centre, 199.5);
            assert_eq!(
                c.bille,
                [0.5 * 0.24375_f32 as f64, -0.5 * 0.24375_f32 as f64]
            );
        }
    }
    #[test]
    fn pas_de_points_en_double_ni_au_retour() {
        let aller = trajet(100., 500.).passage(FACE, DOS, true, false, AVANT, |_, _| false);
        assert_eq!(aller.etat, APRES | FRANCHIE);
        let retour = trajet(500., 100.).passage(FACE, DOS, true, false, aller.etat, |_, _| false);
        assert_eq!(retour.etat, AVANT | FRANCHIE);
        let second = trajet(100., 500.).passage(FACE, DOS, true, false, retour.etat, |_, _| false);
        assert_eq!(second.etat, aller.etat);
        let bloc = trajet(100., 500.).passage(FACE, DOS, false, false, AVANT, |_, _| false);
        assert_eq!(bloc.etat, APRES);
    }
    #[test]
    fn le_dos_du_mur_est_sonde_meme_lors_d_un_pas_tres_long() {
        let mut essais = 0;
        let c = trajet(100., 500.).passage(FACE, DOS, true, false, AVANT, |_, _| {
            essais += 1;
            essais == 2
        });
        assert_eq!(essais, 2);
        assert!(c.touche);
        assert_eq!(c.centre, 399.5);
        assert_eq!(c.surface, DOS);
        assert_eq!(c.etat, FRANCHIE | APRES);
    }
    #[test]
    fn une_vitre_toute_proche_ne_recolle_pas_la_boule_au_mur() {
        let mut t = trajet(320., 330.);
        t.libre = false;
        assert_eq!(
            t.passage(FACE, DOS, true, false, AVANT, |_, _| panic!())
                .etat,
            AVANT
        );
        t.libre = true;
        assert_eq!(
            t.passage(FACE, DOS, true, false, AVANT, |_, _| false).etat,
            ALLER
        );
    }
    #[test]
    fn les_secondaires_ne_rapportent_pas_de_points_de_passage() {
        for apercu in [false, true] {
            let t = Trajet {
                extra: true,
                ..trajet(180., 260.)
            };
            let c = t.passage(FACE, DOS, true, apercu, AVANT, |p, s| {
                assert_eq!(p, [50., 40.]);
                assert_eq!(
                    s,
                    if apercu {
                        (30.25 / 120.) as f32
                    } else {
                        (31. / 120.) as f32
                    }
                );
                true
            });
            assert!(c.touche);
            assert_eq!(c.centre, 199.5);
            assert_eq!(c.profondeur, 200.);
            assert_eq!(c.surface, 240.);
            assert_eq!(c.etat, AVANT);
            let u = Trajet {
                extra: true,
                ..trajet(100., 500.)
            };
            assert_eq!(
                u.passage(FACE, DOS, true, apercu, AVANT, |_, _| false).etat,
                AVANT
            );
        }
    }
}
