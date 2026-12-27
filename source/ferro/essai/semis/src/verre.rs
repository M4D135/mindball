//! Toile de l’hôte Direct3D. Sur chaque ligne, la teinte verticale du verre
//! est constante. Seuls changent la couverture, le reflet et le filet extérieur.
use super::toile::{Couleur, Encre, Toile, distance};

#[repr(C)]
pub struct Vitre {
    cadre: [f64; 4],
    rayon: f64,
    epaisseur: f64,
    alpha: f32,
    presence: f32,
    solide: u32,
    actif: u32,
    clair: Couleur,
    sombre: Couleur,
    pied: Couleur,
    bord: Couleur,
}
const _: () = assert!(size_of::<Vitre>() == 128 && std::mem::offset_of!(Vitre, clair) == 64);

#[inline]
fn melange(a: Couleur, b: Couleur, t: f64) -> Couleur {
    let t = t.clamp(0., 1.) as f32;
    if t == 1. {
        return b;
    }
    std::array::from_fn(|i| a[i] + t * (b[i] - a[i]))
}

impl Vitre {
    fn peindre(&self, toile: &mut Toile<'_>) -> bool {
        let [x, y, w, h] = self.cadre;
        if !self.cadre.iter().all(|v| v.is_finite())
            || w < 1.
            || h < 1.
            || !self.epaisseur.is_finite()
            || self.epaisseur <= 0.
            || !self.rayon.is_finite()
            || self.rayon < 0.
            || !self.alpha.is_finite()
            || !self.presence.is_finite()
        {
            return false;
        }
        let rayon = self.rayon.min(w * 0.5).min(h * 0.5);
        let marge = self.epaisseur * 0.5 + 1.;
        let (lx, ly) = (0.08 * w, 0.45 * h);
        let presence = f64::from(self.presence);
        let actif = self.actif != 0;
        let solide = self.solide != 0;
        let mut bord = self.bord;
        bord[3] = if actif { 0.93 } else { 0.67 };
        let mut bas = bord;
        bas[3] = if actif { 0.72 } else { 0.28 };
        let fin = [0.80, 0.97, 1., if actif { 0.91 } else { 0.64 }];
        let milieu = [0.86, 0.96, 1., 0.028];
        toile.lignes(self.cadre, marge, |x0, j, ligne| {
            let b = j as f64 + 0.5 - y;
            let v = b / h;
            let mut couleur = if v < 0.71 {
                melange(self.clair, self.sombre, v / 0.71)
            } else {
                melange(self.sombre, self.pied, (v - 0.71) / 0.29)
            };
            couleur[3] = if solide { 1. } else { self.alpha };
            let fond = Encre::nouvelle(couleur, presence);
            let dy = (b - h * 0.5).abs() - h * 0.5 + rayon;
            for (i, p) in ligne.chunks_exact_mut(4).enumerate() {
                let a = (x0 + i) as f64 + 0.5 - x;
                let dx = (a - w * 0.5).abs() - w * 0.5 + rayon;
                let d = distance(dx, dy, rayon);
                if d < 0.5 {
                    let couverture = presence * (0.5 - d).min(1.);
                    if d <= -0.5 {
                        fond.poser(p);
                    } else {
                        Encre::nouvelle(couleur, couverture).poser(p);
                    }
                    if !solide {
                        let t = (a * lx + b * ly) / (lx * lx + ly * ly);
                        if t < 1. {
                            let reflet = if t < 0.36 {
                                melange([0.88, 0.99, 1., 0.16], milieu, t / 0.36)
                            } else {
                                melange(milieu, [0.65, 0.93, 1., 0.], (t - 0.36) / 0.64)
                            };
                            Encre::nouvelle(reflet, couverture).poser(p);
                        }
                    }
                }
                let bordure = self.epaisseur.min(self.epaisseur * 0.5 + 0.5 - d.abs());
                if bordure > 0. {
                    let t = (a * w + b * h) / (w * w + h * h);
                    let tranche = if t < 0.24 {
                        melange([0.94, 1., 1., 0.94], bord, t / 0.24)
                    } else if t < 0.68 {
                        melange(bord, bas, (t - 0.24) / 0.44)
                    } else {
                        melange(bas, fin, (t - 0.68) / 0.32)
                    };
                    Encre::nouvelle(tranche, presence * bordure.min(1.)).poser(p);
                }
            }
        });
        true
    }
}

/// # Safety
/// La toile de taille octets est accessible en écriture exclusive durant l’appel
/// et ne recouvre pas les paramètres de la vitre.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn trip_verre(
    v: &Vitre,
    pixels: *mut u8,
    taille: usize,
    w: u32,
    h: u32,
) -> bool {
    let Some(mut toile) = (unsafe { Toile::ouvrir(pixels, taille, w, h) }) else {
        return false;
    };
    v.peindre(&mut toile)
}

#[cfg(test)]
mod tests {
    use super::*;
    fn vitre() -> Vitre {
        Vitre {
            cadre: [4., 4., 24., 16.],
            rayon: 6.,
            epaisseur: 1.,
            alpha: 0.6,
            presence: 1.,
            solide: 0,
            actif: 0,
            clair: [0.6, 0.5, 0.4, 1.],
            sombre: [0.1, 0.2, 0.3, 1.],
            pied: [0.2, 0.4, 0.6, 1.],
            bord: [0.8, 0.9, 1., 1.],
        }
    }
    fn rendre(v: &Vitre, p: &mut [u8]) -> bool {
        unsafe { trip_verre(v, p.as_mut_ptr(), p.len(), 32, 24) }
    }
    fn couleur(p: &[u8], x: usize, y: usize) -> &[u8] {
        let i = 4 * (32 * y + x);
        &p[i..i + 4]
    }
    #[test]
    fn encre_premultipliee() {
        let mut p = [12, 24, 36, 64];
        Encre::nouvelle([0.5, 0., 1., 0.5], 1.).poser(&mut p);
        assert_eq!(p, [134, 12, 82, 160]);
        Encre::nouvelle([1., 0., 0., 1.], 0.).poser(&mut p);
        assert_eq!(p, [134, 12, 82, 160]);
        Encre::nouvelle([1., 0., 0., 1.], 2.).poser(&mut p);
        assert_eq!(p, [0, 0, 255, 255]);
    }
    #[test]
    fn vitre_transparente_et_opaque() {
        let mut v = vitre();
        let mut p = [0u8; 32 * 24 * 4];
        assert!(rendre(&v, &mut p));
        assert_eq!(couleur(&p, 4, 4), [0; 4]);
        assert_eq!(couleur(&p, 16, 14)[3], 153);
        assert!(couleur(&p, 10, 6)[3] > 153);
        assert!(p.chunks_exact(4).all(|c| c[..3].iter().all(|&x| x <= c[3])));
        let bord = couleur(&p, 16, 4).to_owned();
        v.actif = 1;
        p.fill(0);
        assert!(rendre(&v, &mut p));
        assert_ne!(bord, couleur(&p, 16, 4));
        v.solide = 1;
        p.fill(0);
        assert!(rendre(&v, &mut p));
        assert_eq!(couleur(&p, 10, 6)[3], 255);
        assert_eq!(couleur(&p, 10, 6), couleur(&p, 14, 6));
        assert_ne!(couleur(&p, 10, 6), couleur(&p, 10, 14));
    }
    #[test]
    fn decoupe_et_presence() {
        let mut v = vitre();
        v.cadre = [-7., -4., 24., 16.];
        v.presence = 0.5;
        let mut p = [0; 32 * 24 * 4];
        assert!(rendre(&v, &mut p));
        assert_eq!(couleur(&p, 5, 7)[3], 77);
        assert_eq!(couleur(&p, 18, 4), [0; 4]);
        let avant = p;
        v.presence = 0.;
        assert!(rendre(&v, &mut p));
        assert_eq!(p, avant);
        v.presence = 1.;
        v.cadre[0] = 50.;
        assert!(rendre(&v, &mut p));
        assert_eq!(p, avant);
    }
    #[test]
    fn refus_sans_ecriture() {
        let mut v = vitre();
        let mut p = [31u8; 32 * 24 * 4];
        assert!(!rendre(&v, &mut p[1..]));
        v.cadre[1] = f64::NAN;
        assert!(!rendre(&v, &mut p));
        assert_eq!(p, [31; 32 * 24 * 4]);
    }
}
