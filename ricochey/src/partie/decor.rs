//! Sections en place et état de ce que la bille y a franchi ou cassé.
use crate::niveaux::PackNiveaux;
use crate::nombres::borner;
use crate::simulation::Etat;
use crate::types::{Obstacle, Section, V};
use std::sync::LazyLock;

/// Position de la bille par rapport à une cloison ou à un obstacle.
pub(super) const AVANT: u8 = 0;
pub(super) const DEDANS: u8 = 1;
pub(super) const APRES: u8 = 2;
/// Dedans, en venant du fond.
pub(super) const DEDANS_RETOUR: u8 = 3;
pub(super) const LIEU: u8 = 3;
/// Passage déjà compté au score.
pub(super) const COMPTEE: u8 = 0x80;

#[derive(Clone, Debug, Default, PartialEq)]
pub(super) struct Traversee {
    pub portes: Vec<u8>,
    pub obstacles: Vec<u8>,
    pub vies: Vec<i32>,
    pub casses: Vec<bool>,
}
impl Traversee {
    pub fn casse(&self, i: usize) -> bool {
        self.casses.get(i) == Some(&true)
    }
    pub fn convient(&self, s: &Section) -> bool {
        self.portes.len() == s.portes.len()
            && self.obstacles.len() == s.obstacles.len()
            && self.vies.len() == s.obstacles.len()
            && self.casses.len() == s.obstacles.len()
    }
}
pub(super) fn vies(o: &Obstacle) -> i32 {
    if o.cassable { o.vies.max(1) } else { 0 }
}
/// Situe une bille entre les plans où elle commence et finit de toucher un
/// volume, selon son sens de marche.
pub(super) fn situer(z: f64, (debut, fin): (f64, f64), en_avant: bool) -> u8 {
    if z < debut {
        AVANT
    } else if z > fin {
        APRES
    } else if en_avant {
        DEDANS
    } else {
        DEDANS_RETOUR
    }
}
pub(super) fn en_avant(e: &Etat) -> bool {
    e.speed + e.ball_depth_velocity >= 0.
}
/// Longueur de la zone de collision d'un obstacle.
pub(super) fn profondeur(o: &Obstacle) -> f32 {
    borner(o.profondeur, 10., 700.)
}

#[derive(Clone)]
pub(super) struct Decor {
    pub pack: PackNiveaux,
    pub indice: usize,
    /// Deux places seulement : la section jouée et la suivante.
    pub infini: bool,
    pub demi: V,
    pub ici: Traversee,
    pub apercu: Traversee,
    /// Numéro de la section dont `apercu` parle, -1 sans suite.
    pub indice_apercu: i32,
    /// Aperçu redimensionné après remplacement de la section 1 : la
    /// traversée fraîche doit l'emporter au raccord, comme l'original
    /// dont les tailles périmées empêchaient la restauration.
    pub apercu_perime: bool,
}
impl Default for Decor {
    fn default() -> Self {
        Self {
            pack: PackNiveaux::default(),
            indice: 0,
            infini: false,
            demi: V::new(462., 260.),
            ici: Traversee::default(),
            apercu: Traversee::default(),
            indice_apercu: -1,
            apercu_perime: false,
        }
    }
}

/// Une section vue depuis la section jouée.
#[derive(Clone, Copy)]
pub(super) struct Tranche<'a> {
    pub section: &'a Section,
    /// Abscisse de son entrée, nulle pour la section jouée.
    pub origine: f64,
    pub traversee: &'a Traversee,
}
impl Tranche<'_> {
    /// Obstacles encore debout, avec leur rang.
    pub fn debout(&self) -> impl Iterator<Item = &Obstacle> {
        let t = self.traversee;
        let tous = self.section.obstacles.iter().enumerate();
        tous.filter(|(i, _)| !t.casse(*i)).map(|(_, o)| o)
    }
}

impl Decor {
    pub fn section(&self) -> &Section {
        static VIDE: LazyLock<Section> = LazyLock::new(Section::default);
        self.pack.section(self.indice).unwrap_or(&VIDE)
    }
    pub fn prochaine(&self) -> Option<usize> {
        if self.pack.nombre() == 0 {
            None
        } else if self.infini {
            1usize.checked_sub(self.indice)
        } else {
            Some(self.indice + 1).filter(|i| *i < self.pack.nombre())
        }
    }
    pub fn suivante(&self) -> Option<&Section> {
        self.pack.section(self.prochaine()?)
    }
    /// La section jouée puis la suivante.
    pub fn tranches(&self) -> impl Iterator<Item = Tranche<'_>> {
        let ici = self.section();
        let tranche = |section, origine: f64| Tranche {
            section,
            origine,
            // Une section de longueur nulle prête ses obstacles cassés à la
            // suivante, comme dans l'original.
            traversee: if origine != 0. {
                &self.apercu
            } else {
                &self.ici
            },
        };
        [
            Some(tranche(ici, 0.)),
            self.suivante().map(|s| tranche(s, ici.longueur.into())),
        ]
        .into_iter()
        .flatten()
    }
}
