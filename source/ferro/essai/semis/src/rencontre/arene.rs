//! À l'entrée de l'arène, les positions deviennent des centimètres, Y vers le bas.
//! Au retour, seul un changement de sens relatif inverse l'avance dans le couloir.

use super::{Boule, K_COTE_X, K_COTE_Y};

const HORS_ARENE: f32 = 1750.0;

#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Projection {
    pub largeur: f32,
    pub hauteur: f32,
    pub rythme: f32,
    pub portage: f32,
    pub nombre: i32,
    pub avance: [f32; 6],
    pub vers_vitre: u32,
}

/// Convertit les boules du couloir vers l'arène, en place.
#[unsafe(no_mangle)]
pub extern "C" fn trip_arene_entrer(p: &mut Projection, q: &mut [Boule; 6]) {
    p.largeur = p.largeur.max(40.0);
    p.hauteur = p.hauteur.max(40.0);
    p.rythme = p.rythme.max(0.1);
    p.nombre = p.nombre.clamp(0, 6);
    p.vers_vitre = 0;
    for (i, b) in q.iter_mut().take(p.nombre as usize).enumerate() {
        p.avance[i] = b.vz;
        b.x *= p.largeur;
        b.y = -b.y * p.hauteur;
        b.vx = b.vx * p.largeur * p.rythme;
        b.vy = -b.vy * p.hauteur * p.rythme;
        b.vz = b.vz * p.rythme - p.portage;
        if b.vz < 0.0 {
            p.vers_vitre |= 1 << i;
        }
    }
}

/// Chaque bit à un signale un tir qui quitte l'arène par le fond.
#[unsafe(no_mangle)]
pub extern "C" fn trip_arene_revenir(p: &Projection, q: &mut [Boule; 6]) -> u32 {
    let n = p.nombre.clamp(0, 6) as usize;
    let mut sorties = 0;
    let w = p.largeur.max(40.0);
    let h = p.hauteur.max(40.0);
    let mx = K_COTE_X / w;
    let my = K_COTE_Y / h;
    for (i, b) in q.iter_mut().take(n).enumerate() {
        if i == 0 && !b.la {
            continue;
        }
        let bit = 1 << i;
        b.x /= w;
        b.y = -b.y / h;
        b.vx = (b.vx / (w * p.rythme)).clamp(-mx, mx);
        b.vy = (-b.vy / (h * p.rythme)).clamp(-my, my);
        b.z = 1.0f32.max(b.z);
        let changement = (b.vz < 0.0) != (p.vers_vitre & bit != 0);
        b.vz = if changement {
            -p.avance[i]
        } else {
            p.avance[i]
        };
        if b.z > HORS_ARENE && b.vz > 0.0 {
            sorties |= bit;
        }
    }
    sorties
}

/// Délai de la jumelle : décrémente si `disponible`, réarme à 4,0 s.
/// Renvoie `true` uniquement lors du déclenchement.
#[unsafe(no_mangle)]
pub extern "C" fn trip_arene_jumelle(attente: &mut f32, dt: f32, disponible: bool) -> bool {
    if !disponible {
        return false;
    }
    *attente -= dt;
    if *attente <= 0.0 {
        *attente = 4.0;
        true
    } else {
        false
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn boule(position: [f32; 3], vitesse: [f32; 3]) -> Boule {
        let [x, y, z] = position;
        let [vx, vy, vz] = vitesse;
        Boule {
            x,
            y,
            z,
            vx,
            vy,
            vz,
            la: true,
            feu: false,
        }
    }
    fn projection(
        largeur: f32,
        hauteur: f32,
        rythme: f32,
        portage: f32,
        nombre: i32,
    ) -> Projection {
        Projection {
            largeur,
            hauteur,
            rythme,
            portage,
            nombre,
            avance: [0.0; 6],
            vers_vitre: 0,
        }
    }

    fn tableau() -> [Boule; 6] {
        [Boule::default(); 6]
    }

    #[test]
    fn structure() {
        assert_eq!(std::mem::size_of::<Projection>(), 48);
        assert_eq!(std::mem::offset_of!(Projection, avance), 20);
        assert_eq!(std::mem::offset_of!(Projection, vers_vitre), 44);
    }

    #[test]
    fn entrer_borne_rythme_et_dimensions() {
        let mut p = projection(10.0, 20.0, 0.01, 0.0, 1);
        let mut q = tableau();
        q[0] = boule([1.0, 1.0, 5.0], [1.0, 1.0, 1.0]);
        trip_arene_entrer(&mut p, &mut q);
        assert_eq!((p.largeur, p.hauteur, p.rythme), (40.0, 40.0, 0.1));
    }

    #[test]
    fn entrer_borne_nombre_et_arriere_intact() {
        let mut p = projection(100.0, 100.0, 1.0, 0.0, 99);
        let mut q = tableau();
        q[5] = boule([1., 2., 3.], [4., 5., 6.]);
        trip_arene_entrer(&mut p, &mut q);
        assert_eq!(p.nombre, 6);
        assert_eq!(q[5].x, 100.);
        let avant = q[5];
        p.nombre = 2;
        trip_arene_entrer(&mut p, &mut q);
        trip_arene_revenir(&p, &mut q);
        assert_eq!(q[5], avant);
        p.nombre = -1;
        trip_arene_entrer(&mut p, &mut q);
        assert_eq!(p.nombre, 0);
    }

    #[test]
    fn entrer_conversion_et_masque() {
        let mut p = projection(100.0, 200.0, 2.0, 3.0, 1);
        let mut q = tableau();
        q[0] = boule([0.5, 0.25, 7.0], [0.5, 0.25, 1.0]);
        q[0].feu = true;
        trip_arene_entrer(&mut p, &mut q);
        assert_eq!((q[0].x, q[0].y), (50.0, -50.0));
        assert_eq!((q[0].vx, q[0].vy), (100.0, -100.0));
        assert_eq!(q[0].vz, -1.0);
        assert_eq!(p.avance[0], 1.0);
        assert_eq!(p.vers_vitre, 1);
        assert!(q[0].feu);
    }

    #[test]
    fn aller_retour() {
        let mut p = projection(100.0, 200.0, 2.0, 3.0, 1);
        let mut q = tableau();
        q[0] = boule([0.5, 0.25, 7.0], [0.5, 0.25, 1.0]);
        trip_arene_entrer(&mut p, &mut q);
        assert_eq!(trip_arene_revenir(&p, &mut q), 0);
        assert_eq!((q[0].x, q[0].y), (0.5, 0.25));
        assert_eq!((q[0].vx, q[0].vy), (0.5, 0.25));
        assert_eq!(q[0].vz, 1.0);
        assert_eq!(q[0].z, 7.0);
    }

    #[test]
    fn retour_inversion_relative_sous_portage() {
        let mut p = projection(100.0, 100.0, 1.0, 10.0, 1);
        let mut q = tableau();
        q[0] = boule([0.0, 0.0, 5.0], [0.0, 0.0, 5.0]);
        trip_arene_entrer(&mut p, &mut q);
        assert_eq!(q[0].vz, -5.0);
        q[0].vz = -2.0;
        trip_arene_revenir(&p, &mut q);
        assert_eq!(q[0].vz, 5.0);
        trip_arene_entrer(&mut p, &mut q);
        q[0].vz = -0.0;
        trip_arene_revenir(&p, &mut q);
        assert_eq!(q[0].vz, -5.0);
    }

    #[test]
    fn principale_inactive_et_zero_signe() {
        let mut p = projection(100.0, 100.0, 1.0, 0.0, 2);
        let mut q = tableau();
        q[0] = boule([1.0, 2.0, 3000.0], [0.0, 0.0, -0.0]);
        q[0].la = false;
        q[0].feu = true;
        q[1] = boule([0., 0., 2000.], [0., 0., -0.]);
        trip_arene_entrer(&mut p, &mut q);
        assert_eq!(p.vers_vitre, 0);
        let avant = q[0];
        assert_eq!(trip_arene_revenir(&p, &mut q), 0);
        assert_eq!(q[0], avant);
        assert_eq!(q[1].vz.to_bits(), (-0.0_f32).to_bits());
    }

    #[test]
    fn retour_saturation_laterale_et_seuil_profondeur() {
        let mut p = projection(100.0, 100.0, 1.0, 0.0, 2);
        p.avance = [1.0, 1.0, 0.0, 0.0, 0.0, 0.0];
        let mut q = tableau();
        q[0] = boule([0.0, 0.0, 0.5], [10000.0, -10000.0, 1.0]);
        q[1] = boule([0.0, 0.0, 1750.0], [0.0, 0.0, 1.0]);
        assert_eq!(trip_arene_revenir(&p, &mut q), 0);
        assert_eq!(q[0].vx, K_COTE_X / 100.0);
        assert_eq!(q[0].vy, K_COTE_Y / 100.0);
        assert_eq!(q[0].z, 1.0);
    }

    #[test]
    fn masque_six_boules() {
        let mut p = projection(100.0, 100.0, 1.0, 0.0, 6);
        p.avance = [1.0; 6];
        let mut q = tableau();
        q.fill(boule([0., 0., 1751.], [0., 0., 1.]));
        assert_eq!(trip_arene_revenir(&p, &mut q), 0b111111);
    }

    #[test]
    fn jumelle_suspendue_et_declenchement() {
        let mut attente = 1.0;
        assert!(!trip_arene_jumelle(&mut attente, 10.0, false));
        assert_eq!(attente, 1.0);
        assert!(!trip_arene_jumelle(&mut attente, 0.5, true));
        assert_eq!(attente, 0.5);
        assert!(trip_arene_jumelle(&mut attente, 0.5, true));
        assert_eq!(attente, 4.0);
    }
}
