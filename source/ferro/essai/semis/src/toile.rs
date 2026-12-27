//! Toile BGRA8 de l’interface Direct3D. Les mesures sont en pixels physiques
//! et les couleurs droites en sRGB. Un seul passage de la frontière par tracé.
pub(super) type Couleur = [f32; 4];

pub(super) struct Toile<'a> {
    pixels: &'a mut [u8],
    largeur: usize,
    hauteur: usize,
}

impl<'a> Toile<'a> {
    /// Le tampon doit rester accessible en écriture exclusive pour toute la durée 'a.
    pub(super) unsafe fn ouvrir(pixels: *mut u8, taille: usize, w: u32, h: u32) -> Option<Self> {
        if pixels.is_null()
            || !(1..=32768).contains(&w)
            || !(1..=32768).contains(&h)
            || u64::from(w) * u64::from(h) * 4 != taille as u64
            || taille > isize::MAX as usize
        {
            return None;
        }
        Some(Self {
            pixels: unsafe { std::slice::from_raw_parts_mut(pixels, taille) },
            largeur: w as usize,
            hauteur: h as usize,
        })
    }

    #[inline]
    pub(super) fn lignes(
        &mut self,
        [x, y, w, h]: [f64; 4],
        marge: f64,
        mut traiter: impl FnMut(usize, usize, &mut [u8]),
    ) {
        // La conversion saturante rabat les coordonnées négatives à zéro.
        let x0 = (x - marge).floor() as usize;
        let x1 = ((x + w + marge).ceil() as usize).min(self.largeur);
        let y0 = (y - marge).floor() as usize;
        let y1 = ((y + h + marge).ceil() as usize).min(self.hauteur);
        if x1 <= x0 {
            return;
        }
        for j in y0..y1 {
            let debut = j * self.largeur;
            traiter(x0, j, &mut self.pixels[(debut + x0) * 4..(debut + x1) * 4]);
        }
    }
}

#[inline]
pub(super) fn distance(dx: f64, dy: f64, rayon: f64) -> f64 {
    if dx > 0. && dy > 0. {
        (dx * dx + dy * dy).sqrt() - rayon
    } else {
        dx.max(dy) - rayon
    }
}

// Composition source sur destination en BGRA prémultiplié.
#[derive(Clone, Copy)]
pub(super) struct Encre([u8; 4]);
impl Encre {
    #[inline]
    pub(super) fn nouvelle(c: Couleur, masque: f64) -> Self {
        let a = c[3];
        let a = (masque.clamp(0., 1.) * f64::from(a.clamp(0., 1.)) * 255. + 0.5) as u8;
        Self::avec_alpha(c, a)
    }
    #[inline]
    pub(super) fn avec_alpha([r, g, b, _]: Couleur, a: u8) -> Self {
        let canal = |c: f32| (c * f32::from(a) + 0.5) as u8;
        Self([canal(b), canal(g), canal(r), a])
    }
    #[inline]
    pub(super) fn poser(self, p: &mut [u8]) {
        let reste = 255 - u32::from(self.0[3]);
        if reste == 0 {
            p.copy_from_slice(&self.0);
        } else if reste < 255 {
            for (d, s) in p.iter_mut().zip(self.0) {
                *d = (u32::from(s) + (u32::from(*d) * reste + 127) / 255) as u8;
            }
        }
    }
}

#[repr(C)]
pub struct Trace {
    // Pour un segment, les quatre coordonnées indiquent les deux extrémités.
    cadre: [f64; 4],
    rayon: f64,
    epaisseur: f64,
    couleur: Couleur,
    fond: Couleur,
}
const _: () = assert!(size_of::<Trace>() == 80 && std::mem::offset_of!(Trace, couleur) == 48);

impl Trace {
    fn rectangle(&self, toile: &mut Toile<'_>) {
        let encre = Encre::nouvelle(self.couleur, 1.);
        toile.lignes(self.cadre, 0., |_, _, ligne| {
            for p in ligne.chunks_exact_mut(4) {
                encre.poser(p);
            }
        });
    }

    fn arrondi(&self, toile: &mut Toile<'_>, contour: bool) {
        let [x, y, w, h] = self.cadre;
        let r = self.rayon.min(w * 0.5).min(h * 0.5);
        let demi = self.epaisseur * 0.5;
        let fond = if contour { self.fond } else { self.couleur };
        let plein = Encre::nouvelle(fond, 1.);
        toile.lignes(self.cadre, demi + 1., |x0, j, ligne| {
            let dy = (j as f64 + 0.5 - y - h * 0.5).abs() - h * 0.5 + r;
            for (i, p) in ligne.chunks_exact_mut(4).enumerate() {
                let dx = ((x0 + i) as f64 + 0.5 - x - w * 0.5).abs() - w * 0.5 + r;
                let d = distance(dx, dy, r);
                if fond[3] > 0. && d < 0.5 {
                    if d <= -0.5 {
                        plein.poser(p);
                    } else {
                        Encre::nouvelle(fond, 0.5 - d).poser(p);
                    }
                }
                if contour && d.abs() < 0.5 + demi {
                    Encre::nouvelle(self.couleur, 0.5 + demi - d.abs()).poser(p);
                }
            }
        });
    }

    fn segment(&self, toile: &mut Toile<'_>) {
        let [ax, ay, bx, by] = self.cadre;
        let (vx, vy) = (bx - ax, by - ay);
        let norme = (vx * vx + vy * vy).max(1e-8);
        let zone = [ax.min(bx), ay.min(by), vx.abs(), vy.abs()];
        let demi = self.epaisseur * 0.5;
        let marge = demi + 1.;
        toile.lignes(zone, marge, |x0, j, ligne| {
            let y = j as f64 + 0.5 - ay;
            // Une diagonale ne parcourt que la bande autour du trait. Les
            // centres au-delà de cette bande sont à plus d’un rayon du segment.
            let (mut debut, mut fin) = (0, ligne.len() / 4);
            if vy.abs() > 1. && fin > 32 {
                let centre = ax + y * vx / vy - x0 as f64;
                let bande = marge * (1. + (vx / vy).abs());
                debut = (centre - bande).floor() as usize;
                fin = fin.min((centre + bande).ceil() as usize);
                if debut >= fin {
                    return;
                }
            }
            for (i, p) in ligne[4 * debut..4 * fin].chunks_exact_mut(4).enumerate() {
                let x = (x0 + debut + i) as f64 + 0.5 - ax;
                let t = ((x * vx + y * vy) / norme).clamp(0., 1.);
                let (dx, dy) = (x - vx * t, y - vy * t);
                let d = (dx * dx + dy * dy).sqrt();
                // Les deux bords peuvent traverser le même pixel.
                let masque = self.epaisseur.min(demi + 0.5 - d);
                if masque > 0. {
                    Encre::nouvelle(self.couleur, masque).poser(p);
                }
            }
        });
    }
}

/// # Safety
/// Le tampon de taille octets doit être accessible en écriture exclusive
/// pendant l’appel et indépendant des paramètres du tracé.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn trip_tracer(
    mode: u32,
    t: &Trace,
    pixels: *mut u8,
    taille: usize,
    w: u32,
    h: u32,
) -> bool {
    let Some(mut toile) = (unsafe { Toile::ouvrir(pixels, taille, w, h) }) else {
        return false;
    };
    if !t.cadre.iter().all(|v| v.is_finite())
        || !t.rayon.is_finite()
        || !t.epaisseur.is_finite()
        || t.epaisseur < 0.
        || t.rayon < 0.
        || !t.couleur.iter().chain(&t.fond).all(|v| v.is_finite())
    {
        return false;
    }
    match mode {
        0 => t.rectangle(&mut toile),
        1 => t.arrondi(&mut toile, false),
        2 => t.arrondi(&mut toile, true),
        3 => t.segment(&mut toile),
        _ => return false,
    }
    true
}

#[cfg(test)]
mod tests {
    use super::*;
    fn trace() -> Trace {
        Trace {
            cadre: [1., 1., 6., 6.],
            rayon: 0.,
            epaisseur: 1.,
            couleur: [1., 0., 0., 1.],
            fond: [0.; 4],
        }
    }
    fn rendre(mode: u32, t: &Trace, p: &mut [u8]) -> bool {
        unsafe { trip_tracer(mode, t, p.as_mut_ptr(), p.len(), 8, 8) }
    }
    fn pixel(p: &[u8], x: usize, y: usize) -> &[u8] {
        let i = 4 * (8 * y + x);
        &p[i..i + 4]
    }
    #[test]
    fn rectangle_decoupe_et_bord_fractionnaire() {
        let mut p = [0; 256];
        let mut t = trace();
        t.cadre = [-3.5, 6.9, 5., 12.];
        assert!(rendre(0, &t, &mut p));
        assert_eq!(pixel(&p, 0, 6), [0, 0, 255, 255]);
        assert_eq!(pixel(&p, 1, 7), [0, 0, 255, 255]);
        assert_eq!(p.iter().filter(|&&c| c != 0).count(), 8);
        t.cadre = [8., 8., 1., 1.];
        let avant = p;
        assert!(rendre(0, &t, &mut p));
        assert_eq!(p, avant);
    }
    #[test]
    fn interieur_de_capsule_sans_double_depot() {
        let mut t = trace();
        t.rayon = 30.;
        t.epaisseur = 0.;
        t.couleur[3] = 0.5;
        let mut p = [0; 256];
        assert!(rendre(1, &t, &mut p));
        assert_eq!(pixel(&p, 3, 3), [0, 0, 128, 128]);
        assert_eq!(pixel(&p, 1, 1), [0; 4]);
        assert_eq!(pixel(&p, 6, 6), [0; 4]);
        assert_eq!(pixel(&p, 2, 1), pixel(&p, 5, 6));
    }
    #[test]
    fn contour_compose_sur_le_fond() {
        let mut t = trace();
        t.fond = [0., 0., 1., 1.];
        let mut p = [0; 256];
        assert!(rendre(2, &t, &mut p));
        assert_eq!(pixel(&p, 0, 4), [0, 0, 128, 128]);
        assert_eq!(pixel(&p, 1, 4), [127, 0, 128, 255]);
        assert_eq!(pixel(&p, 2, 4), [255, 0, 0, 255]);
    }
    #[test]
    fn trait_fin_point_et_sens_inverse() {
        let mut t = trace();
        t.cadre = [1.5, 2.5, 6.5, 2.5];
        t.epaisseur = 0.5;
        let mut p = [0; 256];
        assert!(rendre(3, &t, &mut p));
        assert_eq!(pixel(&p, 4, 2), [0, 0, 128, 128]);
        t.cadre = [6.5, 2.5, 1.5, 2.5];
        let mut q = [0; 256];
        assert!(rendre(3, &t, &mut q));
        assert_eq!(p, q);
        t.cadre = [2.5, 6., 2.5, 6.];
        assert!(rendre(3, &t, &mut p));
        assert_eq!(pixel(&p, 2, 5), [0, 0, 64, 64]);
        assert_eq!(pixel(&p, 2, 6), [0, 0, 64, 64]);
        assert_eq!(pixel(&p, 1, 6), [0; 4]);
    }
    #[test]
    fn bande_diagonale_traversee_hors_champ() {
        let mut t = trace();
        for cadre in [
            [-37.25, -13.1, 72.7, 30.5],
            [112.7, 6.2, -90.1, 1.1],
            [18., 64., 53., -32.],
        ] {
            t.cadre = cadre;
            let mut p = [0; 64 * 16 * 4];
            assert!(unsafe { trip_tracer(3, &t, p.as_mut_ptr(), p.len(), 64, 16) });
            let [ax, ay, bx, by] = cadre;
            for y in 0..16 {
                for x in 0..64 {
                    let d = ((x as f64 + 0.5 - ax) * (by - ay) - (y as f64 + 0.5 - ay) * (bx - ax))
                        .abs()
                        / (bx - ax).hypot(by - ay);
                    assert_eq!(p[4 * (64 * y + x) + 3], ((1. - d) * 255.).round() as u8);
                }
            }
        }
    }
    #[test]
    fn refus_sans_ecriture() {
        let mut t = trace();
        let mut p = [17; 256];
        assert!(!rendre(9, &t, &mut p));
        assert!(!rendre(1, &t, &mut p[1..]));
        assert!(!unsafe { trip_tracer(0, &t, std::ptr::null_mut(), 256, 8, 8) });
        assert!(!unsafe { trip_tracer(0, &t, p.as_mut_ptr(), 256, u32::MAX, 8) });
        t.cadre[0] = f64::NAN;
        assert!(!rendre(0, &t, &mut p));
        t = trace();
        t.couleur[0] = f32::INFINITY;
        assert!(!rendre(2, &t, &mut p));
        assert_eq!(p, [17; 256]);
    }
}
