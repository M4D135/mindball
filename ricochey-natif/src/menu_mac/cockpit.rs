//! Verrière en aluminium anodisé et ses deux instruments. Aucune pièce
//! n'entre dans le rectangle central [0,20 ; 0,80] × [0,15 ; 0,85].
use super::quartz::{Contexte, Image, Rect};
use super::toile::{Canevas, borner, melange, pt, rvb, rvba};
use ricochey::types::V;
use std::cell::RefCell;

/// Grains natifs, sans image livrée ni chargement par image. Les valeurs
/// neutres se mélangent à l'éclairage déjà dessiné.
struct Grains {
    brosse: Option<Image>,
    graphite: Option<Image>,
}
fn grain(x: u32, y: u32) -> u32 {
    let n = x
        .wrapping_mul(0x85eb_ca6b)
        .wrapping_add(y.wrapping_mul(0xc2b2_ae35))
        .wrapping_add(0x9e37_79b9);
    let n = (n ^ (n >> 15)).wrapping_mul(0x7feb_352d);
    n ^ (n >> 16)
}
fn texture(metal: bool) -> Option<Image> {
    const W: usize = 192;
    const H: usize = 96;
    let mut pixels = vec![0u8; W * H * 4];
    for (i, pixel) in pixels.chunks_exact_mut(4).enumerate() {
        let (x, y) = ((i % W) as u32, (i / W) as u32);
        let v = (grain(x, y) & 31) as i32 - 15;
        let fil = (grain(0, y) & 63) as i32 - 31;
        let fil_long = (grain(x / 48, y) & 15) as i32 - 7;
        let trame = if (x / 3 + y / 3) % 4 < 2 { 8 } else { -8 };
        let ton = 128
            + if metal {
                fil + fil_long + v / 3
            } else {
                trame + v / 2
            };
        pixel.copy_from_slice(&[ton as u8, ton as u8, ton as u8, 255]);
    }
    Image::grise(W, H, &pixels)
}
thread_local! {
    static GRAINS: Grains = Grains { brosse: texture(true), graphite: texture(false) };
    /// Le grain, la visserie et la verrière ne changent pas en vol : le fond
    /// n'est redessiné qu'au changement de taille de la fenêtre.
    static FOND: RefCell<Fond> = RefCell::default();
}
fn grain_cockpit(c: &Canevas, a: V, b: V, d: V, e: V, metal: bool, force: f32) {
    GRAINS.with(|gris| {
        let Some(image) = (if metal { &gris.brosse } else { &gris.graphite }) else {
            return;
        };
        c.ctx.sauver();
        c.chemin(a, b, d, e);
        c.ctx.decouper();
        c.ctx.opacite(force.into());
        c.ctx.fusion_lumiere_douce();
        c.ctx.paver(Rect::new(0., 0., 192. * c.k, 96. * c.k), image);
        c.ctx.restaurer();
    });
}
fn vis(c: &Canevas, p: V, r: f32, cuivre: bool) {
    // Les décalages sont en simple précision, la position en double.
    let d = |x: f32| f64::from(x);
    c.cercle(
        p.x + d(0.32),
        p.y + d(0.48),
        r,
        rvba(0.002, 0.004, 0.007, 0.93),
        r * 0.66,
    );
    c.cercle(p.x, p.y, r * 0.98, rvb(0.10, 0.13, 0.16), r * 0.39);
    let tete = if cuivre {
        rvb(0.46, 0.34, 0.23)
    } else {
        rvb(0.34, 0.39, 0.42)
    };
    c.cercle(p.x - d(0.25), p.y - d(0.30), r * 0.54, tete, r * 0.48);
    let fente = r * 0.28;
    c.ligne(
        &[
            pt(p.x - d(r * 0.31), p.y + d(r * 0.32)),
            pt(p.x + d(r * 0.35), p.y - d(r * 0.33)),
        ],
        rvb(0.014, 0.024, 0.03),
        if 0.7 < fente { fente } else { 0.7 },
    );
}

/// Ce que les instruments affichent.
#[derive(Clone, Copy, Default)]
pub(super) struct Vol {
    pub vitesse: f32,
    pub turbo: bool,
    pub bouclier: bool,
    pub confort: bool,
    pub palette: bool,
}

/// `structure` dessine la coque, `instruments` ce qui change en vol.
fn dessiner(
    c: &Canevas,
    w: f32,
    h: f32,
    portrait: bool,
    vol: Vol,
    structure: bool,
    instruments: bool,
) {
    let (noir, graphite) = (
        rvba(0.003, 0.005, 0.008, 0.99),
        rvba(0.027, 0.032, 0.037, 0.98),
    );
    let (anthracite, acier) = (rvba(0.012, 0.018, 0.024, 0.99), rvb(0.22, 0.26, 0.30));
    let (levre, creux) = (
        rvba(0.41, 0.47, 0.49, 0.95),
        rvba(0.006, 0.009, 0.013, 0.98),
    );
    let (reflet, reflet_chaud) = (rvba(0.26, 0.39, 0.44, 0.83), rvba(0.34, 0.25, 0.22, 0.83));
    let origine = if vol.palette {
        rvba(0.07, 0.47, 0.92, 0.85)
    } else {
        rvba(0.025, 0.76, 0.72, 0.94)
    };
    let froid = if vol.confort {
        melange(origine, acier, 0.63)
    } else {
        origine
    };
    let cuivre = if vol.confort {
        rvba(0.47, 0.24, 0.13, 0.88)
    } else {
        rvba(0.98, 0.32, 0.048, 0.94)
    };
    let armure = if vol.confort {
        rvb(0.29, 0.63, 0.44)
    } else {
        rvb(0.12, 0.84, 0.34)
    };
    let encre_lecture = if vol.confort {
        rvb(0.48, 0.68, 0.71)
    } else {
        froid
    };
    let encre_etiquette = rvba(0.45, 0.59, 0.65, 0.98);
    let y = h * if portrait { 0.93 } else { 0.94 };
    let aile = w * if portrait { 0.15 } else { 0.17 };
    let k = borner(vol.vitesse / 1400., 0., 1.);
    let v = |x: f32, yy: f32| pt(x, yy);
    if structure {
        c.quad_degrade(
            v(0., y),
            v(w, y),
            v(w, h),
            v(0., h),
            acier,
            acier,
            anthracite,
            anthracite,
        );
        grain_cockpit(c, v(0., y), v(w, y), v(w, h), v(0., h), true, 0.67);
        let plaque = [
            v(w * 0.14, y + 2.),
            v(w * 0.86, y + 2.),
            v(w * 0.81, h - 2.),
            v(w * 0.19, h - 2.),
        ];
        c.quad_degrade(
            plaque[0], plaque[1], plaque[2], plaque[3], graphite, graphite, noir, noir,
        );
        grain_cockpit(c, plaque[0], plaque[1], plaque[2], plaque[3], false, 0.53);
        c.ligne(&[v(0., y + 1.), v(w, y + 1.)], creux, 2.1);
        c.ligne(&[v(w * 0.15, y + 2.7), v(w * 0.85, y + 2.7)], levre, 1.35);
        c.ligne(&[v(w * 0.25, y + 5.), v(w * 0.75, y + 5.)], reflet, 0.85);
    }
    for sens in [-1, 1] {
        let gauche = sens < 0;
        let q = |a: f32, b: f32| v(if gauche { a } else { w - a }, b);
        if structure {
            let rebord = if gauche { reflet } else { reflet_chaud };
            let gainage = if gauche {
                rvb(0.080, 0.105, 0.126)
            } else {
                rvb(0.104, 0.091, 0.081)
            };
            // Fût, ombre de joint et insert brossé suivent les mêmes lignes
            // d'assemblage, avec un reflet différent de chaque côté du verre.
            let s = [
                q(0., h * 0.45),
                q(aile * 0.17, h * 0.65),
                q(aile, y),
                q(0., y + 4.),
            ];
            c.quad_degrade(s[0], s[1], s[2], s[3], creux, gainage, acier, noir);
            grain_cockpit(c, s[0], s[1], s[2], s[3], true, 0.72);
            let i = [
                q(0., h * 0.64),
                q(aile * 0.26, y - 22.),
                q(aile * 0.80, y + 5.),
                q(0., y + 7.),
            ];
            c.quad_degrade(i[0], i[1], i[2], i[3], graphite, creux, gainage, noir);
            grain_cockpit(c, i[0], i[1], i[2], i[3], false, 0.54);
            c.quad_degrade(
                q(0., h * 0.60),
                q(aile * 0.54, y - 44.),
                q(aile * 0.40, y - 19.),
                q(0., y - 52.),
                anthracite,
                acier,
                rebord,
                noir,
            );
            c.ligne(
                &[
                    q(1., h * 0.49),
                    q(aile * 0.19, h * 0.68),
                    q(aile * 0.93, y - 1.),
                ],
                creux,
                3.8,
            );
            c.ligne(
                &[
                    q(1., h * 0.49),
                    q(aile * 0.18, h * 0.68),
                    q(aile * 0.90, y - 2.),
                ],
                levre,
                0.96,
            );
            c.ligne(
                &[
                    q(3., h * 0.61),
                    q(aile * 0.25, h * 0.755),
                    q(aile * 0.53, y - 33.),
                ],
                rebord,
                1.15,
            );
            c.ligne(
                &[
                    q(5., h * 0.70),
                    q(aile * 0.43, y - 4.),
                    q(aile * 0.62, y - 4.),
                ],
                melange(reflet, rebord, 0.57),
                1.2,
            );
            c.ligne(
                &[
                    q(3., h * 0.75),
                    q(aile * 0.34, y - 5.),
                    q(aile * 0.67, y - 2.),
                ],
                anthracite,
                1.7,
            );
            let (hg, hd, bd, bg) = (
                q(0., 0.),
                q(w * 0.19, 0.),
                q(w * 0.12, h * 0.025),
                q(0., h * 0.13),
            );
            c.quad_degrade(hg, hd, bd, bg, acier, acier, graphite, noir);
            grain_cockpit(c, hg, hd, bd, bg, true, 0.8);
            c.quad_degrade(
                q(0., 2.),
                q(w * 0.116, 2.),
                q(w * 0.081, h * 0.033),
                q(0., h * 0.093),
                graphite,
                rebord,
                creux,
                noir,
            );
            c.ligne(
                &[q(2., h * 0.103), q(w * 0.12, h * 0.021), q(w * 0.173, 1.)],
                creux,
                3.2,
            );
            c.ligne(
                &[q(2., h * 0.104), q(w * 0.12, h * 0.022), q(w * 0.173, 1.)],
                levre,
                1.05,
            );
            // Petites lames de refroidissement : un creux noir et son arête
            // usinée, jamais de barres flottantes.
            for i in 0..5 {
                let xx = aile * 0.33 + i as f32 * 4.8;
                let yy = y + 9. + (i % 2) as f32 * 2.;
                c.ligne(&[q(xx, yy), q(xx - 2., yy + 8.)], creux, 2.55f32);
                c.ligne(&[q(xx + 0.5, yy), q(xx - 1.5, yy + 8.)], rebord, 0.75);
            }
            for i in 0..3 {
                let t = (i + 1) as f32 / 4.;
                let gx = aile * (0.19 + 0.35 * t);
                let gy = h * 0.76 + t * (y - h * 0.76 - 23.);
                c.ligne(&[q(gx - 8., gy + 4.), q(gx + 3., gy)], noir, 3.8);
                c.ligne(&[q(gx - 8., gy + 3.1), q(gx + 3., gy - 0.9)], acier, 1.15);
            }
            vis(c, q(8., h * 0.098), 3.2, !gauche);
            vis(c, q(aile * 0.94, y + 8.), 3.45, false);
            vis(c, q(aile * 0.15, h * 0.70), 2.65, false);
            vis(c, q(aile * 0.46, y - 23.), 2.8, !gauche);
        }
        // Les deux instruments tiennent dans les 14 % latéraux. Seuls le
        // texte et les diodes s'éclairent : aucun flash dans la verrière.
        let iw = w * if portrait { 0.124 } else { 0.119 };
        let ix = if gauche { w * 0.021 } else { w * 0.979 - iw };
        let iy = y - if portrait { 57. } else { 55. };
        let ih: f32 = if portrait { 48. } else { 42. };
        if structure {
            // Ombre de la console sur le montant.
            c.boite(ix + 1., iy + 4., iw + 3., ih + 2., creux);
            let (cg, cd, cb, ca) = (
                v(ix - 1., iy),
                v(ix + iw + 1., iy),
                v(ix + iw, iy + ih),
                v(ix, iy + ih),
            );
            c.quad_degrade(cg, cd, cb, ca, levre, acier, graphite, anthracite);
            grain_cockpit(c, cg, cd, cb, ca, true, 0.57);
            // Joint noir autour du verre.
            c.boite(ix + 2., iy + 3., iw - 4., ih - 6., creux);
            c.quad_degrade(
                v(ix + 4., iy + 5.),
                v(ix + iw - 4., iy + 5.),
                v(ix + iw - 4., iy + ih - 5.),
                v(ix + 4., iy + ih - 5.),
                rvb(0.03, 0.056, 0.078),
                rvb(0.019, 0.031, 0.043),
                noir,
                noir,
            );
            c.ligne(
                &[v(ix + 5., iy + 6.), v(ix + iw - 5., iy + 6.)],
                reflet,
                0.72f32,
            );
            c.ligne(
                &[v(ix + 6., iy + ih - 5.), v(ix + iw - 6., iy + ih - 5.)],
                rvba(0.12, 0.18, 0.24, 0.78),
                0.68f32,
            );
            vis(c, v(ix + 2.5, iy + ih - 3.), 1.6, false);
            vis(c, v(ix + iw - 2.5, iy + 3.), 1.6, false);
        }
        if !instruments {
            continue;
        }
        let petit = if portrait { 7 } else { 8 };
        if gauche {
            c.texte(
                ix + 7.,
                iy + 8.,
                c.tr("VITESSE", "SPEED", "VELOCIDAD"),
                petit,
                encre_etiquette,
                true,
            );
            let lue = borner((vol.vitesse + 0.5) as i32, 0, 9999);
            c.texte(
                ix + 7.,
                iy + 19.,
                &format!("{lue:04}"),
                16,
                encre_lecture,
                true,
            );
            if !portrait {
                for j in 0..4 {
                    let f = j as f32;
                    let allume = k > (j + 1) as f32 * 0.18;
                    c.boite(
                        ix + iw - 17. + f * 3.,
                        iy + 26. - f * 3.,
                        2f32,
                        7. + f * 3.,
                        if allume { froid } else { acier },
                    );
                }
            }
        } else {
            c.texte(
                ix + 7.,
                iy + 8.,
                c.tr("BOUCLIER", "SHIELD", "ESCUDO"),
                petit,
                encre_etiquette,
                true,
            );
            let statut = match (portrait, vol.bouclier) {
                (true, true) => c.tr("OUI", "ON", "SÍ"),
                (true, false) => c.tr("NON", "OFF", "NO"),
                (false, true) => c.tr("ACTIF", "ON", "ACTIVO"),
                (false, false) => c.tr("COUPÉ", "OFF", "INACTIVO"),
            };
            c.texte(
                ix + 7.,
                iy + 20.,
                statut,
                if portrait { 14 } else { 13 },
                if vol.bouclier {
                    armure
                } else {
                    encre_etiquette
                },
                true,
            );
            if !portrait {
                c.boite(
                    ix + iw - 14.,
                    iy + 14.,
                    6,
                    6,
                    if vol.bouclier { armure } else { acier },
                );
                c.boite(ix + iw - 14., iy + 26., 6, 3, froid);
            }
        }
    }

    let cx = w * 0.5;
    let cw = w * if portrait { 0.50 } else { 0.36 };
    let panneau_y = y + 5.;
    let panneau_h: f32 = if portrait { 29. } else { 19. };
    let signal = if vol.turbo { cuivre } else { froid };
    if structure {
        c.quad_degrade(
            v(cx - cw * 0.5 - 3., panneau_y),
            v(cx + cw * 0.5 + 3., panneau_y),
            v(cx + cw * 0.5, panneau_y + panneau_h),
            v(cx - cw * 0.5, panneau_y + panneau_h),
            graphite,
            acier,
            noir,
            noir,
        );
        c.ligne(
            &[
                v(cx - cw * 0.5 + 1., panneau_y + 1.),
                v(cx + cw * 0.5 - 1., panneau_y + 1.),
            ],
            levre,
            0.82,
        );
        vis(c, v(cx - cw * 0.5 - 9., panneau_y + 7.), 2.4, false);
        vis(c, v(cx + cw * 0.5 + 9., panneau_y + 7.), 2.4, true);
        c.boite(
            cx - cw * 0.5 + 5.,
            panneau_y + 3.,
            cw - 10.,
            panneau_h - 5.,
            noir,
        );
    }
    if !instruments {
        return;
    }
    let barre = cw * if portrait { 0.60 } else { 0.73 };
    let debut = cx - cw * 0.5 + 8.;
    c.boite(
        debut,
        panneau_y + panneau_h * 0.55,
        barre,
        4.7f32,
        anthracite,
    );
    let seg = barre / 16.;
    for n in 0..16 {
        let f = n as f32;
        c.boite(
            debut + f * seg,
            panneau_y + panneau_h * 0.55,
            seg - 2.,
            4.4f32,
            if k > f / 16. {
                signal
            } else {
                rvba(0.043, 0.085, 0.096, 0.96)
            },
        );
    }
    c.centre(
        debut + barre + 3.,
        panneau_y + 2.,
        cw - 13. - barre,
        panneau_h - 4.,
        if vol.turbo {
            c.tr("TURBO", "BOOST", "TURBO")
        } else {
            c.tr("POUSSÉE", "THRUST", "IMPULSO")
        },
        if portrait { 10 } else { 8 },
        if vol.turbo && !vol.confort {
            cuivre
        } else {
            encre_etiquette
        },
        true,
    );
}

/// Trois bandes rognées du fond dessiné une fois : elles préservent les
/// pixels du centre et limitent la recopie.
#[derive(Default)]
struct Fond {
    bandes: [Option<(Image, Rect)>; 3],
    largeur: i32,
    hauteur: i32,
    portrait: bool,
}
impl Fond {
    fn peindre(w: f32, h: f32, portrait: bool, cote: [usize; 2]) -> Option<Image> {
        let cache = Contexte::image_memoire(cote[0], cote[1])?;
        let [lw, lh] = cote.map(|n| n as f64);
        cache.translater(0., lh);
        cache.echelle(1., -1.);
        cache.jointures_rondes();
        cache.bouts_ronds();
        let toile = Canevas::new(&cache, lw, lh, w.into(), h.into(), 0);
        dessiner(&toile, w, h, portrait, Vol::default(), true, false);
        cache.image()
    }
    fn placer(&mut self, c: &Canevas, w: f32, h: f32, portrait: bool) -> bool {
        // `int(std::lround(n))` : au-delà de 2^31, l'entier long est tronqué
        // à 32 bits avant d'être borné, comme dans l'original.
        let cote = |n: f64| borner(n.round() as i64 as i32, 1, 4096);
        let (lw, lh) = (cote(f64::from(w) * c.sx), cote(f64::from(h) * c.sy));
        if lw != self.largeur || lh != self.hauteur || portrait != self.portrait {
            self.bandes = Default::default();
            (self.largeur, self.hauteur, self.portrait) = (lw, lh, portrait);
            let Some(image) = Self::peindre(w, h, portrait, [lw as usize, lh as usize]) else {
                return false;
            };
            let (fw, fh) = (f64::from(lw), f64::from(lh));
            let (moitie, cote) = (fw * 0.5, (fw * 0.202).ceil());
            let ex = if cote < moitie { cote } else { moitie };
            let ey = (fh * 0.915).ceil();
            let regions = [
                Rect::new(0., 0., ex, ey),
                Rect::new(fw - ex, 0., ex, ey),
                Rect::new(0., ey, fw, fh - ey),
            ];
            self.bandes = regions.map(|r| {
                if r.vide() {
                    return None;
                }
                Some((image.rogner(r)?, r))
            });
        }
        // Pas de demi-verrière si une ressource CoreGraphics est indisponible.
        let [Some(a), Some(b), Some(d)] = &self.bandes else {
            return false;
        };
        let sx = f64::from(w) * c.sx / f64::from(self.largeur);
        let sy = f64::from(h) * c.sy / f64::from(self.hauteur);
        c.ctx.sauver();
        c.ctx.sans_interpolation();
        for (image, r) in [a, b, d] {
            let dst = Rect::new(
                r.origine.x * sx,
                r.origine.y * sy,
                r.taille.largeur * sx,
                r.taille.hauteur * sy,
            );
            c.ctx.sauver();
            c.ctx.translater(0., dst.haut() + dst.bas());
            c.ctx.echelle(1., -1.);
            c.ctx.image_dans(dst, image);
            c.ctx.restaurer();
        }
        c.ctx.restaurer();
        true
    }
}

/// Verrière complète : le fond gardé en cache, puis les instruments.
pub(super) fn cadre(c: &Canevas, w: f32, h: f32, portrait: bool, vol: Vol) {
    let cache = FOND.with_borrow_mut(|fond| fond.placer(c, w, h, portrait));
    dessiner(c, w, h, portrait, vol, !cache, true);
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn grain_stable() {
        assert_eq!(grain(0, 0), 0xd15c_1897);
        assert_eq!(grain(191, 95), grain(191, 95));
        assert!(texture(true).is_some() && texture(false).is_some());
    }

    #[test]
    fn fond_refait_au_changement_de_taille() {
        let ctx = Contexte::image_memoire(96, 44).unwrap();
        let c = Canevas::new(&ctx, 96., 44., 956., 440., 0);
        let mut fond = Fond::default();
        assert!(fond.placer(&c, 956., 440., false));
        assert_eq!((fond.largeur, fond.hauteur), (96, 44));
        assert!(fond.placer(&c, 956., 440., true) && fond.portrait);
    }
}
