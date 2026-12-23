//! Décors propres au client Mac : serre du Voyage, galeries vitrées d'Infini
//! et habillage de trois cloisons du début du Voyage. Les deux premiers ne
//! servent qu'aux captures de contrôle.
use super::section::Cadre;
use super::{Forme, Pose, Scene, Surface, v4};
use crate::decors::{Pt, atelier, galerie, serre};
use crate::trame;
use crate::types::{Porte, Section};

const fn xyz(p: Pt) -> [f32; 3] {
    [p.x, p.y, p.z]
}

/// Face et tranche d'une cloison redécoupée : une seule matière, moins
/// brillante que les rails, pour lire la partie pleine à contre-jour.
pub(super) fn habiller_trame(g: &Porte, p: &mut Pose) {
    if !trame::est_habillee(g) {
        return;
    }
    p.teinte = match &*g.habillage {
        "amiga-volets" => v4(0.51, 0.42, 0.31, 1.),
        "amiga-pilier" => v4(0.39, 0.46, 0.48, 1.),
        _ => v4(0.44, 0.47, 0.50, 1.),
    };
    p.matiere.0[1] = 0.84;
    p.matiere.0[2] = 0.18;
    p.matiere.0[3] = 0.;
}

impl Scene {
    /// Serre des deux côtés d'une section du Voyage.
    pub(super) fn serre(&mut self, c: &Cadre, longueur: f32, condensation: bool) {
        use Forme::Bloc;
        use serre::Element::*;
        let slot = c.slot;
        serre::galerie([c.w, c.h], c.base, longueur, c.visible, c.loin, |d| {
            let (p, t, ton) = (xyz(d.centre), xyz(d.taille), d.teinte);
            match d.element {
                Tole => {
                    let c = v4(0.052 + ton * 0.15, 0.14 + ton * 0.16, 0.14 + ton * 0.17, 1.);
                    self.poser(Bloc, Surface::Fer, p, t, c, slot);
                }
                Sol => {
                    self.poser(Bloc, Surface::Fer, p, t, v4(0.087, 0.114, 0.064, 1.), slot);
                }
                Verre => {
                    let vitre =
                        self.poser(Bloc, Surface::Verre, p, t, v4(0.13, 0.32, 0.23, 0.08), slot);
                    vitre.matiere.0[0] = if condensation { 1. } else { 0. };
                    // Repère qui survit au raccord entre deux sections.
                    vitre.taille.0[3] = c.base;
                }
                Fibre => {
                    let c = if ton > 0.5 {
                        v4(0.94, 1.22, 0.69, 1.)
                    } else {
                        v4(0.10, 0.59, 0.30, 1.)
                    };
                    self.poser(Bloc, Surface::Ligne, p, t, c, slot);
                }
                Arbre => {
                    let c = v4(
                        0.102 + ton * 0.071,
                        0.30 + ton * 0.139,
                        0.061 + ton * 0.055,
                        1.,
                    );
                    let arbre = self.poser(Forme::ArbreSerre, Surface::Vegetal, p, t, c, slot);
                    arbre.matiere.0[0] = 1.;
                    arbre.angles.0[1] = if ton > 0.5 { 180. } else { 0. };
                }
                Fougere => {
                    let c = v4(0.10, 0.51 + ton * 0.25, 0.37, 1.);
                    self.poser(Forme::FougereSerre, Surface::Vegetal, p, t, c, slot);
                }
            }
        });
    }

    /// Niche vitrée d'une section d'Infini : bassin, atelier ou arcade. Les
    /// murs pleins de la section lui laissent la place.
    pub(super) fn galerie(&mut self, c: &Cadre, s: &Section, lod_atelier: bool) {
        use Forme::Bloc;
        use galerie::Element::*;
        let (industriel, fantome) = (s.theme.atelier_magnetique, s.theme.arcade_fantome);
        let graine = (s.theme.teinte * 16777216.) as u32
            ^ (s.longueur * 16.) as u32
            ^ (c.index as u32).wrapping_mul(0x9e37_79b9);
        let cellule = galerie::Cellule {
            theme: if fantome {
                galerie::Theme::Arcade
            } else if industriel {
                galerie::Theme::Atelier
            } else {
                galerie::Theme::Bassin
            },
            w: c.w,
            h: c.h,
            base: c.base,
            span: s.longueur,
            proche: c.visible,
            loin: c.loin,
            graine,
        };
        let [_, ecran, focale, _] = self.vue.projection.0;
        let slot = c.slot;
        cellule.garnir(|d| {
            let (p, t, nuance) = (xyz(d.centre), xyz(d.taille), d.nuance);
            let o = match d.element {
                Vitres => {
                    let ton = if industriel {
                        v4(0.28, 0.15, 0.065, 0.052)
                    } else if fantome {
                        v4(0.16, 0.12, 0.29, 0.062)
                    } else {
                        v4(0.084, 0.22, 0.33, 0.068)
                    };
                    let o = self.poser(Bloc, Surface::Verre, p, t, ton, slot);
                    // Verre bleu, sans la condensation de la serre.
                    o.matiere.0[0] = -1.;
                    o
                }
                Traverse => {
                    let ton = if industriel {
                        v4(0.14, 0.095, 0.075, 1.)
                    } else {
                        v4(0.024, 0.046, 0.064, 1.)
                    };
                    self.poser(Bloc, Surface::Fer, p, t, ton, slot)
                }
                Lisere => {
                    let ton = if industriel {
                        v4(0.54, 0.24, 0.055, 1.)
                    } else if fantome {
                        v4(0.32, 0.11, 0.48, 1.)
                    } else {
                        v4(0.047, 0.43, 0.57, 1.)
                    };
                    self.poser(Bloc, Surface::Ligne, p, t, ton, slot)
                }
                Fond if fantome => {
                    let o = self.poser(
                        Bloc,
                        Surface::Fantome,
                        p,
                        t,
                        v4(0.106, 0.078, 0.16, 1.),
                        slot,
                    );
                    o.matiere.0[1] = -1.;
                    o
                }
                Fond if industriel => {
                    let ton = v4(0.16, 0.081, 0.041, 1.);
                    let o = self.poser(Bloc, Surface::MachineAtelier, p, t, ton, slot);
                    o.matiere.0[1] = -1.;
                    o
                }
                Fond => {
                    let ton = v4(0.019, 0.105, 0.173, 1.);
                    let o = self.poser(Bloc, Surface::EauProfond, p, t, ton, slot);
                    o.matiere.0[0] = nuance;
                    o
                }
                BorneFantome => {
                    let ton = v4(0.13, 0.106, 0.18, 1.);
                    let o = self.poser(Forme::ArcadeVitrine, Surface::Fantome, p, t, ton, slot);
                    o.angles.0[1] = if p[0] > 0. { -24. } else { 204. };
                    o.matiere.0[0] = nuance;
                    o
                }
                Bobine | Masselotte => {
                    let mobile = d.element == Masselotte;
                    let proche = p[2] - c.camera - t[2] * 0.5;
                    let forme = if mobile {
                        Forme::MasselotteAtelier
                    } else if lod_atelier && atelier::simplifie(proche, focale, ecran, c.h) {
                        Forme::BobineAtelierLoin
                    } else {
                        Forme::BobineAtelier
                    };
                    let ton = v4(0.65, 0.265, 0.091, 1.);
                    let o = self.poser(forme, Surface::MachineAtelier, p, t, ton, slot);
                    o.matiere.0[0] = nuance;
                    o.matiere.0[1] = if mobile { 1. } else { 0. };
                    o
                }
                Meduse => {
                    let ton = v4(0.08 + 0.42 * nuance, 0.73 - 0.38 * nuance, 0.97, 1.);
                    let o = self.poser(Forme::MeduseAbyssale, Surface::Meduse, p, t, ton, slot);
                    o.matiere.0[0] = nuance;
                    o
                }
            };
            o.taille.0[3] = c.base;
        });
    }
}
